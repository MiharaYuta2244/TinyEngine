#include "GameObjects/PlayTestConfig.h"
#include "TreasureChest.h"
#include "Collision.h"
#include "Effect/EffectGenerator.h"
#include "GameObjects/Player/Player.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "ModelManager.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr float kRewardFlightDuration = 0.8f;
constexpr float kRewardCollisionDelay = 0.2f;
constexpr float kRewardCollisionStep = 0.05f;
constexpr float kRewardRadius = 1.0f;
constexpr float kRewardLifetime = 5.0f;
constexpr float kRewardBlinkDuration = 1.0f;
constexpr float kRewardBlinkPeriod = 0.25f;

// 障害物に当たらなかった場合の水平飛距離
constexpr float kVestLaunchDistance = 4.0f; // 服
constexpr float kHatLaunchDistance = 4.0f;  // 帽子
constexpr float kRewardArcHeight = 1.6f;
constexpr Vector3 kRewardExtent{kRewardRadius, kRewardRadius, kRewardRadius};

AABB RewardBounds(const Vector3& center) { return {center - kRewardExtent, center + kRewardExtent}; }
} // namespace

void TreasureChest::Initialize(EngineContext* ctx, const Transform& transform) {
	ctx_ = ctx;
	transform_ = transform;
	isOpen_ = false;
	reward_.reset();
	openEffects_.clear();
	render_.Initialize(ctx, "TreasureChest.obj");
	Update(0.0f);
}

void TreasureChest::Update(float deltaTime) {
	UpdateCollision();
	render_.Update(transform_);

	if (reward_) {
		reward_->age += deltaTime;
		if (reward_->age >= kRewardLifetime) {
			reward_.reset();
		}
	}

	for (auto& effect : openEffects_) {
		effect->Update();
	}
	std::erase_if(openEffects_, [](const auto& effect) { return effect->IsFinished(); });
}

void TreasureChest::Draw() {
	outline_.Apply(render_, !IsOpen());
	render_.Draw();

	if (GetVisibleRewardPosition()) {
		outline_.Apply(reward_->render, true);
		reward_->render.Draw();
	}
}

const Vector3* TreasureChest::GetVisibleRewardPosition() const {
	if (!reward_) {
		return nullptr;
	}

	const float blinkAge = reward_->age - (kRewardLifetime - kRewardBlinkDuration);
	const bool visible = blinkAge < 0.0f || std::fmod(blinkAge, kRewardBlinkPeriod) >= kRewardBlinkPeriod * 0.5f;
	return visible ? &reward_->center : nullptr;
}

void TreasureChest::DrawOpenEffect() {
	for (auto& effect : openEffects_) {
		effect->Draw();
	}
}

void TreasureChest::Open(Player& player, bool hasStageVest) {
	if (isOpen_ || player.IsDead()) {
		return;
	}

	isOpen_ = true;
	render_.SetModel("TreasureChestOpen.obj");
	render_.Update(transform_);
	const Vector3 effectPosition = transform_.translate + collision_.orientations[1] * (0.15f * transform_.scale.y);
	EffectGenerator::CreateTreasureChestOpenEffect(ctx_, effectPosition, openEffects_);

	// 服が落ちている間は、まだ拾っていなくても帽子を出す
	const float hp = player.GetCurrentHP();
	if (hp < player.GetMaxHP()) {
		LaunchReward(hp >= 2.0f || hasStageVest, player.GetPosition(), effectPosition);
		reward_->playtestChest = Playtest::log.OpenChest(true);
	} else {
		Playtest::log.OpenChest(false);
	}
}

void TreasureChest::LaunchReward(bool isHat, const Vector3& playerPosition, const Vector3& launchPosition) {
	const std::string modelName = isHat ? "PlayerHealthHat.obj" : "PlayerHealthVest.gltf";
	auto& reward = reward_.emplace();
	reward.isHat = isHat;
	reward.render.Initialize(ctx_, modelName);

	if (isHat) {
		reward.render.SetColor({1.0f, 0.78f, 0.36f, 1.0f});
	}

	// モデル原点に関係なく、回転中もモデル全体が判定範囲に収まるようにする
	const auto* model = ctx_->modelManager->FindModel(modelName);
	const auto& bounds = model->GetLocalBounds();
	auto root = model->GetModelData().rootNode.localMatrix;
	Vector3 localCenter = (bounds.min + bounds.max) * 0.5f;
	reward.modelCenter = MathUtility::Transform(localCenter, root);
	float radius = 0.0f;

	for (int corner = 0; corner < 8; ++corner) {
		Vector3 point{
		    (corner & 1) ? bounds.max.x : bounds.min.x,
		    (corner & 2) ? bounds.max.y : bounds.min.y,
		    (corner & 4) ? bounds.max.z : bounds.min.z,
		};
		const Vector3 offset = MathUtility::Transform(point, root) - reward.modelCenter;
		radius = std::max(radius, MathUtility::Length(offset));
	}

	reward.scale = kRewardRadius / std::max(radius, 0.001f);

	Vector3 direction = launchPosition - playerPosition;
	direction.y = 0.0f;

	if (MathUtility::LengthSquared(direction) < 0.0001f) {
		direction = {std::sin(transform_.rotate.y), 0.0f, std::cos(transform_.rotate.y)};
	}

	const float launchDistance = isHat ? kHatLaunchDistance : kVestLaunchDistance;
	reward.velocity = MathUtility::Normalize(direction) * (launchDistance / kRewardFlightDuration);
	reward.center = launchPosition;
	reward.launchHeight = launchPosition.y;
	reward.launchYaw = transform_.rotate.y;
	UpdateRewardRender();
}

void TreasureChest::UpdateReward(float deltaTime, std::span<const AABB> obstacles, Player& player, const AABB& playerBounds) {
	if (!reward_) {
		return;
	}

	auto& reward = *reward_;
	if (reward.justLaunched) {
		reward.justLaunched = false;
		return;
	}

	const float end = std::min(reward.elapsed + deltaTime, std::max(kRewardFlightDuration, kRewardCollisionDelay));
	if (reward.elapsed < kRewardCollisionDelay) {
		AdvanceReward(std::min(kRewardCollisionDelay, end));
	}

	if (reward.elapsed >= kRewardCollisionDelay) {
		ResolveRewardObstacles(obstacles);
		if (TryCollectReward(player, playerBounds)) {
			return;
		}

		// 飛距離を伸ばしても壁をすり抜けないよう、移動量と時間の両方で刻みを制限する
		const float speed = MathUtility::Length(reward.velocity);
		const float collisionStep = speed > 0.0f ? std::min(kRewardCollisionStep, kRewardRadius / speed) : kRewardCollisionStep;
		while (reward.elapsed < end) {
			AdvanceReward(std::min(end, reward.elapsed + collisionStep));
			ResolveRewardObstacles(obstacles);
			if (TryCollectReward(player, playerBounds)) {
				return;
			}
		}
	}

	UpdateRewardRender();
}

void TreasureChest::AdvanceReward(float elapsed) {
	auto& reward = *reward_;
	const float step = std::min(elapsed, kRewardFlightDuration) - std::min(reward.elapsed, kRewardFlightDuration);
	reward.center += reward.velocity * step;
	reward.elapsed = elapsed;

	const float progress = std::min(elapsed / kRewardFlightDuration, 1.0f);
	reward.center.y = std::lerp(reward.launchHeight, kRewardRadius, progress) + 4.0f * kRewardArcHeight * progress * (1.0f - progress);
}

void TreasureChest::ResolveRewardObstacles(std::span<const AABB> obstacles) {
	auto& reward = *reward_;

	// 角での押し戻しが隣の障害物へ入った場合も再判定する
	for (int pass = 0; pass < 4; ++pass) {
		bool displaced = false;

		for (const auto& obstacle : obstacles) {
			const Vector3 pushback = Collision::CalculatePushbackXZ(RewardBounds(reward.center), obstacle);

			if (pushback.x == 0.0f && pushback.z == 0.0f) {
				continue;
			}

			reward.center += pushback;

			if (pushback.x * reward.velocity.x < 0.0f) {
				reward.velocity.x = 0.0f;
			}

			if (pushback.z * reward.velocity.z < 0.0f) {
				reward.velocity.z = 0.0f;
			}

			displaced = true;
		}

		if (!displaced) {
			break;
		}
	}
}

void TreasureChest::UpdateRewardRender() {
	auto& reward = *reward_;
	const float progress = std::min(reward.elapsed / kRewardFlightDuration, 1.0f);
	const float spin = 2.0f * std::numbers::pi_v<float> * progress;
	Transform pose{
	    {reward.scale, reward.scale, reward.scale},
        {spin, reward.launchYaw + spin, 0.0f},
        {}
    };
	auto pivotTransform = MathUtility::MakeAffineMatrix(pose.scale, pose.rotate, {});
	pose.translate = reward.center - MathUtility::Transform(reward.modelCenter, pivotTransform);
	reward.render.Update(pose);
}

bool TreasureChest::TryCollectReward(Player& player, const AABB& playerBounds) {
	if (player.IsDead() || player.GetCurrentHP() >= player.GetMaxHP() || !Collision::Intersect(playerBounds, RewardBounds(reward_->center))) {
		return false;
	}

	Playtest::log.Event("pickup", reward_->playtestChest);
	player.Heal(1.0f, false);
	reward_.reset();
	return true;
}

void TreasureChest::UpdateCollision() {
	const auto rotation = MathUtility::MakeAffineMatrix({1, 1, 1}, transform_.rotate, {});
	for (int axis = 0; axis < 3; ++axis) {
		collision_.orientations[axis] = {rotation.m[axis][0], rotation.m[axis][1], rotation.m[axis][2]};
	}

	collision_.center = transform_.translate - collision_.orientations[1] * (0.225f * transform_.scale.y);
	collision_.size = {
	    0.46f * std::abs(transform_.scale.x),
	    0.275f * std::abs(transform_.scale.y),
	    0.31f * std::abs(transform_.scale.z),
	};

	const Vector3 right = collision_.orientations[0] * collision_.size.x;
	const Vector3 up = collision_.orientations[1] * collision_.size.y;
	const Vector3 forward = collision_.orientations[2] * collision_.size.z;
	const Vector3 extent = {
	    std::abs(right.x) + std::abs(up.x) + std::abs(forward.x),
	    std::abs(right.y) + std::abs(up.y) + std::abs(forward.y),
	    std::abs(right.z) + std::abs(up.z) + std::abs(forward.z),
	};

	aabbForGizmo_ = {collision_.center - extent, collision_.center + extent};
}
