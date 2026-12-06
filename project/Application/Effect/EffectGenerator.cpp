#include "EffectGenerator.h"
#include "ParticleModuleHeader.h"
#include "EffectLibrary.h"
#include "MathOperator.h"
#include <algorithm>

using namespace TinyEngine;

namespace {
template <class Container>
void CreateBlastEffect(EngineContext* ctx, const Vector3& center, const Vector3& footprintScale, const char* effectName, Container& container) {
	EffectBuilder::SpawnOptions footprint;
	footprint.sizeAxisScale = footprintScale;
	EffectLibrary::Get().Spawn(ctx, effectName, {center.x, 0.0f, center.z}, container, footprint);

	EffectBuilder::SpawnOptions sparks;
	sparks.speedScale = std::min(footprintScale.x, footprintScale.y);
	EffectLibrary::Get().Spawn(ctx, "BlastSparks", {center.x, std::max(center.y, 0.0f), center.z}, container, sparks);
}
} // namespace

void EffectGenerator::CreateHitEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<Particle>>& container) {
	// 火花
	auto sparks = std::make_unique<Particle>();
	sparks->Initialize(ctx, pos, "white.png", std::make_unique<HitSparkModule>(), nullptr, ParticleMeshType::Square);
	sparks->SetEmitMode(false, 0.05f);
	sparks->SetEmitterParam(50, 0.01f);
	container.push_back(std::move(sparks));

	// 中心の閃光フラッシュ
	auto flash = std::make_unique<Particle>();
	flash->Initialize(ctx, pos, "AttractEffect.png", std::make_unique<HitFlashModule>(), nullptr, ParticleMeshType::Square);
	flash->SetEmitMode(false, 0.05f);
	flash->SetEmitterParam(4, 0.01f);
	container.push_back(std::move(flash));

	// 拡散する衝撃波リング
	auto ringWave = std::make_unique<Particle>();
	ringWave->Initialize(ctx, pos, "gradationLine.png", std::make_unique<HitRingModule>(Vector4(1.0f, 0.3f, 0.0f, 0.8f), 5.0f), nullptr, ParticleMeshType::Cylinder);
	ringWave->SetEmitMode(false, 0.05f);
	ringWave->SetEmitterParam(1, 0.01f);
	container.push_back(std::move(ringWave));
}

void EffectGenerator::CreateMuzzleFlash(EngineContext* ctx, const Vector3& pos, const Vector3& direction, std::vector<std::unique_ptr<Particle>>& container) {
	// 閃光
	auto flash = std::make_unique<Particle>();
	flash->Initialize(ctx, pos, "AttractEffect.png", std::make_unique<MuzzleFlashModule>(), nullptr, ParticleMeshType::Square);
	flash->SetEmitMode(false, 0.05f);
	flash->SetEmitterParam(1, 0.01f);
	container.push_back(std::move(flash));

	// 火花
	auto sparks = std::make_unique<Particle>();
	sparks->Initialize(ctx, pos, "white.png", std::make_unique<MuzzleSparkModule>(direction), nullptr, ParticleMeshType::Square);
	sparks->SetEmitMode(false, 0.05f);
	sparks->SetEmitterParam(10, 0.01f);
	container.push_back(std::move(sparks));

	// 煙
	auto smoke = std::make_unique<Particle>();
	smoke->Initialize(ctx, pos, "Dust.png", std::make_unique<MuzzleSmokeModule>(direction), nullptr, ParticleMeshType::Square);
	smoke->SetEmitMode(false, 0.05f);
	smoke->SetEmitterParam(3, 0.01f);
	container.push_back(std::move(smoke));
}

void EffectGenerator::CreateEnemyDeathEffect(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<Particle>>& container) {
	// 火花
	auto sparks = std::make_unique<Particle>();
	sparks->Initialize(ctx, pos, "white.png", std::make_unique<HitSparkModule>(), nullptr, ParticleMeshType::Square);
	sparks->SetEmitMode(false, 0.05f);
	sparks->SetEmitterParam(50, 0.01f);
	container.push_back(std::move(sparks));

	// 中心フラッシュ
	auto flash = std::make_unique<Particle>();
	flash->Initialize(ctx, pos, "AttractEffect.png", std::make_unique<HitFlashModule>(), nullptr, ParticleMeshType::Square);
	flash->SetEmitMode(false, 0.05f);
	flash->SetEmitterParam(4, 0.01f);
	container.push_back(std::move(flash));

	// 拡散する衝撃波リング
	auto ringWave = std::make_unique<Particle>();
	ringWave->Initialize(ctx, pos, "gradationLine.png", std::make_unique<HitRingModule>(Vector4(1.0f, 0.3f, 0.0f, 0.8f), 5.0f), nullptr, ParticleMeshType::Cylinder);
	ringWave->SetEmitMode(false, 0.05f);
	ringWave->SetEmitterParam(1, 0.01f);
	container.push_back(std::move(ringWave));
}

void EffectGenerator::CreateHealEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<TinyEngine::Particle>>& container){
	// 上昇する十字パーティクル
	auto cross = std::make_unique<Particle>();
	cross->Initialize(ctx, pos, "Cross.png", std::make_unique<HealCrossModule>(), nullptr, ParticleMeshType::Square);
	cross->SetEmitMode(false, 0.05f);
	cross->SetEmitterParam(15, 0.01f);
	container.push_back(std::move(cross));

	// 上昇するスフィアパーティクル
	auto sphere = std::make_unique<Particle>();
	sphere->Initialize(ctx, pos, "white.png", std::make_unique<HealSphereModule>(), nullptr, ParticleMeshType::Square);
	sphere->SetEmitMode(false, 0.05f);
	sphere->SetEmitterParam(30, 0.01f);
	container.push_back(std::move(sphere));

	// 上昇するスラッシュパーティクル
	auto slash = std::make_unique<Particle>();
	slash->Initialize(ctx, pos, "white.png", std::make_unique<HealLineModule>(), nullptr, ParticleMeshType::Square);
	slash->SetEmitMode(false, 0.05f);
	slash->SetEmitterParam(10, 0.01f);
	container.push_back(std::move(slash));

	// 地面に配置するリング
	auto ringWave = std::make_unique<Particle>();
	ringWave->Initialize(ctx, pos, "gradationLine.png", std::make_unique<HitRingModule>(Vector4(0.8f, 1.0f, 0.8f, 1.0f), 3.0f), nullptr, ParticleMeshType::Cylinder);
	ringWave->SetEmitMode(false, 0.05f);
	ringWave->SetEmitterParam(1, 0.0f);
	container.push_back(std::move(ringWave));
}

void EffectGenerator::CreateTreasureChestOpenEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<Particle>>& container) {
	EffectLibrary::Get().Spawn(ctx, "TreasureChestOpen", pos, container);
}

void EffectGenerator::CreateGlassBreakEffect(EngineContext* ctx, const Vector3& pos, const Vector3& extent, std::list<std::unique_ptr<Particle>>& container) {
	// 破片の発生範囲はエミッタのscaleで指定する
	Particle::Emitter emitter{};
	emitter.transform.scale = extent;

	// 飛び散る破片
	auto shards = std::make_unique<Particle>();
	shards->Initialize(ctx, pos, "Shard.png", std::make_unique<GlassShardModule>(), &emitter, ParticleMeshType::Square);
	shards->SetEmitMode(false, 0.05f);
	shards->SetEmitterParam(60, 0.01f);
	container.push_back(std::move(shards));

	// 水色の衝撃波リング
	auto ring = std::make_unique<Particle>();
	ring->Initialize(ctx, pos, "gradationLine.png", std::make_unique<HitRingModule>(Vector4(0.6f, 0.9f, 1.0f, 0.8f), 3.0f), nullptr, ParticleMeshType::Cylinder);
	ring->SetEmitMode(false, 0.05f);
	ring->SetEmitterParam(1, 0.01f);
	container.push_back(std::move(ring));
}

void EffectGenerator::CreateBomberExplosionEffect(EngineContext* ctx, const Vector3& pos, float radius, std::list<std::unique_ptr<Particle>>& container) {
	CreateBlastEffect(ctx, pos, {radius, radius, 1.0f}, "BomberBlast", container);
}

void EffectGenerator::CreateBombExplosionEffect(EngineContext* ctx, const AABB& bounds, std::vector<std::unique_ptr<Particle>>& container) {
	const Vector3 center = (bounds.min + bounds.max) * 0.5f;
	const Vector3 halfSize = (bounds.max - bounds.min) * 0.5f;
	CreateBlastEffect(ctx, center, {halfSize.x, halfSize.z, 1.0f}, "BombBlast", container);
}

void EffectGenerator::CreateSoapBreakEffect(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<Particle>>& container) {
	// 飛び散る木の破片
	auto shards = std::make_unique<Particle>();
	shards->Initialize(ctx, pos, "white.png", std::make_unique<WoodShardModule>(), nullptr, ParticleMeshType::Square);
	shards->SetEmitMode(false, 0.05f);
	shards->SetEmitterParam(25, 0.01f);
	container.push_back(std::move(shards));

	// 破壊時の土煙
	auto dust = std::make_unique<Particle>();
	dust->Initialize(ctx, pos, "Dust.png", std::make_unique<DustModule>(), nullptr, ParticleMeshType::Square);
	dust->SetEmitMode(false, 0.05f);
	dust->SetEmitterParam(6, 0.01f);
	container.push_back(std::move(dust));
}
