#include "Molotov.h"
#include "Collision.h"
#include "Effect/EffectGenerator.h"
#include "EffectLibrary.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "Particle.h"
#include "Utility/GameplayTuning.h"
#include <algorithm>
#include <cmath>

namespace {
struct MolotovSettings {
	float throwSpeed = 16.0f;
	float throwVerticalSpeed = 8.0f;
	float throwHeightOffset = 0.8f;
	float gravity = 22.0f;
	float fireRadius = 4.0f;
	float fireDuration = 5.0f;
	float damageDelay = 1.0f;
};

constexpr TuningJson::Field<MolotovSettings> kFields[] = {
    {"throwSpeed",         "Throw Speed",                       &MolotovSettings::throwSpeed,         0.0f, 40.0f},
    {"throwVerticalSpeed", "Vertical Throw Speed",              &MolotovSettings::throwVerticalSpeed, 0.0f, 20.0f},
    {"throwHeightOffset",  "Throw Height Offset",               &MolotovSettings::throwHeightOffset,  0.0f, 5.0f },
    {"gravity",            "Gravity",                           &MolotovSettings::gravity,            1.0f, 60.0f},
    {"fireRadius",         "Fire Radius (next ignition)",       &MolotovSettings::fireRadius,         0.1f, 15.0f},
    {"fireDuration",       "Fire Duration (s, next ignition)",  &MolotovSettings::fireDuration,       0.1f, 30.0f},
    {"damageDelay",        "Player Exposure Before Damage (s)", &MolotovSettings::damageDelay,        0.0f, 30.0f},
};

auto& GetMolotovConfig() {
	static TuningJson::Config config("GameplayTuning/Molotov.json", kFields, [] { return TuningJson::LegacyGroup("molotov"); });
	return config;
}
} // namespace

#ifdef USE_IMGUI
void Molotov::DrawSettingsImGui() { GetMolotovConfig().DrawImGui("Molotov"); }
#endif

Molotov::Molotov() = default;
Molotov::~Molotov() = default;

void Molotov::Initialize(EngineContext* ctx, const Transform& transform) {
	GetMolotovConfig();
	ctx_ = ctx;
	transform_ = transform;
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, "Molotov.obj");
	render_->SetTransform(transform_);
}

void Molotov::Throw(const Vector3& direction) {
	if (!CanGrab() || MathUtility::LengthSquared(direction) < 0.0001f) {
		return;
	}

	const auto& tuning = GetMolotovConfig().Get();
	velocity_ = MathUtility::Normalize(direction) * tuning.throwSpeed;
	velocity_.y = tuning.throwVerticalSpeed;
	transform_.translate.y = GetThrowStartHeight();
	flightGravity_ = tuning.gravity;
	inFlight_ = true;
}

float Molotov::GetThrowRange() const {
	const auto& tuning = GetMolotovConfig().Get();
	return tuning.throwSpeed * GetTimeToGround(GetThrowStartHeight() - kGroundY, tuning.throwVerticalSpeed, tuning.gravity);
}

float Molotov::GetThrowStartHeight() const { return std::max(transform_.translate.y, kGroundY) + GetMolotovConfig().Get().throwHeightOffset; }

float Molotov::GetTimeToGround(float height, float verticalSpeed, float gravity) {
	return (verticalSpeed + std::sqrt(verticalSpeed * verticalSpeed + 2.0f * gravity * std::max(0.0f, height))) / gravity;
}

void Molotov::Update(float deltaTime) {
	if (inFlight_) {
		const float timeToGround = GetTimeToGround(transform_.translate.y - kGroundY, velocity_.y, flightGravity_);
		const float step = std::min(deltaTime, timeToGround);
		previousPos_ = transform_.translate;
		transform_.translate += velocity_ * step;
		transform_.translate.y -= 0.5f * flightGravity_ * step * step;
		velocity_.y -= flightGravity_ * step;
		transform_.rotate.x += 8.0f * step;
		grounded_ = deltaTime >= timeToGround;
		if (grounded_) {
			transform_.translate.y = kGroundY;
		}
	}

	fireTime_ = std::max(0.0f, fireTime_ - deltaTime);
	if (!IsFireActive()) {
		fireMarker_.reset();
	}

	for (auto& particle : particles_) {
		particle->Update();
	}
	std::erase_if(particles_, [](const auto& particle) { return particle->IsFinished(); });

	if (!broken_) {
		render_->Update(transform_);
		UpdateAABBForGizmo();
	}
}

bool Molotov::CheckThrowHit(const AABB& obstacle, float& time) const {
	const Vector3 movement = transform_.translate - previousPos_;
	return Collision::Intersect(Segment{previousPos_, movement}, obstacle, time);
}

void Molotov::BlockThrow(float time) {
	// 障害物の手前で水平移動を止め、地面に落下させる。
	const Vector3 movement = transform_.translate - previousPos_;
	const float backoff = 0.15f / std::max(0.15f, MathUtility::Length(movement));
	transform_.translate.x = previousPos_.x + movement.x * std::max(0.0f, time - backoff);
	transform_.translate.z = previousPos_.z + movement.z * std::max(0.0f, time - backoff);
	velocity_.x = 0.0f;
	velocity_.z = 0.0f;
	render_->Update(transform_);
}

void Molotov::LandIfGrounded() {
	if (grounded_) {
		Ignite();
	}
}

void Molotov::Ignite() {
	const auto& tuning = GetMolotovConfig().Get();
	inFlight_ = false;
	broken_ = true;
	fireDuration_ = tuning.fireDuration;
	fireTime_ = fireDuration_;
	fireRadius_ = tuning.fireRadius;

	if (const auto* source = EffectLibrary::Get().Find("MolotovFire")) {
		const MolotovSettings defaults;
		const float radiusScale = fireRadius_ / defaults.fireRadius;
		const float durationScale = fireTime_ / defaults.fireDuration;
		auto effect = *source;
		for (auto& emitter : effect.emitters) {
			emitter.extent.x *= radiusScale;
			emitter.extent.z *= radiusScale;
			if (!emitter.burst && !emitter.loop) {
				emitter.duration *= durationScale;
			}
		}
		EffectBuilder::Spawn(ctx_, effect, transform_.translate, particles_);
	}
	for (auto& particle : particles_) {
		particle->Update();
	}
}

bool Molotov::OverlapsFire(const AABB& body) const {
	const Vector3& center = transform_.translate;
	const float dx = center.x - std::clamp(center.x, body.min.x, body.max.x);
	const float dz = center.z - std::clamp(center.z, body.min.z, body.max.z);
	return dx * dx + dz * dz <= fireRadius_ * fireRadius_ && body.min.y <= center.y + 2.0f && body.max.y >= center.y - 0.5f;
}

bool Molotov::UpdatePlayerExposure(bool inside, float deltaTime) {
	if (!inside) {
		playerExposure_ = 0.0f;
		damagedPlayer_ = false;
		return false;
	}

	playerExposure_ += deltaTime;
	return !damagedPlayer_ && playerExposure_ >= GetMolotovConfig().Get().damageDelay;
}

void Molotov::Draw() {
	outline_.Apply(*render_, CanGrab());
	if (!broken_) {
		render_->Draw();
	}

	if (IsFireActive()) {
		EffectGenerator::DrawArea(
		    ctx_, fireMarker_, TinyEngine::Particle::AreaShape::Circle, transform_.translate, {fireRadius_, 0, fireRadius_}, {1.0f, 0.125f, 0.018f, 1}, fireTime_ / fireDuration_);
	}

	for (auto& particle : particles_) {
		particle->Draw();
	}
}
