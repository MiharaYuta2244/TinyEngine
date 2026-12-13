#include "Logger.h"
#include <chrono>
#include <format>
#include "SceneManager.h"

void SceneManager::Initialize(EngineContext* ctx, DirectInput* keyboard, GamePad* gamePad, Camera* debugCamera, TimeManager* timeManager, FadeManager* fadeManager, SceneTransition* sceneTransition) {
	engineContext_ = ctx;
	keyboard_ = keyboard;
	gamePad_ = gamePad;
	debugCamera_ = debugCamera;
	timeManager_ = timeManager;
	fadeManager_ = fadeManager;
	sceneTransition_ = sceneTransition;
	commonData_ = std::make_unique<CommonData>();
}

void SceneManager::AddScene(const std::string& sceneName, std::unique_ptr<BaseScene> scene) {
	scenes_[sceneName] = std::move(scene);
}

void SceneManager::ChangeScene(const std::string& sceneName) {
	if (scenes_.find(sceneName) == scenes_.end() || requestedTransition_ != TransitionType::None) {
		return;
	}

	nextSceneName_ = sceneName;
	requestedTransition_ = TransitionType::Change;
}

void SceneManager::PushScene(const std::string& sceneName) {
	if (scenes_.find(sceneName) == scenes_.end() || requestedTransition_ != TransitionType::None) {
		return;
	}

	nextSceneName_ = sceneName;
	requestedTransition_ = TransitionType::Push;
}

void SceneManager::PopScene() {
	if (sceneStack_.size() <= 1 || requestedTransition_ != TransitionType::None) {
		return;
	}

	requestedTransition_ = TransitionType::Pop;
}

BaseScene* SceneManager::GetCurrentScene() const { return sceneStack_.empty() ? nullptr : sceneStack_.back(); }

void SceneManager::Update() {
	// シーン遷移処理
	if (requestedTransition_ != TransitionType::None) {
		const auto start = std::chrono::steady_clock::now();
		const char* action = requestedTransition_ == TransitionType::Change ? "change" : requestedTransition_ == TransitionType::Push ? "push" : "pop";
		if (requestedTransition_ == TransitionType::Change) {
			// 全てのシーンを終了してクリア
			for (auto it = sceneStack_.rbegin(); it != sceneStack_.rend(); ++it) {
				(*it)->Finalize();
			}
			sceneStack_.clear();

			// 新しいシーンを追加
			BaseScene* next = scenes_[nextSceneName_].get();
			SceneContext ctx = {engineContext_, keyboard_, gamePad_, debugCamera_, timeManager_, this, fadeManager_, sceneTransition_};
			next->Initialize(ctx);
			sceneStack_.push_back(next);

			// 重い初期化の時間が次フレームのDeltaTimeに乗ってフェードやカメラ演出が一気に進むのを防ぐ
			if(timeManager_){
				timeManager_->ResetDeltaTime();
			}

		} else if (requestedTransition_ == TransitionType::Push) {
			// 現在のシーンは終了せずに、新しいシーンを上に重ねる
			BaseScene* next = scenes_[nextSceneName_].get();
			SceneContext ctx = {engineContext_, keyboard_, gamePad_, debugCamera_, timeManager_, this, fadeManager_, sceneTransition_};
			next->Initialize(ctx);
			sceneStack_.push_back(next);

		} else if (requestedTransition_ == TransitionType::Pop) {
			// 一番上のシーンだけ終了して取り除く
			sceneStack_.back()->Finalize();
			sceneStack_.pop_back();

			// 復帰フレームは、ポーズ側の最後のフレーム時間を使わない。
			if (timeManager_) {
				timeManager_->ResetDeltaTime();
			}
		}

		const auto elapsed = std::chrono::steady_clock::now() - start;

		for (const auto& [name, scene] : scenes_) {
			if (scene.get() == GetCurrentScene()) {
				Logger::App(std::format("scene action={} active={} duration_ms={:.1f}", action, name, std::chrono::duration<double, std::milli>(elapsed).count()));
				break;
			}
		}

		requestedTransition_ = TransitionType::None;
	}

	// 現在アクティブのシーンだけ更新する
	if (!sceneStack_.empty()) {
		sceneStack_.back()->Update();
	}
}

void SceneManager::Draw() {
	for (BaseScene* scene : sceneStack_) {
		if (scene) {
			scene->Draw();
		}
	}
}

void SceneManager::Finalize() {
	for (auto it = sceneStack_.rbegin(); it != sceneStack_.rend(); ++it) {
		(*it)->Finalize();
	}
	sceneStack_.clear();
	scenes_.clear();
}
