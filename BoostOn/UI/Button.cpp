#include "UI/Button.h"

namespace UIs
{
	void Button::OnInit()
	{
		m_image.Init();
	}

	void Button::OnUninit()
	{
		m_image.Uninit();
	}

	void Button::OnUpdate(const std::uint64_t& _deltaTime)
	{
		m_image.Update(_deltaTime);
	}

	/// <summary>
	/// 自分のSRTをもとに、選ばれているかどうかで大きさと色を変えて、画像を描く
	/// </summary>
	void Button::OnDraw()
	{
		SRT srt = GetSRT();
		if (IsSelected())
		{
			srt.scale.x *= m_selectedScale;
			srt.scale.y *= m_selectedScale;
		}

		m_image.SetSRT(srt);
		m_image.SetColor(IsSelected() ? m_selectedColor : m_normalColor);
		m_image.Draw();
	}

	/// <summary>
	/// 決定されたとき。処理はシーン側が決めるので、ここでは何もしない
	/// (決定されたときの見た目の変化などを付けたくなったら、ここに書く)
	/// </summary>
	void Button::OnDecided()
	{

	}

	void Button::SetTexture(const std::string& _texturePath)
	{
		m_image.SetTexture(_texturePath);
	}
}
