#pragma once
#include <memory>
#include <string>
#include "UI.h"
#include "System/Sprite.h"

namespace UIs
{
	/// <summary>
	/// 画像1枚を表示するUI
	/// 位置・大きさ・回転はSRTで決める(UIの基底クラスを参照)
	///   例: SRT srt; srt.scale = Vector3(400, 200, 1); srt.pos = Vector3(0, -150, 0);
	/// </summary>
	class Image :public System::UI::UI
	{
	private:
		std::unique_ptr<Sprite> m_sprite;
		Color m_color = Color(1.0f, 1.0f, 1.0f, 1.0f);			//	乗算色。aが不透明度
		std::string m_texturePath;									//	いま読み込んである画像(同じパスなら読み直さない)
		Color m_appliedColor = Color(-1.0f, -1.0f, -1.0f, -1.0f);	//	マテリアルへ反映済みの色(変わったときだけ更新するため)

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;

	public:
		Image() = default;
		~Image() = default;

		/// <summary>
		/// 表示する画像を読み込む(同じパスなら何もしないので、毎フレーム呼んでもよい。AddUIの後に呼ぶ。読み込みに失敗するとデバッグ時はSprite側のassertで止まる)
		/// </summary>
		/// <param name="_texturePath">例: "Asset/Texture/title.png"</param>
		void SetTexture(const std::string& _texturePath);

		void SetColor(const Color& _color) { m_color = _color; }
		void SetOpacity(float _opacity) { m_color.w = _opacity; }
		Color GetColor() const { return m_color; }
	};
}
