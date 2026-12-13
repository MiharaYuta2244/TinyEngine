#include "Framework.h"
#include "Font.h"
#include "Logger.h"
#include <format>

void Framework::Initialize() {
	Logger::Initialize();
	CoInitializeEx(0, COINIT_MULTITHREADED);

	// ウィンドウ作成
	winApp_ = std::make_shared<WinApp>();

	// DirectX12 デバイス初期化
	dxCommon_ = std::make_unique<DirectXCommon>();

	// SRVManager
	srvManager_ = std::make_unique<SrvManager>();

#ifdef USE_IMGUI
	// ImGuiManager
	imGuiManager_ = std::make_unique<ImGuiManager>();
#endif

	// テクスチャマネージャー
	textureManager_ = std::make_unique<TextureManager>();

	// Object3dCommon
	object3dCommon_ = std::make_unique<Object3dCommon>();

	// ModelManager
	modelManager_ = std::make_unique<ModelManager>();

	// Sprite共通部
	spriteCommon_ = std::make_unique<SpriteCommon>();

	// 経過時間
	timeManager_ = std::make_unique<TimeManager>();

	// パーティクルコモン
	particleCommon_ = std::make_unique<ParticleCommon>();

	// DirectInput
	input_ = std::make_unique<DirectInput>();

	// GamePad
	gamePad_ = std::make_unique<GamePad>();

	// DebugCamera
	debugCamera_ = std::make_unique<Camera>();

	// SkyboxCommon
	skyboxCommon_ = std::make_unique<SkyboxCommon>();

	// RenderTexture
	renderTexture_ = std::make_unique<RenderTexture>();

	// DirectX12 デバイス初期化
	dxCommon_->Initialize(winApp_);

	// SrvManager
	srvManager_->Initialize(dxCommon_.get());

	// RenderTexture
	renderTexture_->Initialize(dxCommon_.get(), srvManager_.get(), WinApp::kClientWidth, WinApp::kClientHeight);

	// Gameパネル用
	gameViewRenderTexture_ = std::make_unique<RenderTexture>();
	gameViewRenderTexture_->Initialize(dxCommon_.get(), srvManager_.get(), WinApp::kClientWidth, WinApp::kClientHeight);

	// PostEffectPipeline
	postEffectPipeline_ = std::make_unique<PostEffectPipeline>();
	postEffectPipeline_->Inititlize(dxCommon_.get(), srvManager_.get(), textureManager_.get(), renderTexture_.get());
	postEffectPipeline_->SetEffects({PostEffectType::FullScreen});

	// FontCommon
	fontCommon_ = std::make_unique<FontCommon>();
	fontCommon_->Initialize(dxCommon_.get());
	engineContext_.fontCommon = fontCommon_.get();

#ifdef USE_IMGUI
	// ImGuiManagerの初期化
	imGuiManager_->Initialize(
	    dxCommon_->GetWinApp()->GetHWND(), dxCommon_->GetDevice(), dxCommon_->GetCommandQueue(), dxCommon_->GetSwapChainDescBufferCount(), dxCommon_->GetRtvFormat(), srvManager_.get());

	// ====== サイバーパンク風 カスタムスタイル（シアン × イエロー） ======
	ImGuiStyle& style = ImGui::GetStyle();

	// 1. エッジをシャープに（ハイテクな無骨さを強調）
	style.WindowRounding = 0.0f;
	style.ChildRounding = 0.0f;
	style.FrameRounding = 0.0f;
	style.PopupRounding = 0.0f;
	style.ScrollbarRounding = 0.0f;
	style.GrabRounding = 0.0f;
	style.TabRounding = 0.0f;

	// 2. ボーダー（枠線）の太さを設定
	style.WindowBorderSize = 1.0f;
	style.FrameBorderSize = 1.0f;
	style.PopupBorderSize = 1.0f;

	// 3. カラー設定
	ImVec4* colors = style.Colors;

	// テキスト（少し青みがかった白で視認性を確保）
	colors[ImGuiCol_Text] = ImVec4(0.9f, 0.95f, 1.0f, 1.0f);
	colors[ImGuiCol_TextDisabled] = ImVec4(0.3f, 0.4f, 0.5f, 1.0f);

	// 背景（深く沈んだネイビー系ダークグレー）
	colors[ImGuiCol_WindowBg] = ImVec4(0.03f, 0.04f, 0.05f, 0.95f);
	colors[ImGuiCol_ChildBg] = ImVec4(0.03f, 0.04f, 0.05f, 0.95f);
	colors[ImGuiCol_PopupBg] = ImVec4(0.03f, 0.04f, 0.05f, 0.95f);

	// 枠線（メインカラーのシアンで発光させる）
	colors[ImGuiCol_Border] = ImVec4(0.0f, 0.8f, 0.8f, 0.6f);
	colors[ImGuiCol_BorderShadow] = ImVec4(0.0f, 0.0f, 0.0f, 0.0f);

	// フレーム（入力欄などの背景）
	colors[ImGuiCol_FrameBg] = ImVec4(0.0f, 0.2f, 0.3f, 0.8f);
	colors[ImGuiCol_FrameBgHovered] = ImVec4(0.0f, 0.4f, 0.5f, 0.8f);
	colors[ImGuiCol_FrameBgActive] = ImVec4(0.8f, 0.8f, 0.0f, 0.6f); // 入力時はイエローのアクセント

	// タイトルバー
	colors[ImGuiCol_TitleBg] = ImVec4(0.02f, 0.02f, 0.03f, 1.0f);
	colors[ImGuiCol_TitleBgActive] = ImVec4(0.0f, 0.4f, 0.5f, 1.0f);
	colors[ImGuiCol_TitleBgCollapsed] = ImVec4(0.0f, 0.0f, 0.0f, 0.5f);

	// スクロールバー
	colors[ImGuiCol_ScrollbarBg] = ImVec4(0.02f, 0.02f, 0.03f, 0.5f);
	colors[ImGuiCol_ScrollbarGrab] = ImVec4(0.0f, 0.3f, 0.4f, 1.0f);
	colors[ImGuiCol_ScrollbarGrabHovered] = ImVec4(0.0f, 0.5f, 0.6f, 1.0f);
	colors[ImGuiCol_ScrollbarGrabActive] = ImVec4(1.0f, 1.0f, 0.0f, 1.0f); // スクロール中はイエロー

	// ボタン（通常: 暗いシアン、ホバー: 明るいシアン、クリック: イエロー）
	colors[ImGuiCol_Button] = ImVec4(0.0f, 0.3f, 0.4f, 1.0f);
	colors[ImGuiCol_ButtonHovered] = ImVec4(0.0f, 0.5f, 0.6f, 1.0f);
	colors[ImGuiCol_ButtonActive] = ImVec4(1.0f, 1.0f, 0.0f, 1.0f); // クリック時にイエローが弾ける

	// ヘッダー / 選択リスト（SceneEditorのオブジェクトリスト等）
	colors[ImGuiCol_Header] = ImVec4(0.0f, 0.4f, 0.5f, 1.0f);
	colors[ImGuiCol_HeaderHovered] = ImVec4(0.0f, 0.6f, 0.7f, 1.0f);
	colors[ImGuiCol_HeaderActive] = ImVec4(1.0f, 1.0f, 0.0f, 0.8f); // 選択決定時にイエロー

	// タブ
	colors[ImGuiCol_Tab] = ImVec4(0.0f, 0.2f, 0.3f, 1.0f);
	colors[ImGuiCol_TabHovered] = ImVec4(0.0f, 0.5f, 0.6f, 1.0f);
	colors[ImGuiCol_TabActive] = ImVec4(0.0f, 0.4f, 0.5f, 1.0f);
	colors[ImGuiCol_TabUnfocused] = ImVec4(0.0f, 0.1f, 0.15f, 1.0f);
	colors[ImGuiCol_TabUnfocusedActive] = ImVec4(0.0f, 0.2f, 0.3f, 1.0f);

	// アクセントパーツ（チェックマークやスライダーのつまみは常にイエロー）
	colors[ImGuiCol_CheckMark] = ImVec4(1.0f, 1.0f, 0.0f, 1.0f);
	colors[ImGuiCol_SliderGrab] = ImVec4(0.8f, 0.8f, 0.0f, 1.0f);
	colors[ImGuiCol_SliderGrabActive] = ImVec4(1.0f, 1.0f, 0.0f, 1.0f);
	colors[ImGuiCol_ResizeGrip] = ImVec4(1.0f, 1.0f, 0.0f, 0.3f);
	colors[ImGuiCol_ResizeGripHovered] = ImVec4(1.0f, 1.0f, 0.0f, 0.7f);
	colors[ImGuiCol_ResizeGripActive] = ImVec4(1.0f, 1.0f, 0.0f, 1.0f);
#endif

	// テクスチャマネージャー
	textureManager_->Initialize(dxCommon_.get(), srvManager_.get());

	// Object3dCommon
	object3dCommon_->Initialize(dxCommon_.get());

	// ModelManager
	modelManager_->Initialize(dxCommon_.get(), textureManager_.get());
	modelManager_->AllModelLoad();

	// Sprite共通部
	spriteCommon_->Initialize(dxCommon_.get());

	// ParticleCommon
	particleCommon_->Initialize(dxCommon_.get());

	// SkyboxCommon
	skyboxCommon_->Initialize(dxCommon_.get());

	// DebugCamera
	debugCamera_->Initialize();
	debugCamera_->SetTranslation({0.0f, 0.0f, -75.0f});
	object3dCommon_->SetDefaultCamera(debugCamera_.get());
	particleCommon_->SetDefaultCamera(debugCamera_.get());

	// コンテキスト構造体
	engineContext_.timeManager = timeManager_.get();
	engineContext_.object3dCommon = object3dCommon_.get();
	engineContext_.spriteCommon = spriteCommon_.get();
	engineContext_.modelManager = modelManager_.get();
	engineContext_.textureManager = textureManager_.get();
	engineContext_.particleCommon = particleCommon_.get();
	engineContext_.srvManager = srvManager_.get();
	engineContext_.skyboxCommon = skyboxCommon_.get();
	engineContext_.postEffectPipeline = postEffectPipeline_.get();

	// DirectInput
	input_->Initialize(winApp_.get());

	// フォントの登録
	TinyEngine::Font::LoadFontFile(L"Resources/Fonts/DelaGothicOne-Regular.ttf");
}

void Framework::Update() {
	// シーンに依らず、経過時間と入力は更新しておく
	timeManager_->Update();
	fps_ = 1.0f / timeManager_->GetDeltaTime();
	input_->Update();
	gamePad_->Update();
	engineContext_.menuKeyboardAvailable = true;

#ifdef USE_IMGUI
	if (input_->KeyTriggered(DIK_F8)) {
		editorVisibilityRequested_ = !editorVisibilityRequested_;
	}

	engineContext_.editorVisible = editorVisibilityRequested_;
	imGuiManager_->BeginFrame();

	if (engineContext_.editorVisible) {
		imGuiManager_->BeginDockSpace();
		if (ImGui::BeginMenuBar()) {
			if (ImGui::BeginMenu("View")) {
				if (ImGui::MenuItem("Show Editor", "F8", true)) {
					editorVisibilityRequested_ = false;
				}
				ImGui::EndMenu();
			}
			ImGui::EndMenuBar();
		}

		// ドッキングされたゲーム画面の拡縮を補正し、編集用ウィンドウへのクリックを除外する
		engineContext_.menuPointerAvailable = false;
		if (ImGui::Begin("Game")) {
			const ImVec2 panelSize = ImGui::GetContentRegionAvail();

			if (panelSize.x > 0.0f && panelSize.y > 0.0f) {
				const ImTextureID gameTexId = (ImTextureID)srvManager_->GetGPUDescriptorHandle(gameViewRenderTexture_->GetSRVIndexColor()).ptr;
				ImGui::Image(gameTexId, panelSize);
				engineContext_.menuPointerAvailable = ImGui::IsItemHovered();

				if (engineContext_.menuPointerAvailable) {
					const auto imagePosition = ImGui::GetItemRectMin();
					const auto mouse = ImGui::GetIO().MousePos;
					engineContext_.menuPointerPosition = {(mouse.x - imagePosition.x) * WinApp::kClientWidth / panelSize.x, (mouse.y - imagePosition.y) * WinApp::kClientHeight / panelSize.y};
				}
			}
		}

		engineContext_.menuKeyboardAvailable = !ImGui::GetIO().WantCaptureKeyboard;
		ImGui::End();
	}
#endif
	if (!engineContext_.editorVisible) {
		// ウィンドウの拡縮に合わせて、描画と同じ基準座標に変換する
		RECT client{};
		const HWND window = winApp_->GetHWND();
		const auto mouse = input_->GetMousePosition();
		engineContext_.menuPointerAvailable = GetForegroundWindow() == window && GetClientRect(window, &client) && mouse.x >= 0.0f && mouse.y >= 0.0f && mouse.x < static_cast<float>(client.right) &&
		                                      mouse.y < static_cast<float>(client.bottom);
		if (engineContext_.menuPointerAvailable) {
			engineContext_.menuPointerPosition = {mouse.x * WinApp::kClientWidth / static_cast<float>(client.right), mouse.y * WinApp::kClientHeight / static_cast<float>(client.bottom)};
		}
	}

	const bool keyboardMouseInput = input_->HasKeyPress() || (engineContext_.menuPointerAvailable && input_->HasMouseInput());
	const bool gamePadInput = gamePad_->HasNewInput();

	if (!gamePad_->GetState().connected) {
		engineContext_.usingGamePad = false;
	} else if (keyboardMouseInput != gamePadInput) {
		// 両方が同じフレームに入力された場合は、現在の操作デバイスを維持する
		engineContext_.usingGamePad = gamePadInput;
	}

	gamePad_->SetRumbleEnabled(engineContext_.usingGamePad);

	// デバッグカメラ更新
	debugCamera_->Update(*input_, *gamePad_);
}

void Framework::Finalize() {
#ifdef USE_IMGUI
	imGuiManager_->Finalize();
#endif

	Logger::Finalize();

	// フォントの登録解除
	TinyEngine::Font::UnloadFontFiles();

	CloseHandle(dxCommon_->GetFenceEvent());

	CoUninitialize();
}

void Framework::Run() {
	// ゲームの初期化
	Initialize();

	using Clock = std::chrono::steady_clock;
	auto previous = Clock::now();
	double totalMs = 0, worstMs = 0;
	int frames = 0, slowFrames = 0;
	auto report = [&] {
		if (frames && totalMs > 0) {
			Logger::Log(std::format("frames count={} avg_fps={:.1f} max_ms={:.1f} over_33ms={}", frames, frames * 1000.0 / totalMs, worstMs, slowFrames), LogLevel::Info);
		}
		totalMs = worstMs = 0;
		frames = slowFrames = 0;
	};

	while (true) {
		// ウィンドウメッセージの処理
		if (!winApp_->ProcessMessage()) {
			break;
		}

		// 毎フレーム更新
		Update();

		// 終了リクエストが来たら抜ける
		if (IsEndRequest()) {
			break;
		}

		// 描画
		Draw();

		const auto now = Clock::now();
		const double ms = std::chrono::duration<double, std::milli>(now - previous).count();
		previous = now;
		totalMs += ms;
		++frames;

		if (ms > worstMs) {
			worstMs = ms;
		}

		if (ms > 33.0) {
			++slowFrames;
		}

		if (totalMs >= 10000.0) {
			report();
		}
	}
	report();

	// ゲームの終了
	Finalize();
}

void Framework::PreDraw() {
	// 描画開始
	dxCommon_->BeginFrame();
}

void Framework::PostDraw() {
	SRVManagerPreDraw();

	// エディタ表示中はGameパネル用、ゲーム表示中はバックバッファに出力する
	RenderTexture* outputTarget = engineContext_.editorVisible ? gameViewRenderTexture_.get() : nullptr;
	postEffectPipeline_->Excute(dxCommon_.get(), srvManager_.get(), activeRenderTexture_->GetSRVIndexColor(), activeRenderTexture_->GetSRVIndexDepth(), outputTarget);

#ifdef USE_IMGUI
	if (engineContext_.editorVisible) {
		auto cmd = dxCommon_->GetCommandList();
		const auto backBufferRTV = dxCommon_->GetCurrentBackBufferRTV();
		cmd->OMSetRenderTargets(1, &backBufferRTV, false, nullptr);
		const auto viewport = dxCommon_->CreateViewport();
		const auto scissor = dxCommon_->CreateScissor();
		cmd->RSSetViewports(1, &viewport);
		cmd->RSSetScissorRects(1, &scissor);
		imGuiManager_->EndDockSpace();
		imGuiManager_->Render(cmd);
	} else {
		ImGui::EndFrame();
	}
#endif

	dxCommon_->EndFrame();
}

void Framework::SRVManagerPreDraw() { srvManager_->PreDraw(); }

void Framework::BeginRender(RenderTexture* sceneTarget) {
	activeRenderTexture_ = sceneTarget ? sceneTarget : renderTexture_.get();
	postEffectPipeline_->SetSceneTarget(activeRenderTexture_);
	activeRenderTexture_->BeginRender(dxCommon_.get());
}

void Framework::EndRender() { activeRenderTexture_->EndRender(dxCommon_.get()); }
