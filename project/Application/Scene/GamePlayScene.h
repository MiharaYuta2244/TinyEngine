#pragma once
#include "BaseScene.h"
#include "Cinematic/CameraDeathZoomController.h"
#include "Cinematic/GamePlayPostEffectController.h"
#include "Collision/CollisionManager.h"
#include "DecalManager.h"
#include "Editor/SceneEditor.h"
#include "Font.h"
#include "UI/ControlUI/ControlUI.h"
#include "Effect/FlashEffect.h"
#include "Effect/LetterBox.h"
#include "GameObjects/Enemy/EnemyManager.h"
#include "GameObjects/Player/Player.h"
#include "GameObjects/StageObjects/Stage.h"
#include "GameObjects/Enemy/Weapon/EnemyWeaponManager.h"
#include "Particle.h"
#include "Sprite.h"
#include "TextSprite.h"
#include "Effect/StageClearCutIn.h"
#include <array>
#include <memory>

// ゲーム開始時カメラ演出用
enum class CameraAnimState {
	WaitingForFade, // フェードイン完了待ち
	ToGoal,         // ゴール地点へ移動
	Waiting,        // ゴール地点で待機
	ToStart,        // 開始地点へ移動
	End             // 終了
};

/// <summary>
/// ゲームシーン
/// </summary>
class GamePlayScene : public BaseScene {
public:
	GamePlayScene(int stageNo, const std::string& stagePath) : stageNo_(stageNo), stagePath_(stagePath) {}

	void Initialize(const SceneContext& ctx) override;

	void Update() override;

	void Draw() override;

	void Finalize() override;

private:
	// 敵死亡時パーティクル生成
	void GenerateEnemyDeathEffect(Enemy* enemy);
	void OnEnemyDeath(Enemy& enemy);
	void OnGlassBreak(Glass& glass, const Vector3& hitDirection);
	void TriggerPlayerHitEffect();

	// ゴール確認用カメラ演出の更新
	void UpdateCameraIntro(float deltaTime);

	// ゲームシーン用カメラ初期化関数
	void InitializeGameSceneCamera();

	// ガラス破壊エフェクトの生成
	void GenerateGlassBreakEffect(const Vector3& pos, const Vector3& extent);

	// 石鹸の箱破壊時のエフェクトの生成
	void GenerateSoapBreakEffect(const Vector3& pos);

	// エディターからの生成リクエストを処理
	IGameObject* SpawnObject(const SpawnRequest& request);

private:
	// プレイヤー
	std::unique_ptr<Player> player_;

	// 敵
	std::unique_ptr<EnemyManager> enemyManager_;

	// 敵の弾と爆弾
	std::unique_ptr<EnemyWeaponManager> enemyWeaponManager_;

	// 死亡パーティクルリスト
	std::list<std::unique_ptr<TinyEngine::Particle>> enemyDeathEffect_;

	// フラッシュエフェクト
	std::unique_ptr<FlashEffect> flashEffect_;
	TinyEngine::Sprite killTint_;
	float killTintTime_ = 0.0f;
	float hitStop_ = 0.0f;

	// 低HP時の警告枠
	std::array<TinyEngine::Sprite, 4> lowHealthBorder_;
	float lowHealthBlinkPhase_ = 0.0f;
	bool isLowHealthBorderVisible_ = false;
	TinyEngine::Sprite numericHealthBackground_;
	TinyEngine::Font numericHealthFont_;
	TinyEngine::TextSprite numericHealthText_;

	// レターボックス
	std::unique_ptr<LetterBox> letterBox_;

	// ステージクリア時のカットイン
	std::unique_ptr<StageClearCutIn> clearCutIn_;

	// 血痕管理インスタンス
	std::unique_ptr<TinyEngine::DecalManager> decalManager_;

	// プレイヤー死亡時カメラ演出用インスタンス
	std::unique_ptr<CameraDeathZoomController> cameraZoomController_;

	// シーンエディター
	std::unique_ptr<SceneEditor> sceneEditor_;

	// ステージオブジェクト管理インスタンス
	std::unique_ptr<Stage> stage_;

	// 当たり判定管理インスタンス
	std::unique_ptr<CollisionManager> collisionManager_;

	// ポストエフェクト管理クラス
	std::unique_ptr<GamePlayPostEffectController> postEffectController_;

	// カメラ関連
	std::unique_ptr<Camera> mainCamera_;  // メインカメラ
	bool isDebugCameraActive_ = false;    // カメラの切り替えフラグ

	// シーン遷移の要求を1回だけ通るようにするためのフラグ
	bool isTransitionRequested_ = false;

	// 操作方法UI
	std::unique_ptr<ControlUI> controlUI_;

	// カメラ関連
	float cameraAngle_ = 6.0f;    // カメラの傾き
	float tiltSpeed_ = 5.0f;      // 傾くスピード
	float cameraPosY_ = 0.0f;     // カメラのY座標
	float offsetDistance_ = 0.0f; // プレイヤーの向きに応じたカメラのオフセット量
	float shakePower_ = 2.0f;     // カメラのシェイク量

	// ステージのパス
	std::string stagePath_;

	// ステージ番号
	int stageNo_;

	// 同じシーンを再利用するため、挑戦番号だけを次回に引き継ぐ。
	int attemptNumber_ = 0;
	int hits_ = 0;
	int heals_ = 0;
	float nextSampleTime_ = 0;
	bool attemptActive_ = false;
	void LogAttempt(const char* event, const std::string& details = {}) const;
	void EndAttempt(const char* result);

	// 演出再生中かどうか
	bool isIntroPlaying_ = true;

	// 演出の段階
	CameraAnimState introPhase_ = CameraAnimState::ToGoal;

	// カメラのpivotを補間するアニメーション
	AnimationBundle<Vector3> introPivotAnim_;

	// 開始地点・ゴール地点それぞれのカメラ注視点
	Vector3 introStartPivot_{};
	Vector3 introGoalPivot_{};

	// 移動にかける時間
	float introMoveDuration_ = 3.0f;     // 行き
	float introMoveBackDuration_ = 2.0f; // 帰り

	// ゴール地点での待機時間
	float introHoldDuration_ = 1.0f;

	// ゴール地点待機用タイマー
	GameTimer introHoldTimer_;

	// 演出中のカメラの高さ
	float cameraPosYAnim_ = 120.0f;

	// ガラス破壊エフェクト
	std::list<std::unique_ptr<TinyEngine::Particle>> glassBreakEffect_;

	// ステージ開始演出用レターボックス
	std::unique_ptr<LetterBox> introLetterBox_;

	// 石鹸の箱破壊時のエフェクト
	std::list<std::unique_ptr<TinyEngine::Particle>> soapBreakEffect_;

	// ライト
	DirectionalLight dirLight_;
};
