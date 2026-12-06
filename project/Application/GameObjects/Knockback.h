#pragma once
#include "MathOperator.h"
#include "MathUtility.h"
#include <algorithm>
#include <cmath>

namespace Knockback {
inline constexpr float kPower = 100.0f;
inline constexpr float kFriction = 7.0f;
inline constexpr float kStopSpeed = 0.1f;

inline Vector3 Advance(Vector3& velocity, float friction, float deltaTime) {
	const Vector3 displacement{velocity.x * deltaTime, 0.0f, velocity.z * deltaTime};
	const float damping = std::min(friction * deltaTime, 1.0f);
	velocity.x = MathUtility::Lerp(velocity.x, 0.0f, damping);
	velocity.z = MathUtility::Lerp(velocity.z, 0.0f, damping);

	if (std::abs(velocity.x) < kStopSpeed && std::abs(velocity.z) < kStopSpeed) {
		velocity = {};
	}

	return displacement;
}
}
