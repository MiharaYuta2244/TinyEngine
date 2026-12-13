#include "PlayerInput.h"
#include "InputBindings.h"
#include "MathOperator.h"

PlayerInputState PlayerInput::Poll(DirectInput* input, GamePad* gamePad, EngineContext* ctx, const Vector3& playerPos, bool isHolding, bool bufferOnly) {
	PlayerInputState s;

	const bool usingGamePad = ctx && ctx->usingGamePad && gamePad && gamePad->GetState().connected;
	auto* keyboardMouse = usingGamePad ? nullptr : input;
	auto* activeGamePad = usingGamePad ? gamePad : nullptr;
	const auto& bindings = InputBindings::Get();
	s.moveDir.x = static_cast<float>(bindings.Down(GameAction::Right, keyboardMouse, activeGamePad)) - static_cast<float>(bindings.Down(GameAction::Left, keyboardMouse, activeGamePad));
	s.moveDir.y = static_cast<float>(bindings.Down(GameAction::Up, keyboardMouse, activeGamePad)) - static_cast<float>(bindings.Down(GameAction::Down, keyboardMouse, activeGamePad));
	s.grabHeld = bindings.Down(GameAction::Grab, keyboardMouse, activeGamePad);
	s.grabPressed = bindings.Pressed(GameAction::Grab, keyboardMouse, activeGamePad);

	s.attackPressed = bindings.Pressed(GameAction::Attack, keyboardMouse, activeGamePad);
	if (bufferOnly) {
		bufferedAttack_ |= s.attackPressed;
		bufferedGrab_ |= s.grabPressed;
		return {};
	}

	s.attackPressed |= bufferedAttack_;
	s.grabPressed |= bufferedGrab_;
	s.grabHeld |= bufferedGrab_;
	bufferedAttack_ = bufferedGrab_ = false;

	if (bindings.toggleGrab) {
		// 実際の掴み状態から判定し、投げた後や掴めなかった後は次の押下で掴めるようにする
		s.grabHeld = isHolding != s.grabPressed;
		s.grabPressed = !isHolding && s.grabPressed;
	}

	s.grabReleased = previousGrabHeld_ && !s.grabHeld;
	previousGrabHeld_ = s.grabHeld;


	if (usingGamePad) {
		const auto& axes = gamePad->GetState().axes;
		constexpr float threshold = GamePad::kStickInputThreshold;

		// 左スティック入力（デッドゾーンを超えていれば上書き）
		if (std::abs(axes.lx) > threshold || std::abs(axes.ly) > threshold) {
			s.moveDir = {axes.lx, -axes.ly};
		}

		// 右スティック入力
		if (std::abs(axes.rx) > threshold || std::abs(axes.ry) > threshold) {
			s.aimDir = {axes.rx, -axes.ry};
		}
	} else if (ctx && ctx->menuPointerAvailable) {
		s.aimDir = PollMouseAim(ctx, playerPos);
	}

	// 斜め入力のクランプ
	float len = MathUtility::Length(s.moveDir);
	if (len > 1.0f) {
		s.moveDir.x /= len;
		s.moveDir.y /= len;
	}

	return s;
}

Vector2 PlayerInput::PollMouseAim(EngineContext* ctx, const Vector3& playerPos) const {
	Vector2 aimDir = {0};

	// マウスカーソル位置からプレイヤーの向く方向を計算
	if (ctx && ctx->object3dCommon) {
		Camera* camera = ctx->object3dCommon->GetDefaultCamera();
		if (camera) {
			const Vector2 mousePos = ctx->menuPointerPosition;

			// スクリーン座標からNDC座標
			float nx = (2.0f * mousePos.x) / static_cast<float>(WinApp::kClientWidth) - 1.0f;
			float ny = 1.0f - (2.0f * mousePos.y) / static_cast<float>(WinApp::kClientHeight);

			Matrix4x4 viewMat = camera->GetViewMatrix();
			Matrix4x4 projMat = camera->GetProjection();
			Matrix4x4 vpInv = MathUtility::Inverse(MathUtility::Multiply(viewMat, projMat));

			Vector3 nearPos = {nx, ny, 0.0f};
			Vector3 farPos = {nx, ny, 1.0f};
			Vector3 nearWorld = MathUtility::Transform(nearPos, vpInv);
			Vector3 farWorld = MathUtility::Transform(farPos, vpInv);
			Vector3 rayDir = MathUtility::Normalize(farWorld - nearWorld);

			// プレイヤーの足元の高さの平面とレイの交点を求める
			float planeY = playerPos.y;
			if (std::abs(rayDir.y) > 0.0001f) {
				float t = (planeY - nearWorld.y) / rayDir.y;
				if (t > 0.0f) {
					Vector3 hitPos = nearWorld + rayDir * t;
					Vector3 toCursor = hitPos - playerPos;
					toCursor.y = 0.0f;

					if (MathUtility::LengthSquared(toCursor) > 0.0001f) {
						aimDir = {toCursor.x, toCursor.z};
					}
				}
			}
		}
	}

	return aimDir;
}
