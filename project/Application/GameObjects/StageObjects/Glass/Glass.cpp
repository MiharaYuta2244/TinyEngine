#include "Glass.h"
#include "DebugCamera.h"
#include "GameObjects/Player/Player.h"

using namespace TinyEngine;
int Glass::index = 0;

Glass::Glass() { id_ = index++; }

void Glass::Initialize(EngineContext* ctx, const Transform& transform) {
	transform_ = transform;
	// 生成&初期化
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, "Cube.obj");
	render_->SetColor({1.0f, 1.0f, 1.0f, 0.2f});
	render_->SetEnableLighting(false);
}

void Glass::Update() {
	// 当たり判定の更新
	UpdateCollision();

	// 更新
	render_->Update(transform_);

	// ギズモ用当たり判定更新
	UpdateAABBForGizmo();
}

void Glass::Draw() {
	// 描画
	render_->Draw();
}

void Glass::UpdateCollision() {
	collision_ = AABB::FromCenterAndHalfExtentsXZ(transform_.translate, transform_.scale);
}

void Glass::OnCollisionEnter(const CollisionEvent& event, const CollisionContext& context) {
	if (!GetIsActive() || !event.other.CompareTag(CollisionTag::Player) || event.otherPart != CollisionPart::Attack) {
		return;
	}
	auto& player = static_cast<Player&>(event.other);
	const Vector2 direction = player.GetDirection();
	context.onGlassBreak(*this, {direction.x, 0.0f, direction.y});
	if (!context.camera.GetIsShake()) {
		context.camera.StartShake(0.15f, 0.15f);
	}
	if (auto* rumble = player.GetRumbleManager()) {
		rumble->TriggerGlassBreak();
	}
	SetIsActive(false);
}
