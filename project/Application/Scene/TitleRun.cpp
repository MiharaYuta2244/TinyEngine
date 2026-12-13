#include "TitleRun.h"
#include "AnimationLibrary.h"
#include "AudioManager.h"
#include "MathUtility.h"
#include <algorithm>
#include <cmath>
#include <numbers>

void TitleRun::Initialize(EngineContext* ctx, Camera& camera) {
	ctx_ = ctx;
	player_.Initialize(ctx, "Title runner");
	player_.SetCamera(&camera);
	player_.SetModel("GorillaRun.gltf");
	player_.SetIsSkinning(true);
	player_.SetEnableFoging(false);
	player_.SetEnvScale(0.0f);
	player_.SetEnableOutline(true);
	player_.SetOutlineThickness(0.012f);
	const auto& run = AnimationLibrary::Get("GorillaRun.gltf");
	player_.PlayAnimation(run);
	stepDuration_ = run.duration / static_cast<float>(kContacts.size());
	lastContact_ = -1;
	time_ = 0.0f;
	levels_.fill(0.0f);

	for (auto& cloud : clouds_) {
		cloud.age = 1.0f;
		for (auto& puff : cloud.puffs) {
			puff.Initialize(ctx, "Dust.png");
			puff.SetAnchorPoint({0.5f, 0.5f});
		}
	}
}

void TitleRun::Update(float dt, bool reduceMotion, float selection, const Vector4& color, Camera& camera) {
	if (!reduceMotion) {
		time_ += dt;
	}

	const float yaw = 3.96f + 0.055f * selection;
	player_.SetTransform({
	    {4.55f, 4.55f,  4.55f},
        {0.0f,  yaw,    0.0f },
        {7.35f, -4.53f, 0.0f }
    });
	player_.SetColor(style.overridePlayer ? style.player : color);
	player_.SetOutlineColor(style.outline);
	player_.Update();
	used_ = 0;
	Layer({640, 360}, {1280, 720}, style.sky);
	Spectrum(dt);
	Skyline();
	Road();
	Smoke(dt, camera);
}

void TitleRun::Draw() {
	for (size_t i = 0; i < used_; ++i) {
		layers_[i].Draw();
	}

	player_.Draw();

	for (auto& cloud : clouds_) {
		if (cloud.age < kLifetime) {
			for (auto& puff : cloud.puffs) {
				puff.Draw();
			}
		}
	}
}

void TitleRun::Layer(Vector2 center, Vector2 size, Vector4 color, float angle) {
	if (used_ == layers_.size()) {
		auto& sprite = layers_.emplace_back();
		sprite.Initialize(ctx_, "white.png");
		sprite.SetAnchorPoint({0.5f, 0.5f});
		sprite.SetZDepth(99.99f); // スプライトの正射影の遠端は100。3Dモデルより奥に置く
	}
	auto& sprite = layers_[used_++];
	sprite.SetPosition(center);
	sprite.SetSize(size);
	sprite.SetRotation(angle);
	sprite.SetColor(color);
	sprite.Update();
}

void TitleRun::Spectrum(float dt) {
	const auto fft = TinyEngine::AudioManager::Get().GetSpectrum();
	constexpr Vector2 center{893, 292};
	const float barWidth = 16.0f * style.radius / 210.0f;

	// 左右対称の32帯域。高域の減衰を補正し、立ち上がりは速く余韻は長くする
	for (size_t i = 0; i < levels_.size(); ++i) {
		const float band = static_cast<float>(i);
		const float energy = std::max(fft[2 * i], fft[2 * i + 1]);
		const float target = std::clamp(std::sqrt(energy * (1.8f + band * 0.55f)), 0.0f, 1.0f);
		auto& level = levels_[i];
		level = std::lerp(level, target, 1.0f - std::exp(-(target > level ? 32.0f : 5.5f) * dt));
		const float length = 16.0f + 64.0f * level;

		for (float side : {-1.0f, 1.0f}) {
			const float angle = side * (band + 0.5f) * std::numbers::pi_v<float> / 32.0f;
			const float radius = style.radius + length * 0.5f;
			Layer({center.x + radius * std::sin(angle), center.y - radius * std::cos(angle)}, {barWidth, length}, style.spectrum, angle);
		}
	}
}

void TitleRun::StreetLayer(float x, float y, Vector2 size, Vector4 color) {
	const float c = std::cos(kSlope);
	const float s = std::sin(kSlope);
	Layer({640 + (x - 640) * c - (y - 425) * s, 425 + (x - 640) * s + (y - 425) * c}, size, color, kSlope);
}

void TitleRun::Skyline() {
	// 同じ黒でも両方の層が見えるように手前は間隔を空けて高いビルを流す
	constexpr std::array<float, 20> heights{85, 120, 96, 175, 65, 90, 140, 105, 72, 125, 170, 90, 60, 114, 145, 82, 115, 74, 155, 96};
	for (size_t i = 0; i < heights.size(); ++i) {
		const float x = std::fmod(80.0f * i + time_ * 72.0f, 1600.0f) - 160.0f;
		const float height = heights[i];
		StreetLayer(x, 426 - height * 0.5f, {81, height}, style.skyline);

		if (i % 3 == 0) {
			StreetLayer(x + 8, 417 - height, {42, 18}, style.skyline);
		}
	}

	for (int i = 0; i < 6; ++i) {
		const float x = std::fmod(270.0f * i + time_ * 185.0f, 1620.0f) - 170.0f;
		const float height = 155.0f + 29.0f * (i % 3);
		StreetLayer(x, 426 - height * 0.5f, {64, height}, style.skyline);
		StreetLayer(x - 6, 416 - height, {38, 20}, style.skyline);
		StreetLayer(x - 14, 398 - height, {4, 22}, style.skyline);
	}
}

void TitleRun::Road() {
	StreetLayer(640, 620, {1420, 390}, style.roadNear);
	StreetLayer(640, 486, {1420, 122}, style.roadFar);
}

void TitleRun::Smoke(float dt, Camera& camera) {
	for (auto& cloud : clouds_) {
		cloud.age += dt;
	}

	const int step = std::min(static_cast<int>(player_.GetAnimationTime() / stepDuration_), static_cast<int>(kContacts.size()) - 1);
	if (step != lastContact_) {
		lastContact_ = step;
		auto contact = kContacts[step];
		auto wvp = MathUtility::Multiply(player_.GetWorldMatrix(), camera.GetViewProjectionMatrix());
		const auto ndc = MathUtility::Transform(contact, wvp);
		clouds_[step].origin = {(1 + ndc.x) * 640, (1 - ndc.y) * 360};
		clouds_[step].age = 0;
	}

	for (auto& cloud : clouds_) {
		if (cloud.age >= kLifetime) {
			continue;
		}

		const float t = cloud.age / kLifetime;
		for (size_t i = 0; i < cloud.puffs.size(); ++i) {
			auto& puff = cloud.puffs[i];
			const float f = static_cast<float>(i);
			const float size = (32 + 87 * t) * (1 - 0.08f * f);
			puff.SetSize({size * 1.32f, size});
			puff.SetRotation(f + t * 1.8f);
			puff.SetPosition({cloud.origin.x + t * (145 + 46 * f), cloud.origin.y - t * (28 + 19 * (i % 3)) - t * t * 35});
			puff.SetColor({style.smoke.x, style.smoke.y, style.smoke.z, 0.76f * (1 - t) * (1 - t)});
			puff.Update();
		}
	}
}
