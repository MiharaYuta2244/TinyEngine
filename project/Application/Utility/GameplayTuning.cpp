#include "GameplayTuning.h"
#include "JsonManager.h"
#include <cmath>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

namespace {
using Json = JsonManager::json;
constexpr char kFile[] = "GameplayTuning.json";
constexpr char kPath[] = "Resources/Json/GameplayTuning.json";

template<class Group> struct Field {
	const char* key;
	const char* label;
	float Group::*value;
	float minimum;
	float maximum;
};

constexpr Field<GameplayTuning::Player> kPlayerFields[] = {
	{"walkSpeed", "Walk Speed", &GameplayTuning::Player::walkSpeed, 0.0f, 30.0f},
	{"runSpeed", "Run Speed", &GameplayTuning::Player::runSpeed, 0.0f, 30.0f},
	{"dashSpeed", "Dash Speed", &GameplayTuning::Player::dashSpeed, 0.0f, 30.0f},
	{"grabRange", "Grab Range", &GameplayTuning::Player::grabRange, 0.1f, 10.0f},
	{"holdOffset", "Hold Offset", &GameplayTuning::Player::holdOffset, 0.1f, 5.0f},
};

constexpr Field<GameplayTuning::Enemy> kEnemyFields[] = {
	{"aimSpreadDegrees", "Aim Spread (+/- deg)", &GameplayTuning::Enemy::aimSpreadDegrees, 0.0f, 45.0f},
	{"heldShotDelay", "Held Shot Delay (s)", &GameplayTuning::Enemy::heldShotDelay, 0.05f, 5.0f},
	{"thrownHitboxScale", "Thrown Hitbox Scale (XZ)", &GameplayTuning::Enemy::thrownHitboxScale, 1.0f, 3.0f},
};

template<class Group, std::size_t Count>
bool ReadFields(const Json& root, const char* groupKey, Group& values, const Field<Group> (&fields)[Count]) {
	const auto group = root.find(groupKey);

	if (group == root.end()) {
		return true;
	}

	if (!group->is_object()) {
		return false;
	}

	for (const auto& field : fields) {
		const auto entry = group->find(field.key);

		if (entry == group->end()) {
			continue;
		}

		if (!entry->is_number()) {
			return false;
		}

		const float value = entry->get<float>();

		if (!std::isfinite(value) || value < field.minimum || value > field.maximum) {
			return false;
		}

		values.*field.value = value;
	}

	return true;
}

#ifdef USE_IMGUI
constexpr char kTempFile[] = "GameplayTuning.json.tmp";
constexpr char kTempPath[] = "Resources/Json/GameplayTuning.json.tmp";

template<class Group, std::size_t Count>
Json WriteFields(const Group& values, const Field<Group> (&fields)[Count]) {
	Json data = Json::object();

	for (const auto& field : fields) {
		data[field.key] = values.*field.value;
	}

	return data;
}

template<class Group, std::size_t Count>
void DrawFields(Group& values, const Field<Group> (&fields)[Count]) {
	for (const auto& field : fields) {
		float value = values.*field.value;

		if (ImGui::DragFloat(field.label, &value, 0.05f, field.minimum, field.maximum, "%.2f", ImGuiSliderFlags_AlwaysClamp) && std::isfinite(value)) {
			values.*field.value = value;
		}
	}
}
#endif
} // namespace

const GameplayTuning& GameplayTuning::Get() { return Instance(); }

GameplayTuning& GameplayTuning::Instance() {
	static GameplayTuning tuning;
	return tuning;
}

GameplayTuning::GameplayTuning() {
	std::error_code error;
	if (std::filesystem::exists(kPath, error) || error) {
		status_ = Load() ? "Loaded." : "Load failed. Using defaults.";
	}
}

bool GameplayTuning::Load() {
	Json data;
	Player loadedPlayer;
	Enemy loadedEnemy;

	if (!JsonManager::Load(kFile, data) || !data.is_object() ||
	    !ReadFields(data, "player", loadedPlayer, kPlayerFields) ||
	    !ReadFields(data, "enemy", loadedEnemy, kEnemyFields)) {
		return false;
	}

	player = loadedPlayer;
	enemy = loadedEnemy;
	return true;
}

#ifdef USE_IMGUI
bool GameplayTuning::Save() const {
	const Json data{{"player", WriteFields(player, kPlayerFields)}, {"enemy", WriteFields(enemy, kEnemyFields)}};

	if (!JsonManager::Save(kTempFile, data)) {
		return false;
	}

	// 書き込みを終えた一時ファイルで既存の設定を置き換える
	std::error_code error;
	std::filesystem::rename(kTempPath, kPath, error);
	return !error;
}

void GameplayTuning::DrawImGui() {
	auto& tuning = Instance();
	if (ImGui::Begin("Gameplay Tuning")) {
		ImGui::TextUnformatted(kPath);
		if (ImGui::Button("Save JSON")) {
			tuning.status_ = tuning.Save() ? "Saved." : "Save failed.";
		}

		ImGui::SameLine();

		if (ImGui::Button("Load JSON")) {
			tuning.status_ = tuning.Load() ? "Loaded." : "Load failed. Current values kept.";
		}

		ImGui::SameLine();

		if (ImGui::Button("Reset Defaults")) {
			tuning.player = Player{};
			tuning.enemy = Enemy{};
			tuning.status_ = "Defaults applied.";
		}

		ImGui::TextUnformatted(tuning.status_);

		if (ImGui::CollapsingHeader("Player", ImGuiTreeNodeFlags_DefaultOpen)) {
			DrawFields(tuning.player, kPlayerFields);
		}

		if (ImGui::CollapsingHeader("Enemy", ImGuiTreeNodeFlags_DefaultOpen)) {
			DrawFields(tuning.enemy, kEnemyFields);
		}
	}
	ImGui::End();
}
#endif
