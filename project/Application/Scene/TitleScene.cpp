#include "TitleScene.h"
#include "AudioManager.h"
#include "Game/GameAudio.h"
#include "GameObjects/PlayTestConfig.h"
#include "MathUtility.h"
#include "SceneManager.h"
#include "UI/TitlePalette.h"
#include "Utility/VisualPalette.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>
#include <fstream>
#include <numbers>
#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace TinyEngine;

namespace {
constexpr char kTitleStylePath[] = "Resources/Json/UI/TitleRun.json";

TitleRunStyle LoadTitleStyle() {
	std::ifstream file(kTitleStylePath);
	if (file) {
		try {
			auto style = Json::parse(file).get<TitleRunStyle>();
			style.radius = std::clamp(style.radius, 60.0f, 360.0f);
			return style;
		} catch (const Json::exception&) {
			// 編集中のファイルが不完全でもタイトルを表示する
		}
	}
	return {};
}

#ifdef USE_IMGUI
void EditTitleStyle(TitleRunStyle& style) {
	static const char* status = "";
	if (ImGui::Begin("タイトル演出")) {
		ImGui::SliderFloat("スペクトラム半径", &style.radius, 60.0f, 360.0f, "%.0f px", ImGuiSliderFlags_AlwaysClamp);
		ImGui::ColorEdit3("スペクトラム", &style.spectrum.x);
		ImGui::ColorEdit3("背景", &style.sky.x);
		ImGui::ColorEdit3("ビル街", &style.skyline.x);
		ImGui::ColorEdit3("地面・奥", &style.roadFar.x);
		ImGui::ColorEdit3("地面・手前", &style.roadNear.x);
		ImGui::ColorEdit3("タイトルロゴ", &style.logo.x);
		ImGui::ColorEdit3("輪郭", &style.outline.x);
		ImGui::ColorEdit3("着地の煙", &style.smoke.x);
		ImGui::Checkbox("タイトル専用のプレイヤー色", &style.overridePlayer);
		if (style.overridePlayer) {
			ImGui::ColorEdit3("プレイヤー", &style.player.x);
		}
		if (ImGui::Button("保存")) {
			std::ofstream file(kTitleStylePath);
			file << Json(style).dump(2) << '\n';
			file.close();
			status = file ? "保存しました" : "保存に失敗しました";
		}
		ImGui::SameLine();
		if (ImGui::Button("初期値に戻す")) {
			style = {};
			status = "";
		}
		if (ImGui::IsAnyItemActive()) {
			status = "";
		}
		ImGui::TextUnformatted(status);
	}
	ImGui::End();
}
#endif

using Page = OptionMenu::Page;
constexpr Vector3 kTitleCameraPosition{0.0f, 0.0f, -20.5f};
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
	titleTransition_ = false;
	optionWeight_ = 0.0f;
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
	std::wstring startLabel = L"ゲーム開始";

	if (PlaytestConfig::enabled) {
		// 次の番号を採番する前に、遊び終えた人の番号を回答欄に残す
		InitializeSurvey();
		Playtest::log.PrepareParticipant();
		startLabel += L" " + Playtest::log.Label();
	}

	menu_->AddItem(startLabel, [this]() { ctx_.sceneTransition->ChangeScene(PlaytestConfig::enabled ? "Stage1" : "StageSelect", FadeStyle::Logo); });
	menu_->AddItem(L"オプション", [this]() {
		menuState_ = TitleMenuState::Option;
		optionMenu_->ResetState();
	});
	menu_->AddItem(L"終了", [this]() {
		finishTimer_ = std::make_unique<GameTimer>();
		finishTimer_->Initialize(0.5f);
	});
	menu_->SetStartPos({86.0f, 418.0f});
	menu_->SetOffsetY(74.0f);
	menu_->BindLayout("title");
	menu_->SetTitleStyle();

	// ポーズ画面に移動せずに、起動画面から同じレイアウトを編集できるようにする
	pausePreview_ = std::make_unique<MenuList>();
	pausePreview_->Initialize(ctx.engineContext, settingsMenuFont_, decideEffect_);
	pausePreview_->AddItem(L"再開", []() {}, true);
	pausePreview_->AddItem(L"オプション", []() {}, true);
	pausePreview_->AddItem(L"ステージをやりなおす", []() {}, true);
	pausePreview_->AddItem(L"ステージセレクトに戻る", []() {}, true);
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
	titleLogo_->SetSize({578.0f, 59.54f});
	run_.style = LoadTitleStyle();

	runnerCamera_.SetFovY(0.70f);
	run_.Initialize(ctx.engineContext, runnerCamera_);
	focusRow_ = 0.0f;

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

	// シーンで使うエフェクトの宣言
	ctx_.engineContext->postEffectPipeline->SetEffects({
	    PostEffectType::Scanline,         // 走査線
	    PostEffectType::BarrelDistortion, // ブラウン管風
	    PostEffectType::Glitch,           // グリッチ
	});

	// ロゴとメニューを読みやすく保ち、720pで4px間隔の走査線を毎秒1本分流す
	barrelDistortionParam_.strength = 0.012f;
	glitchParam_.intensity = 0.012f;
	scanlineParam_.scanlineCount = 180.0f;
	scanlineParam_.intensity = 0.24f;
	scanlineParam_.speed = 1.0f / scanlineParam_.scanlineCount;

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
}

void TitleScene::Update() {
	const float deltaTime = ctx_.timeManager->GetDeltaTime();
#ifdef USE_IMGUI
	if (ctx_.engineContext->editorVisible) {
		EditTitleStyle(run_.style);
	}
#endif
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
	if (!PlaytestConfig::enabled && ctx_.engineContext->editorVisible && menuState_ == TitleMenuState::Main && ctx_.keyboard->KeyTriggered(DIK_F5)) {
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
	if (!isFading && !skippedThisFrame && !titleTransition_) {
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
			ImGui::DragFloat("Intensity##Scanline", &scanlineParam_.intensity, 0.01f, 0.0f, 1.0f);
			ImGui::DragFloat("Speed", &scanlineParam_.speed, 0.0005f, 0.0f, 5.0f, "%.4f");
		}

		// =======================
		// Fisheye
		// =======================
		if (ImGui::CollapsingHeader("Fisheye")) {
			ImGui::DragFloat("Strength", &barrelDistortionParam_.strength, 0.001f, 0.0f, 5.0f);
		}

		// =======================
		// Glitch
		// =======================
		if (ImGui::CollapsingHeader("Glitch")) {
			ImGui::DragFloat("Intensity##Glitch", &glitchParam_.intensity, 0.001f, 0.0f, 5.0f);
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
	const bool pageChanged = previousPage != page;
	backdropPage_ = page;
	const bool reduceMotion = commonData_->postEffectSettings.disableCameraShake;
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
		titleTransition_ = cameraTravel_ < 1.0f && (previousPage == Page::Count || page == Page::Count);
	}

	const float distance = cameraDestination_.x - cameraDeparture_.x;
	const float duration = std::clamp(0.52f + std::abs(distance) * 0.004f, 0.52f, 1.04f);
	cameraTravel_ = reduceMotion ? 1.0f : std::min(cameraTravel_ + deltaTime / duration, 1.0f);
	const float ease = cameraTravel_ * cameraTravel_ * (3.0f - 2.0f * cameraTravel_);
	titleTransition_ = titleTransition_ && cameraTravel_ < 1.0f;
	optionWeight_ = options ? 1.0f : 0.0f;

	if (titleTransition_) {
		optionWeight_ = options ? ease : 1.0f - ease;
	}

	cameraAnchor_ = {std::lerp(cameraDeparture_.x, cameraDestination_.x, ease), std::lerp(cameraDeparture_.y, cameraDestination_.y, ease), std::lerp(cameraDeparture_.z, cameraDestination_.z, ease)};
	const float motion = reduceMotion ? 0.0f : 1.0f;
	const float travel = cameraTravel_ < 1.0f ? std::sin(cameraTravel_ * std::numbers::pi_v<float>) : 0.0f;
	const float direction = distance < 0.0f ? -1.0f : 1.0f;
	const float pan = std::min(1.0f, std::abs(distance) / 22.0f);

	if ((!options || titleTransition_) && !previewPause_ && !previewPauseOptions_) {
		const float height = -1.6f + motion * focusRow_ * 0.48f;
		const float z = kTitleCameraPosition.z - motion * focusRow_ * 0.45f;
		runnerCamera_.SetTranslation({0.0f, height, z});
		runnerCamera_.SetRotate({std::atan2(height, -z), 0.0f, -0.025f});
		const auto& palette = commonData_->postEffectSettings.visualColors.Palette();
		run_.Update(deltaTime, reduceMotion, focusRow_, GetVisualColor(palette, VisualColor::Player), runnerCamera_);
	}

	if (titleTransition_) {
		// 往復で同じ軌道を使い、パネルが読める向きを保ったまま横移動する
		backdropCamera_.SetFovY(0.70f);
		backdropCamera_.SetTranslation(cameraAnchor_);
		backdropCamera_.SetRotate({0.0f, 0.0f, -0.025f});
	} else if (options) {
		backdropCamera_.SetFovY(0.70f + (0.045f + 0.115f * pan) * travel);
		backdropCamera_.SetTranslation({cameraAnchor_.x, cameraAnchor_.y + (0.6f + 2.2f * pan) * travel, cameraAnchor_.z - travel * std::clamp(std::abs(distance) * 0.30f, 2.8f, 15.0f)});
		backdropCamera_.SetRotate({0.08f * travel * pan, 0.20f * travel * direction * pan, -0.025f + 0.11f * travel * direction * pan});
	}

	titleLogo_->SetPosition({60.0f, 67.0f - 4.0f * backdropPulse_ * motion});
	titleLogo_->SetColor(run_.style.logo);
	titleLogo_->Update();

	if (!options && !titleTransition_) {
		return;
	}

	const Page panelPage = titleTransition_ ? Page::Root : page;
	for (std::size_t i = 0; i < panelBlocks_.size(); ++i) {
		auto& block = panelBlocks_[i];
		const auto& station = kStations[i];
		const bool active = StationIndex(panelPage) == i;
		const auto size = active && panelPage == Page::Colors ? kColorFaceSize : kFaceSize;
		block.SetTransform({
		    {size.x * 0.5f + 0.20f, size.y * 0.5f + 0.20f, 0.32f},
            station.rotation, active ? PanelCenter(panelPage) : station.center
        });
		const auto& stationTint = kOptionColors[static_cast<std::size_t>(active ? panelPage : kStationPages[i])];
		const float brightness = active ? 0.15f + backdropPulse_ * 0.04f : 0.09f;
		const Vector4 litColor{0.026f + stationTint.x * brightness, 0.038f + stationTint.y * brightness, 0.060f + stationTint.z * brightness, 1.0f};
		block.SetColor(kStationPages[i] == Page::Effects ? TitlePalette::Panel : litColor);
		block.Update();
	}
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

	for (std::size_t i = 0; i < panelSurfaces_.size(); ++i) {
		auto& surface = panelSurfaces_[i];
		const bool current = ShowsWorldPanel() && i == activePanel_;

		if (surface.page == Page::Count) {
			continue;
		}

		const bool outgoing = cameraTravel_ < 1.0f && (titleTransition_ ? i == activePanel_ : StationIndex(surface.page) != StationIndex(backdropPage_));

		if (!current && !outgoing) {
			continue;
		}

		const auto projection = PanelProjection(surface.page, backdropCamera_.GetViewProjectionMatrix());
		surface.face.Update(&projection);
		surface.face.Draw();
	}
}

void TitleScene::InitializeSurvey() {
	auto& panel = survey_.emplace();
	auto* engine = ctx_.engineContext;
	constexpr float center = 1040.0f;
	panel.background.Initialize(engine, "white.png");
	panel.background.SetPosition({850.0f, 116.0f});
	panel.background.SetSize({380.0f, 488.0f});
	panel.background.SetColor(TitlePalette::Inset);
	panel.background.Update();

	// 添付画像の白い余白を含め、縦横比を保ったまま表示する
	panel.qr.Initialize(engine, "PlaytestSurvey.png");
	panel.qr.SetPosition({center - 156.0f, 212.0f});
	panel.qr.SetSize({312.0f, 313.0f});
	panel.qr.Update();

	auto line = [&](TextSprite& text, const std::wstring& label, float y, float scale, const Vector4& color) {
		text.Initialize(engine, &settingsMenuFont_, label);
		text.SetAnchorPoint({0.5f, 0.5f});
		text.SetPosition({center, y});
		text.SetScale(std::min(scale, 348.0f / text.GetTextSize().x));
		text.SetColor(color);
		text.Update();
	};

	line(panel.heading, L"プレイ後アンケート", 150.0f, 1.0f, TitlePalette::Gold);
	line(panel.instruction, L"スマホでQRコードを読み取ってください", 188.0f, 0.7f, TitlePalette::Text);

	if (Playtest::log.HasAttempt()) {
		line(panel.participant, L"回答用の参加番号  " + Playtest::log.Label(), 563.0f, 0.9f, TitlePalette::Gold);
	} else {
		line(panel.participant, L"プレイ後にご協力ください", 563.0f, 0.8f, TitlePalette::Text);
	}
}

void TitleScene::DrawTitle() {
	run_.Draw();
	titleLogo_->Draw();
	menu_->Draw();

	if (survey_) {
		survey_->background.Draw();
		survey_->qr.Draw();
		survey_->heading.Draw();
		survey_->instruction.Draw();
		survey_->participant.Draw();
	}
}

void TitleScene::PrepareTitleTransition() {
	auto* engine = ctx_.engineContext;
	auto* dx = engine->object3dCommon->GetDxCommon();
	if (!titleTarget_) {
		titleTarget_ = std::make_unique<RenderTexture>();
		titleTarget_->Initialize(dx, engine->srvManager, WinApp::kClientWidth, WinApp::kClientHeight, TitlePalette::Background);
		titleLayer_.Initialize(engine, "white.png");
		titleLayer_.SetSrvHandle(engine->srvManager->GetGPUDescriptorHandle(titleTarget_->GetSRVIndexColor()));
		titleLayer_.SetClampTexture(true);
		titleLayer_.SetZDepth(99.99f);
	}

	// 走り・煙・FFT・メニューを毎フレーム合成し、パネルより奥で左へ流す
	engine->srvManager->PreDraw();
	titleTarget_->BeginRender(dx);
	DrawTitle();
	titleTarget_->EndRender(dx);
	const float zoom = 0.12f * optionWeight_;
	titleLayer_.SetSize({kScreenWidth * (1 + zoom), kScreenHeight * (1 + zoom)});
	titleLayer_.SetPosition({-kScreenWidth * zoom, -kScreenHeight * zoom * 0.5f});
	titleLayer_.SetColor({1, 1, 1, (1 - optionWeight_) * (1 - optionWeight_)});
	titleLayer_.Update();
}

void TitleScene::PrepareDraw() {
	if (titleTransition_) {
		PrepareTitleTransition();
	}

	if (previewPauseOptions_) {
		pauseOptionPreview_->PrepareDraw();
	} else if (ShowsWorldPanel()) {
		PrepareWorldPanel();
	}
}

void TitleScene::Draw() {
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
	} else if (menuState_ == TitleMenuState::Main && !titleTransition_) {
		DrawTitle();
	} else {
		if (titleTransition_) {
			titleLayer_.Draw();
		}
		DrawWorldPanels();
		optionMenu_->DrawHelp(std::clamp((optionWeight_ - 0.55f) / 0.45f, 0.0f, 1.0f));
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
