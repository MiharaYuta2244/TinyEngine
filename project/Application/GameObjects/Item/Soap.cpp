#include "Soap.h"
#include "Effect/EffectGenerator.h"
#include "EffectLibrary.h"
#include "GameObjects/Enemy/Enemy.h"
#include "MathUtility.h"
#include "Particle.h"
#include "Utility/GameplayTuning.h"
#include <algorithm>
#include <numbers>

namespace {
struct SoapSettings {
	float throwSpeed = 40.0f;
	float friction = 1.0f;
	float dangerousSpeed = 4.0f;
	float bubbleDuration = 4.0f;
};

constexpr TuningJson::Field<SoapSettings> kFields[] = {
    {"throwSpeed",     "Throw Speed",                &SoapSettings::throwSpeed,     0.0f, 80.0f},
    {"friction",       "Friction",                   &SoapSettings::friction,       0.1f, 10.0f},
    {"dangerousSpeed", "Direct Hit Speed Threshold", &SoapSettings::dangerousSpeed, 0.1f, 80.0f},
    {"bubbleDuration", "Bubble Duration (s)",        &SoapSettings::bubbleDuration, 0.1f, 20.0f},
};

auto& GetSoapConfig() {
	static TuningJson::Config config("GameplayTuning/Soap.json", kFields, [] { return TuningJson::LegacyGroup("soap"); });
	return config;
}
} // namespace

#ifdef USE_IMGUI
void Soap::DrawSettingsImGui() { GetSoapConfig().DrawImGui("Soap"); }
#endif

int Soap::index = 0;

Soap::Soap() { id_ = index++; }

Soap::~Soap() = default;

float Soap::GetThrowSpeed() const { return throwSpeedOverride_.value_or(GetSoapConfig().Get().throwSpeed); }

float Soap::GetFriction() const { return GetSoapConfig().Get().friction; }

void Soap::Initialize(EngineContext* ctx, const Transform& transform) {
	GetSoapConfig();
	ctx_ = ctx;
	transform_ = transform;

	// 本体描画
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, "Soup.obj");
	render_->SetTransform(transform_);

	UpdateCollision();
}

void Soap::Update(float deltaTime) {
	// 移動処理
	UpdateMove(deltaTime);

	// 当たり判定更新
	UpdateCollision();
	UpdateAABBForGizmo();

	// 泡エリアの更新
	UpdateBubble(deltaTime);

	// 描画用インスタンス更新
	render_->SetTransform(transform_);
	render_->Update();
}

void Soap::Draw() {
	outline_.Apply(*render_, CanGrab() && !IsThrown());
	// 本体描画
	if (!isBroken_) {
		render_->Draw();
	}

	if (isBubbleActive_) {
		EffectGenerator::DrawArea(
		    ctx_, bubbleMarker_, TinyEngine::ParticleStyle::FoamArea, transform_.translate, bubbleHalfSize_, {0.045f, 0.66f, 1.0f, 1}, 1.0f - bubbleTimer_.GetTimer() / bubbleDuration_);
	}

	// 泡エフェクト描画
	for (auto& particle : bubbleEffect_) {
		particle->Draw();
	}
}

void Soap::Throw(const Vector3& velocity) {
	prevPos_ = transform_.translate;

	// ベクトルの長さが十分あれば正規化して設定したスピードを適用
	if (MathUtility::LengthSquared(velocity) > 0.0001f) {
		velocity_ = MathUtility::Scale(MathUtility::Normalize(velocity), GetThrowSpeed());
	} else {
		velocity_ = {0.0f, 0.0f, 0.0f};
	}

	isThrown_ = true;
	StopBubble(); // 投げ直された場合は前回の泡を消す
}

bool Soap::IsDangerous() const {
	float speedSq = velocity_.x * velocity_.x + velocity_.z * velocity_.z;
	const float dangerousSpeed = GetSoapConfig().Get().dangerousSpeed;

	return isThrown_ && speedSq >= dangerousSpeed * dangerousSpeed;
}

void Soap::UpdateMove(float deltaTime) {
	prevPos_ = transform_.translate;

	if (!isThrown_) {
		return;
	}

	transform_.translate.x += velocity_.x * deltaTime;
	transform_.translate.z += velocity_.z * deltaTime;

	// 摩擦による減速
	const float damping = std::min(GetFriction() * deltaTime, 1.0f);
	velocity_.x = MathUtility::Lerp(velocity_.x, 0.0f, damping);
	velocity_.z = MathUtility::Lerp(velocity_.z, 0.0f, damping);

	// 十分減速したら停止扱いにして泡を発生させる
	if (std::abs(velocity_.x) < 0.1f && std::abs(velocity_.z) < 0.1f) {
		velocity_ = {0.0f, 0.0f, 0.0f};
		isThrown_ = false;

		StartBubble();
	}
}

void Soap::UpdateCollision() {
	Vector3 pos = transform_.translate;
	collision_.max = {pos.x + halfSize_.x, pos.y, pos.z + halfSize_.z};
	collision_.min = {pos.x - halfSize_.x, pos.y, pos.z - halfSize_.z};
}

void Soap::UpdateBubble(float deltaTime) {
	// エフェクトは泡の効果が切れた後も、残った粒が消えるまで更新する
	for (auto& particle : bubbleEffect_) {
		particle->Update();
	}
	std::erase_if(bubbleEffect_, [](const std::unique_ptr<TinyEngine::Particle>& p) { return p->IsFinished(); });

	if (!isBubbleActive_) {
		return;
	}

	bubbleTimer_.Update(deltaTime);
	if (bubbleTimer_.IsEnd()) {
		isBubbleActive_ = false;
		bubbleMarker_.reset();
	}
}

void Soap::Grab() {
	velocity_ = {0.0f, 0.0f, 0.0f};
	isThrown_ = false;
	StopBubble(); // 持ち上げたら泡は消す
}

void Soap::Stop() {
	transform_.translate = prevPos_;
	velocity_ = {0.0f, 0.0f, 0.0f};
	isThrown_ = false;

	StartBubble();
}

bool Soap::ConsumeJustBroken() {
	bool result = justBroken_;
	justBroken_ = false;
	return result;
}

void Soap::StartBubble() {
	if (!isBroken_) {
		justBroken_ = true;
	}

	isBroken_ = true;
	bubbleDuration_ = GetSoapConfig().Get().bubbleDuration;
	isBubbleActive_ = true;
	bubbleTimer_.Initialize(bubbleDuration_);
	SpawnBubbleEffect(bubbleDuration_);
}

void Soap::StopBubble() {
	isBubbleActive_ = false;
	bubbleMarker_.reset();
	bubbleEffect_.clear(); // 掴まれた・投げ直された時は余韻も含めて即消す
}

void Soap::SpawnBubbleEffect(float duration) {
	bubbleEffect_.clear();

	// 球の半径と漂う分だけ内側で発生させ、判定の外周を隠さない
	EffectBuilder::SpawnOptions opt;
	constexpr float inset = 0.85f;
	opt.extent = Vector3{bubbleHalfSize_.x * inset, 0.0f, bubbleHalfSize_.z * inset};

	EffectLibrary::Get().Spawn(ctx_, "SoapBubble", transform_.translate, bubbleEffect_, opt);

	// 発生を止めるタイミングは泡の持続時間に合わせる
	for (auto& particle : bubbleEffect_) {
		particle->SetEmitMode(false, duration);
	}
}

void Soap::OnCollisionEnter(const CollisionEvent& event, const CollisionContext&) {
	switch (event.other.GetTag()) {
	case CollisionTag::Wall:
	case CollisionTag::Barricade:
	case CollisionTag::Glass:
	case CollisionTag::Cage:
	case CollisionTag::Door:
		if (IsThrown()) {
			Stop();
		}
		break;
	case CollisionTag::Enemy: {
		auto& enemy = static_cast<Enemy&>(event.other);
		if (enemy.IsDead() || enemy.IsDown()) {
			break;
		}
		if (event.selfPart == CollisionPart::Thrown && IsDangerous()) {
			enemy.StartDown();
			Stop();
		} else if (event.selfPart == CollisionPart::Bubble && GetIsBubbleActive()) {
			enemy.StartDown();
		}
		break;
	}
	default:
		break;
	}
}
