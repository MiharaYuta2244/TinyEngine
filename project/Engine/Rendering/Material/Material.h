#pragma once
#include "Matrix4x4.h"
#include "Vector3.h"
#include "Vector4.h"
#include <widemath.h>

/// <summary>
/// GPUに送るマテリアルの構造体
/// </summary>
struct Material {
	Vector4 color;
	Matrix4x4 uvTransform;
	int32_t enableLighting;
	int32_t enableFoging;
	float shininess;
	float envScale;
	float time;
	int32_t enableNoise;
	int32_t enableLaser;
	float chargeProgress;
	int32_t enableWallPattern = 0;
	int32_t useTintedChargeWarning = 0;
	float hitFlash = 0.0f;
	float woundCount = 0.0f;
	Vector4 woundOriginYaw{};
	int32_t silhouette = 0;
	Vector3 laserVector{};
	Vector4 laserOriginRadius{};
};
