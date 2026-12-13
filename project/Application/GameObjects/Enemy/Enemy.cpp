#include "Enemy.h"
#include "ColorPalette.h"
#include "Effect/EffectGenerator.h"
#include "EffectLibrary.h"
#include "EnemySettings.h"
#include "EnemySettingsMigration.h"
#include "Game/GameAudio.h"
#include "GameObjects/PlayTestConfig.h"
#include "GameObjects/Player/Player.h"
#include "Gameobjects/Enemy/Behavior/EnemyBehaviorFactory.h"
#include "MathOperator.h"
#include "ModelManager.h"
#include "Utility/GameplayTuning.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr TuningJson::Field<EnemySettings> kFields[] = {
    {"aimSpreadDegrees",    "Aim Spread (+/- deg)",              &EnemySettings::aimSpreadDegrees,    0.0f,  45.0f },
    {"heldShotDelay",       "Held Shot Delay (s)",               &EnemySettings::heldShotDelay,       0.05f, 5.0f  },
    {"thrownHitboxScale",   "Thrown Hitbox Scale (XZ)",          &EnemySettings::thrownHitboxScale,   1.0f,  3.0f  },
    {"postChaseTurnRadius", "Post-Chase Turn Radius",            &EnemySettings::postChaseTurnRadius, 0.0f,  30.0f },
    {"visionRadius",        "Vision Radius",                     &EnemySettings::visionRadius,        0.1f,  30.0f },
    {"visionAngleDegrees",  "Vision Angle (deg)",                &EnemySettings::visionAngleDegrees,  1.0f,  180.0f},
    {"hearingRadius",       "Hearing Radius",                    &EnemySettings::hearingRadius,       0.0f,  30.0f },
    {"hearingTurnSpeed",    "Turn Speed Toward Sound",           &EnemySettings::hearingTurnSpeed,    0.0f,  20.0f },
    {"turnSpeed",           "Turn Speed While Moving or Aiming", &EnemySettings::turnSpeed,           0.0f,  20.0f },
    {"patrolSpeed",         "Patrol Speed",                      &EnemySettings::patrolSpeed,         0.0f,  20.0f },
    {"chaseSpeed",          "Chase Speed",                       &EnemySettings::chaseSpeed,          0.0f,  30.0f },
    {"lostSightDuration",   "Time to Give Up Chase (s)",         &EnemySettings::lostSightDuration,   0.0f,  15.0f },
    {"pathUpdateInterval",  "Path Recalculation Interval (s)",   &EnemySettings::pathUpdateInterval,  0.05f, 5.0f  },
    {"shotInterval",        "Standard Shot Interval (s)",        &EnemySettings::shotInterval,        0.05f, 10.0f },
    {"burnDuration",        "Burn Duration (s, next ignition)",  &EnemySettings::burnDuration,        0.1f,  20.0f },
    {"burningSpeed",        "Movement Speed While Burning",      &EnemySettings::burningSpeed,        0.0f,  30.0f },
    {"throwPower",          "Throw Power",                       &EnemySettings::throwPower,          0.0f,  150.0f},
    {"throwFriction",       "Throw Friction",                    &EnemySettings::throwFriction,       0.1f,  15.0f },
    {"downDuration",        "Stun Duration (s)",                 &EnemySettings::downDuration,        0.1f,  20.0f },
};

auto& GetEnemyConfig() {
	static TuningJson::Config config("GameplayTuning/Enemy.json", kFields, [] { return TuningJson::LegacyGroup("enemy"); });
	return config;
}
} // namespace

const EnemySettings& EnemySettings::Get() { return GetEnemyConfig().Get(); }

nlohmann::json ReadLegacyEnemySettings(const char* type) {
	const auto legacy = TuningJson::ReadLegacyJson();
	if (!legacy.is_object()) {
		return nullptr;
	}

	auto settings = legacy.value("enemy", TuningJson::Json{});
	const auto health = legacy.value("enemyHealth", TuningJson::Json{});
	const auto hp = health.find(type);

	if ((settings.is_object() || settings.is_null()) && hp != health.end()) {
		settings["maxHP"] = *hp;
	}

	return settings;
}

#ifdef USE_IMGUI
void EnemySettings::DrawImGui() { GetEnemyConfig().DrawImGui("Enemy (shared)"); }
#endif

using namespace TinyEngine;

namespace {
const char* GetEnemyModel(EnemyType type) {
	switch (type) {
	case EnemyType::Shotgun:
		return "EnemyShotgun.gltf";
	case EnemyType::Bomber:
		return "EnemyBomber.gltf";
	case EnemyType::Assault:
		return "EnemyAssault.gltf";
	default:
		return "EnemyNormal.gltf";
	}
}

const char* GetGunModel(EnemyType type) { return type == EnemyType::Shotgun ? "EnemyShotgunGun.obj" : "EnemyPistol.obj"; }
} // namespace

int Enemy::index = 0;

Enemy::Enemy() { id_ = index++; }

void Enemy::Initialize(EngineContext* ctx, Vector3 pos, EnemyType type, DecalManager* bloodDecalManager) {
	ctx_ = ctx;
	ApplyType(type);

	transform_.scale = {0.4f, 0.4f, 0.4f};
	transform_.rotate = {0.0f, 0.0f, 0.0f};
	transform_.translate = pos;

	// 描画用インスタンスの生成&初期化
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, GetEnemyModel(GetEnemyType()));
	render_->SetTransform(transform_);
	render_->SetEnvScale(envScale_);
	render_->SetIsSkinning(true);

	// アニメーターの初期化
	animator_.Initialize(render_->GetObject3d());

	// 銃モデルの生成&初期化
	renderGun_ = std::make_unique<ObjectRender>();
	renderGun_->Initialize(ctx, GetGunModel(GetEnemyType()));
	renderGun_->SetTransform(transform_);
	renderGun_->SetEnvScale(envScale_);

	// AIインスタンス生成&初期化
	ai_ = std::make_unique<EnemyAI>();
	ai_->Initialize(&transform_, ctx, behavior_.get());

	// 視界インスタンス生成&初期化
	visionCone_ = std::make_unique<VisionCone>();
	Visionparam param = ai_->GetVisionParam();
	visionCone_->Initialize(ctx, param.radius, param.angle);

	// 血痕
	bloodDecalManager_ = bloodDecalManager;
}

void Enemy::Update(
    float deltaTime, Player* player, EnemyWeaponManager& enemyWeapons, const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager,
    const std::optional<Vector3>& distraction, uint32_t visionFrame) {
	if (isDead_) {
		return;
	}

	// ノックバックの更新処理
	flashTime_ = std::max(0.0f, flashTime_ - deltaTime);
	if (IsKnockBack()) {
		if (!trailCount_ || MathUtility::LengthSquared(transform_.translate - trail_[0]) >= 0.16f) {
			std::move_backward(trail_.begin(), trail_.end() - 1, trail_.end());
			trail_[0] = transform_.translate;
			trailCount_ = std::min(trailCount_ + 1, trail_.size());
		}
	} else {
		trailCount_ = 0;
	}

	UpdateKnockback(deltaTime);

	// ダウン時(ピヨピヨ状態)の処理
	if (isDown_) {
		downTimer_.Update(deltaTime);

		// ピヨピヨの更新
		if (piyoEffect_) {
			piyoEffect_->Update(deltaTime, transform_.translate);
		}

		if (downTimer_.IsEnd()) {
			isDown_ = false;
			piyoEffect_.reset(); // 復帰したら削除

			// 復帰時に掴まれている場合はHold状態を壊さない
			if (ai_->GetState() == EnemyAI::State::Down) {
				ai_->SetState(EnemyAI::State::Normal);
				ai_->ResetShotTimer();
			}
		}

		UpdateCollision();
		UpdateAABBForGizmo();
		return;
	}

	for (auto& particle : burnParticles_) {
		particle->SetTranslate(transform_.translate + Vector3{0.0f, 0.8f, 0.0f});
		particle->Update();
	}
	std::erase_if(burnParticles_, [](const auto& particle) { return particle->IsFinished(); });

	// タイマーの更新(無敵・点滅)
	UpdateTimers(deltaTime);

	// 停止状態の時は早期リターン
	if (!isMove_ && !IsBurning()) {
		return;
	}

	// AI更新前の座標を記録
	Vector3 prevPos = transform_.translate;

	// AIインスタンス更新
	ai_->Update(deltaTime, player, enemyWeapons, obstacles, doorManager, glassManager, distraction);

	// アニメーション更新処理
	UpdateAnimation(prevPos);

	// プレイヤー発見時に「!」マークの生成
	if (lastState != ai_->GetState() && ai_->GetState() == EnemyAI::State::Vigilance) {
		GenerateExMark();
	}

	// 状態に応じた視界の更新処理
	UpdateVisionCone(obstacles, doorManager, glassManager, visionFrame);

	// 「!」マークのアニメーションが終了していれば「!」マークインスタンスを削除
	if (exclamationMark_) {
		if (!exclamationMark_->IsFinishedAnimation()) {
			exclamationMark_.reset();
			exclamationMark_ = nullptr;
		}
	}

	// 「!」マークの更新
	if (exclamationMark_) {
		exclamationMark_->Update(deltaTime, transform_.translate);
	}

	// 敵AIの状態を記録
	lastState = ai_->GetState();

	// 当たり判定更新　衝突判定用
	UpdateCollision();

	// ギズモ用当たり判定更新
	UpdateAABBForGizmo();
}

void Enemy::PostUpdate() {
	// エディターでの変更は、次のスキニング処理を記録する前に反映する
	if (appearanceDirty_) {
		const EnemyType type = GetEnemyType();
		render_->SetModel(GetEnemyModel(type));
		const char* gunModel = GetGunModel(type);
		if (renderGun_->GetFilepath() != gunModel) {
			renderGun_->SetModel(gunModel);
		}
		appearanceDirty_ = false;
	}

	// 押し戻しを反映したAABBの再計算
	UpdateCollision();

	// 正しい座標で描画用インスタンスの更新
	render_->Update(transform_);

	// ボーン座標が最新になった後で足跡を置く
	UpdateFootprint();

	// 銃はグリップを原点にし、銃口をローカルの+Zに向けている
	const Vector3 hand = render_->GetObject3d()->GetBonePos(L"ボーン.007", true);
	const Transform gunPose{
	    transform_.scale, {0.0f, transform_.rotate.y, 0.0f},
         hand
    };

	renderGun_->Update(gunPose);

	if (!IsDead()) {
		// OBJの銃口面の中心。ショットガンは左右の銃口の間を射線の起点にする
		Vector3 muzzleOffset = GetEnemyType() == EnemyType::Shotgun ? Vector3{0.0f, 0.49f, 3.38f} : Vector3{0.0f, 0.45f, 1.57f};
		auto gunWorld = MathUtility::MakeAffineMatrix(gunPose.scale, gunPose.rotate, gunPose.translate);
		const Vector3 muzzle = MathUtility::Transform(muzzleOffset, gunWorld);

		const auto direction = ai_->FirePendingShot(muzzle, GetCollisionId());

		// 発射予約時にタイマーはリセット済みなので、実際の発射を収縮の終点にする
		UpdateChargeEffect(muzzle, direction ? 1.0f : ai_->GetShotProgress());

		if (direction) {
			EffectGenerator::CreateMuzzleFlash(ctx_, muzzle, *direction, muzzleParticles_);
		}
	} else {
		chargeParticle_.reset();
		chargeRing_.reset();
	}
}

void Enemy::Draw(const VisualPalette& palette) {
	render_->GetObject3d()->SetHitFlash(std::min(1.0f, flashTime_ / 0.055f));

	if (isDead_ && flashTime_ > 0.0f) {
		render_->Draw();
	}

	if (!isDead_) {
		if (isBlinkVisible_ || flashTime_ > 0.0f) {
			render_->Draw();
			renderGun_->Draw();
			if (IsKnockBack()) {
				render_->GetObject3d()->DrawAfterimages(trail_.data(), trailCount_);
			}
		}

		// 「!」マークの描画
		if (!isDown_ && isMove_ && exclamationMark_) {
			exclamationMark_->Draw();
		}

		// ピヨピヨの描画
		if (isDown_ && piyoEffect_) {
			piyoEffect_->Draw();
		}

		for (auto& particle : burnParticles_) {
			particle->Draw();
		}

		// マズルフラッシュパーティクルの描画
		for (auto& particle : muzzleParticles_) {
			particle->Draw();
		}

		// 警戒・拘束時の視界色を、発射前の目盛りとリングにも反映する
		if (!isDown_ && isMove_ && (chargeParticle_ || chargeRing_)) {
			const auto role = GetVisionColorRole();
			const auto& color = GetVisualColor(palette, role);
			const bool useTint = HasCustomVisionColor(palette, role);
			const Vector4 tint = useTint ? Vector4{color.x, color.y, color.z, 1.0f} : Vector4{1.0f, 1.0f, 1.0f, 1.0f};

			if (chargeParticle_) {
				chargeParticle_->SetColor(tint, useTint);
				chargeParticle_->Draw();
			}

			if (chargeRing_) {
				chargeRing_->SetColor(tint, useTint);
				chargeRing_->Draw();
			}
		}
	}
}

void Enemy::DrawVision(const VisualPalette& palette) {
	if (isDead_) {
		return;
	}

	// 視界の描画
	if (enableMove_ && !isDown_ && !IsBurning()) {
		const auto role = GetVisionColorRole();
		visionCone_->SetColor(GetVisualColor(palette, role), HasCustomVisionColor(palette, role));
		visionCone_->Draw();
	}
}

VisualColor Enemy::GetVisionColorRole() const {
	const auto state = ai_->GetState();
	return state == EnemyAI::State::Vigilance ? VisualColor::AlertVision : (state == EnemyAI::State::Hold ? VisualColor::HeldVision : VisualColor::NormalVision);
}

float Enemy::GetKnockBackPower() const { return EnemySettings::Get().throwPower; }

float Enemy::GetKnockBackFriction() const { return EnemySettings::Get().throwFriction; }

void Enemy::SignalImpact() {
	flashTime_ = 0.088f;
	impactPending_ = true;
	impactPosition_ = transform_.translate;
}

void Enemy::StartKnockBack(Vector3 dir) {
	// 入力方向ベクトルを正規化
	if (dir.x != 0.0f || dir.z != 0.0f) {
		dir = MathUtility::Normalize(dir);
	} else {
		return;
	}

	SignalImpact();
	trailCount_ = 0;

	// 瞬時に初速を与える
	const float power = GetKnockBackPower();
	velocity_ = {dir.x * power, 0.0f, dir.z * power};
}

void Enemy::Kill() {
	if (isDead_) {
		return;
	}

	isDead_ = true;

	// 血痕の生成
	AddBloodDecal();
}

void Enemy::Damage() {
	if (isDead_) {
		return;
	}

	// 無敵時間中は早期リターン
	if (invincibleTimer_ > 0.0f) {
		return;
	}

	SignalImpact();
	hp_--;
	if (hp_ <= 0) {
		Kill();
	} else {
		ai_->SetState(EnemyAI::State::Normal);
		ai_->ResetShotTimer();

		// 血痕の生成
		AddBloodDecal();
	}

	damageBlinkTimer_ = 1.0f; // 点滅させる時間を設定
	isBlinkVisible_ = true;   // 点滅用のフラグを立てる
	invincibleTimer_ = 0.5f;  // 無敵時間の設定
}

void Enemy::UpdateCollision() {
	Vector3 pos = transform_.translate;
	bodyCol_.max = {pos.x + 0.5f, pos.y + 0.5f, pos.z + 0.5f};
	bodyCol_.min = {pos.x - 0.5f, pos.y - 0.5f, pos.z - 0.5f};
}

AABB Enemy::GetBeamHitBounds() const {
	AABB bounds = GetBodyCol();
	const auto* model = ctx_->modelManager->FindModel(GetEnemyModel(GetEnemyType()));
	auto root = model->GetModelData().rootNode.localMatrix;

	// 敵モデルのルートには描画時に適用される高さのオフセットがある
	Vector3 localHead{0.0f, model->GetLocalBounds().max.y, 0.0f};
	const float headHeight = MathUtility::Transform(localHead, root).y;
	bounds.max.y = std::max(bounds.max.y, transform_.translate.y + headHeight * std::abs(transform_.scale.y));
	return bounds;
}

AABB Enemy::GetImpactBounds() const {
	AABB bounds = GetBodyCol();
	if (IsKnockBack()) {
		const float extraScale = (EnemySettings::Get().thrownHitboxScale - 1.0f) * 0.5f;
		const Vector3 padding{(bounds.max.x - bounds.min.x) * extraScale, 0.0f, (bounds.max.z - bounds.min.z) * extraScale};
		bounds.min -= padding;
		bounds.max += padding;
	}
	return bounds;
}

void Enemy::GenerateExMark() {
	// 「!」マークインスタンス生成&初期化
	exclamationMark_ = std::make_unique<ExclamationMark>();
	Vector3 pos = {transform_.translate.x, transform_.translate.y + 1.0f, transform_.translate.z};
	exclamationMark_->Initialize(ctx_, transform_.translate);
}

void Enemy::SetAIState(EnemyAI::State state) {
	if (ai_) {
		ai_->SetState(state);
	}
}

void Enemy::StopKnockback() { velocity_ = {0.0f, 0.0f, 0.0f}; }

void Enemy::AddBloodDecal() {
	Vector3 basePos = transform_.translate;
	Vector3 finalPos;
	finalPos.x = basePos.x;
	finalPos.y = 0.1f;
	finalPos.z = basePos.z;
	bloodDecalManager_->AddDecal("Blood.png", finalPos, {std::numbers::pi_v<float> / 2.0f, 0, 0}, {4, 4, 1}, GetVisualColor(kStandardPalette, VisualColor::EnemyBlood), 4.0f, 2.0f, kEnemyBloodLayer);
}

void Enemy::ApplyType(EnemyType type) {
	if (render_ && GetEnemyType() != type) {
		appearanceDirty_ = true;
	}

	behavior_ = EnemyBehaviorFactory::Create(type);
	hp_ = behavior_->GetMaxHP();

	if (ai_) {
		ai_->SetBehavior(behavior_.get());
	}
}

void Enemy::Ignite() {
	if (isDead_ || IsBurning()) {
		return;
	}

	ai_->Ignite();
	isDown_ = false;
	piyoEffect_.reset();
	exclamationMark_.reset();
	chargeParticle_.reset();
	chargeRing_.reset();
	StopKnockback();
	burnParticles_.clear();
	EffectLibrary::Get().Spawn(ctx_, "EnemyBurning", transform_.translate + Vector3{0.0f, 0.8f, 0.0f}, burnParticles_);

	for (auto& particle : burnParticles_) {
		particle->SetEmitMode(false, EnemySettings::Get().burnDuration);
	}
}

void Enemy::StartDown() { StartDown(EnemySettings::Get().downDuration); }

void Enemy::StartDown(float duration) {
	if (isDead_ || isDown_ || IsBurning()) {
		return;
	}

	isDown_ = true;
	downTimer_.Initialize(duration);

	ai_->SetState(EnemyAI::State::Down);
	ai_->ResetShotTimer();

	// チャージエフェクトや「!」マークを消去
	exclamationMark_.reset();
	chargeParticle_.reset();
	chargeRing_.reset();

	// 吹き飛び中などの速度も止めておく
	velocity_ = {0.0f, 0.0f, 0.0f};

	// ダウン開始時にピヨピヨSEを再生
	TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::Piyo, 0.3f);

	// ピヨピヨ演出の開始
	piyoEffect_ = std::make_unique<PiyoEffect>();
	piyoEffect_->Initialize(ctx_);
}

void Enemy::PlayDeathEffect(std::list<std::unique_ptr<Particle>>& container) { behavior_->OnDeath(ctx_, transform_.translate, container); }

void Enemy::UpdateFootprint() {
	if (!footprintManager_) {
		return;
	}

	// 初回は基準位置を記録するだけ
	if (!hasLastFootprintPos_) {
		lastFootprintCheckPos_ = transform_.translate;
		hasLastFootprintPos_ = true;
		return;
	}

	Vector3 delta = transform_.translate - lastFootprintCheckPos_;
	delta.y = 0.0f;
	lastFootprintCheckPos_ = transform_.translate;

	// ノックバック・ダウン・拘束中は歩いていないので足跡を残さない
	if (isDown_ || IsKnockBack() || ai_->GetState() == EnemyAI::State::Hold) {
		strideAccum_ = 0.0f;
		return;
	}

	strideAccum_ += MathUtility::Length(delta);
	if (strideAccum_ < strideLength_) {
		return;
	}
	strideAccum_ -= strideLength_;

	// 左右交互にその足のボーン座標へ配置
	const std::wstring boneName = isNextFootLeft_ ? L"ボーン.011" : L"ボーン.019";
	Vector3 footPos = render_->GetBonePos(boneName);

	// ボーンが見つからない場合はGetBonePosが(0,0,0)を返すので、本体座標で代用
	if (footPos.x == 0.0f && footPos.y == 0.0f && footPos.z == 0.0f) {
		footPos = transform_.translate;
	}

	footprintManager_->Add(footPos, transform_.rotate.y, isNextFootLeft_);
	isNextFootLeft_ = !isNextFootLeft_;
}

void Enemy::UpdateTimers(float deltaTime) {
	// 無敵タイマー更新
	if (invincibleTimer_ > 0.0f) {
		invincibleTimer_ -= deltaTime;
	}

	// 点滅タイマー更新
	if (damageBlinkTimer_ > 0.0f) {
		damageBlinkTimer_ -= deltaTime;

		constexpr float blinkInterval = 0.05f;

		if (fmod(damageBlinkTimer_, blinkInterval * 2) < blinkInterval) {
			isBlinkVisible_ = false;
		} else {
			isBlinkVisible_ = true;
		}
	} else {
		isBlinkVisible_ = true;
	}
}

void Enemy::UpdateMuzzleParticles() {
	for (auto& particle : muzzleParticles_) {
		particle->Update();
	}
	std::erase_if(muzzleParticles_, [](const std::unique_ptr<Particle>& p) { return p->IsFinished(); });
}

void Enemy::UpdateChargeEffect(const Vector3& muzzle, float t) {
	// 半径ゼロのフレームは描画せず、発射光に切り替える。中断時も残さない
	if (t >= 1.0f || isDown_ || !isMove_ || !ai_->IsCharging()) {
		chargeParticle_.reset();
		chargeRing_.reset();
		return;
	}

	// 生成
	if (!chargeParticle_) {
		chargeParticle_ = std::make_unique<Particle>();
		chargeParticle_->Initialize(ctx_, transform_.translate, "white.png", nullptr, nullptr, ParticleMeshType::Square);

		chargeRing_ = std::make_unique<Particle>();
		chargeRing_->Initialize(ctx_, transform_.translate, "white.png", nullptr, nullptr, ParticleMeshType::ThinRing);
		chargeRing_->SetBlendMode(ParticleBlendMode::Alpha);
	}

	// 終盤で収縮を加速し、輪と目盛りを同じ比率で銃口へ収束させる
	const float remaining = 1.0f - t * t;
	const float radius = 3.2f * remaining;
	const Vector3 start = transform_.translate + Vector3{0, 1.55f, 0};
	const Vector3 center = muzzle + (start - muzzle) * remaining;
	constexpr float pitch = std::numbers::pi_v<float> * 0.5f;

	// 水平なThinRingの外周に濃い縁を残し、明るい床でも輪郭を見せる
	std::array<Particle::RenderInstance, 2> rings{};
	for (auto& ring : rings) {
		ring.transform.translate = center;
		ring.transform.rotate = {pitch, 0, 0};
	}

	rings[0].transform.scale = {radius, radius, 1};
	rings[0].color = {0.38f, 0.025f, 0.01f, 0.9f};
	const float inner = radius * 0.96f;
	rings[1].transform.scale = {inner, inner, 1};
	rings[1].color = {1.0f, 0.12f + 0.68f * t * t, 0.04f + 0.28f * t * t, 1};
	chargeRing_->SetRenderInstances(rings);

	std::array<Particle::RenderInstance, 8> lines{};
	for (size_t i = 0; i < lines.size(); ++i) {
		const float angle = transform_.rotate.y + static_cast<float>(i) * std::numbers::pi_v<float> / 4.0f;
		const Vector3 radial{std::sin(angle), 0, std::cos(angle)};
		const float halfLength = (i % 2 ? 0.09f : 0.18f) * remaining;
		auto& line = lines[i];
		line.transform.translate = center + radial * (radius + 0.06f * remaining + halfLength);
		line.transform.rotate = {pitch, angle, 0};
		line.transform.scale = {0.04f * remaining, halfLength, 1};
		line.color = rings[1].color;
	}
	chargeParticle_->SetRenderInstances(lines);
}

void Enemy::UpdateVisionCone(const std::vector<AABB>& obstacles, DoorManager* doorManager, GlassManager* glassManager, uint32_t visionFrame) {
	const bool obscure = PlaytestConfig::obscureMode;
	visionCone_->SetIgnoreObstacles(obscure);

	// 警戒中と拘束中は射撃ゲージを表示する
	const auto state = ai_->GetState();
	const bool showCharge = !obscure && (state == EnemyAI::State::Vigilance || state == EnemyAI::State::Hold);
	visionCone_->SetChargeProgress(showCharge ? ai_->GetShotProgress() : 0.0f);

	// 視界
	const auto vision = ai_->GetVisionParam();
	visionCone_->SetDimensions(vision.radius, vision.angle);
	visionCone_->SetTranslate(transform_.translate);
	visionCone_->SetRotate(transform_.rotate);
	visionCone_->Update(obstacles, doorManager->GetObjects(), glassManager->GetObjects(), visionFrame);
}

void Enemy::UpdateKnockback(float deltaTime) { transform_.translate += Knockback::Advance(velocity_, GetKnockBackFriction(), deltaTime); }

void Enemy::UpdateAnimation(Vector3 prevPos) {
	const float dx = transform_.translate.x - prevPos.x;
	const float dz = transform_.translate.z - prevPos.z;
	animator_.Update(ai_->GetState(), (dx * dx + dz * dz) > 0.0001f); // 移動時のみ更新
}

void Enemy::OnCollisionEnter(const CollisionEvent& event, const CollisionContext& context) {
	if (IsDead()) {
		return;
	}

	if (event.other.CompareTag(CollisionTag::Barricade) && event.otherPart == CollisionPart::Thrown) {
		// バリケードに投げられると死亡
		SignalImpact();
		Kill();
	} else if (event.other.CompareTag(CollisionTag::EnemyBullet)) {
		// 敵の弾に当たったらダメージ
		Damage();
	}

	// ダメージ判定後死亡したら
	if (IsDead()) {
		context.onEnemyDeath(*this);
	}
}

void Enemy::OnCollisionStay(const CollisionEvent& event, const CollisionContext& context) {
	if (IsDead()) {
		return;
	}

	switch (event.other.GetTag()) {
	case CollisionTag::Wall:
	case CollisionTag::Door:
	case CollisionTag::Barricade:
		// ノックバック中にステージオブジェクトに当たると死亡
		if (event.otherPart == CollisionPart::Body && IsKnockBack()) {
			hitWall_ = true;
			flashTime_ = 0.088f;
			Kill();
			context.onEnemyDeath(*this);
		}
		break;
	case CollisionTag::Enemy: {
		auto& other = static_cast<Enemy&>(event.other);
		if (other.IsDead() || (!IsKnockBack() && !other.IsKnockBack())) {
			break;
		}

		// ノックバック状態の敵と当たるとダメージ処理
		Damage();
		other.Damage();
		StopKnockback();
		other.StopKnockback();

		// 死んだ場合
		if (IsDead()) {
			context.onEnemyDeath(*this);
		}

		// 当たった相手が死んだ場合
		if (other.IsDead()) {
			context.onEnemyDeath(other);
		}

		break;
	}
	default:
		break;
	}
}

void Enemy::ApplyCollisionDisplacement(const Vector3& displacement) {
	transform_.translate += displacement;
	UpdateCollision();
}
