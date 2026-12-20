#pragma once

/**
 * @file ScreenFade.h
 * @brief 画面全体に黒い板を重ねて、フェードイン・フェードアウトを描く
 */

#include <memory>
#include "System/Sprite.h"
#include "System/Shader.h"

namespace Scenes
{
	/// <summary>
	/// フェード用の黒い板。濃さ(0=見えない、1=真っ黒)を渡して描くだけで、時間の管理はSceneManagerがする
	///
	/// ロードシーンと同じく、別のスレッドで読み込み中にも描くので、自分専用の画像とシェーダーを使う
	/// </summary>
	class ScreenFade
	{
	private:
		//	Spriteには画像が必要なので、小さい白画像を借りる(色はシェーダー側で決めるので、画像の中身は使わない)
		static constexpr const char* TEXTURE_PATH = "Asset/Texture/Loading/Bar.png";

		Shader m_shader;
		std::unique_ptr<Sprite> m_panel;

	public:
		void Init();				//	素材を読み込む(起動時に1回。Rendererの初期化の後)
		void Uninit();				//	素材を手放す(Rendererの終了処理の前)
		void Draw(float _alpha);	//	画面いっぱいに、指定の濃さの黒を重ねる
	};
}
