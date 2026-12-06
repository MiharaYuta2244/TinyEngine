#include "EnemyBomb.h"
#include "Effect/EffectGenerator.h"
#include "Particle.h"

EnemyBomb::~EnemyBomb() = default;

void EnemyBomb::Initialize(EngineContext* ctx, Vector3 pos, Vector3 targetPos) {
	ctx_ = ctx;
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, "EnemyThrownBomb.obj");
	transform_.scale = {1, 1, 1};
	transform_.rotate = {0, 0, 0};
	transform_.translate = pos;

	Vector3 dir = targetPos - pos;
	dir = MathUtility::Normalize(dir);
	velocity_ = dir * speed_;

	// 爆破タイマーの初期化
	bombTimer_.Initialize(2.0f);
}

void EnemyBomb::Update(float deltaTime) {
	if (bombTimer_.IsEnd()) {
		blastElapsed_ += deltaTime;
	} else {
		transform_.translate += velocity_ * deltaTime;
		velocity_ -= velocity_ * damping_ * deltaTime;
		bombTimer_.Update(deltaTime);
		if (bombTimer_.IsEnd()) {
			// 爆発した位置で範囲を確定する
			UpdateBombCollision();
			EffectGenerator::CreateBombExplosionEffect(ctx_, bombCollision_, bombEffect_);
		} else {
			UpdateCollision();
			render_->Update(transform_);
			return;
		}
	}

	for (auto& particle : bombEffect_) {
		particle->Update();
	}

	std::erase_if(bombEffect_, [](const auto& particle) { return particle->IsFinished(); });
	isFinished_ = !IsExploded() && bombEffect_.empty();
}

void EnemyBomb::Draw() {
	if (!bombTimer_.IsEnd()) {
		// 本体描画
		render_->Draw();
	}

	// 爆発エフェクトの描画
	for (auto& particle : bombEffect_) {
		particle->Draw();
	}
}

void EnemyBomb::UpdateCollision() {
	Vector3 pos = transform_.translate;
	Vector3 scale = transform_.scale;
	collision_.min = {pos.x - (scale.x / 2.0f), pos.y - (scale.y / 2.0f), pos.z - (scale.z / 2.0f)};
	collision_.max = {pos.x + (scale.x / 2.0f), pos.y + (scale.y / 2.0f), pos.z + (scale.z / 2.0f)};
}

void EnemyBomb::UpdateBombCollision() {
	Vector3 pos = transform_.translate;
	bombCollision_.min = {pos.x - (bombScale_.x / 2.0f), pos.y - (bombScale_.y / 2.0f), pos.z - (bombScale_.z / 2.0f)};
	bombCollision_.max = {pos.x + (bombScale_.x / 2.0f), pos.y + (bombScale_.y / 2.0f), pos.z + (bombScale_.z / 2.0f)};
}

