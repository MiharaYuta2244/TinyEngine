#pragma once
#include "MenuList.h"
#include "Utility/PostEffectSetting.h"
#include <array>
#include <functional>
#include <memory>
#include <string>

class ColorPreviewScene;

/// <summary>
/// タイトル画面とポーズ画面で共通利用する階層型の設定メニュー
/// </summary>
class OptionMenu {
public:
	OptionMenu();
	~OptionMenu();
	// 初期化関数
	void Initialize(EngineContext* ctx, TinyEngine::Font& menuFont, DecideEffect& decideEffect, PostEffectSettings* effects, std::function<void()> onClose);

	// 割り当て待ちを解除し、設定の最上位階層へ戻す
	void ResetState();

	// 更新関数
	void Update(DirectInput* input, GamePad* gamePad, float deltaTime);

	// 描画関数
	void Draw();
	void PrepareDraw();
	bool IsColorEditorOpen() const { return page_ == Page::Colors; }
	bool UsesSettingsPanel() const { return page_ != Page::Root; }

	// 起動画面の編集機能から、指定した設定階層を表示する
	bool PreviewLayout(const std::string& key);

private:
	enum class Page { Root, Effects, Input, Audio, Keyboard, Gamepad, Accessibility, Colors, Count };
	struct PageInfo {
		const char* layoutKey;
		const wchar_t* title;
		Page parent;
	};
	static constexpr auto kPageCount = static_cast<std::size_t>(Page::Count);
	static constexpr std::array<PageInfo, kPageCount> kPages = {{
	    {"option.root", L"オプション", Page::Root},
	    {"option.effects", L"オプション / ポストエフェクト", Page::Root},
	    {"option.input", L"オプション / 入力設定", Page::Root},
	    {"option.audio", L"オプション / オーディオ設定", Page::Root},
	    {"option.keyboard", L"入力設定 / キーボード・マウス", Page::Input},
	    {"option.gamepad", L"入力設定 / ゲームパッド", Page::Input},
	    {"option.accessibility", L"オプション / アクセシビリティ", Page::Root},
	    {"option.accessibility.colors", L"アクセシビリティ / カラー設定", Page::Accessibility},
	}};

	// 指定した階層のメニューを取得する。
	MenuList& Menu(Page page);

	// 移動先の決定ロックを解除し、操作可能な状態で階層を切り替える
	void Enter(Page page);
	static std::wstring ActionName(int action);
	void InitializeColorMenu(EngineContext* ctx);
	void DrawColorEditor(const MenuPalette& colors);
	void ApplySwatch();

	// 設定を保存し、失敗時は操作説明欄に通知する
	void Save();

	// 決定時の入力が離されるのを待ってから、新しい割り当てを受け付ける
	void Capture(DirectInput* input, GamePad* gamePad);

private:
	Page page_ = Page::Root;
	std::array<std::unique_ptr<MenuList>, kPageCount> menus_;
	PostEffectSettings* effects_ = nullptr; // シーン間で共有される設定を参照する用
	std::function<void()> onClose_;
	int captureAction_ = -1;    // -1なら通常操作、それ以外は指定操作の割り当て待ち
	bool capturePad_ = false;   // ゲームパッドの割り当て待ちかどうか
	bool captureArmed_ = false; // 決定時に押されていた入力が離されたかどうか
	bool saveFailed_ = false;
	EngineContext* ctx_ = nullptr;
	std::unique_ptr<TinyEngine::Font> font_;
	std::unique_ptr<TinyEngine::TextSprite> heading_, help_;
	VisualColor editedColor_ = VisualColor::Player;
	static constexpr int kSwatchCount = 32;
	int swatchIndex_ = 0;
	std::unique_ptr<ColorPreviewScene> previewScene_;
	TinyEngine::Sprite settingsPanel_, previewImage_, activeSwatch_, focusedSwatch_;
	std::array<TinyEngine::Sprite, kSwatchCount> swatches_;
	TinyEngine::TextSprite previewTitle_, previewTarget_;
};
