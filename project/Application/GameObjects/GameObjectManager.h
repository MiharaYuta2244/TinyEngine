#pragma once
#include "GameObjects/PlaceableObject.h"
#include "JsonManager.h"
#include "MathUtility.h"
#include "Transform.h"
#include <list>
#include <memory>
#include <string>
#include <type_traits>

template<typename T, typename... ExtraArgs> class GameObjectManager {
	static_assert(std::is_base_of<PlaceableObject, T>::value, "T must derive from PlaceableObject");

public:
	// 初期化処理
	void Initialize(EngineContext* ctx, std::string windowName, std::string jsonFileName, Transform defaultTransform = {}, ExtraArgs... extraArgs) {
		ctx_ = ctx;
		windowName_ = std::move(windowName);
		jsonPath_ = std::move(jsonFileName);
		defaultTransform_ = defaultTransform;
		extraArgs_ = std::make_tuple(extraArgs...);
		LoadFromJson(jsonPath_);
	}

	// 更新処理
	template<typename... UpdateArgs> void Update(UpdateArgs&&... args) {
		for (auto& obj : objects_) {
			obj->Update(std::forward<UpdateArgs>(args)...);
		}
	}

	// 描画処理
	void Draw() {
		for (auto& obj : objects_) {
			obj->Draw();
		}
	}

	// ImGui描画
	void DrawImGui() {
#ifdef USE_IMGUI
		ImGui::Begin(windowName_.c_str());
		ImGui::Text("Count: %d", (int)objects_.size());
		ImGui::Separator();

		int index = 0;
		auto it = objects_.begin();
		while (it != objects_.end()) {
			auto& obj = *it;
			Transform& t = obj->GetTransform();

			ImGui::PushID(index);
			std::string header = "Object " + std::to_string(index);
			if (ImGui::CollapsingHeader(header.c_str(), ImGuiTreeNodeFlags_DefaultOpen)) {
				ImGui::DragFloat3("Translate", &t.translate.x, 0.1f);
				ImGui::DragFloat3("Rotate", &t.rotate.x, 0.01f);
				ImGui::DragFloat3("Scale", &t.scale.x, 0.1f);

				// 固有パラメータ
				obj->DrawExtraImGui();

				if (ImGui::Button("Delete")) {
					it = objects_.erase(it);
					ImGui::PopID();
					continue;
				}
			}
			ImGui::PopID();
			++it;
			++index;
		}

		ImGui::Separator();
		if (ImGui::Button("Save JSON")) {
			SaveToJson(jsonPath_);
		}
		ImGui::End();
#endif
	}

	// オブジェクトの追加
	void AddObject() { objects_.push_back(CreateObject(defaultTransform_)); }

	// オブジェクトの追加
	T* AddObject(const Vector3& position) {
		Transform t = defaultTransform_;
		t.translate = position;
		objects_.push_back(CreateObject(t));
		return objects_.back().get();
	}

	// オブジェクト削除
	void RemoveObject(T* target) {
		for (auto it = objects_.begin(); it != objects_.end(); ++it) {
			if (it->get() == target) {
				objects_.erase(it);
				break;
			}
		}
	}

	// オブジェクトのリストGetter
	const std::list<std::unique_ptr<T>>& GetObjects() const { return objects_; }

	template<typename Predicate>
	void RemoveObjectsIf(Predicate predicate) {
		std::erase_if(objects_, [&](const auto& object) { return predicate(*object); });
	}

private:
	std::unique_ptr<T> CreateObject(const Transform& t) {
		auto obj = std::make_unique<T>();
		std::apply([&](auto&&... args) { obj->Initialize(ctx_, t, args...); }, extraArgs_);
		return obj;
	}

	// 読み込み処理
	void LoadFromJson(const std::string& filepath) {
		objects_.clear();
		std::vector<Json> entries;

		// 読み込み失敗すれば早期リターン
		if (!JsonManager::Load(filepath, entries)) {
			return;
		}

		// 生成
		for (std::size_t index = 0; index < entries.size(); ++index) {
			const auto& j = entries[index];
			Transform transform{};
			try {
				j.get_to(transform);
			} catch (const Json::exception& e) {
				Logger::Log("[GameObjectManager] Invalid transform in " + filepath + "[" + std::to_string(index) + "]: " + e.what(), LogLevel::Warning);
				continue;
			}

			if (!MathUtility::IsFinite(transform.translate) || !MathUtility::IsFinite(transform.rotate) || !MathUtility::IsFinite(transform.scale)) {
				Logger::Log("[GameObjectManager] Non-finite transform in " + filepath + "[" + std::to_string(index) + "]", LogLevel::Warning);
				continue;
			}

			auto obj = CreateObject(transform);
			obj->FromExtraJson(j);
			objects_.push_back(std::move(obj));
		}
	}

	// 保存処理
	void SaveToJson(const std::string& filepath) {
		std::vector<Json> entries;
		for (auto& obj : objects_) {
			Json j = obj->GetTransform();
			obj->ToExtraJson(j); // 固有データ
			entries.push_back(std::move(j));
		}

		// 保存
		JsonManager::Save(filepath, entries);
	}

private:
	EngineContext* ctx_ = nullptr;
	std::string windowName_;
	std::string jsonPath_;
	Transform defaultTransform_{};
	std::tuple<ExtraArgs...> extraArgs_;
	std::list<std::unique_ptr<T>> objects_;
};
