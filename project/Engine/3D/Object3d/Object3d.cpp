#include "Object3d.h"
#include "DirectXUtils.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include "Model.h"
#include "StringUtility.h"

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

	// 座標変換行列データ作成
	CreateTransformationMatrixData();

	// CameraForGPU
	CreateCameraForGPUData();

	// フォグパラメータデータ作成
	CreateFogParamData();

	// タイムパラメータデータ作成
	CreateTimeParamData();

	// マテリアル作成
	CreateMaterialData();

	// アウトラインデータ作成
	CreateOutlineData();

	// Transform変数を作る
	transform_ = {
	    {1.0f, 1.0f, 1.0f},
        {0.0f, 0.0f, 0.0f},
        {0.0f, 0.0f, 0.0f}
    };

	worldMatrix_ = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);

	// カメラをセットする
	camera_ = ctx_->object3dCommon->GetDefaultCamera();
}

void Object3d::Update() {
	// fogの揺れ
	float elapsedTime = 1.0f / 60.0f;
	static float totalTime = 0.0f;
	totalTime += elapsedTime;

	timeParam_.time = totalTime;

	worldMatrix_ = MathUtility::MakeAffineMatrix(transform_.scale, transform_.rotate, transform_.translate);

	if (camera_) {
		const Matrix4x4& viewProjectionMatrix = camera_->GetViewProjectionMatrix();
		worldViewProjectionMatrix_ = MathUtility::Multiply(worldMatrix_, viewProjectionMatrix);
	} else {
		worldViewProjectionMatrix_ = worldMatrix_;
	}

	transformMatrixData_->WVP = modelData_.rootNode.localMatrix * worldViewProjectionMatrix_;
	transformMatrixData_->World = modelData_.rootNode.localMatrix * worldMatrix_;

	if (model_) {
		if (isAnimating_) {
			animationTimer_ += elapsedTime;

			if (isBlending_ && animationTimer_ >= animation_.duration) {
				animationTimer_ = animation_.duration; // 最後のフレームで固定する
			} else {
				animationTimer_ = std::fmod(animationTimer_, animation_.duration);
			}

			if (isBlending_) {
				// 次のアニメーションも並行して時間を進める
				nextAnimationTimer_ += elapsedTime;
				nextAnimationTimer_ = std::fmod(nextAnimationTimer_, nextAnimation_.duration);
				blendTimer_ += elapsedTime;

				// ブレンド率を計算
				float blendFactor = blendTimer_ / blendDuration_;
				if (blendFactor > 1.0f)
					blendFactor = 1.0f;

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
		model_->UpdateSkinCluster(skinCluster_, skeleton_);

		if (isSkinning_) {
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

	transformMatrixData_->WorldInverseTranspose = worldInverseTranspose;

	*transformMatrixData_ = {transformMatrixData_->WVP, transformMatrixData_->World, transformMatrixData_->WorldInverseTranspose};

	// Object3dCommon更新
	ctx_->object3dCommon->Update();

	*cameraForGPUData_ = cameraForGPU_;
	*fogParamData_ = fogParam_;
	*timeParamData_ = timeParam_;

	if (materialData_) {
		*materialData_ = material_;
	}

	if (model_) {
		model_->Update();
	}
}

void Object3d::Draw() {
	auto commandList = ctx_->object3dCommon->GetDxCommon()->GetCommandList();

	// フラグが有効な場合のみアウトラインの描画
	if (enableOutline_) {
		ctx_->object3dCommon->DrawSettingOutline();

		commandList->SetGraphicsRootConstantBufferView(1, wvpResource_->GetGPUVirtualAddress());
		*outlineData_ = outline_;
		commandList->SetGraphicsRootConstantBufferView(9, outlineResource_->GetGPUVirtualAddress());

		if (model_) {
			model_->Draw(textureFilePath_, isSkinning_ ? &skinCluster_ : nullptr, 1, true);
		}
	}

	// スキニングの有無にかかわらず共通PSOで描画する
	ctx_->object3dCommon->DrawSettingCommon(ctx_->textureManager);

	commandList->SetGraphicsRootConstantBufferView(1, wvpResource_->GetGPUVirtualAddress());
	commandList->SetGraphicsRootConstantBufferView(0, materialResource_->GetGPUVirtualAddress());
	commandList->SetGraphicsRootConstantBufferView(4, cameraForGPUResource_->GetGPUVirtualAddress());
	commandList->SetGraphicsRootConstantBufferView(5, fogParamResource_->GetGPUVirtualAddress());
	commandList->SetGraphicsRootConstantBufferView(6, timeParamResource_->GetGPUVirtualAddress());

	if (model_) {
		model_->Draw(textureFilePath_, isSkinning_ ? &skinCluster_ : nullptr);
	}
}

void Object3d::DrawBloomMask() {
	if (!model_) {
		return;
	}

	ctx_->object3dCommon->DrawSettingBloomMask();
	auto cmd = ctx_->object3dCommon->GetDxCommon()->GetCommandList();
	cmd->SetGraphicsRootConstantBufferView(0, materialResource_->GetGPUVirtualAddress());
	cmd->SetGraphicsRootConstantBufferView(1, wvpResource_->GetGPUVirtualAddress());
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
	model_ = ctx_->modelManager->FindModel(filePath);
	currentFilepath_ = filePath;

	if (model_) {
		modelData_ = model_->GetModelData();
		skeleton_ = model_->CreateSkeleton(modelData_.rootNode);

		auto device = ctx_->object3dCommon->GetDxCommon()->GetDevice();
		if (paletteSrvIndex_ == 0)
			paletteSrvIndex_ = ctx_->srvManager->Allocate();
		if (inputVertexSrvIndex_ == 0)
			inputVertexSrvIndex_ = ctx_->srvManager->Allocate();
		if (influenceSrvIndex_ == 0)
			influenceSrvIndex_ = ctx_->srvManager->Allocate();
		if (outputUavIndex_ == 0)
			outputUavIndex_ = ctx_->srvManager->Allocate();

		skinCluster_ = model_->CreateSkinCluster(
		    device, skeleton_, model_->GetModelData(), ctx_->object3dCommon->GetDxCommon()->GetSrvDescriptorHeap(), ctx_->object3dCommon->GetDxCommon()->GetDescriptorSizeSRV(), paletteSrvIndex_,
		    inputVertexSrvIndex_, influenceSrvIndex_, outputUavIndex_);

		textureFilePath_ = "";
	}
}

void Object3d::SetColor(Vector4 color) {
	// モデル共有のmaterialを直接変更しない。インスタンス側のmaterial_を変更する
	material_.color = color;
}

void TinyEngine::Object3d::SetTexture(const std::string& filePath) {
	textureFilePath_ = "Resources/Textures/" + filePath;

	// 指定されたテクスチャがまだ読み込まれていなければ、自動でロードする
	if (ctx_ && ctx_->textureManager) {
		ctx_->textureManager->LoadTexture(filePath);
	}
}

void Object3d::CreateTransformationMatrixData() {
	// WVP用のリソースを作る。Matrix4x4 1つ分のサイズを用意する
	wvpResource_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(TransformationMatrix));
	// 書き込むためのアドレスを取得
	wvpResource_->Map(0, nullptr, reinterpret_cast<void**>(&transformMatrixData_));
	wvpResource_->Unmap(0, nullptr);
	// 単位行列を書き込んでおく
	*transformMatrixData_ = {MathUtility::MakeIdentity4x4(), worldMatrix_, MathUtility::Transpose(worldMatrix_)};
}

void Object3d::CreateCameraForGPUData() {
	// cameraForGPUのリソースを作る
	cameraForGPUResource_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(CameraForGPU));
	// アドレス取得
	cameraForGPUResource_->Map(0, nullptr, reinterpret_cast<void**>(&cameraForGPUData_));
	cameraForGPUResource_->Unmap(0, nullptr);
	cameraForGPU_ = {0.0f, 0.0f, -10.0f};
	// cameraForGPUDataへの書き込み
	*cameraForGPUData_ = cameraForGPU_;
}

void Object3d::CreateFogParamData() {
	// フォグパラメータのリソースを作る
	fogParamResource_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(FogParam));
	// アドレス取得
	fogParamResource_->Map(0, nullptr, reinterpret_cast<void**>(&fogParamData_));
	fogParamResource_->Unmap(0, nullptr);
	// 初期化
	fogParam_.fogCenter = {0.0f, 0.0f, 0.0f};
	fogParam_.fogColor = {1.0f, 1.0f, 1.0f};
	fogParam_.fogIntensity = 0.5f;
	fogParam_.radius = 20.0f;
	// fogParamDataへの書き込み
	*fogParamData_ = fogParam_;
}

void Object3d::CreateTimeParamData() {
	// タイムパラメータのリソースを作る
	timeParamResource_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(TimeParam));
	// アドレス取得
	timeParamResource_->Map(0, nullptr, reinterpret_cast<void**>(&timeParamData_));
	timeParamResource_->Unmap(0, nullptr);
	// 初期化
	timeParam_.time = 1.0f / 60.0f;
	// timeParamDataへの書き込み
	*timeParamData_ = timeParam_;
}

void Object3d::CreateMaterialData() {
	// マテリアル用のリソースを作る
	materialResource_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(Material));
	// アドレス取得
	materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));
	materialResource_->Unmap(0, nullptr);
	// 初期化
	material_.color = {1.0f, 1.0f, 1.0f, 1.0f};
	material_.enableLighting = true;
	material_.enableFoging = false;
	material_.uvTransform = MathUtility::MakeIdentity4x4();
	material_.shininess = 64.0f;
	material_.envScale = 0.0f;
	material_.enableNoise = false;
	material_.enableLaser = false;
	material_.enableWallPattern = false;
	material_.time = 0.0f;
	// GPUへ書き込み
	*materialData_ = material_;
}

void Object3d::CreateOutlineData() {
	// アウトライン用のリソースを作成
	outlineResource_ = DirectXUtils::CreateBufferResource(ctx_->object3dCommon->GetDxCommon()->GetDevice(), sizeof(Outline));
	outlineResource_->Map(0, nullptr, reinterpret_cast<void**>(&outlineData_));
	*outlineData_ = outline_;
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
