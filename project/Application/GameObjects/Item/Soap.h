#pragma once
#include "GameObjects/ObjectRender/InteractionOutline.h"
#include "AABB.h"
#include "GameObjects/ObjectRender/ObjectRender.h"
#include "ThrowableItem.h"
#include "GameTimer.h"
#include <optional>
#include <vector>

namespace TinyEngine {
class Particle;
}

/// <summary>
/// プレイヤーが掴んで投げられるアイテム
/// </summary>
class Soap : public ThrowableItem {
public:
#ifdef USE_IMGUI
	static void DrawSettingsImGui();
#endif

	CollisionTag GetTag() const override { return CollisionTag::Soap; }
	void OnCollisionEnter(const CollisionEvent& event, const CollisionContext& context) override;

	Soap();
	~Soap();

	// 初期化処理
	void Initialize(EngineContext* ctx, const Transform& transform);

	// 更新処理
	void Update(float deltaTime);

	// 描画処理
	void Draw() override;
	void DrawExtraImGui() override { outline_.DrawImGui(); }
	void ToExtraJson(Json& j) const override { outline_.Save(j); }
	void FromExtraJson(const Json& j) override { outline_.Load(j); }

	// 投げ処理
	void Throw(const Vector3& velocity) override;

	// 本体の当たり判定Getter
	AABB GetCollision() const { return collision_; }

	// 泡エリアの当たり判定Getter
	AABB GetBubbleArea() const { return AABB::FromCenterAndHalfExtentsXZ(transform_.translate, bubbleHalfSize_); }

	// 泡が現在有効かどうか
	bool GetIsBubbleActive() const { return isBubbleActive_; }

	// 直接ぶつけて即ダウンさせられる勢いがあるか
	bool IsDangerous() const;

	// ギズモ用
	std::string GetName() const override { return "Soap(" + std::to_string(id_) + ")"; }

	// プレイヤーに掴まれた時の処理
	void Grab() override;
	bool CanGrab() const override { return !isBroken_; }

	// 壁などにぶつかった時の処理
	void Stop();

	// 投げられて飛んでいる最中かどうか
	bool IsThrown() const { return isThrown_; }

	// 破壊されたかどうかのGetter
	bool IsBroken() const { return isBroken_; }
	bool IsConsumed() const { return isBroken_ && !isBubbleActive_ && bubbleEffect_.empty(); }

	// 投げるスピードのGetter/Setter
	float GetThrowSpeed() const;
	void SetThrowSpeed(float speed) { throwSpeedOverride_ = speed; }

	// 壊れた瞬間の処理
	bool ConsumeJustBroken();

	// 摩擦係数のGetter
	float GetFriction() const;

private:
	// 速度・摩擦の適用
	void UpdateMove(float deltaTime);

	// 当たり判定の更新
	void UpdateCollision();

	// 泡エリアの発生・更新
	void UpdateBubble(float deltaTime);

	// 泡のエフェクト再生
	void StartBubble();

	// 泡のエフェクト削除
	void StopBubble();

	// 泡のエフェクト生成
	void SpawnBubbleEffect(float duration);

private:
	EngineContext* ctx_ = nullptr;
	std::unique_ptr<ObjectRender> render_;       // 本体描画
	std::vector<std::unique_ptr<TinyEngine::Particle>> bubbleEffect_; // 泡のエフェクト

	AABB collision_{};  // 本体の当たり判定
	std::unique_ptr<TinyEngine::Particle> bubbleMarker_;
	float bubbleDuration_ = 0.0f;

	Vector3 velocity_ = {0.0f, 0.0f, 0.0f}; // 移動速度

	Vector3 halfSize_ = {0.5f, 0.3f, 0.5f};       // 本体当たり判定の半径
	Vector3 bubbleHalfSize_ = {4.0f, 0.5f, 4.0f}; // 泡の当たり判定の半径

	bool isThrown_ = false;       // 投げられて飛んでいる最中か
	bool isBubbleActive_ = false; // 泡が発生しているか
	GameTimer bubbleTimer_;       // 泡の持続時間タイマー

	// オブジェクト数カウント用
	static int index;
	int id_ = 0;

	// 1フレーム前の座標
	Vector3 prevPos_ = {0.0f, 0.0f, 0.0f};

	// 破壊済みフラグ
	bool isBroken_ = false;

	// 投げるスピード
	std::optional<float> throwSpeedOverride_;

	// 破壊された瞬間のフラグ
	bool justBroken_ = false;

	// アウトライン
	InteractionOutline outline_;
};
