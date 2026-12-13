#pragma once
#include <chrono>
#include <filesystem>
#include <fstream>
#include <string>

/// <summary>
/// ログレベル
/// </summary>
enum class LogLevel { Info, Warning, Error, Debug };

/// <summary>
/// ログ管理クラス
/// </summary>
class Logger final {
public:
	// 初期化関数
	static void Initialize();

	// ログ出力
	static void Log(const std::string& message, LogLevel level);
	static void App(const std::string& message, LogLevel level = LogLevel::Info);

	// 終了処理
	static void Finalize();

private:
	// ログファイルの生成
	static void Write(std::ofstream& stream, const char* channel, const std::string& message, LogLevel level);

	// ログレベルを文字列に変換
	static std::string LevelToString(LogLevel level);

private:
	// ログファイル
	static std::ofstream engineStream_;
	static std::ofstream appStream_;
};
