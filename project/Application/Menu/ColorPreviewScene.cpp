#include "ColorPreviewScene.h"
#include "AnimationLibrary.h"
#include "GameObjects/StageObjects/Door/Door.h"
#include "GameObjects/StageObjects/Glass/Glass.h"
#include "WinApp.h"
#include <numbers>

namespace {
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
	cone_.SetColor(GetVisualColor(palette, vision));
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
