#pragma once
#include <nlohmann/json.hpp>

namespace TinyEngine {

// Particleのピクセルシェーダーのstyleと対応。Textureは通常の画像描画
enum class ParticleStyle { Texture = 0, FireArea = 1, FoamArea = 2, Bubble = 3, Flame = 4, BlastDome = 5, BlastArea = 6 };

/// <summary>
/// パーティクルのメッシュタイプ
/// </summary>
enum class ParticleMeshType {
	Square,
	Ring,
	Cylinder,
	Model,
	ThinRing,
	Bubble,
	Flame,
	BlastDome,
	BlastArea,
};

/// <summary>
/// パーティクルのブレンドモード
/// </summary>
enum class ParticleBlendMode {
	Additive,
	Alpha,
};

NLOHMANN_JSON_SERIALIZE_ENUM(
    ParticleMeshType, {
                          {ParticleMeshType::Square,   "Square"  },
                          {ParticleMeshType::Ring,     "Ring"    },
                          {ParticleMeshType::Cylinder, "Cylinder"},
                          {ParticleMeshType::Model,    "Model"   },
                          {ParticleMeshType::ThinRing, "ThinRing"},
                          {ParticleMeshType::Bubble, "Bubble"},
                          {ParticleMeshType::Flame, "Flame"},
                          {ParticleMeshType::BlastDome, "BlastDome"},
                          {ParticleMeshType::BlastArea, "BlastArea"},
})

NLOHMANN_JSON_SERIALIZE_ENUM(
    ParticleBlendMode, {
                           {ParticleBlendMode::Additive, "Additive"},
                           {ParticleBlendMode::Alpha,    "Alpha"   },
})
} // namespace TinyEngine
