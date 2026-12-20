#pragma once

/**
 * @file LoadScene.h
 * @brief 次のシーンを裏で初期化している間に表示するロードシーン
 */

#include <memory>
#include "System/Sprite.h"
#include "System/Shader.h"

namespace Scenes
{
	/// <summary>
	/// ロードシーン。シーンを切り替えるときに、SceneManagerが必ず経由する
	///
	/// ほかのシーンと違い、System::Scene::Scene を継承しない。
	/// このシーンが動いている間、別のスレッドで次のシーンの Init が走っているので、
	/// 共有している物(ShaderManager・MeshManager・ポストエフェクトなど)に触れないよう、
	/// 自分専用の画像とシェーダーだけで描く。
	///
	/// 素材は起動時に1回だけ読み込む(切り替えのたびには読み込まない)
	/// </summary>
	class LoadScene
	{
	private:
		static constexpr const char* BACKGROUND_PATH = "Asset/Texture/Loading/NowLoading.png";	//	背景(16:9)
		static constexpr const char* BAR_PATH = "Asset/Texture/Loading/Bar.png";				//	動くバー(白一色)

		//	バーが往復する位置と大きさ(背景画像 1280x720 の中の座標)
		static constexpr float BAR_LEFT = 700.0f;
		static constexpr float BAR_RIGHT = 1210.0f;
		static constexpr float BAR_Y = 694.0f;
		static constexpr float BAR_WIDTH = 120.0f;
		static constexpr float BAR_HEIGHT = 8.0f;
		static constexpr float BAR_SPEED = 3.0f;	//	往復の速さ

		Shader m_shader;	//	専用のシェーダー(Spriteの共用シェーダーは、読み込み側が作り直すことがあるので使わない)
		std::unique_ptr<Sprite> m_background;
		std::unique_ptr<Sprite> m_bar;
		float m_time = 0.0f;	//	このシーンに入ってからの時間(秒)

	public:
		void Init();					//	素材を読み込む(起動時に1回。Rendererの初期化の後)
		void Uninit();					//	素材を手放す(Rendererの終了処理の前)
		void Enter();					//	ロードシーンに入るたびに呼ぶ(演出を最初に戻す)
		void Update(float _deltaTime);	//	毎フレームの更新
		void Draw();					//	画面いっぱいに描く
	};
}
