#pragma once
#include "AABB.h"
#include "Behavior/EnemyBehavior.h"
#include "EnemyState.h"
#include "GameObjects/GameObjectManager.h"
#include "GameObjects/StageObjects/Door/Door.h"
#include "GameObjects/StageObjects/Glass/Glass.h"
#include "Transform.h"
#include <optional>
#include <vector>

class EnemyWeaponManager;
class Player;

using DoorManager = GameObjectManager<Door>;
using GlassManager = GameObjectManager<Glass>;

struct Visionparam {
	float radius;
	float angle;
};

/// <summary>
/// 敵AIクラス
/// </summary>
class EnemyAI {
public:
	// 敵の状態
	using State = EnemyState;

	// 初期化
	void Initialize(Transform* transform, EngineContext* ctx, IEnemyBehavior* behavior);

	// 更新処理
	void Update(
	    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager,
	    const std::optional<Vector3>& distraction);

	void Ignite();
	bool IsBurning() const { return state_ == State::Burning; }

	// Getter
	State GetState() const { return state_; }
	Visionparam GetVisionParam() const;
	std::optional<Vector3> FirePendingShot(const Vector3& muzzle, std::uint64_t shooterId);

	// 掴み状態かどうかのSetter
	void SetShotHoldState(bool isShotHoldState) {
		isShotHoldState_ = isShotHoldState;
		if (isShotHoldState) {
			// 連射の進行だけをリセットし、拘束中の発射履歴は保持する
			isHoldBursting_ = false;
			holdBurstElapsed_ = 0.0f;
			holdBurstShotTimer_ = 0.0f;
		}
	}

	// 状態のSetter
	void SetState(State state) {
		if (IsBurning()) {
			return;
		}

		// 状態が変わったら1発目扱いに戻す
		if (state_ != state) {
			isFirstShot_ = true;
		}

		state_ = state;
	}

	// ShotTimerのリセット
	void ResetShotTimer() {
		shotTimer_ = 0.0f;
		isFirstShot_ = true;
	}

	// 弾が撃たれた瞬間を知らせるGetter
	float GetShotTimer() const { return shotTimer_; }

	// ホールド時のチャージ時間
	float GetHoldChargeTime() const;

	// 弾のインターバルGetter
	float GetShotInterval() const {
		// ホールド時
		if (state_ == State::Hold) {
			return GetHoldChargeTime();
		}

		// 1発目かそうでないかで返す値を変える
		return isFirstShot_ ? behavior_->GetFirstShotInterval() : behavior_->GetShotInterval();
	}

	// 発射タイマーの進行度Getter
	float GetShotProgress() const {
		float interval = GetShotInterval();
		if (interval > 0.0f) {
			return std::clamp(shotTimer_ / interval, 0.0f, 1.0f);
		}
		return 0.0f;
	}

	// 挙動のSetter
	void SetBehavior(IEnemyBehavior* behavior) { behavior_ = behavior; }

	// チャージ中かどうか
	bool IsCharging() const;

private:
	// プレーヤー方向に回転する
	void LookatPlayer(float deltaTime, Vector3 playerPos, Vector3 enemyPos, float turnSpeed);

	void UpdateBurning(float deltaTime, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager);

	// 通常状態の更新処理
	void UpdateNormal(float deltaTime, Player* player, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager);

	// 警戒状態の更新処理
	void UpdateVigilance(float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager);

	// 拘束状態の更新処理
	void UpdateHold(float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons);

	// プレイヤーが視界内にいるか判定する
	bool CheckPlayerInVision(Player* player, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager);

	// 線分（敵からプレイヤー）とAABB（壁）の交差判定
	bool IsSegmentIntersectAABB(const Vector3& start, const Vector3& end, const AABB& aabb);

	// 弾の発射処理
	void Shot(Vector3 toTarget, EnemyWeaponManager& enemyWeapons, bool aimAtTarget = true);

private:
	Transform* transform_ = nullptr;
	EngineContext* ctx_;

	// 敵の状態
	State state_ = State::Normal;
	float burnTime_ = 0.0f;
	float panicTurnTime_ = 0.0f;
	float panicHeading_ = 0.0f;

	// 視界のパラメータ
	float lostSightTimer_ = 0.0f; // プレイヤーを見失ってからの経過時間
	Vector3 lastKnownPlayerPos_;  // 最後に見えたプレイヤーの座標

	// 射撃用パラメータ
	float shotTimer_ = 0.0f; // 射撃までの残り時間タイマー
	bool isShotHoldState_ = true;
	bool hasShotInHold_ = false; // この敵が拘束中に一度でも発射したか
	std::optional<ShotContext> pendingShot_;
	bool aimPendingShotAtTarget_ = true;
	bool isFirstShot_ = true;   // 警戒開始後まだ撃っていないか
	bool visionBlocked_ = false;
	bool canSeePlayer_ = false; // 直近のフレームでプレイヤーが見えていたか

	// 経路探索用
	std::vector<Vector3> currentPath_;     // A*で計算した経路
	std::size_t currentWaypointIndex_ = 0; // 現在向かっている頂点
	float pathUpdateTimer_ = 0.0f;         // 経路再計算タイマー

	// 徘徊用パラメータ
	bool isPatrolWaiting_ = true;            // 待機中かどうか
	float patrolStateTimer_ = 0.0f;          // 待機・移動の残り時間
	Vector3 patrolDir_ = {0.0f, 0.0f, 0.0f}; // 徘徊時の移動方向

	// 敵の挙動ポインタ
	IEnemyBehavior* behavior_ = nullptr;

	// 掴まり中の連射用
	bool isHoldBursting_ = false;     // 連射中か
	float holdBurstElapsed_ = 0.0f;   // 連射開始からの経過時間
	float holdBurstShotTimer_ = 0.0f; // 次の1発までのタイマー
};
