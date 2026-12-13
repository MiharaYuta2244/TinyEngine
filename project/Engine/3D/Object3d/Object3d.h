#pragma once
#include "CameraForGPU.h"
#include "DebugCamera.h"
#include "EngineContext.h"
#include "FogParam.h"
#include "KeyframeAnimation.h"
#include "Material.h"
#include "Model.h"
#include "ModelData.h"
#include "Outline.h"
#include "TimeParam.h"
#include "Transform.h"
#include "TransformationMatrix.h"
#include <ImGuizmo.h>
#include <cstddef>
#include <d3d12.h>
#include <string>
#include <wrl.h>

namespace TinyEngine {
/// <summary>
/// 3Dオブジェクトクラス
/// </summary>
class Object3d {
public:
	~Object3d();

	/// <summary>
	/// 初期化関数
	/// </summary>
	/// <param name="ctx">エンジンコンテキスト</param>
	void Initialize(EngineContext* ctx, const std::string& name = "Object");

	/// <summary>
	/// 更新関数
	/// </summary>
	void Update();

	/// <summary>
	/// 描画関数
	/// </summary>
	void Draw();

	void DrawAfterimages(const Vector3* positions, size_t count);
	void SetHitFlash(float amount);
	void SetWounds(float count, const Vector3& origin, float yaw) {
		material_.woundCount = count;
		material_.woundOriginYaw = {origin.x, origin.y, origin.z, yaw};
	}
	void DrawBloomMask();

	/// <summary>
	/// ギズモの描画
	/// </summary>
	/// <param name="camera">カメラ</param>
	/// <param name="operation">SRTのどれか</param>
	/// <param name="mode">扱う座標系</param>
	void DrawGizmo(const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix, ImGuizmo::OPERATION operation, ImGuizmo::MODE mode);

	/// <summary>
	/// アニメーションをセットして再生を開始する関数
	/// </summary>
	/// <param name="animation">アニメーション</param>
	/// <param name="blendDuration">補間にかける時間</param>
	void PlayAnimation(const Animation& animation, float blendDuration = 0.1f);
	// 同名のボーンに別のモデルのポーズをコピーする
	void CopyJointTransforms(const Skeleton& pose);

	// setter
	void SetModel(const std::string& filePath);
	void SetEnableFoging(const bool enableFoging) { material_.enableFoging = enableFoging; }
	void SetEnableLighting(const bool enableLighting) { material_.enableLighting = enableLighting; }
	void SetEnvScale(float envScale) { material_.envScale = envScale; }
	void SetColor(Vector4 color);
	void SetModel(Model* model);
	void SetScale(const Vector3& scale) { transform_.scale = scale; }
	void SetRotate(const Vector3& rotate) { transform_.rotate = rotate; }
	void SetTranslate(const Vector3& translate) { transform_.translate = translate; }
	void SetTransform(const Transform& transform) { transform_ = transform; }
	void SetWorldMatrix(Matrix4x4 worldMatrix) { worldMatrix_ = worldMatrix; }
	void SetCamera(Camera* camera) { camera_ = camera; }
	void SetOutlineColor(const Vector4& color) { outline_.color = color; }
	void SetOutlineThickness(float thickness) { outline_.thickness = thickness; }
	void SetName(const std::string& name) { name_ = name; }
	void SetTexture(const std::string& filePath);
	void SetEnableNoise(bool isEnable) { material_.enableNoise = isEnable ? 1 : 0; }
	void SetTime(float time) { material_.time = time; }
	void SetIsSkinning(bool isSkinning);
	bool GetIsSkinning() const { return isSkinning_; }
	void SetEnableLaser(bool isEnable) { material_.enableLaser = isEnable ? 1 : 0; }
	void SetLaserGeometry(const Vector3& origin, const Vector3& beam, float radius) {
		material_.laserVector = beam;
		material_.laserOriginRadius = {origin.x, origin.y, origin.z, radius};
	}
	void SetEnableWallPattern(bool isEnable) { material_.enableWallPattern = isEnable ? 1 : 0; }
	void SetEnableOutline(bool isEnable) { enableOutline_ = isEnable; }

	// getter
	const Vector3& GetScale() { return transform_.scale; }
	const Vector3& GetRotate() { return transform_.rotate; }
	const Vector3& GetTranslate() { return transform_.translate; }
	const Vector4& GetColor() { return material_.color; }
	const Transform& GetTransform() { return transform_; }
	const Matrix4x4& GetWorldMatrix() { return worldMatrix_; }
	const Material& GetMaterial() { return material_; }
	uint32_t GetID() const { return id_; }
	const std::string& GetName() const { return name_; }
	const std::string& GetFilepath() const { return currentFilepath_; }
	const Skeleton& GetSkeleton() const { return skeleton_; }
	float GetAnimationTime() const { return animationTimer_; }
	Vector3 GetBonePos(const std::wstring boneName, bool includeModelRoot = false);

private:
	void CreateConstantBuffer();
	void CreateSkinCluster();

	Model* model_ = nullptr;

	// 同じリソース内の各CBVの開始位置を256バイト境界にそろえる
	struct Constants {
		alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) TransformationMatrix transform;
		alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) Material material;
		alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) CameraForGPU camera;
		alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) FogParam fog;
		alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) TimeParam time;
		alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) Outline outline;
	};
	Microsoft::WRL::ComPtr<ID3D12Resource> constantBuffer_;
	std::byte* mappedConstants_ = nullptr;
	Microsoft::WRL::ComPtr<ID3D12Resource> trailBuffer_;

	// データ変更用の変数
	Material material_;
	Matrix4x4 worldMatrix_;
	Outline outline_ = {
	    {0.1f, 0.1f, 0.0f, 1.0f},
        0.005f
    };

	// 3Dオブジェクト自体とカメラの座標変換行列の元となるTransform
	Transform transform_;

	Matrix4x4 worldViewProjectionMatrix_;

	// 描画する数
	static const uint32_t kNumInstance = 10;

	// カメラ
	Camera* camera_ = nullptr;

	// コンテキスト構造体
	EngineContext* ctx_ = nullptr;

	// モデルデータ
	ModelData modelData_;

	// オブジェクト識別用のID
	uint32_t id_;

	// オブジェクト識別用の名前
	std::string name_;

	// オブジェクト個別のテクスチャパスを保持する変数
	std::string textureFilePath_;

	// 全Object3dで共有する次に割り当てるID
	static uint32_t s_nextID_;

	Skeleton skeleton_;           // スケルトンデータ
	Animation animation_;         // 再生中のアニメーションデータ
	float animationTimer_ = 0.0f; // アニメーションの経過時間
	bool isAnimating_ = false;    // 再生中フラグ

	SkinCluster skinCluster_;
	bool isSkinning_ = false;

	// 確保したインデックスを保持する変数
	uint32_t paletteSrvIndex_ = 0;
	uint32_t inputVertexSrvIndex_ = 0;
	uint32_t influenceSrvIndex_ = 0;
	uint32_t outputUavIndex_ = 0;

	// 現在使用しているモデルのパス
	std::string currentFilepath_;

	// アウトラインの有効フラグ
	bool enableOutline_ = false;

	// アニメーションブレンド用変数
	Animation nextAnimation_;         // ブレンド先の新しいアニメーションデータ
	float nextAnimationTimer_ = 0.0f; // 新しいアニメーションの経過時間
	bool isBlending_ = false;         // ブレンド中フラグ
	float blendTimer_ = 0.0f;         // ブレンド経過時間
	float blendDuration_ = 0.0f;      // ブレンド完了までの時間
};
} // namespace TinyEngine
