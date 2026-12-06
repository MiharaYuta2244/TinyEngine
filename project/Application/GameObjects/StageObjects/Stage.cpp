#include "Stage.h"
#include "CameraForGPU.h"
#include "DirectXUtils.h"
#include "FogParam.h"
#include "GameObjects/Player/Player.h"
#include "TimeParam.h"
#include <cmath>
#include <cstddef>
#include <cstring>
#include <numbers>
#include "JsonManager.h"
#include "MathUtility.h"
#include "MathOperator.h"
#include <algorithm>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

using namespace TinyEngine;

namespace {
struct DecorationConstants {
	alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) Material material{};
	alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) CameraForGPU camera{};
	alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) FogParam fog{};
	alignas(D3D12_CONSTANT_BUFFER_DATA_PLACEMENT_ALIGNMENT) TimeParam time{};
};

void AppendRewardLink(std::vector<Particle::RenderInstance>& beams, const Vector3& from, const Vector3& to, float time) {
	const Vector3 span = to - from;
	const float length = MathUtility::Length(span);
	if (length < 0.1f) {
		return;
	}

	constexpr float pi = std::numbers::pi_v<float>;
	const float horizontalLength = std::hypot(span.x, span.z);
	const Vector3 side = horizontalLength > 0.001f ? Vector3{-span.z / horizontalLength, 0.0f, span.x / horizontalLength} : Vector3{1.0f, 0.0f, 0.0f};
	const float amplitude = std::min(0.15f, length * 0.10f);
	const float cycles = std::clamp(length / 3.0f, 0.65f, 3.0f);
	const int segmentCount = static_cast<int>(std::clamp(std::ceil(length / 0.16f), 12.0f, 96.0f));
	const auto pointAt = [&](float t) {
		const float offset = amplitude * std::sin(pi * t) * std::sin(2.0f * pi * (cycles * t - 0.75f * time));
		return from + span * t + side * offset;
	};

	Vector3 start = from;
	for (int i = 1; i <= segmentCount; ++i) {
		const Vector3 end = i == segmentCount ? to : pointAt(static_cast<float>(i) / segmentCount);
		const Vector3 segment = end - start;
		const float pitch = std::atan2(std::hypot(segment.x, segment.z), segment.y);
		const float yaw = std::atan2(segment.x, segment.z);

		// テクスチャの両端が薄いため、隣り合う短冊を重ねて線をつなげる。
		beams.push_back({
		    {{0.14f, MathUtility::Length(segment), 1.0f}, {pitch, yaw, 0.0f}, (start + end) * 0.5f},
		    {0.7f, 0.52f, 0.20f, 0.7f},
		});
		start = end;
	}
}
}

void Stage::Initialize(const SceneContext& ctx, TinyEngine::DecalManager* decalManager, const std::string& stagePath) {
	// デカール管理インスタンスの受け渡し
	decalManager_ = decalManager;
	engineContext_ = ctx.engineContext;
	decorationManager_ = std::make_unique<DecorationManager>();
	decorationManager_->Initialize(engineContext_, "DecorationEditor", stagePath + "Decorations.json", Transform{{2, 2, 2}, {}, {}});

	// 壁の管理インスタンス生成&初期化
	wallManager_ = std::make_unique<WallManager>();
	wallManager_->Initialize(
	    ctx.engineContext, "WallEditor", stagePath + "Walls.json",
	    Transform{
	        {1, 50, 1},
            {0, 0,  0},
            {0, 0,  0}
    });

	barricadeManager_ = std::make_unique<BarricadeManager>();
	barricadeManager_->Initialize(
	    ctx.engineContext, "BarricadeEditor", stagePath + "Barricades.json",
	    Transform{
	        {1.5f, 2.0f, 0.25f},
            {},
            {}
    });

	// ドアの管理インスタンス生成&初期化
	doorManager_ = std::make_unique<DoorManager>();
	doorManager_->Initialize(
	    ctx.engineContext, "DoorEditor", stagePath + "Doors.json",
	    Transform{
	        {1, 49, 1},
            {0, 0,  0},
            {0, 0,  0}
    });

	// ガラスの管理インスタンス生成&初期化
	glassManager_ = std::make_unique<GlassManager>();
	glassManager_->Initialize(
	    ctx.engineContext, "GlassEditor", stagePath + "Glasses.json",
	    Transform{
	        {1, 50, 1},
            {0, 0,  0},
            {0, 0,  0}
    });

	// ガラスの破片クラス生成&初期化
	glassShardScatter_ = std::make_unique<GlassShardScatter>();
	glassShardScatter_->Initialize(decalManager_);

	// 檻の管理インスタンス生成&初期化
	cageManager_ = std::make_unique<CageManager>();
	cageManager_->Initialize(
	    ctx.engineContext, "CageEditor", stagePath + "Cages.json",
	    Transform{
	        {1, 50, 1},
            {0, 0,  0},
            {0, 0,  0}
    });

	treasureChestManager_ = std::make_unique<TreasureChestManager>();
	treasureChestManager_->Initialize(ctx.engineContext, "TreasureChestEditor", stagePath + "TreasureChests.json",
	    Transform{{1, 1, 1}, {}, {}});

	// SoapManagerの生成&初期化
	soapManager_ = std::make_unique<SoapManager>();
	soapManager_->Initialize(
	    ctx.engineContext, "SoapEditor", stagePath + "Soap.json",
	    Transform{
	        {1, 1, 1},
            {0, 0, 0},
            {0, 0, 0}
    });

	molotovManager_ = std::make_unique<MolotovManager>();
	molotovManager_->Initialize(ctx.engineContext, "MolotovEditor", stagePath + "Molotovs.json",
	    Transform{{1, 1, 1}, {0, 0, 0}, {0, 0, 0}});

	itemLightBeam_ = std::make_unique<Particle>();
	itemLightBeam_->Initialize(engineContext_, {}, "ItemLightBeam.png", nullptr, nullptr, ParticleMeshType::Square);
	itemLightSpark_ = std::make_unique<Particle>();
	itemLightSpark_->Initialize(engineContext_, {}, "SolarGlow.png", nullptr, nullptr, ParticleMeshType::Square);
	itemHighlightTime_ = 0.0f;

	// 地面の生成&初期化
	ground_ = std::make_unique<Ground>();
	ground_->Initialize(ctx.engineContext);

	// ゴール判定インスタンス生成&初期化
	goalPositionPath_ = stagePath + "Goal.json";
	Vector3 goalPosition{0.0f, 0.0f, 0.0f};
	LoadGoalPosition(goalPosition);
	goal_ = std::make_unique<Goal>();
	goal_->Initialize(ctx.engineContext, goalPosition);
	goalEditorMessage_.clear();
}

bool Stage::LoadGoalPosition(Vector3& position) const {
	JsonManager::json data;
	if (!JsonManager::Load(goalPositionPath_, data) ||
	    !data.is_object() || !data.contains("x") || !data["x"].is_number() ||
	    !data.contains("y") || !data["y"].is_number() ||
	    !data.contains("z") || !data["z"].is_number()) {
		return false;
	}

	const Vector3 loadedPosition = data.get<Vector3>();
	if (!MathUtility::IsFinite(loadedPosition)) {
		return false;
	}

	position = loadedPosition;
	return true;
}

void Stage::Update(float deltaTime, const Vector3& playerPos, Camera* camera) {
	wallManager_->Update(deltaTime);
	barricadeManager_->Update(deltaTime);
	barricadeManager_->RemoveObjectsIf([](const Barricade& barricade) { return barricade.IsExpired(); });
	doorManager_->Update(deltaTime, playerPos);
	glassManager_->Update();
	glassShardScatter_->Update(deltaTime);
	cageManager_->Update(deltaTime);
	treasureChestManager_->Update(deltaTime);
	soapManager_->Update(deltaTime);
	molotovManager_->Update(deltaTime);
	itemHighlightTime_ = std::fmod(itemHighlightTime_ + deltaTime, 8.0f);
	ground_->Update();
	goal_->Update(deltaTime);
}

void Stage::Draw(Camera* camera) {
	ground_->Draw();
	doorManager_->Draw();
	wallManager_->Draw();
	barricadeManager_->Draw();
	cageManager_->Draw();
	treasureChestManager_->Draw();
	soapManager_->Draw();
	molotovManager_->Draw();
	goal_->Draw();
	if (camera) {
		DrawDecorations(*camera);
	}
}

void Stage::DrawDecorations(Camera& camera) {
	const auto& decorations = decorationManager_->GetObjects();
	if (decorations.empty()) {
		return;
	}

	for (auto& [model, instances] : decorationBatches_) {
		instances.clear();
	}

	const auto& viewProjection = camera.GetViewProjectionMatrix();
	for (const auto& decoration : decorations) {
		const auto world = decoration->GetModelWorldMatrix();
		const float determinant = MathUtility::Dot(
		    Vector3{world.m[0][0], world.m[0][1], world.m[0][2]},
		    MathUtility::Cross({world.m[1][0], world.m[1][1], world.m[1][2]}, {world.m[2][0], world.m[2][1], world.m[2][2]}));
		const auto normalMatrix = std::abs(determinant) > 1e-6f
		    ? MathUtility::Transpose(MathUtility::Inverse(world))
		    : MathUtility::MakeIdentity4x4();
		decorationBatches_[decoration->GetModel()].push_back({world * viewProjection, world, normalMatrix});
	}

	auto* common = engineContext_->object3dCommon;
	auto* dx = common->GetDxCommon();
	const auto device = dx->GetDevice();

	// フレーム末尾でGPUの完了を待つため、次フレームで同じアップロードバッファを再利用できる。
	if (decorations.size() > decorationInstanceCapacity_) {
		const size_t capacity = std::max(decorations.size(), decorationInstanceCapacity_ * 2);
		auto buffer = DirectXUtils::CreateBufferResource(device, capacity * sizeof(TransformationMatrix));
		if (!buffer) {
			return;
		}
		decorationInstanceBuffer_ = std::move(buffer);
		decorationInstanceCapacity_ = capacity;
	}
	if (!decorationConstants_) {
		decorationConstants_ = DirectXUtils::CreateBufferResource(device, sizeof(DecorationConstants));
		if (!decorationConstants_) {
			return;
		}
	}

	DecorationConstants constants{};
	constants.material.color = {1, 1, 1, 1};
	constants.material.uvTransform = MathUtility::MakeIdentity4x4();
	constants.material.enableLighting = true;
	constants.material.shininess = 64.0f;
	constants.camera.worldPosition = camera.GetTranslation();

	const D3D12_RANGE noRead{0, 0};
	void* mappedConstants = nullptr;
	if (FAILED(decorationConstants_->Map(0, &noRead, &mappedConstants))) {
		return;
	}
	std::memcpy(mappedConstants, &constants, sizeof(constants));
	decorationConstants_->Unmap(0, nullptr);

	void* mappedInstances = nullptr;
	if (FAILED(decorationInstanceBuffer_->Map(0, &noRead, &mappedInstances))) {
		return;
	}

	common->DrawSettingCommon(engineContext_->textureManager, true);
	const auto commandList = dx->GetCommandList();
	const auto constantsAddress = decorationConstants_->GetGPUVirtualAddress();
	commandList->SetGraphicsRootConstantBufferView(0, constantsAddress + offsetof(DecorationConstants, material));
	commandList->SetGraphicsRootConstantBufferView(4, constantsAddress + offsetof(DecorationConstants, camera));
	commandList->SetGraphicsRootConstantBufferView(5, constantsAddress + offsetof(DecorationConstants, fog));
	commandList->SetGraphicsRootConstantBufferView(6, constantsAddress + offsetof(DecorationConstants, time));

	const auto instanceAddress = decorationInstanceBuffer_->GetGPUVirtualAddress();
	size_t byteOffset = 0;
	for (const auto& [model, instances] : decorationBatches_) {
		if (instances.empty()) {
			continue;
		}
		const size_t batchBytes = instances.size() * sizeof(TransformationMatrix);
		std::memcpy(static_cast<char*>(mappedInstances) + byteOffset, instances.data(), batchBytes);
		commandList->SetGraphicsRootShaderResourceView(Object3dCommon::kInstanceDataRootIndex, instanceAddress + byteOffset);
		model->Draw("", nullptr, static_cast<UINT>(instances.size()));
		byteOffset += batchBytes;
	}
	decorationInstanceBuffer_->Unmap(0, nullptr);
}

void Stage::DrawItemHighlights(Camera& camera, const Player& player) {
	itemLightBeams_.clear();
	itemLightSparks_.clear();

	const auto* heldItem = player.GetHeldItem();
	const Vector3 linkTarget = player.GetPosition() + Vector3{0.0f, 1.3f, 0.0f};
	constexpr float turn = 2.0f * std::numbers::pi_v<float>;
	constexpr int sparksPerItem = 5;
	const Vector3 cameraRotation = camera.GetEuler();
	const float yaw = cameraRotation.y;

	// 見下ろし時も光柱が見えるよう、カメラの上方向へ少し傾ける。
	const float lean = std::clamp(cameraRotation.x - 1.22f, 0.0f, 0.62f);
	const Vector3 beamOffset{4.5f * std::sin(lean) * std::sin(yaw), 4.5f * std::cos(lean), 4.5f * std::sin(lean) * std::cos(yaw)};
	const auto addHighlight = [&](const Vector3& center) {
		const float phase = center.x * 0.31f + center.z * 0.71f;
		const float pulse = 0.88f + 0.12f * std::sin(itemHighlightTime_ * (turn / 4.0f) + phase);

		itemLightBeams_.push_back({
		    {{0.7f, 4.85f, 1.0f}, {lean, yaw, 0.0f}, center + beamOffset},
		    {pulse, 0.72f * pulse, 0.25f * pulse, pulse},
		});

		for (int i = 0; i < sparksPerItem; ++i) {
			const float index = static_cast<float>(i);
			const float life = itemHighlightTime_ * (5.0f / 8.0f) + index / sparksPerItem + phase;
			const float progress = life - std::floor(life);
			const float angle = phase + index * 2.4f + progress * 1.6f;
			const float radius = 0.2f + 0.07f * index + progress * 0.18f;
			const Vector3 offset{radius * std::cos(angle), 0.12f + progress * (1.5f + 0.23f * index), radius * std::sin(angle)};
			const float size = 0.08f + 0.012f * index;
			const float brightness = 0.8f * std::sin(progress * turn * 0.5f);
			itemLightSparks_.push_back({
			    {{size, size, size}, cameraRotation, center + offset},
			    {brightness, 0.80f * brightness, 0.38f * brightness, brightness},
			});
		}
	};

	for (const auto& chest : treasureChestManager_->GetObjects()) {
		if (!chest->IsOpen()) {
			addHighlight(chest->GetTransform().translate);
		}

		if (const auto* center = chest->GetVisibleRewardPosition()) {
			addHighlight(*center);
			if (!player.IsDead()) {
				AppendRewardLink(itemLightBeams_, *center, linkTarget, itemHighlightTime_);
			}
		}
	}

	for (const auto& soap : soapManager_->GetObjects()) {
		if (soap.get() != heldItem && soap->CanGrab() && !soap->IsThrown()) {
			addHighlight(soap->GetPos());
		}
	}

	for (const auto& molotov : molotovManager_->GetObjects()) {
		if (molotov.get() != heldItem && molotov->CanGrab()) {
			addHighlight(molotov->GetPos());
		}
	}

	itemLightBeam_->SetCamera(&camera);
	itemLightBeam_->SetRenderInstances(itemLightBeams_);
	itemLightBeam_->Draw();
	itemLightSpark_->SetCamera(&camera);
	itemLightSpark_->SetRenderInstances(itemLightSparks_);
	itemLightSpark_->Draw();
}

void Stage::DrawTransparent() {
	glassManager_->Draw();
	for (const auto& chest : treasureChestManager_->GetObjects()) {
		chest->DrawOpenEffect();
	}
}

void Stage::DrawImGui() {
	wallManager_->DrawImGui();
	decorationManager_->DrawImGui();
	barricadeManager_->DrawImGui();
	doorManager_->DrawImGui();
	glassManager_->DrawImGui();
	cageManager_->DrawImGui();
	treasureChestManager_->DrawImGui();
	soapManager_->DrawImGui();
	molotovManager_->DrawImGui();

#ifdef USE_IMGUI
	if (ImGui::Begin("Goal")) {
		ImGui::TextUnformatted(goalPositionPath_.c_str());
		auto& position = goal_->GetTransform().translate;
		Vector3 editedPosition = position;
		if (ImGui::DragFloat3("Position", &editedPosition.x, 0.1f) && MathUtility::IsFinite(editedPosition)) {
			position = editedPosition;
			goalEditorMessage_.clear();
		}

		if (ImGui::Button("Save")) {
			const bool saved = MathUtility::IsFinite(position) && JsonManager::Save(goalPositionPath_, position);
			goalEditorMessage_ = saved ? "Saved." : "Could not save goal position.";
		}
		ImGui::SameLine();
		if (ImGui::Button("Load")) {
			goalEditorMessage_ = LoadGoalPosition(position) ? "Loaded." : "Could not load goal position.";
		}
		ImGui::TextUnformatted(goalEditorMessage_.c_str());
	}
	ImGui::End();
#endif
}

std::vector<AABB> Stage::GetSolidObstacles() const {
	const auto& walls = wallManager_->GetObjects();
	const auto& barricades = barricadeManager_->GetObjects();
	std::vector<AABB> obstacles;
	const auto& decorations = decorationManager_->GetObjects();
	obstacles.reserve(walls.size() + barricades.size() + decorations.size());

	for (const auto& wall : walls) {
		obstacles.push_back(wall->GetCollision());
	}

	for (const auto& decoration : decorations) {
		obstacles.push_back(decoration->GetCollision());
	}

	for (const auto& barricade : barricades) {
		if (barricade->IsSolid()) {
			obstacles.push_back(barricade->GetCollision());
		}
	}

	return obstacles;
}
