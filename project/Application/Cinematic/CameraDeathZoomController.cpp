#include "CameraDeathZoomController.h"
#include "Easing.h"
#include "MathUtility.h"
#include <algorithm>
#include <numbers>

void CameraDeathZoomController::Start(const Vector3& startPos, const Vector3& startEuler, const Vector3& targetPos) {
	if (isActive_) {
		return;
	}

	// Y演出
	step_ = 0;
	changeTimer_.Initialize(changeDuration_);

	// XZ移動・回転演出
	startPos_ = startPos;
	targetPos_ = targetPos;
	startEuler_ = startEuler;
	targetEuler_ = {std::numbers::pi_v<float> / 2.0f, startEuler.y, 0.0f};
	currentEuler_ = startEuler_;
	totalElapsed_ = 0.0f;

	isActive_ = true;
}

Vector3 CameraDeathZoomController::Update(float deltaTime) {
	// 回転の補間
	totalElapsed_ += deltaTime;
	float totalDuration = static_cast<float>(maxStep_) * changeDuration_;
	float rotT = 0.0f;
	if (totalDuration > 0.0f) {
		rotT = std::clamp(totalElapsed_ / totalDuration, 0.0f, 1.0f);
	}
	float easedRotT = Easing::ApplyEasing(EaseType::EASEOUTCUBIC, rotT);

	currentEuler_.x = MathUtility::LerpAngle(startEuler_.x, targetEuler_.x, easedRotT);
	currentEuler_.y = startEuler_.y;
	currentEuler_.z = 0.0f;

	// 高さが変わるたびに、ステージ中央までの距離を等分して進む
	if (!GetIsFinished()) {
		changeTimer_.Update(deltaTime);
		if (changeTimer_.IsEnd()) {
			step_++;
			changeTimer_.Initialize(changeDuration_);
		}
	}

	const float progress = static_cast<float>(step_) / static_cast<float>(maxStep_);
	Vector3 position = MathUtility::Lerp(startPos_, targetPos_, progress);
	position.y = startPos_.y + addAmount_ * step_;
	return position;
}

void CameraDeathZoomController::Skip() {
	step_ = maxStep_;
	totalElapsed_ = static_cast<float>(maxStep_) * changeDuration_;
}