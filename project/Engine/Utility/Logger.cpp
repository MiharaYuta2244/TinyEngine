#include "Logger.h"
#include <format>
#include <mutex>
#include <windows.h>

namespace {
std::mutex logMutex;
}

std::ofstream Logger::engineStream_;
std::ofstream Logger::appStream_;

void Logger::Initialize() {
	SYSTEMTIME now{};
	GetLocalTime(&now);
	const auto session = std::format("{:04}{:02}{:02}_{:02}{:02}{:02}_{:03}_{}", now.wYear, now.wMonth, now.wDay,
	                                 now.wHour, now.wMinute, now.wSecond, now.wMilliseconds, GetCurrentProcessId());
	std::error_code error;
	std::filesystem::create_directories("Logs", error);
	engineStream_.open("Logs/Engine_" + session + ".log", std::ios::app);
	appStream_.open("Logs/App_" + session + ".log", std::ios::app);

	if (!engineStream_ || !appStream_) {
		OutputDebugStringA("Failed to open one or more log files in Logs/\n");
	}

	Log("session_start", LogLevel::Info);
	App("session_start");
}

void Logger::Log(const std::string& message, LogLevel level) {
	Write(engineStream_, "Engine", message, level);
}

void Logger::App(const std::string& message, LogLevel level) {
	Write(appStream_, "App", message, level);
}

void Logger::Write(std::ofstream& stream, const char* channel, const std::string& message, LogLevel level) {
	if (level == LogLevel::Debug) {
		return;
	}

	std::lock_guard lock(logMutex);
	SYSTEMTIME now{};
	GetLocalTime(&now);
	auto line = std::format("[{:02}:{:02}:{:02}.{:03}][{}][{}] {}", now.wHour, now.wMinute, now.wSecond,
	                        now.wMilliseconds, channel, LevelToString(level), message);
	line.erase(line.find_last_not_of("\r\n") + 1);
	line += '\n';

	if (stream.is_open()) {
		stream << line << std::flush;
	}

	OutputDebugStringA(line.c_str());
}

void Logger::Finalize() {
	App("session_end");
	Log("session_end", LogLevel::Info);
	std::lock_guard lock(logMutex);
	appStream_.close();
	engineStream_.close();
}

std::string Logger::LevelToString(LogLevel level) {
	switch (level) {
	case LogLevel::Info:
		return "INFO";
	case LogLevel::Warning:
		return "WARNING";
	case LogLevel::Error:
		return "ERROR";
	case LogLevel::Debug:
		return "DEBUG";
	}
	return "UNKNOWN";
}
