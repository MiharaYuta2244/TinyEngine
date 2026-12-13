#pragma once
#include "Vector4.h"
#include "Matrix4x4.h"
#include <cstdint>

struct ParticleMaterial {
	Vector4 color;
	Matrix4x4 uvTransform;
	float alphaCutoff;
	std::int32_t replaceRgb = 0;
	std::int32_t areaShape = 0;
	float areaRemaining = 0.0f;
};
