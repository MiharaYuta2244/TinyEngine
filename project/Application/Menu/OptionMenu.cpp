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

constexpr int kSwatchColumns = 8;
constexpr int kSwatchMenuRow = 2;
constexpr Vector2 kSwatchOrigin{88.0f, 478.0f};
constexpr Vector2 kSwatchSize{37.0f, 23.0f};
constexpr Vector2 kPreviewOrigin{500.0f, 178.0f};
constexpr Vector2 kPreviewSize{684.0f, 384.75f};

constexpr std::array<unsigned, 32> kSwatchRgb = {
    0x6f141f, 0x8a3e17, 0x776017, 0x235c23, 0x135e64, 0x173c79, 0x512675, 0x71305c, 0xe43343, 0xf37320, 0xf3c02a, 0x55b841, 0x17bba9, 0x3989ee, 0x8248da, 0xdc4897,
    0xff9c92, 0xffbb82, 0xffef83, 0xb8ed83, 0x94f1e7, 0xa7d8ff, 0xceaeff, 0xffa4d4, 0x000000, 0x262626, 0x4c4c4c, 0x737373, 0x999999, 0xbfbfbf, 0xe6e6e6, 0xffffff,
};

constexpr Vector4 SwatchColor(unsigned rgb) { return {static_cast<float>((rgb >> 16) & 255u) / 255.0f, static_cast<float>((rgb >> 8) & 255u) / 255.0f, static_cast<float>(rgb & 255u) / 255.0f, 1.0f}; }

Vector2 SwatchPosition(int index) { return {kSwatchOrigin.x + static_cast<float>(index % kSwatchColumns) * 43.0f, kSwatchOrigin.y + static_cast<float>(index / kSwatchColumns) * 29.0f}; }

void DrawSprite(TinyEngine::Sprite& sprite, Vector2 position, Vector2 size, Vector4 color) {
	sprite.SetPosition(position);
	sprite.SetSize(size);
	sprite.SetColor(color);
	sprite.Update();
	sprite.Draw();
}

bool SameRgb(const Vector4& lhs, const Vector4& rhs) {
	return std::lround(lhs.x * 255.0f) == std::lround(rhs.x * 255.0f) && std::lround(lhs.y * 255.0f) == std::lround(rhs.y * 255.0f) && std::lround(lhs.z * 255.0f) == std::lround(rhs.z * 255.0f);
}
} // namespace

OptionMenu::OptionMenu() = default;
OptionMenu::~OptionMenu() = default;

void OptionMenu::Initialize(EngineContext* ctx, PostEffectSettings* effects, std::function<void()> onClose) {
	effects_ = effects;
	ctx_ = ctx;
	onClose_ = std::move(onClose);
	settingsPanel_.Initialize(ctx, "white.png");

	// 各階層の表示位置とスクロール範囲を統一する
	for (int i = 0; i < static_cast<int>(menus_.size()); ++i) {
		auto& menu = menus_[i];
		menu = std::make_unique<MenuList>();

		// 項目と操作説明を日本語で表示するため、漢字を含む文字セットを使用する
		menu->Initialize(ctx, L"Dela Gothic One", 30, true);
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
				if (captureAction_ == i && capturePad_ == controller)
					return ActionName(i) + L" : [入力してください]";
				const auto& bindings = controller ? InputBindings::Get().pad : InputBindings::Get().keyboard;
				return ActionName(i) + L" : " + InputBindings::Name(controller, bindings[i]);
			});
		}

		menu.AddItem(
		    L"初期値に戻す",
		    [controller]() {
			    if (controller)
				    InputBindings::Get().ResetPad();
			    else
				    InputBindings::Get().ResetKeyboard();
		    },
		    true);
		menu.AddItem(L"戻る", [this]() { Enter(Page::Input); });
	}

	// スライダーの操作を種類ごとの全体音量に即時反映する。
	auto& audio = Menu(Page::Audio);
	audio.AddSliderItem(L"BGM", []() { return TinyEngine::AudioManager::Get().GetBGMVolume(); }, [](float value) { TinyEngine::AudioManager::Get().SetBGMVolume(value); });
	audio.AddSliderItem(L"SE", []() { return TinyEngine::AudioManager::Get().GetSEVolume(); }, [](float value) { TinyEngine::AudioManager::Get().SetSEVolume(value); });
	audio.AddItem(L"戻る", [this]() { Enter(Page::Root); });

	auto& accessibility = Menu(Page::Accessibility);
	accessibility.AddItem(L"カラー設定", [this]() { Enter(Page::Colors); });
	accessibility.AddToggleItem(L"HPを大きな数字で表示", &effects->numericHealthDisplay);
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
	InitializeColorMenu(ctx);
	for (int i = 0; i < static_cast<int>(menus_.size()); ++i)
		menus_[i]->BindLayout(kPages[i].layoutKey);
}

void OptionMenu::InitializeColorMenu(EngineContext* ctx) {
	auto& menu = Menu(Page::Colors);
	const auto changePreset = [this](int direction) {
		auto& preset = effects_->visualColors.preset;
		const int count = static_cast<int>(VisualPreset::Count);
		preset = static_cast<VisualPreset>((static_cast<int>(preset) + direction + count) % count);
	};

	menu.AddItem(L"プリセット", [changePreset]() { changePreset(1); }, true);
	menu.SetDynamicLabel([this]() { return std::wstring(L"プリセット  < ") + kPresetNames[static_cast<std::size_t>(effects_->visualColors.preset)] + L" >"; });
	menu.SetAdjustment(changePreset);

	const auto changeTarget = [this](int direction) {
		const int count = static_cast<int>(VisualColor::Count);
		editedColor_ = static_cast<VisualColor>((static_cast<int>(editedColor_) + direction + count) % count);
	};

	menu.AddItem(L"調整対象", [changeTarget]() { changeTarget(1); }, true);
	menu.SetDynamicLabel([this]() { return std::wstring(L"調整対象  < ") + kColorLabels[static_cast<std::size_t>(editedColor_)] + L" >"; });
	menu.SetAdjustment(changeTarget);
	menu.AddItem(L"色見本から選ぶ", [this]() { ApplySwatch(); }, true);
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
	for (auto& swatch : swatches_)
		swatch.Initialize(ctx, "white.png");

	previewTitle_.Initialize(ctx, font_.get(), L"ゲーム画面プレビュー");
	previewTitle_.SetPosition({kPreviewOrigin.x, 143.0f});
	previewTarget_.Initialize(ctx, font_.get(), L"");
	previewTarget_.SetPosition({kPreviewOrigin.x, 575.0f});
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
	if (previewScene_) {
		DrawSprite(previewImage_, kPreviewOrigin, kPreviewSize, {1, 1, 1, 1});
	}

	previewTitle_.SetColor(colors.heading);
	previewTitle_.Update();
	previewTitle_.Draw();
	previewTarget_.SetText(std::wstring(L"調整中　") + kColorLabels[static_cast<std::size_t>(editedColor_)]);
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
			DrawSprite(activeSwatch_, {pos.x - 2, pos.y - 2}, {kSwatchSize.x + 4, kSwatchSize.y + 4}, {1.0f, 0.72f, 0.18f, 1.0f});
		}
		DrawSprite(swatches_[i], pos, kSwatchSize, rgb);
	}
}

void OptionMenu::ResetState() {
	captureAction_ = -1;
	Enter(Page::Root);
}

void OptionMenu::Update(DirectInput* input, GamePad* gamePad, float deltaTime) {
	// ImGuiの数値欄を操作している間は、同じキーをメニューにも渡さない。
	if (!ctx_->menuKeyboardAvailable)
		return;

	// 割り当て用の入力が階層移動や項目選択にも使われることを防ぐ
	if (captureAction_ >= 0) {
		Capture(input, gamePad);
		return;
	}

	const bool cancel = input->KeyTriggered(DIK_ESCAPE) || (gamePad && gamePad->GetState().connected && gamePad->GetState().buttonsPressed.b);
	if (cancel) {
		if (page_ == Page::Root) {
			onClose_();
		} else {
			Enter(kPages[static_cast<int>(page_)].parent);
		}

		return;
	}

	// 操作前後の設定を比較し、実際に変更されたときだけ保存する
	const auto before = SettingsStorage::Serialize(*effects_);
	if (page_ == Page::Colors && ctx_->menuPointerAvailable && input->MouseButtonTriggered(0)) {
		const auto mouse = ctx_->menuPointerPosition;
		for (int i = 0; i < kSwatchCount; ++i) {
			const auto swatch = SwatchPosition(i);
			if (mouse.x >= swatch.x && mouse.x < swatch.x + kSwatchSize.x && mouse.y >= swatch.y && mouse.y < swatch.y + kSwatchSize.y) {
				swatchIndex_ = i;
				ApplySwatch();
				break;
			}
		}
	}

	Menu(page_).Update(input, gamePad, deltaTime);

	if (SettingsStorage::Serialize(*effects_) != before) {
		Save();
	}
}

void OptionMenu::Draw() {
	// 現在の階層と入力待ち状態に応じて、見出しと操作説明を切り替える
	if (UsesSettingsPanel()) {
		DrawSprite(settingsPanel_, {56.0f, 72.0f}, {1168.0f, 554.0f}, {0.015f, 0.030f, 0.037f, 1.0f});
	}

	Menu(page_).Draw();
	const auto& info = kPages[static_cast<int>(page_)];
	const auto& layout = MenuLayoutStore::Get().Layout(info.layoutKey);
	if (page_ == Page::Colors) {
		DrawColorEditor(layout.colors);
	}

	heading_->SetPosition(layout.headingPosition);
	heading_->SetScale(layout.headingScale);
	heading_->SetColor(layout.colors.heading);
	help_->SetPosition(layout.helpPosition);
	help_->SetScale(layout.helpScale);
	help_->SetColor(layout.colors.help);
	heading_->SetText(info.title);
	heading_->Update();
	heading_->Draw();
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
		hint = L"上下：項目　左右：変更　決定：色見本を適用　Esc・B：戻る";
	}

	if (saveFailed_) {
		hint = L"設定の保存に失敗しました。今回のプレイには反映されます。";
	}

	help_->SetText(hint);
	help_->Update();
	help_->Draw();
}

MenuList& OptionMenu::Menu(Page page) { return *menus_[static_cast<int>(page)]; }

void OptionMenu::Enter(Page page) {
	page_ = page;
	Menu(page_).ResetState();
}

std::wstring OptionMenu::ActionName(int action) {
	static const std::array<const wchar_t*, 7> names = {L"上へ移動", L"下へ移動", L"左へ移動", L"右へ移動", L"攻撃 / 投げる", L"掴む", L"ポーズ"};
	return names[action];
}

bool OptionMenu::PreviewLayout(const std::string& key) {
	for (int i = 0; i < static_cast<int>(kPages.size()); ++i) {
		if (key == kPages[i].layoutKey) {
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
			if (!captureArmed_ && gamePad->GetState().buttons.back)
				return;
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
		if (code < 0)
			captureArmed_ = true;
		return;
	}

	if (code >= 0) {
		// 重複時の入れ替えは入力管理側へ任せ、確定した設定を保存する
		InputBindings::Get().Assign(capturePad_, captureAction_, code);
		captureAction_ = -1;
		Save();
	}
}
