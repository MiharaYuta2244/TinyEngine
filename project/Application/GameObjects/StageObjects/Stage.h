#pragma once
#include "Barricade/Barricade.h"
#include "Decoration/Decoration.h"
#include "Door/Door.h"
#include "GameObjects/StageObjects/Glass/GlassShardScatter.h"
#include "GameObjects/GameObjectManager.h"
#include "GameObjects/Item/Soap.h"
#include "GameObjects/Item/Molotov.h"
#include "GameObjects/StageObjects/Cage/Cage.h"
#include "GameObjects/StageObjects/Glass/Glass.h"
#include "TreasureChest/TreasureChest.h"
#include "Goal/Goal.h"
#include "Ground/Ground.h"
#include "Particle.h"
#include "Scene/SceneContext.h"
#include "Wall/Wall.h"
#include "TransformationMatrix.h"
#include <map>
#include <memory>
#include <string>
#include <vector>

class Player;

using WallManager = GameObjectManager<Wall>;
using DecorationManager = GameObjectManager<Decoration>;
using BarricadeManager = GameObjectManager<Barricade>;
using DoorManager = GameObjectManager<Door>;
using CageManager = GameObjectManager<Cage>;
using TreasureChestManager = GameObjectManager<TreasureChest>;
using GlassManager = GameObjectManager<Glass>;
using SoapManager = GameObjectManager<Soap>;
using MolotovManager = GameObjectManager<Molotov>;

/// <summary>
/// ステージ構成要素を統括するクラス
/// </summary>
class Stage {
public:
	// 初期化
	void Initialize(const SceneContext& ctx, TinyEngine::DecalManager* decalManager, const std::string& stagePath);

	// 更新
	void Update(float deltaTime, const Vector3& playerPos, Camera* camera);

	// 不透明オブジェクトの描画
	void Draw(Camera* camera);
	void DrawItemHighlights(Camera& camera, const Player& player);

	// 半透明オブジェクトの描画
	void DrawTransparent();

	// ImGuiの描画
	void DrawImGui();

	// 各種マネージャーへのアクセス用ゲッター
	WallManager* GetWallManager() const { return wallManager_.get(); }
	DecorationManager* GetDecorationManager() const { return decorationManager_.get(); }
	BarricadeManager* GetBarricadeManager() const { return barricadeManager_.get(); }
	std::vector<AABB> GetSolidObstacles() const;
	DoorManager* GetDoorManager() const { return doorManager_.get(); }
	GlassManager* GetGlassManager() const { return glassManager_.get(); }
	CageManager* GetCageManager() const { return cageManager_.get(); }
	TreasureChestManager* GetTreasureChestManager() const { return treasureChestManager_.get(); }
	SoapManager* GetSoapManager() const { return soapManager_.get(); }
	MolotovManager* GetMolotovManager() const { return molotovManager_.get(); }
	Goal* GetGoal() const { return goal_.get(); }
	Ground* GetGround() const { return ground_.get(); }
	GlassShardScatter* GetGlassShardScatter() const { return glassShardScatter_.get(); }

private:
	// ゴール地点の座標を読み込む関数
	bool LoadGoalPosition(Vector3& position) const;
	void DrawDecorations(Camera& camera);

private:
	std::unique_ptr<WallManager> wallManager_;
	std::unique_ptr<DecorationManager> decorationManager_;
	EngineContext* engineContext_ = nullptr;
	std::map<Model*, std::vector<TransformationMatrix>> decorationBatches_;
	Microsoft::WRL::ComPtr<ID3D12Resource> decorationInstanceBuffer_;
	Microsoft::WRL::ComPtr<ID3D12Resource> decorationConstants_;
	size_t decorationInstanceCapacity_ = 0;
	std::unique_ptr<BarricadeManager> barricadeManager_;
	std::unique_ptr<DoorManager> doorManager_;
	std::unique_ptr<GlassManager> glassManager_;
	std::unique_ptr<CageManager> cageManager_;
	std::unique_ptr<TreasureChestManager> treasureChestManager_;
	std::unique_ptr<SoapManager> soapManager_;
	std::unique_ptr<MolotovManager> molotovManager_;
	std::unique_ptr<TinyEngine::Particle> itemLightBeam_;
	std::unique_ptr<TinyEngine::Particle> itemLightSpark_;
	std::vector<TinyEngine::Particle::RenderInstance> itemLightBeams_;
	std::vector<TinyEngine::Particle::RenderInstance> itemLightSparks_;
	float itemHighlightTime_ = 0.0f;
	std::unique_ptr<Ground> ground_;
	std::unique_ptr<Goal> goal_;
	std::string goalPositionPath_;
	std::string goalEditorMessage_;
	TinyEngine::DecalManager* decalManager_;
	std::unique_ptr<GlassShardScatter> glassShardScatter_;
};
