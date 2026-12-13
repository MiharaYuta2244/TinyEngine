#pragma once
#include "EnemyBehaviorBase.h"

/// <summary>
/// 通常の敵挙動
/// </summary>
class NormalBehavior : public EnemyBehaviorBase {
public:
#ifdef USE_IMGUI
	static void DrawSettingsImGui();
#endif

	EnemyType GetType() const override { return EnemyType::Normal; }
	int GetMaxHP() const override;

	void Shot(const ShotContext& c) override;
};
