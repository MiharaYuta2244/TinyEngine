#include "GameplayTuning.h"
#include <fstream>

#ifdef USE_IMGUI
#include "JsonManager.h"
#include <Windows.h>
#endif

namespace TuningJson {

Json ReadJson(const std::string& path) {
	std::ifstream file(path);
	return file ? Json::parse(file, nullptr, false) : Json{};
}

Json ReadLegacyJson() { return ReadJson(std::string(kJsonDirectory) + "GameplayTuning.json"); }

Json LegacyGroup(const char* key) {
	const Json legacy = ReadLegacyJson();
	const auto value = legacy.find(key);
	return value != legacy.end() ? *value : Json{};
}

#ifdef USE_IMGUI
bool SaveJson(const char* file, const Json& data) {
	const std::string temporaryFile = std::string(file) + "." + std::to_string(GetCurrentProcessId()) + ".tmp";
	const std::filesystem::path temporary(std::string(kJsonDirectory) + temporaryFile);
	const std::filesystem::path destination(std::string(kJsonDirectory) + file);

	// 書き込みを終えた一時ファイルで既存の設定を置き換える
	if (JsonManager::Save(temporaryFile, data) && MoveFileExW(temporary.c_str(), destination.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) {
		return true;
	}

	std::error_code error;
	std::filesystem::remove(temporary, error);
	return false;
}

#endif

} // namespace TuningJson
