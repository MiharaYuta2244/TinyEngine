#pragma once
#include "Transform.h"
#include "Vector2.h"

/// <summary>
/// プレイヤーの移動処理をまとめたクラス
/// </summary>
class PlayerMove {
public:
	// 更新処理
	void Update(Transform* transform, Vector2 inputDir, Vector2 aimDir, float deltaTime, float speedMultiplier = 1.0f, bool isHoldingEnemy = false);

	// 速度の取得
	Vector2 GetVelocity() const { return velocity_; }

	// 速度をリセットする関数
	void ResetVelocity() { velocity_ = {0.0f, 0.0f}; }

private:
	// 回転スピード
	float rotationSpeed_ = 5.0f;
	float rotateMultiplier_ = 1.0f;

	// 移動速度
	Vector2 velocity_ = {0.0f, 0.0f};
};
