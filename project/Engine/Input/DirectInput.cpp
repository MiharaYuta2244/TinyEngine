#include "DirectInput.h"
#include <assert.h>

DirectInput::~DirectInput() {}

void DirectInput::Initialize(WinApp* winApp) {
	HRESULT result;

	winApp_ = winApp;

	// DirectInputの初期化
	result = DirectInput8Create(winApp_->GetHInstance(), DIRECTINPUT_VERSION, IID_IDirectInput8, (void**)&directInput_, nullptr);
	assert(SUCCEEDED(result));

	// キーボードデバイスの生成
	result = directInput_->CreateDevice(GUID_SysKeyboard, keyboard_.GetAddressOf(), NULL);
	assert(SUCCEEDED(result));
	// 入力データ形式のセット
	result = keyboard_->SetDataFormat(&c_dfDIKeyboard); // 標準形式
	assert(SUCCEEDED(result));
	// 排他制御レベルのセット
	result = keyboard_->SetCooperativeLevel(winApp_->GetHWND(), DISCL_FOREGROUND | DISCL_NONEXCLUSIVE | DISCL_NOWINKEY);
	assert(SUCCEEDED(result));

	// マウス
	result = directInput_->CreateDevice(GUID_SysMouse, mouse_.GetAddressOf(), nullptr);
	assert(SUCCEEDED(result));
	// ホイール・追加ボタンを扱うので DIMOUSESTATE2
	result = mouse_->SetDataFormat(&c_dfDIMouse2);
	assert(SUCCEEDED(result));
	// フルスクリーン時は EXCLUSIVE 推奨
	result = mouse_->SetCooperativeLevel(winApp_->GetHWND(), DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
	assert(SUCCEEDED(result));
}

void DirectInput::Update() {
	// キーボード
	keyboard_->Acquire();

	// 現フレームから前フレームへコピー
	memcpy(preKey_, key_, sizeof(key_));

	// 最新の状態を取得
	if (FAILED(keyboard_->GetDeviceState(sizeof(key_), key_))) {
		std::memset(key_, 0, sizeof(key_));
	}

	// マウス
	mouse_->Acquire();
	preMouseState_ = mouseState_;
	std::memset(&mouseState_, 0, sizeof(mouseState_));
	mouse_->GetDeviceState(sizeof(DIMOUSESTATE2), &mouseState_);

	// 累積位置を作りたければここで加算
	accumX_ += mouseState_.lX;
	accumY_ += mouseState_.lY;
}

bool DirectInput::KeyDown(uint8_t keyCode) const {
	// 0でなければ押している
	if (key_[keyCode]) {
		return true;
	}

	// 押していない
	return false;
}

bool DirectInput::KeyTriggered(uint8_t keyCode) const {
	// 前回が0で、今回が0でなければトリガー
	if (!preKey_[keyCode] && key_[keyCode]) {
		return true;
	}

	// トリガーでない
	return false;
}

bool DirectInput::KeyReleased(uint8_t keyCode) const {
	// 前回が0でなく、今回が0であればトリガー
	if (preKey_[keyCode] && !key_[keyCode]) {
		return true;
	}

	// トリガーでない
	return false;
}

bool DirectInput::HasKeyPress() const {
	for (int i = 0; i < 256; ++i) {
		if (KeyTriggered(static_cast<uint8_t>(i))) {
			return true;
		}
	}

	return false;
}

bool DirectInput::HasMouseInput() const {
	if (mouseState_.lX != 0 || mouseState_.lY != 0 || mouseState_.lZ != 0) {
		return true;
	}

	for (uint8_t i = 0; i < 8; ++i) {
		if (MouseButtonTriggered(i)) {
			return true;
		}
	}

	return false;
}

bool DirectInput::MouseButtonDown(uint8_t button) const { 
	return mouseState_.rgbButtons[button] & 0x80;
}
bool DirectInput::MouseButtonTriggered(uint8_t button) const { 
	return !(preMouseState_.rgbButtons[button] & 0x80) && (mouseState_.rgbButtons[button] & 0x80);
}
bool DirectInput::MouseButtonReleased(uint8_t button) const { 
	return (preMouseState_.rgbButtons[button] & 0x80) && !(mouseState_.rgbButtons[button] & 0x80);
}

void DirectInput::Reset() {

	// キーボードの現在状態を前回状態にコピー
	memcpy(preKey_, key_, sizeof(key_));

	// マウスの現在状態を前回状態にコピー
	preMouseState_ = mouseState_;

	// マウス移動量もリセット
	accumX_ = 0;
	accumY_ = 0;
}

Vector2 DirectInput::GetMousePosition() const {
	POINT pt{};
	GetCursorPos(&pt);
	ScreenToClient(winApp_->GetHWND(), &pt);
	return {static_cast<float>(pt.x), static_cast<float>(pt.y)};
}
