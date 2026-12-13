#pragma once
#include "AABB.h"
#include "Behavior/EnemyBehavior.h"
#include "DecalManager.h"
#include "Effect/FootprintManager.h"
#include "EnemyAI.h"
#include "EnemyAnimator.h"
#include "EnemyType.h"
#include "ExclamationMark.h"
#include "GameObjects/IGameObject.h"
#include "GameObjects/Knockback.h"
#include "GameObjects/ObjectRender/ObjectRender.h"
#include "GameTimer.h"
#include "Particle.h"
#include "PiyoEffect.h"
#include "Utility/VisualPalette.h"
#include "VisionCone.h"
#include <array>

class EnemyWeaponManager;
class Player;

using DoorManager = GameObjectManager<Door>;

/// <summary>
/// 敵クラス
/// </summary>
class Enemy : public IGameObject {
public:
	CollisionTag GetTag() const override { return CollisionTag::Enemy; }
	void OnCollisionEnter(const CollisionEvent& event, const CollisionContext& context) override;
	void OnCollisionStay(const CollisionEvent& event, const CollisionContext& context) override;
	void ApplyCollisionDisplacement(const Vector3& displacement);

	Enemy();

	// 初期化処理
	void Initialize(EngineContext* ctx, Vector3 pos, EnemyType type, TinyEngine::DecalManager* bloodDecalManager);

	// 更新処理
	void Update(
	    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager,
	    const std::optional<Vector3>& distraction, uint32_t visionFrame);

	void UpdateMuzzleParticles();

	// 押し戻し完了後に呼ぶ最終更新処理
	void PostUpdate();

	// 描画処理
	void Draw(const VisualPalette& palette);

	// 視界の描画
	void DrawVision(const VisualPalette& palette);

	// 死亡フラグGetter
	bool IsDead() const { return isDead_; }

	// 敵の当たり判定
	AABB GetBodyCol() const { return bodyCol_; }
	AABB GetImpactBounds() const;
	AABB GetBeamHitBounds() const;

	// 敵の座標Getter
	const Vector3& GetPos() { return transform_.translate; }

	// 敵の座標Setter
	void SetPos(Vector3 pos) { transform_.translate = pos; }

	// 敵の回転Getter
	const Vector3& GetRotate() { return transform_.rotate; }

	// 敵の回転Setter
	void SetRotate(Vector3 rot) { transform_.rotate = rot; }

	void SetEnableAI(bool enableMove) { enableMove_ = enableMove; }

	// ノックバックを始める
	void StartKnockBack(Vector3 dir);
	bool ConsumeImpact(Vector3& position) {
		if (!impactPending_) {
			return false;
		}

		impactPending_ = false;
		position = impactPosition_;
		return true;
	}
	bool HitWall() const { return hitWall_; }

	// ノックバック中かどうかを取得
	bool IsKnockBack() const { return std::abs(velocity_.x) > Knockback::kStopSpeed || std::abs(velocity_.z) > Knockback::kStopSpeed; }

	// 死亡させる処理
	void Kill();

	// ダメージ処理
	void Damage();

	// shotTimerリセット
	void ResetShotTimer() { ai_->ResetShotTimer(); }

	// TransformのGetter
	Transform GetTransform() const { return transform_; }

	// ギズモ用
	std::string GetName() const override { return "Enemy(" + std::to_string(id_) + ")"; }

	// 無敵状態かどうか
	bool IsInvincible() const { return invincibleTimer_ > 0.0f; }

	void SetIsMove(bool isMove) { isMove_ = isMove; }
	bool GetIsMove() { return isMove_; }
	void SetShotHoldState(bool isShotHoldState) { ai_->SetShotHoldState(isShotHoldState); }
	void SetAIState(EnemyAI::State state);

	// アニメーションを止める処理
	void StopKnockback();

	// 敵の種類Setter
	void ApplyType(EnemyType type);

	// 敵の種類Getter
	EnemyType GetEnemyType() const { return behavior_->GetType(); }

	// 敵の爆発半径
	float GetDeathBlastRadius() const { return behavior_->GetDeathBlastRadius(); }

	// 血痕を出さずに敵を消す
	void Dead() { isDead_ = true; };

	// アクティブ状態のGetter
	bool IsActive() const { return isActive_; }

	// アクティブ状態のSetter
	void SetActive(bool isActive) { isActive_ = isActive; }

	// ノックバックパワーのGetter
	float GetKnockBackPower() const;

	// ノックバック摩擦のGetter
	float GetKnockBackFriction() const;

	// ダウン状態にする
	void StartDown();
	void StartDown(float duration);

	// ダウン状態かどうか
	bool IsDown() const { return isDown_; }

	void Ignite();
	bool IsBurning() const { return ai_->IsBurning(); }

	// 爆発エフェクト生成用の窓口
	void PlayDeathEffect(std::list<std::unique_ptr<TinyEngine::Particle>>& container);

	// 足跡管理インスタンスSetter
	void SetFootprintManager(FootprintManager* footprintManager) { footprintManager_ = footprintManager; }

private:
	VisualColor GetVisionColorRole() const;
	// 当たり判定の更新
	void UpdateCollision();

	// プレイヤー発見時「!」マークの生成
	void GenerateExMark();

	// 血痕の生成
	void AddBloodDecal();

	// 足跡の生成処理
	void UpdateFootprint();

	// タイマーの更新
	void UpdateTimers(float deltaTime);

	void UpdateChargeEffect(const Vector3& muzzle, float progress);

	// 状態に応じた視界の更新処理
	void UpdateVisionCone(const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager, uint32_t visionFrame);

	// ノックバックの更新
	void UpdateKnockback(float deltaTime);

	// アニメーションの更新処理
	void UpdateAnimation(Vector3 prevPos);

private:
	std::vector<std::unique_ptr<TinyEngine::Particle>> burnParticles_;
	AABB bodyCol_{}; // 本体のAABB
	bool enableMove_ = true;
	bool isDead_ = false;

	// 速度ベクトル
	void SignalImpact();
	float flashTime_ = 0.0f;
	bool impactPending_ = false;
	bool hitWall_ = false;
	Vector3 impactPosition_{};
	std::array<Vector3, 4> trail_{};
	size_t trailCount_ = 0;
	Vector3 velocity_ = {0.0f, 0.0f, 0.0f};

	std::unique_ptr<ObjectRender> render_; // 描画用インスタンス
	bool appearanceDirty_ = false;
	std::unique_ptr<ObjectRender> renderGun_;            // 武器描画用インスタンス
	std::unique_ptr<EnemyAI> ai_;                        // AI
	std::unique_ptr<TinyEngine::VisionCone> visionCone_; // 視界
	std::unique_ptr<ExclamationMark> exclamationMark_;   // 「!」マーク

	EngineContext* ctx_ = nullptr;

	// プレイヤーを発見したかどうか
	EnemyAI::State lastState = EnemyAI::State::Normal;

	// 環境マップ　強さ
	float envScale_ = 0.0f;

	// マズルフラッシュエフェクト管理用コンテナ
	std::vector<std::unique_ptr<TinyEngine::Particle>> muzzleParticles_;

	// チャージパーティクル
	std::unique_ptr<TinyEngine::Particle> chargeParticle_;
	std::unique_ptr<TinyEngine::Particle> chargeRing_;

	// 移動フラグ
	bool isMove_ = true;

	// 敵のタイプ
	std::unique_ptr<IEnemyBehavior> behavior_;

	// HP
	int hp_ = 1;

	// 点滅用変数
	float damageBlinkTimer_ = 0.0f;
	bool isBlinkVisible_ = true;

	// 無敵時間用タイマー
	float invincibleTimer_ = 0.0f;

	// 死亡時の血痕
	TinyEngine::DecalManager* bloodDecalManager_ = nullptr;

	// オブジェクト数カウント用
	static int index;
	int id_ = 0;

	// アクティブフラグ
	bool isActive_ = true;

	// ダウン関連
	bool isDown_ = false;
	GameTimer downTimer_;

	// 足跡関連
	FootprintManager* footprintManager_ = nullptr;
	Vector3 lastFootprintCheckPos_ = {0.0f, 0.0f, 0.0f};
	bool hasLastFootprintPos_ = false;
	float strideAccum_ = 0.0f;   // 前回の足跡からの移動距離
	float strideLength_ = 1.2f;  // 足跡を置く間隔
	bool isNextFootLeft_ = true; // 次に踏む足

	// アニメーター
	EnemyAnimator animator_;

	// ダウン中のピヨピヨ演出
	std::unique_ptr<PiyoEffect> piyoEffect_;
};
