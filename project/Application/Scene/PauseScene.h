#pragma once
#include "BaseScene.h"
#include "Font.h"
#include "Menu/MenuList.h"
#include "Menu/OptionMenu.h"
#include "Sprite.h"
#include "TextSprite.h"

/// <summary>
/// ポーズシーン
/// </summary>
class PauseScene : public BaseScene {
public:
	void PrepareMenu(EngineContext* engineContext, PostEffectSettings* effects);
	void Initialize(const SceneContext& ctx) override;

	void Update() override;

	void Draw() override;

	void PrepareDraw() override;

	void Finalize() override;

private:
	// メニュー
	DecideEffect decideEffect_;
	TinyEngine::Font menuFont_;
	std::unique_ptr<MenuList> menuList_;
	std::unique_ptr<OptionMenu> optionMenu_;
	bool optionsOpen_ = false;

	// 背景
	std::unique_ptr<TinyEngine::Sprite> bgSprite_;

	// フォント
	std::unique_ptr<TinyEngine::Font> font_;

	// テキスト
	std::unique_ptr<TinyEngine::TextSprite> textSprite_;
};
