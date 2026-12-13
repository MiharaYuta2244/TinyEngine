#pragma once
#include "EngineContext.h"
#include "GameObjects/Enemy/EnemyType.h"
#include "GameObjects/Enemy/EnemySettings.h"
#include <cstdint>
#include <memory>
#include <list>

class EnemyWeaponManager;

namespace TinyEngine {
class Particle;
}

struct ShotContext {
	EngineContext* engine;
	Vector3 origin;   // 敵の座標
	Vector3 toTarget; // 発射方向
	Vector3 lastKnownPlayerPos;
	Vector3 muzzle;
	Vector3 beamDirection;
	std::uint64_t shooterId;
	bool firedWhileHeld;
	EnemyWeaponManager& weapons;
};

/// <summary>
/// 敵の挙動の基底クラス
/// </summary>
class IEnemyBehavior {
public:
	virtual ~IEnemyBehavior() = default;

	// 敵の種類Getter
	virtual EnemyType GetType() const = 0;

	// 最大HPGetter
	virtual int GetMaxHP() const = 0;

	// 弾の発射インターバルGetter
	virtual float GetShotInterval() const { return EnemySettings::Get().shotInterval; }

	// 警戒開始後、1発目だけに使う発射インターバル
	virtual float GetFirstShotInterval() const { return GetShotInterval(); }

	// 弾の発射処理
	virtual void Shot(const ShotContext& c) = 0;

	// 死亡時
	virtual void OnDeath(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<TinyEngine::Particle>>& deathEffect) {}
	virtual float GetDeathBlastRadius() const { return 0.0f; } 

	// 掴まれた時の連射時間
	virtual float GetHoldBurstDuration() const { return 0.0f; }

	// 掴まれた時の連射間隔
	virtual float GetHoldBurstInterval() const { return 0.1f; }
};
