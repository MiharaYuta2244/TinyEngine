#pragma once
#include "Particle.h"
#include "GameObjects/ObjectRender/InteractionOutline.h"
#include "GameObjects/ObjectRender/ObjectRender.h"
#include "GameObjects/PlaceableObject.h"
#include "OBB.h"
#include <memory>
#include <vector>

class Player;

/// <summary>
/// プレイヤーの装飾が入った宝箱
/// </summary>
class TreasureChest : public PlaceableObject {
public:
	CollisionTag GetTag() const override { return CollisionTag::TreasureChest; }
	std::string GetName() const override { return "TreasureChest"; }
	void OnCollisionEnter(const CollisionEvent& event, const CollisionContext& context) override;

	// 初期化関数
	void Initialize(EngineContext* ctx, const Transform& transform);

	// 更新関数
	void Update();

	// 描画関数
	void Draw() override;
	void DrawOpenEffect();
	void DrawExtraImGui() override { outline_.DrawImGui(); }
	void ToExtraJson(Json& j) const override { outline_.Save(j); }
	void FromExtraJson(const Json& j) override { outline_.Load(j); }

	const OBB& GetCollision() const { return collision_; }
	bool IsOpen() const { return isOpen_; }

private:
	void Open(Player& player);
	void UpdateCollision();

private:
	ObjectRender render_;
	InteractionOutline outline_;
	EngineContext* ctx_ = nullptr;
	std::vector<std::unique_ptr<TinyEngine::Particle>> openEffects_;
	OBB collision_{};
	bool isOpen_ = false;
};
