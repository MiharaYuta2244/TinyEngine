#pragma once
#include "BaseScene.h"
#include "Font.h"
#include "Menu/ResultScoreDisplay.h"
#include "Object3d.h"
#include "RenderTexture.h"
#include "Sprite.h"
#include "TextSprite.h"
#include "UI/ResultUI/Button/ButtonGroup.h"
#include <array>

/// <summary>
/// リザルトシーン
/// </summary>
class ResultScene : public BaseScene {
public:
	// 初期化関数
	void Initialize(const SceneContext& ctx) override;

	// 更新関数
	void Update() override;

	// 描画関数
	void PrepareDraw() override;
	void Draw() override;
	RenderTexture* GetRenderTarget() override { return sceneTarget_.get(); }

	// 終了時処理
	void Finalize() override;

private:
	void InitializePanels();
	void UpdatePanels(float deltaTime);

	struct Panel {
		TinyEngine::Object3d block;
		TinyEngine::Sprite face;
		Matrix4x4 faceToBlock;
		Matrix4x4 projection;
	};

	Camera camera_;
	std::unique_ptr<RenderTexture> sceneTarget_;
	std::unique_ptr<RenderTexture> panelTarget_;
	std::array<Panel, 3> panels_;
	float floatTime_ = 0.0f;
	DirectionalLight previousDirectionalLight_;
	PointLight previousPointLight_;
	SpotLight previousSpotLight_;

	// ポストエフェクトパラメータ
	ScanlineParam scanlineParam_;                 // 走査線
	BarrelDistortionParam barrelDistortionParam_; // 歪み
	GlitchParam glitchParam_;                     // グリッチ

	// フォント
	std::unique_ptr<TinyEngine::Font> font_;
	std::unique_ptr<TinyEngine::Font> titleFont_; // タイトルロゴ用

	// リザルトテキスト
	std::unique_ptr<TinyEngine::TextSprite> resultText_;
	TinyEngine::TextSprite stageText_;

	// スコア表示インスタンス
	std::unique_ptr<ResultScoreDisplay> scoreDisplay_;

	// ボタングループ
	std::unique_ptr<ButtonGroup> buttons_;
};
