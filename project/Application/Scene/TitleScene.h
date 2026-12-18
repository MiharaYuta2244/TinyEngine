#pragma once
#include "BaseScene.h"
#include "TitleRun.h"
#include "Menu/MenuList.h"
#include "Menu/OptionMenu.h"
#include "GameTimer.h"
#include "Object3d.h"
#include "RenderTexture.h"
#include <array>
#include <optional>

class TitleScene : public BaseScene {
public:
	void Initialize(const SceneContext& ctx) override;

	void Update() override;

	void Draw() override;
	void PrepareDraw() override;
	RenderTexture* GetRenderTarget() override { return sceneTarget_.get(); }

	void Finalize() override;

private:
	void UpdateBackdrop(float deltaTime, bool interacted);
	void DrawTitle();
	void InitializeSurvey();
	void PrepareTitleTransition();
	bool ShowsWorldPanel() const;
	std::optional<Vector2> ProjectMenuPointer();
	void PrepareWorldPanel();
	void DrawWorldPanels();

	struct PanelSurface {
		std::unique_ptr<RenderTexture> target;
		TinyEngine::Sprite face;
		OptionMenu::Page page = OptionMenu::Page::Count;
	};

	// メイン/オプションのメニュー状態
	enum class TitleMenuState { Main, Option };
	TitleMenuState menuState_ = TitleMenuState::Main;

	// メニュー
	DecideEffect decideEffect_;
	TinyEngine::Font titleMenuFont_, settingsMenuFont_;
	std::unique_ptr<MenuList> menu_;
	std::unique_ptr<OptionMenu> optionMenu_;
	std::unique_ptr<OptionMenu> pauseOptionPreview_;
	std::unique_ptr<MenuList> pausePreview_;
	bool previewPause_ = false;
	bool previewPauseOptions_ = false;
	std::unique_ptr<TinyEngine::Font> previewFont_;
	std::unique_ptr<TinyEngine::TextSprite> previewHeading_;

	// タイトルロゴ
	std::unique_ptr<TinyEngine::Sprite> titleLogo_;

	struct SurveyPanel {
		TinyEngine::Sprite background, qr;
		TinyEngine::TextSprite heading, instruction, participant;
	};
	std::optional<SurveyPanel> survey_;

	// 背景
	Camera backdropCamera_;
	Camera runnerCamera_;
	std::unique_ptr<RenderTexture> titleTarget_;
	TinyEngine::Sprite titleLayer_;
	bool titleTransition_ = false;
	float optionWeight_ = 0.0f;
	std::unique_ptr<RenderTexture> sceneTarget_;
	TitleRun run_;
	std::array<TinyEngine::Object3d, 5> panelBlocks_;
	std::array<PanelSurface, 2> panelSurfaces_;
	std::size_t activePanel_ = 0;
	float backdropPulse_ = 0.0f;
	float cameraTravel_ = 1.0f;
	float focusRow_ = 0.0f;
	Vector3 cameraDestination_{0.0f, 0.0f, -20.5f};
	Vector3 cameraAnchor_ = cameraDestination_;
	Vector3 cameraDeparture_ = cameraDestination_;
	OptionMenu::Page backdropPage_ = OptionMenu::Page::Count;

	// ポストエフェクトパラメータ
	ScanlineParam scanlineParam_;                 // 走査線
	BarrelDistortionParam barrelDistortionParam_; // ブラウン管風
	GlitchParam glitchParam_;                     // グリッチ

	// ゲーム終了までのタイマー
	std::unique_ptr<GameTimer> finishTimer_;

	// ゲーム起動時の黒背景
	std::unique_ptr<TinyEngine::Sprite> blackBg_;

	// コントローラー画像
	std::unique_ptr<TinyEngine::Sprite> controllerImage_;

	// コントローラー推奨テキスト
	std::unique_ptr<TinyEngine::Sprite> recommended_;

	float fadeTimer_ = 0.0f;              // フェード用タイマー
	const float fadeWaitDuration_ = 2.0f; // 表示を維持する時間
	const float fadeOutDuration_ = 2.0f;  // フェードアウトにかける時間

	// 一度表示したら以降はタイトル画面で表示しない為のフラグ
	static inline bool isRecommended_ = true;
};
