#include "PlayerMove.h"
#include "PlayerSettings.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr float kShoveDuration = 0.12f;
}

void PlayerMove::StartShove(Vector2 forward) {
	const float distance = PlayerSettings::Get().punchStepDistance;
	shoveDisplacement_ = {forward.x * distance, forward.y * distance};
	shoveRemaining_ = kShoveDuration;
}

void PlayerMove::UpdateShove(Transform& transform, float deltaTime) {
	if (shoveRemaining_ <= 0.0f) {
		return;
	}

	// 残り距離の差分だけを加算し、衝突で押し戻された分は次フレームに持ち越さない
	const float before = shoveRemaining_ / kShoveDuration;
	shoveRemaining_ = std::max(0.0f, shoveRemaining_ - deltaTime);
	const float after = shoveRemaining_ / kShoveDuration;
	const float fraction = before * before - after * after;
	transform.translate.x += shoveDisplacement_.x * fraction;
	transform.translate.z += shoveDisplacement_.y * fraction;
}

void PlayerMove::Update(Transform* transform, Vector2 inputDir, Vector2 aimDir, float deltaTime, float speedMultiplier, bool isHoldingEnemy) {
	Vector3& rotate = transform->rotate;

	// 入力ベクトルの長さを取得
	float inputLength = std::sqrt(inputDir.x * inputDir.x + inputDir.y * inputDir.y);
	bool hasInput = (inputLength > 0.1f); // デッドゾーン

	// Rスティックベクトルの長さを取得
	float aimLength = std::sqrt(aimDir.x * aimDir.x + aimDir.y * aimDir.y);
	bool hasAimInput = (aimLength > 0.1f);

	// 移動速度の計算
	const auto& tuning = PlayerSettings::Get();
	float moveSpeed = 0.0f;
	if (inputLength > 0.8f) {
		moveSpeed = tuning.dashSpeed;
	} else if (inputLength > 0.4f) {
		moveSpeed = tuning.runSpeed;
	} else if (hasInput) {
		moveSpeed = tuning.walkSpeed;
	}

	// 入力方向をそのフレームの移動速度に反映する
	if (hasInput) {
		const float velocityScale = moveSpeed * speedMultiplier / inputLength;
		velocity_ = {inputDir.x * velocityScale, inputDir.y * velocityScale};
	} else {
		ResetVelocity();
	}

	float rotSpeed = tuning.rotationSpeed;
	if (isHoldingEnemy) {
		rotSpeed *= tuning.heldRotationMultiplier;
	}

	// 回転処理
	if (hasAimInput) {
		Vector2 aimNorm = {aimDir.x / aimLength, aimDir.y / aimLength};
		float targetAngle = std::atan2(aimNorm.x, aimNorm.y);
		float diff = targetAngle - rotate.y;

		const float kPi = std::numbers::pi_v<float>;
		while (diff < -kPi) {
			diff += 2.0f * kPi;
		}
		while (diff > kPi) {
			diff -= 2.0f * kPi;
		}

		rotate.y += diff * rotSpeed * deltaTime;
	} else if (hasInput) {
		Vector2 dir = {inputDir.x / inputLength, inputDir.y / inputLength};
		float targetAngle = std::atan2(dir.x, dir.y);
		float diff = targetAngle - rotate.y;

		const float kPi = std::numbers::pi_v<float>;
		while (diff < -kPi) {
			diff += 2.0f * kPi;
		}
		while (diff > kPi) {
			diff -= 2.0f * kPi;
		}

		rotate.y += diff * rotSpeed * deltaTime;
	}

	// 位置更新
	transform->translate.x += velocity_.x * deltaTime;
	transform->translate.z += velocity_.y * deltaTime;
}
