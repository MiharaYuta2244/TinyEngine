#pragma once
#include "EngineContext.h"
#include "Font.h"
#include "UI/ResultUI/Animation/SpriteScaleWipeAnimator.h"
#include "GameTimer.h"
#include "Sprite.h"
#include "TextSprite.h"
#include <memory>
#include <string>

/// <summary>
/// リザルトシーンでのスコア表示クラス
/// </summary>
class ResultScoreDisplay {
public:
	// 初期化
	void Initialize(EngineContext* ctx, bool isClear, float clearTime, int killCount);

	// 更新処理
	void Update(float deltaTime);

	// 描画処理
	void Draw();

private:
	// フォント
	std::unique_ptr<TinyEngine::Font> font_;

	// 表示テキスト
	TinyEngine::Sprite scoreDivider_;
	TinyEngine::TextSprite timeLabel_;
	TinyEngine::TextSprite killCountLabel_;
	std::unique_ptr<TinyEngine::TextSprite> timeText_;      // クリアタイマー
	std::unique_ptr<TinyEngine::TextSprite> killCountText_; // キル数

	// フォント設定
	const std::wstring kFontFamily = L"Dela Gothic One";
	const int kFontPixelHeight = 68;
	const std::wstring kCharSet = L"0123456789:-体クリアタイム撃破数";

	// 表示位置(テキストの左上基準)
	const Vector2 kTimeBasePos = {680.0f, 194.0f};
	const Vector2 kKillCountBasePos = {680.0f, 380.0f};

	// ワイプアニメーション用
	std::unique_ptr<SpriteScaleWipeAnimator> timerWipe_;
	std::unique_ptr<SpriteScaleWipeAnimator> killCountWipe_;

	// 時間差再生用タイマー
	float killCountWipeDelay_ = 0.2f; // タイマー側のワイプから少し遅れて開始する
	bool isKillCountWipeStarted_ = false;

	// ワイプアニメーション開始までのタイマー
	GameTimer wipeAnimStartTimer_;
};
