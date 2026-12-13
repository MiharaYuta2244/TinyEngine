#include "NormalBehavior.h"
#include "GameObjects/Enemy/EnemySettingsMigration.h"
#include "Utility/GameplayTuning.h"

namespace {
struct NormalSettings {
	int maxHP = 1;
};

constexpr TuningJson::Field<NormalSettings> kFields[] = {
	{"maxHP", "HP (next spawn)", &NormalSettings::maxHP, 1, 20},
};

auto& GetNormalConfig() {
	static TuningJson::Config config("GameplayTuning/NormalEnemy.json", kFields, [] { return ReadLegacyEnemySettings("normal"); });
	return config;
}
} // namespace

#ifdef USE_IMGUI
void NormalBehavior::DrawSettingsImGui() {
	GetNormalConfig().DrawImGui("Normal Enemy");
}
#endif

void NormalBehavior::Shot(const ShotContext& c) {
	FireBullet(c);
}

int NormalBehavior::GetMaxHP() const { return GetNormalConfig().Get().maxHP; }
