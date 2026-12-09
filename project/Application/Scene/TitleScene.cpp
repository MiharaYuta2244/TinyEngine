#include "TitleScene.h"
#include "Game/GameAudio.h"
#include "GameObjects/PlaytestConfig.h"
#include "MathUtility.h"
#include "SceneManager.h"
#include "UI/TitlePalette.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>
#include <numbers>

using namespace TinyEngine;

namespace {
using Page = OptionMenu::Page;
constexpr Vector3 kTitleCameraPosition{0.0f, 0.0f, -20.5f};
constexpr std::array<Vector4, 3> kMainColors = {
    {
     TitlePalette::Blue,
     TitlePalette::Teal,
     TitlePalette::Violet,
     }
};

constexpr std::array<Vector4, 8> kOptionColors = {
    {
     {0.13f, 0.45f, 0.56f, 1.0f},
     {0.30f, 0.25f, 0.62f, 1.0f},
     {0.17f, 0.37f, 0.67f, 1.0f},
     {0.34f, 0.27f, 0.57f, 1.0f},
     {0.16f, 0.41f, 0.68f, 1.0f},
     {0.14f, 0.49f, 0.60f, 1.0f},
     {0.18f, 0.49f, 0.41f, 1.0f},
     {0.17f, 0.46f, 0.49f, 1.0f},
     }
};

struct PanelStation {
	Vector3 center;
	Vector3 rotation;
};

// ルート、ポストエフェクト、入力、音声、アクセシビリティの順
constexpr std::array<PanelStation, 5> kStations = {
    {
     {{22.0f, 0.0f, 0.0f}, {0.06f, -0.19f, 0.045f}},
     {{-24.0f, 1.0f, 3.0f}, {-0.08f, 0.31f, -0.065f}},
     {{61.0f, -1.2f, 7.0f}, {0.10f, -0.28f, 0.072f}},
     {{105.0f, 1.5f, 1.0f}, {-0.04f, 0.28f, -0.053f}},
     {{146.0f, 0.2f, 10.0f}, {0.04f, -0.26f, 0.05f}},
     }
};

constexpr std::array<Page, kStations.size()> kStationPages{Page::Root, Page::Effects, Page::Input, Page::Audio, Page::Accessibility};
constexpr std::array<std::size_t, static_cast<std::size_t>(Page::Count)> kPageStations{0, 1, 2, 3, 2, 2, 4, 4};
constexpr Vector2 kFaceSize{13.30f, 11.23f};
constexpr Vector2 kColorFaceSize{22.1f, 10.0f};
constexpr float kScreenWidth = static_cast<float>(WinApp::kClientWidth);
constexpr float kScreenHeight = static_cast<float>(WinApp::kClientHeight);

std::size_t StationIndex(Page page) { return kPageStations[static_cast<std::size_t>(page)]; }

Vector3 PanelCenter(Page page) {
	auto center = kStations[StationIndex(page)].center;
	if (page == Page::Colors) {
		center.y += 1.35f; // 下段の色見本を操作ガイドより上に収める
	}

	return center;
}

Matrix4x4 PanelProjection(Page page, const Matrix4x4& viewProjection) {
	const auto& station = kStations[StationIndex(page)];
	const auto size = page == Page::Colors ? kColorFaceSize : kFaceSize;
	const auto face = MathUtility::MakeAffineMatrix({size.x, -size.y, 1.0f}, Vector3{}, {0.0f, 0.0f, -0.34f});
	const auto block = MathUtility::MakeAffineMatrix({1.0f, 1.0f, 1.0f}, station.rotation, PanelCenter(page));

	return MathUtility::Multiply(MathUtility::Multiply(face, block), viewProjection);
}
} // namespace

void TitleScene::Initialize(const SceneContext& ctx) {
	ctx_ = ctx;
	commonData_ = ctx_.sceneManager->GetCommonData();
	commonData_->killCount = 0;
	commonData_->clearTime = 0.0f;
	commonData_->currentStageNo = 1;
	commonData_->currentStageKey = "Stage1";
	menuState_ = TitleMenuState::Main;
	backdropPage_ = Page::Count;
	cameraTravel_ = 1.0f;
	cameraDestination_ = cameraAnchor_ = cameraDeparture_ = kTitleCameraPosition;

	for (auto& panel : panelSurfaces_) {
		panel.page = Page::Count;
	}

	if (!sceneTarget_) {
		auto* engine = ctx_.engineContext;
		sceneTarget_ = std::make_unique<RenderTexture>();
		sceneTarget_->Initialize(engine->object3dCommon->GetDxCommon(), engine->srvManager, WinApp::kClientWidth, WinApp::kClientHeight, TitlePalette::Background);
	}

	decideEffect_.Initialize(ctx.engineContext);
	decideEffect_.Reset();
	const auto japanese = Font::MakeJapaneseCharSet(true);
	titleMenuFont_.Initialize(ctx.engineContext, L"Dela Gothic One", 40, japanese);
	settingsMenuFont_.Initialize(ctx.engineContext, L"Dela Gothic One", 30, japanese);

	// メニューの生成&初期化
	menu_ = std::make_unique<MenuList>();
	menu_->Initialize(ctx.engineContext, titleMenuFont_, decideEffect_);
	menu_->AddItem(L"ゲーム開始", [this]() { ctx_.sceneTransition->ChangeScene("StageSelect", FadeStyle::Logo); });
	menu_->AddItem(L"オプション", [this]() {
		menuState_ = TitleMenuState::Option;
		optionMenu_->ResetState();
	});
	menu_->AddItem(L"終了", [this]() {
		finishTimer_ = std::make_unique<GameTimer>();
		finishTimer_->Initialize(0.5f);
	});
	menu_->SetStartPos({124.0f, 300.0f});
	menu_->SetOffsetY(74.0f);
	menu_->BindLayout("title");
	menu_->SetTitleStyle();

	// ポーズ画面に移動せずに、起動画面から同じレイアウトを編集できるようにする
	pausePreview_ = std::make_unique<MenuList>();
	pausePreview_->Initialize(ctx.engineContext, settingsMenuFont_, decideEffect_);
	pausePreview_->AddItem(L"再開", []() {}, true);
	pausePreview_->AddItem(L"オプション", []() {}, true);
	pausePreview_->AddItem(L"タイトルへ戻る", []() {}, true);
	pausePreview_->BindLayout("pause");
	previewFont_ = std::make_unique<Font>();
	previewFont_->Initialize(ctx.engineContext, L"Dela Gothic One", 20, Font::MakeJapaneseCharSet(true));
	previewHeading_ = std::make_unique<TextSprite>();
	previewHeading_->Initialize(ctx.engineContext, previewFont_.get(), L"ポーズ");

	// オプションの各カテゴリはタイトルとポーズで共通利用する
	optionMenu_ = std::make_unique<OptionMenu>();
	optionMenu_->Initialize(
	    ctx.engineContext, settingsMenuFont_, decideEffect_, &commonData_->postEffectSettings,
	    [this]() {
		    menuState_ = TitleMenuState::Main;
		    menu_->ResetState();
	    },
	    OptionMenu::Presentation::Title);

	// タイトルロゴの生成&初期化
	titleLogo_ = std::make_unique<Sprite>();
	titleLogo_->Initialize(ctx.engineContext, "Title_Logo.png");
	titleLogo_->SetSize({700.0f, 72.1f});
	titleLogo_->SetEnableShine(true);

	// 背景の3Dブロック
	for (auto& block : backdropBlocks_) {
		block.Initialize(ctx.engineContext, "Title backdrop");
		block.SetCamera(&backdropCamera_);
		block.SetModel("Cube.obj");
		block.SetEnableFoging(false);
		block.SetEnvScale(0.0f);
	}

	for (std::size_t i = 0; i < panelBlocks_.size(); ++i) {
		auto& block = panelBlocks_[i];
		block.Initialize(ctx.engineContext, "Title settings panel");
		block.SetCamera(&backdropCamera_);
		block.SetModel("Cube.obj");
		block.SetEnableFoging(false);
		block.SetEnvScale(0.0f);
		// 文字の背面に鏡面反射が出ないよう、ポストエフェクトのパネルを一定の色で描く
		block.SetEnableLighting(kStationPages[i] != Page::Effects);
	}

	for (std::size_t i = 0; i < stationFragments_.size(); ++i) {
		auto& fragment = stationFragments_[i];
		fragment.Initialize(ctx.engineContext, "Title settings fragment");
		fragment.SetCamera(&backdropCamera_);
		fragment.SetModel("Cube.obj");
		fragment.SetEnableFoging(false);
		fragment.SetEnvScale(0.0f);
		fragment.SetEnableLighting(kStationPages[i / 2] != Page::Effects);
	}

	// シーンで使うエフェクトの宣言
	ctx_.engineContext->postEffectPipeline->SetEffects({
	    PostEffectType::Scanline,         // 走査線
	    PostEffectType::BarrelDistortion, // ブラウン管風
	    PostEffectType::Glitch,           // グリッチ
	});

	barrelDistortionParam_.strength = 0.012f;
	glitchParam_.intensity = 0.025f;
	scanlineParam_.scanlineCount = 150.0f;
	scanlineParam_.intensity = 0.20f;
	scanlineParam_.speed = 5.0f;

	TinyEngine::AudioManager::Get().PlayBGM(GameAudio::BGM::Title);

	// 黒背景生成&初期化
	blackBg_ = std::make_unique<Sprite>();
	blackBg_->Initialize(ctx.engineContext, "white.png");
	blackBg_->SetSize({1280.0f, 720.0f});
	blackBg_->SetColor({0, 0, 0, 1});

	// コントローラー画像生成&初期化
	controllerImage_ = std::make_unique<Sprite>();
	controllerImage_->Initialize(ctx.engineContext, "Controller.png");
	controllerImage_->SetPosition({640.0f, 360.0f});
	controllerImage_->SetAnchorPoint({0.5f, 0.5f});

	// コントローラー推奨テキスト生成&初期化
	recommended_ = std::make_unique<Sprite>();
	recommended_->Initialize(ctx.engineContext, "Recommended.png");
	recommended_->SetPosition({640.0f, 600.0f});
	recommended_->SetAnchorPoint({0.5f, 0.5f});
	UpdateBackdrop(0.0f, false);
}

void TitleScene::Update() {
	const float deltaTime = ctx_.timeManager->GetDeltaTime();
	const auto preview = ctx_.engineContext->editorVisible ? MenuLayoutStore::Get().DrawImGui() : std::string{};
	previewPause_ = preview == "pause";
	previewPauseOptions_ = preview.starts_with("option.");

	if (previewPauseOptions_) {
		if (!pauseOptionPreview_) {
			pauseOptionPreview_ = std::make_unique<OptionMenu>();
			pauseOptionPreview_->Initialize(ctx_.engineContext, settingsMenuFont_, decideEffect_, &commonData_->postEffectSettings, [this]() { pauseOptionPreview_->ResetState(); });
		}
		pauseOptionPreview_->PreviewLayout(preview);
	}

	if (preview == "title") {
		if (menuState_ != TitleMenuState::Main) {
			menu_->ResetState();
		}

		menuState_ = TitleMenuState::Main;
	} else if (optionMenu_->PreviewLayout(preview)) {
		menuState_ = TitleMenuState::Option;
	}

#if defined(NDEBUG) || defined(_DEBUG)
	// エフェクトエディタシーンへの遷移
	if (ctx_.engineContext->editorVisible && menuState_ == TitleMenuState::Main && ctx_.keyboard->KeyTriggered(DIK_F5)) {
		ctx_.sceneTransition->ChangeScene("EffectEditor", FadeStyle::Logo);
	}
#endif

	// 黒背景＆コントローラー画像のフェードアウト処理
	float totalFadeTime = fadeWaitDuration_ + fadeOutDuration_;
	bool isFading = false;
	bool skippedThisFrame = false;

	// 初回のみフェード処理およびスキップ入力チェックを行う
	if (isRecommended_) {
		isFading = (fadeTimer_ < totalFadeTime);

		if (isFading) {
			fadeTimer_ += deltaTime;
			float alpha = 1.0f;

			// 透明度を下げる
			if (fadeTimer_ > fadeWaitDuration_) {
				float progress = (fadeTimer_ - fadeWaitDuration_) / fadeOutDuration_;
				alpha = std::clamp(1.0f - progress, 0.0f, 1.0f);
			}

			// アルファ値を適用
			blackBg_->SetColor({0.0f, 0.0f, 0.0f, alpha});
			controllerImage_->SetColor({1.0f, 1.0f, 1.0f, alpha});
			recommended_->SetColor({1.0f, 1.0f, 1.0f, alpha});

			// ゲームパッド推奨スキップ
			if (ctx_.keyboard->KeyTriggered(DIK_SPACE) || ctx_.gamePad->GetState().buttons.a) {
				fadeTimer_ = totalFadeTime;
				isFading = false;
				isRecommended_ = false;  // 次回以降表示しないようにフラグを倒す
				skippedThisFrame = true; // このフレームでスキップされたことを記録
			}
		} else {
			// フェード時間が終了したら表示完了とみなす
			isRecommended_ = false;
		}
	}

	// メニューの更新
	bool interacted = false;
	if (!isFading && !skippedThisFrame) {
		if (previewPause_) {
			pausePreview_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime);
		} else if (previewPauseOptions_) {
			pauseOptionPreview_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime);
		} else if (menuState_ == TitleMenuState::Main) {
			interacted = menu_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime);
		} else {
			const auto pointer = ProjectMenuPointer();
			auto& available = ctx_.engineContext->menuPointerAvailable;
			const bool screenPointerAvailable = available;
			available = screenPointerAvailable && (!ShowsWorldPanel() || pointer.has_value());
			interacted = optionMenu_->Update(ctx_.keyboard, ctx_.gamePad, deltaTime, pointer ? &*pointer : nullptr);
			available = screenPointerAvailable;
		}
	}
	decideEffect_.Update(deltaTime);

	UpdateBackdrop(deltaTime, interacted);

	// 黒背景更新
	blackBg_->Update();

	// コントローラー画像更新
	controllerImage_->Update();

	// コントローラー推奨テキスト更新
	recommended_->Update();

	// 歪みのパラメータにDeltaTime加算
	glitchParam_.time += deltaTime;
	scanlineParam_.time += deltaTime;

	// ゲーム終了タイマー更新
	if (finishTimer_) {
		finishTimer_->Update(deltaTime);

		if (finishTimer_->IsEnd()) {
			// ゲーム終了
			PostQuitMessage(0);
		}
	}

#ifdef USE_IMGUI
	if (ctx_.engineContext->editorVisible) {
		ImGui::Begin("PostEffect");

		// =======================
		// Scanline
		// =======================
		if (ImGui::CollapsingHeader("Scanline")) {
			ImGui::DragFloat("ScanlineCount", &scanlineParam_.scanlineCount, 1.0f, 1.0f, 2000.0f);
			ImGui::DragFloat("Intensity", &scanlineParam_.intensity, 0.01f, 0.0f, 5.0f);
			ImGui::DragFloat("Speed", &scanlineParam_.speed, 0.01f, 0.0f, 5.0f);
		}

		// =======================
		// Fisheye
		// =======================
		if (ImGui::CollapsingHeader("Fisheye")) {
			ImGui::DragFloat("Strength", &barrelDistortionParam_.strength, 0.01f, 0.0f, 5.0f);
		}

		// =======================
		// Glitch
		// =======================
		if (ImGui::CollapsingHeader("Glitch")) {
			ImGui::DragFloat("Intensity", &glitchParam_.intensity, 0.01f, 0.0f, 5.0f);
		}

		ImGui::End();
	}
#endif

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
		glitch->SetGlitchTime(glitchParam_.time);
		glitch->SetGlitchIntensity(glitchParam_.intensity);
	}
}

void TitleScene::UpdateBackdrop(float deltaTime, bool interacted) {
	const bool options = ShowsWorldPanel();
	const Page page = options ? optionMenu_->CurrentPage() : Page::Count;
	const Page previousPage = backdropPage_;
	const int selection = options ? optionMenu_->SelectedIndex() : menu_->SelectedIndex();
	const bool pageChanged = previousPage != page;
	backdropPage_ = page;
	const bool reduceMotion = commonData_->postEffectSettings.disableCameraShake;
	backdropTime_ += deltaTime;
	backdropPulse_ = interacted || pageChanged ? 1.0f : backdropPulse_ * std::exp(-8.0f * deltaTime);

	const float follow = 1.0f - std::exp(-9.0f * deltaTime);
	focusRow_ = std::lerp(focusRow_, static_cast<float>(menu_->SelectedIndex()), follow);

	if (pageChanged) {
		cameraDeparture_ = cameraAnchor_;
		const bool returning = (previousPage == Page::Root && page == Page::Count) || (previousPage != Page::Count && previousPage != Page::Root && page == OptionMenu::ParentOf(previousPage));
		bool opening = false;
		if (options) {
			const auto station = StationIndex(page);
			const auto& center = kStations[station].center;
			cameraDestination_ = {center.x - 1.15f, center.y + 0.10f, center.z - 21.5f};
			opening = (previousPage == Page::Count && page == Page::Root) || (previousPage == Page::Root && station != 0 && page == kStationPages[station]);
		} else {
			cameraDestination_ = kTitleCameraPosition;
		}
		cameraTravel_ = interacted && (opening || returning) ? 0.0f : 1.0f;
	}

	const float distance = cameraDestination_.x - cameraDeparture_.x;
	const float duration = std::clamp(0.52f + std::abs(distance) * 0.004f, 0.52f, 1.04f);
	cameraTravel_ = reduceMotion ? 1.0f : std::min(cameraTravel_ + deltaTime / duration, 1.0f);
	const float ease = cameraTravel_ * cameraTravel_ * (3.0f - 2.0f * cameraTravel_);
	cameraAnchor_ = {std::lerp(cameraDeparture_.x, cameraDestination_.x, ease), std::lerp(cameraDeparture_.y, cameraDestination_.y, ease), std::lerp(cameraDeparture_.z, cameraDestination_.z, ease)};
	const float motion = reduceMotion ? 0.0f : 1.0f;
	const float travel = cameraTravel_ < 1.0f ? std::sin(cameraTravel_ * std::numbers::pi_v<float>) : 0.0f;
	const float direction = distance < 0.0f ? -1.0f : 1.0f;
	const float pan = std::min(1.0f, std::abs(distance) / 22.0f);
	backdropCamera_.SetFovY(0.70f + (0.045f + 0.115f * pan) * travel);
	backdropCamera_.SetTranslation({cameraAnchor_.x, cameraAnchor_.y + (0.6f + 2.2f * pan) * travel, cameraAnchor_.z - travel * std::clamp(std::abs(distance) * 0.30f, 2.8f, 15.0f)});
	backdropCamera_.SetRotate({0.08f * travel * pan, 0.20f * travel * direction * pan, -0.025f + 0.11f * travel * direction * pan});

	const auto tint = options ? kOptionColors[static_cast<std::size_t>(page)] : kMainColors[selection];
	backdropTint_.x = std::lerp(backdropTint_.x, tint.x, follow);
	backdropTint_.y = std::lerp(backdropTint_.y, tint.y, follow);
	backdropTint_.z = std::lerp(backdropTint_.z, tint.z, follow);

	for (size_t i = 0; i < backdropBlocks_.size(); ++i) {
		// 5・5・2の三段を崩さず、選択中の段を手前へ動かす
		const int row = static_cast<int>(i / 5);
		const float column = static_cast<float>(i % 5);
		const float phase = static_cast<float>(i) * 1.19f;
		const float drift = std::sin(backdropTime_ * 0.85f + phase) * motion;
		const float focus = std::max(0.0f, 1.0f - std::abs(focusRow_ - static_cast<float>(row)) * 0.80f);
		const float push = focus * (0.40f + backdropPulse_ * 1.15f) * motion;
		const float x = 4.45f + (column + (row == 2 ? 1.5f : 0.0f)) * 1.78f;
		const float y = (1.0f - static_cast<float>(row)) * 2.0f;
		const float expansion = 1.0f + 0.14f * backdropPulse_ * focus * motion;
		auto& block = backdropBlocks_[i];
		block.SetTransform({
		    {0.70f * expansion,     0.70f * expansion,      0.36f                       },
		    {0.12f + drift * 0.08f, -0.36f + drift * 0.16f, 0.06f + drift * 0.06f       },
		    {x + 0.14f * drift,     y + 0.15f * drift,      0.8f + column * 0.40f - push},
		});
		const float brightness = 0.24f + focus * (0.43f + 0.22f * backdropPulse_);
		block.SetColor({0.04f + backdropTint_.x * brightness, 0.07f + backdropTint_.y * brightness, 0.09f + backdropTint_.z * brightness, 1.0f});
		block.Update();
	}

	for (std::size_t i = 0; i < panelBlocks_.size(); ++i) {
		auto& block = panelBlocks_[i];
		const auto& station = kStations[i];
		const bool active = options && StationIndex(page) == i;
		const auto size = active && page == Page::Colors ? kColorFaceSize : kFaceSize;
		block.SetTransform({
		    {size.x * 0.5f + 0.20f, size.y * 0.5f + 0.20f, 0.32f},
            station.rotation, active ? PanelCenter(page) : station.center
        });
		const auto& stationTint = kOptionColors[static_cast<std::size_t>(active ? page : kStationPages[i])];
		const float brightness = active ? 0.15f + backdropPulse_ * 0.04f : 0.09f;
		const Vector4 litColor{0.026f + stationTint.x * brightness, 0.038f + stationTint.y * brightness, 0.060f + stationTint.z * brightness, 1.0f};
		block.SetColor(kStationPages[i] == Page::Effects ? TitlePalette::Panel : litColor);
		block.Update();
	}

	for (std::size_t i = 0; i < stationFragments_.size(); ++i) {
		const auto& station = kStations[i / 2];
		const auto& fragmentTint = kOptionColors[static_cast<std::size_t>(kStationPages[i / 2])];
		const float side = i % 2 == 0 ? -1.0f : 1.0f;
		const float drift = motion * std::sin(backdropTime_ * 0.72f + static_cast<float>(i));
		auto& fragment = stationFragments_[i];
		fragment.SetTransform({
		    {1.35f,		                   2.5f,		                                   0.34f		                        },
		    {0.17f + drift * 0.14f,           side * 0.37f + drift * 0.15f,                   side * 0.24f                         },
		    {station.center.x + side * 10.4f, station.center.y - side * 3.2f + drift * 0.45f, station.center.z + 5.0f + side * 2.7f},
		});
		fragment.SetColor({fragmentTint.x * 0.25f, fragmentTint.y * 0.25f, fragmentTint.z * 0.25f, 1.0f});
		fragment.Update();
	}

	titleLogo_->SetPosition({105.0f - focusRow_ * 2.0f * motion, 151.0f - 4.0f * backdropPulse_ * motion});
	titleLogo_->SetColor({1.0f, 0.71f + 0.13f * backdropPulse_, 0.24f + 0.15f * backdropPulse_, 1.0f});
	titleLogo_->Update();
}

bool TitleScene::ShowsWorldPanel() const { return !previewPause_ && !previewPauseOptions_ && menuState_ == TitleMenuState::Option; }

std::optional<Vector2> TitleScene::ProjectMenuPointer() {
	if (!ShowsWorldPanel() || !ctx_.engineContext->menuPointerAvailable) {
		return std::nullopt;
	}

	const auto pointer = ctx_.engineContext->menuPointerPosition;
	const float x = 2.0f * pointer.x / kScreenWidth - 1.0f;
	const float y = 1.0f - 2.0f * pointer.y / kScreenHeight;
	const auto page = optionMenu_->CurrentPage();
	const auto bounds = OptionMenu::TitlePanelBounds(page);
	auto inverse = MathUtility::Inverse(PanelProjection(page, backdropCamera_.GetViewProjectionMatrix()));
	Vector3 nearPoint{x, y, 0.0f};
	Vector3 farPoint{x, y, 1.0f};
	const auto nearFace = MathUtility::Transform(nearPoint, inverse);
	const auto farFace = MathUtility::Transform(farPoint, inverse);
	const float depth = farFace.z - nearFace.z;

	if (std::abs(depth) < 0.00001f) {
		return std::nullopt;
	}

	const float hit = -nearFace.z / depth;

	if (hit < 0.0f || hit > 1.0f) {
		return std::nullopt;
	}

	// 板ポリゴン上の座標を設定画面の論理ピクセルに戻す
	return Vector2{
	    bounds.origin.x + (std::lerp(nearFace.x, farFace.x, hit) + 0.5f) * bounds.size.x,
	    bounds.origin.y + (std::lerp(nearFace.y, farFace.y, hit) + 0.5f) * bounds.size.y,
	};
}

void TitleScene::PrepareWorldPanel() {
	const auto page = optionMenu_->CurrentPage();
	const auto bounds = OptionMenu::TitlePanelBounds(page);

	if (panelSurfaces_[activePanel_].page != page) {
		activePanel_ = 1 - activePanel_;
	}

	auto& surface = panelSurfaces_[activePanel_];
	auto* engine = ctx_.engineContext;
	auto* dx = engine->object3dCommon->GetDxCommon();

	if (!surface.target) {
		surface.target = std::make_unique<RenderTexture>();
		surface.target->Initialize(dx, engine->srvManager, WinApp::kClientWidth, WinApp::kClientHeight, {0.0f, 0.0f, 0.0f, 0.0f});
		surface.face.Initialize(engine, "white.png");
		surface.face.SetAnchorPoint({0.5f, 0.5f});
		surface.face.SetSrvHandle(engine->srvManager->GetGPUDescriptorHandle(surface.target->GetSRVIndexColor()));
	}

	surface.face.SetUVScale({bounds.size.x / kScreenWidth, bounds.size.y / kScreenHeight, 1.0f});
	surface.face.SetUVTranslate({bounds.origin.x / kScreenWidth, bounds.origin.y / kScreenHeight, 0.0f});

	// 配色プレビューを先に描画してから、設定パネルのテクスチャへ貼り込む
	optionMenu_->PrepareDraw();
	engine->srvManager->PreDraw();
	surface.target->BeginRender(dx);
	optionMenu_->DrawPanel();
	surface.target->EndRender(dx);
	surface.page = page;
}

void TitleScene::DrawWorldPanels() {
	if (backdropPage_ == Page::Count && cameraTravel_ >= 1.0f) {
		return;
	}

	for (auto& block : panelBlocks_) {
		block.Draw();
	}

	for (auto& fragment : stationFragments_) {
		fragment.Draw();
	}

	for (std::size_t i = 0; i < panelSurfaces_.size(); ++i) {
		auto& surface = panelSurfaces_[i];
		const bool current = ShowsWorldPanel() && i == activePanel_;

		if (surface.page == Page::Count) {
			continue;
		}

		const bool outgoing = cameraTravel_ < 1.0f && (backdropPage_ == Page::Count ? i == activePanel_ : StationIndex(surface.page) != StationIndex(backdropPage_));

		if (!current && !outgoing) {
			continue;
		}

		const auto projection = PanelProjection(surface.page, backdropCamera_.GetViewProjectionMatrix());
		surface.face.Update(&projection);
		surface.face.Draw();
	}
}

void TitleScene::PrepareDraw() {
	if (previewPauseOptions_) {
		pauseOptionPreview_->PrepareDraw();
	} else if (ShowsWorldPanel()) {
		PrepareWorldPanel();
	}
}

void TitleScene::Draw() {
	if (!previewPause_ && !previewPauseOptions_) {
		// タイトルの三段とオプションの背景が、カメラ移動中に同時に映り込むのを防ぐ
		if (menuState_ == TitleMenuState::Main && cameraTravel_ >= 1.0f) {
			for (auto& block : backdropBlocks_) {
				block.Draw();
			}
		} else {
			DrawWorldPanels();
		}
	}

	// メニュー描画
	if (previewPause_) {
		pausePreview_->Draw();
		const auto& layout = MenuLayoutStore::Get().Layout("pause");
		previewHeading_->SetPosition(layout.headingPosition);
		previewHeading_->SetScale(layout.headingScale);
		previewHeading_->SetColor(layout.colors.heading);
		previewHeading_->Update();
		previewHeading_->Draw();
	} else if (previewPauseOptions_) {
		pauseOptionPreview_->Draw();
	} else if (menuState_ == TitleMenuState::Main) {
		titleLogo_->Draw();
		menu_->Draw();
	} else {
		optionMenu_->DrawHelp();
	}

	if (isRecommended_) {
		// 黒背景描画
		blackBg_->Draw();

		// コントローラー画像描画
		controllerImage_->Draw();

		// コントローラー推奨テキスト描画
		recommended_->Draw();
	}
}

void TitleScene::Finalize() { TinyEngine::AudioManager::Get().StopBGM(); }
