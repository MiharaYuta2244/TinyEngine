#include "Button.h"
#include "UI/TitlePalette.h"
#include <algorithm>
#include <cmath>
#include <numbers>

namespace {
constexpr float kSelectionDuration = 0.24f;
} // namespace

void Button::Initialize(EngineContext* ctx, TinyEngine::Font* font, const std::wstring& label, const Vector2& center, std::function<void()> onDecide) {
	onDecide_ = std::move(onDecide);
	position_ = center;

	text_ = std::make_unique<TinyEngine::TextSprite>();
	text_->Initialize(ctx, font, label);
	text_->SetAnchorPoint({0.5f, 0.5f});
	text_->SetPosition(center);
}

void Button::PlaySelectionFeedback() { selectionTimeLeft_ = kSelectionDuration; }

void Button::Update(bool isSelected, float deltaTime) {
	selectionTimeLeft_ = isSelected ? std::max(0.0f, selectionTimeLeft_ - deltaTime) : 0.0f;
	const float phase = std::numbers::pi_v<float> * selectionTimeLeft_ / kSelectionDuration;
	const float wave = std::sin(phase);
	const float pulse = wave * wave;

	if (!isEnabled_) {
		text_->SetColor(TitlePalette::MutedText);
	} else {
		text_->SetColor(isSelected ? TitlePalette::Gold : TitlePalette::Text);
	}

	text_->SetPosition({position_.x, position_.y - 5.0f * pulse});
	text_->SetScale(1.0f + 0.09f * pulse);
	text_->Update();
}

void Button::Draw() { text_->Draw(); }

void Button::DrawImGui(const char* label) {
#ifdef USE_IMGUI
	Vector2 pos = position_;
	if (ImGui::DragFloat2(label, &pos.x, 1.0f)) {
		SetPosition(pos);
	}
#endif
}
