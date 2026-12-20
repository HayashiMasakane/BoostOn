#include "System/InputManager.h"
#include"System/ControllerInput.h"
#include"System/KeyboardInput.h"
#include"System/MouseInput.h"


namespace System::Input
{
	/// <summary>
	/// デストラクタ
	/// インプット関係の終了処理を回す
	/// </summary>
	InputManager::~InputManager()
	{
		m_controllerInput.~ControllerInput();
		m_keyboardInput.~KeyboardInput();
	}

	/// <summary>
	/// 更新処理
	/// </summary>
	void InputManager::Update()
	{
		m_keyboardInput.Update();
		m_controllerInput.Update();
		MouseInput::GetInstance().Update();
	}

	/// <summary>
	///	シングルトンのインスタンスを取得
	/// </summary>
	/// <returns></returns>
	InputManager& InputManager::GetInstance()
	{
		static InputManager instance;
		return instance;
	}

	/// <summary>
	/// キーボードの参照を返す
	/// </summary>
	/// <returns></returns>
	KeyboardInput& InputManager::GetKeyBoradInput()
	{
		return m_keyboardInput;
	}

	ControllerInput& InputManager::GetControllerInput()
	{
		return m_controllerInput;
	}
}

