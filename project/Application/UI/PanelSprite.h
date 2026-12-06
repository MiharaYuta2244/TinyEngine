#pragma once
#include "Sprite.h"

inline void InitializePanelSprite(TinyEngine::Sprite& sprite, EngineContext* ctx, const Vector2& position, const Vector2& size, const Vector4& color, float depth = 0.0f) {
	sprite.Initialize(ctx, "white.png");
	sprite.SetPosition(position);
	sprite.SetSize(size);
	sprite.SetColor(color);
	sprite.SetZDepth(depth);
	sprite.Update();
}
