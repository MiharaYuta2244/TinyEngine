#include "PlayTestConfig.h"
#include <filesystem>
#include <format>

// trueでStage1限定でCSV記録を有効にする
bool PlaytestConfig::enabled = false;
bool PlaytestConfig::obscureMode = false;

namespace Playtest {
Recorder log;

bool Recorder::HasAttempt() const { return attempt_ > 0; }

void Recorder::PrepareParticipant() {
	if (!PlaytestConfig::enabled) {
		return;
	}

	if (file_.is_open()) {
		file_.close();
	}

	active_ = false;
	attempt_ = 0;
	std::error_code error;
	std::filesystem::create_directories("Logs/Playtest", error);

	while (!error && std::filesystem::exists(Path(), error)) {
		++participant_;
	}

	failed_ = !!error;
}

std::wstring Recorder::Label() const {
	return failed_ ? L"LOG ERROR" : std::format(L"P{:03}", participant_);
}

void Recorder::Begin(float hp, bool numeric) {
	if (!PlaytestConfig::enabled || failed_) {
		return;
	}

	if (!file_.is_open()) {
		file_.open(Path(), std::ios::app);
		file_ << "participant,attempt,time_s,event,hp,numeric_hp,chest,charge,kills\n";
	}

	active_ = true;
	++attempt_;
	chests_ = 0;
	time_ = 0;
	hp_ = hp;
	numeric_ = numeric;
	Event("start");
}

void Recorder::Tick(float seconds, bool numeric) {
	if (active_) {
		time_ = seconds;
		if (numeric_ != numeric) {
			numeric_ = numeric;
			Event("display_change");
		}
	}
}

void Recorder::Health(float hp) {
	const bool damage = hp < hp_;
	hp_ = hp;
	Event(damage ? "damage" : "heal");
}

int Recorder::OpenChest(bool hasReward) {
	if (!active_) {
		return 0;
	}

	Event(hasReward ? "reward_spawn" : "chest_full", ++chests_);
	return chests_;
}

void Recorder::Event(const char* name, int chest, float charge, int kills) {
	if (!active_ || failed_) {
		return;
	}

	file_ << std::format("P{:03},{},{:.4f},{},{:g},{},{},{:.4f},{}\n", participant_, attempt_, time_, name, hp_, int(numeric_), chest, charge, kills) << std::flush;
	failed_ = !file_;
}

void Recorder::End(const char* result, int kills) {
	Event(result, 0, 0, kills);
	active_ = false;
}

std::string Recorder::Path() const { return std::format("Logs/Playtest/P{:03}.csv", participant_); }

} // namespace Playtest
