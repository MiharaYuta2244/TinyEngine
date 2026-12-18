#include "GameObjects/PlayTestConfig.h"
#include "GamePlayScene.h"
#include "Effect/EffectGenerator.h"
#include "EffectLibrary.h"
#include "Game/GameAudio.h"
#include "InputBindings.h"
#include "Logger.h"
#include "MathUtility.h"
#include "SceneManager.h"
#include "WinApp.h"
#include <algorithm>
#include <cmath>
#include <format>

#ifdef USE_IMGUI
#include "GameObjects/Enemy/Behavior/AssaultBehavior.h"
#include "GameObjects/Enemy/Behavior/BomberBehavior.h"
#include "GameObjects/Enemy/Behavior/NormalBehavior.h"
#include "GameObjects/Enemy/Behavior/ShotgunBehavior.h"
#include "GameObjects/Enemy/EnemySettings.h"
#include "GameObjects/Item/Molotov.h"
#include "GameObjects/Item/Soap.h"
#include "GameObjects/Player/PlayerSettings.h"
#include "imgui.h"
#endif

using namespace TinyEngine;

namespace {
constexpr float kLowHealthThreshold = 2.0f;
constexpr float kCriticalHealthThreshold = 1.0f;
constexpr float kLowHealthBlinkPeriod = 1.0f;
constexpr float kCriticalHealthBlinkPeriod = 0.5f;

#ifdef USE_IMGUI
void DrawGameplayTuning() {
	ImGui::SetNextWindowSize(ImVec2(420.0f, 480.0f), ImGuiCond_FirstUseEver);
	if (ImGui::Begin("Gameplay Tuning")) {
		PlayerSettings::DrawImGui();
		EnemySettings::DrawImGui();
		NormalBehavior::DrawSettingsImGui();
		ShotgunBehavior::DrawSettingsImGui();
		BomberBehavior::DrawSettingsImGui();
		AssaultBehavior::DrawSettingsImGui();
		Soap::DrawSettingsImGui();
		Molotov::DrawSettingsImGui();
	}
	ImGui::End();
}
#endif
} // namespace

void GamePlayScene::Initialize(const SceneContext& ctx) {
	ctx_ = ctx;
	commonData_ = ctx_.sceneManager->GetCommonData();

	// 共通データをリセット
	commonData_->killCount = 0;
	commonData_->clearTime = 0.0f;
	commonData_->currentStageNo = stageNo_;
	commonData_->currentStageKey = "Stage" + std::to_string(stageNo_);

	// プレイヤーの生成
	player_ = std::make_unique<Player>();

	// ライトの設定
	dirLight_.color = {1, 1, 1, 1};
	dirLight_.intensity = 1.0f;
	dirLight_.direction = {0.5f, 0.5f, -0.5f};
	ctx.engineContext->object3dCommon->SetDirectionalLightParam(dirLight_);

	// カメラの生成&初期化
	mainCamera_ = std::make_unique<Camera>();
	mainCamera_->Initialize();

	// カメラの設定
	ctx_.currentCamera = mainCamera_.get();
	ctx_.engineContext->object3dCommon->SetDefaultCamera(ctx_.currentCamera);
	ctx_.engineContext->particleCommon->SetDefaultCamera(ctx_.currentCamera);

	// デカール管理インスタンス
	decalManager_ = std::make_unique<DecalManager>();
	decalManager_->Initialize(ctx.engineContext);

	// プレイヤーの初期化
	player_->Initialize(ctx_.engineContext, decalManager_.get());

	cameraPosY_ = -20.0f;
	ctx_.currentCamera->SetTranslation({0.0f, 60.0f, 0.0f});

	// カメラのパラメータ初期化
	InitializeGameSceneCamera();

	// 敵の生成&初期化
	enemyManager_ = std::make_unique<EnemyManager>();
	enemyManager_->Initialize(ctx_.engineContext, decalManager_.get(), stagePath_);

	// 敵の武器管理インスタンス生成
	enemyWeaponManager_ = std::make_unique<EnemyWeaponManager>();

	// フラッシュエフェクトの生成&初期化
	flashEffect_ = std::make_unique<FlashEffect>();
	flashEffect_->Initialize(ctx_.engineContext);
	killTint_.Initialize(ctx_.engineContext, "white.png");
	killTint_.SetSize({1280, 720});
	killTintTime_ = hitStop_ = 0.0f;

	// 画面の四辺に警告枠を配置
	constexpr float width = static_cast<float>(WinApp::kClientWidth);
	constexpr float height = static_cast<float>(WinApp::kClientHeight);
	constexpr float thickness = 8.0f;
	constexpr Vector2 positions[] = {
	    {0.0f,              0.0f              },
	    {0.0f,              height - thickness},
	    {0.0f,              thickness         },
	    {width - thickness, thickness         },
	};

	constexpr Vector2 sizes[] = {
	    {width,     thickness                },
	    {width,     thickness                },
	    {thickness, height - 2.0f * thickness},
	    {thickness, height - 2.0f * thickness},
	};

	for (size_t i = 0; i < lowHealthBorder_.size(); ++i) {
		auto& edge = lowHealthBorder_[i];
		edge.Initialize(ctx_.engineContext, "white.png");
		edge.SetPosition(positions[i]);
		edge.SetSize(sizes[i]);
		edge.Update();
	}

	lowHealthBlinkPhase_ = 0.0f;
	isLowHealthBorderVisible_ = false;

	// 背景やキャラクターの色に依存せずHPを読めるよう、白文字に黒い下地を敷く。
	numericHealthBackground_.Initialize(ctx_.engineContext, "white.png");
	numericHealthBackground_.SetPosition({24.0f, 24.0f});
	numericHealthBackground_.SetColor({0.0f, 0.0f, 0.0f, 1.0f});
	numericHealthFont_.Initialize(ctx_.engineContext, L"Dela Gothic One", 38);
	numericHealthText_.Initialize(ctx_.engineContext, &numericHealthFont_, L"");
	numericHealthText_.SetPosition({40.0f, 36.0f});

	// レターボックスの生成&初期化
	letterBox_ = std::make_unique<LetterBox>();
	letterBox_->Initialize(ctx_.engineContext);

	// テキストカットイン演出の生成&初期化
	clearCutIn_ = std::make_unique<StageClearCutIn>();
	clearCutIn_->Initialize(ctx_.engineContext, stageNo_);

	// ステージ管理インスタンスの生成&初期化
	stage_ = std::make_unique<Stage>();
	stage_->Initialize(ctx, decalManager_.get(), stagePath_);

	// ゴールの座標を取得
	Vector3 goalPos = stage_->GetGoal()->GetTransform().translate;

	// カメラのpivotを求める
	Vector3 playerPos = player_->GetPosition();
	Vector3 playerRot = player_->GetRotation();
	Vector3 forward = {std::sin(playerRot.y), 0.0f, std::cos(playerRot.y)};
	introStartPivot_ = {playerPos.x + forward.x * offsetDistance_, cameraPosYAnim_, playerPos.z + forward.z * offsetDistance_};
	introGoalPivot_ = {goalPos.x + forward.x * offsetDistance_, cameraPosYAnim_, goalPos.z + forward.z * offsetDistance_};

	// フェード待ち状態に設定
	introPhase_ = CameraAnimState::WaitingForFade;
	isIntroPlaying_ = true;

	// シーン遷移要求制御変数
	isTransitionRequested_ = false;

	// ポストエフェクト管理インスタンス生成&初期化
	postEffectController_ = std::make_unique<GamePlayPostEffectController>();
	postEffectController_->Initialize(ctx_);

	// プレイヤー死亡時カメラ演出用インスタンス生成
	cameraZoomController_ = std::make_unique<CameraDeathZoomController>();

	// シーンエディターの生成&初期化
	sceneEditor_ = std::make_unique<SceneEditor>();
	sceneEditor_->Initialize();

	// 当たり判定管理インスタンス生成
	collisionManager_ = std::make_unique<CollisionManager>();

	// ステージ1の時のみ操作説明用のUIを表示
	if (stagePath_ == "Stage1/") {
		controlUI_ = std::make_unique<ControlUI>();
		controlUI_->Initialize(ctx.engineContext, decalManager_.get());
		controlUI_->AddAttackUIDecal({2, 2, 2});
		controlUI_->AddHoldUIDecal({2, 2, 2});
	}

	TinyEngine::AudioManager::Get().PlayBGM(GameAudio::BGM::Game);

	// ステージ開始演出用レターボックスの生成&初期化
	introLetterBox_ = std::make_unique<LetterBox>();
	introLetterBox_->Initialize(ctx_.engineContext);

	// デバッグカメラ有効フラグを初期化
	isDebugCameraActive_ = false;

	++attemptNumber_;
	hits_ = heals_ = 0;
	nextSampleTime_ = 5.0f;
	attemptActive_ = true;
	Playtest::log.Begin(player_->GetCurrentHP(), commonData_->postEffectSettings.numericHealthDisplay);
	LogAttempt("attempt_start", std::format("enemies={} goal_x={:.2f} goal_z={:.2f}", enemyManager_->GetEnemies().size(), goalPos.x, goalPos.z));
	player_->SetHealthObserver([this](float before, float after) {
		if (!attemptActive_) {
			return;
		}

		Playtest::log.Health(after);
		const bool hit = after < before;

		if (hit) {
			++hits_;
		} else {
			++heals_;
		}

		LogAttempt(hit ? "damage" : "heal", std::format("hp_before={:g}", before));
	});
}

void GamePlayScene::LogAttempt(const char* event, const std::string& details) const {
	const auto pos = player_->GetPosition();
	Logger::App(
	    std::format(
	        "{} stage={} attempt={} time_s={:.2f} x={:.2f} z={:.2f} hp={:g}{}{}", event, stageNo_, attemptNumber_, commonData_->clearTime, pos.x, pos.z, player_->GetCurrentHP(),
	        details.empty() ? "" : " ", details));
}

void GamePlayScene::EndAttempt(const char* result) {
	if (!attemptActive_) {
		return;
	}

	attemptActive_ = false;
	Playtest::log.End(result, commonData_->killCount);
	LogAttempt("attempt_end", std::format("result={} kills={} hits={} heals={}", result, commonData_->killCount, hits_, heals_));
}

void GamePlayScene::Update() {
	ctx_.currentCamera->SetShakeEnabled(!commonData_->postEffectSettings.disableCameraShake);
#ifdef USE_IMGUI
	if (ctx_.engineContext->editorVisible) {
		DrawGameplayTuning();
	}
#endif
	float deltaTime = ctx_.timeManager->GetDeltaTime();

	// カメラの動きだけを進める
	if (isIntroPlaying_) {
		UpdateCameraIntro(deltaTime);
		stage_->Update(deltaTime, player_->GetPosition(), ctx_.currentCamera);
		player_->PostUpdate();
		enemyManager_->PostUpdate();
		enemyManager_->UpdateBlastWarnings();
		decalManager_->SetCamera(ctx_.currentCamera);
		decalManager_->Update(deltaTime);
		postEffectController_->Update(deltaTime, player_->IsDead());

		// 演出用レターボックス更新
		introLetterBox_->Update(deltaTime);

		// カメラ演出をスキップ
		if (ctx_.keyboard->KeyDown(DIK_SPACE) || ctx_.gamePad->GetState().buttons.a) {
			introPhase_ = CameraAnimState::End;
			isIntroPlaying_ = false;
			introLetterBox_->Hide(); // スキップ時も退場させる
			InitializeGameSceneCamera();
		}

		return;
	}

	// ポーズ画面
	if ((ctx_.engineContext->menuKeyboardAvailable && ctx_.keyboard->KeyTriggered(DIK_ESCAPE)) || InputBindings::Get().Pressed(GameAction::Pause, ctx_.keyboard, ctx_.gamePad)) {
		ctx_.sceneTransition->PushScene("Pause");
		return;
	}

	// ゴールしていなければクリアタイムを加算
	if (!stage_->GetGoal()->GetIsGoal() && !player_->IsDead()) {
		commonData_->clearTime += deltaTime;
		Playtest::log.Tick(commonData_->clearTime, commonData_->postEffectSettings.numericHealthDisplay);
		if (attemptActive_ && commonData_->clearTime >= nextSampleTime_) {
			LogAttempt("position");
			nextSampleTime_ += 5.0f;
		}
	} else {
		// 敵をすべて殺す
		enemyManager_->AllDead();
	}

	// Keep pause and the stage clock responsive during the short impact hold.
	if (hitStop_ > 0 && !player_->IsDead() && !stage_->GetGoal()->GetIsGoal()) {
		hitStop_ -= deltaTime;
		if (hitStop_ > 0) {
			player_->BufferHitStopInput(ctx_.keyboard, ctx_.gamePad);
			return;
		}
	}
	killTintTime_ = std::max(0.0f, killTintTime_ - deltaTime);

	// ポストエフェクト更新
	postEffectController_->Update(deltaTime, player_->IsDead());

	// プレイヤーの更新処理
	player_->Update(
	    deltaTime, ctx_.keyboard, ctx_.gamePad, enemyManager_.get(), stage_->GetSoapManager()->GetObjects(), stage_->GetMolotovManager()->GetObjects(), stage_->GetBarricadeManager()->GetObjects());

	// 敵の更新処理
	enemyManager_->Update(deltaTime, player_.get(), *enemyWeaponManager_, stage_->GetSolidObstacles(), stage_->GetDoorManager(), stage_->GetGlassManager());

	// 敵の爆弾の更新処理
	enemyWeaponManager_->UpdateBombs(deltaTime);

	// ステージオブジェクトの更新
	stage_->Update(deltaTime, player_->GetPosition(), ctx_.currentCamera);

	// 当たり判定
	const CollisionContext collisionContext{
	    *ctx_.currentCamera,
	    [this](Enemy& enemy) { OnEnemyDeath(enemy); },
	    [this](Glass& glass, const Vector3& direction) { OnGlassBreak(glass, direction); },
	    [this] { TriggerPlayerHitEffect(); },
	};
	collisionManager_->CheckCollisions(*player_, *enemyManager_, *enemyWeaponManager_, *stage_, collisionContext, deltaTime);

	// 壊れた石鹸のエフェクト生成
	for (auto& soap : stage_->GetSoapManager()->GetObjects()) {
		if (soap->ConsumeJustBroken()) {
			GenerateSoapBreakEffect(soap->GetPos());
		}
	}

	// 押し戻し完了後の最終的な座標で、描画更新&AABB更新
	player_->PostUpdate();
	enemyManager_->PostUpdate();

	// 銃口と盾の描画位置が確定してから、ビームを伸ばす。
	collisionManager_->CheckEnemyBeams(*player_, *enemyManager_, *enemyWeaponManager_, *stage_, collisionContext, deltaTime);
	enemyWeaponManager_->UpdateBullets(deltaTime);

	for (auto& enemy : enemyManager_->GetEnemies()) {
		Vector3 point{};
		if (enemy->ConsumeImpact(point)) {
			EffectLibrary::Get().Spawn(ctx_.engineContext, "Strike", point, enemyDeathEffect_);
		}
	}
	if (killTintTime_ > 0) {
		killTint_.SetColor({0.68f, 0.028f, 0.06f, killTintTime_ * 1.02f});
		killTint_.Update();
	}

	if (player_->IsDead()) {
		EndAttempt("death");
	} else if (stage_->GetGoal()->GetIsGoal()) {
		EndAttempt("clear");
	}

	// ゴールしていたらフラッシュ開始
	if (stage_->GetGoal()->GetIsGoal()) {
		flashEffect_->Trigger();
	}

	// フラッシュの演出が終わったらレターボックスの出現
	if (flashEffect_->Finish()) {
		letterBox_->Trigger();

		// 死亡演出の開始処理
		postEffectController_->StartDeathAnimation();
	}

	// レターボックスが出切ったらテキストカットイン開始
	if (letterBox_->GetIsTriggered() && !letterBox_->GetIsActive()) {
		clearCutIn_->Trigger();
	}

	// カットインが終わったらシーン遷移
	if (clearCutIn_->IsFinished() && !postEffectController_->GetIsDeathAnimPlaying()) {
		if (!isTransitionRequested_) {
			ctx_.sceneTransition->ChangeScene("Result", FadeStyle::Logo);
			isTransitionRequested_ = true;
		}

		// クリアしたかどうかを記録
		commonData_->isClear = true;
	}

	// プレイヤーが死亡したらシーン遷移
	if (player_->IsDead()) {
		// カメラ演出開始
		Vector3 stageCenterPos = {
		    (introStartPivot_.x + introGoalPivot_.x) * 0.5f,
		    0.0f,
		    (introStartPivot_.z + introGoalPivot_.z) * 0.5f,
		};
		cameraZoomController_->Start(ctx_.currentCamera->GetTranslation(), ctx_.currentCamera->GetEuler(), stageCenterPos);

		// 演出中の決定入力はスキップにだけ使い、最終段階で次の入力を待つ
		const auto& pad = ctx_.gamePad->GetState();
		const bool decide = ctx_.keyboard->KeyTriggered(DIK_SPACE) || (pad.connected && pad.buttonsPressed.a);
		if (!isTransitionRequested_ && decide) {
			if (cameraZoomController_->GetIsFinished()) {
				commonData_->isClear = false;
				ctx_.sceneTransition->ChangeScene("Result", FadeStyle::Logo);
				isTransitionRequested_ = true;
			} else {
				cameraZoomController_->Skip();
			}
		}

		// カメラ演出更新
		Vector3 nextPos = cameraZoomController_->Update(deltaTime);
		ctx_.currentCamera->SetTranslation(nextPos);
		ctx_.currentCamera->SetEuler(cameraZoomController_->GetRotation());
	}

	if (controlUI_) {
		controlUI_->Update();
	}
	if (ctx_.engineContext->editorVisible) {
		stage_->DrawImGui();
		enemyManager_->DrawImGui(*player_);
		if (controlUI_) {
			controlUI_->DrawImGui();
		}
		player_->DrawImGui();
	}

#if defined(NDEBUG) || defined(_DEBUG)
	// 毎フレームオブジェクトリストを生成してシーンエディターに渡す
	std::vector<IGameObject*> editObjects;
	editObjects.push_back(player_.get());
	editObjects.push_back(stage_->GetGoal());
	for (auto& enemy : enemyManager_->GetEnemies()) {
		editObjects.push_back(enemy.get());
	}
	for (auto& wall : stage_->GetWallManager()->GetObjects()) {
		editObjects.push_back(wall.get());
	}
	for (auto& decoration : stage_->GetDecorationManager()->GetObjects()) {
		editObjects.push_back(decoration.get());
	}
	for (auto& barricade : stage_->GetBarricadeManager()->GetObjects()) {
		editObjects.push_back(barricade.get());
	}
	for (auto& door : stage_->GetDoorManager()->GetObjects()) {
		editObjects.push_back(door.get());
	}
	for (auto& glass : stage_->GetGlassManager()->GetObjects()) {
		editObjects.push_back(glass.get());
	}
	for (auto& cage : stage_->GetCageManager()->GetObjects()) {
		editObjects.push_back(cage.get());
	}
	for (auto& chest : stage_->GetTreasureChestManager()->GetObjects()) {
		editObjects.push_back(chest.get());
	}
	for (auto& soap : stage_->GetSoapManager()->GetObjects()) {
		editObjects.push_back(soap.get());
	}
	for (const auto& molotov : stage_->GetMolotovManager()->GetObjects()) {
		if (molotov->CanGrab()) {
			editObjects.push_back(molotov.get());
		}
	}

	// シーンエディターの更新
	sceneEditor_->Update(ctx_, editObjects, player_.get(), enemyManager_.get(), isDebugCameraActive_);

	// ドラッグ＆ドロップで要求されたオブジェクトを生成
	if (auto request = sceneEditor_->PollSpawnRequest()) {
		if (IGameObject* spawned = SpawnObject(*request)) {
			sceneEditor_->SelectObject(spawned);
		}
	}

	// デバッグ用ステージクリア
	if (sceneEditor_->PollStageClearRequest()) {
		if (!player_->IsDead()) {
			stage_->GetGoal()->SetIsGoal(true);
			EndAttempt("debug_clear");
		}
	}
#endif

	// パーティクルの更新
	for (auto& particle : enemyDeathEffect_) {
		particle->Update();
	}

	std::erase_if(enemyDeathEffect_, [](const std::unique_ptr<TinyEngine::Particle>& p) { return p->IsFinished(); });

	// ガラス破壊エフェクト
	for (auto& particle : glassBreakEffect_) {
		particle->Update();
	}
	std::erase_if(glassBreakEffect_, [](const std::unique_ptr<TinyEngine::Particle>& p) { return p->IsFinished(); });

	// 石鹸の箱破壊エフェクト
	for (auto& particle : soapBreakEffect_) {
		particle->Update();
	}
	std::erase_if(soapBreakEffect_, [](const std::unique_ptr<TinyEngine::Particle>& p) { return p->IsFinished(); });

	// カメラの追従
	if (!isDebugCameraActive_ && !player_->IsDead()) {
		ctx_.currentCamera->UpdateFollow(player_->GetPosition(), player_->GetRotation(), offsetDistance_, cameraPosY_, cameraAngle_, tiltSpeed_, deltaTime);
	}

	// プレイヤーが敵を掴んだらシェイク
	if (player_->GetIsGrabTriggered()) {
		ctx_.currentCamera->StartShake(0.2f, 0.2f);
		player_->SetIsGrabTriggered(false);
	}

	// カメラのシェイク更新
	ctx_.currentCamera->ShakeCamera(deltaTime, shakePower_);

	// カメラの更新
	if (isDebugCameraActive_) {
		ctx_.currentCamera->Update(*ctx_.keyboard, *ctx_.gamePad);
	}

	// フラッシュエフェクト更新
	flashEffect_->Update(deltaTime);

	// レターボックス更新
	letterBox_->Update(deltaTime);
	introLetterBox_->Update(deltaTime);

	// カットイン演出更新
	clearCutIn_->Update(deltaTime);

	// デカールの更新
	enemyManager_->UpdateBlastWarnings();
	decalManager_->SetCamera(ctx_.currentCamera);
	decalManager_->Update(deltaTime);

#ifdef USE_IMGUI
	if (ctx_.engineContext->editorVisible) {
		ImGui::Begin("Camera");
		ImGui::DragFloat("angle", &cameraAngle_, 0.01f);
		ImGui::DragFloat("speed", &tiltSpeed_, 0.01f);
		ImGui::End();
	}
#endif

	// 枠が点灯するフレームで警告音を一度鳴らす。
	const float health = player_->GetCurrentHP();
	const bool wasBorderVisible = isLowHealthBorderVisible_;
	isLowHealthBorderVisible_ = false;
	if (commonData_->postEffectSettings.lowHealthWarningEnabled && !player_->IsDead() && health <= kLowHealthThreshold) {
		const float period = health <= kCriticalHealthThreshold ? kCriticalHealthBlinkPeriod : kLowHealthBlinkPeriod;
		lowHealthBlinkPhase_ = std::fmod(lowHealthBlinkPhase_ + deltaTime / period, 1.0f);
		isLowHealthBorderVisible_ = lowHealthBlinkPhase_ < 0.5f;
		if (isLowHealthBorderVisible_ && !wasBorderVisible) {
			AudioManager::Get().PlaySE(GameAudio::SE::LowHealth, 0.3f);
		}
	} else {
		lowHealthBlinkPhase_ = 0.0f;
	}
}

void GamePlayScene::Draw() {
	const auto& effects = commonData_->postEffectSettings;
	const auto& palette = effects.visualColors.Palette();

	// 不透明オブジェクトの描画準備
	ctx_.engineContext->object3dCommon->DrawSettingCommon(ctx_.engineContext->textureManager);

	// ステージオブジェクトの描画
	stage_->Draw(ctx_.currentCamera);

	// 敵の描画処理
	enemyManager_->Draw(palette);

	// デカール描画
	decalManager_->SetGroupTint("Blood.png", kPlayerBloodLayer, GetVisualColor(palette, VisualColor::PlayerBlood));
	decalManager_->SetGroupTint("Blood.png", kEnemyBloodLayer, GetVisualColor(palette, VisualColor::EnemyBlood));
	decalManager_->Draw();

	// 敵の弾と爆弾の描画処理
	enemyWeaponManager_->Draw();

	// プレイヤーの描画処理
	player_->Draw(GetVisualColor(palette, VisualColor::Player));

	stage_->DrawItemHighlights(*ctx_.currentCamera, *player_);

	// パーティクルの描画
	for (auto& particle : enemyDeathEffect_) {
		particle->Draw();
	}

	for (auto& particle : glassBreakEffect_) {
		particle->Draw();
	}

	for (auto& particle : soapBreakEffect_) {
		particle->Draw();
	}

	if (effects.bloomEnabled) {
		player_->DrawHealthBloom(palette);
	}

	// フラッシュエフェクト描画
	if (killTintTime_ > 0 && commonData_->postEffectSettings.glitchEnabled) {
		killTint_.Draw();
	}
	flashEffect_->Draw();

	// レターボックス描画
	letterBox_->Draw();
	introLetterBox_->Draw();

	// カットイン演出描画
	clearCutIn_->Draw();

	// 半透明オブジェクトの描画準備
	ctx_.engineContext->object3dCommon->DrawSettingTransparent(ctx_.engineContext->textureManager);

	// 敵の視界
	enemyManager_->DrawVision(palette);

	// ガラスの描画
	stage_->DrawTransparent();

	// 画面の手前に低HPの警告枠を描画
	const bool showLowHealthBorder = effects.steadyLowHealthWarning ? !player_->IsDead() && player_->GetCurrentHP() <= kLowHealthThreshold : isLowHealthBorderVisible_;
	if (effects.lowHealthWarningEnabled && showLowHealthBorder) {
		const auto& warningColor = GetVisualColor(palette, VisualColor::LowHealthFrame);
		for (auto& edge : lowHealthBorder_) {
			edge.SetColor(warningColor);
			edge.Draw();
		}
	}

	if (effects.numericHealthDisplay) {
		const float hp = std::max(0.0f, player_->GetCurrentHP());
		numericHealthText_.SetText(std::format(L"HP {:g} / {:g}", hp, player_->GetMaxHP()));
		const Vector2 textSize = numericHealthText_.GetTextSize();
		numericHealthBackground_.SetSize({textSize.x + 32.0f, textSize.y + 24.0f});
		numericHealthBackground_.Update();
		numericHealthText_.Update();
		numericHealthBackground_.Draw();
		numericHealthText_.Draw();
	}
}

void GamePlayScene::Finalize() {
	EndAttempt("abandon");

	// 同じステージを再利用するときに前回のパーティクルを持ち越さない
	enemyDeathEffect_.clear();
	glassBreakEffect_.clear();
	soapBreakEffect_.clear();

	// シーン終了時にエフェクトをデフォルトに戻す
	if (postEffectController_) {
		postEffectController_->Finalize();
	}

	// BGM停止
	TinyEngine::AudioManager::Get().StopBGM();
}

void GamePlayScene::OnEnemyDeath(Enemy& enemy) {
	++commonData_->killCount;
	GenerateEnemyDeathEffect(&enemy);

	if (enemy.HitWall()) {
		EffectLibrary::Get().Spawn(ctx_.engineContext, "WallImpact", enemy.GetPos(), enemyDeathEffect_);
	}

	if (killTintTime_ <= 0.0f) {
		hitStop_ = 0.052f;
		killTintTime_ = 0.15f;
	}

	if (auto* rumble = player_->GetRumbleManager()) {
		rumble->TriggerEnemyDeath();
	}

	const float radius = enemy.GetDeathBlastRadius();
	const Vector3 towardEnemy = enemy.GetPos() - player_->GetPosition();
	if (enemy.GetEnemyType() == EnemyType::Bomber && radius > 0.0f && BlastArea{enemy.GetPos(), radius}.Contains(player_->GetPosition())) {
		if (player_->BlocksWithShield(towardEnemy)) {
			const auto facing = player_->GetDirection();
			player_->PlayGuardRipple(player_->GetPosition() + Vector3{facing.x, 1.6f, facing.y});
			return;
		}

		player_->Damage(player_->GetMaxHP());
		TriggerPlayerHitEffect();

		if (!ctx_.currentCamera->GetIsShake()) {
			ctx_.currentCamera->StartShake(0.5f, 0.5f);
		}
	} else if (!ctx_.currentCamera->GetIsShake()) {
		ctx_.currentCamera->StartSeesawShake(0.16f, 1.5f, 5.0f, {1.0f, 0.0f, 1.0f}, EaseType::EASEOUTEXPO);
	}
}

void GamePlayScene::OnGlassBreak(Glass& glass, const Vector3& hitDirection) {
	const Transform& transform = glass.GetTransform();
	const Vector3& position = transform.translate;
	const Vector3& scale = transform.scale;
	stage_->GetGlassShardScatter()->Spawn(position, {scale.x, 0.0f, scale.z}, hitDirection);
	GenerateGlassBreakEffect({position.x, 1.0f, position.z}, {scale.x, 1.0f, scale.z});
}

void GamePlayScene::TriggerPlayerHitEffect() { postEffectController_->GetGlitchTimer() = 0.5f; }

void GamePlayScene::GenerateEnemyDeathEffect(Enemy* enemy) {
	if (enemy->GetDeathBlastRadius() <= 0.0f) {
		EffectGenerator::CreateEnemyDeathEffect(ctx_.engineContext, enemy->GetPos(), enemyDeathEffect_);
	}

	enemy->PlayDeathEffect(enemyDeathEffect_);
}

void GamePlayScene::UpdateCameraIntro(float deltaTime) {
	switch (introPhase_) {
	case CameraAnimState::WaitingForFade: {
		// フェードマネージャーのタイマーがフェード完了時間を超えたら演出開始
		if (ctx_.fadeManager->GetFadeTimer() >= ctx_.fadeManager->GetFadeDuration()) {
			introPivotAnim_.anim.Start(introStartPivot_, introGoalPivot_, introMoveDuration_, EaseType::EASEINOUTSINE);
			introHoldTimer_.Initialize(introHoldDuration_);
			introPhase_ = CameraAnimState::ToGoal;

			// 演出開始と同時にレターボックスを出す
			introLetterBox_->Trigger();
		} else {
			// フェード中はカメラの位置を開始地点で固定しておく
			ctx_.currentCamera->SetPivot(introStartPivot_);
			ctx_.currentCamera->UpdateViewMatrix();
		}
		break;
	}
	case CameraAnimState::ToGoal: {
		// ゴール地点へ移動
		bool playing = introPivotAnim_.anim.Update(deltaTime, introPivotAnim_.temp);
		ctx_.currentCamera->SetPivot(introPivotAnim_.temp);
		ctx_.currentCamera->UpdateViewMatrix();

		if (!playing) {
			introHoldTimer_.Initialize(introHoldDuration_);
			introPhase_ = CameraAnimState::Waiting;
		}
		break;
	}
	case CameraAnimState::Waiting: {
		// ゴール地点で少し待機
		introHoldTimer_.Update(deltaTime);
		if (introHoldTimer_.IsEnd()) {
			introPivotAnim_.anim.Start(introGoalPivot_, introStartPivot_, introMoveBackDuration_, EaseType::EASEINOUTCUBIC);
			introPhase_ = CameraAnimState::ToStart;
		}
		break;
	}
	case CameraAnimState::ToStart: {
		// 開始地点へ戻る
		bool playing = introPivotAnim_.anim.Update(deltaTime, introPivotAnim_.temp);
		ctx_.currentCamera->SetPivot(introPivotAnim_.temp);
		ctx_.currentCamera->UpdateViewMatrix();

		if (!playing) {
			introPhase_ = CameraAnimState::End;
		}
		break;
	}
	case CameraAnimState::End:
	default:
		// 演出終了
		isIntroPlaying_ = false;
		introLetterBox_->Hide();
		InitializeGameSceneCamera();
		break;
	}
}

void GamePlayScene::InitializeGameSceneCamera() {
	Vector3 playerPos = player_->GetPosition();
	Vector3 playerRot = player_->GetRotation();
	ctx_.currentCamera->InitializeFollow(playerPos, playerRot, offsetDistance_, cameraPosY_, cameraAngle_);
}

void GamePlayScene::GenerateGlassBreakEffect(const Vector3& pos, const Vector3& extent) {
	EffectGenerator::CreateGlassBreakEffect(ctx_.engineContext, pos, extent, glassBreakEffect_);

	// SE再生
	TinyEngine::AudioManager::Get().PlaySE(GameAudio::SE::GlassBreak, 0.4f);
}

void GamePlayScene::GenerateSoapBreakEffect(const Vector3& pos) { EffectGenerator::CreateSoapBreakEffect(ctx_.engineContext, {pos.x, pos.y + 0.5f, pos.z}, soapBreakEffect_); }

IGameObject* GamePlayScene::SpawnObject(const SpawnRequest& request) {
	switch (request.type) {
	case SpawnType::Wall:
		return stage_->GetWallManager()->AddObject(request.position);
	case SpawnType::Decoration:
		return stage_->GetDecorationManager()->AddObject(request.position);
	case SpawnType::Barricade:
		return stage_->GetBarricadeManager()->AddObject(request.position);
	case SpawnType::Door:
		return stage_->GetDoorManager()->AddObject(request.position);
	case SpawnType::Glass:
		return stage_->GetGlassManager()->AddObject(request.position);
	case SpawnType::Cage:
		return stage_->GetCageManager()->AddObject(request.position);
	case SpawnType::TreasureChest:
		return stage_->GetTreasureChestManager()->AddObject(request.position);
	case SpawnType::Molotov:
		return stage_->GetMolotovManager()->AddObject(request.position);
	case SpawnType::Soap:
		return stage_->GetSoapManager()->AddObject(request.position);
	case SpawnType::Enemy:
		return enemyManager_->AddEnemy(request.position);
	}
	return nullptr;
}
