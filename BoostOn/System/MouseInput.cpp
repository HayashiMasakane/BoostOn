#include "System/MouseInput.h"

namespace System::Input
{
	/// <summary>
	/// デストラクタ。内部でデバイスの解放関数を呼び
	/// </summary>
	MouseInput::~MouseInput()
	{
		Uninit();
	}

	/// <summary>
	/// インスタンスを取得
	/// </summary>
	/// <returns></returns>
	MouseInput& MouseInput::GetInstance()
	{
		{
			static MouseInput Instance;
			return Instance;
		}
	}

	/// <summary>
	/// 初期化関数
	/// </summary>
	/// <param name="hInst"></param>
	/// <param name="hwnd"></param>
	/// <param name="width"></param>
	/// <param name="height"></param>
	/// <returns></returns>
	bool MouseInput::Init(HINSTANCE hInst, HWND hwnd, int width, int height)
	{
		HRESULT	hr;
		hr = DirectInput8Create(hInst, DIRECTINPUT_VERSION, IID_IDirectInput8, (void**)&m_dinput, NULL);
		if (FAILED(hr))
		{
			return false;
		}

		// マウスデバイス生成
		m_dinput->CreateDevice(GUID_SysMouse, &m_dimouse, NULL);
		if (FAILED(hr))
		{
			return false;
		}

		// データフォーマットの設定
		hr = m_dimouse->SetDataFormat(&c_dfDIMouse2);
		if (FAILED(hr))
		{
			return false;
		}

		// 協調レベルの設定
		hr = m_dimouse->SetCooperativeLevel(hwnd, DISCL_FOREGROUND | DISCL_NONEXCLUSIVE);
		if (FAILED(hr))
		{
			return false;
		}

		// デバイスの設定
		DIPROPDWORD diprop;
		diprop.diph.dwSize = sizeof(diprop);
		diprop.diph.dwHeaderSize = sizeof(diprop.diph);
		diprop.diph.dwObj = 0;
		diprop.diph.dwHow = DIPH_DEVICE;
		diprop.dwData = DIPROPAXISMODE_REL;							// 相対値モード
		m_dimouse->SetProperty(DIPROP_AXISMODE, &diprop.diph);		// 軸モードの設定


		DIPROPRANGE diprg;
		diprg.diph.dwSize = sizeof(diprg);
		diprg.diph.dwHeaderSize = sizeof(diprg.diph);
		diprg.diph.dwObj = DIJOFS_X;
		diprg.diph.dwHow = DIPH_BYOFFSET;
		diprg.lMin = 0;
		diprg.lMax = width - 1;

		m_dimouse->SetProperty(DIPROP_RANGE, &diprg.diph);		// Ｘ方向の範囲を指定
		diprg.diph.dwObj = DIJOFS_Y;
		diprg.diph.dwHow = DIPH_BYOFFSET;
		diprg.lMin = 0;
		diprg.lMax = height - 1;
		m_dimouse->SetProperty(DIPROP_RANGE, &diprg.diph);	// Ｙ方向の範囲を指定

		m_hwnd = hwnd;

		m_height = height;
		m_width = width;

		return true;
	}

	/// <summary>
	/// 終了処理
	/// </summary>
	void MouseInput::Uninit()
	{

		if (m_dimouse != nullptr) {
			m_dimouse->Release();
		}
		if (m_dinput != nullptr) {
			m_dinput->Release();
		}
	}

	/// <summary>
	/// マウス情報を更新
	/// </summary>
	void MouseInput::Update()
	{
		HRESULT	hr;

		DIMOUSESTATE2		mouseStateOld = m_MouseState;

		GetCursorPos(&m_MousePoint);
		ScreenToClient(m_hwnd, &m_MousePoint);

		// デバイスの認識
		hr = m_dimouse->Acquire();

		hr = m_dimouse->GetDeviceState(sizeof(m_MouseState), &m_MouseState);
		if (SUCCEEDED(hr)) {
			for (int cnt = 0; cnt < 8; cnt++)
			{
				m_MouseStateTrigger.rgbButtons[cnt] = ((mouseStateOld.rgbButtons[cnt] ^ m_MouseState.rgbButtons[cnt]) & m_MouseState.rgbButtons[cnt]);
			}
		}
		else {
			if (hr == DIERR_INPUTLOST) {
				// デバイスの認識
				hr = m_dimouse->Acquire();
			}
		}
	}

	/// <summary>
	/// 現在のマウスのX座標を返す
	/// </summary>
	/// <returns></returns>
	int MouseInput::GetMousePosX()
	{
		return m_MousePoint.x;
	}

	/// <summary>
	/// 現在のマウスのY座標を返す
	/// </summary>
	/// <returns></returns>
	int MouseInput::GetMousePosY()
	{
		return m_MousePoint.y;
	}

	/// <summary>
	/// 前フレームからの相対マウス移動量をX座標で返す
	/// </summary>
	/// <returns></returns>
	long MouseInput::GetMouseDeltaX()
	{
		return m_MouseState.lX;
	}

	/// <summary>
	/// 前フレームからの相対マウス移動量をY座標で返す
	/// </summary>
	/// <returns></returns>
	long MouseInput::GetMouseDeltaY()
	{
		return m_MouseState.lY;
	}

	/// <summary>
	/// 左クリックが押されているかを取得
	/// </summary>
	/// <returns></returns>
	bool MouseInput::GetMouseLeftButtonCheck()
	{
		if (m_MouseState.rgbButtons[0] & 0x80)
		{
			return true;
		}
		else
		{
			return false;
		}
	}

	/// <summary>
	/// 右クリックが押されているかを取得
	/// </summary>
	/// <returns></returns>
	bool MouseInput::GetMouseRightButtonCheck()
	{
		if (m_MouseState.rgbButtons[1] & 0x80)
		{
			return true;
		}
		else
		{
			return false;
		}
	}

	/// <summary>
	/// マウスホイールが押されているかを取得
	/// </summary>
	/// <returns></returns>
	bool MouseInput::GetMouseWheelButtonCheck()
	{
		if (m_MouseState.rgbButtons[2] & 0x80)
		{
			return true;
		}
		else {
			return false;
		}
	}

	/// <summary>
	/// マウスの左クリックが押された瞬間かどうかを取得
	/// </summary>
	/// <returns></returns>
	bool MouseInput::GetMouseLeftButtonTrigger()
	{
		if (m_MouseStateTrigger.rgbButtons[0] & 0x80)
		{
			return true;
		}
		else {
			return false;
		}
	}

	/// <summary>
	/// マウスの右クリックが押された瞬間かどうかを取得
	/// </summary>
	/// <returns></returns>
	bool MouseInput::GetMouseRightButtonTrigger()
	{
		if (m_MouseStateTrigger.rgbButtons[1] & 0x80)
		{
			return true;
		}
		else {
			return false;
		}
	}

	/// <summary>
	/// マウスのホイールが押された瞬間かどうかを取得
	/// </summary>
	/// <returns></returns>
	bool MouseInput::GetMouseWheelButtonTrigger()
	{
		if (m_MouseStateTrigger.rgbButtons[2] & 0x80)
		{
			return true;
		}
		else {
			return false;
		}
	}

	/// <summary>
	/// マウスカーソルを画面中央にセット
	/// </summary>
	void MouseInput::SetCursorPosition()
	{

		int x = GetSystemMetrics(SM_CXSCREEN);
		int y = GetSystemMetrics(SM_CYSCREEN);
		SetForegroundWindow(m_hwnd);
		SetActiveWindow(m_hwnd);
		SetFocus(m_hwnd);
		SetCursorPos(x / 2, y / 2);
	}

}
