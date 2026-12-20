#include "Scene/GameStage01.h"
#include"GameObject/MonitorObject.h"
#include<cfloat>
#include"System/CameraPositionManager.h"
#include"Scene/GameRulePanel.h"
#include "Scene/DriftResult.h"
#include<iostream>
#include<algorithm>
#include<limits>
#include"System/SceneManager.h"
#include"System/MeshManager.h"
#include"System/InputManager.h"
#include"System/imgui/imgui.h"
#include"System/DebugUI.h"
#include"System/Collision.h"
#include"System/CameraTuning.h"
#include"System/Beziercurve.h"
#include"System/FPS.h"
#include"System/BGM.h"
#include"System/PostProcess.h"


//	file関係
#include"System/LoadFile.h"
#include"System/StringConverter.h"

//	追加オブジェクト
#include"GameObject/Player.h"
#include"GameObject/Wall.h"
#include"Scene/DriftWallBrake.h"
#include"GameObject/Gool.h"
#include"GameObject/Tunnel.h"
#include"GameObject/SpeedArea.h"
#include"GameObject/Checkpoint.h"
#include"GameObject/StreetLight.h"
#include"System/StageFile.h"
#include"Effect/ShockWave.h"

//	UI
#include"UI/ResultPanel.h"


namespace Scenes
{
	void GameStage01::OnInit()
	{
		//	カメラの調整値(注視点のオフセットなど)を読み込む。ファイルが無ければ初期値のまま(オフセット0=これまで通り)
		System::Debug::CameraTuning::GetInstance().Load(System::Debug::CameraTuning::GetDefaultPath());

	//	System::PostProcess::SetPostEffect(System::PostProcess::PostEffect::Blur);

		//	サウンドの初期化
		{
			m_pBgm = GetSoundManager().AddSound<BGM>("StageBGM");
			if (m_pBgm->Load("Asset/Sound/BGM.mp3"))
			{
				m_pBgm->Start();
			}
		}


		// シェーダを生成
		//std::unique_ptr<Shader> shader{};
		//shader = std::make_unique<Shader>();
		//shader->Create(
		//	"shader/vertexLightingVS.hlsl",			// 頂点シェーダー
		//	"shader/vertexLightingPS.hlsl"			// ピクセルシェーダー
		//);
		//ShaderManager::Register<Shader>("Shader3D", std::move(shader));

		//	追従カメラの状態を最初に戻してから、距離・高さの曲線を設定する
		m_followCamera.Reset();

		//	カメラベジェ曲線初期化
		{
			//	カメラの距離感
			std::array<Vector3, 4> cameraBezierPoss;
			cameraBezierPoss[0] = Vector3(0.0f, 16.0f, 41.5f);
			cameraBezierPoss[1] = Vector3(0.0f, 16.0f, 41.5f);
			cameraBezierPoss[2] = Vector3(0.0f, 16.0f, 41.5f);
			cameraBezierPoss[3] = Vector3(0.0f, 16.0f, 41.5f);
			m_followCamera.DistanceCurve().SetPoints(cameraBezierPoss);


			cameraBezierPoss[0] = Vector3(0.0f, 0.0f, 45.0f);
			cameraBezierPoss[1] = Vector3(0.0f, 0.0f, 55.0f);
			cameraBezierPoss[2] = Vector3(0.0f, 0.0f, 60.0f);
			cameraBezierPoss[3] = Vector3(0.0f, 0.0f, 60.0f);
			m_cameraFovBezierCurve.SetPoints(cameraBezierPoss);
		}


		//	カメラの初期化
		{
			m_cameraScale = 13.0f;
		}

		//	リザルト表示の状態と、走行の記録を最初に戻す(シーンは使い回されるので、入り直すたびに戻す)
		{
			m_isResultShown = false;
			m_hasPatternStart = false;
			m_wasDrifting = false;
			m_driftSpeed = 0.0f;
			DriftResult::GetLast().Reset();
		}

		//	当たり判定系の初期化
		{
			m_slope.Reset();
		}


		//	オブジェクトの初期化
		{
			//	ファイルからステージ情報を入手
			//	列構成: ObjectId,Type,PosX,PosY,PosZ,RotX,RotY,RotZ,ScaleX,ScaleY,ScaleZ(PreviewModeUIのSaveと共通のフォーマット)
			System::FileLoad::CSVReader gameStageCSV;
			gameStageCSV.Load("Data/GameStage/Gamestage01.csv");

			std::vector<std::string> id = gameStageCSV.GetColumn(0);
			std::vector<std::string> type = gameStageCSV.GetColumn(1);
			std::vector<std::string> posX = gameStageCSV.GetColumn(2);
			std::vector<std::string> posY = gameStageCSV.GetColumn(3);
			std::vector<std::string> posZ = gameStageCSV.GetColumn(4);
			std::vector<std::string> rotX = gameStageCSV.GetColumn(5);
			std::vector<std::string> rotY = gameStageCSV.GetColumn(6);
			std::vector<std::string> rotZ = gameStageCSV.GetColumn(7);
			std::vector<std::string> scaleX = gameStageCSV.GetColumn(8);
			std::vector<std::string> scaleY = gameStageCSV.GetColumn(9);
			std::vector<std::string> scaleZ = gameStageCSV.GetColumn(10);


			//	ファイルに登録されているidの数分、種類ごとに反映する
			//	Player・Ground・Tunnelは専用の初期化(SetScale・曲線データなど)が必要なため、このあとの各初期化ブロックでハードコードしたまま生成する。ここでは扱わない
			//	(Goolは、マップ自動生成のゴールパターンが作る)
			for (int num = 1; num < id.size(); num++)
			{
				//	自動生成用の予約接頭辞で始まる名前は、手動の行では使えないので飛ばす
				if (System::GameObject::GameObjectManager::RejectAutoName(id[num]))
				{
					continue;
				}

				//	座標などを取得
				SRT srt;
				srt.pos.x = System::Convert::String::ToFloat(posX[num]);
				srt.pos.y = System::Convert::String::ToFloat(posY[num]);
				srt.pos.z = System::Convert::String::ToFloat(posZ[num]);
				srt.rot.x = System::Convert::String::ToFloat(rotX[num]);
				srt.rot.y = System::Convert::String::ToFloat(rotY[num]);
				srt.rot.z = System::Convert::String::ToFloat(rotZ[num]);
				srt.scale.x = System::Convert::String::ToFloat(scaleX[num]);
				srt.scale.y = System::Convert::String::ToFloat(scaleY[num]);
				srt.scale.z = System::Convert::String::ToFloat(scaleZ[num]);

				if (type[num] == "Wall")
				{
					//	同じ名前があって追加できなかった行は、警告が出ているので飛ばす
					GameObjects::Wall* pWall = GetGameObjectManager().AddGameObject<GameObjects::Wall>(id[num]);
					if (pWall)
					{
						pWall->SetSRT(srt);
					}
				}
				else if (type[num] == "CameraPoint")
				{
					GameObjects::CameraPoint* pCameraPoint = GetGameObjectManager().AddGameObject<GameObjects::CameraPoint>(id[num]);
					if (pCameraPoint)
					{
						pCameraPoint->SetSRT(srt);
					}
				}
				else if (type[num] == "CameraPointGroup")
				{
					GameObjects::CameraPointGroup* pGroup = GetGameObjectManager().AddGameObject<GameObjects::CameraPointGroup>(id[num]);
					if (pGroup)
					{
						pGroup->SetSRT(srt);
					}
				}
					else if (type[num] == "Slope")
					{
						GameObjects::Slope* pSlope = GetGameObjectManager().AddGameObject<GameObjects::Slope>(id[num]);
						if (pSlope)
						{
							pSlope->SetSRT(srt);
						}
					}
				else if (type[num] == "StreetLight")
				{
					GameObjects::StreetLight* pStreetLight = GetGameObjectManager().AddGameObject<GameObjects::StreetLight>(id[num]);
					if (pStreetLight)
					{
						pStreetLight->SetSRT(srt);
					}
				}
			}

			//	CameraPointのレール設定など、種類ごとの専用CSVの値を反映する
			System::StageFile::LoadExtraSettings(GetGameObjectManager(), "Data/GameStage/Gamestage01.csv");

			//	トンネルの初期化
			{
				GameObjects::Tunnel* pTunnel;
				GetGameObjectManager().AddGameObject<GameObjects::Tunnel>("Tunnel");

				pTunnel=GetGameObjectManager().GetGameObject<GameObjects::Tunnel>("Tunnel");

				{

				}
			}



			//	地面の初期化
			GetGameObjectManager().AddGameObject<GameObjects::Ground>("Ground");
			m_pGround = GetGameObjectManager().GetGameObject<GameObjects::Ground>("Ground");
			m_pGround->Expand(20000.0f, 10.0f);	//	画面の奥まで地面があるようにする(模様の大きさは今まで通り)

			//	地面に道路を投影する(道路マスクは自動生成したパターンから作る)
			m_roadMask.Init();
			m_pGround->SetRoadMask(&m_roadMask);



			//	プレイヤーの初期化
			GetGameObjectManager().AddGameObject<GameObjects::Player>("Player");
			m_pPlayer = GetGameObjectManager().GetGameObject<GameObjects::Player>("Player");
			SRT playerSRT = m_pPlayer->GetSRT();
			playerSRT.pos = Vector3(0.0f, 0.0f, 1000.0f);
			playerSRT.scale = Vector3(1.0f, 1.0f, 1.0f);
			m_pPlayer->SetSRT(playerSRT);
			m_prevPlayerPos = playerSRT.pos;

			//	ゲームルールを読み込んで、審判を開始する
			{
				GameRule rule;
				rule.Load(GameRule::DEFAULT_PATH);
				//	最後の死亡では、リスポーンより先にリザルトを出すようにする(出すときに車を停止させるので、リスポーンしない)
				rule.crashResultDelay = (std::min)(rule.crashResultDelay, m_pPlayer->GetRespawnDelay() * 0.9f);
				m_referee.Start(rule);
				m_pPlayer->SetDeathHitSpeed(rule.deathHitSpeed);	//	壁で死亡する速さ
				m_pPlayer->SetDriftEndStopDuration(rule.driftEndStopDuration);	//	ドリフト解除後に止まる時間
				m_pPlayer->SetWallDeathFrontOnly(rule.isWallDeathFrontOnly);	//	壁で死亡するのは正面で当たったときだけか
				m_pPlayer->SetWallHeadOnAngleDeg(rule.wallHeadOnAngle);			//	正面とみなす角度
				SetFrontBlockedFromRule(*m_pPlayer, rule);						//	前が塞がれたら死亡する設定
			}

			//	チェックポイントの確認用(ハードコード)。スタートから+Z方向(進行方向)へ200進んだ所に、横幅いっぱいに置く
			//	ここを通ってから壁にまっすぐ当たると、スタートではなくここへリスポーンする
			{
				GameObjects::Checkpoint* pCheckpoint = GetGameObjectManager().AddGameObject<GameObjects::Checkpoint>("Checkpoint0");
				if (pCheckpoint)
				{
					SRT checkpointSRT = pCheckpoint->GetSRT();
					checkpointSRT.pos = Vector3(playerSRT.pos.x, 0.0f, playerSRT.pos.z + 200.0f);
					checkpointSRT.rot = Vector3(0.0f, 0.0f, 0.0f);	//	リスポーン後も+Z方向を向く
					checkpointSRT.scale = Vector3(600.0f, 40.0f, 10.0f);
					pCheckpoint->SetSRT(checkpointSRT);
				}
			}

			//	マップ自動生成の準備。プレイヤーの開始位置を起点に、その先へパターンを並べていく
			m_mapGenerator.Init(&GetGameObjectManager());
			//	パターンのモニターに映す絵を撮る、役割ごとのサブカメラ(位置はOnUpdateで決める)
			SetSubCameraLimit(MONITOR_CAMERA_COUNT);
			AddSubCamera(GameObjects::SUB_CAMERA_SURVEILLANCE);
			AddSubCamera(GameObjects::SUB_CAMERA_LOOK_AHEAD);
			m_hasSurveillanceEye = false;
			m_wasPlayerDead = false;
			m_mapGenerator.SetGenerateAheadCount(2);	//	プレイヤーがいるパターンの2つ先まで生成する
			m_mapGenerator.SetOrigin(Vector3(playerSRT.pos.x, 0.0f, playerSRT.pos.z));
			//	次のチェックポイントは、この数のパターンを生成した後に置く(以後も同じ数ごと)。通るまで、手前のパターンは消えない
			m_mapGenerator.SetNextCheckpointAfter(CHECKPOINT_AFTER_PATTERNS);

			//	プレイヤーのヘッドライト(スポットライト)を生成し、Playerに追従させる
			{
				GetLightManager().AddLight<System::Light::SpotLight>("PlayerHeadlight");
				System::Light::SpotLight* pHeadlight = GetLightManager().GetLight<System::Light::SpotLight>("PlayerHeadlight");
				pHeadlight->SetRange(3000.0f);
				pHeadlight->SetAngle(DirectX::XMConvertToRadians(35.0f));

				m_pPlayer->SetHeadlight(pHeadlight);
			}

			//	プレイヤーのエンジンフレアを生成し、Playerに追従させる
			{
				Effects::EngineFlare* pEngineFlare = GetEffectManager().AddEffect<Effects::EngineFlare>("PlayerEngineFlare");

				m_pPlayer->SetEngineFlare(pEngineFlare);
			}

			//	プレイヤーの砂埃を生成し、Playerに追従させる
			{
				Effects::GroundDust* pGroundDust = GetEffectManager().AddEffect<Effects::GroundDust>("PlayerGroundDust");

				m_pPlayer->SetGroundDust(pGroundDust);
			}

			//	プレイヤーの爆発を生成し、Playerに渡す(Die()のときに、車の位置で発動する)
			{
				Effects::Explosion* pExplosion = GetEffectManager().AddEffect<Effects::Explosion>("PlayerExplosion");

				m_pPlayer->SetExplosion(pExplosion);
			}

			//	プレイヤーの衝撃波を生成し、Playerに渡す(ドリフト解除のブーストで、車を包むように出る)
			{
				Effects::ShockWave* pShockWave = GetEffectManager().AddEffect<Effects::ShockWave>("PlayerShockWave");

				m_pPlayer->SetShockWave(pShockWave);
			}

			//	ゴールは、マップ自動生成のゴールパターン(コースの最後)が作る
		}

		m_humanDriver.Reset();
		m_driftBrake.Load();

		//	プレイヤーが決めるカメラ位置(調整はObject DetailsのCamera Position)
		System::CameraPosition& cameraPosition = m_pPlayer->CreateCameraPosition();
		cameraPosition.SetLook(Vector3(0.0f, 0.0f, 0.0f));
		cameraPosition.Load(System::CameraPosition::GetDefaultPath());
		m_pPlayer->SetCameraDistance(41.5f, 41.5f);	//	上の追従カメラの距離の曲線に合わせる

		//	スタート画面(3・2・1・START)。位置はプレイヤーのスタート位置。画像は StartObject が自分で出して、削除されるときに消す
		m_pStart = GetGameObjectManager().AddGameObject<GameObjects::StartObject>("StartObject");
		if (m_pStart != nullptr)
		{
			SRT startSRT = m_pPlayer->GetSRT();
			startSRT.scale = Vector3(1.0f, 1.0f, 1.0f);
			m_pStart->SetSRT(startSRT);
		}

		System::Debug::DebugUI::RedistDebugFunction(this, [this]()
			{
			//	Debug_CameraPos();
				DebugDrawAutoDrivePanel();
				m_driftBrake.DrawPanel();
				DrawGameRulePanel(*m_pPlayer);
			}
		);


	}
	void GameStage01::OnUninit()
	{
		m_mapGenerator.Uninit();
		m_roadMask.Uninit();
		m_pBgm = nullptr;
		m_pPlayer = nullptr;
		m_pGround = nullptr;


	}

	/// <summary>
	/// プレイヤーがチェックポイントに触れたら、その位置・向きをプレイヤーのリスポーン地点として登録する(最後に触れたものが有効)
	/// </summary>
	void GameStage01::UpdateCheckpoint(const std::vector<GameObjects::Checkpoint*>& _checkpoints)
	{
		for (auto* pCheckpoint : StageCollision::FindTouchedCheckpoints(*m_pPlayer, _checkpoints))
		{
			const Vector3 respawnPos = pCheckpoint->GetRespawnPosition();
			m_pPlayer->SetRespawnPoint(
				Vector3(respawnPos.x, m_pPlayer->GetSRT().pos.y, respawnPos.z),
				pCheckpoint->GetRespawnYaw());

			//	通ったことを知らせる(これより手前の古いパターンは、消してよくなる)
			m_mapGenerator.PassCheckpoint(respawnPos);

			if (!pCheckpoint->IsActivated())
			{
				const Vector3 pos = pCheckpoint->GetSRT().pos;
				std::cout << "チェックポイントに触れた (" << pos.x << ", " << pos.z << ")" << std::endl;
			}
			pCheckpoint->SetActivated(true);
		}
	}

	/// <summary>
	/// 役割ごとのサブカメラを動かして、モニターに映す
	///   Surveillance: 車が Surveillance 用の CameraPoint に入ったら、そのカメラ位置へ補間なしで切り替え、車を見る
	///   LookAhead   : 車の少し後ろの上空から、先の道を見下ろす
	/// 映せないモニターは黒くし、使わないカメラは撮影をやめる
	/// </summary>
	void GameStage01::UpdateMonitorCamera()
	{
		const Vector3 carPos = m_pPlayer->GetSRT().pos;
		const Vector3 forward = m_mapGenerator.GetDirectionVector();

		//	復帰したら、死亡前に通ったポイントの位置は使わない(次のポイントを通るまで黒くする)
		if (m_wasPlayerDead && !m_pPlayer->IsDead())
		{
			m_hasSurveillanceEye = false;
		}
		m_wasPlayerDead = m_pPlayer->IsDead();

		//	車が入っている Surveillance 用のポイントのうち、一番近いもの
		float nearest = FLT_MAX;
		for (GameObjects::CameraPoint* pPoint : GetGameObjectManager().GetAllOfType<GameObjects::CameraPoint>())
		{
			if (pPoint->GetSubCameraName() != GameObjects::SUB_CAMERA_SURVEILLANCE)
			{
				continue;
			}
			const float distance = (carPos - pPoint->GetSRT().pos).Length();
			if (distance <= pPoint->GetHitRadius() && distance < nearest)
			{
				nearest = distance;
				m_surveillanceEye = pPoint->GetSubCameraEye();
				m_hasSurveillanceEye = true;
			}
		}

		const std::vector<GameObjects::MonitorObject*> monitors = GetGameObjectManager().GetAllOfType<GameObjects::MonitorObject>();

		//	車の近くのモニターだけを使う(通り過ぎたものと遠いものは、画面に出ないか小さいので撮らない)
		const auto isActive = [&](GameObjects::MonitorObject* _pMonitor)
			{
				const float ahead = (_pMonitor->GetSRT().pos - carPos).Dot(forward);
				return ahead > -MONITOR_ACTIVE_BEHIND && ahead < MONITOR_ACTIVE_AHEAD;
			};

		//	名前のカメラを、映すモニターがあるときだけ動かす。戻り値は、モニターに映せるカメラ(映せなければnullptr)
		const auto updateCamera = [&](const char* _name, bool _canShoot, const Vector3& _eye, const Vector3& _lookat) -> Camera*
			{
				Camera* pCamera = GetSubCamera(_name);
				if (pCamera == nullptr)
				{
					return nullptr;
				}
				bool isUsed = false;
				for (GameObjects::MonitorObject* pMonitor : monitors)
				{
					isUsed = isUsed || (_canShoot && isActive(pMonitor) && pMonitor->GetCameraName() == _name);
				}
				if (pCamera->IsUsed() != isUsed)
				{
					pCamera->SetUsed(isUsed);
				}
				if (!isUsed)
				{
					return nullptr;
				}
				pCamera->SetCounterWeightSpeed(System::Debug::CameraTuning::GetInstance().params.counterWeightSpeed);
				//	監視の位置が次のポイントへ飛んだときは、前の傾きを引き継がない
				constexpr float CAMERA_JUMP_DISTANCE = 100.0f;
				if ((pCamera->GetPosition() - _eye).LengthSquared() > CAMERA_JUMP_DISTANCE * CAMERA_JUMP_DISTANCE)
				{
					pCamera->ResetCounterWeight();
				}
				pCamera->SetPosition(_eye);
				pCamera->SetLookat(_lookat);
				return pCamera;
			};

		Camera* pSurveillance = updateCamera(GameObjects::SUB_CAMERA_SURVEILLANCE, m_hasSurveillanceEye, m_surveillanceEye, carPos);
		//	真下を向くと画面の向きが定まらないので、少し後ろから先を見る
		Camera* pLookAhead = updateCamera(GameObjects::SUB_CAMERA_LOOK_AHEAD, true,
			carPos - forward * 150.0f + Vector3(0.0f, 500.0f, 0.0f), carPos + forward * 250.0f);

		for (GameObjects::MonitorObject* pMonitor : monitors)
		{
			Camera* pCamera = (pMonitor->GetCameraName() == GameObjects::SUB_CAMERA_LOOK_AHEAD) ? pLookAhead : pSurveillance;
			pMonitor->SetOn(pCamera != nullptr && isActive(pMonitor));
			if (pCamera != nullptr)
			{
				pMonitor->SetSource(&pCamera->GetOffscreen());
			}
		}
	}

	void GameStage01::OnUpdate()
	{
		//	スタート画面(数えている間は車を止め、終わったら消す)
		UpdateStart();



		//	マップ自動生成(プレイヤーがいるパターンの2つ先まで)
		const bool isGeneratorChanged = m_mapGenerator.Update(m_pPlayer->GetSRT().pos);
		//	(自動生成がオブジェクトを増減させた後に取る。先に取ると、消えたオブジェクトを指してしまう)
		const StageCollision::StageObjects objects = StageCollision::CollectStageObjects(GetGameObjectManager());


		//	(自動生成がモニターを増減させた後に選ぶ)
		UpdateMonitorCamera();

		//	地面をプレイヤーの真下へ移す(当たり判定より前に)
		FollowGround();

		//	地面に投影する道路マスクを更新する(プレイヤーが別のマスへ移ったとき、またはパターンが増減したときだけ作り直す)
		//	道の真ん中の線は、パターンのスタートからゴールまでを、道の形に沿ってつないだ経路
		m_roadMask.Update(m_pPlayer->GetSRT().pos,
			[this](const Vector3& _pos) { return m_mapGenerator.IsRoadAt(_pos); },
			[this]() { return m_mapGenerator.GetAllCenterPaths(); },
			isGeneratorChanged);

		//	当たり判定を更新(壁・トンネル・坂・一方通行の壁の押し出し。TestSceneと共通の処理)
		StageCollision::ResolveObstacles(*m_pPlayer, objects, m_prevPlayerPos, m_playerWallRadius, m_slope);

		//	ドリフト中は、進行方向の壁に近いほど遅くする
		m_driftBrake.Apply(*m_pPlayer, objects.walls, objects.tunnels, m_playerWallRadius);

		//	重力で落ちたプレイヤーを、地面と坂の表面に乗せる(壁・坂の側面の押し出しが終わった位置で行う)
		StageCollision::LandOnGround(*m_pPlayer, SampleGroundHeight(m_pPlayer->GetSRT().pos), m_slope, m_followCamera);
		StageCollision::FitToSlopeSurface(*m_pPlayer, objects.slopes,
			[this](const Vector3& _pos) { return SampleGroundHeight(_pos); }, m_slope, m_followCamera);
		StageCollision::ApplySpeedArea(*m_pPlayer, objects.speedAreas);
		UpdateRespawnPoint();
		UpdateCheckpoint(objects.checkpoints);	//	パターンの途中のチェックポイントに触れたら、そちらを優先する(次のパターンに移るまで)
		m_pPlayer->RefreshEffects();
		UpdateAutoDrive();
		//	次フレームの壁ずり計算のために、判定が終わった(補正後の)座標を覚えておく
		m_prevPlayerPos = m_pPlayer->GetSRT().pos;

		//	カメラの更新(当たり判定でプレイヤーの位置が決まった後に行う。TestSceneと同じ追従カメラで、CameraPointも反映する)
		//	ふだんの姿勢はプレイヤーのCameraPositionが決め、CameraPointへはその注視点を中心に寄る
		//	車のCameraPositionを今の位置に動かしてから、使う値を選ぶ
		System::UpdateCameraPointPositions(GetGameObjectManager(), *m_pPlayer);
		m_pPlayer->UpdateCameraPos();
		//	位置と注視点は、有効な CameraPosition の中から別々に選ぶ。無い側は追従カメラの値。両方無ければ、Cameraの値のまま
		const System::CameraPositionManager& cameraPositions = System::CameraPositionManager::GetInstance();
		const System::CameraPosition* pEye = cameraPositions.FindPosition();
		const System::CameraPosition* pLookat = cameraPositions.FindLookat();
		if (pEye != nullptr || pLookat != nullptr)
		{
			m_followCamera.ClearBasePose();
			if (pEye != nullptr)
			{
				m_followCamera.SetBaseEye(pEye->GetCameraPosition(), pEye, pEye->GetBlendTime());
			}
			if (pLookat != nullptr)
			{
				m_followCamera.SetBaseLookat(pLookat->GetLookatPosition(), pLookat, pLookat->GetBlendTime());
			}
			m_followCamera.Update(GetCamera(), GetGameObjectManager(), *m_pPlayer);
		}
		else
		{
			m_followCamera.Suspend();
		}


		//	(カメラと壁との当たり判定は、FollowCameraの中で行う)

		//	ドリフトを解除した瞬間の記録(壁との判定で位置が決まった後に行う)
		UpdateDriftRecord(objects.walls);

		//	ゲームの終了(終了したかは審判がルールに従って判定する。ここでは状況を渡して、結果に従う)
		{
			//	数えている間は、審判の時間(制限時間など)を進めない
			const bool isCounting = (m_pStart != nullptr && m_pStart->IsCounting());
			if (!isCounting)
			{
				m_referee.Update(System::FPS::GetDeltaSeconds(), m_pPlayer->GetDeathCount(), UpdateCollisionPlayerGool(objects.gools));
			}

			//	ゴールの演出
			if (m_referee.GetEndReason() == EndReason::Goal)
			{
				UpdateGoolDirection();
			}

			//	待ち時間が過ぎたら、この画面にリザルトを重ねて出す
			if (m_referee.ShouldChangeScene())
			{
				UpdateResult();
			}
		}




	}

	/// <summary>
	/// 自動運転がONの間、道の真ん中の線を目安に運転役が決めた入力を、プレイヤーへ渡す(次の更新で使われる)
	/// 位置や向きは直接書き換えないので、曲がり方や加速はキーボードで操作したときと同じ
	/// </summary>
	void GameStage01::UpdateAutoDrive()
	{
		if (!m_isAutoDrive)
		{
			if (m_pPlayer->IsAutoInput())
			{
				m_pPlayer->SetAutoInput(false, 0.0f, 0.0f, 0.0f, false);
			}
			return;
		}

		if (m_pPlayer->IsDead())
		{
			m_humanDriver.Reset();	//	リスポーンしたら、ハンドルを戻した状態から走り直す
			return;
		}

		//	角のすぐ手前からのドリフトで回りきれるように、自動操縦の間だけドリフトの回転を速くする
		m_pPlayer->SetAutoDriftRotateScale(m_humanDriver.GetParams().driftRotateScale);

		System::HumanDriver::CarState car;
		car.position = m_pPlayer->GetSRT().pos;
		car.yawRadians = m_pPlayer->GetSRT().rot.y;
		car.moveDirection = m_pPlayer->GetMoveDir();
		car.moveSpeed = m_pPlayer->GetMoveSpeed();
		car.driftTurnPerFrame = m_pPlayer->GetDriftTurnPerFrame();
		car.isHitWall = m_pPlayer->GetIsHitWall();

		const System::HumanDriver::Output out = m_humanDriver.Update(System::FPS::GetDeltaSeconds(), m_mapGenerator.GetCenterPaths(), car);
		//	アクセルは押したまま(ブレーキも、速さの指定も使わない)。曲がり角はドリフトで曲がる
		m_pPlayer->SetAutoInput(true, out.inputX, out.inputZ, 0.0f, out.drift);
	}

	/// <summary>
	/// 自動運転のON/OFFと、走り方の調整
	/// </summary>
	void GameStage01::DebugDrawAutoDrivePanel()
	{
		ImGui::Begin("Auto Drive");

		if (ImGui::Checkbox("Auto Drive", &m_isAutoDrive) && m_isAutoDrive)
		{
			m_humanDriver.Reset();
		}

		System::HumanDriver::Params& params = m_humanDriver.GetParams();

		//	うまさ(下手・普通・上手)と、それぞれの壁に当たる確率
		int skill = static_cast<int>(m_humanDriver.GetSkill());
		ImGui::RadioButton("Beginner", &skill, static_cast<int>(System::HumanDriver::Skill::Beginner));
		ImGui::SameLine();
		ImGui::RadioButton("Normal", &skill, static_cast<int>(System::HumanDriver::Skill::Normal));
		ImGui::SameLine();
		ImGui::RadioButton("Expert", &skill, static_cast<int>(System::HumanDriver::Skill::Expert));
		m_humanDriver.SetSkill(static_cast<System::HumanDriver::Skill>(skill));
		ImGui::SliderFloat("Beginner crash rate", &params.beginnerCrashRate, 0.0f, 1.0f);
		ImGui::SliderFloat("Normal crash rate", &params.normalCrashRate, 0.0f, 1.0f);
		ImGui::SliderFloat("Expert crash rate", &params.expertCrashRate, 0.0f, 1.0f);

		ImGui::SliderFloat("Wander width", &params.wanderWidth, 0.0f, 35.0f);
		ImGui::SliderFloat("Steer delay (sec)", &params.steerResponseSeconds, 0.02f, 0.5f);
		ImGui::SliderFloat("Drift start distance", &params.driftStartDistance, 60.0f, 250.0f);
		ImGui::SliderFloat("Drift start random", &params.driftStartRandom, 0.0f, 50.0f);
		ImGui::SliderFloat("Drift rotate scale", &params.driftRotateScale, 2.0f, 12.0f);
		ImGui::SliderFloat("Release jitter", &params.releaseJitter, 0.0f, 25.0f);
		ImGui::Text("%s / drift count %d", m_humanDriver.IsDrifting() ? "Drifting" : "Straight", m_humanDriver.GetDriftCount());
		ImGui::Text("offset %.1f / steer %.2f", m_humanDriver.GetOffset(), m_humanDriver.GetSteer());

		ImGui::End();
	}

	void GameStage01::OnDraw()
	{


	}

	/// <summary>
	/// デバッグ用の見た目(カメラレール)を描く。「Debug Draw」がONのときだけ呼ばれる
	/// </summary>
	void GameStage01::OnDebugDraw()
	{
		//	カメラが通る位置のレールは、ゲーム中のカメラのすぐ近くに描かれて画面を隠すので、プレビュー(自由視点)中だけ描く
		const bool isPreview = (GetCamera().GetMode() == Camera::CameraMode::Preview);
		System::DrawCameraRails(GetGameObjectManager(), isPreview ? m_pPlayer : nullptr);	//	TestScene と同じ処理
		m_followCamera.DrawPreviewMarker(GetCamera(), m_pPlayer);	//	TestScene と同じ処理

		//	ゲーム中はカメラがカメラ自身の位置にあるので、そこの目印はプレビュー中か無効のときだけ描く
		if (System::CameraPosition* pCameraPosition = m_pPlayer->GetCameraPosition())
		{
			pCameraPosition->DebugDraw(isPreview || !pCameraPosition->IsPositionEnabled());
		}

		//	ドリフトで減速する範囲
		if (m_pPlayer != nullptr)
		{
			m_driftBrake.DrawArea(m_pPlayer->GetSRT().pos,
				GetGameObjectManager().GetAllOfType<GameObjects::Wall>(),
				GetGameObjectManager().GetAllOfType<GameObjects::Tunnel>(),
				m_playerWallRadius);
		}
	}

	/// <summary>
	/// プレビュー中のカメラに、Cameraタブの調整値を反映する(TestSceneと共通の処理)
	/// </summary>
	void GameStage01::OnPreviewUpdate()
	{
		m_followCamera.ApplyPreview(GetCamera(), m_pPlayer);
	}





	/// <summary>
	/// カメラの距離をプレイヤーの速度によって変える
	/// カメラをプレイヤーの背後を移すように常に回転させる
	/// </summary>
	///
	/*

	void GameStage01::UpdateCamera()
	{
		Vector3 playerPos = m_pPlayer->GetSRT().pos;
		float playerSpeed = m_pPlayer->GetSpeed();
		float cameraMinPosZ = 0.0f;
		float cameraMaxPosZ = 100.0f;


		// カメラが必要以上に離れない・近づかないように補正
		if (playerSpeed < cameraMinPosZ) playerSpeed = cameraMinPosZ;
		if (playerSpeed > cameraMaxPosZ) playerSpeed = cameraMaxPosZ;


		// ベジェ曲線でプレイヤーの速度の場所の座標を取得
		Vector3 cameraBezierCurve = m_cameraBezierCurve.Evaluate(playerSpeed / cameraMaxPosZ);
		float cameraBack = cameraBezierCurve.z;		// 後ろ距離
		float cameraHeight = cameraBezierCurve.y;   // 高さ


		// プレイヤーの向いている方向を計算
		float yaw = m_pPlayer->GetSRT().rot.y;
		float backX = std::sinf(yaw);
		float backZ = std::cosf(yaw);



		//	カメラの位置を設定
		Vector3 cameraPos;
		cameraPos.x = playerPos.x + backX * cameraBack;
		cameraPos.z = playerPos.z + backZ * cameraBack;
		cameraPos.y = playerPos.y + cameraHeight;



		GetCamera().SetPosition(cameraPos);
	}

	*/


	/// <summary>
	/// ゴールの演出をする
	/// ゴールからプレイヤーを見る視点にする
	/// </summary>
	void GameStage01::UpdateGoolDirection()
	{
		//	プレイヤーにカメラの目線を合わせる
		Vector3 playerPos = m_pPlayer->GetModelCenter();
		GetCamera().SetLookat(playerPos);
		GetCamera().SetOffset(Vector3(0.0f, 0.0f, 0.0f));	//	ゴール演出では、プレイヤーを画面の中央で映す(オフセットは使わない)
		//	カメラの位置を変更
		Vector3 cameraPos = m_goalPos;
		GetCamera().SetPosition(cameraPos);

		//	プレイヤーとカメラの当たり判定を取り、当たっているならカメラの座標を上にずらす
		{
			Vector3 cameraPos = GetCamera().GetPosition();
			System::Collision::BoundingBoxOBB playerOBB;
			System::Collision::BoundingSphere cameraSphere;

			playerOBB = System::Collision::SetOBB(
				m_pPlayer->GetSRT().rot,
				m_pPlayer->GetSRT().pos,
				m_pPlayer->GetSRT().scale.x,
				m_pPlayer->GetSRT().scale.y,
				m_pPlayer->GetSRT().scale.z);

			cameraSphere.center = cameraPos;
			cameraSphere.radius = m_cameraScale;

			if (System::Collision::CollisionSphereOBB(cameraSphere, playerOBB))
			{
				cameraPos.y += 0.3f;

			}


			//	最終的なカメラの位置をセット
			GetCamera().SetPosition(cameraPos);
		}




	}


	/// <summary>
	/// スタート画面を進める
	/// StartObject は、状態を公開するだけ(画像のUIは自分で出す)。車を止める・StartObject を消す、は、ここで行う
	/// </summary>
	void GameStage01::UpdateStart()
	{
		if (m_pStart == nullptr)
		{
			return;
		}

		//	数えている間だけ、車を止める(数え終わったら、STARTと同時に動けるようにする)
		m_pPlayer->SetFrozen(m_pStart->IsCounting());

		//	STARTを出し終わったら、スタートオブジェクトを消す(画像のUIは、消えるときに自分で消す)
		if (m_pStart->IsFinished())
		{
			GetGameObjectManager().RemoveGameObject("StartObject");
			m_pStart = nullptr;
		}
	}

	/// <summary>
	/// 最初の呼び出しで車を停止させて、リザルトのパネルを画面に重ねる
	/// 2回目からは、Spaceが押されたらタイトルへ移る
	/// </summary>
	void GameStage01::UpdateResult()
	{
		if (!m_isResultShown)
		{
			m_isResultShown = true;
			m_pPlayer->SetFrozen(true);

			GetUIManager().AddUI<UIs::ResultPanel>("ResultPanel");
			if (auto* pPanel = GetUIManager().GetUI<UIs::ResultPanel>("ResultPanel"))
			{
				pPanel->Show(m_referee.GetEndReason(), DriftResult::GetLast());
			}
			return;
		}

		if (System::Input::InputManager::GetInstance().GetKeyBoradInput().GetKeyTrigger(VK_SPACE))
		{
			ChangeScene("TitleScene");
		}
	}

	/// <summary>
	/// プレイヤーが別のパターンに移ったら、そのパターンのスタートを復帰地点にする
	/// 通り過ぎたパターンは消えるので、後ろの地点に復帰すると道が無くなる。これを防ぐ
	/// 最初のパターンより手前では、何もしない(それまでの復帰地点のまま)
	/// </summary>
	void GameStage01::UpdateRespawnPoint()
	{
		if (m_pPlayer->IsDead())
		{
			return;
		}

		const Vector3 playerPos = m_pPlayer->GetSRT().pos;
		Vector3 startPos;
		if (!m_mapGenerator.TryGetCurrentStart(playerPos, startPos))
		{
			return;
		}

		//	同じパターンにいる間は登録し直さない(途中のチェックポイントの登録を上書きしないように)
		if (m_hasPatternStart && Vector3::DistanceSquared(startPos, m_patternStartPos) < 1.0f)
		{
			return;
		}
		m_hasPatternStart = true;
		m_patternStartPos = startPos;

		//	高さは、その地点の地面に合わせる。向きは進行方向(+Z)
		m_pPlayer->SetRespawnPoint(Vector3(startPos.x, SampleGroundHeight(startPos), startPos.z), 0.0f);
	}

	/// <summary>
	/// ドリフトを解除した瞬間に、一番近い壁との距離と、解除する直前の速さを記録する
	/// 死亡中と、ゲームが終了した後は記録しない(死亡するとドリフト状態が消えるが、解除ではない)
	/// 止まったままドリフトキーを押して離したものは数えない
	/// </summary>
	void GameStage01::UpdateDriftRecord(const std::vector<GameObjects::Wall*>& _walls)
	{
		if (m_pPlayer->IsDead() || m_referee.IsFinished())
		{
			m_wasDrifting = false;
			return;
		}

		const bool isDrifting = m_pPlayer->GetIsDrifting();
		if (isDrifting)
		{
			m_driftSpeed = m_pPlayer->GetMoveSpeed();
		}
		else if (m_wasDrifting && m_driftSpeed >= 1.0f)
		{
			const float distance = GetNearestWallDistance(m_pPlayer->GetSRT().pos, _walls);
			DriftResult::GetLast().Add(distance, m_driftSpeed);
			std::cout << "ドリフト解除: 壁との距離 " << distance << " / 速さ " << m_driftSpeed << std::endl;
		}
		m_wasDrifting = isDrifting;
	}

	/// <summary>
	/// 車の当たり判定の球の表面から、一番近い壁の表面までの水平方向の距離を返す(高さは見ない)
	/// </summary>
	float GameStage01::GetNearestWallDistance(const Vector3& _pos, const std::vector<GameObjects::Wall*>& _walls) const
	{
		float nearest = (std::numeric_limits<float>::max)();

		for (auto* wall : _walls)
		{
			const SRT wallSRT = wall->GetSRT();

			//	壁の向き(回転だけの行列から、横(X)と前(Z)の軸を取り出す。UpdateCollisionPlayerWallと同じ)
			SRT wallRotSRT = wallSRT;
			wallRotSRT.scale = Vector3(1.0f, 1.0f, 1.0f);
			Matrix4x4 wallRotMtx = wallRotSRT.GetMatrix();

			Vector3 axisX = wallRotMtx.Right();
			Vector3 axisZ = wallRotMtx.Forward();
			axisX.y = 0.0f;
			axisZ.y = 0.0f;
			if (axisX.LengthSquared() < 1e-6f || axisZ.LengthSquared() < 1e-6f)
			{
				continue;
			}
			axisX.Normalize();
			axisZ.Normalize();

			//	壁の長方形の外側に、はみ出している長さ(内側なら0)
			const Vector3 local = _pos - wallSRT.pos;
			const float outX = (std::max)(std::fabs(axisX.Dot(local)) - wallSRT.scale.x * 0.5f, 0.0f);
			const float outZ = (std::max)(std::fabs(axisZ.Dot(local)) - wallSRT.scale.z * 0.5f, 0.0f);

			const float distance = std::sqrt(outX * outX + outZ * outZ) - m_playerWallRadius;
			nearest = (std::min)(nearest, (std::max)(distance, 0.0f));
		}

		return nearest;
	}








	/// <summary>
	/// 指定した位置(XZ)の真下にある地面の高さを返す
	/// 地面は移動しているので、地面の位置を引いた座標で調べる(Ground::TryGetHeightWorld)。地面の範囲の外なら 0
	/// </summary>
	float GameStage01::SampleGroundHeight(const Vector3& _pos) const
	{
		float height = 0.0f;
		if (m_pGround == nullptr || !m_pGround->TryGetHeightWorld(_pos, height))
		{
			return 0.0f;
		}
		return height;
	}

	/// <summary>
	/// 地面を、プレイヤーの真下へ移す
	/// 地面のテクスチャは1マスごとに繰り返す模様なので、移す位置をマスの大きさの整数倍にそろえる(そろえないと、動くたびに模様が滑って見える)
	/// 地面は平らで、高さは変えない
	/// </summary>
	void GameStage01::FollowGround()
	{
		if (m_pGround == nullptr || m_pPlayer == nullptr)
		{
			return;
		}

		const Vector3 scale = m_pGround->GetScale();					//	地面の大きさ(x, z)
		const float cellSize = scale.x / GROUND_DIVIDE_COUNT;	//	テクスチャ1枚分のマスの大きさ
		const Vector3 playerPos = m_pPlayer->GetSRT().pos;

		SRT srt = m_pGround->GetSRT();
		srt.pos.x = std::floor(playerPos.x / cellSize) * cellSize;
		srt.pos.z = std::floor(playerPos.z / cellSize) * cellSize;
		m_pGround->SetSRT(srt);
	}

	/// <summary>
	///	プレイヤーとゴールが当たっているかを処理
	/// </summary>
	/// <returns>当たっているならtrue</returns>
	bool GameStage01::UpdateCollisionPlayerGool(const std::vector<GameObjects::Gool*>& _gools)
	{
		GameObjects::Gool* pGool = StageCollision::FindTouchedGool(*m_pPlayer, _gools);
		if (pGool == nullptr)
		{
			return false;
		}

		//	最初に触れたゴールの位置を、ゴール演出のカメラの位置にする
		if (!m_referee.IsFinished())
		{
			m_goalPos = pGool->GetSRT().pos;
		}
		return true;
	}



	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////
	//	以下デバックで使う物ども
	////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////////

	/// <summary>
	/// カメラの位置を決める
	/// </summary>
	void GameStage01::Debug_CameraPos()
	{
		//	プレビュー(自由視点)モード中は、このデバッグ窓がカメラ座標を上書きし続けてしまうため何もしない
		if (GetCamera().GetMode() == Camera::CameraMode::Preview)
		{
			return;
		}

		ImGui::Begin("Debug_CameraPos");

		std::array<Vector3, 4> cameraBezierPoss;

		//	カメラの位置をセット
		Vector3 cameraPos = cameraBezierPoss[0];

		static float cameraPosX = cameraPos.x;
		static float cameraPosY = cameraPos.y;
		static float cameraPosZ = cameraPos.z;

		//	動的に位置を変更
		ImGui::SliderFloat("cameraPosX", &cameraPosX, 0.0f, 100.0f);
		ImGui::SliderFloat("cameraPosY", &cameraPosY, 0.0f, 100.0f);
		ImGui::SliderFloat("cameraPosZ", &cameraPosZ, 0.0f, 100.0f);



		//	カメラの位置をセット
		cameraPos.x = cameraPosX;
		cameraPos.y = cameraPosY;
		cameraPos.z = cameraPosZ;
		GetCamera().SetPosition(cameraPos);


		ImGui::End();


	}

	/// <summary>
	/// プレイヤーの速度を決める
	///
	/// </summary>
	void GameStage01::Debug_Player()
	{


	}

}

