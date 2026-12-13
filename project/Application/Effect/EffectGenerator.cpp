#include "EffectGenerator.h"
#include "EffectLibrary.h"
#include "MathOperator.h"
#include <algorithm>
#include <numbers>

using namespace TinyEngine;

namespace {
template<class Container> void CreateBlastEffect(EngineContext* ctx, const BlastArea& area, const char* effectName, Container& container) {
	EffectBuilder::SpawnOptions footprint;
	const auto& center = area.center;
	footprint.sizeScale = area.radius;
	EffectLibrary::Get().Spawn(ctx, effectName, {center.x, 0.0f, center.z}, container, footprint);

	EffectBuilder::SpawnOptions sparks;
	sparks.speedScale = area.radius;
	EffectLibrary::Get().Spawn(ctx, "BlastSparks", {center.x, std::max(center.y, 0.0f), center.z}, container, sparks);
}
} // namespace

void EffectGenerator::DrawArea(EngineContext* ctx, std::unique_ptr<Particle>& marker, Particle::AreaShape shape, const Vector3& center, const Vector3& halfSize, const Vector4& tint, float remaining) {
	if (!marker) {
		marker = std::make_unique<Particle>();
		marker->Initialize(ctx, {}, "white.png", nullptr, nullptr, ParticleMeshType::Square);
		marker->SetBlendMode(ParticleBlendMode::Alpha);
	}

	Particle::RenderInstance instance{};
	instance.transform.translate = {center.x, 0.14f, center.z};
	instance.transform.rotate.x = std::numbers::pi_v<float> * 0.5f;
	instance.transform.scale = {halfSize.x, halfSize.z, 1.0f};
	instance.color = tint;
	marker->SetAreaMarker(shape, std::clamp(remaining, 0.0f, 1.0f));
	marker->SetRenderInstances({&instance, 1});
	marker->Draw();
}

void EffectGenerator::CreateHitEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<Particle>>& container) { EffectLibrary::Get().Spawn(ctx, "Hit", pos, container); }

void EffectGenerator::CreateMuzzleFlash(EngineContext* ctx, const Vector3& pos, const Vector3& direction, std::vector<std::unique_ptr<Particle>>& container) {
	EffectBuilder::SpawnOptions options;
	options.direction = direction;
	EffectLibrary::Get().Spawn(ctx, "MuzzleFlash", pos, container, options);
}

void EffectGenerator::CreateEnemyDeathEffect(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<Particle>>& container) { EffectLibrary::Get().Spawn(ctx, "EnemyDeath", pos, container); }

void EffectGenerator::CreateHealEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<TinyEngine::Particle>>& container) {
	EffectLibrary::Get().Spawn(ctx, "Heal", pos, container);
}

void EffectGenerator::CreateTreasureChestOpenEffect(EngineContext* ctx, const Vector3& pos, std::vector<std::unique_ptr<Particle>>& container) {
	EffectLibrary::Get().Spawn(ctx, "TreasureChestOpen", pos, container);
}

void EffectGenerator::CreateGlassBreakEffect(EngineContext* ctx, const Vector3& pos, const Vector3& extent, std::list<std::unique_ptr<Particle>>& container) {
	EffectBuilder::SpawnOptions options;
	options.extent = extent;
	EffectLibrary::Get().Spawn(ctx, "GlassBreak", pos, container, options);
}

void EffectGenerator::CreateBomberExplosionEffect(EngineContext* ctx, const Vector3& pos, float radius, std::list<std::unique_ptr<Particle>>& container) {
	CreateBlastEffect(ctx, {pos, radius}, "BomberBlast", container);
}

void EffectGenerator::CreateBombExplosionEffect(EngineContext* ctx, const BlastArea& area, std::vector<std::unique_ptr<Particle>>& container) { CreateBlastEffect(ctx, area, "BombBlast", container); }

void EffectGenerator::CreateSoapBreakEffect(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<Particle>>& container) { EffectLibrary::Get().Spawn(ctx, "SoapBreak", pos, container); }
