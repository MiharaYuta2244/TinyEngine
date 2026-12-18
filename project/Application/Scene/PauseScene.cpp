#include "GameObjects/PlayTestConfig.h"
#include "PauseScene.h"
#include "Fade/SceneTransition.h"
#include "SceneManager.h"
#include "InputBindings.h"

using namespace TinyEngine;

void PauseScene::PrepareMenu(EngineContext* engineContext, PostEffectSettings* effects) {
	const auto japanese = Font::MakeJapaneseCharSet(true);
	decideEffect_.Initialize(engineContext);
	menuFont_.Initialize(engineContext, L"Dela Gothic One", 30, japanese);
	// メニューの生成&初期化
	menuList_ = std::make_unique<MenuList>();
	menuList_->Initialize(engineContext, menuFont_, decideEffect_);

	// メニュー項目の追加
	menuList_->AddItem(L"再開", [this]() { ctx_.sceneTransition->PopScene(); });
	menuList_->AddItem(L"オプション", [this]() { optionsOpen_ = true; optionMenu_->ResetState(); });
	menuList_->AddItem(L"ステージをやりなおす", [this]() { ctx_.sceneTransition->ChangeScene(ctx_.sceneManager->GetCommonData()->currentStageKey, FadeStyle::Logo); });
	if (!PlaytestConfig::enabled) {
		menuList_->AddItem(L"ステージセレクトに戻る", [this]() { ctx_.sceneTransition->ChangeScene("StageSelect", FadeStyle::Logo); });
	}
	menuList_->AddItem(PlaytestConfig::enabled ? L"終了してアンケートへ" : L"タイトルへ戻る", [this]() { ctx_.sceneTransition->ChangeScene("Title", FadeStyle::Logo); });
	menuList_->BindLayout("pause");
	optionMenu_ = std::make_unique<OptionMenu>();
	optionMenu_->Initialize(engineContext, menuFont_, decideEffect_, effects,
	    [this]() { optionsOpen_ = false; menuList_->ResetState(); });

	// 背景スプライト生成&初期化
	bgSprite_ = std::make_unique<Sprite>();
	bgSprite_->Initialize(engineContext, "white.png");
	bgSprite_->SetColor({0, 0, 0, 0.8f});
	bgSprite_->SetSize({1280.0f, 720.0f});

	// フォント生成&初期化
	font_ = std::make_unique<Font>();
	font_->Initialize(engineContext, L"Dela Gothic One", 20, japanese);

	// テキスト生成&初期化
	textSprite_ = std::make_unique<TextSprite>();
	textSprite_->Initialize(engineContext, font_.get(), L"ポーズ");
	textSprite_->SetPosition({518.0f, 50.0f});
	textSprite_->SetColor({0.5f, 0.5f, 0.0f, 1.0f});
}

void PauseScene::Initialize(const SceneContext& ctx) {
	ctx_ = ctx;
	optionsOpen_ = false;
	menuList_->ResetState(true);
	optionMenu_->ResetState();
	decideEffect_.Reset();
}

void PauseScene::Update() {
	const float deltaTime = ctx_.timeManager->GetDeltaTime();
	bgSprite_->Update();
	if (optionsOpen_) {
		optionMenu_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime);
		decideEffect_.Update(deltaTime);
		return;
	}

	const auto& pad = ctx_.gamePad->GetState();
	const bool menuInput = ctx_.keyboard->KeyTriggered(DIK_SPACE) || ctx_.keyboard->KeyTriggered(DIK_RETURN)
	    || ctx_.keyboard->KeyTriggered(DIK_W) || ctx_.keyboard->KeyTriggered(DIK_S)
	    || ctx_.keyboard->KeyTriggered(DIK_UP) || ctx_.keyboard->KeyTriggered(DIK_DOWN)
	    || pad.buttonsPressed.a || pad.buttonsPressed.dpadUp || pad.buttonsPressed.dpadDown;

	if ((!menuInput && InputBindings::Get().Pressed(GameAction::Pause, ctx_.keyboard, ctx_.gamePad)) || ctx_.keyboard->KeyTriggered(DIK_ESCAPE) || pad.buttonsPressed.b) {
		ctx_.sceneTransition->PopScene();
		return;
	}

	// メニューの更新
	menuList_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime);
	decideEffect_.Update(deltaTime);
}

void PauseScene::PrepareDraw() {
	if (optionsOpen_) {
		optionMenu_->PrepareDraw();
	}
}

void PauseScene::Draw() {
	// 背景描画
	bgSprite_->Draw();

	// メニューの描画
	if (optionsOpen_) {
		optionMenu_->Draw();
	} else {
		menuList_->Draw();
	}

	// ポーズテキスト描画
	if (!optionsOpen_) {
		const auto& layout = MenuLayoutStore::Get().Layout("pause");
		textSprite_->SetPosition(layout.headingPosition);
		textSprite_->SetScale(layout.headingScale);
		textSprite_->SetColor(layout.colors.heading);
		textSprite_->Update(); textSprite_->Draw();
	}
}

void PauseScene::Finalize() {}
