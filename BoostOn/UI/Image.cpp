#include "UI/Image.h"

namespace UIs
{
	void Image::OnInit()
	{

	}

	void Image::OnUninit()
	{
		m_sprite.reset();
	}

	void Image::OnUpdate(const std::uint64_t& _deltaTime)
	{

	}

	/// <summary>
	/// 画像を描画する
	/// 板は1x1で作ってあるので、SRTのscaleがそのまま画面上の大きさ(ピクセル)になる
	/// </summary>
	void Image::OnDraw()
	{
		if (!m_sprite)
		{
			return;
		}

		//	色・不透明度が変わったときだけマテリアルへ反映する(シェーダーはDiffuseを乗算する)
		if (m_color != m_appliedColor)
		{
			MATERIAL mtrl;
			mtrl.Ambient = Color(0, 0, 0, 0);
			mtrl.Diffuse = m_color;
			mtrl.Emission = Color(0, 0, 0, 0);
			mtrl.Specular = Color(0, 0, 0, 0);
			mtrl.Shiness = 0;
			mtrl.TextureEnable = TRUE;
			m_sprite->ModifyMtrl(mtrl);
			m_appliedColor = m_color;
		}

		//	Draw(Matrix4x4)は2D用の射影も設定する。SRTのpivotもこの行列に含まれる
		m_sprite->Draw(GetScreenSRT().GetMatrix());
	}

	void Image::SetTexture(const std::string& _texturePath)
	{
		if (m_sprite && _texturePath == m_texturePath)
		{
			return;
		}
		m_texturePath = _texturePath;

		//	板は1x1で作り、実際の大きさは描画時にscaleで拡大する(TitleSceneと同じ使い方)
		m_sprite = std::make_unique<Sprite>(1, 1, _texturePath);
		m_appliedColor = Color(-1.0f, -1.0f, -1.0f, -1.0f);
	}
}
