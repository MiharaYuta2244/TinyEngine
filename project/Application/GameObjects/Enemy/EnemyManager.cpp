#include "EnemyManager.h"
#include "Game/GameAudio.h"
#include "JsonManager.h"
#include "GameObjects/Player/Player.h"
#include "Behavior/EnemyBehaviorFactory.h"
#include <numbers>

#ifdef USE_IMGUI
#include "ImGuiManager.h"
#endif

using namespace TinyEngine;

void EnemyManager::Initialize(EngineContext* ctx, DecalManager* bloodDecalManager, const std::string& stagePath) {
	ctx_ = ctx;
	bloodDecalManager_ = bloodDecalManager;
	blastWarnings_.clear();
	visionFrame_ = 0;

	// 足跡管理インスタンス生成&初期化
	footprintManager_ = std::make_unique<FootprintManager>();
	footprintManager_->Initialize(bloodDecalManager);

	// JSON読み込み
	jsonPath_ = stagePath + "Enemies.json";
	LoadFromJson(jsonPath_);
}

void EnemyManager::Update(
    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager) {
	++visionFrame_;

	// 敵がアクティブかどうかに関わらず、足跡は毎フレーム更新
	footprintManager_->Update(deltaTime);

	// 削除前の敵の数を取得
	size_t beforeCount = enemies_.size();

	// 死亡した敵をリストから削除
	enemies_.remove_if([](const std::unique_ptr<Enemy>& enemy) { return enemy->IsDead(); });

	// 削除後の敵の数を取得
	size_t afterCount = enemies_.size();

	// 数が減ったらSEを再生
	if (beforeCount > afterCount) {
		TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Cymbal, 0.2f);
		TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Snare, 0.2f);
	}

	// 距離判定用の設定
	Vector3 playerPos = player->GetPosition();
	const float kActiveDistance = 30.0f; // 画面に収まる程度の距離
	const float kActiveDistanceSq = kActiveDistance * kActiveDistance;

	// AI更新前の座標を使い、敵の更新順で注意の対象が変わらないようにする。
	std::vector<Vector3> burningPositions;
	for (const auto& enemy : enemies_) {
		if (enemy->IsBurning()) {
			burningPositions.push_back(enemy->GetPos());
		}
	}

	// 生きている敵をすべて更新
	for (auto& enemy : enemies_) {
		// 発射パーティクルはダウン中やアクティブ範囲外でも寿命を進める
		enemy->UpdateMuzzleParticles();

		Vector3 enemyPos = enemy->GetPos();
		float dx = playerPos.x - enemyPos.x;
		float dy = playerPos.y - enemyPos.y;
		float dz = playerPos.z - enemyPos.z;
		float distSq = dx * dx + dy * dy + dz * dz;

		// プレイヤーとの距離が一定範囲内の場合のみ更新を行う
		if (distSq <= kActiveDistanceSq || enemy->IsBurning()) {
			std::optional<Vector3> distraction;
			constexpr float distractionRadius = 10.0f;
			float nearestSq = distractionRadius * distractionRadius;
			if (!enemy->IsBurning()) {
				for (const auto& position : burningPositions) {
					const float offsetX = position.x - enemyPos.x;
					const float offsetZ = position.z - enemyPos.z;
					const float distanceSq = offsetX * offsetX + offsetZ * offsetZ;
					if (distanceSq < nearestSq) {
						distraction = position;
						nearestSq = distanceSq;
					}
				}
			}

			enemy->SetActive(true);
			enemy->Update(deltaTime, player, enemyWeapons, obstacles, doorManager, glassManager, distraction, visionFrame_);
		} else {
			// 範囲外ならアクティブフラグをおろし、更新をスキップ
			enemy->SetActive(false);
		}
	}
}

void EnemyManager::PostUpdate() {
	for (auto& enemy : enemies_) {
		// アクティブな敵のみ更新
		if (enemy->IsActive()) {
			enemy->PostUpdate();
		}
	}
}

void EnemyManager::UpdateBlastWarnings() {
	constexpr int drawOrder = 2;
	constexpr Vector3 rotation{std::numbers::pi_v<float> / 2.0f, 0.0f, 0.0f};
	constexpr Vector4 color{1.0f, 1.0f, 1.0f, 0.9f};
	std::size_t count = 0;
	for (const auto& enemy : enemies_) {
		const float radius = enemy->GetDeathBlastRadius();
		if (enemy->IsDead() || !enemy->IsActive() || radius <= 0.0f) {
			continue;
		}

		if (count == DecalManager::kNumMaxInstance) {
			break;
		}

		const Vector3 pos{enemy->GetPos().x, 0.11f, enemy->GetPos().z};
		const Vector3 scale{radius, radius, 1.0f};

		if (count == blastWarnings_.size()) {
			blastWarnings_.push_back(bloodDecalManager_->AddDecal("BlastWarning.png", pos, rotation, scale, color, 0.0f, 0.0f, drawOrder));
		} else {
			auto& decal = *blastWarnings_[count];
			decal.transform.translate = pos;
			decal.transform.scale = scale;
			decal.color = color;
		}

		++count;
	}

	for (std::size_t index = count; index < blastWarnings_.size(); ++index) {
		blastWarnings_[index]->color.w = 0.0f;
	}
}

void EnemyManager::Draw(const VisualPalette& palette) {
	for (auto& enemy : enemies_) {
		// アクティブな敵のみ描画
		if (enemy->IsActive()) {
			enemy->Draw(palette);
		}
	}
}

void EnemyManager::DrawVision(const VisualPalette& palette) {
	for (auto& enemy : enemies_) {
		// アクティブな敵のみ視界描画
		if (enemy->IsActive()) {
			enemy->DrawVision(palette);
		}
	}
}

void EnemyManager::DrawImGui([[maybe_unused]] Player& player) {
#ifdef USE_IMGUI
	ImGui::Begin("Enemy Manager");

	ImGui::Text("Enemy Count: %d", (int)enemies_.size());

	ImGui::Separator();

	int index = 0;
	auto it = enemies_.begin();
	while (it != enemies_.end()) {
		auto& enemy = *it;

		ImGui::PushID(index);
		std::string header = "Enemy " + std::to_string(index);

		if (ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {

			// --- Position ---
			Vector3 pos = enemy->GetPos();
			if(ImGui::DragFloat3("Position", &pos.x, 0.1f)){
				enemy->SetPos(pos);
			}

			// --- Rotation ---
			Vector3 rot = enemy->GetRotate();
			if (ImGui::DragFloat3("Rotation", &rot.x, 0.5f)) {
				enemy->SetRotate(rot);
			}

			// --- isMove ---
			bool isMove = enemy->GetIsMove();
			if (ImGui::Checkbox("Is Move", &isMove)) {
				enemy->SetIsMove(isMove);
			}

			// --- Type ---
			int currentType = static_cast<int>(enemy->GetEnemyType());
			if (ImGui::Combo("Type", &currentType, EnemyBehaviorFactory::kTypeNames, static_cast<int>(EnemyType::Count))) {
				enemy->ApplyType(static_cast<EnemyType>(currentType));
			}

			// 敵の削除ボタン
			if (ImGui::Button("Delete")) {
				if (player.GetGrabbedEnemy() == enemy.get()) {
					player.ReleaseGrabbedEnemy();
				}

				it = enemies_.erase(it);
				ImGui::PopID();
				continue;
			}
		}

		++it;
		++index;
		ImGui::PopID();
	}

	ImGui::Separator();

	// JSON保存ボタン
	if (ImGui::Button("Save JSON")) {
		SaveToJson(jsonPath_);
	}

	ImGui::End();
#endif
}

void EnemyManager::SetMove() {
	for (auto& enemy : enemies_) {
		enemy->SetIsMove(true);
	}
}

void EnemyManager::SetStop() {
	for (auto& enemy : enemies_) {
		enemy->SetIsMove(false);
	}
}

void EnemyManager::LoadFromJson(const std::string& filepath) {
	enemies_.clear();

	std::vector<EnemyData> enemyDatas;
	if (!JsonManager::Load(filepath, enemyDatas)) {
		return;
	}

	for (const auto& data : enemyDatas) {
		auto enemy = std::make_unique<Enemy>();
		enemy->Initialize(ctx_, data.pos, static_cast<EnemyType>(data.type), bloodDecalManager_);
		enemy->SetPos(data.pos);
		enemy->SetRotate(data.rot);
		enemy->SetIsMove(data.isMove);
		enemy->SetFootprintManager(footprintManager_.get());
		enemies_.push_back(std::move(enemy));
	}
}

void EnemyManager::SaveToJson(const std::string& filepath) {
	std::vector<EnemyData> enemyDatas;

	for (auto& enemy : enemies_) {
		EnemyData data;
		data.pos = enemy->GetPos();
		data.rot = enemy->GetRotate();
		data.isMove = enemy->GetIsMove();
		data.type = static_cast<int>(enemy->GetEnemyType());
		enemyDatas.push_back(data);
	}

	JsonManager::Save(filepath, enemyDatas);
}

void EnemyManager::AllDead() {
	for (auto& enemy : enemies_) {
		enemy->Dead();
	}
}

Enemy* EnemyManager::AddEnemy(const Vector3& pos, EnemyType type) {
	auto enemy = std::make_unique<Enemy>();
	enemy->Initialize(ctx_, pos, type, bloodDecalManager_);
	enemy->SetPos(pos);
	enemy->SetRotate({0.0f, 0.0f, 0.0f});
	enemy->SetIsMove(false);
	enemy->SetFootprintManager(footprintManager_.get());
	enemies_.push_back(std::move(enemy));
	return enemies_.back().get();
}
