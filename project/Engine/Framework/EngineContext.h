#pragma once
#include "ModelManager.h"
#include "Object3dCommon.h"
#include "ParticleCommon.h"
#include "PostEffectPipeline.h"
#include "SkyBoxCommon.h"
#include "SpriteCommon.h"
#include "SrvManager.h"
#include "TextureManager.h"
#include "FontCommon.h"

class TimeManager;

/// <summary>
/// エンジンのコンテキストを保持する構造体
/// </summary>
struct EngineContext {
	Object3dCommon* object3dCommon = nullptr;
	SpriteCommon* spriteCommon = nullptr;
	TextureManager* textureManager = nullptr;
	ModelManager* modelManager = nullptr;
	ParticleCommon* particleCommon = nullptr;
	SrvManager* srvManager = nullptr;
	SkyboxCommon* skyboxCommon = nullptr;
	PostEffectPipeline* postEffectPipeline = nullptr;
	FontCommon* fontCommon = nullptr;

	// メニューのマウス座標は、ゲーム画面内の1280×720を基準とする
	Vector2 menuPointerPosition{};
	bool menuPointerAvailable = true;
	bool menuKeyboardAvailable = true;
	bool editorVisible = false;
	bool usingGamePad = false;
	TimeManager* timeManager = nullptr;
};
