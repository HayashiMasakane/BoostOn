#pragma once
#include	<dinput.h>

#pragma comment(lib,"dinput8.lib")
#pragma comment(lib,"dxguid.lib")

namespace System
{
	namespace Input
	{
		/// <summary>
		/// キーボードの入力を見るシングルトンクラス
		/// </summary>
		class MouseInput
		{
		private:
			LPDIRECTINPUT8			m_dinput{};				// DirectInput8オブジェクト
			LPDIRECTINPUTDEVICE8	m_dimouse{};			// マウスデバイス
			DIMOUSESTATE2			m_MouseState{};			// マウスの状態
			DIMOUSESTATE2			m_MouseStateTrigger{};	// マウスの状態
			POINT					m_MousePoint{};			// マウス座標
			int						m_width{};				// マウスのＸ座標最大
			int						m_height{};				// マウスのＹ座標最大
			HWND					m_hwnd{};
			MouseInput() :m_dinput(nullptr), m_dimouse(nullptr) {
			}
			~MouseInput();

		public:
			MouseInput(const MouseInput&) = delete;
			MouseInput& operator=(const MouseInput&) = delete;
			MouseInput(MouseInput&&) = delete;
			MouseInput& operator=(MouseInput&&) = delete;

			static MouseInput& GetInstance();


			bool Init(HINSTANCE hInst, HWND hwnd, int width, int height);
			void Uninit();
			void Update();

			//	マウス情報を取得
			int GetMousePosX();
			int GetMousePosY();

			//	前フレームからの相対マウス移動量を取得(DIPROPAXISMODE_REL設定済み)
			long GetMouseDeltaX();
			long GetMouseDeltaY();

			bool GetMouseLeftButtonCheck();
			bool GetMouseRightButtonCheck();
			bool GetMouseWheelButtonCheck();

			bool GetMouseLeftButtonTrigger();
			bool GetMouseRightButtonTrigger();
			bool GetMouseWheelButtonTrigger();

			void SetCursorPosition();

		};


	}
}
