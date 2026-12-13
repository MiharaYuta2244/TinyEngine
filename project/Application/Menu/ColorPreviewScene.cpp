#include "ColorPreviewScene.h"
#include "AnimationLibrary.h"
#include "GameObjects/StageObjects/Door/Door.h"
#include "GameObjects/StageObjects/Glass/Glass.h"
#include "ParticleTypes.h"
#include "WinApp.h"
#include <numbers>

namespace {
constexpr Vector3 kPreviewEnemyPosition{34.0f, 0.0f, 9.0f};

void DrawSprite(TinyEngine::Sprite& sprite, Vector2 position, Vector2 size, Vector4 color) {
	sprite.SetPosition(position);
	sprite.SetSize(size);
	sprite.SetColor(color);
	sprite.Update();
	sprite.Draw();
}
} // namespace

void ColorPreviewScene::Initialize(EngineContext& ctx) {
	auto* common = ctx.object3dCommon;
	auto* previousCamera = common->GetDefaultCamera();
	camera_.SetTranslation({28.0f, 37.0f, -10.0f});
	camera_.SetRotate({1.19f, 0.0f, 0.0f});
	common->SetDefaultCamera(&camera_);
	ground_.Initialize(&ctx);

	wall_.Initialize(
	    &ctx, {
	              {22.0f, 1.0f, 0.7f},
                  {},
                  {28.0f, 0.0f, 21.0f}
    });

	player_.Initialize(&ctx, "GorillaIdle.gltf");
	player_.SetTransform({
	    {3.0f,  3.0f,  3.0f},
        {0.0f,  1.57f, 0.0f},
        {21.0f, 0.0f,  4.0f}
    });
	player_.SetIsSkinning(true);
	player_.GetObject3d()->PlayAnimation(AnimationLibrary::Get("GorillaIdle.gltf"));

	enemy_.Initialize(&ctx, "EnemyNormal.gltf");
	enemy_.SetTransform({
	    {0.4f,  0.4f,   0.4f},
        {0.0f,  -1.57f, 0.0f},
        {34.0f, 0.0f,   9.0f}
    });
	enemy_.SetIsSkinning(true);
	enemy_.GetObject3d()->PlayAnimation(AnimationLibrary::Get("HumanIdle.gltf"));

	cone_.Initialize(&ctx, 13.0f, 62.0f);
	cone_.SetTransform({
	    {1.0f,  1.0f,   1.0f},
        {0.0f,  -1.57f, 0.0f},
        {34.0f, 0.005f, 9.0f}
    });

	common->SetDefaultCamera(previousCamera);
	chargeParticles_.Initialize(&ctx, kPreviewEnemyPosition, "SolarGlow.png", nullptr, nullptr, TinyEngine::ParticleMeshType::Square);
	chargeCylinder_.Initialize(&ctx, kPreviewEnemyPosition, "gradationLine.png", nullptr, nullptr, TinyEngine::ParticleMeshType::Cylinder);
	chargeParticles_.SetCamera(&camera_);
	chargeCylinder_.SetCamera(&camera_);
	constexpr Vector4 chargeColor{1.0f, 0.2f, 0.2f, 1.0f};
	constexpr float flatAngle = std::numbers::pi_v<float> / 2.0f;
	const std::array<TinyEngine::Particle::RenderInstance, 3> sparks = {{
	    {{{0.35f, 0.35f, 0.35f}, {flatAngle, 0, 0}, {33.1f, 1.0f, 10.2f}}, chargeColor},
	    {{{0.30f, 0.30f, 0.30f}, {flatAngle, 0, 0}, {35.2f, 1.0f, 9.1f}}, chargeColor},
	    {{{0.25f, 0.25f, 0.25f}, {flatAngle, 0, 0}, {34.0f, 1.0f, 7.8f}}, chargeColor},
	}};
	const std::array<TinyEngine::Particle::RenderInstance, 1> cylinder = {{
	    {{{2.4f, 2.0f, 2.4f}, {}, kPreviewEnemyPosition}, chargeColor},
	}};
	chargeParticles_.SetRenderInstances(sparks);
	chargeCylinder_.SetRenderInstances(cylinder);

	blood_.Initialize(&ctx);
	blood_.SetCamera(&camera_);
	constexpr Vector3 flat{std::numbers::pi_v<float> / 2.0f, 0.0f, 0.0f};
	blood_.AddDecal("Blood.png", {21.0f, -0.46f, 0.0f}, flat, {2.65f, 2.65f, 1.0f}, {1, 1, 1, 1}, 0.0f, 0.0f, kPlayerBloodLayer);
	blood_.AddDecal("Blood.png", {35.0f, -0.46f, 4.0f}, flat, {2.65f, 2.65f, 1.0f}, {1, 1, 1, 1}, 0.0f, 0.0f, kEnemyBloodLayer);

	for (auto& edge : frame_) {
		edge.Initialize(&ctx, "white.png");
	}

	auto* dx = common->GetDxCommon();
	target_.Initialize(dx, ctx.srvManager, WinApp::kClientWidth, WinApp::kClientHeight);
	bloom_.Inititlize(dx, ctx.srvManager, ctx.textureManager, &target_);
}

void ColorPreviewScene::Draw(EngineContext& ctx, const VisualPalette& palette, VisualColor editedColor) {
	auto* common = ctx.object3dCommon;
	auto* dx = common->GetDxCommon();
	ground_.Update();
	wall_.Update(0.0f);
	player_.SetColor(GetVisualColor(palette, VisualColor::Player));
	player_.Update();
	enemy_.Update();
	auto* previousCamera = common->GetDefaultCamera();
	common->SetDefaultCamera(&camera_);
	const auto vision = editedColor == VisualColor::NormalVision || editedColor == VisualColor::HeldVision ? editedColor : VisualColor::AlertVision;
	const bool showCharge = editedColor == VisualColor::AlertVision || editedColor == VisualColor::HeldVision;
	const auto& visionColor = GetVisualColor(palette, vision);
	const bool useTint = HasCustomVisionColor(palette, vision);
	cone_.SetColor(visionColor, useTint);
	cone_.SetChargeProgress(showCharge ? 0.55f : 0.0f);
	cone_.Update({}, {}, {});
	common->SetDefaultCamera(previousCamera);
	blood_.Update(0.0f);
	blood_.SetGroupTint("Blood.png", kPlayerBloodLayer, GetVisualColor(palette, VisualColor::PlayerBlood));
	blood_.SetGroupTint("Blood.png", kEnemyBloodLayer, GetVisualColor(palette, VisualColor::EnemyBlood));

	ctx.srvManager->PreDraw();
	target_.BeginRender(dx);
	ground_.Draw();
	wall_.Draw();
	blood_.Draw();
	player_.Draw();
	enemy_.Draw();
	const auto glow = editedColor == VisualColor::FullHealthGlow || editedColor == VisualColor::MediumHealthGlow ? editedColor : VisualColor::LowHealthGlow;
	const auto& tint = GetVisualColor(palette, glow);
	bloom_.DrawBloom({tint.x, tint.y, tint.z, 0.2f}, [this]() { player_.GetObject3d()->DrawBloomMask(); });
	cone_.Draw();

	if (showCharge) {
		const Vector4 tint = useTint ? Vector4{visionColor.x, visionColor.y, visionColor.z, 1.0f} : Vector4{1, 1, 1, 1};
		chargeParticles_.SetColor(tint, useTint);
		chargeCylinder_.SetColor(tint, useTint);
		chargeParticles_.Draw();
		chargeCylinder_.Draw();
	}

	constexpr float width = static_cast<float>(WinApp::kClientWidth);
	constexpr float height = static_cast<float>(WinApp::kClientHeight);
	constexpr float border = 8.0f;
	const auto& frameColor = GetVisualColor(palette, VisualColor::LowHealthFrame);
	DrawSprite(frame_[0], {0, 0}, {width, border}, frameColor);
	DrawSprite(frame_[1], {0, height - border}, {width, border}, frameColor);
	DrawSprite(frame_[2], {0, border}, {border, height - border * 2}, frameColor);
	DrawSprite(frame_[3], {width - border, border}, {border, height - border * 2}, frameColor);
	target_.EndRender(dx);
}

uint32_t ColorPreviewScene::GetColorSrv() const { return target_.GetSRVIndexColor(); }
