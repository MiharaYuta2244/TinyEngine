#pragma once
#include "Enemy.h"
#include "Effect/FootprintManager.h"
#include <list>
#include <memory>
#include <string>

class Player;
class EnemyWeaponManager;

using DoorManager = GameObjectManager<Door>;

struct EnemyData {
	Vector3 pos;
	Vector3 rot;
	bool isMove;
	int type;
};

inline void to_json(Json& j, const EnemyData& e) {
	j = Json{
	    {"pos",    e.pos   },
        {"rot",    e.rot   },
        {"isMove", e.isMove},
        {"type",   e.type  }
    };
}

inline void from_json(const Json& j, EnemyData& e) {
	e.pos = j.at("pos").get<Vector3>();
	e.rot = j.at("rot").get<Vector3>();
	e.isMove = j.value("isMove", true);
	e.type = std::clamp(j.value("type", 0), 0, static_cast<int>(EnemyType::Count) - 1);
}

/// <summary>
/// 敵管理クラス
/// </summary>
class EnemyManager {
public:
	void Initialize(EngineContext* ctx, TinyEngine::DecalManager* bloodDecalManager, const std::string& stagePath);
	void Update(
	    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager);
	void PostUpdate();
	void UpdateBlastWarnings();
	void Draw(const VisualPalette& palette);
	void DrawVision(const VisualPalette& palette);
	void DrawImGui([[maybe_unused]] Player& player);
	void SetMove();
	void SetStop();

	// 敵のリストを取得するGetter
	std::list<std::unique_ptr<Enemy>>& GetEnemies() { return enemies_; }

	// 敵を全員殺す
	void AllDead();

	// 敵の追加
	Enemy* AddEnemy(const Vector3& pos, EnemyType type = EnemyType::Normal);

private:
	void LoadFromJson(const std::string& filepath);
	void SaveToJson(const std::string& filepath);

private:
	EngineContext* ctx_ = nullptr;
	std::string jsonPath_;

	// 敵オブジェクトのリスト
	std::list<std::unique_ptr<Enemy>> enemies_;
	uint32_t visionFrame_ = 0;

	// 血痕管理クラスポインタ
	TinyEngine::DecalManager* bloodDecalManager_ = nullptr;
	std::vector<TinyEngine::DecalManager::DecalData*> blastWarnings_;

	// 足跡管理インスタンス
	std::unique_ptr<FootprintManager> footprintManager_;
};
