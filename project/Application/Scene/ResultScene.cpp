#include "ResultScene.h"
#include "Game/GameAudio.h"
#include "GameObjects/PlayTestConfig.h"
#include "MathUtility.h"
#include "SceneManager.h"
#include "UI/TitlePalette.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>
#include <format>

using namespace TinyEngine;

namespace {
constexpr float kScreenWidth = static_cast<float>(WinApp::kClientWidth);
constexpr float kScreenHeight = static_cast<float>(WinApp::kClientHeight);
constexpr float kBlockHalfDepth = 0.65f;

struct PanelLayout {
	Vector2 textureOrigin;
	Vector2 textureSize;
	Vector2 faceSize;
	Vector3 center;
	Vector3 rotation;
	Vector4 blockColor;
};

// 判定、記録、操作をそれぞれ別のブロックの前面に配置する
constexpr std::array kPanels{
    PanelLayout{{88.0f, 136.0f},  {544.0f, 354.0f},  {10.15f, 6.60f}, {-5.65f, 1.75f, 0.20f}, {0.09f, 0.28f, -0.065f},  TitlePalette::Border},
    PanelLayout{{656.0f, 136.0f}, {536.0f, 354.0f},  {10.00f, 6.60f}, {5.55f, 1.70f, 0.65f},  {-0.06f, -0.25f, 0.045f}, TitlePalette::Border},
    PanelLayout{{72.0f, 510.0f},  {1136.0f, 100.0f}, {21.10f, 1.85f}, {0.0f, -3.75f, 0.75f},  {0.25f, -0.10f, -0.025f}, TitlePalette::Panel },
};
} // namespace

void ResultScene::Initialize(const SceneContext& ctx) {
	ctx_ = ctx;
	commonData_ = ctx_.sceneManager->GetCommonData();

	// クリア時は記録を更新する
	if (!PlaytestConfig::enabled && commonData_->isClear) {
		commonData_->ReportClear(commonData_->currentStageNo, commonData_->clearTime, commonData_->killCount);
	}

	InitializePanels();
	floatTime_ = 0.0f;

	// 文字の下地を使わず、ブロック本体の照明で前面と側面に明暗をつける
	auto* lighting = ctx.engineContext->object3dCommon;
	previousDirectionalLight_ = lighting->GetDirectionalLight();
	previousPointLight_ = lighting->GetPointLight();
	previousSpotLight_ = lighting->GetSpotLight();
	lighting->SetDirectionalLightParam({
	    {1.0f, 1.0f, 1.0f, 1.0f},
        {0.16f, 0.88f, 0.45f},
        0.85f
    });
	auto pointLight = previousPointLight_;
	auto spotLight = previousSpotLight_;
	pointLight.intensity = 0.0f;
	spotLight.intensity = 0.0f;
	lighting->SetPointLightParam(pointLight);
	lighting->SetSpotLightParam(spotLight);

	// シーンで使うエフェクトの宣言
	ctx_.engineContext->postEffectPipeline->SetEffects({
	    PostEffectType::Scanline,         // 走査線
	    PostEffectType::BarrelDistortion, // 歪み
	    PostEffectType::Glitch,           // グリッチ
	});

	barrelDistortionParam_.strength = 0.012f;
	glitchParam_.intensity = 0.025f;
	scanlineParam_.scanlineCount = 150.0f;
	scanlineParam_.intensity = 0.20f;
	scanlineParam_.speed = 5.0f;

	TinyEngine::AudioManager::Get().PlayBGM(GameAudio::BGM::Result);

	const bool isClear = commonData_->isClear;
	const auto& outcomeColor = isClear ? TitlePalette::Gold : TitlePalette::MutedText;

	// フォントの生成&初期化
	font_ = std::make_unique<Font>();
	font_->Initialize(ctx.engineContext, L"Dela Gothic One", 30, L"STAGE PLOGER0123456789リトライタイトル次のステージ終了してアンケートへ");
	titleFont_ = std::make_unique<Font>();
	titleFont_->Initialize(ctx.engineContext, L"Dela Gothic One", 72);

	stageText_ = TextSprite{};
	stageText_.Initialize(ctx.engineContext, font_.get(), PlaytestConfig::enabled ? L"STAGE 01   " + Playtest::log.Label() : std::format(L"STAGE {:02}", commonData_->currentStageNo));
	stageText_.SetPosition({120.0f, 230.0f});
	stageText_.SetScale(0.85f);
	stageText_.SetColor(TitlePalette::MutedText);
	stageText_.Update();

	// リザルトテキスト生成&初期化
	resultText_ = std::make_unique<TextSprite>();
	resultText_->Initialize(ctx.engineContext, titleFont_.get(), isClear ? L"CLEAR" : L"GAME OVER");
	resultText_->SetPosition({120.0f, 270.0f});
	resultText_->SetScale(std::min(1.0f, 480.0f / resultText_->GetTextSize().x));
	resultText_->SetColor(outcomeColor);
	resultText_->Update();

	// スコア表示インスタンス生成&初期化
	scoreDisplay_ = std::make_unique<ResultScoreDisplay>();
	scoreDisplay_->Initialize(ctx.engineContext, commonData_->isClear, commonData_->clearTime, commonData_->killCount);

	// ボタングループの生成&初期化
	buttons_ = std::make_unique<ButtonGroup>();
	buttons_->Initialize(ButtonGroup::Layout::Horizontal);
	buttons_->Add(ctx.engineContext, font_.get(), L"リトライ", {PlaytestConfig::enabled ? 420.0f : 264.0f, 560.0f}, [this]() {
		ctx_.sceneTransition->ChangeScene(commonData_->currentStageKey, FadeStyle::Logo);
	});
	buttons_->Add(ctx.engineContext, font_.get(), PlaytestConfig::enabled ? L"終了してアンケートへ" : L"タイトル", {PlaytestConfig::enabled ? 860.0f : 640.0f, 560.0f}, [this]() {
		ctx_.sceneTransition->ChangeScene("Title", FadeStyle::Logo);
	});

	if (PlaytestConfig::enabled) {
		return;
	}

	buttons_->Add(ctx.engineContext, font_.get(), L"次のステージ", {1016.0f, 560.0f}, [this]() {
		ctx_.sceneTransition->ChangeScene("Stage" + std::to_string(commonData_->currentStageNo + 1), FadeStyle::Logo);
	});

	// 「次のステージ」ボタンはステージをクリアしたときのみ押せるようにする
	const bool canGoNext = commonData_->isClear && commonData_->currentStageNo < CommonData::kStageCount;
	buttons_->SetEnabled(2, canGoNext);
}

void ResultScene::InitializePanels() {
	if (sceneTarget_) {
		return;
	}

	camera_.SetTranslation({0.0f, 0.0f, -21.0f});
	camera_.SetFovY(0.70f);
	camera_.Initialize();

	auto* engine = ctx_.engineContext;
	auto* dx = engine->object3dCommon->GetDxCommon();
	sceneTarget_ = std::make_unique<RenderTexture>();
	sceneTarget_->Initialize(dx, engine->srvManager, WinApp::kClientWidth, WinApp::kClientHeight, TitlePalette::Background);
	panelTarget_ = std::make_unique<RenderTexture>();
	panelTarget_->Initialize(dx, engine->srvManager, WinApp::kClientWidth, WinApp::kClientHeight, {0.0f, 0.0f, 0.0f, 0.0f});
	const auto texture = engine->srvManager->GetGPUDescriptorHandle(panelTarget_->GetSRVIndexColor());

	for (std::size_t i = 0; i < kPanels.size(); ++i) {
		const auto& layout = kPanels[i];
		auto& panel = panels_[i];
		panel.block.Initialize(engine, "Result panel");
		panel.block.SetCamera(&camera_);
		panel.block.SetModel("Cube.obj");
		panel.block.SetEnableFoging(false);
		panel.block.SetEnvScale(0.0f);
		panel.block.SetColor(layout.blockColor);
		panel.block.SetScale({layout.faceSize.x * 0.5f + 0.10f, layout.faceSize.y * 0.5f + 0.10f, kBlockHalfDepth});

		panel.face.Initialize(engine, "white.png");
		panel.face.SetAnchorPoint({0.5f, 0.5f});
		panel.face.SetSrvHandle(texture);
		panel.face.SetUVScale({layout.textureSize.x / kScreenWidth, layout.textureSize.y / kScreenHeight, 1.0f});
		panel.face.SetUVTranslate({layout.textureOrigin.x / kScreenWidth, layout.textureOrigin.y / kScreenHeight, 0.0f});

		// タイトルのオプションと同じように、描画済みの文字をブロックの手前の面に貼る
		panel.faceToBlock = MathUtility::MakeAffineMatrix({layout.faceSize.x, -layout.faceSize.y, 1.0f}, Vector3{}, {0.0f, 0.0f, -kBlockHalfDepth - 0.02f});
	}
}

void ResultScene::UpdatePanels(float deltaTime) {
	const bool reducedMotion = commonData_->postEffectSettings.disableCameraShake;
	floatTime_ += deltaTime;

	for (std::size_t i = 0; i < kPanels.size(); ++i) {
		const auto& layout = kPanels[i];
		auto& panel = panels_[i];
		const float phase = floatTime_ * 1.6f + static_cast<float>(i) * 1.7f;
		const float sway = reducedMotion ? 0.0f : std::sin(phase);
		auto position = layout.center;
		auto rotation = layout.rotation;
		position.y += 0.12f * sway;
		rotation.z += 0.014f * sway;

		panel.block.SetTranslate(position);
		panel.block.SetRotate(rotation);
		panel.block.Update();

		const auto block = MathUtility::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, rotation, position);
		panel.projection = MathUtility::Multiply(panel.faceToBlock, MathUtility::Multiply(block, camera_.GetViewProjectionMatrix()));
	}
}

void ResultScene::Update() {
	float deltaTime = ctx_.timeManager->GetDeltaTime();
	UpdatePanels(deltaTime);

	// 歪みのパラメータにDeltaTime加算
	glitchParam_.time += deltaTime;
	scanlineParam_.time += deltaTime;

	auto* scanline = ctx_.engineContext->postEffectPipeline->GetPass(PostEffectType::Scanline);
	if (scanline) {
		scanline->SetScanlineParam(scanlineParam_);
	}

	auto* barrelDistortionParam = ctx_.engineContext->postEffectPipeline->GetPass(PostEffectType::BarrelDistortion);
	if (barrelDistortionParam) {
		barrelDistortionParam->SetFisheyeParam(barrelDistortionParam_);
	}

	auto* glitch = ctx_.engineContext->postEffectPipeline->GetPass(PostEffectType::Glitch);
	if (glitch) {
		bool shouldGlitch = commonData_->postEffectSettings.glitchEnabled;
		glitch->SetGlitchTime(glitchParam_.time);
		glitch->SetGlitchIntensity(shouldGlitch ? glitchParam_.intensity : 0.0f);
	}

	// スコア表示更新
	scoreDisplay_->Update(deltaTime);

#ifdef USE_IMGUI
	if (ctx_.engineContext->editorVisible) {
		// ボタングループのImGui描画
		ImGui::Begin("Button Editor");
		buttons_->DrawImGui();
		ImGui::End();
	}
#endif

	// ボタングループの更新
	buttons_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime);
}

void ResultScene::PrepareDraw() {
	auto* engine = ctx_.engineContext;
	auto* dx = engine->object3dCommon->GetDxCommon();
	engine->srvManager->PreDraw();
	panelTarget_->BeginRender(dx);

	stageText_.Draw();
	resultText_->Draw();

	// スコア表示描画
	scoreDisplay_->Draw();

	// ボタングループの描画
	buttons_->Draw();
	panelTarget_->EndRender(dx);
}

void ResultScene::Draw() {
	for (auto& panel : panels_) {
		panel.block.Draw();
	}

	for (auto& panel : panels_) {
		panel.face.Update(&panel.projection);
		panel.face.Draw();
	}
}

void ResultScene::Finalize() {
	auto* lighting = ctx_.engineContext->object3dCommon;
	lighting->SetDirectionalLightParam(previousDirectionalLight_);
	lighting->SetPointLightParam(previousPointLight_);
	lighting->SetSpotLightParam(previousSpotLight_);
	TinyEngine::AudioManager::Get().StopBGM();
}
