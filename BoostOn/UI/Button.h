#pragma once
#include <string>
#include "Input.h"
#include "UI/Image.h"

namespace UIs
{
	/// <summary>
	/// ボタン。自分が選ばれているかどうかしか知らない
	/// 見た目は画像1枚。選ばれている間は、少し大きくして明るくする
	/// 位置・大きさはSRTで決める(UIの基底クラスを参照)
	/// 押されたときの処理は持たない。シーン側が、決定キーを見て、Gridの選択中の番号から処理を決める
	/// </summary>
	class Button :public System::UI::Input
	{
	private:
		Image m_image;							//	見た目。UIManagerには登録せず、このボタンが持って描く

		Color m_normalColor = Color(0.6f, 0.6f, 0.6f, 1.0f);	//	選ばれていないときの乗算色(少し暗い)。aが不透明度
		Color m_selectedColor = Color(1.0f, 1.0f, 1.0f, 1.0f);	//	選ばれているときの乗算色
		float m_selectedScale = 1.1f;							//	選ばれているときの拡大率

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDecided()override;

	public:
		Button() = default;
		~Button() = default;

		/// <summary>
		/// ボタンの画像を読み込む(Grid::Addの後に呼ぶ)
		/// </summary>
		void SetTexture(const std::string& _texturePath);

		void SetNormalColor(const Color& _color) { m_normalColor = _color; }
		void SetSelectedColor(const Color& _color) { m_selectedColor = _color; }
		void SetSelectedScale(float _scale) { m_selectedScale = _scale; }
	};
}
