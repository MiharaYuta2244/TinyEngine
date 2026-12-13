#pragma once

struct PlayerSettings {
	static constexpr float kMaxHP = 3.0f;

	float walkSpeed = 7.0f;
	float runSpeed = 9.0f;
	float dashSpeed = 11.0f;
	float punchStepDistance = 0.5f;
	float grabRange = 3.5f;
	float holdOffset = 1.5f;
	float rotationSpeed = 5.0f;
	float heldRotationMultiplier = 1.0f;
	float heldMoveMultiplier = 0.3f;
	float initialHP = 1.0f;
	float invincibleDuration = 1.0f;

	static const PlayerSettings& Get();

#ifdef USE_IMGUI
	static void DrawImGui();
#endif
};
