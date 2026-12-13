#pragma once

struct EnemySettings {
	float aimSpreadDegrees = 12.0f;
	float heldShotDelay = 0.9f;
	float thrownHitboxScale = 1.25f;
	float postChaseTurnRadius = 8.0f;
	float visionRadius = 20.0f;
	float visionAngleDegrees = 30.0f;
	float hearingRadius = 8.0f;
	float hearingTurnSpeed = 8.0f;
	float turnSpeed = 6.0f;
	float patrolSpeed = 4.0f;
	float chaseSpeed = 10.0f;
	float lostSightDuration = 2.0f;
	float pathUpdateInterval = 0.5f;
	float shotInterval = 1.5f;
	float burnDuration = 6.0f;
	float burningSpeed = 15.0f;
	float throwPower = 100.0f;
	float throwFriction = 7.0f;
	float downDuration = 3.0f;

	static const EnemySettings& Get();

#ifdef USE_IMGUI
	static void DrawImGui();
#endif
};
