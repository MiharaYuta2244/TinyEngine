#pragma once
#include <fstream>
#include <string>

struct PlaytestConfig {
	static bool enabled;
	static bool obscureMode; // 視覚効果の比較用。プレイテストの有効設定とは独立
};

// タイトルからの開始を1人分とし、リトライは同じCSVへ追記する
namespace Playtest {
class Recorder {
public:
	bool HasAttempt() const;
	void PrepareParticipant();
	std::wstring Label() const;
	void Begin(float hp, bool numeric);
	void Tick(float seconds, bool numeric);
	void Health(float hp);
	int OpenChest(bool hasReward);
	void Event(const char* name, int chest = 0, float charge = 0, int kills = 0);
	void End(const char* result, int kills);

private:
	std::string Path() const;

	std::ofstream file_;
	int participant_ = 1;
	int attempt_ = 0;
	int chests_ = 0;
	float time_ = 0;
	float hp_ = 0;
	bool numeric_ = false;
	bool active_ = false;
	bool failed_ = false;
};

extern Recorder log;
}
