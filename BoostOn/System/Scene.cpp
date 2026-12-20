#include"System/Scene.h"
#include"System/SceneManager.h"
#include"System/DebugUI.h"
#include"System/FPS.h"
#include"System/CameraTuning.h"
#include"GameObject/MonitorObject.h"
#include"System/CollisionManager.h"
namespace System
{
	namespace Scene
	{

		/// <summary>
		/// 初期化処理。ここで派生シーンの初期化をする
		/// </summary>
		void Scene::Init()
		{
			//	カメラの初期化
			m_camera.Init();
			m_camera.SetPosition(Vector3(0, 50, -300));
			m_camera.SetLookat(Vector3(0, 0, +30));
			m_camera.SetUP(Vector3(0, 1, 0));


			//	マネージャーの初期化
			m_gameObjectManager.Init();
			m_lightManager.Init();
			m_effectManager.Init();
			GetUIManager().Init();
			m_soundManager.Init();


			//	平行光を追加
			m_lightManager.AddLight<Light::DirectionalLight>("DirectionalLight");
			System::Light::DirectionalLight* pDirectionalLight = m_lightManager.GetLight<Light::DirectionalLight>("DirectionalLight");
			SRT directionalLightSrt;
			directionalLightSrt.rot = Vector3(DirectX::XMConvertToRadians(47.0f), DirectX::XMConvertToRadians(32.0f), 0.0f);	//	太陽の向き調整
			pDirectionalLight->SetSRT(directionalLightSrt);

			pDirectionalLight->SetDiffuse(Color(0.7f, 0.7f, 0.7f, 0.7f));	//	光の色(1.0を超える強さにして、明るい面がしっかり白飛びするようにする)
			pDirectionalLight->SetAmbient(Color(0.7f, 0.7f, 0.7f, 1.0f));	//	環境光(影の部分の最低限の明るさ)

			OnInit();

			//	デバッグ画面が無いビルドは切り替えられないので、当たり判定などの可視化をはじめから描かない
			if (!Debug::DebugUI::IsEnabled())
			{
				m_gameObjectManager.SetDebugDraw(false);
			}

			//	ゲームオブジェクト生成ツール(シーン共通。どのシーンでも使えるデバッグ用)
			Debug::DebugUI::RedistDebugFunction(this, [this]()
			{
					m_previewModeUI.DebugDraw();
			});

			//	エフェクトの確認ウィンドウ(シーン共通。プレビューモード中だけ出る)
			Debug::DebugUI::RedistDebugFunction(this, [this]()
			{
					m_effectPreviewUI.DebugDraw(m_effectManager, m_camera);
			});
		}

		/// <summary>
		/// 終了処理。ここで派生シーンの終了処理をする
		/// ゲームオブジェクトマネージャーの終了処理をする
		/// </summary>
		void Scene::Uninit()
		{
			OnUninit();
			m_gameObjectManager.Uninit();
			m_lightManager.Uninit();
			m_effectManager.Uninit();
			GetUIManager().Uninit();
			m_soundManager.Uninit();

			//	サブカメラの書き込み先を手放す(貼っていたオブジェクトは、上で終了している)
			for (auto& [name, camera] : m_subCameras)
			{
				camera.UninitOffscreen();
			}
			m_subCameras.clear();

			//	影用のテクスチャは大きい(約64MB)ので、使わないシーンに持たせたままにしない
			m_skyDome.ReleaseShadowTextures();

			//	このシーン(this)がDebugUIに登録した分をまとめて解除する(二重登録防止)
			Debug::DebugUI::RemoveDebugFunctions(this);

		}

		/// <summary>
		/// 更新処理。ここで派生シーンの更新処理をする
		/// </summary>
		void Scene::Update(const float& _deltaTime)
		{
			m_deltaTame = _deltaTime;

			m_camera.Update(_deltaTime);


			//	プレビュー(自由視点)カメラ中はゲームオブジェクトマネージャーの更新を止める
			if (m_camera.GetMode() != Camera::CameraMode::Preview)
			{
				//	当たり判定は、オブジェクトを更新する前にまとめて調べる
				Collision::CollisionManager::GetInstance().Resolve();

				m_gameObjectManager.Update(_deltaTime);
				GetUIManager().Update(_deltaTime);

				OnUpdate();

			}

			//	視点に近いところにライトを選んで優先的にGPUへ反映する(ワールドには何十個あっても、実際に計算されるのは近い順に何個かまで。DirectionalLightだけこれでまとめて処理する)
			m_lightManager.UpdateAll(m_camera.GetPosition());

			//	エンジンフレアなどのエフェクトを更新する
			m_effectManager.UpdateAll(System::FPS::GetDeltaSeconds());

			m_camera.UpdatePreview();

			//	自由視点の操作の後に呼ぶ(シーン側がカメラを上書きできるように)
			if (m_camera.GetMode() == Camera::CameraMode::Preview)
			{
				OnPreviewUpdate();
			}

		}

		/// <summary>
		/// 描画処理。ここで派生シーンの描画処理をする
		/// </summary>
		void Scene::Draw()
		{
			//	太陽は、このシーンの平行光
			m_skyDome.SetSun(m_lightManager.GetLight<Light::DirectionalLight>("DirectionalLight"));

			//	1. 太陽から見た深度を記録する(影を作る範囲の中心は、カメラの注視点)
			if (m_skyDome.BeginShadowPass(m_camera.GetLookat()))
			{
				m_gameObjectManager.DrawShadowCasters();
				m_skyDome.EndShadowPass();
			}

			//	サブカメラの絵を、本番の描画より前に撮る(後で撮ると、モニターの絵が1フレーム遅れる)
			//	このすぐ後の m_camera.Draw() で、行列はゲームのカメラに戻る
			DrawSubCameras();

			//	2. いつもの画面(カメラの行列をセットしてから描く)
			m_camera.Draw();

			//	衝撃波の中心を、このカメラで映る位置にする(Begin()が波の進み具合を計算する前に)
			PostProcess::UpdateWaveCenter(m_camera.GetViewMatrix(), m_camera.GetProjMatrix());

			//	被写界深度の選択と値の設定(Begin()が描画先を決める前に行う)
			UpdateDepthOfField();
			//	深度を奥行きに直す値(被写界深度・セルルックが使う)
			PostProcess::Param::SetDepthOfFieldProjection(m_camera.GetProjMatrix());

			PostProcess::Begin();
			m_skyDome.Draw(m_camera.GetViewMatrix(), m_camera.GetProjMatrix());
			m_gameObjectManager.Draw();

			//	3. 影を合成する
			m_skyDome.ApplyShadow(m_camera.GetViewMatrix(), m_camera.GetProjMatrix());

			m_gameObjectManager.DebugDraw();	//	デバッグ用の見た目は本番用の描画の後に重ねる
			OnDraw();
			if (m_gameObjectManager.IsDebugDraw())
			{
				OnDebugDraw();	//	シーン側のデバッグ用の見た目(カメラレールなど)。「Debug Draw」がONのときだけ
				//	撮影中のサブカメラの位置と向きを、カメラの形で描く
				for (auto& [name, camera] : m_subCameras)
				{
					if (camera.IsUsed())
					{
						camera.DrawPoseGizmo();
					}
				}
			}
			//	当たり判定は、マネージャーがまとめて描く(球は他の表示に隠れないよう、後で描く)
			if (m_gameObjectManager.IsDebugDraw())
			{
				Collision::CollisionManager::GetInstance().DebugDraw();	//	当たり判定は、マネージャーがまとめて描く
			}

			//	プレビュー中は、選択中のオブジェクトの座標に目印を重ねる(すべての描画の後。他の物に隠れない)
			if (m_camera.GetMode() == Camera::CameraMode::Preview)
			{
				m_previewModeUI.DrawSelectionMarker(m_gameObjectManager, m_camera.GetPosition());
			}


			//	加算合成のエフェクトは、不透明物をすべて描き終えた後に描く
			//	以降、エフェクトはメインシーンとは別の専用層に描かれる(ポストエフェクト有効時のみ。詳細はPostProcess::BeginEffectLayer())
			PostProcess::BeginEffectLayer();
			m_effectManager.DrawAll(m_camera);
			PostProcess::End();

			//	UIは3D・ポストエフェクトの後に重ねる(レンズ歪みなどがUIにかからないように)
			GetUIManager().Draw();

		}

		/// <summary>
		/// 使うサブカメラごとに、そこから見たシーン(空・オブジェクト・影・エフェクト)を書き込み先に描く
		/// UI・デバッグ表示・画面全体のポストエフェクトは映さない
		/// </summary>
		void Scene::DrawSubCameras()
		{
			const float clearColor[4] = { 0.10f, 0.18f, 0.55f, 1.0f };	//	Renderer::Begin()と同じ色

			for (auto& [name, camera] : m_subCameras)
			{
				if (!camera.IsUsed() || !camera.GetOffscreen().Begin(clearColor))
				{
					continue;
				}

				camera.Draw();	//	このカメラの行列をセットする
				//	本番と同じ順に描く: 空 → オブジェクト → 影 → エフェクト
				m_skyDome.Draw(camera.GetViewMatrix(), camera.GetProjMatrix());
				m_gameObjectManager.Draw();
				m_skyDome.ApplyShadow(camera.GetViewMatrix(), camera.GetProjMatrix());
				m_effectManager.DrawAll(camera);

				camera.GetOffscreen().End();
			}
		}

		/// <summary>
		/// 名前を付けてサブカメラを追加し、書き込み先を作る。同じ名前があれば、作らずにそれを返す
		/// </summary>
		/// <param name="_name">サブカメラの名前</param>
		/// <param name="_width">書き込み先の幅</param>
		/// <param name="_height">書き込み先の高さ</param>
		Camera* Scene::AddSubCamera(const std::string& _name, UINT _width, UINT _height)
		{
			if (m_subCameras.find(_name) == m_subCameras.end() && static_cast<int>(m_subCameras.size()) >= m_subCameraLimit)
			{
				std::cout << "Scene: サブカメラは " << m_subCameraLimit << " 台までです(追加しない: " << _name << ")" << std::endl;
				return nullptr;
			}

			//	Cameraを直接作る。unordered_mapは要素が増えても中身の場所が変わらないので、ポインタを渡して使える
			auto [it, isAdded] = m_subCameras.try_emplace(_name);
			if (isAdded)
			{
				it->second.InitOffscreen(_width, _height);
			}
			return &it->second;
		}

		/// <summary>
		/// このシーンで作れるサブカメラの台数を決める(0 〜 MAX_SUB_CAMERA_COUNT に収める)
		/// </summary>
		void Scene::SetSubCameraLimit(int _limit)
		{
			m_subCameraLimit = (std::clamp)(_limit, 0, MAX_SUB_CAMERA_COUNT);
		}

		/// <summary>
		/// 名前のサブカメラを返す。無ければnullptr
		/// </summary>
		Camera* Scene::GetSubCamera(const std::string& _name)
		{
			auto it = m_subCameras.find(_name);
			return (it != m_subCameras.end()) ? &it->second : nullptr;
		}

		/// <summary>
		/// 名前のサブカメラを削除して、書き込み先を手放す
		/// 削除すると、AddSubCamera・GetSubCameraで受け取った参照やポインタは使えなくなる
		/// </summary>
		/// <param name="_name">サブカメラの名前</param>
		/// <returns>削除できたらtrue。その名前が無ければfalse</returns>
		bool Scene::RemoveSubCamera(const std::string& _name)
		{
			auto it = m_subCameras.find(_name);
			if (it == m_subCameras.end())
			{
				return false;
			}

			//	このカメラの絵を映しているモニターから外す(消した物を指したままにしない)
			for (GameObjects::MonitorObject* pMonitor : m_gameObjectManager.GetAllOfType<GameObjects::MonitorObject>())
			{
				if (pMonitor->GetSource() == &it->second.GetOffscreen())
				{
					pMonitor->SetSource(nullptr);
				}
			}

			it->second.UninitOffscreen();
			m_subCameras.erase(it);
			return true;
		}

		/// <summary>
		/// 調整値が ON なら、ポストエフェクトに被写界深度を選び、値を渡す
		/// ポストエフェクトは同時に1つなので、別のエフェクト(ブーストの波紋など)が選ばれている間は何もしない
		/// (そのエフェクトが終わって「なし」に戻ると、次のフレームでまた被写界深度を選ぶ)
		/// </summary>
		void Scene::UpdateDepthOfField()
		{
			const Debug::CameraTuning& tuningUI = Debug::CameraTuning::GetInstance();
			const Debug::CameraTuning::Params& tuning = tuningUI.params;
			const PostProcess::PostEffect current = PostProcess::GetPostEffect();

			if (tuning.dofEnabled < 0.5f)
			{
				if (current == PostProcess::PostEffect::DepthOfField)
				{
					PostProcess::SetPostEffect(PostProcess::PostEffect::None);
				}
				return;
			}
			if (current == PostProcess::PostEffect::None)
			{
				PostProcess::SetPostEffect(PostProcess::PostEffect::DepthOfField);
			}

			float focusDistance = tuning.dofFocusDistance;

			//	自動ピント: 合わせる位置の、カメラから見た奥行きをピントの距離にする
			Vector3 focusPosition;
			const bool hasFocusTarget = GetFocusPosition(focusPosition);
			if (tuning.dofAutoFocus >= 0.5f && hasFocusTarget)
			{
				focusDistance = Vector3::Transform(focusPosition, m_camera.GetViewMatrix()).z;
			}

			//	距離方式: 車の周り(車の向き基準でずらせる)からの、3D空間の距離でぼかす
			const int areaMode = static_cast<int>(tuning.dofAreaMode + 0.5f);
			float areaBlend = 0.0f;
			Vector3 areaCenter(0.0f, 0.0f, 0.0f);
			if (areaMode != 0 && hasFocusTarget)
			{
				const Vector3 up(0.0f, 1.0f, 0.0f);
				const Vector3 forward = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), Quaternion::CreateFromAxisAngle(up, GetFocusYaw()));
				const Vector3 right = up.Cross(forward);
				const Vector3 center = focusPosition + right * tuning.dofAreaRight + up * tuning.dofAreaUp + forward * tuning.dofAreaForward;

				areaCenter = Vector3::Transform(center, m_camera.GetViewMatrix());
				//	「カメラポイントの間だけ」は、吸い付きの度合いに合わせて、なめらかに切り替わる
				areaBlend = (areaMode == 2) ? 1.0f : GetCameraPointBlend();
			}

			PostProcess::Param::SetDepthOfField(focusDistance, tuning.dofFocusRange, tuning.dofTransition, tuning.dofMaxBlur);
			PostProcess::Param::SetDepthOfFieldArea(areaBlend, areaCenter, tuning.dofAreaRadius, tuning.dofAreaTransition);
			PostProcess::Param::SetDepthOfFieldProjection(m_camera.GetProjMatrix());
			PostProcess::Param::SetDepthOfFieldShowFocus(tuningUI.showDofFocus);
		}

		/// <summary>
		/// シーンを変更する
		/// </summary>
		/// <param name="_sceneName">変更したいシーン名</param>
		void Scene::ChangeScene(std::string _sceneName)
		{
			SceneManager::GetInstanse().ChangeMainScene(_sceneName);
		}

		/// <summary>
		/// 前フレームから今のフレームまでの経過時間を取得
		/// </summary>
		/// <returns></returns>
		std::uint64_t& Scene::GetDeltaTame()
		{
			return m_deltaTame;
		}

		/// <summary>
		///	カメラ参照を取る
		/// </summary>
		/// <returns></returns>
		Camera& Scene::GetCamera()
		{
			return m_camera;
		}

		/// <summary>
		/// ゲームオブジェクトマネージャーの参照を取得
		/// </summary>
		/// <returns></returns>
		GameObject::GameObjectManager& Scene::GetGameObjectManager()
		{
			return m_gameObjectManager;
		}

	}
}
