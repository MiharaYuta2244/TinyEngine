#include "Player.h"
#include "ColorPalette.h"
#include "DebugCamera.h"
#include "Effect/EffectGenerator.h"
#include "EffectLibrary.h"
#include "Game/GameAudio.h"
#include "GameObjects/Enemy/EnemyManager.h"
#include "GameObjects/Enemy/Weapon/EnemyBomb.h"
#include "GameObjects/PlayTestConfig.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "PlayerSettings.h"
#include "PostEffectPipeline.h"
#include "Utility/GameplayTuning.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <numbers>

namespace {
constexpr TuningJson::Field<PlayerSettings> kFields[] = {
    {"walkSpeed",              "Walk Speed",                    &PlayerSettings::walkSpeed,              0.0f, 30.0f                 },
    {"runSpeed",               "Run Speed",                     &PlayerSettings::runSpeed,               0.0f, 30.0f                 },
    {"dashSpeed",              "Dash Speed",                    &PlayerSettings::dashSpeed,              0.0f, 30.0f                 },
    {"punchStepDistance",      "Punch Step Distance",           &PlayerSettings::punchStepDistance,      0.0f, 5.0f                  },
    {"grabRange",              "Grab Range",                    &PlayerSettings::grabRange,              0.1f, 10.0f                 },
    {"holdOffset",             "Hold Offset",                   &PlayerSettings::holdOffset,             0.1f, 5.0f                  },
    {"rotationSpeed",          "Turn Speed",                    &PlayerSettings::rotationSpeed,          0.0f, 20.0f                 },
    {"heldRotationMultiplier", "Turn Multiplier While Holding", &PlayerSettings::heldRotationMultiplier, 0.0f, 2.0f                  },
    {"heldMoveMultiplier",     "Move Multiplier While Holding", &PlayerSettings::heldMoveMultiplier,     0.0f, 2.0f                  },
    {"initialHP",              "Starting HP (next stage)",      &PlayerSettings::initialHP,              1.0f, PlayerSettings::kMaxHP},
    {"invincibleDuration",     "Invincibility After Hit (s)",   &PlayerSettings::invincibleDuration,     0.0f, 10.0f                 },
};

auto& GetPlayerConfig() {
	static TuningJson::Config config("GameplayTuning/Player.json", kFields, [] { return TuningJson::LegacyGroup("player"); });
	return config;
}
} // namespace

const PlayerSettings& PlayerSettings::Get() { return GetPlayerConfig().Get(); }

#ifdef USE_IMGUI
void PlayerSettings::DrawImGui() { GetPlayerConfig().DrawImGui("Player", ImGuiTreeNodeFlags_DefaultOpen); }
#endif

using namespace TinyEngine;

namespace {
constexpr float kAccessoryFlightDuration = 0.85f;
constexpr Vector4 kHealthHatColor = {1.0f, 0.78f, 0.36f, 1.0f};

Transform GetAccessoryFlightTransform(const Transform& launch, float timeRemaining, float lateralDirection) {
	const float time = kAccessoryFlightDuration - timeRemaining;
	const float yaw = launch.rotate.y;
	const Vector3 right = {std::cos(yaw), 0.0f, -std::sin(yaw)};
	Transform flight = launch;
	flight.translate += right * (lateralDirection * 4.5f * time);
	flight.translate.y += (5.5f - 9.5f * time) * time;
	flight.rotate += Vector3{8.0f, 5.0f, 7.0f} * time;
	flight.scale = flight.scale * std::min(1.0f, timeRemaining / 0.2f);
	return flight;
}
} // namespace

void Player::Initialize(EngineContext* ctx, TinyEngine::DecalManager* bloodDecalManager) {
	ctx_ = ctx;

	transform_.scale = {3.0f, 3.0f, 3.0f};
	transform_.rotate = {0.0f, std::numbers::pi_v<float> / 2.0f, 0.0f};
	transform_.translate = {0.0f, 0.0f, 0.0f};

	// 描画用インスタンス生成&初期化
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, "GorillaIdle.gltf");
	KeyframeAnimation keyframeAnimation;
	Animation sneakWalkAnimation = keyframeAnimation.LoadAnimationFile("GorillaIdle.gltf");
	render_->GetObject3d()->PlayAnimation(sneakWalkAnimation);
	render_->SetTransform(transform_);
	render_->SetIsSkinning(true);

	fistArc_ = std::make_unique<TinyEngine::Particle>();
	fistArc_->Initialize(ctx, {}, "white.png", nullptr, nullptr, TinyEngine::ParticleMeshType::Square);

	// 移動用インスタンス生成
	move_ = std::make_unique<PlayerMove>();

	// HP管理用インスタンス生成&初期化
	hp_ = std::make_unique<PlayerHealth>();
	hp_->Initialize(PlayerSettings::kMaxHP, PlayerSettings::Get().initialHP);

	healthHat_.worn.Initialize(ctx, "PlayerHealthHat.obj");
	healthHat_.flying.Initialize(ctx, "PlayerHealthHat.obj");
	healthHat_.worn.SetColor(kHealthHatColor);
	healthHat_.flying.SetColor(kHealthHatColor);
	healthHat_.flightTimeRemaining = 0.0f;
	healthHat_.launchPending = false;
	vestFlight_.render.Initialize(ctx, "PlayerHealthVest.gltf");
	vestFlight_.render.SetIsSkinning(true);
	vestFlight_.timeRemaining = 0.0f;
	vestFlight_.launchPending = false;

	// 入力用インスタンス生成
	input_ = std::make_unique<PlayerInput>();

	// アニメーション用インスタンス生成
	animator_ = std::make_unique<PlayerAnimator>();
	animator_->Initialize(render_.get(), ctx->modelManager);

	// 血痕の管理インスタンスポインタ
	bloodDecalManager_ = bloodDecalManager;

	// 投げ軌道プレビューの生成&初期化
	throwPreview_ = std::make_unique<ThrowPreview>();
	throwPreview_->Initialize(bloodDecalManager_);

	// プレイヤーアクション用インスタンスの生成
	grab_ = std::make_unique<PlayerGrab>();

	// 振動マネージャーの生成
	rumbleManager_ = std::make_unique<GameRumbleController>();

	// ブルームの強度設定
	SetBloomIntensity(0.2f);
}

void Player::Update(
    float deltaTime, DirectInput* input, GamePad* gamePad, EnemyManager* enemyManager, const std::list<std::unique_ptr<Soap>>& soaps, const std::list<std::unique_ptr<Molotov>>& molotovs,
    const std::list<std::unique_ptr<Barricade>>& barricades) {
	// RumbleManagerの初期化と更新
	rumbleManager_->Initialize(gamePad);
	rumbleManager_->Update(deltaTime);

	// 入力の取得
	grab_->ValidateBarricade(barricades);
	const bool wasHoldingBarricade = grab_->IsHoldingBarricade();
	const PlayerInputState in = input_->Poll(input, gamePad, ctx_, transform_.translate, grab_->IsHolding());
	isAttackTriggered_ = in.attackPressed;

	// 移動状態の更新と向きの記録
	const float length = MathUtility::Length(in.moveDir);
	if (length > 0.05f) {
		// 正規化して記録（攻撃・投げの方向用）
		lastMoveDirection_ = {in.moveDir.x / length, in.moveDir.y / length};
		isMoving_ = true;
	} else {
		isMoving_ = false;
	}

	// 基本速度
	speedMultiplier_ = 1.0f;

	// 掴んでいる場合は速度を低下
	if (grab_->IsHolding()) {
		speedMultiplier_ *= PlayerSettings::Get().heldMoveMultiplier;
	}

	if (!hp_->IsDead()) {
		// 移動入力がある場合のみ方向による速度補正
		if (length > 0.05f) {

			// プレイヤーが向いている方向
			Vector2 forward = {std::sinf(transform_.rotate.y), std::cosf(transform_.rotate.y)};

			// 移動方向を正規化
			Vector2 moveDir = {in.moveDir.x / length, in.moveDir.y / length};

			// 向いている方向と移動方向の内積
			float dot = forward.x * moveDir.x + forward.y * moveDir.y;

			// 内積から速度倍率を計算
			float directionSpeedMultiplier = -0.05f * dot * dot + 0.25f * dot + 0.8f;

			// 掴み中の速度倍率に加えて適用
			speedMultiplier_ *= directionSpeedMultiplier;
		}

		// 移動更新
		if (!grab_->IsPullingBarricade() || !in.grabHeld) {
			move_->Update(&transform_, in.moveDir, in.aimDir, deltaTime, speedMultiplier_, grab_->IsHolding());
		}

		// 攻撃等に使うベクトルの更新
		lastMoveDirection_.x = std::sinf(transform_.rotate.y);
		lastMoveDirection_.y = std::cosf(transform_.rotate.y);
	}

	// HP管理インスタンス更新
	hp_->Update(deltaTime);
	healthHat_.flightTimeRemaining = std::max(0.0f, healthHat_.flightTimeRemaining - deltaTime);
	vestFlight_.timeRemaining = std::max(0.0f, vestFlight_.timeRemaining - deltaTime);

	// 掴み、攻撃の入力フラグ
	PlayerGrab::Input grabInput;
	grabInput.grabHeld = in.grabHeld;
	grabInput.grabPressed = in.grabPressed;
	grabInput.grabReleased = in.grabReleased;
	grabInput.attackPressed = in.attackPressed;
	grabInput.moveDir = in.moveDir;

	PlayerGrab::Context grabCtx;
	grabCtx.position = transform_.translate;
	grabCtx.rotate = transform_.rotate;
	grabCtx.forward = lastMoveDirection_;
	grabCtx.enableAttack = enableAttack_;
	grabCtx.deltaTime = deltaTime;

	PlayerGrab::Result grabResult;
	if (!hp_->IsDead()) {
		grabResult = grab_->Update(grabInput, grabCtx, enemyManager, soaps, molotovs, barricades);
	}
	if (wasHoldingBarricade || grabResult.grabbedBarricade) {
		isAttackTriggered_ = false;
	}

	if (hp_->IsDead() || grab_->IsHolding() || (grabResult.attacked && !grabResult.shoved)) {
		move_->CancelShove();
	} else {
		if (grabResult.shoved) {
			move_->StartShove(grabCtx.forward);
		}
		move_->UpdateShove(transform_, deltaTime);
	}

	const bool isPullingBarricade = grab_->IsPullingBarricade() && !hp_->IsDead();
	if (isPullingBarricade) {
		grab_->AlignBarricadePull(transform_, animator_->GetBarricadeGripOffset());
		lastMoveDirection_ = {std::sin(transform_.rotate.y), std::cos(transform_.rotate.y)};
	}

	UpdateCollision();

	// GamePlaySceneがカメラシェイクに使う
	if (grabResult.grabbedEnemy || grabResult.grabbedItem || grabResult.grabbedBarricade) {
		isGrabTriggered_ = true;
	}

	if (grabResult.grabbedEnemy) {
		animator_->PlayAction(PlayerAnim::Hold);
	}

	arcRemaining_ = std::max(0.0f, arcRemaining_ - deltaTime);

	if (grabResult.shoved) {
		arcRemaining_ = 0.18f;
	}

	if (grabResult.attacked) {
		animator_->PlayAction(PlayerAnim::Push);
	}

	// 掴んだor投げた瞬間はプレイヤーの速度を0にする
	if (grabResult.stopMovement) {
		move_->ResetVelocity();
	}

	// アニメーションの更新
	animator_->Update(deltaTime, isMoving_, grab_->IsHolding(), isPullingBarricade);

	// ヒットエフェクトの更新
	for (auto& particle : hitEffects_) {
		particle->Update();
	}

	// ヒットエフェクト削除
	std::erase_if(hitEffects_, [](const std::unique_ptr<TinyEngine::Particle>& p) { return p->IsFinished(); });

	// 回復エフェクトの更新
	for (auto& particle : healEffects_) {
		particle->UpdateTranslate(transform_.translate);
		particle->Update();
	}

	// 回復エフェクト削除
	std::erase_if(healEffects_, [](const std::unique_ptr<TinyEngine::Particle>& p) { return p->IsFinished(); });

	// 出血処理
	Bleeding(deltaTime);

	// 投げ軌道プレビューの更新
	UpdateThrowPreview(deltaTime);

	// ギズモ用当たり判定更新
	UpdateAABBForGizmo();
}

void Player::PostUpdate() {
	// 押し戻しによってtransform_が変更された場合、それに合わせてAABBも最終的な正しい位置に合わせる
	UpdateCollision();

	if (hp_->IsDead()) {
		grab_->ReleaseBarricade();
	}

	if (grab_->IsHoldingShield()) {
		auto world = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);
		Vector3 gripOffset = animator_->GetBarricadeGripOffset();
		grab_->PlaceShield(MathUtility::Transform(gripOffset, world), transform_.rotate.y);
	}

	if (ctx_ && ctx_->object3dCommon) {
		PointLight pointLight = ctx_->object3dCommon->GetPointLight();
		pointLight.position = transform_.translate;
		pointLight.position.y += pointLightHeightOffset_;
		pointLight.color = pointLightColor_;
		pointLight.intensity = pointLightIntensity_;
		pointLight.radius = pointLightRadius_;
		pointLight.decay = pointLightDecay_;
		ctx_->object3dCommon->SetPointLightParam(pointLight);
	}

	// 服が外れるときは、モデル切り替え前のポーズを使う
	UpdateVestFlight();
	const bool clothed = HasVest();
	animator_->SetClothed(clothed);
	render_->GetObject3d()->SetWounds(GetMaxHP() - GetCurrentHP(), transform_.translate, transform_.rotate.y);
	render_->Update(transform_);
	if (arcRemaining_ > 0.0f) {
		UpdateFistArc();
	}
	UpdateHealthHat();
}

void Player::UpdateFistArc() {
	auto* model = render_->GetObject3d();
	const Vector3 palms = (model->GetBonePos(L"ボーン.009", true) + model->GetBonePos(L"ボーン.018", true)) * 0.5f;
	const Vector3 forward{std::sin(transform_.rotate.y), 0, std::cos(transform_.rotate.y)};
	const float reach = std::clamp(MathUtility::Dot(palms - transform_.translate, forward), 0.8f, 2.2f);
	const float t = 1.0f - arcRemaining_ / 0.18f;
	const float radius = reach + 0.38f + t * 0.42f;
	constexpr int segments = 44;
	std::array<TinyEngine::Particle::RenderInstance, segments * 2> pieces{};

	for (int i = 0; i < segments; ++i) {
		const float u = (i + 0.5f) / segments;
		const float angle = transform_.rotate.y + (u - 0.5f) * 2.52f;
		const float taper = std::sin(u * std::numbers::pi_v<float>);
		const float energy = (1.0f - t * t) * taper;
		const Vector3 outward{std::sin(angle), 0, std::cos(angle)};

		for (int j = 0; j < 2; ++j) {
			auto& part = pieces[i * 2 + j];
			part.transform.translate = Vector3{palms.x, std::max(1.1f, palms.y), palms.z} - forward * reach + outward * (radius - j * 0.12f * taper);
			part.transform.rotate = {std::numbers::pi_v<float> / 2, angle, 0};
			part.transform.scale = {radius * 1.32f / segments, (j ? 0.09f : 0.045f) * energy, 1};
			part.color = j ? Vector4{energy, 0.105f * energy, 0.015f * energy, 1} : Vector4{energy, energy, energy * 0.78f, 1};
		}
	}

	fistArc_->SetRenderInstances(pieces);
}

void Player::PlayGuardRipple(const Vector3& contact) {
	const auto start = hitEffects_.size();
	EffectLibrary::Get().Spawn(ctx_, "GuardRipple", contact, hitEffects_);

	for (size_t i = start; i < hitEffects_.size(); ++i) {
		hitEffects_[i]->Update();
	}
}

void Player::UpdateHealthHat() {
	auto& hat = healthHat_;
	const bool worn = HasHat();

	if (worn || hat.launchPending) {
		auto* playerModel = render_->GetObject3d();
		const auto& skeleton = playerModel->GetSkeleton();
		const auto head = skeleton.jointMap.find("ボーン.004");
		Vector3 crown;

		if (head != skeleton.jointMap.end()) {
			// スキニング済みの頂点と同じように、モデルのルート変換も適用する
			auto headWorld = skeleton.joints[head->second].skeletonSpaceMatrix * skeleton.joints[skeleton.root].localMatrix * playerModel->GetWorldMatrix();
			crown = MathUtility::Transform(hat.localPosition, headWorld);
		} else {
			// 頭ボーンがない場合は、従来の頭上位置を基準に編集分を反映する
			auto playerWorld = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);
			auto positionOffset = hat.localPosition - HealthHat::kDefaultLocalPosition;
			crown = MathUtility::Transform(positionOffset, playerWorld);
			crown.y += 4.5f;
		}

		const Transform wornTransform = {
		    hat.scale,
		    {0.0f, transform_.rotate.y, 0.0f},
		    crown,
		};

		if (worn) {
			hat.worn.Update(wornTransform);
		}

		if (hat.launchPending) {
			hat.launchTransform = wornTransform;
			hat.flightTimeRemaining = kAccessoryFlightDuration;
			hat.launchPending = false;
		}
	}

	if (hat.flightTimeRemaining > 0.0f) {
		hat.flying.Update(GetAccessoryFlightTransform(hat.launchTransform, hat.flightTimeRemaining, 1.0f));
	}
}

void Player::UpdateVestFlight() {
	auto& vest = vestFlight_;
	if (vest.launchPending) {
		auto* playerModel = render_->GetObject3d();
		vest.render.GetObject3d()->CopyJointTransforms(playerModel->GetSkeleton());
		vest.launchTransform = transform_;
		auto torso = playerModel->GetBonePos(L"ボーン.002", true);
		auto inverseWorld = MathUtility::Inverse(playerModel->GetWorldMatrix());
		vest.pivot = MathUtility::Transform(torso, inverseWorld);
		auto launchWorld = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);
		vest.launchTransform.translate = MathUtility::Transform(vest.pivot, launchWorld);
		vest.timeRemaining = kAccessoryFlightDuration;
		vest.launchPending = false;
	}

	if (vest.timeRemaining > 0.0f) {
		Transform flight = GetAccessoryFlightTransform(vest.launchTransform, vest.timeRemaining, -1.0f);
		// プレイヤーの原点ではなく、ベストのある胴体を中心に回転・縮小させる
		auto flightMatrix = MathUtility::MakeAffineMatrix(flight.scale, flight.rotate, {});
		flight.translate = flight.translate - MathUtility::Transform(vest.pivot, flightMatrix);
		vest.render.Update(flight);
	}
}

void Player::Draw(const Vector4& playerColor) {
	// ヒットエフェクトパーティクルの描画
	for (auto& particle : hitEffects_) {
		particle->Draw();
	}

	// 回復エフェクトの描画
	for (auto& particle : healEffects_) {
		particle->Draw();
	}

	// 描画
	const auto& standard = GetVisualColor(kStandardPalette, VisualColor::Player);
	const bool useDefaultVestColor = HasVest() && playerColor.x == standard.x && playerColor.y == standard.y && playerColor.z == standard.z;
	render_->SetColor(useDefaultVestColor ? Vector4{1, 1, 1, 1} : playerColor);
	render_->Draw();

	if (HasHat()) {
		healthHat_.worn.Draw();
	}

	if (healthHat_.flightTimeRemaining > 0.0f) {
		healthHat_.flying.Draw();
	}

	if (vestFlight_.timeRemaining > 0.0f) {
		vestFlight_.render.Draw();
	}

	if (arcRemaining_ > 0.0f) {
		fistArc_->Draw();
	}
}

void Player::DrawHealthBloom(const VisualPalette& palette) {
	if (IsDead() || bloomIntensity_ <= 0.0f) {
		return;
	}

	// 残りHPに応じて通常・注意・危険の発光色を選ぶ。
	const float currentHP = hp_->GetCurrentHP();
	const auto healthBand = currentHP >= 3.0f ? VisualColor::FullHealthGlow : (currentHP >= 2.0f ? VisualColor::MediumHealthGlow : VisualColor::LowHealthGlow);
	const auto& color = GetVisualColor(palette, healthBand);

	const Vector4 bloomParam = {color.x, color.y, color.z, bloomIntensity_};
	ctx_->postEffectPipeline->DrawBloom(bloomParam, [this]() {
		render_->GetObject3d()->DrawBloomMask();
		if (HasHat()) {
			healthHat_.worn.GetObject3d()->DrawBloomMask();
		}
	});
}

void Player::SetBloomIntensity(float intensity) { bloomIntensity_ = std::max(0.0f, intensity); }

bool Player::IsDead() const { return hp_->IsDead(); }

bool Player::BlocksWithShield(const Vector3& towardAttack) const {
	const auto* heldEnemy = grab_->GetHeldEnemy();
	const bool hasEnemyShield = heldEnemy && !heldEnemy->IsDead() && !heldEnemy->IsBurning();

	if (hp_->IsDead() || (!grab_->IsHoldingShield() && !hasEnemyShield)) {
		return false;
	}

	// 前方の左右60度をガード範囲にする
	const float dot = lastMoveDirection_.x * towardAttack.x + lastMoveDirection_.y * towardAttack.z;
	const float lengthSq = towardAttack.x * towardAttack.x + towardAttack.z * towardAttack.z;
	return dot > 0.0f && dot * dot >= 0.25f * lengthSq;
}

void Player::Damage(float value) {
	if (hp_->GetIsInvincible()) {
		return;
	}

	// ダメージ前のHPを保存
	const float beforeHP = hp_->GetCurrentHP();
	const bool hadHat = HasHat();
	const bool hadVest = HasVest();

	// ダメージ処理
	hp_->Damage(value);

	if (beforeHP == hp_->GetCurrentHP()) {
		return;
	}

	if (healthObserver_) {
		healthObserver_(beforeHP, hp_->GetCurrentHP());
	}

	if (hadHat && !HasHat()) {
		healthHat_.launchPending = true;
	}

	if (hadVest && !HasVest()) {
		vestFlight_.launchPending = true;
	}

	// ヒットエフェクト生成
	GenerateHitEffect();

	// 血痕の生成
	AddBloodDecal({4, 4, 1});

	// 出血用のタイマー初期化
	bleedingTimer_.Initialize(0.5f);

	// 被弾振動呼び出し
	rumbleManager_->TriggerPlayerDamage();
}

void Player::Heal(float value, bool showEffect) {
	// 回復前のHPを保存
	float beforeHP = hp_->GetCurrentHP();

	// 回復処理
	hp_->Heal(value);

	// 回復後のHP
	float afterHP = hp_->GetCurrentHP();

	if (beforeHP != afterHP) {
		if (healthObserver_) {
			healthObserver_(beforeHP, afterHP);
		}

		if (showEffect) {
			GenerateHealEffect();
		}

		// 音声再生
		TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Heal, 1.0f);
	}
}

void Player::AllHeal() {
	// 回復前のHPを保存
	float beforeHP = hp_->GetCurrentHP();

	// 全回復処理
	hp_->AllHeal();

	// 回復後のHP
	float afterHP = hp_->GetCurrentHP();

	if (beforeHP != afterHP) {
		if (healthObserver_) {
			healthObserver_(beforeHP, afterHP);
		}

		// エフェクト生成
		GenerateHealEffect();

		// 音声再生
		TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Heal, 0.3f);
	}
}

void Player::UpdateCollision() {
	// 攻撃用の当たり判定更新
	Vector3 pos = transform_.translate;
	Vector3 forward = {std::sin(transform_.rotate.y), 0.0f, std::cos(transform_.rotate.y)};
	Vector3 right = {forward.z, 0.0f, -forward.x};
	Vector3 up = {0.0f, 1.0f, 0.0f};

	float attackLength = 1.4f; // 前方に伸びる距離
	float attackWidth = 0.4f;  // 横幅
	float attackHeight = 1.0f; // 高さ

	Vector3 center = {pos.x + forward.x * attackLength * 0.5f, pos.y, pos.z + forward.z * attackLength * 0.5f};
	attackCol_.center = center;
	attackCol_.orientations[0] = right;
	attackCol_.orientations[1] = up;
	attackCol_.orientations[2] = forward;
	attackCol_.size = {attackWidth, attackHeight, attackLength};

	// 本体の当たり判定更新
	bodyCol_.max = {pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f};
	bodyCol_.min = {pos.x - 0.5f, pos.y - 0.5f, pos.z - 0.5f};
}

void Player::GenerateHitEffect() {
	// エフェクトの生成
	EffectGenerator::CreateHitEffect(ctx_, transform_.translate, hitEffects_);
}

void Player::AddBloodDecal(Vector3 scale) {
	Vector3 basePos = transform_.translate;
	Vector3 finalPos;
	finalPos.x = basePos.x;
	finalPos.y = 0.1f;
	finalPos.z = basePos.z;
	bloodDecalManager_->AddDecal("Blood.png", finalPos, {std::numbers::pi_v<float> / 2.0f, 0, 0}, scale, GetVisualColor(kStandardPalette, VisualColor::PlayerBlood), 4.0f, 2.0f, kPlayerBloodLayer);
}

void Player::Bleeding(float deltaTime) {
	if (hp_->GetCurrentHP() <= 2 && isMoving_) {
		if (bleedingTimer_.IsEnd()) {
			Vector3 scale = {0.0f, 0.0f, 0.0f};
			float interval = 0.0f;

			if (PlaytestConfig::obscureMode) {
				// HPに依存しない固定値
				scale = {0.75f, 0.75f, 0.75f};
				interval = 0.35f;
			} else {
				// スケールの最大値と最小値
				Vector3 bloodScaleMin = {0.5f, 0.5f, 0.5f};
				Vector3 bloodScaleMax = {1.0f, 1.0f, 1.0f};

				// 生成間隔の最大値と最小値
				float intervalMin = 0.2f;
				float intervalmax = 0.5f;

				float t = hp_->GetCurrentHP() / 2.0f;

				// スケールの確定
				scale = bloodScaleMax - (bloodScaleMax - bloodScaleMin) * t;

				// 生成間隔の確定
				interval = intervalMin + (intervalmax - intervalMin) * t;
			}

			// 血痕の生成
			AddBloodDecal(scale);

			// 出血用のタイマー初期化
			bleedingTimer_.Initialize(interval);
		}

		// 出血用タイマー更新
		bleedingTimer_.Update(deltaTime);
	}
}

void Player::GenerateHealEffect() {
	// エフェクトの生成
	EffectGenerator::CreateHealEffect(ctx_, transform_.translate, healEffects_);

	// 追従フラグを立てる
	for (auto& effect : healEffects_) {
		effect->SetFollowTarget(true);
	}
}

void Player::DrawImGui() {
#ifdef USE_IMGUI
	if (ImGui::Begin("Player Hat")) {
		ImGui::DragFloat3("Local Position", &healthHat_.localPosition.x, 0.01f);
		ImGui::DragFloat3("Scale", &healthHat_.scale.x, 0.01f);
	}
	ImGui::End();

	ImGui::Begin("Player PointLight");

	ImGui::DragFloat("Height Offset", &pointLightHeightOffset_, 0.1f, -5.0f, 10.0f);
	ImGui::ColorEdit4("Color", &pointLightColor_.x);
	ImGui::DragFloat("Intensity", &pointLightIntensity_, 0.05f, 0.0f, 20.0f);
	ImGui::DragFloat("Radius", &pointLightRadius_, 0.5f, 0.0f, 100.0f);
	ImGui::DragFloat("Decay", &pointLightDecay_, 0.05f, 0.0f, 10.0f);

	ImGui::End();

	// 振動用のImGui描画呼び出し
	if (rumbleManager_) {
		rumbleManager_->DrawImGui();
	}
#endif
}

void Player::UpdateThrowPreview(float deltaTime) {
	if (hp_->IsDead()) {
		throwPreview_->Hide();
		return;
	}

	const auto preview = grab_->GetPreviewParams(transform_.translate, enableAttack_);
	if (!preview) {
		throwPreview_->Hide();
		return;
	}

	throwPreview_->Update(deltaTime, preview->position, lastMoveDirection_, preview->power, preview->friction, preview->travelDistance);
}

void Player::OnCollisionEnter(const CollisionEvent& event, const CollisionContext& context) {
	if (event.selfPart == CollisionPart::Attack && event.other.CompareTag(CollisionTag::TreasureChest)) {
		animator_->PlayAction(PlayerAnim::Push);
		return;
	}

	if (event.selfPart != CollisionPart::Body) {
		return;
	}

	// 敵の爆弾攻撃をくらったら
	if (event.other.CompareTag(CollisionTag::EnemyBomb) && event.otherPart == CollisionPart::Explosion) {
		const auto& bomb = static_cast<const EnemyBomb&>(event.other);

		// カメラのシェイク開始処理
		if (!context.camera.GetIsShake()) {
			context.camera.StartShake(0.1f, 0.1f);
		}

		// ダメージ処理
		if (!BlocksWithShield(bomb.GetPosition() - GetPosition())) {
			Damage(3);
		} else {
			PlayGuardRipple(GetPosition() + Vector3{lastMoveDirection_.x, 1.6f, lastMoveDirection_.y});
		}

		return;
	}

	if (!event.other.CompareTag(CollisionTag::EnemyBullet)) {
		return;
	}

	if (!context.camera.GetIsShake()) {
		context.camera.StartShake(0.1f, 0.1f);
	}

	Damage(1);
	context.onPlayerHit();
}

void Player::OnCollisionStay(const CollisionEvent& event, const CollisionContext&) {
	// 敵の掴み・ノックバック判定に使う。空振りの可否とは独立。
	if (event.selfPart == CollisionPart::Attack && event.other.CompareTag(CollisionTag::Enemy)) {
		SetEnableAttack(true);
	}
}

void Player::ApplyCollisionDisplacement(const Vector3& displacement) {
	transform_.translate += displacement;
	UpdateCollision();
}
