#pragma once
#include <memory>
#include <string>
#include "UI.h"
#include "System/Sprite.h"

namespace UIs
{
	/// <summary>
	/// 文字を表示するUI(1行)
	/// SetText()で、文字をWindowsのフォントで画像にして、テクスチャとして描く(日本語も表示できる。画像ファイルは要らない)
	///   位置: SRTのpos(画面中央からのずれ。文字全体の中心がそこに来る)
	///   大きさ: SetText()の文字の高さで決まる。SRTのscaleは拡大率(1で等倍)
	/// </summary>
	class Text :public System::UI::UI
	{
	private:
		static constexpr float SHADOW_OFFSET = 3.0f;	//	影をずらす距離(ピクセル)

		std::unique_ptr<Sprite> m_sprite;
		int m_width = 0;		//	文字の画像の幅(ピクセル)
		int m_height = 0;		//	文字の画像の高さ(ピクセル)
		Color m_color = Color(1.0f, 1.0f, 1.0f, 1.0f);

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;

		//	指定した色で、_offset だけずらして描く
		void DrawSprite(const Color& _color, float _offset);

	public:
		Text() = default;
		~Text() = default;

		/// <summary>
		/// 表示する文字を設定する(画像を作り直すので、毎フレームは呼ばない)
		/// </summary>
		/// <param name="_text">表示する文字(L"..." の形で渡す)</param>
		/// <param name="_fontHeight">文字の高さ(ピクセル)</param>
		void SetText(const std::wstring& _text, int _fontHeight);

		void SetColor(const Color& _color) { m_color = _color; }
	};
}
