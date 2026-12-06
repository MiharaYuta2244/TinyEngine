#pragma once
#include "Vector4.h"
#include <array>

enum class VisualColor { Player, LowHealthFrame, FullHealthGlow, MediumHealthGlow, LowHealthGlow, NormalVision, AlertVision, HeldVision, PlayerBlood, EnemyBlood, Count };
enum class VisualPreset { Standard, BlueYellow, HighContrast, Custom, Count };

inline constexpr int kPlayerBloodLayer = 1;
inline constexpr int kEnemyBloodLayer = 0;

using VisualPalette = std::array<Vector4, static_cast<std::size_t>(VisualColor::Count)>;

inline constexpr VisualPalette kStandardPalette = {{
	{1.0f, 0.1568f, 0.0f, 1.0f}, {1.0f, 0.0f, 0.0f, 1.0f},
	{0.03f, 1.0f, 0.03f, 1.0f}, {1.0f, 0.85f, 0.01f, 1.0f}, {1.0f, 0.01f, 0.01f, 1.0f},
	{0.0f, 1.0f, 0.0f, 0.3f}, {1.0f, 0.0f, 0.0f, 0.3f}, {1.0f, 0.5f, 0.0f, 0.3f},
	{1.0f, 0.1568f, 0.0f, 1.0f}, {0.5f, 0.0f, 0.0f, 1.0f},
}};

inline constexpr VisualPalette kBlueYellowPalette = {{
	{1.0f, 0.1568f, 0.0f, 1.0f}, {1.0f, 0.25f, 0.72f, 1.0f},
	{0.10f, 0.78f, 1.0f, 1.0f}, {1.0f, 0.82f, 0.15f, 1.0f}, {1.0f, 0.25f, 0.72f, 1.0f},
	{0.10f, 0.75f, 1.0f, 0.48f}, {1.0f, 0.72f, 0.05f, 0.66f}, {0.72f, 0.36f, 1.0f, 0.58f},
	{0.10f, 0.65f, 1.0f, 1.0f}, {1.0f, 0.63f, 0.08f, 1.0f},
}};

inline constexpr VisualPalette kHighContrastPalette = {{
	{0.95f, 1.0f, 1.0f, 1.0f}, {1.0f, 0.92f, 0.22f, 1.0f},
	{0.22f, 0.88f, 1.0f, 1.0f}, {1.0f, 0.92f, 0.22f, 1.0f}, {1.0f, 0.42f, 0.82f, 1.0f},
	{0.18f, 0.42f, 1.0f, 0.68f}, {1.0f, 0.96f, 0.28f, 0.80f}, {1.0f, 0.52f, 0.85f, 0.68f},
	{0.86f, 0.96f, 1.0f, 1.0f}, {1.0f, 0.24f, 0.64f, 1.0f},
}};

inline const Vector4& GetVisualColor(const VisualPalette& palette, VisualColor color) {
	return palette[static_cast<std::size_t>(color)];
}

inline bool HasCustomVisionColor(const VisualPalette& palette, VisualColor role) {
	const auto& color = GetVisualColor(palette, role);
	const auto& standard = GetVisualColor(kStandardPalette, role);
	return color.x != standard.x || color.y != standard.y || color.z != standard.z;
}

struct VisualColorSettings {
	VisualPreset preset = VisualPreset::Standard;
	VisualPalette custom = kStandardPalette;

	const VisualPalette& Palette() const {
		switch (preset) {
		case VisualPreset::BlueYellow: return kBlueYellowPalette;
		case VisualPreset::HighContrast: return kHighContrastPalette;
		case VisualPreset::Custom: return custom;
		default: return kStandardPalette;
		}
	}

	// 選んでいるプリセットから編集を始め、その変更をカスタムとして保持する。
	Vector4& Edit(VisualColor color) {
		if (preset != VisualPreset::Custom) {
			custom = Palette();
			preset = VisualPreset::Custom;
		}
		return custom[static_cast<std::size_t>(color)];
	}
};
