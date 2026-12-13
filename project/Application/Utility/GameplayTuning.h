#pragma once

#include <cmath>
#include <filesystem>
#include <limits>
#include <nlohmann/json.hpp>
#include <string>
#include <type_traits>
#include <variant>

#ifdef USE_IMGUI
#include "imgui.h"
#endif

namespace TuningJson {
using Json = nlohmann::json;
inline constexpr char kJsonDirectory[] = "Resources/Json/";

Json ReadJson(const std::string& path);
Json ReadLegacyJson();
Json LegacyGroup(const char* key);

template<class Group> struct Field {
	const char* key;
	const char* label;
	std::variant<float Group::*, int Group::*> member;
	float minimum;
	float maximum;
};

// 項目をすべて検証してから、そのオブジェクトの設定を反映する
template<class Group, std::size_t Count> bool ReadFields(const Json& data, Group& values, const Field<Group> (&fields)[Count]) {
	if (!data.is_object()) {
		return false;
	}

	Group loaded;
	for (const auto& field : fields) {
		const auto entry = data.find(field.key);
		if (entry == data.end()) {
			continue;
		}

		const bool valid = std::visit(
		    [&](auto member) {
			    using Value = std::remove_reference_t<decltype(loaded.*member)>;
			    if (!entry->is_number() || (std::is_integral_v<Value> && !entry->is_number_integer())) {
				    return false;
			    }

			    const double number = entry->template get<double>();
			    if (!std::isfinite(number) || std::abs(number) > std::numeric_limits<Value>::max()) {
				    return false;
			    }

			    const auto value = static_cast<Value>(number);
			    if (static_cast<double>(value) < field.minimum || static_cast<double>(value) > field.maximum) {
				    return false;
			    }

			    loaded.*member = value;
			    return true;
		    },
		    field.member);
		if (!valid) {
			return false;
		}
	}

	values = loaded;
	return true;
}

template<class Group, std::size_t Count, class LoadLegacy> const char* LoadInitial(const char* file, Group& values, const Field<Group> (&fields)[Count], LoadLegacy loadLegacy) {
	const std::string path = std::string(kJsonDirectory) + file;
	std::error_code error;
	if (std::filesystem::exists(path, error) || error) {
		return ReadFields(ReadJson(path), values, fields) ? "Loaded." : "Load failed. Using defaults.";
	}

	const Json legacy = loadLegacy();
	if (!legacy.is_null()) {
		return ReadFields(legacy, values, fields) ? "Loaded from legacy JSON. Save to create this file." : "Legacy values invalid. Using defaults.";
	}

	return "Using defaults.";
}

#ifdef USE_IMGUI
bool SaveJson(const char* file, const Json& data);

template<class Group, std::size_t Count> void DrawConfig(const char* title, const char* file, const char*& status, Group& values, const Field<Group> (&fields)[Count], ImGuiTreeNodeFlags flags = 0) {
	if (!ImGui::CollapsingHeader(title, flags)) {
		return;
	}

	ImGui::PushID(file);
	const std::string path = std::string(kJsonDirectory) + file;
	ImGui::TextWrapped("%s", path.c_str());
	if (ImGui::Button("Save JSON")) {
		Json data = Json::object();
		for (const auto& field : fields) {
			std::visit([&](auto member) { data[field.key] = values.*member; }, field.member);
		}
		status = SaveJson(file, data) ? "Saved." : "Save failed.";
	}

	ImGui::SameLine();

	if (ImGui::Button("Load JSON")) {
		status = ReadFields(ReadJson(path), values, fields) ? "Loaded." : "Load failed. Current values kept.";
	}

	ImGui::SameLine();

	if (ImGui::Button("Reset Defaults")) {
		values = Group{};
		status = "Defaults applied.";
	}

	ImGui::TextWrapped("%s", status);

	for (const auto& field : fields) {
		ImGui::SetNextItemWidth(105.0f);
		std::visit(
		    [&](auto member) {
			    using Value = std::remove_reference_t<decltype(values.*member)>;
			    if constexpr (std::is_integral_v<Value>) {
				    ImGui::DragInt(field.label, &(values.*member), 0.1f, static_cast<int>(field.minimum), static_cast<int>(field.maximum), "%d", ImGuiSliderFlags_AlwaysClamp);
			    } else {
				    float value = values.*member;
				    if (ImGui::DragFloat(field.label, &value, 0.05f, field.minimum, field.maximum, "%.2f", ImGuiSliderFlags_AlwaysClamp) && std::isfinite(value)) {
					    values.*member = value;
				    }
			    }
		    },
		    field.member);
	}
	ImGui::PopID();
}
#endif

// 呼び出し元が所持する、1ファイル分の設定と編集UIの状態
template<class Group, std::size_t Count> class Config {
public:
	template<class LoadLegacy>
	Config(const char* file, const Field<Group> (&fields)[Count], LoadLegacy loadLegacy) : file_(file), fields_(fields), status_(LoadInitial(file_, values_, fields_, loadLegacy)) {}

	const Group& Get() const { return values_; }

#ifdef USE_IMGUI
	void DrawImGui(const char* title, ImGuiTreeNodeFlags flags = 0) { DrawConfig(title, file_, status_, values_, fields_, flags); }
#endif

private:
	const char* file_;
	const Field<Group> (&fields_)[Count];
	Group values_{};
	const char* status_;
};

} // namespace TuningJson
