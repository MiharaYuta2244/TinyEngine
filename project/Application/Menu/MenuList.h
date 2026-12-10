#pragma once
#include "AnimationBundle.h"
#include "DirectInput.h"
#include "Effect/DecideEffect.h"
#include "TextSprite.h"
#include "MenuLayout.h"
#include "MenuInputRepeat.h"
#include <Sprite.h>
#include <functional>
#include <array>
#include <optional>
#include <string>

struct MenuItem {
	std::wstring label;
	std::function<void()> onSelect;
	std::unique_ptr<TinyEngine::TextSprite> text;
	bool* toggleValue = nullptr;
	std::unique_ptr<TinyEngine::Sprite> panel, edge, track, background, fill;
	std::unique_ptr<TinyEngine::TextSprite> valueText, offText;
	std::function<float()> sliderValue;
	std::function<void(float)> setSliderValue;
	int sliderSteps = 100;
	float wiggleTimer = 999.0f;
	bool keepActive = false;
	std::function<std::wstring()> dynamicLabel;
	std::function<void(int)> onAdjust;

	// 行の左端と中央の高さを基準に、クリックで増減する方向を返す
	std::function<int(Vector2)> pointerAdjustment;
};

/// <summary>
/// メニュー用UIクラス
/// </summary>
class MenuList {
public:
	// 初期化
	void Initialize(EngineContext* ctx, TinyEngine::Font& font, DecideEffect& decideEffect);

	// メニューの追加
	void AddItem(const std::wstring& label, std::function<void()> onSelect, bool keepActive = false);
	void SetDynamicLabel(std::function<std::wstring()> label) { items_.back().dynamicLabel = std::move(label); }
	void SetAdjustment(std::function<void(int)> adjust) { items_.back().onAdjust = std::move(adjust); }
	void SetPointerAdjustment(std::function<int(Vector2)> adjust) { items_.back().pointerAdjustment = std::move(adjust); }

	// ON/OFFを切り替えるトグル項目
	void AddToggleItem(const std::wstring& label, bool* target);
	void AddSliderItem(const std::wstring& label, std::function<float()> value, std::function<void(float)> changed, int steps = 100);

	// JSONの識別名と紐付け、編集値を描画と入力判定の両方に反映する
	void BindLayout(const std::string& key, const MenuLayoutParameters* customDefaults = nullptr);

	// 保存対象外のレイアウトを参照する。レイアウトは呼び出し側で保持する
	void SetLayout(MenuLayoutParameters& layout);
	void SetTitleStyle() { titleStyle_ = true; }

	// 更新処理
	bool Update(DirectInput* input, GamePad* gamePad, float deltaTime, const Vector2* projectedPointer = nullptr);

	// 描画処理
	void Draw();
	int SelectedIndex() const { return currentIndex_; }
	void SetSelectedIndex(int index);
	std::optional<Vector2> GetVisibleRowCenter(int index) const;

	// メニューの開始座標を変更する
	void SetStartPos(const Vector2& pos) { startPos_ = pos; }

	// メニュー項目間の縦の間隔を変更する
	void SetOffsetY(float offset) { offsetY_ = offset; }

	// 決定ロック状態をリセットする
	void ResetState(bool resetSelection = false);

	// 同時に表示する項目数(0ならスクロールなし・全表示)
	void SetVisibleCount(int count) { maxVisibleCount_ = count; }

private:
	void ApplyLayout();
	void CreateControl(MenuItem& item);
	void CreateRowVisuals(MenuItem& item);
	void DrawRowBackground(MenuItem& item, int index);
	void DrawControl(MenuItem& item, int index);
	bool HasRowPanel(const MenuItem& item) const;
	int FindHoveredRow(const Vector2& mouse) const;
	Vector2 GetRowPosition(int index) const;

	// スクロール更新
	void UpdateScroll(float deltaTime);

	// スクロールバーの更新
	void UpdateScrollBar();

	// スクロールバーを表示するか
	bool HasScrollBar() const { return maxVisibleCount_ > 0 && static_cast<int>(items_.size()) > maxVisibleCount_; }

	// 項目iのY座標
	float GetRowY(int index) const { return startPos_.y + offsetY_ * (static_cast<float>(index) - scrollOffset_); }

	// 項目iが表示範囲内か
	bool IsRowVisible(int index) const;

private:
	EngineContext* ctx_ = nullptr;
	std::string layoutKey_;
	MenuLayoutParameters* layout_ = nullptr;
	Vector2 controlSize_ = {180.0f, 32.0f};
	Vector2 selectorOffset_ = {0.0f, 30.0f};
	int draggingSlider_ = -1;
	Vector2 previousPointerPosition_{};
	bool pointerWasAvailable_ = false;
	bool titleStyle_ = false;

	// フォント
	TinyEngine::Font* font_ = nullptr;

	// メニューのリスト
	std::vector<MenuItem> items_;

	// 現在のインデックス
	int currentIndex_ = 0;

	// メニュー
	Vector2 startPos_ = {520.0f, 400.0f};            // 座標
	float offsetY_ = 90.0f;                          // オフセット
	Vector4 normalColor_ = {1.0f, 1.0f, 1.0f, 1.0f}; // 非セレクト時の色
	Vector4 selectColor_ = {1.0f, 0.7f, 0.1f, 1.0f}; // セレクト時の色

	// 決定ボタン入力時のエフェクト
	DecideEffect* decideEffect_ = nullptr;

	// 項目移動と音量調整は、独立した長押しタイマーで処理する。
	MenuInputRepeat navigationRepeat_, adjustmentRepeat_;
	int verticalStickDirection_ = 0, horizontalStickDirection_ = 0;

	// 選択中の背後に表示する矩形スプライト
	std::unique_ptr<TinyEngine::Sprite> selectorBg_;

	// 決定アニメーション再生中かどうかのフラグ
	bool isDecided_ = false;

	// 背景サイズ
	Vector2 selectorBgSize_ = {2000, 60};
	static constexpr float kSelectorBgAnimationDuration = 0.18f;
	static constexpr float kSelectorBgMinHeightScale = 0.2f;
	float selectorBgAnimationTime_ = kSelectorBgAnimationDuration;

	// ON/OFFボタンと音量バーの横位置
	float checkIconOffsetX_ = 400.0f;

	// 前フレームの選択インデックス(選択変更の検知用)
	int prevIndex_ = -1;

	// 選択時の揺れ演出パラメータ
	float wiggleDuration_ = 0.3f; // 揺れる時間
	float wiggleAngle_ = 0.25f;   // 最大角度
	float wiggleCycles_ = 2.0f;   // 往復回数

	// 文字サイズ調整用
	float textScale_ = 1.0f;

	// スクロール関連
	int maxVisibleCount_ = 0;   // 最大表示数
	int scrollTop_ = 0;         // 先頭に表示する項目(目標値)
	float scrollOffset_ = 0.0f; // 現在のスクロール量(項目単位・補間後)
	float scrollSpeed_ = 24.0f; // スクロール追従速度

	// スクロールバー
	std::unique_ptr<TinyEngine::Sprite> scrollTrack_;      // 背景
	std::unique_ptr<TinyEngine::Sprite> scrollThumb_;      // つまみ
	float scrollBarOffsetX_ = 520.0f;                      // startPos_.xからの横オフセット
	float scrollBarWidth_ = 8.0f;                          // 幅
	float scrollBarMinThumbHeight_ = 24.0f;                // つまみの最小の長さ
	Vector4 scrollTrackColor_ = {1.0f, 1.0f, 1.0f, 0.15f}; // 背景色
	Vector4 scrollThumbColor_ = {1.0f, 0.7f, 0.1f, 1.0f};  // つまみの色
};
