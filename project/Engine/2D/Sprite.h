#pragma once

#include "EngineContext.h"
#include "Matrix4x4.h"
#include "Transform.h"
#include "Vector2.h"
#include "Vector4.h"
#include <d3d12.h>
#include <memory>
#include <string>
#include <wrl.h>

/// <summary>
/// スプライトクラス
/// </summary>
namespace TinyEngine {
class Sprite {
public:
	~Sprite();

	// 初期化関数
	void Initialize(EngineContext* ctx, std::string textureFilePath);

	// 更新関数
	void Update(const Matrix4x4* worldViewProjection = nullptr);

	// 描画関数
	void Draw();

	/// <summary>
	/// 頂点データ作成
	/// </summary>
	void CreateVertexData();

	/// <summary>
	/// マテリアルデータ作成
	/// </summary>
	void CreateMaterialData();

	/// <summary>
	/// 座標変換行列データ作成
	/// </summary>
	void CreateTransformationData();

	// getter
	const Vector2& GetPosition() { return position_; }
	const float& GetRotation() { return rotation_; }
	const Vector4& GetColor() { return materialData_->color; }
	const Vector2& GetSize() { return size_; }
	D3D12_VERTEX_BUFFER_VIEW GetVertexBufferView() { return vertexBufferView_; }
	const Microsoft::WRL::ComPtr<ID3D12Resource>& GetTransformMatrixResource() { return transformMatrixResource_; }
	const Vector2& GetAnchorPoint() { return anchorPoint_; }
	const bool& GetIsFlipX() { return isFlipX_; }
	const bool& GetIsFlipY() { return isFlipY_; }
	const Vector2& GetTextureLeftTop() { return textureLeftTop_; }
	const Vector2& GetTextureSize() { return textureSize_; }
	const float& GetZDepth() { return zDepth_; }

	// setter
	void SetPosition(const Vector2& position) { position_ = position; }
	void SetRotation(float rotation) { rotation_ = rotation; }
	void SetColor(const Vector4& color) { materialData_->color = color; }
	void SetSize(const Vector2& size) { size_ = size; }
	void SetSrvHandle(D3D12_GPU_DESCRIPTOR_HANDLE srvHandle);
	void SetTexture(const std::string& texturePath);
	void SetAnchorPoint(const Vector2& anchorPoint) { anchorPoint_ = anchorPoint; }
	void SetIsFlipX(const bool& isFlipX) { isFlipX_ = isFlipX; }
	void SetIsFlipY(const bool& isFlipY) { isFlipY_ = isFlipY; }
	void SetTextureLeftTop(const Vector2& textureLeftTop) { textureLeftTop_ = textureLeftTop; }
	void SetTextureSize(const Vector2& textureSize) { textureSize_ = textureSize; }
	void SetClampTexture(bool clampTexture) { materialData_->clampTexture = clampTexture; }
	void SetEnableShine(const uint32_t& enableShine) { materialData_->enableShine = enableShine; }
	void SetShineColor(const Vector4& shineColor) { materialData_->shineColor = shineColor; }
	void SetShineParams(const Vector4& shineParams) { materialData_->shineParams = shineParams; }
	void SetZDepth(float zDepth) { zDepth_ = zDepth; }
	void SetUVScale(const Vector3& scale) { uvTransform_.scale = scale; }
	void SetUVRotate(float rotateZ) { uvTransform_.rotate.z = rotateZ; }
	void SetUVTranslate(const Vector3& translate) { uvTransform_.translate = translate; }
	void SetUVTransform(const Transform& uvTransform) { uvTransform_ = uvTransform; }

	// 頂点ごとのオフセットを設定
	void SetVertexOffset(uint32_t index, const Vector2& offset) {
		if (index < 4) {
			vertexOffsets_[index] = offset;
		}
	}

	// オフセットをまとめてセットする
	void SetVertexOffsets(const Vector2 offsets[4]) {
		for (int i = 0; i < 4; ++i) {
			vertexOffsets_[i] = offsets[i];
		}
	}

	/// <summary>
	/// グラデーションの有効無効設定
	/// </summary>
	void SetEnableGradient(bool enableGradient) { materialData_->enableGradient = enableGradient; }

	/// <summary>
	/// グラデーションの色設定
	/// </summary>
	/// <param name="topColor">上の色</param>
	/// <param name="bottomColor">下の色</param>
	void SetGradientColor(const Vector4& topColor, const Vector4& bottomColor) {
		materialData_->gradientTopColor = topColor;
		materialData_->gradientBottomColor = bottomColor;
	}
	/// <summary>
	/// ボロノイノイズの有効無効設定
	/// </summary>
	void SetEnableVoronoi(bool enableVoronoi) { materialData_->enableVoronoi = enableVoronoi; }

	/// <summary>
	/// ボロノイノイズのパラメータ設定
	/// </summary>
	/// <param name="scale">密度</param>
	/// <param name="speed">アニメーション速度</param>
	/// <param name="intensity">強さ</param>
	/// <param name="time">経過時間</param>
	void SetVoronoiParams(float scale, float speed, float intensity, float time) { materialData_->voronoiParams = {scale, speed, intensity, time}; }

	/// <summary>
	/// ボロノイノイズの色設定
	/// </summary>
	void SetVoronoiColor(const Vector4& color) { materialData_->voronoiColor = color; }

private:
	struct VertexData {
		Vector4 position;
		Vector2 texcoord;
	};

	struct TransformationMatrix {
		Matrix4x4 WVP;
	};

	struct Material {
		Vector4 color;
		Matrix4x4 uvTransform;
		Vector4 shineParams;
		Vector4 shineColor;
		Vector4 gradientTopColor;
		Vector4 gradientBottomColor;
		Vector4 voronoiParams; // x:scale, y:speed, z:intensity, w:time
		Vector4 voronoiColor;
		int32_t enableShine;
		int32_t enableGradient;
		int32_t enableVoronoi;
		int32_t clampTexture;
	};

private:
	// フリップの反映処理
	void ApplyFlip();

	// テクスチャ範囲指定
	void TextureRangeSelection();

	// テクスチャサイズをイメージに合わせる
	void AdjustTextureSize();

	// 発光更新処理
	void UpdateShine();

private:
	std::string textureFilePath_;

	// バッファリソース
	Microsoft::WRL::ComPtr<ID3D12Resource> vertexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> indexResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> transformMatrixResource_;
	Microsoft::WRL::ComPtr<ID3D12Resource> materialResource_;

	VertexData* vertexData_ = nullptr;
	uint32_t* indexData_ = nullptr;
	TransformationMatrix* transformationMatrixData_ = nullptr;
	Material* materialData_ = nullptr;

	// バッファリソース内のデータを指すポインタ
	D3D12_VERTEX_BUFFER_VIEW vertexBufferView_;
	D3D12_INDEX_BUFFER_VIEW indexBufferView_;

	D3D12_GPU_DESCRIPTOR_HANDLE srvHandle_{};

	Transform transform_;
	Transform uvTransform_;
	Matrix4x4 worldMatrix_;
	Material material_;

	// Spriteの座標,回転,サイズ
	Vector2 position_ = {0.0f, 0.0f};
	float rotation_ = 0.0f;
	Vector2 size_ = {640.0f, 360.0f};

	// テクスチャ番号
	uint32_t textureIndex_ = 0;

	// アンカーポイント
	Vector2 anchorPoint_ = {0.0f, 0.0f};

	// 左右フリップ
	bool isFlipX_ = false;

	// 上下フリップ
	bool isFlipY_ = false;

	float left_;
	float right_;
	float top_;
	float bottom_;

	// テクスチャ範囲
	float tex_left_;
	float tex_right_;
	float tex_top_;
	float tex_bottom_;

	// テクスチャ左上座標
	Vector2 textureLeftTop_ = {0.0f, 0.0f};

	// テクスチャ切り出しサイズ
	Vector2 textureSize_ = {100.0f, 100.0f};

	// コンテキスト構造体
	EngineContext* ctx_;

	// 発光処理タイマー
	float shineTimer_ = 0.0f;

	// 頂点オフセット
	Vector2 vertexOffsets_[4] = {
	    {0.0f, 0.0f},
        {0.0f, 0.0f},
        {0.0f, 0.0f},
        {0.0f, 0.0f}
    };

	// 深度値
	float zDepth_ = 0.0f;
};
} // namespace TinyEngine
