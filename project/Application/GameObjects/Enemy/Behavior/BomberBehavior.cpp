#include "BomberBehavior.h"
#include "GameObjects/Enemy/EnemySettingsMigration.h"
#include "Utility/GameplayTuning.h"
#include "Effect/EffectGenerator.h"
#include "GameObjects/Enemy/Weapon/EnemyBomb.h"
#include "GameObjects/Enemy/Weapon/EnemyWeaponManager.h"
#include <utility>

namespace {
struct BomberSettings {
	int maxHP = 1;
	float bomberGunRange = 15.0f;
	float bomberDeathBlastRadius = 5.0f;
};

constexpr TuningJson::Field<BomberSettings> kFields[] = {
	{"maxHP", "HP (next spawn)", &BomberSettings::maxHP, 1, 20},
	{"bomberGunRange", "Gun Range", &BomberSettings::bomberGunRange, 0.0f, 30.0f},
	{"bomberDeathBlastRadius", "Death Blast Radius", &BomberSettings::bomberDeathBlastRadius, 0.0f, 20.0f},
};

auto& GetBomberConfig() {
	static TuningJson::Config config("GameplayTuning/BomberEnemy.json", kFields, [] { return ReadLegacyEnemySettings("bomber"); });
	return config;
}
} // namespace

#ifdef USE_IMGUI
void BomberBehavior::DrawSettingsImGui() {
	GetBomberConfig().DrawImGui("Bomber Enemy");
}
#endif

void BomberBehavior::Shot(const ShotContext& c) {
	const float gunRange = GetBomberConfig().Get().bomberGunRange;
	float distSq = c.toTarget.x * c.toTarget.x + c.toTarget.z * c.toTarget.z;
	if (distSq <= gunRange * gunRange) {
		FireBullet(c);
	} else {
		auto bomb = std::make_unique<EnemyBomb>();
		bomb->Initialize(c.engine, c.origin, c.lastKnownPlayerPos);
		c.weapons.AddBomb(std::move(bomb));
	}
}

void BomberBehavior::OnDeath(EngineContext* ctx, const Vector3& pos, std::list<std::unique_ptr<TinyEngine::Particle>>& container) {
	EffectGenerator::CreateBomberExplosionEffect(ctx, pos, GetDeathBlastRadius(), container);
}

int BomberBehavior::GetMaxHP() const { return GetBomberConfig().Get().maxHP; }

float BomberBehavior::GetDeathBlastRadius() const { return GetBomberConfig().Get().bomberDeathBlastRadius; }
