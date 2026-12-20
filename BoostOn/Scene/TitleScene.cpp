#include "Scene/TitleScene.h"
#include "System/InputManager.h"
#include "System/MeshManager.h"
#include "System/Shader.h"
#include "System/FPS.h"
#include "UI/Image.h"
#include "UI/Button.h"
#include "GameObject/StreetLight.h"
#include "Effect/GroundDust.h"
#include "System/SpotLight.h"
#include "System/BGM.h"
#include <algorithm>
#include <string>
#include "Group/Grid.h"
#include <cmath>
#include <iostream>
#include <Windows.h>

namespace Scenes
{
	namespace
	{
		//	Y軸回転(度。0度が+Z)に対応する、水平な単位ベクトル
		Vector3 DirectionFromYaw(float _yawDegrees)
		{
			const float yaw = _yawDegrees * DEG_TO_RAD;
			return Vector3(std::sin(yaw), 0.0f, std::cos(yaw));
		}
	}

	void TitleScene::OnInit()
	{
		m_isArrived = false;
		m_logoTime = 0.0f;

		//	タイトルの曲(ステージと同じ曲)。シーンを切り替えると、SoundManagerが止める
		BGM* pBgm = GetSoundManager().AddSound<BGM>("TitleBGM");
		if (pBgm->Load("Asset/Sound/BGM.mp3"))
		{
			pBgm->Start();
		}

		//	デバッグ用の見た目(地面の当たり判定の赤い線など)は、タイトルでは出さない
		GetGameObjectManager().SetDebugDraw(false);

		const System::RouteFile::Route route = LoadRoute();
		InitScene3D(route);

		//	ロゴとメニューは、車が着いてから出す(UpdateApproach → CreateTitleUI)
	}

	void TitleScene::OnUninit()
	{
		m_pMenu = nullptr;
		m_pLogo = nullptr;
		m_pPlayer = nullptr;
		m_pGround = nullptr;
		m_pDriftSmoke = nullptr;
	}

	/// <summary>
	/// ルートを読み込む。ファイルが無い・読めないときは、組み込みのルート(奥から、少し曲がって近づく)
	/// </summary>
	System::RouteFile::Route TitleScene::LoadRoute()
	{
		System::RouteFile::Route route;
		if (System::RouteFile::Load(ROUTE_FILE, route) && route.points.size() >= 2)
		{
			route.isLoop = false;	//	周回にすると、止まらずに走り続けて、着いたことにならない
			return route;
		}

		std::cout << "[TitleScene] " << ROUTE_FILE << " not found. Using the built-in route." << std::endl;

		route = System::RouteFile::Route();
		//	まっすぐ近づいて、corner で直角に曲がり、end まで滑って止まる
		System::RouteFile::Point p0;
		p0.x = -15.0f; p0.z = -1500.0f; p0.speed = 320.0f;
		System::RouteFile::Point p1;
		p1.x = 25.0f; p1.z = -700.0f; p1.speed = 300.0f;
		System::RouteFile::Point corner;
		corner.x = 25.0f; corner.z = 0.0f; corner.speed = 300.0f; corner.drift = true;
		System::RouteFile::Point end;
		end.x = 0.0f; end.z = 0.0f; end.speed = 0.0f;
		route.points = { p0, p1, corner, end };
		return route;
	}

	/// <summary>
	/// プレイヤー・地面・カメラを用意する
	/// </summary>
	void TitleScene::InitScene3D(const System::RouteFile::Route& _route)
	{
		//	シェーダ(ほかのシーンと同じ)。入り直したときは登録済みなので、登録し直さない
		if (!ShaderManager::Contains("Shader3D"))
		{
			std::unique_ptr<Shader> shader = std::make_unique<Shader>();
			shader->Create("shader/toonVS.hlsl", "shader/toonPS.hlsl");
			ShaderManager::Register<Shader>("Shader3D", std::move(shader));
		}

		m_pGround = GetGameObjectManager().AddGameObject<GameObjects::Ground>("Ground");
		if (m_pGround)
		{
			m_pGround->Expand(20000.0f, 10.0f);	//	カメラから見える奥まで地面があるようにする
			m_pGround->SetSurface("shader/titleRoadPS.hlsl", "Asset/Texture/Road/TitleRoad.png");

			//	道路が、曲がる前の進行方向に沿って車の止まる所を通るように置く
			const int endIndex = static_cast<int>(_route.points.size()) - 1;
			SRT groundSrt = m_pGround->GetSRT();
			groundSrt.pos = Vector3(_route.points[endIndex].x, 0.0f, _route.points[endIndex].z);
			groundSrt.rot.y = System::RoutePlayback::GetViewYawDegrees(_route) * DEG_TO_RAD;
			m_pGround->SetSRT(groundSrt);
		}

		m_pPlayer = GetGameObjectManager().AddGameObject<GameObjects::Player>("TitlePlayer");

		m_playback.SetRoute(_route);

		//	先頭の点に、走り出しの向きで置く
		if (m_pPlayer)
		{
			const System::RoutePlayback::Pose& start = m_playback.GetPose();
			SRT srt = m_pPlayer->GetSRT();
			srt.pos = start.position;
			srt.rot = Vector3(0.0f, start.yaw, 0.0f);
			srt.scale = Vector3(1.0f, 1.0f, 1.0f);
			m_pPlayer->SetSRT(srt);
			m_pPlayer->ResetMotion(start.yaw);
			m_pPlayer->SetFrozen(true);	//	走りはルートから計算する(UpdateApproach)
		}

		//	ドリフトの煙(ドリフトに入るまでは出さない)
		m_pDriftSmoke = GetEffectManager().AddEffect<Effects::GroundDust>("TitleDriftSmoke");
		if (m_pDriftSmoke)
		{
			m_pDriftSmoke->SetColor(Color(0.85f, 0.85f, 0.9f, 0.4f));
			m_pDriftSmoke->SetSpawnRate(0.0f);
			if (m_pPlayer)
			{
				m_pPlayer->SetGroundDust(m_pDriftSmoke);
			}
		}

		//	カメラ: 最後の点の少し先(進行方向)の斜めから、最後の点を見る。近づいてくる車が正面に見える
		const int lastIndex = static_cast<int>(_route.points.size()) - 1;
		const System::RouteFile::Point& last = _route.points[lastIndex];
		const float lastYawDegrees = System::RoutePlayback::GetViewYawDegrees(_route);
		const Vector3 forward = DirectionFromYaw(lastYawDegrees);
		const Vector3 right = DirectionFromYaw(lastYawDegrees + 90.0f);

		const Vector3 lastPos(last.x, 0.0f, last.z);
		GetCamera().SetPosition(lastPos + forward * CAMERA_FORWARD + right * CAMERA_SIDE + Vector3(0.0f, CAMERA_HEIGHT, 0.0f));
		GetCamera().SetLookat(lastPos + Vector3(0.0f, CAMERA_LOOK_HEIGHT, 0.0f));

		PlaceStreetLights(lastPos, lastYawDegrees);
	}

	void TitleScene::OnUpdate()
	{
		//	着いたあとも、車が地面を突き抜けて落ちないように、毎フレーム地面に押さえる
		KeepPlayerOnGround();

		if (!m_isArrived)
		{
			UpdateApproach();
			return;
		}

		UpdateLogoFloat();

		//	メニューの選択移動(W/S)はGridが行う。決定だけ、ここで見る
		System::Input::KeyboardInput& keyboard = System::Input::InputManager::GetInstance().GetKeyBoradInput();
		if (keyboard.GetKeyTrigger(VK_SPACE) || keyboard.GetKeyTrigger(VK_RETURN))
		{
			DecideMenu();
		}
	}

	/// <summary>
	/// 車が地面より下に落ちないようにする(平らな地面)
	/// </summary>
	void TitleScene::KeepPlayerOnGround()
	{
		if (m_pPlayer == nullptr || m_pGround == nullptr)
		{
			return;
		}

		SRT srt = m_pPlayer->GetSRT();
		const float groundY = m_pGround->GetHeight2(srt.pos);
		if (srt.pos.y < groundY)
		{
			srt.pos.y = groundY;
			m_pPlayer->SetSRT(srt);
			m_pPlayer->SetVerticalSpeed(0.0f);
		}
	}

	/// <summary>
	/// ルートから計算した位置と向きで車を動かす。最後の点に着いたら、ロゴとメニューを出す
	/// (車の通常の動きは止めてある。曲がり方は RoutePlayback が決めるので、ルートエディタの確認と同じ動きになる)
	/// </summary>
	void TitleScene::UpdateApproach()
	{
		if (m_pPlayer != nullptr)
		{
			m_playback.Update(System::FPS::GetDeltaSeconds());
			ApplyPose();
			if (!m_playback.GetPose().isFinished)
			{
				return;
			}
		}

		//	車を作れなかったときも、メニューが使えないままにならないようにする
		m_isArrived = true;
		if (m_pDriftSmoke)
		{
			m_pDriftSmoke->SetSpawnRate(0.0f);
		}
		CreateTitleUI();
	}

	/// <summary>
	/// 計算した姿勢を車と煙に反映する(高さは今のまま。地面には KeepPlayerOnGround で押さえる)
	/// </summary>
	void TitleScene::ApplyPose()
	{
		const System::RoutePlayback::Pose& pose = m_playback.GetPose();

		if (m_pDriftSmoke)
		{
			m_pDriftSmoke->SetSpawnRate(pose.isDrifting ? DRIFT_SMOKE_RATE : 0.0f);
		}

		SRT srt = m_pPlayer->GetSRT();
		srt.pos.x = pose.position.x;
		srt.pos.z = pose.position.z;
		srt.rot.y = pose.yaw;
		srt.rot.z = pose.roll;
		m_pPlayer->SetSRT(srt);
		m_pPlayer->RefreshEffects();
	}

	/// <summary>
	/// 道路の両側に街灯を並べ、車の止まる所の近くは足元を照らすライトも置く
	/// </summary>
	void TitleScene::PlaceStreetLights(const Vector3& _lastPos, float _yawDegrees)
	{
		constexpr float SIDE = 96.0f;		//	道の中心から街灯までの距離
		constexpr float SCALE = 3.5f;		//	モデルは高さ約19と小さいので拡大する
		constexpr float ARM = 15.0f;		//	柱から灯りまでの長さ(拡大後)
		constexpr float INTERVAL = 220.0f;	//	街灯の間隔
		constexpr float FIRST = -60.0f;		//	一番手前の街灯の位置(最後の点から進行方向へ。-は奥)
		constexpr int COUNT = 7;			//	片側の本数
		constexpr int LIT_COUNT = 3;		//	片側でライトを置く本数(手前から)

		const Vector3 forward = DirectionFromYaw(_yawDegrees);
		const Vector3 right = DirectionFromYaw(_yawDegrees + 90.0f);

		for (int i = 0; i < COUNT; i++)
		{
			for (int side = 0; side < 2; side++)
			{
				const float sign = (side == 0) ? -1.0f : 1.0f;
				const Vector3 pos = _lastPos + forward * (FIRST - INTERVAL * i) + right * (SIDE * sign);
				const std::string name = "TitleLamp_" + std::to_string(i) + "_" + std::to_string(side);

				if (auto* pLamp = GetGameObjectManager().AddGameObject<GameObjects::StreetLight>(name))
				{
					SRT srt = pLamp->GetSRT();
					srt.pos = pos + Vector3(0.0f, SCALE, 0.0f);	//	モデルの下端は原点より1だけ下
					srt.scale = Vector3(SCALE, SCALE, SCALE);
					//	灯りの腕(モデルの-Z側)が道の側を向くように、左右で向きを変える
					srt.rot = Vector3(0.0f, (_yawDegrees + (side == 0 ? -90.0f : 90.0f)) * DEG_TO_RAD, 0.0f);
					pLamp->SetSRT(srt);
				}

				if (i >= LIT_COUNT)
				{
					continue;
				}
				GetLightManager().AddLight<System::Light::SpotLight>(name);
				if (auto* pLight = GetLightManager().GetLight<System::Light::SpotLight>(name))
				{
					SRT srt = pLight->GetSRT();
					srt.pos = pos - right * (sign * ARM) + Vector3(0.0f, 62.0f, 0.0f);
					srt.rot = Vector3(90.0f * DEG_TO_RAD, 0.0f, 0.0f);	//	真下
					pLight->SetSRT(srt);
					pLight->SetRange(220.0f);
					pLight->SetAngle(DirectX::XMConvertToRadians(55.0f));
					pLight->SetDiffuse(Color(1.6f, 1.15f, 0.6f, 1.0f));
				}
			}
		}
	}

	/// <summary>
	/// ロゴとメニューを作る(着いたときに1回だけ)
	/// </summary>
	void TitleScene::CreateTitleUI()
	{
		//	UIの位置は、画面中央からのずれ(ピクセル)。+Xが右、+Yが下

		//	ロゴ
		GetUIManager().AddUI<UIs::Image>("Logo");
		m_pLogo = GetUIManager().GetUI<UIs::Image>("Logo");
		if (m_pLogo)
		{
			m_pLogo->SetTexture("Asset/Texture/Title/Logo.png");
			SRT logoSrt;
			logoSrt.pos = Vector3(0.0f, LOGO_BASE_Y, 0.0f);
			logoSrt.scale = Vector3(800.0f, 200.0f, 1.0f);
			m_pLogo->SetSRT(logoSrt);
		}

		//	メニュー(1列。追加した順に上から並ぶ。最初に追加したSTARTが選ばれた状態で始まる)
		GetUIManager().AddUI<UIGroups::Grid>("Menu");
		m_pMenu = GetUIManager().GetUI<UIGroups::Grid>("Menu");
		if (m_pMenu)
		{
			m_pMenu->SetColumns(1);
			m_pMenu->SetCellSize(Vector2(320.0f, 80.0f));
			m_pMenu->SetSpacing(Vector2(0.0f, 24.0f));
			SRT menuSrt;
			menuSrt.pos = Vector3(MENU_OFFSET_X, 120.0f, 0.0f);		//	格子全体の中心(車が画面の中央に止まるので、右へ寄せて重ならないようにする)
			m_pMenu->SetSRT(menuSrt);

			//	名前をつけて追加する(追加した順に上から並ぶ。名前は、DecideMenuで選ばれている項目を見分けるのに使う)
			auto* pStart = m_pMenu->Add<UIs::Button>("Start");
			pStart->SetTexture("Asset/Texture/Title/ButtonSTART.png");

			auto* pQuit = m_pMenu->Add<UIs::Button>("Quit");
			pQuit->SetTexture("Asset/Texture/Title/ButtonQUIT.png");
		}
	}

	/// <summary>
	/// ロゴを、基準の位置からのオフセット(サイン波)で上下に揺らす
	/// </summary>
	void TitleScene::UpdateLogoFloat()
	{
		if (m_pLogo == nullptr)
		{
			return;
		}

		//	1往復したら0へ戻す(長く置いても、時間の値が大きくなり続けないようにする)
		m_logoTime = std::fmod(m_logoTime + System::FPS::GetDeltaSeconds(), LOGO_FLOAT_PERIOD);
		const float offsetY = LOGO_FLOAT_HEIGHT * std::sin(m_logoTime / LOGO_FLOAT_PERIOD * DirectX::XM_2PI);

		SRT srt = m_pLogo->GetSRT();
		srt.pos.y = LOGO_BASE_Y + offsetY;
		m_pLogo->SetSRT(srt);
	}

	void TitleScene::OnDraw()
	{
		//	3Dの車・地面は、GameObjectManagerが描く。ここで描くものは無い
	}

	/// <summary>
	/// 選ばれているメニューを実行する
	/// </summary>
	void TitleScene::DecideMenu()
	{
		if (m_pMenu == nullptr)
		{
			return;
		}

		//	選ばれている項目を、CreateTitleUIで追加したときの名前で見分ける
		const std::string& selectedName = m_pMenu->GetSelectedName();

		if (selectedName == "Start")
		{
			Scene::ChangeScene("GameStage01");
		}
		else if (selectedName == "Quit")
		{
			//	メインループがWM_QUITを受け取って終了する
			PostQuitMessage(0);
		}
	}

}
