#pragma once
#include"System/KeyboardInput.h"
#include"System/ControllerInput.h"
namespace System
{
	namespace Input
	{

		/// <summary>
		/// インプット情報をまとめるシングルトンマネージャー
		/// </summary>
		class InputManager
		{
		private:
			System::Input::KeyboardInput m_keyboardInput;
			System::Input::ControllerInput m_controllerInput;

	

		public:
			InputManager() = default;
			~InputManager();

			static InputManager& GetInstance();

			void Update();

			KeyboardInput& GetKeyBoradInput();
			ControllerInput& GetControllerInput();


		};
	}
}


