#pragma once
#include "DecalManager.h"
#include "GameObjects/Enemy/VisionCone.h"
#include "GameObjects/StageObjects/Ground/Ground.h"
#include "GameObjects/StageObjects/Wall/Wall.h"
#include "Particle.h"
#include "PostEffectPipeline.h"
#include "RenderTexture.h"
#include "Sprite.h"
#include "Utility/VisualPalette.h"
#include <array>

class ColorPreviewScene {
public:
	void Initialize(EngineContext& ctx);
	void Draw(EngineContext& ctx, const VisualPalette& palette, VisualColor editedColor);
	uint32_t GetColorSrv() const;

private:
	Camera camera_;
	Ground ground_;
	Wall wall_;
	ObjectRender player_, enemy_;
	TinyEngine::VisionCone cone_;
	TinyEngine::Particle chargeParticles_, chargeCylinder_;
	TinyEngine::DecalManager blood_;
	std::array<TinyEngine::Sprite, 4> frame_;
	RenderTexture target_;
	PostEffectPipeline bloom_;
};
