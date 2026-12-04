#include "PlayerMove.h"
#include <cmath>
#include <numbers>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

void PlayerMove::Update(Transform* transform, Vector2 inputDir, Vector2 aimDir, float deltaTime, float speedMultiplier, bool isHoldingEnemy) {
	Vector3& rotate = transform->rotate;

	// 入力ベクトルの長さを取得
	float inputLength = std::sqrt(inputDir.x * inputDir.x + inputDir.y * inputDir.y);
	bool hasInput = (inputLength > 0.1f); // デッドゾーン

	// Rスティックベクトルの長さを取得
	float aimLength = std::sqrt(aimDir.x * aimDir.x + aimDir.y * aimDir.y);
	bool hasAimInput = (aimLength > 0.1f);

	// 移動速度の計算
	float moveSpeed = 0.0f;
	if (inputLength > 0.8f) {
		moveSpeed = maxSpeedDash_;
	} else if (inputLength > 0.4f) {
		moveSpeed = maxSpeedRun_;
	} else if (hasInput) {
		moveSpeed = maxSpeedWalk_;
	}

	// 入力方向をそのフレームの移動速度に反映する
	if (hasInput) {
		const float velocityScale = moveSpeed * speedMultiplier / inputLength;
		velocity_ = {inputDir.x * velocityScale, inputDir.y * velocityScale};
	} else {
		ResetVelocity();
	}

	float rotSpeed = rotationSpeed_;
	if (isHoldingEnemy) {
		rotSpeed *= rotateMultiplier_;
	}

	// 回転処理
	if (hasAimInput) {
		Vector2 aimNorm = {aimDir.x / aimLength, aimDir.y / aimLength};
		float targetAngle = std::atan2(aimNorm.x, aimNorm.y);
		float diff = targetAngle - rotate.y;

		const float kPi = std::numbers::pi_v<float>;
		while (diff < -kPi)
			diff += 2.0f * kPi;
		while (diff > kPi)
			diff -= 2.0f * kPi;

		rotate.y += diff * rotSpeed * deltaTime;
	} else if (hasInput) {
		Vector2 dir = {inputDir.x / inputLength, inputDir.y / inputLength};
		float targetAngle = std::atan2(dir.x, dir.y);
		float diff = targetAngle - rotate.y;

		const float kPi = std::numbers::pi_v<float>;
		while (diff < -kPi)
			diff += 2.0f * kPi;
		while (diff > kPi)
			diff -= 2.0f * kPi;

		rotate.y += diff * rotSpeed * deltaTime;
	}

	// 位置更新
	transform->translate.x += velocity_.x * deltaTime;
	transform->translate.z += velocity_.y * deltaTime;

#ifdef USE_IMGUI
	ImGui::Begin("SpeedParam");
	ImGui::DragFloat("Walk", &maxSpeedWalk_, 0.01f);
	ImGui::DragFloat("Run", &maxSpeedRun_, 0.01f);
	ImGui::DragFloat("Dash", &maxSpeedDash_, 0.01f);
	ImGui::End();
#endif
}
