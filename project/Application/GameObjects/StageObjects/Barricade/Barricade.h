#pragma once
#include "GameObjects/ObjectRender/InteractionOutline.h"
#include "AABB.h"
#include "Collision.h"
#include "GameObjects/ObjectRender/ObjectRender.h"
#include "GameObjects/PlaceableObject.h"
#include "Vector2.h"

/// <summary>
/// 引き剥がすと盾として使えるバリケード
/// </summary>
class Barricade : public PlaceableObject {
public:
	CollisionTag GetTag() const override { return CollisionTag::Barricade; }

	Barricade();

	// 初期化処理
	void Initialize(EngineContext* ctx, const Transform& transform);

	// 更新処理
	void Update(float deltaTime);
	bool IsExpired() const;

	// 描画処理
	void Draw() override;
	void DrawExtraImGui() override { outline_.DrawImGui(); }
	void ToExtraJson(Json& j) const override { outline_.Save(j); }
	void FromExtraJson(const Json& j) override { outline_.Load(j); }

	// 当たり判定Getter
	AABB GetCollision() const { return collision_; }
	bool CheckBeamHit(const Segment& segment, float& hitTime) const;
	bool IsSolid() const { return CanGrab() || IsPulling(); }

	bool CanGrab() const { return state_ == State::Attached; }
	bool IsPulling() const { return state_ == State::Pulling; }
	bool IsShield() const { return state_ == State::Shield; }
	Vector2 GetGrabOffset(const Vector3& playerPos) const;
	void Grab(const Vector3& playerPos);
	void Pull(const Vector2& moveDir, float deltaTime);
	Vector3 GetPullGripPosition() const;
	Vector2 GetPullDirection() const { return pullDirection_; }
	void PlaceShield(const Vector3& handPosition, float yaw);
	void Release();

	void Throw(const Vector3& playerPos, const Vector2& forward, float yaw);
	static constexpr float GetThrowRange() { return kThrowRange; }
	bool IsThrown() const { return state_ == State::Thrown; }
	bool HasReachedThrowRange() const { return throwDistanceLeft_ <= 0.0f; }
	bool CheckThrowHit(const AABB& target, float& hitTime) const;
	void LandThrow(float hitTime);

	// ギズモ用
	std::string GetName() const override { return "Barricade(" + std::to_string(id_) + ")"; }

private:
	enum class State { Attached, Pulling, Shield, Thrown, Dropped };

	void UpdateCollision();
	Transform GetPullPose() const;
	void DropShield();

private:
	static constexpr float kThrowRange = 24.0f;
	State state_ = State::Attached;
	Vector2 pullDirection_{};
	float gripSide_ = 1.0f;
	float pullTime_ = 0.0f;
	Transform shieldPose_{{1.0f, 1.25f, 0.18f}, {}, {}};
	Vector2 throwDirection_{};
	float throwDistanceLeft_ = 0.0f;
	float droppedTime_ = 0.0f;
	Segment throwStep_{};
	AABB collision_{}; // 当たり判定
	const Model* model_ = nullptr;

	// オブジェクト数カウント用
	static int index;
	int id_ = 0;

	// 描画用インスタンス
	std::unique_ptr<ObjectRender> render_;

	// アウトライン
	InteractionOutline outline_;
};
