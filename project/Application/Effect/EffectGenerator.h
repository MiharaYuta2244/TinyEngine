#pragma once
#include "Collision/BlastArea.h"
#include "Particle.h"
#include <list>
#include <memory>
#include <vector>

class EffectGenerator {
public:
	// 床の範囲表示。外周は固定し、残り時間を内周の目盛りで表示する。
	static void DrawArea(
	    EngineContext* ctx, std::unique_ptr<TinyEngine::Particle>& marker, TinyEngine::Particle::AreaShape shape, const Vector3& center, const Vector3& halfSize, const Vector4& tint, float remaining);

	// ヒットエフェクトの生成
	static void CreateHitEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<TinyEngine::Particle>>& container);

	// マズルフラッシュの生成
	static void CreateMuzzleFlash(EngineContext* ctx, const Vector3& pos, const Vector3& direction, std::vector<std::unique_ptr<TinyEngine::Particle>>& container);

	// 敵死亡エフェクトの生成
	static void CreateEnemyDeathEffect(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<TinyEngine::Particle>>& container);

	// 回復エフェクト
	static void CreateHealEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<TinyEngine::Particle>>& container);

	// 宝箱の開封エフェクト
	static void CreateTreasureChestOpenEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<TinyEngine::Particle>>& container);

	// ガラス破壊エフェクト
	static void CreateGlassBreakEffect(EngineContext* ctx, const Vector3& pos, const Vector3& extent, std::list<std::unique_ptr<TinyEngine::Particle>>& container);

	// 爆発エフェクト
	static void CreateBomberExplosionEffect(EngineContext* ctx, const Vector3& pos, float radius, std::list<std::unique_ptr<TinyEngine::Particle>>& container);
	static void CreateBombExplosionEffect(EngineContext* ctx, const BlastArea& area, std::vector<std::unique_ptr<TinyEngine::Particle>>& container);

	// 石鹸破壊エフェクト
	static void CreateSoapBreakEffect(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<TinyEngine::Particle>>& container);
};
