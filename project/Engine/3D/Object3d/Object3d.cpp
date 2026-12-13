#include "Object3d.h"
#include "DirectXUtils.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "Model.h"
#include "StringUtility.h"
#include "TimeManager.h"
#include <algorithm>
#include <cstring>
#include <stdexcept>

using namespace Microsoft::WRL;
using namespace DirectX;
using namespace TinyEngine;

// 静的変数の定義
uint32_t Object3d::s_nextID_ = 0;

Object3d::~Object3d() {
	if (ctx_ && ctx_->srvManager) {
		// 初期値の0でなければ確保されていると判断して解放する
		if (paletteSrvIndex_ != 0) {
			ctx_->srvManager->Free(paletteSrvIndex_);
		}

		if (inputVertexSrvIndex_ != 0) {
			ctx_->srvManager->Free(inputVertexSrvIndex_);
		}

		if (influenceSrvIndex_ != 0) {

			ctx_->srvManager->Free(influenceSrvIndex_);
		}
		if (outputUavIndex_ != 0) {
			ctx_->srvManager->Free(outputUavIndex_);
		}
	}
}

void Object3d::Initialize(EngineContext* ctx, const std::string& name) {
	ctx_ = ctx;

	// IDの割り振り
	id_ = ++s_nextID_;

	// 名前の設定
	if (name.empty() || name == "Object") {
		name_ = "Object_" + std::to_string(id_);
	} else {
		name_ = name;
	}

	// Transform変数を作る
	transform_ = {
	    {1.0f, 1.0f, 1.0f},
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f}
    };

	worldMatrix_ = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);
	CreateConstantBuffer();

	// カメラをセットする
	camera_ = ctx_->object3dCommon->GetDefaultCamera();
}

void Object3d::Update() {
	const float deltaTime = ctx_->timeManager->GetDeltaTime();

	worldMatrix_ = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);

	if (camera_) {
		const Matrix4x4& viewProjectionMatrix = camera_->GetViewProjectionMatrix();
		worldViewProjectionMatrix_ = MathUtility::Multiply(worldMatrix_, viewProjectionMatrix);
	} else {
		worldViewProjectionMatrix_ = worldMatrix_;
	}

	const Matrix4x4 wvp = modelData_.rootNode.localMatrix * worldViewProjectionMatrix_;
	const Matrix4x4 world = modelData_.rootNode.localMatrix * worldMatrix_;

	if (model_) {
		if (isAnimating_) {
			animationTimer_ += deltaTime;

			if (isBlending_ && animationTimer_ >= animation_.duration) {
				animationTimer_ = animation_.duration; // 最後のフレームで固定する
			} else {
				animationTimer_ = std::fmod(animationTimer_, animation_.duration);
			}

			if (isBlending_) {
				// 次のアニメーションも並行して時間を進める
				nextAnimationTimer_ += deltaTime;
				nextAnimationTimer_ = std::fmod(nextAnimationTimer_, nextAnimation_.duration);
				blendTimer_ += deltaTime;

				// ブレンド率を計算
				float blendFactor = blendTimer_ / blendDuration_;
				if (blendFactor > 1.0f) {
					blendFactor = 1.0f;
				}

				if (blendFactor >= 1.0f) {
					// 次のアニメーションに完全移行
					animation_ = nextAnimation_;
					animationTimer_ = nextAnimationTimer_;
					isBlending_ = false;
					model_->ApplyAnimation(skeleton_, animation_, animationTimer_);
				} else {
					// 2つのアニメーションを合成して適用
					model_->BlendAnimation(skeleton_, animation_, animationTimer_, nextAnimation_, nextAnimationTimer_, blendFactor);
				}
			} else {
				// 通常の単一アニメーション適用
				model_->ApplyAnimation(skeleton_, animation_, animationTimer_);
			}
		}

		model_->UpdateSkeleton(skeleton_);

		if (isSkinning_) {
			model_->UpdateSkinCluster(skinCluster_, skeleton_);
			auto commandList = ctx_->object3dCommon->GetDxCommon()->GetCommandList();

			ID3D12DescriptorHeap* descriptorHeaps[] = {ctx_->object3dCommon->GetDxCommon()->GetSrvDescriptorHeap().Get()};
			commandList->SetDescriptorHeaps(_countof(descriptorHeaps), descriptorHeaps);

			ctx_->object3dCommon->SetSkinningComputePipeline();
			model_->DispatchSkinning(commandList.Get(), skinCluster_);
		}
	}

	// 非均一スケールに対応した逆転置行列の計算
	// 3x3部分を抽出して逆行列を計算し、転置する
	Matrix4x4 worldInverseTranspose = MathUtility::MakeIdentity4x4();

	// ワールド行列の3x3部分を逆転置に変換
	float m00 = worldMatrix_.m[0][0], m01 = worldMatrix_.m[0][1], m02 = worldMatrix_.m[0][2];
	float m10 = worldMatrix_.m[1][0], m11 = worldMatrix_.m[1][1], m12 = worldMatrix_.m[1][2];
	float m20 = worldMatrix_.m[2][0], m21 = worldMatrix_.m[2][1], m22 = worldMatrix_.m[2][2];

	// 3x3行列式の計算
	float det = m00 * (m11 * m22 - m12 * m21) - m01 * (m10 * m22 - m12 * m20) + m02 * (m10 * m21 - m11 * m20);

	if (fabsf(det) > 1e-6f) {
		// 逆行列を計算
		float invDet = 1.0f / det;

		worldInverseTranspose.m[0][0] = (m11 * m22 - m12 * m21) * invDet;
		worldInverseTranspose.m[0][1] = (m02 * m21 - m01 * m22) * invDet;
		worldInverseTranspose.m[0][2] = (m01 * m12 - m02 * m11) * invDet;

		worldInverseTranspose.m[1][0] = (m12 * m20 - m10 * m22) * invDet;
		worldInverseTranspose.m[1][1] = (m00 * m22 - m02 * m20) * invDet;
		worldInverseTranspose.m[1][2] = (m02 * m10 - m00 * m12) * invDet;

		worldInverseTranspose.m[2][0] = (m10 * m21 - m11 * m20) * invDet;
		worldInverseTranspose.m[2][1] = (m01 * m20 - m00 * m21) * invDet;
		worldInverseTranspose.m[2][2] = (m00 * m11 - m01 * m10) * invDet;
	} else {
		// 行列式がゼロの場合は単位行列を使用
		worldInverseTranspose = MathUtility::MakeIdentity4x4();
	}

	const TransformationMatrix matrices{wvp, world, worldInverseTranspose};
	std::memcpy(mappedConstants_ + offsetof(Constants, transform), &matrices, sizeof(matrices));

	// Object3dCommon更新
	ctx_->object3dCommon->Update();

	std::memcpy(mappedConstants_ + offsetof(Constants, material), &material_, sizeof(material_));

	if (model_) {
		model_->Update();
	}
}

void Object3d::Draw() {
	auto commandList = ctx_->object3dCommon->GetDxCommon()->GetCommandList();
	const auto constantsAddress = constantBuffer_->GetGPUVirtualAddress();

	// フラグが有効な場合のみアウトラインの描画
	if (enableOutline_) {
		ctx_->object3dCommon->DrawSettingOutline();

		commandList->SetGraphicsRootConstantBufferView(1, constantsAddress + offsetof(Constants, transform));
		std::memcpy(mappedConstants_ + offsetof(Constants, outline), &outline_, sizeof(outline_));
		commandList->SetGraphicsRootConstantBufferView(9, constantsAddress + offsetof(Constants, outline));

		if (model_) {
			model_->Draw(textureFilePath_, isSkinning_ ? &skinCluster_ : nullptr, 1, true);
		}
	}

	// スキニングの有無にかかわらず共通PSOで描画する
	ctx_->object3dCommon->DrawSettingCommon(ctx_->textureManager);

	commandList->SetGraphicsRootConstantBufferView(1, constantsAddress + offsetof(Constants, transform));
	commandList->SetGraphicsRootConstantBufferView(0, constantsAddress + offsetof(Constants, material));
	commandList->SetGraphicsRootConstantBufferView(4, constantsAddress + offsetof(Constants, camera));
	commandList->SetGraphicsRootConstantBufferView(5, constantsAddress + offsetof(Constants, fog));
	commandList->SetGraphicsRootConstantBufferView(6, constantsAddress + offsetof(Constants, time));

	if (model_) {
		model_->Draw(textureFilePath_, isSkinning_ ? &skinCluster_ : nullptr);
	}
}

// Reuse this frame's skinned mesh. Each draw needs distinct, aligned constants.
void Object3d::DrawAfterimages(const Vector3* positions, size_t count) {
	if (!model_ || !camera_ || !count) {
		return;
	}

	struct TrailConstants {
		alignas(256) TransformationMatrix transform;
		alignas(256) Material material;
	};

	constexpr size_t capacity = 4;
	count = std::min(count, capacity);
	auto* common = ctx_->object3dCommon;

	if (!trailBuffer_) {
		trailBuffer_ = DirectXUtils::CreateBufferResource(common->GetDxCommon()->GetDevice(), sizeof(TrailConstants) * capacity);
	}

	void* mapped = nullptr;
	const D3D12_RANGE noRead{0, 0};
	if (!trailBuffer_ || FAILED(trailBuffer_->Map(0, &noRead, &mapped))) {
		return;
	}

	common->DrawSettingTransparent(ctx_->textureManager);
	auto cmd = common->GetDxCommon()->GetCommandList();
	const auto base = constantBuffer_->GetGPUVirtualAddress();
	cmd->SetGraphicsRootConstantBufferView(4, base + offsetof(Constants, camera));
	cmd->SetGraphicsRootConstantBufferView(5, base + offsetof(Constants, fog));
	cmd->SetGraphicsRootConstantBufferView(6, base + offsetof(Constants, time));

	for (size_t i = count; i-- > 0;) {
		const auto world = modelData_.rootNode.localMatrix * MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, positions[i]);
		TrailConstants data{};
		data.transform = {world * camera_->GetViewProjectionMatrix(), world, MathUtility::MakeIdentity4x4()};
		data.material = material_;
		data.material.silhouette = 1;
		const float strength = 1.0f - static_cast<float>(i) / capacity;
		data.material.color = {1.0f, 0.09f * strength, 0.025f, 0.32f * strength};
		const size_t offset = i * sizeof(data);
		std::memcpy(static_cast<std::byte*>(mapped) + offset, &data, sizeof(data));
		const auto address = trailBuffer_->GetGPUVirtualAddress() + offset;
		cmd->SetGraphicsRootConstantBufferView(1, address + offsetof(TrailConstants, transform));
		cmd->SetGraphicsRootConstantBufferView(0, address + offsetof(TrailConstants, material));
		model_->Draw(textureFilePath_, isSkinning_ ? &skinCluster_ : nullptr);
	}

	trailBuffer_->Unmap(0, nullptr);
}

void Object3d::DrawBloomMask() {
	if (!model_) {
		return;
	}

	ctx_->object3dCommon->DrawSettingBloomMask();
	auto cmd = ctx_->object3dCommon->GetDxCommon()->GetCommandList();
	const auto constantsAddress = constantBuffer_->GetGPUVirtualAddress();
	cmd->SetGraphicsRootConstantBufferView(0, constantsAddress + offsetof(Constants, material));
	cmd->SetGraphicsRootConstantBufferView(1, constantsAddress + offsetof(Constants, transform));
	model_->Draw(textureFilePath_, isSkinning_ ? &skinCluster_ : nullptr);
}

void TinyEngine::Object3d::DrawGizmo(const Matrix4x4& viewMatrix, const Matrix4x4& projectionMatrix, ImGuizmo::OPERATION operation, ImGuizmo::MODE mode) {
#ifdef USE_IMGUI
	float* v = const_cast<float*>(&viewMatrix.m[0][0]);
	float* p = const_cast<float*>(&projectionMatrix.m[0][0]);
	float* m = &worldMatrix_.m[0][0];

	// ギズモの操作
	ImGuizmo::Manipulate(v, p, operation, mode, m);

	// 操作された場合、行列を分解してTransformに書き戻す
	if (ImGuizmo::IsUsing()) {
		float translation[3], rotation[3], scale[3];
		ImGuizmo::DecomposeMatrixToComponents(m, translation, rotation, scale);

		transform_.translate = {translation[0], translation[1], translation[2]};
		// ImGuizmoはDegreeなのでRadianに変換
		transform_.rotate = {MathUtility::DegreeToRadian(rotation[0]), MathUtility::DegreeToRadian(rotation[1]), MathUtility::DegreeToRadian(rotation[2])};
		transform_.scale = {scale[0], scale[1], scale[2]};
	}
#endif // USE_IMGUI
}

void TinyEngine::Object3d::PlayAnimation(const Animation& animation, float blendDuration) {
	// すでに同じアニメーションが設定されている場合は処理を無視する
	if (isAnimating_) {
		if (!isBlending_ && animation_.name == animation.name) {
			return;
		}
		if (isBlending_ && nextAnimation_.name == animation.name) {
			return;
		}
	}

	// すでにアニメーション再生中かつ補間時間が設定されている場合はブレンドを開始
	if (isAnimating_ && blendDuration > 0.0f) {
		nextAnimation_ = animation;
		nextAnimationTimer_ = 0.0f;
		isBlending_ = true;
		blendTimer_ = 0.0f;
		blendDuration_ = blendDuration;
	} else {
		// 初回再生や補間なしの場合は即座に切り替え
		animation_ = animation;
		animationTimer_ = 0.0f;
		isAnimating_ = true;
		isBlending_ = false;
	}
}

void Object3d::CopyJointTransforms(const Skeleton& pose) {
	for (auto& joint : skeleton_.joints) {
		const auto source = pose.jointMap.find(joint.name);
		if (source != pose.jointMap.end()) {
			joint.transform = pose.joints[source->second].transform;
		}
	}
}

void Object3d::SetModel(const std::string& filePath) {
	SetModel(ctx_->modelManager->FindModel(filePath));
	currentFilepath_ = filePath;
	if (model_) {
		textureFilePath_.clear();
	}
}

void Object3d::SetModel(Model* model) {
	model_ = model;
	skinCluster_ = {};

	if (model_) {
		modelData_ = model_->GetModelData();
		skeleton_ = model_->CreateSkeleton(modelData_.rootNode);
		if (isSkinning_) {
			CreateSkinCluster();
		}
	}
}

void Object3d::SetIsSkinning(bool isSkinning) {
	if (isSkinning && model_ && !skinCluster_.outputVertexResource) {
		CreateSkinCluster();
	}
	isSkinning_ = isSkinning;
}

void Object3d::CreateSkinCluster() {
	if (paletteSrvIndex_ == 0) {
		paletteSrvIndex_ = ctx_->srvManager->Allocate();
	}
	if (inputVertexSrvIndex_ == 0) {
		inputVertexSrvIndex_ = ctx_->srvManager->Allocate();
	}
	if (influenceSrvIndex_ == 0) {
		influenceSrvIndex_ = ctx_->srvManager->Allocate();
	}
	if (outputUavIndex_ == 0) {
		outputUavIndex_ = ctx_->srvManager->Allocate();
	}

	auto* dxCommon = ctx_->object3dCommon->GetDxCommon();
	skinCluster_ = model_->CreateSkinCluster(
	    dxCommon->GetDevice(), skeleton_, model_->GetModelData(), dxCommon->GetSrvDescriptorHeap(), dxCommon->GetDescriptorSizeSRV(), paletteSrvIndex_, inputVertexSrvIndex_, influenceSrvIndex_,
	    outputUavIndex_);
}

void Object3d::SetHitFlash(float amount) {
	material_.hitFlash = amount;
	if (mappedConstants_) {
		std::memcpy(mappedConstants_ + offsetof(Constants, material) + offsetof(Material, hitFlash), &amount, sizeof(amount));
	}
}

void Object3d::SetColor(Vector4 color) {
	// モデル共有のmaterialを直接変更しない。インスタンス側のmaterial_を変更する
	material_.color = color;

	// ポーズ中も描画直前の色変更を反映する
	if (mappedConstants_) {
		std::memcpy(mappedConstants_ + offsetof(Constants, material) + offsetof(Material, color), &color, sizeof(color));
	}
}

void TinyEngine::Object3d::SetTexture(const std::string& filePath) {
	textureFilePath_ = "Resources/Textures/" + filePath;

	// 指定されたテクスチャがまだ読み込まれていなければ、自動でロードする
	if (ctx_ && ctx_->textureManager) {
		ctx_->textureManager->LoadTexture(filePath);
	}
}

void Object3d::CreateConstantBuffer() {
	constantBuffer_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(Constants));
	void* mapped = nullptr;
	const D3D12_RANGE readRange{0, 0};
	if (!constantBuffer_ || FAILED(constantBuffer_->Map(0, &readRange, &mapped))) {
		throw std::runtime_error("Failed to map the Object3d constant buffer");
	}

	material_ = {};
	material_.color = {1.0f, 1.0f, 1.0f, 1.0f};
	material_.enableLighting = true;
	material_.uvTransform = MathUtility::MakeIdentity4x4();
	material_.shininess = 64.0f;

	const Constants constants{
	    {MathUtility::MakeIdentity4x4(), worldMatrix_, MathUtility::Transpose(worldMatrix_)},
	    material_,
	    {{0.0f, 0.0f, -10.0f}},
	    {{0.0f, 0.0f, 0.0f}, 20.0f, {1.0f, 1.0f, 1.0f}, 0.5f},
	    {}, // 共通ルートシグネチャのb4に対応する未使用の定数
	    outline_,
	};
	mappedConstants_ = static_cast<std::byte*>(mapped);
	std::memcpy(mappedConstants_, &constants, sizeof(constants));
}

Vector3 Object3d::GetBonePos(const std::wstring boneName, bool includeModelRoot) {
	Vector3 bonePos{};
	const Skeleton& skeleton = GetSkeleton();

	// ボーンの名前
	std::wstring targetBoneName = boneName;

	auto it = skeleton.jointMap.find(StringUtility::ConvertString(targetBoneName));
	if (it != skeleton.jointMap.end()) {
		// ボーンのindexからJoint情報を取得
		int32_t jointIndex = it->second;
		const Joint& legJoint = skeleton.joints[jointIndex];

		// 座標の取得
		Matrix4x4 boneMatrix = legJoint.skeletonSpaceMatrix;
		const Matrix4x4 worldMatrix = includeModelRoot ? modelData_.rootNode.localMatrix * worldMatrix_ : worldMatrix_;
		Matrix4x4 boneWorldMatrix = MathUtility::Multiply(boneMatrix, worldMatrix);
		bonePos = {boneWorldMatrix.m[3][0], boneWorldMatrix.m[3][1], boneWorldMatrix.m[3][2]};
	}

	return bonePos;
}
