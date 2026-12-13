#pragma once
#include "Object3d.h"
#include "Sprite.h"
#include "UI/TitlePalette.h"
#include <array>
#include <deque>
#include <nlohmann/json.hpp>

struct TitleRunStyle {
	float radius = 210.0f;
	Vector4 sky{0.94f, 0.30f, 0.0f, 1};
	Vector4 skyline{0, 0, 0, 1};
	Vector4 roadFar{0.83f, 0.0f, 0.003f, 1};
	Vector4 roadNear{1.0f, 0.72f, 0.015f, 1};
	Vector4 spectrum{1, 0.94f, 0.84f, 1};
	Vector4 logo = TitlePalette::Logo;
	Vector4 outline{1.0f, 0.68f, 0.23f, 1};
	Vector4 smoke{1, 1, 1, 1};
	bool overridePlayer = false;
	Vector4 player{1, 0.1568f, 0, 1};
};

NLOHMANN_DEFINE_TYPE_NON_INTRUSIVE_WITH_DEFAULT(TitleRunStyle, radius, sky, skyline, roadFar, roadNear, spectrum, logo, outline, smoke, overridePlayer, player)

// タイトル専用の横スクロール背景とランナー。各スプライトのGPUバッファは初回だけ確保する
class TitleRun {
public:
	TitleRunStyle style;

	void Initialize(EngineContext* ctx, Camera& camera);
	void Update(float dt, bool reduceMotion, float selection, const Vector4& color, Camera& camera);
	void Draw();

private:
	void Layer(Vector2 center, Vector2 size, Vector4 color, float angle = 0.0f);
	void Spectrum(float dt);

	// 道路とビルを同じ軸で傾け、スクロール中も屋上と路面が平行になるようにする
	void StreetLayer(float x, float y, Vector2 size, Vector4 color);
	void Skyline();
	void Road();
	void Smoke(float dt, Camera& camera);

	static constexpr float kSlope = -0.105f;

	// KnuckleRunの0%と50%で接地する後ろ足だけに煙を出す
	static constexpr std::array<Vector3, 2> kContacts{{
	    {-0.402f, 0, -0.022f}, {0.402f, 0, -0.022f},
	}};

	struct Cloud {
		std::array<TinyEngine::Sprite, 5> puffs;
		Vector2 origin{};
		float age = 1.0f;
	};
	static constexpr float kLifetime = 0.38f;
	EngineContext* ctx_ = nullptr;
	TinyEngine::Object3d player_;
	std::deque<TinyEngine::Sprite> layers_;
	size_t used_ = 0;
	std::array<float, 32> levels_{};
	std::array<Cloud, kContacts.size()> clouds_;
	float time_ = 0;
	float stepDuration_ = 0;
	int lastContact_ = -1;
};
