#include "EffectBuilder.h"
#include "GenericModule.h"
#include "MathOperator.h"

using namespace TinyEngine;

std::vector<std::unique_ptr<Particle>> EffectBuilder::Build(EngineContext* ctx, const EffectData& data, const Vector3& pos, const SpawnOptions& opt) {
	std::vector<std::unique_ptr<Particle>> result;

	for (const EmitterData& src : data.emitters) {
		// 実行時オプションを反映するためコピーして使う
		EmitterData e = src;
		e.params.startSize.min *= opt.sizeScale;
		e.params.startSize.max *= opt.sizeScale;
		e.params.sizeAxis.x *= opt.sizeAxisScale.x;
		e.params.sizeAxis.y *= opt.sizeAxisScale.y;
		e.params.sizeAxis.z *= opt.sizeAxisScale.z;
		e.params.speed.min *= opt.speedScale;
		e.params.speed.max *= opt.speedScale;
		if (opt.extent) {
			e.extent = *opt.extent;
		}
		if (e.params.useSpawnDirection && opt.direction) {
			e.params.direction = *opt.direction;
		}

		Particle::Emitter emitter{};
		emitter.transform.scale = e.extent;
		emitter.diskXZ = e.diskXZ;

		Model* model = nullptr;
		if (e.mesh == ParticleMeshType::Model) {
			model = ctx->modelManager->FindModel(e.model);
			if (!model || !model->GetModelData().skinClusterData.empty()) {
				continue;
			}
		}

		auto particle = std::make_unique<Particle>();
		particle->Initialize(ctx, pos + e.offset, e.texture, std::make_unique<GenericModule>(e.params), &emitter, e.mesh, model);
		particle->SetBlendMode(e.blend);
		particle->SetBurst(e.burst);
		particle->SetEmitMode(e.loop, e.duration);
		particle->SetEmitterParam(e.count, e.burst ? 0.0f : e.frequency);
		result.push_back(std::move(particle));
	}
	return result;
}
