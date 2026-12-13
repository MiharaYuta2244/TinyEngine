#include "OptionMenu.h"
#include "AudioManager.h"
#include "ColorPreviewScene.h"
#include "InputBindings.h"
#include "Utility/SettingsStorage.h"
#include <algorithm>
#include <cmath>
#include <utility>

namespace {
constexpr std::array<const wchar_t*, static_cast<std::size_t>(VisualColor::Count)> kColorLabels = {
    L"プレイヤー", L"低HP警告枠", L"発光・通常", L"発光・注意", L"発光・危険", L"視界・通常", L"視界・警戒", L"視界・拘束", L"プレイヤーの血痕", L"敵の血痕",
};

constexpr std::array<const wchar_t*, static_cast<std::size_t>(VisualPreset::Count)> kPresetNames = {
    L"標準",
    L"青と黄",
    L"高コントラスト",
    L"カスタム",
};
constexpr std::array kColorChoiceLabels{L"プリセット", L"調整対象"};

constexpr float kSelectorOffsetX = 130.0f;
constexpr float kSelectorWidth = 224.0f;
constexpr float kSelectorHeight = 32.0f;
constexpr float kArrowWidth = 42.0f;
constexpr Vector2 kChoicePanelOrigin{732.0f, 190.0f};
constexpr float kChoicePanelWidth = 310.0f;
constexpr float kChoiceHeaderHeight = 46.0f;
constexpr float kChoiceRowHeight = 30.0f;

constexpr int kSwatchColumns = 8;
constexpr int kSwatchMenuRow = 2;
constexpr Vector2 kSwatchOrigin{88.0f, 478.0f};
constexpr Vector2 kSwatchSize{37.0f, 23.0f};
constexpr Vector2 kPreviewOrigin{500.0f, 178.0f};
constexpr Vector2 kPreviewSize{684.0f, 384.75f};
constexpr Vector2 kTitlePreviewOrigin{602.0f, 215.0f};
constexpr Vector2 kTitlePreviewSize{576.0f, 324.0f};
constexpr Vector4 kTitleFocus{1.0f, 0.45f, 0.38f, 1.0f};

constexpr std::array<unsigned, 32> kSwatchRgb = {
    0x6f141f, 0x8a3e17, 0x776017, 0x235c23, 0x135e64, 0x173c79, 0x512675, 0x71305c, 0xe43343, 0xf37320, 0xf3c02a, 0x55b841, 0x17bba9, 0x3989ee, 0x8248da, 0xdc4897,
    0xff9c92, 0xffbb82, 0xffef83, 0xb8ed83, 0x94f1e7, 0xa7d8ff, 0xceaeff, 0xffa4d4, 0x000000, 0x262626, 0x4c4c4c, 0x737373, 0x999999, 0xbfbfbf, 0xe6e6e6, 0xffffff,
};

constexpr Vector4 SwatchColor(unsigned rgb) { return {static_cast<float>((rgb >> 16) & 255u) / 255.0f, static_cast<float>((rgb >> 8) & 255u) / 255.0f, static_cast<float>(rgb & 255u) / 255.0f, 1.0f}; }

float ChoicePanelHeight(std::size_t count) { return kChoiceHeaderHeight + static_cast<float>(count) * kChoiceRowHeight + 8.0f; }

MenuLayoutParameters TitleLayout(bool colorEditor) {
	MenuLayoutParameters layout;
	layout.position = colorEditor ? Vector2{91.0f, 189.0f} : Vector2{631.0f, 174.0f};
	layout.headingPosition = {layout.position.x - 20.0f, 106.0f};
	layout.headingScale = 1.40f;
	layout.helpPosition = {92.0f, 647.0f};
	layout.helpScale = 0.92f;
	layout.rowSpacing = colorEditor ? 38.0f : 56.0f;
	layout.textScale = colorEditor ? 0.70f : 0.74f;
	layout.selectorSize = colorEditor ? Vector2{465.0f, 34.0f} : Vector2{568.0f, 52.0f};
	layout.controlOffsetX = colorEditor ? 235.0f : 321.0f;
	layout.controlSize = colorEditor ? Vector2{140.0f, 16.0f} : Vector2{155.0f, 25.0f};
	layout.scrollBarOffsetX = 555.0f;
	layout.colors.text = {0.78f, 0.79f, 0.80f, 1.0f};
	layout.colors.selectedText = kTitleFocus;
	layout.colors.accent = {0.28f, 0.44f, 0.70f, 1.0f};
	layout.colors.controlBackground = {0.065f, 0.10f, 0.16f, 1.0f};
	layout.colors.controlEmpty = {0.018f, 0.029f, 0.046f, 1.0f};
	layout.colors.controlText = {0.012f, 0.022f, 0.038f, 1.0f};
	layout.colors.inactiveControlText = {0.71f, 0.73f, 0.76f, 1.0f};
	layout.colors.heading = {0.95f, 0.98f, 0.98f, 1.0f};
	layout.colors.help = {0.72f, 0.82f, 0.84f, 1.0f};
	layout.colors.scrollTrack = {0.17f, 0.22f, 0.29f, 1.0f};
	layout.colors.scrollThumb = {0.48f, 0.55f, 0.65f, 1.0f};
	return layout;
}

void DrawSprite(TinyEngine::Sprite& sprite, Vector2 position, Vector2 size, Vector4 color) {
	sprite.SetPosition(position);
	sprite.SetSize(size);
	sprite.SetColor(color);
	sprite.Update();
	sprite.Draw();
}

void DrawMenuText(TinyEngine::TextSprite& text, Vector2 position, float scale, Vector4 color) {
	text.SetPosition(position);
	text.SetScale(scale);
	text.SetColor(color);
	text.Update();
	text.Draw();
}

bool SameRgb(const Vector4& lhs, const Vector4& rhs) {
	return std::lround(lhs.x * 255.0f) == std::lround(rhs.x * 255.0f) && std::lround(lhs.y * 255.0f) == std::lround(rhs.y * 255.0f) && std::lround(lhs.z * 255.0f) == std::lround(rhs.z * 255.0f);
}
} // namespace

OptionMenu::OptionMenu() = default;
OptionMenu::~OptionMenu() = default;

void OptionMenu::Initialize(EngineContext* ctx, TinyEngine::Font& menuFont, DecideEffect& decideEffect, PostEffectSettings* effects, std::function<void()> onClose, Presentation presentation) {
	effects_ = effects;
	ctx_ = ctx;
	presentation_ = presentation;
	onClose_ = std::move(onClose);
	if (presentation_ == Presentation::Title) {
		titlePreviewFrame_.Initialize(ctx, "white.png");
	} else {
		settingsPanel_.Initialize(ctx, "white.png");
	}

	// 各階層の表示位置とスクロール範囲を統一する
	for (int i = 0; i < static_cast<int>(menus_.size()); ++i) {
		auto& menu = menus_[i];
		menu = std::make_unique<MenuList>();

		menu->Initialize(ctx, menuFont, decideEffect);
		menu->SetStartPos({400.0f, 290.0f});
		menu->SetOffsetY(46.0f);
		menu->SetVisibleCount(7);
	}

	// 最上位では設定の種類を選び、詳細は対応する子階層で変更する
	auto& root = Menu(Page::Root);
	root.AddItem(L"ポストエフェクト設定", [this]() { Enter(Page::Effects); });
	root.AddItem(L"入力設定", [this]() { Enter(Page::Input); });
	root.AddItem(L"オーディオ設定", [this]() { Enter(Page::Audio); });
	root.AddItem(L"アクセシビリティ", [this]() { Enter(Page::Accessibility); });
	root.AddItem(L"戻る", [this]() { onClose_(); });

	// チェック項目は共有設定を直接参照し、変更をゲーム側にも反映する
	auto& pfx = Menu(Page::Effects);
	pfx.AddToggleItem(L"低HP警告", &effects->lowHealthWarningEnabled);
	pfx.AddToggleItem(L"ブルーム", &effects->bloomEnabled);
	pfx.AddToggleItem(L"周辺減光", &effects->vignetteEnabled);
	pfx.AddToggleItem(L"放射状ぼかし", &effects->radialBlurEnabled);
	pfx.AddToggleItem(L"ノイズ", &effects->glitchEnabled);
	pfx.AddToggleItem(L"走査線", &effects->scanlineEnabled);
	pfx.AddToggleItem(L"ブラウン管風", &effects->barrelDistortionEnabled);
	pfx.AddToggleItem(L"ぼかし", &effects->blurEnabled);
	pfx.AddToggleItem(L"死亡時のエフェクト", &effects->deathEffectEnabled);
	pfx.AddToggleItem(L"輪郭線", &effects->outlineEnabled);
	pfx.AddItem(L"戻る", [this]() { Enter(Page::Root); });

	auto& input = Menu(Page::Input);
	input.AddItem(L"キーボード・マウス", [this]() { Enter(Page::Keyboard); });
	input.AddItem(L"ゲームパッド", [this]() { Enter(Page::Gamepad); });
	input.AddItem(L"戻る", [this]() { Enter(Page::Root); });

	// 入力機器ごとに操作一覧を作り、選択した操作だけを割り当て待ちにする
	for (bool controller : {false, true}) {
		auto& menu = Menu(controller ? Page::Gamepad : Page::Keyboard);
		for (int i = 0; i < InputBindings::kActionCount; ++i) {
			menu.AddItem(
			    ActionName(i),
			    [this, i, controller]() {
				    captureAction_ = i;
				    capturePad_ = controller;
				    captureArmed_ = false;
			    },
			    true);
			// 入れ替え後の割り当てや入力待ちの状態を、表示時に取得する
			menu.SetDynamicLabel([this, i, controller]() {
				if (captureAction_ == i && capturePad_ == controller) {
					return ActionName(i) + L" : [入力してください]";
				}
				const auto& bindings = controller ? InputBindings::Get().pad : InputBindings::Get().keyboard;
				return ActionName(i) + L" : " + InputBindings::Name(controller, bindings[i]);
			});
		}

		menu.AddItem(
		    L"初期値に戻す",
		    [controller]() {
			    if (controller) {
				    InputBindings::Get().ResetPad();
			    } else {
				    InputBindings::Get().ResetKeyboard();
			    }
		    },
		    true);
		menu.AddItem(L"戻る", [this]() { Enter(Page::Input); });
	}

	// スライダーの操作を種類ごとの全体音量に即時反映する
	auto& audio = Menu(Page::Audio);
	audio.AddSliderItem(L"BGM", []() { return TinyEngine::AudioManager::Get().GetBGMVolume(); }, [](float value) { TinyEngine::AudioManager::Get().SetBGMVolume(value); });
	audio.AddSliderItem(L"SE", []() { return TinyEngine::AudioManager::Get().GetSEVolume(); }, [](float value) { TinyEngine::AudioManager::Get().SetSEVolume(value); });
	audio.AddItem(L"戻る", [this]() { Enter(Page::Root); });

	auto& accessibility = Menu(Page::Accessibility);
	accessibility.AddItem(L"カラー設定", [this]() { Enter(Page::Colors); });
	accessibility.AddToggleItem(L"HPを表示", &effects->numericHealthDisplay);
	accessibility.AddToggleItem(L"カメラの揺れを抑える", &effects->disableCameraShake);
	accessibility.AddToggleItem(L"低HP警告枠の点滅を止める", &effects->steadyLowHealthWarning);
	accessibility.AddToggleItem(L"掴む操作を切り替え式にする", &InputBindings::Get().toggleGrab);
	accessibility.AddItem(L"戻る", [this]() { Enter(Page::Root); });

	font_ = std::make_unique<TinyEngine::Font>();
	font_->Initialize(ctx, L"Dela Gothic One", 20, TinyEngine::Font::MakeJapaneseCharSet(true));
	heading_ = std::make_unique<TinyEngine::TextSprite>();
	heading_->Initialize(ctx, font_.get(), L"オプション");
	heading_->SetPosition({400.0f, 230.0f});
	help_ = std::make_unique<TinyEngine::TextSprite>();
	help_->Initialize(ctx, font_.get(), L"");
	help_->SetPosition({110.0f, 650.0f});
	InitializeColorMenu(ctx, decideEffect);

	for (int i = 0; i < static_cast<int>(menus_.size()); ++i) {
		const auto key = LayoutKey(kPages[i]);
		if (presentation_ == Presentation::Title) {
			const auto layout = TitleLayout(static_cast<Page>(i) == Page::Colors);
			menus_[i]->BindLayout(key, &layout);
			menus_[i]->SetTitleStyle();
		} else {
			menus_[i]->BindLayout(key);
		}
	}
}

std::string OptionMenu::LayoutKey(const PageInfo& info) const { return presentation_ == Presentation::Title ? std::string("title.") + info.layoutKey : info.layoutKey; }

Vector2 OptionMenu::SwatchPosition(int index) const {
	const bool title = presentation_ == Presentation::Title;
	const Vector2 origin = title ? Vector2{91.0f, 480.0f} : kSwatchOrigin;
	return {origin.x + static_cast<float>(index % kSwatchColumns) * (title ? 53.0f : 43.0f), origin.y + static_cast<float>(index / kSwatchColumns) * 29.0f};
}

void OptionMenu::InitializeColorMenu(EngineContext* ctx, DecideEffect& decideEffect) {
	auto& menu = Menu(Page::Colors);
	colorChoiceLayout_.position = {kChoicePanelOrigin.x + 20.0f, kChoicePanelOrigin.y + kChoiceHeaderHeight};
	colorChoiceLayout_.rowSpacing = kChoiceRowHeight;
	colorChoiceLayout_.textScale = 0.78f;
	colorChoiceLayout_.selectorSize = {kChoicePanelWidth, kChoiceRowHeight - 4.0f};
	colorChoiceLayout_.visibleCount = 0;
	colorChoicePanel_.Initialize(ctx, "white.png");
	colorChoiceFocus_.Initialize(ctx, "white.png");
	colorChoiceTitle_.Initialize(ctx, font_.get(), L"");
	colorChoiceTitle_.SetAnchorPoint({0.5f, 0.5f});

	for (std::size_t i = 0; i < kColorChoiceCount; ++i) {
		const auto choice = static_cast<ColorChoice>(i);
		const auto names = ColorChoices(choice);
		const int count = static_cast<int>(names.size());
		menu.AddItem(kColorChoiceLabels[i], [this, choice]() { OpenColorChoices(choice); }, true);
		menu.SetAdjustment([this, choice, count](int direction) {
			SetColorChoice(choice, ((ColorChoiceIndex(choice) + direction) % count + count) % count);
		});
		menu.SetPointerAdjustment([](Vector2 pointer) {
			const float x = pointer.x - kSelectorOffsetX;

			if (std::abs(pointer.y) >= kSelectorHeight * 0.5f || x < 0.0f || x >= kSelectorWidth) {
				return 0;
			}
			return x < kArrowWidth ? -1 : (x >= kSelectorWidth - kArrowWidth ? 1 : 0);
		});

		auto& selector = colorSelectors_[i];

		for (auto* sprite : {&selector.frame, &selector.background, &selector.leftButton, &selector.rightButton}) {
			sprite->Initialize(ctx, "white.png");
		}

		for (int index = 0; index < count; ++index) {
			selector.markers[index].Initialize(ctx, "white.png");
		}

		selector.value.Initialize(ctx, font_.get(), L"");
		selector.leftArrow.Initialize(ctx, font_.get(), L"<");
		selector.rightArrow.Initialize(ctx, font_.get(), L">");

		for (auto* text : {&selector.value, &selector.leftArrow, &selector.rightArrow}) {
			text->SetAnchorPoint({0.5f, 0.5f});
		}

		auto& list = colorChoiceMenus_[i];
		list.Initialize(ctx, *font_, decideEffect);

		for (int index = 0; index < count; ++index) {
			list.AddItem(names[index], [this, choice, index]() {
				SetColorChoice(choice, index);
				CloseColorChoices();
			}, true);
		}

		list.SetLayout(colorChoiceLayout_);
		list.SetTitleStyle();
	}

	menu.AddItem(L"カラーパレットから選ぶ", [this]() { ApplySwatch(); }, true);
	menu.SetAdjustment([this](int direction) { swatchIndex_ = (swatchIndex_ + direction + kSwatchCount) % kSwatchCount; });

	struct Channel {
		const wchar_t* label;
		float Vector4::* component;
	};

	for (const auto& [label, component] : {
	         Channel{L"赤 (R)", &Vector4::x},
             Channel{L"緑 (G)", &Vector4::y},
             Channel{L"青 (B)", &Vector4::z}
    }) {
		menu.AddSliderItem(
		    label, [this, component]() { return GetVisualColor(effects_->visualColors.Palette(), editedColor_).*component; },
		    [this, component](float value) {
			    const float channel = std::round(value * 255.0f) / 255.0f;
			    const float current = GetVisualColor(effects_->visualColors.Palette(), editedColor_).*component;
			    if (std::lround(current * 255.0f) != std::lround(value * 255.0f)) {
				    effects_->visualColors.Edit(editedColor_).*component = channel;
			    }
		    },
		    255);
	}

	menu.AddItem(L"戻る", [this]() { Enter(Page::Accessibility); });

	previewImage_.Initialize(ctx, "white.png");
	activeSwatch_.Initialize(ctx, "white.png");
	focusedSwatch_.Initialize(ctx, "white.png");
	for (auto& swatch : swatches_) {
		swatch.Initialize(ctx, "white.png");
	}

	previewTitle_.Initialize(ctx, font_.get(), L"ゲーム画面プレビュー");
	previewTitle_.SetPosition({kPreviewOrigin.x, 143.0f});
	previewTarget_.Initialize(ctx, font_.get(), L"");
	previewTarget_.SetPosition({kPreviewOrigin.x, 575.0f});
}

std::span<const wchar_t* const> OptionMenu::ColorChoices(ColorChoice choice) {
	return choice == ColorChoice::Preset ? std::span<const wchar_t* const>{kPresetNames} : std::span<const wchar_t* const>{kColorLabels};
}

int OptionMenu::ColorChoiceIndex(ColorChoice choice) const {
	return choice == ColorChoice::Preset ? static_cast<int>(effects_->visualColors.preset) : static_cast<int>(editedColor_);
}

void OptionMenu::SetColorChoice(ColorChoice choice, int index) {
	if (choice == ColorChoice::Preset) {
		effects_->visualColors.preset = static_cast<VisualPreset>(index);
	} else {
		editedColor_ = static_cast<VisualColor>(index);
	}
}

void OptionMenu::OpenColorChoices(ColorChoice choice) {
	openColorChoice_ = choice;
	auto& list = colorChoiceMenus_[static_cast<std::size_t>(choice)];
	list.SetSelectedIndex(ColorChoiceIndex(choice));
	list.ResetState();
}

void OptionMenu::CloseColorChoices() {
	openColorChoice_.reset();
	Menu(Page::Colors).ResetState();
}

void OptionMenu::DrawColorSelectors(const MenuPalette& colors) {
	const auto& menu = Menu(Page::Colors);
	const bool title = presentation_ == Presentation::Title;
	const auto background = title ? colors.controlEmpty : colors.controlBackground;
	const auto buttonColor = title ? colors.controlBackground : colors.accent;
	const auto selectedMarker = title ? colors.selectedText : colors.selectedRowBackground;
	for (int row = 0; row < static_cast<int>(kColorChoiceCount); ++row) {
		const auto center = menu.GetVisibleRowCenter(row);
		if (!center) {
			continue;
		}

		const auto choice = static_cast<ColorChoice>(row);
		const auto names = ColorChoices(choice);
		const int selected = ColorChoiceIndex(choice);
		auto& selector = colorSelectors_[row];
		const float x = center->x + kSelectorOffsetX;
		const float y = center->y - kSelectorHeight * 0.5f;
		const float innerWidth = kSelectorWidth - 2.0f * kArrowWidth;
		const bool focused = menu.SelectedIndex() == row;
		DrawSprite(selector.frame, {x, y}, {kSelectorWidth, kSelectorHeight}, focused ? colors.selectedText : colors.accent);
		DrawSprite(selector.background, {x + kArrowWidth, y + 2.0f}, {innerWidth, kSelectorHeight - 4.0f}, background);
		DrawSprite(selector.leftButton, {x + 2.0f, y + 2.0f}, {kArrowWidth - 4.0f, kSelectorHeight - 4.0f}, buttonColor);
		DrawSprite(selector.rightButton, {x + kSelectorWidth - kArrowWidth + 2.0f, y + 2.0f}, {kArrowWidth - 4.0f, kSelectorHeight - 4.0f}, buttonColor);

		const auto arrowColor = focused ? colors.heading : colors.inactiveControlText;
		DrawMenuText(selector.leftArrow, {x + kArrowWidth * 0.5f, center->y}, 1.0f, arrowColor);
		DrawMenuText(selector.rightArrow, {x + kSelectorWidth - kArrowWidth * 0.5f, center->y}, 1.0f, arrowColor);
		selector.value.SetText(names[selected]);
		const float scale = std::min(0.76f, (innerWidth - 10.0f) / std::max(1.0f, selector.value.GetTextSize().x));
		DrawMenuText(selector.value, {x + kSelectorWidth * 0.5f, center->y - 2.0f}, scale, colors.text);

		const float markerStep = (innerWidth - 8.0f) / static_cast<float>(names.size());
		for (int i = 0; i < static_cast<int>(names.size()); ++i) {
			const float markerX = x + kArrowWidth + 5.0f + markerStep * static_cast<float>(i);
			DrawSprite(selector.markers[i], {markerX, y + kSelectorHeight - 6.0f}, {markerStep - 2.0f, 4.0f}, i == selected ? selectedMarker : colors.accent);
		}
	}
}

void OptionMenu::DrawColorChoices(const MenuPalette& colors) {
	if (!openColorChoice_) {
		return;
	}

	const auto choice = *openColorChoice_;
	const auto index = static_cast<std::size_t>(choice);
	auto& list = colorChoiceMenus_[index];
	colorChoiceLayout_.colors = colors;
	DrawSprite(colorChoicePanel_, kChoicePanelOrigin, {kChoicePanelWidth, ChoicePanelHeight(ColorChoices(choice).size())}, colors.controlBackground);
	colorChoiceTitle_.SetText(kColorChoiceLabels[index]);
	DrawMenuText(colorChoiceTitle_, {kChoicePanelOrigin.x + kChoicePanelWidth * 0.5f, kChoicePanelOrigin.y + kChoiceHeaderHeight * 0.5f}, 0.9f, colors.heading);

	if (const auto focus = list.GetVisibleRowCenter(list.SelectedIndex())) {
		auto background = colors.controlEmpty;
		if (presentation_ == Presentation::Pause) {
			background = colors.selectedRowBackground;
			background.w *= 0.25f;
		}
		DrawSprite(colorChoiceFocus_, {kChoicePanelOrigin.x + 4.0f, focus->y - kChoiceRowHeight * 0.5f + 2.0f}, {kChoicePanelWidth - 8.0f, kChoiceRowHeight - 4.0f}, background);
	}

	list.Draw();
}

void OptionMenu::ApplySwatch() {
	const auto selected = SwatchColor(kSwatchRgb[swatchIndex_]);
	const auto& current = GetVisualColor(effects_->visualColors.Palette(), editedColor_);

	if (SameRgb(current, selected)) {
		return;
	}

	auto& color = effects_->visualColors.Edit(editedColor_);
	color = {selected.x, selected.y, selected.z, color.w};
}

void OptionMenu::PrepareDraw() {
	if (!IsColorEditorOpen()) {
		return;
	}

	if (!previewScene_) {
		previewScene_ = std::make_unique<ColorPreviewScene>();
		previewScene_->Initialize(*ctx_);
		previewImage_.SetSrvHandle(ctx_->srvManager->GetGPUDescriptorHandle(previewScene_->GetColorSrv()));
	}

	previewScene_->Draw(*ctx_, effects_->visualColors.Palette(), editedColor_);
}

void OptionMenu::DrawColorEditor(const MenuPalette& colors) {
	const bool title = presentation_ == Presentation::Title;
	const auto previewOrigin = title ? kTitlePreviewOrigin : kPreviewOrigin;
	const auto previewSize = title ? kTitlePreviewSize : kPreviewSize;

	if (title) {
		DrawSprite(titlePreviewFrame_, {previewOrigin.x - 4.0f, previewOrigin.y - 4.0f}, {previewSize.x + 8.0f, previewSize.y + 8.0f}, {0.21f, 0.31f, 0.33f, 1.0f});
	}
	if (previewScene_) {
		DrawSprite(previewImage_, previewOrigin, previewSize, {1, 1, 1, 1});
	}

	previewTitle_.SetPosition({previewOrigin.x, title ? 176.0f : 143.0f});
	previewTitle_.SetColor(colors.heading);
	previewTitle_.Update();
	previewTitle_.Draw();
	previewTarget_.SetText(std::wstring(L"調整中　") + kColorLabels[static_cast<std::size_t>(editedColor_)]);
	previewTarget_.SetPosition({previewOrigin.x, title ? 557.0f : 575.0f});
	previewTarget_.SetColor(colors.text);
	previewTarget_.Update();
	previewTarget_.Draw();

	const auto& current = GetVisualColor(effects_->visualColors.Palette(), editedColor_);
	for (int i = 0; i < kSwatchCount; ++i) {
		const auto rgb = SwatchColor(kSwatchRgb[i]);
		const auto pos = SwatchPosition(i);

		if (i == swatchIndex_ && Menu(Page::Colors).SelectedIndex() == kSwatchMenuRow) {
			DrawSprite(focusedSwatch_, {pos.x - 3, pos.y - 3}, {kSwatchSize.x + 6, kSwatchSize.y + 6}, {1, 1, 1, 1});
		}

		if (SameRgb(rgb, current)) {
			DrawSprite(activeSwatch_, {pos.x - 2, pos.y - 2}, {kSwatchSize.x + 4, kSwatchSize.y + 4}, title ? kTitleFocus : Vector4{1.0f, 0.72f, 0.18f, 1.0f});
		}

		DrawSprite(swatches_[i], pos, kSwatchSize, rgb);
	}
}

void OptionMenu::ResetState() {
	captureAction_ = -1;
	Enter(Page::Root);
}

bool OptionMenu::Update(DirectInput* input, GamePad* gamePad, float deltaTime, const Vector2* projectedPointer) {
	headingOffset_ *= std::exp(-12.0f * deltaTime);

	// 割り当て用の入力が階層移動や項目選択にも使われることを防ぐ
	if (captureAction_ >= 0) {
		if (ctx_->menuKeyboardAvailable) {
			Capture(input, gamePad);
		}

		return captureAction_ < 0;
	}

	const bool cancel = (ctx_->menuKeyboardAvailable && input->KeyTriggered(DIK_ESCAPE)) || (gamePad && gamePad->GetState().connected && gamePad->GetState().buttonsPressed.b);
	if (cancel) {
		if (openColorChoice_) {
			CloseColorChoices();
		} else if (page_ == Page::Root) {
			onClose_();
		} else {
			Enter(ParentOf(page_));
		}

		return true;
	}

	// 操作前後の設定を比較し、実際に変更されたときだけ保存する
	const auto before = SettingsStorage::Serialize(*effects_);
	auto* activeMenu = &Menu(page_);

	if (openColorChoice_) {
		const auto choice = *openColorChoice_;
		if (ctx_->menuPointerAvailable && input->MouseButtonTriggered(0)) {
			const auto mouse = projectedPointer ? *projectedPointer : ctx_->menuPointerPosition;
			if (mouse.x < kChoicePanelOrigin.x || mouse.x >= kChoicePanelOrigin.x + kChoicePanelWidth || mouse.y < kChoicePanelOrigin.y ||
			    mouse.y >= kChoicePanelOrigin.y + ChoicePanelHeight(ColorChoices(choice).size())) {
				CloseColorChoices();
				return true;
			}
		}
		activeMenu = &colorChoiceMenus_[static_cast<std::size_t>(choice)];
	}

	bool selectedSwatch = false;
	if (page_ == Page::Colors && !openColorChoice_ && ctx_->menuPointerAvailable && input->MouseButtonTriggered(0)) {
		const auto mouse = projectedPointer ? *projectedPointer : ctx_->menuPointerPosition;
		for (int i = 0; i < kSwatchCount; ++i) {
			const auto swatch = SwatchPosition(i);
			if (mouse.x >= swatch.x && mouse.x < swatch.x + kSwatchSize.x && mouse.y >= swatch.y && mouse.y < swatch.y + kSwatchSize.y) {
				swatchIndex_ = i;
				activeMenu->SetSelectedIndex(kSwatchMenuRow);
				ApplySwatch();
				selectedSwatch = true;
				break;
			}
		}
	}

	const bool interacted = selectedSwatch || activeMenu->Update(input, gamePad, deltaTime, projectedPointer);

	if (SettingsStorage::Serialize(*effects_) != before) {
		Save();
	}
	return interacted;
}

void OptionMenu::Draw() {
	DrawPanel();
	DrawHelp();
}

void OptionMenu::DrawPanel() {
	const auto& info = kPages[static_cast<int>(page_)];
	const auto& layout = MenuLayoutStore::Get().Layout(LayoutKey(info));

	// 現在の階層と入力待ち状態に応じて、見出しと操作説明を切り替える
	if (presentation_ == Presentation::Pause && UsesSettingsPanel()) {
		DrawSprite(settingsPanel_, {56.0f, 72.0f}, {1168.0f, 554.0f}, {0.015f, 0.030f, 0.037f, 1.0f});
	}

	Menu(page_).Draw();

	if (page_ == Page::Colors) {
		DrawColorSelectors(layout.colors);
		DrawColorEditor(layout.colors);
		DrawColorChoices(layout.colors);
	}

	heading_->SetPosition({layout.headingPosition.x + headingOffset_, layout.headingPosition.y});
	heading_->SetScale(layout.headingScale);
	heading_->SetColor(layout.colors.heading);
	heading_->SetText(info.title);
	heading_->Update();
	heading_->Draw();
}

void OptionMenu::DrawHelp(float opacity) {
	const auto& layout = MenuLayoutStore::Get().Layout(LayoutKey(kPages[static_cast<int>(page_)]));
	help_->SetPosition(layout.helpPosition);
	help_->SetScale(layout.helpScale);
	auto color = layout.colors.help;
	color.w *= opacity;
	help_->SetColor(color);
	std::wstring hint = L"W/S・上下：選択　Enter/Space・A：決定　Esc・B：戻る";

	if (captureAction_ >= 0) {
		hint = capturePad_ ? L"一度ボタンを離してから入力してください　Esc・Back：キャンセル" : L"一度キーを離してから入力してください　Esc：キャンセル";
	} else if (page_ == Page::Audio) {
		hint = L"マウスで音量調整　A/D・左右：1%ずつ変更（長押し対応）　Esc・B：戻る";
	} else if (page_ == Page::Gamepad) {
		hint = L"変更する操作を選択　スティック：移動・照準　重複時は入れ替え";
	} else if (page_ == Page::Keyboard) {
		hint = L"変更する操作を選び、キーかマウスボタンを入力　重複時は入れ替え";
	} else if (page_ == Page::Colors) {
		hint = openColorChoice_ ? L"上下：候補を選択　決定：適用　Esc・B：一覧を閉じる" : L"上下：項目　左右：変更　決定：カラーパレットを適用／一覧を開く　Esc・B：戻る";
	}

	if (saveFailed_) {
		hint = L"設定の保存に失敗しました。今回のプレイには反映されます。";
	}

	help_->SetText(hint);
	help_->Update();
	help_->Draw();
}

MenuList& OptionMenu::Menu(Page page) { return *menus_[static_cast<int>(page)]; }

int OptionMenu::SelectedIndex() const { return menus_[static_cast<int>(page_)]->SelectedIndex(); }

void OptionMenu::Enter(Page page) {
	openColorChoice_.reset();
	if (presentation_ == Presentation::Title && !effects_->disableCameraShake) {
		headingOffset_ = 19.0f;
	}
	page_ = page;
	Menu(page_).ResetState();
}

std::wstring OptionMenu::ActionName(int action) {
	static const std::array<const wchar_t*, 7> names = {L"上へ移動", L"下へ移動", L"左へ移動", L"右へ移動", L"攻撃 / 投げる", L"掴む", L"ポーズ"};
	return names[action];
}

bool OptionMenu::PreviewLayout(const std::string& key) {
	for (int i = 0; i < static_cast<int>(kPages.size()); ++i) {
		if (key == LayoutKey(kPages[i])) {
			if (page_ != static_cast<Page>(i)) {
				captureAction_ = -1;
				Enter(static_cast<Page>(i));
			}
			return true;
		}
	}
	return false;
}

void OptionMenu::Save() { saveFailed_ = !SettingsStorage::Save(*effects_); }

void OptionMenu::Capture(DirectInput* input, GamePad* gamePad) {
	// キャンセル時は現在の割り当てを変更しない
	if (input->KeyTriggered(DIK_ESCAPE) || (capturePad_ && gamePad && gamePad->GetState().buttonsPressed.back)) {
		captureAction_ = -1;
		return;
	}

	// 入力機器に応じて、現在押されているキーやボタンを探す
	int code = -1;
	if (capturePad_) {
		if (gamePad && gamePad->GetState().connected) {
			for (int i = 0; i < static_cast<int>(PadBinding::Count); ++i) {
				if (InputBindings::PadDown(i, gamePad->GetState())) {
					code = i;
					break;
				}
			}
			if (!captureArmed_ && gamePad->GetState().buttons.back) {
				return;
			}
		}
	} else {
		for (int i = 1; i < InputBindings::kMouseBase + 8; ++i) {
			if (InputBindings::ValidKeyboard(i) && InputBindings::KeyboardDown(i, input)) {
				code = i;
				break;
			}
		}
	}

	// 項目を決定したボタンが、そのまま新しい割り当てになることを防ぐ
	if (!captureArmed_) {
		if (code < 0) {
			captureArmed_ = true;
		}
		return;
	}

	if (code >= 0) {
		// 重複時の入れ替えは入力管理側へ任せ、確定した設定を保存する
		InputBindings::Get().Assign(capturePad_, captureAction_, code);
		captureAction_ = -1;
		Save();
	}
}
