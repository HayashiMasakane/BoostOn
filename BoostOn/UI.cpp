#include "UI.h"
#include "Application.h"

namespace System::UI
{
	/// <summary>
	/// UIの初期化。派生UIの初期化を書く
	/// </summary>
	void UI::Init()
	{
		OnInit();
	}

	/// <summary>
	/// UIの終了処理。派生UIの終了処理を書く
	/// </summary>
	void UI::Uninit()
	{
		OnUninit();
	}

	/// <summary>
	/// UIの更新。派生UIの更新を書く
	/// </summary>
	void UI::Update(const std::uint64_t& _deltaTime)
	{
		OnUpdate(_deltaTime);
	}

	/// <summary>
	/// UIの描画。派生UIの描画を書く
	/// </summary>
	void UI::Draw()
	{
		OnDraw();
	}

	/// <summary>
	/// 画面中央を原点にしたposを、画面左上が原点のピクセル座標にして返す
	/// </summary>
	SRT UI::GetScreenSRT() const
	{
		SRT screenSrt = m_srt;
		screenSrt.pos.x += static_cast<float>(Application::GetWidth()) * 0.5f;
		screenSrt.pos.y += static_cast<float>(Application::GetHeight()) * 0.5f;
		screenSrt.pos.z = 0.0f;
		return screenSrt;
	}

	void UI::SetSRT(SRT _srt)
	{
		m_srt = _srt;
	}

	SRT UI::GetSRT()
	{
		return m_srt;
	}
}
