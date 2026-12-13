#include "PlayerGrab.h"
#include "GameObjects/Enemy/Enemy.h"
#include "GameObjects/Enemy/EnemyManager.h"
#include "GameObjects/Item/Molotov.h"
#include "GameObjects/Item/Soap.h"
#include "GameObjects/Knockback.h"
#include "GameObjects/StageObjects/Barricade/Barricade.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "PlayerSettings.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

PlayerGrab::Result PlayerGrab::Update(
    const Input& input, const Context& ctx, EnemyManager* enemyManager, const std::list<std::unique_ptr<Soap>>& soaps, const std::list<std::unique_ptr<Molotov>>& molotovs,
    const std::list<std::unique_ptr<Barricade>>& barricades) {

	Result result;

	// エディターで削除されたアイテムや、炎上した敵を手放す
	const auto containsHeldItem = [this](const auto& items) { return std::any_of(items.begin(), items.end(), [this](const auto& item) { return item.get() == heldItem_; }); };
	if (heldItem_ && !containsHeldItem(soaps) && !containsHeldItem(molotovs)) {
		heldItem_ = nullptr;
	}
	if (heldEnemy_ && heldEnemy_->IsBurning()) {
		ReleaseEnemy();
	}

	if (heldBarricade_) {
		if (heldBarricade_->IsShield() && input.attackPressed) {
			heldBarricade_->Throw(ctx.position, ctx.forward, ctx.rotate.y);
			heldBarricade_ = nullptr;
			result.attacked = true;
			result.stopMovement = true;
		} else if (input.grabHeld) {
			if (heldBarricade_->IsPulling()) {
				heldBarricade_->Pull(input.moveDir, ctx.deltaTime);
			}
		} else {
			ReleaseBarricade();
		}
		return result;
	}

	const float nearestTarget = FindTargets(ctx, enemyManager, soaps, molotovs);
	if (!IsHolding() && input.grabPressed) {
		const float grabRange = PlayerSettings::Get().grabRange;
		float nearest = std::min(nearestTarget, grabRange);
		for (const auto& barricade : barricades) {
			if (!barricade->CanGrab() || std::abs(barricade->GetCollision().min.y - ctx.position.y) > grabRange) {
				continue;
			}
			const float distance = MathUtility::Length(barricade->GetGrabOffset(ctx.position));
			if (distance < nearest) {
				nearest = distance;
				heldBarricade_ = barricade.get();
			}
		}
		if (heldBarricade_) {
			heldBarricade_->Grab(ctx.position);
			result.grabbedBarricade = true;
			result.stopMovement = true;
			return result;
		}
	}

	UpdateItem(input, ctx, result);
	TryGrabEnemy(input, ctx, result);
	UpdateHeldEnemy(input, ctx);
	UpdateAttack(input, ctx, result);

	return result;
}

float PlayerGrab::FindTargets(const Context& ctx, EnemyManager* enemyManager, const std::list<std::unique_ptr<Soap>>& soaps, const std::list<std::unique_ptr<Molotov>>& molotovs) {
	nearEnemy_ = nullptr;
	nearItem_ = nullptr;
	const float grabRange = PlayerSettings::Get().grabRange;

	// 何かを掴んでいる間は新しいターゲットを探さない
	if (IsHolding()) {
		return grabRange;
	}

	// 一番近い敵(3D距離)
	float enemyMinDist = FLT_MAX;
	for (auto& enemy : enemyManager->GetEnemies()) {
		if (enemy->IsDead() || enemy->IsBurning()) {
			continue;
		}

		float dist = MathUtility::Length(enemy->GetPos() - ctx.position);
		if (dist < enemyMinDist && dist < grabRange) {
			enemyMinDist = dist;
			nearEnemy_ = enemy.get();
		}
	}

	float itemMinDist = FLT_MAX;
	const auto findNearestItem = [&](const auto& items) {
		for (const auto& item : items) {
			if (!item->CanGrab()) {
				continue;
			}
			Vector3 diff = item->GetPos() - ctx.position;
			diff.y = 0.0f;
			const float distance = MathUtility::Length(diff);
			if (distance < itemMinDist && distance < grabRange) {
				itemMinDist = distance;
				nearItem_ = item.get();
			}
		}
	};
	findNearestItem(soaps);
	findNearestItem(molotovs);

	// 両方ある場合は近い方を優先
	if (nearItem_ && nearEnemy_) {
		if (itemMinDist < enemyMinDist) {
			nearEnemy_ = nullptr;
		} else {
			nearItem_ = nullptr;
		}
	}
	return std::min(itemMinDist, ctx.enableAttack ? enemyMinDist : FLT_MAX);
}

void PlayerGrab::ValidateBarricade(const std::list<std::unique_ptr<Barricade>>& barricades) {
	// エディターで削除された場合は参照を破棄する
	if (heldBarricade_ &&
	    std::none_of(barricades.begin(), barricades.end(), [this](const auto& barricade) { return barricade.get() == heldBarricade_ && (barricade->IsPulling() || barricade->IsShield()); })) {
		heldBarricade_ = nullptr;
	}
}

void PlayerGrab::ReleaseBarricade() {
	if (heldBarricade_) {
		heldBarricade_->Release();
		heldBarricade_ = nullptr;
	}
}

void PlayerGrab::AlignBarricadePull(Transform& transform, const Vector3& gripOffset) const {
	const Vector2 outward = heldBarricade_->GetPullDirection();
	transform.rotate = {0.0f, std::atan2(-outward.x, -outward.y), 0.0f};
	auto rotationAndScale = MathUtility::MakeAffineMatrix(transform.scale, transform.rotate, Vector3{});
	Vector3 palmOffset = gripOffset;
	const Vector3 position = heldBarricade_->GetPullGripPosition() - MathUtility::Transform(palmOffset, rotationAndScale);

	// 足元の高さを保ちながら、取っ手に向いた姿勢で両手を合わせる
	transform.translate.x = position.x;
	transform.translate.z = position.z;
}

void PlayerGrab::PlaceShield(const Vector3& handPosition, float yaw) {
	if (IsHoldingShield()) {
		heldBarricade_->PlaceShield(handPosition, yaw);
	}
}

bool PlayerGrab::IsPullingBarricade() const { return heldBarricade_ && heldBarricade_->IsPulling(); }

bool PlayerGrab::IsHoldingShield() const { return heldBarricade_ && heldBarricade_->IsShield(); }

void PlayerGrab::UpdateItem(const Input& input, const Context& ctx, Result& result) {
	const Vector3 forward = {ctx.forward.x, 0.0f, ctx.forward.y};

	// 掴む
	if (!IsHolding() && input.grabPressed && nearItem_) {
		heldItem_ = nearItem_;
		heldItem_->Grab();
		result.grabbedItem = true;
		result.stopMovement = true;
	}

	if (heldItem_) {
		if (input.attackPressed) {
			// 掴んでいる投擲アイテムを投げる
			heldItem_->Throw(forward);
			heldItem_ = nullptr;
			result.attacked = true;
			result.stopMovement = true;
		} else if (input.grabHeld) {
			// 掴んでいる間はプレイヤーの前方に固定
			const float holdOffset = PlayerSettings::Get().holdOffset;
			Vector3 holdPos = heldItem_->GetPos();
			holdPos.x = ctx.position.x + forward.x * holdOffset;
			holdPos.z = ctx.position.z + forward.z * holdOffset;
			heldItem_->SetPos(holdPos);
		} else {
			// 掴みボタンを離したらその場に置く
			heldItem_ = nullptr;
		}
	} else if (!IsHolding() && nearItem_ && input.attackPressed) {
		// 掴まずに直接突き飛ばす
		nearItem_->Throw(forward);
		result.stopMovement = true;
	}
}

void PlayerGrab::TryGrabEnemy(const Input& input, const Context& ctx, Result& result) {
	if (!ctx.enableAttack || IsHolding() || !input.grabPressed || !nearEnemy_) {
		return;
	}

	heldEnemy_ = nearEnemy_;
	heldEnemy_->StopKnockback();
	heldEnemy_->SetEnableAI(false);
	heldEnemy_->SetShotHoldState(true);
	heldEnemy_->SetAIState(EnemyAI::State::Hold);
	heldEnemy_->ResetShotTimer();

	result.grabbedEnemy = true;
	result.stopMovement = true;
}

void PlayerGrab::UpdateHeldEnemy(const Input& input, const Context& ctx) {
	if (!heldEnemy_) {
		return;
	}

	// 掴んでいる敵が死亡していたら掴み状態を解除
	if (heldEnemy_->IsDead()) {
		heldEnemy_ = nullptr;
		return;
	}

	if (input.grabHeld) {
		// 掴んでいる間はプレイヤーの前方に敵を固定
		const float holdOffset = PlayerSettings::Get().holdOffset;
		Vector3 holdPos = {ctx.position.x + ctx.forward.x * holdOffset, ctx.position.y, ctx.position.z + ctx.forward.y * holdOffset};
		heldEnemy_->SetPos(holdPos);
		heldEnemy_->SetRotate(ctx.rotate);
	} else if (input.grabReleased) {
		ReleaseEnemy();
	}
}

void PlayerGrab::UpdateAttack(const Input& input, const Context& ctx, Result& result) {
	if (!input.attackPressed || result.attacked || (heldEnemy_ && !ctx.enableAttack)) {
		return;
	}

	// 空振りでも踏み込む。掴んだ敵を投げる場合はその場で行う
	result.shoved = !IsHolding();
	Enemy* throwTarget = nullptr;
	if (heldEnemy_) {
		throwTarget = heldEnemy_;
		heldEnemy_ = nullptr; // 投げたのでポインタをクリア
	} else if (ctx.enableAttack && !IsHolding() && nearEnemy_) {
		throwTarget = nearEnemy_;
	}

	if (throwTarget) {
		throwTarget->SetEnableAI(true);
		throwTarget->StartKnockBack({ctx.forward.x, 0.0f, ctx.forward.y});
		throwTarget->SetAIState(EnemyAI::State::Normal);
	}

	// 対象がいなくてもアクション自体は行う
	result.attacked = true;
	result.stopMovement = true;
}

void PlayerGrab::ReleaseEnemy() {
	if (!heldEnemy_) {
		return;
	}

	heldEnemy_->SetEnableAI(true);
	heldEnemy_->SetAIState(EnemyAI::State::Normal);
	heldEnemy_ = nullptr;
}

void PlayerGrab::ReleaseEnemyByGuard() {
	// 死亡している敵には触らずポインタだけ破棄
	if (heldEnemy_ && !heldEnemy_->IsDead()) {
		ReleaseEnemy();
	} else {
		heldEnemy_ = nullptr;
	}
}

std::optional<PlayerGrab::PreviewParams> PlayerGrab::GetPreviewParams(const Vector3& playerPos, bool enableAttack) const {
	if (IsHoldingShield()) {
		return PreviewParams{.position = playerPos, .power = Knockback::kPower, .friction = Knockback::kFriction};
	}

	if (const auto* molotov = dynamic_cast<const Molotov*>(heldItem_)) {
		return PreviewParams{.position = molotov->GetPos(), .travelDistance = molotov->GetThrowRange()};
	}

	if (const auto* soap = dynamic_cast<const Soap*>(heldItem_)) {
		return PreviewParams{.position = soap->GetPos(), .power = soap->GetThrowSpeed(), .friction = soap->GetFriction()};
	}

	if (heldEnemy_ && enableAttack) {
		return PreviewParams{.position = heldEnemy_->GetPos(), .power = heldEnemy_->GetKnockBackPower(), .friction = heldEnemy_->GetKnockBackFriction()};
	}

	return std::nullopt;
}
