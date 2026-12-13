#pragma once
#include "EnemyBehaviorBase.h"

/// <summary>
/// 爆弾タイプの敵挙動
/// </summary>
class BomberBehavior : public EnemyBehaviorBase {
public:
#ifdef USE_IMGUI
	static void DrawSettingsImGui();
#endif

	EnemyType GetType() const override { return EnemyType::Bomber; }
	int GetMaxHP() const override;

	float GetDeathBlastRadius() const override;

	void Shot(const ShotContext& c) override;

	void OnDeath(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<TinyEngine::Particle>>& container) override;
};
