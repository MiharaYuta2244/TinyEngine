#pragma once
#include "Particle.h"
#include "GameObjects/ObjectRender/InteractionOutline.h"
#include "GameObjects/ObjectRender/ObjectRender.h"
#include "GameObjects/PlaceableObject.h"
#include "OBB.h"
#include <memory>
#include <optional>
#include <span>
#include <vector>

class Player;

/// <summary>
/// プレイヤーの装飾が入った宝箱
/// </summary>
class TreasureChest : public PlaceableObject {
public:
	CollisionTag GetTag() const override { return CollisionTag::TreasureChest; }
	std::string GetName() const override { return "TreasureChest"; }

	// 初期化関数
	void Initialize(EngineContext* ctx, const Transform& transform);

	// 更新関数
	void Update(float deltaTime);
	bool HasReward() const { return reward_.has_value(); }
	bool HasVestReward() const { return reward_ && !reward_->isHat; }
	void Open(Player& player, bool hasStageVest);
	void UpdateReward(float deltaTime, std::span<const AABB> obstacles, Player& player, const AABB& playerBounds);

	// 描画関数
	void Draw() override;
	void DrawOpenEffect();
	const Vector3* GetVisibleRewardPosition() const;
	void DrawExtraImGui() override { outline_.DrawImGui(); }
	void ToExtraJson(Json& j) const override { outline_.Save(j); }
	void FromExtraJson(const Json& j) override { outline_.Load(j); }

	const OBB& GetCollision() const { return collision_; }
	bool IsOpen() const { return isOpen_; }

private:
	struct Reward {
		int playtestChest = 0;
		ObjectRender render;
		Vector3 center{};
		Vector3 modelCenter{};
		Vector3 velocity{};
		float scale = 1.0f;
		float launchHeight = 0.0f;
		float launchYaw = 0.0f;
		float elapsed = 0.0f;
		float age = 0.0f;
		bool isHat = false;
		bool justLaunched = true;
	};

	void UpdateCollision();
	void LaunchReward(bool isHat, const Vector3& playerPosition, const Vector3& launchPosition);
	void AdvanceReward(float elapsed);
	void ResolveRewardObstacles(std::span<const AABB> obstacles);
	bool TryCollectReward(Player& player, const AABB& playerBounds);
	void UpdateRewardRender();

private:
	ObjectRender render_;
	InteractionOutline outline_;
	EngineContext* ctx_ = nullptr;
	std::vector<std::unique_ptr<TinyEngine::Particle>> openEffects_;
	OBB collision_{};
	bool isOpen_ = false;
	std::optional<Reward> reward_;
};
