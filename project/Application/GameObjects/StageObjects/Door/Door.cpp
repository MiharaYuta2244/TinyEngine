#include "Door.h"
#include "Logger.h"
#include "MathOperator.h"
#include "MathUtility.h"
#include <algorithm>
#include <cmath>

int Door::index = 0;

Door::Door() { id_ = index++; }

void Door::Initialize(EngineContext* ctx, const Transform& transform) {
	transform_ = transform;
	transform_.scale.y = 49.0f;

	// 描画用インスタンス生成&初期化
	for (int i = 0; i < renders_.size(); ++i) {
		renders_[i] = std::make_unique<ObjectRender>();
		renders_[i]->Initialize(ctx, "Cube.obj");
		renders_[i]->SetColor(color_);
		renders_[i]->SetEnableLighting(false);
	}

	CalcTransform();
	UpdateCollision();
}

void Door::Update(float deltaTime, Vector3 playerPos) {
	// 中心点の計算
	Vector3 centerPos = {
	    (transform_.translate.x + transformSecond_.translate.x) * 0.5f, (transform_.translate.y + transformSecond_.translate.y) * 0.5f, (transform_.translate.z + transformSecond_.translate.z) * 0.5f};

	// 中心点とplayerPosとの距離を計算
	Vector3 diff = MathUtility::Subtract(centerPos, playerPos);
	float distance = MathUtility::Length(diff);

	// 一定の距離に近づいたらisOpen_フラグを立てる
	if (distance <= targetDistance_) {
		isOpen_ = true;
	} else {
		isOpen_ = false;
	}

	float sinY = std::sin(transform_.rotate.y);
	float cosY = std::cos(transform_.rotate.y);
	Vector3 moveDir = {sinY, 0.0f, cosY};

	// 前回の移動分を引く
	transform_.translate.x -= moveDir.x * previousOpenOffset_;
	transform_.translate.z -= moveDir.z * previousOpenOffset_;
	transformSecond_.translate.x += moveDir.x * previousOpenOffset_;
	transformSecond_.translate.z += moveDir.z * previousOpenOffset_;

	// 基準となる初期位置を計算
	CalcTransform();

	// 開閉状態が切り替わった瞬間を検知して、アニメーションをセットする
	if (isOpen_ != wasOpen_) {
		wasOpen_ = isOpen_; // 状態を更新

		float startValue = openOffset_;                   // 現在の開き具合をスタート地点にする（途中で切り替わった場合の対策）
		float endValue = isOpen_ ? maxOpenOffset_ : 0.0f; // 開くなら最大値、閉まるなら0

		// イージングアニメーションの初期化
		openAnimBundle_.anim = EasingAnimation<float>(startValue, endValue, animDuration_, EaseType::EASEOUTEXPO);
		openAnimBundle_.start = startValue;
		openAnimBundle_.end = endValue;
	}

	// アニメーション更新
	openAnimBundle_.anim.Update(deltaTime, openOffset_);

	// 計算した開き具合をそれぞれ適用する
	transform_.translate.x += moveDir.x * openOffset_;
	transform_.translate.z += moveDir.z * openOffset_;
	transformSecond_.translate.x -= moveDir.x * openOffset_;
	transformSecond_.translate.z -= moveDir.z * openOffset_;

	// 現在の状態を記録
	previousOpenOffset_ = openOffset_;

	// 当たり判定の更新
	UpdateCollision();

	// 色の反映
	for (auto& render : renders_) {
		render->SetColor(color_);
	}

	// 描画用インスタンス更新
	renders_[0]->Update(transform_);
	renders_[1]->Update(transformSecond_);

	// ギズモ用当たり判定更新
	UpdateAABBForGizmo();
}

void Door::Draw() {
	for (const auto& render : renders_) {
		render->Draw();
	}
}

void Door::CalcTransform() {
	transformSecond_ = transform_;

	// 2枚目のドアの配置オフセットをY軸で回転させる
	float sinY = std::sin(transform_.rotate.y);
	float cosY = std::cos(transform_.rotate.y);

	// marginPos_のベクトルをY軸回転させたもの
	Vector3 rotatedMargin = {marginPos_.z * sinY, marginPos_.y, marginPos_.z * cosY};

	// 修正されたマージンを使って位置を計算
	transformSecond_.translate = transform_.translate - rotatedMargin;

	renders_[0]->SetTransform(transform_);
	renders_[1]->SetTransform(transformSecond_);
}

void Door::UpdateCollision() {
	// Y軸回転後の半幅を求め、2枚のドアをまとめた範囲に広げる
	const float sinY = std::abs(std::sin(transform_.rotate.y));
	const float cosY = std::abs(std::cos(transform_.rotate.y));
	const auto& scale = transform_.scale;
	const Vector3 halfSize = {
	    cosY * std::abs(scale.x) + sinY * std::abs(scale.z),
	    std::abs(scale.y),
	    sinY * std::abs(scale.x) + cosY * std::abs(scale.z),
	};

	const auto& first = transform_.translate;
	const auto& second = transformSecond_.translate;
	collision_.min = {std::min(first.x, second.x) - halfSize.x, first.y - halfSize.y, std::min(first.z, second.z) - halfSize.z};
	collision_.max = {std::max(first.x, second.x) + halfSize.x, first.y + halfSize.y, std::max(first.z, second.z) + halfSize.z};
}

void Door::DrawExtraImGui() {
#ifdef USE_IMGUI
	ImGui::ColorEdit4("Color", &color_.x);
#endif
}

void Door::ToExtraJson(Json& j) const { j["color"] = color_; }

void Door::FromExtraJson(const Json& j) {
	if (!j.contains("color")) {
		return;
	}

	try {
		const Vector4 color = j.at("color").get<Vector4>();
		if (MathUtility::IsFinite(color)) {
			color_ = color;
			return;
		}
	} catch (const Json::exception& e) {
		Logger::App(std::string("[Door] Invalid color: ") + e.what(), LogLevel::Warning);
		return;
	}

	Logger::App("[Door] Non-finite color", LogLevel::Warning);
}
