#pragma once
#include "EnemyBehaviorBase.h"

/// <summary>
/// ショットガンタイプの敵挙動
/// </summary>
class ShotgunBehavior : public EnemyBehaviorBase {
public:
#ifdef USE_IMGUI
	static void DrawSettingsImGui();
#endif

	EnemyType GetType() const override { return EnemyType::Shotgun; }
	int GetMaxHP() const override;
	void Shot(const ShotContext& c) override;
};
