#pragma once

// 全ステージで共有するプレイヤーと敵の調整値
class GameplayTuning {
public:
	struct Player {
		float walkSpeed = 7.0f;
		float runSpeed = 9.0f;
		float dashSpeed = 11.0f;
		float grabRange = 3.5f;
		float holdOffset = 1.5f;
	};

	struct Enemy {
		float aimSpreadDegrees = 12.0f;
		float heldShotDelay = 0.9f;
		float thrownHitboxScale = 1.25f;
	};

	static const GameplayTuning& Get();

	Player player;
	Enemy enemy;

#ifdef USE_IMGUI
	static void DrawImGui();
#endif

private:
	GameplayTuning();

	static GameplayTuning& Instance();
	bool Load();

#ifdef USE_IMGUI
	bool Save() const;
#endif

	const char* status_ = "Using defaults.";
};
