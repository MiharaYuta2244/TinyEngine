#include "PlayerHealth.h"
#include "PlayerSettings.h"
#include "ImGuiManager.h"

void PlayerHealth::Initialize(float maxHP, float initialHP) {
	// HPの設定
	maxHP_ = maxHP;
	hp_ = initialHP;
}

void PlayerHealth::Update(float deltaTime) {
	// 無敵タイマー更新
	if (isInvincible_) {
		invincibleTimer_.Update(deltaTime);
	}

	// 無敵時間が終了したらフラグを下す
	if (invincibleTimer_.IsEnd()) {
		isInvincible_ = false;
	}
}

void PlayerHealth::Damage(float value) {
	if (isInvincible_) {
		return;
	}

	// ダメージ処理
	hp_ -= value;

	const float duration = PlayerSettings::Get().invincibleDuration;
	isInvincible_ = duration > 0.0f;
	invincibleTimer_.Initialize(duration);
}

void PlayerHealth::Heal(float value) {
	hp_ += value;
	hp_ = std::min(hp_, maxHP_);
}

void PlayerHealth::AllHeal() {
	// HP全回復
	hp_ = maxHP_;
}

bool PlayerHealth::IsDead() const {
	if (hp_ <= 0.0f) {
		return true;
	}

	return false;
}
