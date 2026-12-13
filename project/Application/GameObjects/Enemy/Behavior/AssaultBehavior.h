#pragma once
#include "EnemyBehaviorBase.h"

/// <summary>
/// アサルトタイプの敵挙動
/// </summary>
class AssaultBehavior : public EnemyBehaviorBase {
public:
#ifdef USE_IMGUI
	static void DrawSettingsImGui();
#endif

	EnemyType GetType() const override { return EnemyType::Assault; }
	int GetMaxHP() const override;
	float GetShotInterval() const override;
	float GetFirstShotInterval() const override { return IEnemyBehavior::GetShotInterval(); }
	void Shot(const ShotContext& c) override;
	float GetHoldBurstDuration() const override;
	float GetHoldBurstInterval() const override;
};
