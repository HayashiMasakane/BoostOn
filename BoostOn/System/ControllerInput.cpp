#include "System/ControllerInput.h"

namespace System::Input
{

	//デストラクタ
	ControllerInput::~ControllerInput()
	{
		//振動を終了させる
		XINPUT_VIBRATION vibration;
		ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
		vibration.wLeftMotorSpeed = 0;
		vibration.wRightMotorSpeed = 0;
		XInputSetState(0, &vibration);
	}

	void ControllerInput::Update()
	{
		//1フレーム前の入力を記録しておく
		controllerState_old = controllerState;

		//コントローラー入力を更新(XInput)
		XInputGetState(0, &controllerState);

		//振動継続時間をカウント
		if (VibrationTime > 0) {
			VibrationTime--;
			if (VibrationTime == 0) { //振動継続時間が経った時に振動を止める
				XINPUT_VIBRATION vibration;
				ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));
				vibration.wLeftMotorSpeed = 0;
				vibration.wRightMotorSpeed = 0;
				XInputSetState(0, &vibration);
			}
		}
	}


	DirectX::XMFLOAT2 ControllerInput::GetLeftAnalogStick(void)
	{
		SHORT x = controllerState.Gamepad.sThumbLX; // -32768～32767
		SHORT y = controllerState.Gamepad.sThumbLY; // -32768～32767

		DirectX::XMFLOAT2 res;
		res.x = x / 32767.0f; //-1～1
		res.y = y / 32767.0f; //-1～1
		return res;
	}
	DirectX::XMFLOAT2 ControllerInput::GetRightAnalogStick(void)
	{
		SHORT x = controllerState.Gamepad.sThumbRX; // -32768～32767
		SHORT y = controllerState.Gamepad.sThumbRY; // -32768～32767

		DirectX::XMFLOAT2 res;
		res.x = x / 32767.0f; //-1～1
		res.y = y / 32767.0f; //-1～1
		return res;
	}

	float ControllerInput::GetLeftTrigger(void)
	{
		BYTE t = controllerState.Gamepad.bLeftTrigger; // 0～255
		return t / 255.0f;
	}
	float ControllerInput::GetRightTrigger(void)
	{
		BYTE t = controllerState.Gamepad.bRightTrigger; // 0～255
		return t / 255.0f;
	}

	bool ControllerInput::GetButtonPress(WORD btn) //プレス
	{
		return (controllerState.Gamepad.wButtons & btn) != 0;
	}
	bool ControllerInput::GetButtonTrigger(WORD btn) //トリガー
	{
		return (controllerState.Gamepad.wButtons & btn) != 0 && (controllerState_old.Gamepad.wButtons & btn) == 0;
	}
	bool ControllerInput::GetButtonRelease(WORD btn) //リリース
	{
		return (controllerState.Gamepad.wButtons & btn) == 0 && (controllerState_old.Gamepad.wButtons & btn) != 0;
	}

	void ControllerInput::SetVibration(int frame, float powor)
	{
		// XINPUT_VIBRATION構造体のインスタンスを作成
		XINPUT_VIBRATION vibration;
		ZeroMemory(&vibration, sizeof(XINPUT_VIBRATION));

		// モーターの強度を設定（0～65535）
		vibration.wLeftMotorSpeed = (WORD)(powor * 65535.0f);
		vibration.wRightMotorSpeed = (WORD)(powor * 65535.0f);
		XInputSetState(0, &vibration);

		//振動継続時間を代入
		VibrationTime = frame;
	}
}





