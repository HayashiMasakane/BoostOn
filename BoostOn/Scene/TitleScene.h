#pragma once
#include "System/Scene.h"
#include "System/RouteFile.h"
#include "System/RoutePlayback.h"
#include "GameObject/Player.h"
#include "GameObject/Ground.h"
#include <memory>

namespace Effects
{
	class GroundDust;
}

namespace UIs
{
	class Image;
}

namespace UIGroups
{
	class Grid;
}

namespace Scenes
{
	/// <summary>
	/// タイトル画面
	///
	/// 流れ:
	///   1. プレイヤーのモデルが、ルートエディタで作ったルート(Data/Route/Title.csv)に沿って、まっすぐ画面の奥から近づいてくる
	///      (ファイルが無いときは、組み込みのルートを使う)
	///      最後に1回だけドリフトして直角に曲がり、滑りながら最後の点で止まる
	///   2. ルートの最後の点に着いて止まったら、ロゴとメニューを出す。それまでは、メニューは操作できない
	///
	/// カメラはルートの最後の点の少し先に固定し、近づいてくる車を正面から見る。
	/// 3Dで見せるので、以前の背景画像(全画面のSprite)は使わない。
	///
	/// 操作(メニューが出てから): W/Sでメニューを選び、Space または Enter で決定する
	///   START : GameStage01へ移る
	///   QUIT  : ゲームを終了する
	/// </summary>
	class TitleScene :public System::Scene::Scene
	{
	private:
		//	近づいてくる演出に使うルートのファイル名(Data/Route/ の下。ルートエディタで、この名前で保存する)
		static constexpr const char* ROUTE_FILE = "Data/Route/Title.csv";

		//	カメラの位置(ルートの最後の点を基準にする)
		//	最後の点から、車の進行方向へこの距離だけ先・横へこの距離・この高さに置き、最後の点を見る
		static constexpr float CAMERA_FORWARD = 140.0f;
		static constexpr float CAMERA_SIDE = 55.0f;
		static constexpr float CAMERA_HEIGHT = 28.0f;
		static constexpr float CAMERA_LOOK_HEIGHT = 8.0f;	//	見る点の高さ(車の中心あたり)

		//	メニューを置く位置(画面中央からのずれ。+Xが右)
		static constexpr float MENU_OFFSET_X = 380.0f;

		//	ロゴ(タイトル名)の位置と上下の揺れ
		static constexpr float LOGO_BASE_Y = -170.0f;		//	揺れの中心(画面中央からのずれ。+Yが下)
		static constexpr float LOGO_FLOAT_HEIGHT = 12.0f;	//	中心から上下に動く幅(ピクセル)
		static constexpr float LOGO_FLOAT_PERIOD = 2.4f;	//	1往復にかける時間(秒)

		//	曲がり方の調整値は System/RoutePlayback.h
		static constexpr float DRIFT_SMOKE_RATE = 300.0f;	//	ドリフト中に出す煙の量(1秒あたりの粒の数)

		Effects::GroundDust* m_pDriftSmoke = nullptr;	//	ドリフトの煙(EffectManagerが所有)

		GameObjects::Player* m_pPlayer = nullptr;	//	近づいてくる車(実体はGameObjectManagerが所有。OnUninitでnullptrに戻す)
		GameObjects::Ground* m_pGround = nullptr;	//	地面
		System::RoutePlayback m_playback;			//	ルートから車の位置と向きを計算する
		bool m_isArrived = false;					//	ルートの最後に着いて、ロゴとメニューを出したか

		UIGroups::Grid* m_pMenu = nullptr;			//	メニュー(UIManagerが所有する。着いてから作る。OnUninitでnullptrに戻す)

		UIs::Image* m_pLogo = nullptr;				//	ロゴ(UIManagerが所有する。着いてから作る。OnUninitでnullptrに戻す)
		float m_logoTime = 0.0f;					//	ロゴの揺れの、1往復の中の経過時間(秒)

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate()override;
		void OnDraw()override;

		//	ルートを読み込む(ファイルが無い・読めないときは、組み込みのルート)
		static System::RouteFile::Route LoadRoute();

		//	プレイヤー・地面・カメラを用意する
		void InitScene3D(const System::RouteFile::Route& _route);

		//	車が地面より下に落ちないようにする(毎フレーム。着いて止まったあとも必要)
		void KeepPlayerOnGround();

		//	ルートから計算した動きで車を走らせる(毎フレーム)。着いたら、ロゴとメニューを出す
		void UpdateApproach();

		//	道路の両側に街灯を並べ、足元を照らすライトを置く
		void PlaceStreetLights(const Vector3& _lastPos, float _yawDegrees);

		//	計算した姿勢を、車と煙に反映する
		void ApplyPose();

		//	ロゴとメニューを作る(着いたときに1回だけ)
		void CreateTitleUI();

		//	ロゴを上下に揺らす(毎フレーム)
		void UpdateLogoFloat();

		//	選ばれているメニューを実行する
		void DecideMenu();

	public:
		TitleScene() = default;
		~TitleScene() = default;
	};

}
