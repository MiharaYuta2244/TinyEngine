#include "AssaultBehavior.h"
#include "GameObjects/Enemy/EnemySettingsMigration.h"
#include "Utility/GameplayTuning.h"
#include "Random.h"

namespace {
struct AssaultSettings {
	int maxHP = 1;
	float assaultShotInterval = 0.4f;
	float assaultHoldBurstDuration = 1.5f;
	float assaultHoldBurstInterval = 0.4f;
};

constexpr TuningJson::Field<AssaultSettings> kFields[] = {
	{"maxHP", "HP (next spawn)", &AssaultSettings::maxHP, 1, 20},
	{"assaultShotInterval", "Follow-up Shot Interval (s)", &AssaultSettings::assaultShotInterval, 0.05f, 10.0f},
	{"assaultHoldBurstDuration", "Held Burst Duration (s)", &AssaultSettings::assaultHoldBurstDuration, 0.0f, 10.0f},
	{"assaultHoldBurstInterval", "Held Burst Interval (s)", &AssaultSettings::assaultHoldBurstInterval, 0.05f, 5.0f},
};

auto& GetAssaultConfig() {
	static TuningJson::Config config("GameplayTuning/AssaultEnemy.json", kFields, [] { return ReadLegacyEnemySettings("assault"); });
	return config;
}
} // namespace

#ifdef USE_IMGUI
void AssaultBehavior::DrawSettingsImGui() {
	GetAssaultConfig().DrawImGui("Assault Enemy");
}
#endif

void AssaultBehavior::Shot(const ShotContext& c) {
	FireBullet(c, MathUtility::DegreeToRadian(RandomUtils::RangeFloat(-20.0f, 20.0f)));
}

int AssaultBehavior::GetMaxHP() const { return GetAssaultConfig().Get().maxHP; }

float AssaultBehavior::GetShotInterval() const { return GetAssaultConfig().Get().assaultShotInterval; }

float AssaultBehavior::GetHoldBurstDuration() const { return GetAssaultConfig().Get().assaultHoldBurstDuration; }

float AssaultBehavior::GetHoldBurstInterval() const { return GetAssaultConfig().Get().assaultHoldBurstInterval; }
