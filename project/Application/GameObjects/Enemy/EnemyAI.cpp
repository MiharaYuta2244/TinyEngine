#include "GameObjects/PlayTestConfig.h"
#include "EnemyAI.h"
#include "Game/GameAudio.h"
#include "AStarPathfinder.h"
#include "Collision.h"
#include "GameObjects/Player/Player.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "Random.h"
#include "EnemySettings.h"
#include <cmath>
#include <numbers>

using namespace TinyEngine;

void EnemyAI::Initialize(Transform* transform, EngineContext* ctx, IEnemyBehavior* behavior) {
	transform_ = transform;
	ctx_ = ctx;
	behavior_ = behavior;
}

Visionparam EnemyAI::GetVisionParam() const {
	const auto& tuning = EnemySettings::Get();
	return {tuning.visionRadius, tuning.visionAngleDegrees};
}

void EnemyAI::Update(
    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager, const std::optional<Vector3>& distraction) {
	// 炎上した敵への注意より、プレイヤーの視認を優先する
	if (distraction && (state_ == State::Normal || state_ == State::Vigilance) && !CheckPlayerInVision(player, obstacles, doorManager, glassManager)) {
		LookatPlayer(deltaTime, *distraction, transform_->translate, EnemySettings::Get().hearingTurnSpeed);
		canSeePlayer_ = false;
		ResetShotTimer();
		return;
	}

	// 状態に応じたUpdateを呼ぶ
	switch (state_) {
	case State::Normal:
		UpdateNormal(deltaTime, player, obstacles, doorManager, glassManager);
		break;
	case State::Vigilance:
		UpdateVigilance(deltaTime, player, enemyWeapons, obstacles, doorManager, glassManager);
		break;
	case State::Hold:
		UpdateHold(deltaTime, player, enemyWeapons);
		break;
	case State::Burning:
		UpdateBurning(deltaTime, obstacles, doorManager, glassManager);
		break;
	case State::Down:
		// EnemyのUpdate側で早期returnするため何もしない
		break;
	}
}

void EnemyAI::Ignite() {
	state_ = State::Burning;
	burnTime_ = EnemySettings::Get().burnDuration;
	panicTurnTime_ = 0.0f;
	canSeePlayer_ = false;
	currentPath_.clear();
	pathUpdateTimer_ = 0.0f;
	ResetShotTimer();
}

void EnemyAI::UpdateBurning(float deltaTime, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager) {
	burnTime_ -= deltaTime;
	if (burnTime_ <= 0.0f) {
		state_ = State::Normal;
		isPatrolWaiting_ = true;
		patrolStateTimer_ = 0.0f;
		return;
	}

	panicTurnTime_ -= deltaTime;
	if (panicTurnTime_ <= 0.0f) {
		panicHeading_ = RandomUtils::RangeFloat(-std::numbers::pi_v<float>, std::numbers::pi_v<float>);
		panicTurnTime_ = RandomUtils::RangeFloat(0.25f, 0.55f);
	}

	const float speed = EnemySettings::Get().burningSpeed;
	const Vector3 position = transform_->translate;
	for (int attempt = 0; attempt < 8; ++attempt) {
		const Vector3 direction{std::sin(panicHeading_), 0.0f, std::cos(panicHeading_)};
		const Vector3 movement = direction * (speed * deltaTime);
		const auto blocked = [&](AABB bounds) {
			constexpr Vector3 padding{0.5f, 0.0f, 0.5f};
			bounds.min = bounds.min - padding;
			bounds.max = bounds.max + padding;
			float hitTime;
			return Collision::Intersect(Segment{position, movement}, bounds, hitTime) && (hitTime > 0.0f || Collision::Intersect(bounds, position + movement));
		};

		const auto& doors = doorManager->GetObjects();
		const auto& glasses = glassManager->GetObjects();
		if (!std::any_of(obstacles.begin(), obstacles.end(), blocked) &&
		    !std::any_of(doors.begin(), doors.end(), [&](const auto& door) { return !door->GetIsOpen() && blocked(door->GetCollision()); }) &&
		    !std::any_of(glasses.begin(), glasses.end(), [&](const auto& glass) { return glass->GetIsActive() && blocked(glass->GetCollision()); })) {
			transform_->translate += movement;
			transform_->rotate.y = panicHeading_;
			break;
		}

		panicHeading_ += std::numbers::pi_v<float> / 4.0f;
	}
}

void EnemyAI::LookatPlayer(float deltaTime, Vector3 playerPos, Vector3 enemyPos, float turnSpeed) {
	Vector3 toPlayer = playerPos - enemyPos;
	toPlayer.y = 0.0f;

	if (MathUtility::LengthSquared(toPlayer) > 0.0001f) {
		toPlayer = MathUtility::Normalize(toPlayer);

		float angleY = std::atan2(toPlayer.x, toPlayer.z);
		float current = transform_->rotate.y;
		float target = angleY;

		transform_->rotate.y = MathUtility::LerpAngle(current, target, deltaTime * turnSpeed);
	}
}

void EnemyAI::UpdateNormal(float deltaTime, Player* player, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager) {
	const auto& tuning = EnemySettings::Get();
	// 視界チェックを行い、見つけたら警戒状態へ遷移
	if (CheckPlayerInVision(player, obstacles, doorManager, glassManager)) {
		Playtest::log.Event("detected");
		state_ = State::Vigilance;
		return;
	}

	// 聴覚チェック
	Vector3 playerPos = player->GetPosition();
	Vector3 enemyPos = transform_->translate;
	Vector3 toPlayer = playerPos - enemyPos;
	toPlayer.y = 0.0f;
	float distSq = toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z;

	// プレイヤーが移動しているかどうか
	bool isPlayerMoving = player->IsMoving();

	// プレイヤーが動いていて、かつ音が聞こえる範囲内にいる場合
	if (isPlayerMoving && distSq <= tuning.hearingRadius * tuning.hearingRadius) {
		// 音のした方向へ素早く振り向く
		LookatPlayer(deltaTime, playerPos, enemyPos, tuning.hearingTurnSpeed);

		// 音に気を取られている演出として、徘徊状態を待機で上書きする
		isPatrolWaiting_ = true;
		patrolStateTimer_ = 0.5f; // 少しの間、音の方向を警戒して立ち止まる

		return; // 音に反応している間は通常の徘徊移動を行わないようにする
	}

	// 徘徊処理
	patrolStateTimer_ -= deltaTime;
	if (isPatrolWaiting_) {
		// 待機中
		if (patrolStateTimer_ <= 0.0f) {
			// 待機終了から移動開始
			isPatrolWaiting_ = false;

			// 次の移動時間
			patrolStateTimer_ = RandomUtils::RangeFloat(2.0f, 4.0f);

			// ランダム角度
			float pi = std::numbers::pi_v<float>;
			float randomAngle = RandomUtils::RangeFloat(0.0f, 360.0f) * (pi / (pi / 2.0f));

			patrolDir_.x = std::sin(randomAngle);
			patrolDir_.y = 0.0f;
			patrolDir_.z = std::cos(randomAngle);
		}
	} else {
		// 移動中
		if (patrolStateTimer_ <= 0.0f) {
			// 移動終了から待機開始
			isPatrolWaiting_ = true;
			patrolStateTimer_ = RandomUtils::RangeFloat(1.0f, 3.0f);
		} else {

			// 壁チェック
			Vector3 checkPos = transform_->translate;
			float checkDistance = 1.5f;
			checkPos.x += patrolDir_.x * checkDistance;
			checkPos.z += patrolDir_.z * checkDistance;

			bool isHitWall = false;
			for (const auto& obstacle : obstacles) {
				if (IsSegmentIntersectAABB(transform_->translate, checkPos, obstacle)) {
					isHitWall = true;
					break;
				}
			}

			if (isHitWall) {
				// 壁にぶつかりそうになったら短い待機へ
				isPatrolWaiting_ = true;
				patrolStateTimer_ = 0.5f;

			} else {
				// 壁が無ければ移動
				transform_->translate.x += patrolDir_.x * tuning.patrolSpeed * deltaTime;
				transform_->translate.z += patrolDir_.z * tuning.patrolSpeed * deltaTime;

				// 進行方向へ体を向ける
				LookatPlayer(deltaTime, transform_->translate + patrolDir_, transform_->translate, tuning.turnSpeed);
			}
		}
	}
}

void EnemyAI::UpdateVigilance(
    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager) {
	const auto& tuning = EnemySettings::Get();
	Vector3 playerPos = player->GetPosition();
	Vector3 enemyPos = transform_->translate;

	// 現在プレイヤーが見えているかチェック
	bool canSeePlayer = CheckPlayerInVision(player, obstacles, doorManager, glassManager);
	canSeePlayer_ = canSeePlayer;

	if (canSeePlayer) {
		// 見えている場合、タイマーをリセットし最後の位置を更新
		lostSightTimer_ = tuning.lostSightDuration;
		lastKnownPlayerPos_ = playerPos;

		// プレイヤーの方を向く
		LookatPlayer(deltaTime, playerPos, enemyPos, tuning.turnSpeed);

		// 追跡経路が残っていたらクリア
		currentPath_.clear();
		pathUpdateTimer_ = 0.0f;

		// 警戒状態時は基本的に射撃を行う
		Vector3 toTarget = playerPos - enemyPos;
		shotTimer_ += deltaTime;

		// 弾の発射処理
		if (shotTimer_ >= GetShotInterval()) {
			// 射撃
			Shot(toTarget, enemyWeapons);

			// SE再生
			TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Shot, 0.3f);
		}
	} else {
		if (shotTimer_ > 0.0f) {
			Playtest::log.Event(visionBlocked_ ? "charge_blocked" : "charge_left", 0, GetShotProgress());
		}

		// shotTimerをリセット
		shotTimer_ = 0.0f;

		// 1発目に戻す
		isFirstShot_ = true;

		// 見失った場合、タイマーを減らす
		lostSightTimer_ -= deltaTime;

		// 一定時間見つからなかったら完全に諦めて通常状態に戻る
		if (lostSightTimer_ <= 0.0f) {
			state_ = State::Normal;
			currentPath_.clear(); // 経路もリセット
			shotTimer_ = 0.0f;    // 弾のクールタイムリセット
			return;               // ここで初めて追跡を終了する
		}

		// 目標を「最後に見えた位置」にして経路計算し、A*で回り込む
		pathUpdateTimer_ -= deltaTime;

		if (pathUpdateTimer_ <= 0.0f && (currentPath_.empty() || currentWaypointIndex_ < currentPath_.size())) {
			currentPath_ = AStarPathfinder::FindPath(enemyPos, lastKnownPlayerPos_, obstacles);
			currentWaypointIndex_ = 0;
			pathUpdateTimer_ = tuning.pathUpdateInterval;
		}

		// 計算された経路に沿って移動
		if (!currentPath_.empty() && currentWaypointIndex_ < currentPath_.size()) {
			Vector3 targetWaypoint = currentPath_[currentWaypointIndex_];
			Vector3 toWaypoint = targetWaypoint - enemyPos;
			toWaypoint.y = 0.0f;

			const float distance = std::sqrt(toWaypoint.x * toWaypoint.x + toWaypoint.z * toWaypoint.z);
			const float moveDistance = tuning.chaseSpeed * deltaTime;
			if (distance <= moveDistance) {
				// 壁際で経路を外れないよう、ウェイポイントまで進んでから次へ
				transform_->translate.x = targetWaypoint.x;
				transform_->translate.z = targetWaypoint.z;
				currentWaypointIndex_++;
			} else {
				// 次のポイントへ向かって移動
				Vector3 moveDir = toWaypoint / distance;
				transform_->translate.x += moveDir.x * moveDistance;
				transform_->translate.z += moveDir.z * moveDistance;

				// 見失って移動している間は進行方向を向かせる
				LookatPlayer(deltaTime, enemyPos + moveDir, enemyPos, tuning.turnSpeed);
			}
		}

		// 経路の終点に着いたら、近くにいるプレイヤーの方を向く
		if (!currentPath_.empty() && currentWaypointIndex_ == currentPath_.size()) {
			const float turnRadius = tuning.postChaseTurnRadius;
			Vector3 toPlayer = playerPos - transform_->translate;
			toPlayer.y = 0.0f;
			if (turnRadius > 0.0f && MathUtility::LengthSquared(toPlayer) <= turnRadius * turnRadius) {
				LookatPlayer(deltaTime, playerPos, transform_->translate, tuning.hearingTurnSpeed);
			}
		}
	}
}

float EnemyAI::GetHoldChargeTime() const { return EnemySettings::Get().heldShotDelay; }

void EnemyAI::UpdateHold(float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons) {
	// 同じ拘束中に始まった連射は続け、掴み直しで新しい射撃は始めない
	if (!isShotHoldState_ || (hasShotInHold_ && !isHoldBursting_)) {
		return;
	}

	// プレイヤーが向いている方向
	Vector3 playerDirection = {player->GetDirection().x, 0.0f, player->GetDirection().y};

	const float burstDuration = behavior_->GetHoldBurstDuration();

	// 連射しないタイプは単発
	if (burstDuration <= 0.0f) {
		shotTimer_ += deltaTime;
		if (shotTimer_ >= GetHoldChargeTime()) {
			Shot(playerDirection, enemyWeapons, false);
			TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Shot, 0.3f);
			isShotHoldState_ = false;
		}
		return;
	}

	// 連射開始前の溜め
	if (!isHoldBursting_) {
		shotTimer_ += deltaTime;
		if (shotTimer_ < GetHoldChargeTime()) {
			return;
		}
		// 溜め完了。最初の1発はすぐ撃つ
		isHoldBursting_ = true;
		holdBurstElapsed_ = 0.0f;
		holdBurstShotTimer_ = behavior_->GetHoldBurstInterval();
	}

	// 連射中
	const float interval = behavior_->GetHoldBurstInterval();
	holdBurstElapsed_ += deltaTime;
	holdBurstShotTimer_ += deltaTime;

	if (holdBurstShotTimer_ >= interval) {
		holdBurstShotTimer_ -= interval;
		Shot(playerDirection, enemyWeapons, false);
		TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Shot, 0.2f);
	}

	// 連射時間が終わったら完了
	if (holdBurstElapsed_ >= burstDuration) {
		isHoldBursting_ = false;
		isShotHoldState_ = false;
	}
}

bool EnemyAI::CheckPlayerInVision(Player* player, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager) {
	Vector3 playerPos = player->GetPosition();
	Vector3 enemyPos = transform_->translate;

	visionBlocked_ = false;

	// 高さを無視した2D平面上で計算
	Vector3 toPlayer = playerPos - enemyPos;
	toPlayer.y = 0.0f;

	// 距離判定
	float distSq = toPlayer.x * toPlayer.x + toPlayer.z * toPlayer.z;
	const auto vision = GetVisionParam();
	if (distSq > vision.radius * vision.radius) {
		return false; // 視界より遠い
	}

	// 角度判定
	toPlayer = MathUtility::Normalize(toPlayer);

	// 敵のY軸の回転角から、正面ベクトルを算出
	Vector3 forward;
	forward.x = std::sin(transform_->rotate.y);
	forward.y = 0.0f;
	forward.z = std::cos(transform_->rotate.y);

	// 内積を計算
	float dot = forward.x * toPlayer.x + forward.z * toPlayer.z;

	// 視野角の半分の角度のコサイン値を求める
	float halfAngleRadian = MathUtility::DegreeToRadian(vision.angle / 2.0f);
	float cosLimit = std::cos(halfAngleRadian);

	if (dot < cosLimit) {
		return false; // 角度の外にいる
	}

	// 遮蔽物判定（レイキャスト / 線分とAABB）
	for (const auto& obstacle : obstacles) {
		if (IsSegmentIntersectAABB(enemyPos, playerPos, obstacle)) {
			visionBlocked_ = true;
			return false;
		}
	}

	// ドア
	const auto& doors = doorManager->GetObjects();
	for (const auto& door : doors) {
		if (!door->GetIsOpen()) {
			AABB doorCol = door->GetCollision();
			if (IsSegmentIntersectAABB(enemyPos, playerPos, doorCol)) {
				visionBlocked_ = true;
				return false;
			}
		}
	}

	// ガラス
	const auto& glasses = glassManager->GetObjects();
	for (const auto& glass : glasses) {
		AABB glassCol = glass->GetCollision();
		if (IsSegmentIntersectAABB(enemyPos, playerPos, glassCol)) {
			visionBlocked_ = true;
			return false;
		}
	}

	// 距離、角度、遮蔽物のすべてをクリアしたら視界に入った判定
	return true;
}

bool EnemyAI::IsSegmentIntersectAABB(const Vector3& start, const Vector3& end, const AABB& aabb) {
	// スラブ法を用いた2D線分とAABBの交差判定
	Vector3 dir = end - start;
	float tMin = 0.0f;
	float tMax = 1.0f;

	// X軸のチェック
	if (std::abs(dir.x) < 0.00001f) {
		// X方向に動いていない場合、AABBのX幅の範囲外なら絶対に当たらない
		if (start.x < aabb.min.x || start.x > aabb.max.x) {
			return false;
		}
	} else {
		float t1 = (aabb.min.x - start.x) / dir.x;
		float t2 = (aabb.max.x - start.x) / dir.x;
		if (t1 > t2) {
			std::swap(t1, t2);
		}
		tMin = std::max(tMin, t1);
		tMax = std::min(tMax, t2);
		if (tMin > tMax) {
			return false;
		}
	}

	// Z軸のチェック
	if (std::abs(dir.z) < 0.00001f) {
		if (start.z < aabb.min.z || start.z > aabb.max.z) {
			return false;
		}
	} else {
		float t1 = (aabb.min.z - start.z) / dir.z;
		float t2 = (aabb.max.z - start.z) / dir.z;
		if (t1 > t2) {
			std::swap(t1, t2);
		}
		tMin = std::max(tMin, t1);
		tMax = std::min(tMax, t2);
		if (tMin > tMax) {
			return false;
		}
	}

	return true; // 交差している
}

void EnemyAI::Shot(Vector3 toTarget, EnemyWeaponManager& enemyWeapons, bool aimAtTarget) {
	isFirstShot_ = false; // 以降は通常の連射間隔
	shotTimer_ = 0.0f;
	pendingShot_.emplace(ShotContext{ctx_, transform_->translate, toTarget, lastKnownPlayerPos_, {}, {}, 0, state_ == State::Hold, enemyWeapons});
	aimPendingShotAtTarget_ = aimAtTarget;
}

std::optional<Vector3> EnemyAI::FirePendingShot(const Vector3& muzzle, std::uint64_t shooterId) {
	if (!pendingShot_) {
		return std::nullopt;
	}

	ShotContext shot = *pendingShot_;
	pendingShot_.reset();
	shot.muzzle = muzzle;
	shot.shooterId = shooterId;
	Vector3 aim = aimPendingShotAtTarget_ ? shot.origin + shot.toTarget - muzzle : shot.toTarget;

	// 通常時も掴まれているときと同じく、銃口の高さで水平に撃つ
	aim.y = 0.0f;
	float yaw = MathUtility::LengthSquared(aim) > 1e-6f ? std::atan2(aim.x, aim.z) : transform_->rotate.y;

	if (aimPendingShotAtTarget_) {
		// 通常射撃にだけ照準のばらつきを加える
		const float spread = EnemySettings::Get().aimSpreadDegrees;
		yaw += MathUtility::DegreeToRadian(RandomUtils::RangeFloat(-spread, spread));
	}

	shot.beamDirection = {std::sin(yaw), 0.0f, std::cos(yaw)};
	behavior_->Shot(shot);
	Playtest::log.Event(shot.firedWhileHeld ? "held_shot" : "shot");
	hasShotInHold_ = hasShotInHold_ || shot.firedWhileHeld;
	return shot.beamDirection;
}

bool EnemyAI::IsCharging() const {
	if (shotTimer_ <= 0.0f) {
		return false;
	}

	switch (state_) {
	case State::Vigilance:
		return canSeePlayer_; // 見失っている間はチャージしない
	case State::Hold:
		return isShotHoldState_ && !hasShotInHold_ && !isHoldBursting_; // 発射済み・連射中は除外
	default:
		return false;
	}
}
