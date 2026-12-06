#pragma once
#include "VisualPalette.h"
struct PostEffectSettings {
	bool vignetteEnabled = true;         // ビネット
	bool outlineEnabled = true;          // アウトライン
	bool radialBlurEnabled = true;       // RadialBlur
	bool glitchEnabled = true;           // グリッチ
	bool scanlineEnabled = true;         // 走査線
	bool barrelDistortionEnabled = true; // ブラウン管風
	bool blurEnabled = true;             // Smoothing + Gaussian
	bool deathEffectEnabled = true;      // 死亡エフェクト（階調表現）
	bool lowHealthWarningEnabled = true; // 低HP時の点滅と警告音
	bool bloomEnabled = true;            // プレイヤーのブルーム
	bool disableCameraShake = false;
	bool steadyLowHealthWarning = false;
	bool numericHealthDisplay = false;
	VisualColorSettings visualColors;
};
