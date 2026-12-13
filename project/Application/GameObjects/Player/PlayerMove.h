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
	void StartShove(Vector2 forward);
	void UpdateShove(Transform& transform, float deltaTime);
	void CancelShove() { shoveRemaining_ = 0.0f; }

	// 速度の取得
	Vector2 GetVelocity() const { return velocity_; }

	// 速度をリセットする関数
	void ResetVelocity() { velocity_ = {0.0f, 0.0f}; }

private:
	// 移動速度
	Vector2 velocity_ = {0.0f, 0.0f};
	Vector2 shoveDisplacement_{};
	float shoveRemaining_ = 0.0f;
};
