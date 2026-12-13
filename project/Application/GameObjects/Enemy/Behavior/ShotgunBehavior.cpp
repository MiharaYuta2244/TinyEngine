#include "ShotgunBehavior.h"
#include "GameObjects/Enemy/EnemySettingsMigration.h"
#include "Utility/GameplayTuning.h"

namespace {
struct ShotgunSettings {
	int maxHP = 2;
	float shotgunPelletSpreadDegrees = 15.0f;
};

constexpr TuningJson::Field<ShotgunSettings> kFields[] = {
	{"maxHP", "HP (next spawn)", &ShotgunSettings::maxHP, 1, 20},
	{"shotgunPelletSpreadDegrees", "Pellet Spread (deg)", &ShotgunSettings::shotgunPelletSpreadDegrees, 0.0f, 45.0f},
};

auto& GetShotgunConfig() {
	static TuningJson::Config config("GameplayTuning/ShotgunEnemy.json", kFields, [] { return ReadLegacyEnemySettings("shotgun"); });
	return config;
}
} // namespace

#ifdef USE_IMGUI
void ShotgunBehavior::DrawSettingsImGui() {
	GetShotgunConfig().DrawImGui("Shotgun Enemy");
}
#endif

void ShotgunBehavior::Shot(const ShotContext& c) {
	const float spread = GetShotgunConfig().Get().shotgunPelletSpreadDegrees;
	for (int i = -1; i <= 1; ++i) {
		FireBullet(c, MathUtility::DegreeToRadian(i * spread));
	}
}

int ShotgunBehavior::GetMaxHP() const { return GetShotgunConfig().Get().maxHP; }
