#pragma once
#include "Vector3.h"

// 爆発範囲は床に投影した円。描画と同じ中心・半径を使う
struct BlastArea {
	Vector3 center;
	float radius;

	bool Contains(const Vector3& point) const {
		const float dx = point.x - center.x;
		const float dz = point.z - center.z;
		return radius > 0.0f && dx * dx + dz * dz <= radius * radius;
	}
};
