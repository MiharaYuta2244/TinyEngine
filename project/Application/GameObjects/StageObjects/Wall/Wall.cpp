#include "Wall.h"

int Wall::index = 0;

Wall::Wall() { id_ = index++; }

void Wall::Initialize(EngineContext* ctx, const Transform& transform) {
	transform_ = transform;
	transform_.scale.y = 50.0f;

	// 描画用インスタンス生成&初期化
	render_ = std::make_unique<ObjectRender>();
	render_->Initialize(ctx, "Cube.obj");
	render_->SetTransform(transform_);
	render_->SetColor({0.022f, 0.027f, 0.047f, 1.0f});
	render_->SetEnableLighting(false);
	render_->GetObject3d()->SetEnableWallPattern(true);
}

void Wall::Update(float) {
	// 当たり判定更新
	collision_ = AABB::FromCenterAndHalfExtentsXZ(transform_.translate, transform_.scale);

	// 描画用インスタンス更新
	render_->Update(transform_);

	// ギズモ用当たり判定更新
	UpdateAABBForGizmo();
}

void Wall::Draw() {
	// 描画
	render_->Draw();
}
