#include "DecalManager.h"
#include "DirectXUtils.h"
#include "ParticleCommon.h"
#include "TextureManager.h"

using namespace Microsoft::WRL;
using namespace DirectX;
using namespace TinyEngine;

DecalManager::~DecalManager() {
	if (ctx_ && ctx_->srvManager) {
		// 全てのグループのSRVを解放
		for (auto& pair : decalGroups_) {
			ctx_->srvManager->Free(pair.second->srvIndex);
		}
	}
}

void DecalManager::Initialize(EngineContext* ctx) {
	ctx_ = ctx;
	srvIndex_ = ctx_->srvManager->Allocate();

	// Quadモデルデータの生成
	modelData_ = CreatePrimitive();

	// 頂点データの初期化
	CreateVertexData();

	// 配列のメモリをあらかじめ最大数分確保しておく
	decalList_.reserve(kNumMaxInstance);

	// マテリアルのCBVを作成
	UINT materialBufferSize = (sizeof(ParticleMaterial) + 255) & ~255;
	materialResource_ = DirectXUtils::CreateBufferResource(ctx_->particleCommon->GetDxCommon()->GetDevice(), materialBufferSize);
	materialResource_->Map(0, nullptr, reinterpret_cast<void**>(&materialData_));

	material_.color = {1, 1, 1, 1};
	material_.uvTransform = MathUtility::MakeIdentity4x4();
	material_.alphaCutoff = 0.0f;
	*materialData_ = material_;
}

DecalManager::DecalData* DecalManager::AddDecal(
    const std::string& texturePath, const Vector3& position, const Vector3& rotation, const Vector3& scale, const Vector4& color, float lifeTime, float fadeTime, int drawOrder) {
	const auto groupKey = std::make_pair(drawOrder, "Resources/Textures/" + texturePath);
	ctx_->textureManager->LoadTexture(texturePath);

	// グループが存在しない場合は新規作成し、個別のGPUバッファとSRVを確保する
	auto [groupIt, inserted] = decalGroups_.try_emplace(groupKey);
	auto& group = groupIt->second;
	if (inserted) {
		group = std::make_unique<DecalGroup>();
		group->decalList.reserve(kNumMaxInstance);

		group->instancingResource = DirectXUtils::CreateBufferResource(ctx_->particleCommon->GetDxCommon()->GetDevice(), sizeof(DecalForGPU) * kNumMaxInstance);
		group->instancingResource->Map(0, nullptr, reinterpret_cast<void**>(&group->instancingData));

		group->srvIndex = ctx_->srvManager->Allocate();

		D3D12_SHADER_RESOURCE_VIEW_DESC srvDesc{};
		srvDesc.Format = DXGI_FORMAT_UNKNOWN;
		srvDesc.Shader4ComponentMapping = D3D12_DEFAULT_SHADER_4_COMPONENT_MAPPING;
		srvDesc.ViewDimension = D3D12_SRV_DIMENSION_BUFFER;
		srvDesc.Buffer.FirstElement = 0;
		srvDesc.Buffer.NumElements = kNumMaxInstance;
		srvDesc.Buffer.StructureByteStride = sizeof(DecalForGPU);

		group->instancingSrvHandleCPU = ctx_->srvManager->GetCPUDescriptorHandle(group->srvIndex);
		group->instancingSrvHandleGPU = ctx_->srvManager->GetGPUDescriptorHandle(group->srvIndex);
		ctx_->particleCommon->GetDxCommon()->GetDevice()->CreateShaderResourceView(group->instancingResource.Get(), &srvDesc, group->instancingSrvHandleCPU);
	}

	DecalData newData;
	newData.transform = {scale, rotation, position};
	newData.color = color;
	newData.worldMatrix = MathUtility::MakeAffineMatrix(scale, rotation, position);
	newData.lifeTime = lifeTime;
	newData.fadeTime = fadeTime;
	newData.baseAlpha = color.w;
	newData.elapsed = 0.0f;

	DecalData* createdDecal = nullptr;

	// グループごとのリングバッファ形式で追加・上書き
	if (group->decalList.size() < kNumMaxInstance) {
		group->decalList.push_back(newData);
		createdDecal = &group->decalList.back();
	} else {
		uint32_t overwriteIndex = group->decalIndex % kNumMaxInstance;
		group->decalList[overwriteIndex] = newData;
		createdDecal = &group->decalList[overwriteIndex];
	}

	group->decalIndex++;
	return createdDecal;
}

void DecalManager::Update(float deltaTime) {
	if (camera_ == nullptr) {
		return;
	}

	// カメラのビュープロジェクション行列を取得
	Matrix4x4 viewProjMatrix = camera_->GetViewProjectionMatrix();

	// GPUに送るデータへ書き込み
	for (auto& pair : decalGroups_) {
		auto& group = pair.second;
		uint32_t numInstance = static_cast<uint32_t>(group->decalList.size());

		for (uint32_t i = 0; i < numInstance; ++i) {
			DecalData& decal = group->decalList[i];

			// 寿命が設定されているデカールだけフェード処理
			if (decal.lifeTime > 0.0f) {
				decal.elapsed += deltaTime;

				if (decal.elapsed >= decal.lifeTime + decal.fadeTime) {
					decal.color.w = 0.0f; // 完全に消えた
				} else if (decal.elapsed > decal.lifeTime) {
					float t = (decal.elapsed - decal.lifeTime) / decal.fadeTime;
					decal.color.w = decal.baseAlpha * (1.0f - t);
				}
			}

			decal.worldMatrix = MathUtility::MakeAffineMatrix(decal.transform.scale, decal.transform.rotate, decal.transform.translate);

			group->instancingData[i].World = decal.worldMatrix;
			group->instancingData[i].WVP = MathUtility::Multiply(decal.worldMatrix, viewProjMatrix);
			group->instancingData[i].color = decal.color;
		}
	}
}

void DecalManager::SetGroupTint(const std::string& texturePath, int drawOrder, const Vector4& tint) {
	const auto entry = decalGroups_.find({drawOrder, "Resources/Textures/" + texturePath});
	if (entry == decalGroups_.end()) {
		return;
	}

	const auto& group = *entry->second;

	for (std::size_t i = 0; i < group.decalList.size(); ++i) {
		auto& color = group.instancingData[i].color;
		color = {tint.x, tint.y, tint.z, group.decalList[i].color.w};
	}
}

void DecalManager::Draw() {
	if (decalGroups_.empty()) {
		return;
	}

	// デカールのパイプライン設定を適用
	ctx_->particleCommon->DrawSettingCommon(TinyEngine::ParticleBlendMode::Alpha);

	auto commandList = ctx_->particleCommon->GetDxCommon()->GetCommandList();

	// マテリアル
	commandList->SetGraphicsRootConstantBufferView(0, materialResource_->GetGPUVirtualAddress());

	// VertexBufferViewを設定
	commandList->IASetVertexBuffers(0, 1, &vertexBufferView_);

	for (const auto& [groupKey, group] : decalGroups_) {
		uint32_t numInstance = static_cast<uint32_t>(group->decalList.size());
		if (numInstance == 0) {
			continue;
		}

		// StructuredBufferの場所を設定
		commandList->SetGraphicsRootDescriptorTable(1, group->instancingSrvHandleGPU);

		// ピクセルシェーダー用テクスチャの設定
		commandList->SetGraphicsRootDescriptorTable(2, ctx_->textureManager->GetSrvHandleGPU(groupKey.second));

		// 描画
		commandList->DrawInstanced(UINT(modelData_.vertices.size()), numInstance, 0, 0);
	}
}

ModelData DecalManager::CreatePrimitive() {
	ModelData modelData;

	// XZ平面
	modelData.vertices.push_back({
	    {-1.0f, 1.0f, 0.0f, 1.0f},
        {0.0f, 0.0f},
        {0.0f, 0.0f, 1.0f}
    });
	modelData.vertices.push_back({
	    {1.0f, 1.0f, 0.0f, 1.0f},
        {1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f}
    });
	modelData.vertices.push_back({
	    {-1.0f, -1.0f, 0.0f, 1.0f},
        {0.0f, 1.0f},
        {0.0f, 0.0f, 1.0f}
    });
	modelData.vertices.push_back({
	    {-1.0f, -1.0f, 0.0f, 1.0f},
        {0.0f, 1.0f},
        {0.0f, 0.0f, 1.0f}
    });
	modelData.vertices.push_back({
	    {1.0f, 1.0f, 0.0f, 1.0f},
        {1.0f, 0.0f},
        {0.0f, 0.0f, 1.0f}
    });
	modelData.vertices.push_back({
	    {1.0f, -1.0f, 0.0f, 1.0f},
        {1.0f, 1.0f},
        {0.0f, 0.0f, 1.0f}
    });

	return modelData;
}

void DecalManager::CreateVertexData() {
	vertexResource_ = DirectXUtils::CreateBufferResource(ctx_->particleCommon->GetDxCommon()->GetDevice(), sizeof(VertexData) * modelData_.vertices.size());
	vertexBufferView_.BufferLocation = vertexResource_->GetGPUVirtualAddress();
	vertexBufferView_.SizeInBytes = UINT(sizeof(VertexData) * modelData_.vertices.size());
	vertexBufferView_.StrideInBytes = sizeof(VertexData);

	VertexData* vertexData = nullptr;
	vertexResource_->Map(0, nullptr, reinterpret_cast<void**>(&vertexData));
	std::memcpy(vertexData, modelData_.vertices.data(), sizeof(VertexData) * modelData_.vertices.size());
	vertexResource_->Unmap(0, nullptr);
}
