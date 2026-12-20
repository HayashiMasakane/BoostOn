#include "KeyboardInput.h"

namespace System::Input
{


	/// <summary>
	/// 更新処理
	/// 新しい入力情報を取得
	/// </summary>
	void KeyboardInput::Update()
	{
		//1フレーム前の入力を記録しておく
		for (int i = 0; i < 256; i++)
		{
			keyState_old[i] = keyState[i];
		}

		//キー入力を更新
		BOOL hr = GetKeyboardState(keyState);

	}

	/// <summary>
	/// キーボードが押されているか取得
	/// </summary>
	/// <param name="key"></param>
	/// <returns></returns>
	bool KeyboardInput::GetKeyPress(int key) //プレス
	{
		return keyState[key] & 0x80;
	}

	/// <summary>
	/// キーボードが押された瞬間かどうかを取得
	/// </summary>
	/// <param name="key"></param>
	/// <returns></returns>
	bool KeyboardInput::GetKeyTrigger(int key) //トリガー
	{
		return (keyState[key] & 0x80) && !(keyState_old[key] & 0x80);
	}

	/// <summary>
	/// キーボードのボタンを離した瞬間かどうかを取得
	/// </summary>
	/// <param name="key"></param>
	/// <returns></returns>
	bool KeyboardInput::GetKeyRelease(int key) //リリース
	{
		return !(keyState[key] & 0x80) && (keyState_old[key] & 0x80);
	}
}


