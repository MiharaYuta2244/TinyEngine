#include "DecideEffect.h"

using namespace TinyEngine;

void DecideEffect::Initialize(EngineContext* ctx) {
	ctx_ = ctx;

	// 1枚目
	spriteFirst_ = std::make_unique<Sprite>();
	spriteFirst_->Initialize(ctx, "white.png");
	spriteFirst_->SetSize(startSize_);
	spriteFirst_->SetAnchorPoint({0.5f, 0.5f});
	spriteFirst_->SetColor(spriteFirstColor_);

	// 2枚目
	spriteSecond_ = std::make_unique<Sprite>();
	spriteSecond_->Initialize(ctx, "white.png");
	spriteSecond_->SetSize(startSize_);
	spriteSecond_->SetAnchorPoint({0.5f, 0.5f});
	spriteSecond_->SetColor(spriteSecondColor_);
}

void DecideEffect::Update(float deltaTime) {
#ifdef USE_IMGUI
	if (ctx_->editorVisible) {
		ImGui::Begin("DecideEffect");
		ImGui::ColorEdit4("First Color", &spriteFirstColor_.x);
		ImGui::ColorEdit4("Second Color", &spriteSecondColor_.x);
		ImGui::End();
	}
#endif

	if (!isStartAnimation_) {
		return;
	}

	widthAnim_.anim.Update(deltaTime, widthAnim_.temp);
	heightAnim_.anim.Update(deltaTime, heightAnim_.temp);
	secondWidthAnim_.anim.Update(deltaTime, secondWidthAnim_.temp);
	secondHeightAnim_.anim.Update(deltaTime, secondHeightAnim_.temp);
	secondAlphaAnim_.anim.Update(deltaTime, secondAlphaAnim_.temp);
	isStartAnimation_ = secondAlphaAnim_.anim.GetIsActive();

	// 終了フレームにも補間の終値を適用する
	spriteFirst_->SetSize({widthAnim_.temp, heightAnim_.temp});
	spriteFirst_->SetColor(spriteFirstColor_);
	spriteFirst_->Update();
	spriteSecond_->SetSize({secondWidthAnim_.temp, secondHeightAnim_.temp});
	auto secondColor = spriteSecondColor_;
	secondColor.w *= secondAlphaAnim_.temp;
	spriteSecond_->SetColor(secondColor);
	spriteSecond_->Update();
}

void DecideEffect::Draw() {
	if (isStartAnimation_) {
		spriteFirst_->Draw();
		spriteSecond_->Draw();
	}
}

void DecideEffect::StartAnimation(Vector2 pos) {
	const Vector2 center = pos + (startSize_ / 2.0f);
	spriteFirst_->SetPosition(center);
	spriteSecond_->SetPosition(center);
	isStartAnimation_ = true;

	// 1枚目
	widthAnim_.anim.Start(startSize_.x, endSize_.x, 0.2f, EaseType::EASEOUTCUBIC);
	heightAnim_.anim.Start(startSize_.y, endSize_.y, 0.2f, EaseType::EASEOUTCUBIC);

	// 2枚目
	secondWidthAnim_.anim.Start(startSize_.x, secondEndSize_.x, 0.3f, EaseType::EASEOUTCUBIC);
	secondHeightAnim_.anim.Start(startSize_.y, secondEndSize_.y, 0.3f, EaseType::EASEOUTCUBIC);
	secondAlphaAnim_.anim.Start(1.0f, 0.0f, 0.3f, EaseType::EASEOUTCUBIC);
}

