#include"System/PreviewModeUI.h"
#include"System/Scene.h"
#include"System/DebugUI.h"
#include"System/SceneManager.h"
#include"System/StageFile.h"
#include"System/CameraTuning.h"
#include"System/Renderer.h"
#include"System/SphereDrawer.h"
#include"System/imgui/imgui.h"
#include<algorithm>
#include<cmath>
#include<chrono>

#include"GameObject/Wall.h"
#include "GameObject/OneWayWall.h"
#include"GameObject/MonitorObject.h"
#include"GameObject/CameraPoint.h"
#include"GameObject/CameraPointGroup.h"
#include"GameObject/Gool.h"
#include"GameObject/StreetLight.h"
#include"GameObject/Slope.h"
#include"GameObject/Tunnel.h"
#include"GameObject/SpeedArea.h"
#include"GameObject/MidPoint.h"
#include"GameObject/Ground.h"


namespace System
{
	namespace Debug
	{
		
		/// <summary>
		/// プレビューモード（自由視点）時にゲームオブジェクト管理用のUIを描画します。
		/// メインシーンが存在しない場合やカメラがプレビュー以外のモードの場合は何も描画せずに戻ります。ImGui のウィンドウ内で選択、削除、トランスフォーム編集、作成の各UIを描画し、必要に応じて選択中のオブジェクトにトランスフォームを適用します。
		/// </summary>
		namespace
		{
			//	線(始点_originから向き_dir)が、回転した箱に当たるまでの距離。当たらない・始点が箱の中ならfalse
			bool RayHitBox(const Vector3& _origin, const Vector3& _dir, const Vector3& _center, const Vector3& _rot, const Vector3& _half, float& _outDistance)
			{
				const Matrix4x4 toLocal = (Matrix4x4::CreateFromYawPitchRoll(_rot.y, _rot.x, _rot.z) * Matrix4x4::CreateTranslation(_center)).Invert();
				const Vector3 origin = Vector3::Transform(_origin, toLocal);
				const Vector3 dir = Vector3::TransformNormal(_dir, toLocal);

				const float o[3] = { origin.x, origin.y, origin.z };
				const float d[3] = { dir.x, dir.y, dir.z };
				const float h[3] = { _half.x, _half.y, _half.z };

				float tNear = 0.0f;
				float tFar = 100000.0f;
				for (int axis = 0; axis < 3; axis++)
				{
					if (std::fabs(d[axis]) < 0.000001f)
					{
						if (std::fabs(o[axis]) > h[axis])
						{
							return false;
						}
						continue;
					}
					float t1 = (-h[axis] - o[axis]) / d[axis];
					float t2 = (h[axis] - o[axis]) / d[axis];
					if (t1 > t2)
					{
						std::swap(t1, t2);
					}
					tNear = std::max(tNear, t1);
					tFar = std::min(tFar, t2);
					if (tNear > tFar)
					{
						return false;
					}
				}

				_outDistance = tNear;
				return tNear > 0.0f;
			}
		}

		void PreviewModeUI::SelectByClick(GameObject::GameObjectManager& _gameObjectManager, const Matrix4x4& _view, const Matrix4x4& _proj)
		{
			//	ImGuiのウィンドウの上のクリックは、選択に使わない
			const ImGuiIO& io = ImGui::GetIO();
			if (io.WantCaptureMouse || !ImGui::IsMouseClicked(ImGuiMouseButton_Left) || io.DisplaySize.x <= 0.0f || io.DisplaySize.y <= 0.0f)
			{
				return;
			}

			//	画面上のマウスの位置から、ワールドへ伸びる線を作る
			const float x = io.MousePos.x / io.DisplaySize.x * 2.0f - 1.0f;
			const float y = 1.0f - io.MousePos.y / io.DisplaySize.y * 2.0f;
			const Matrix4x4 toWorld = (_view * _proj).Invert();
			const Vector3 origin = Vector3::Transform(Vector3(x, y, 0.0f), toWorld);
			Vector3 dir = Vector3::Transform(Vector3(x, y, 1.0f), toWorld) - origin;
			dir.Normalize();

			//	当たった物を集める。first=(後回しの度合い, 距離)の順に並べる
			std::vector<std::pair<std::pair<int, float>, std::string>> hits;
			for (const std::string& name : _gameObjectManager.GetAllNames())
			{
				GameObject::GameObject* pObject = _gameObjectManager.GetGameObjectBase(name);
				if (!pObject)
				{
					continue;
				}

				const SRT srt = pObject->GetSRT();
				const std::string type = pObject->GetTypeName();
				Vector3 center = srt.pos;
				Vector3 half = srt.scale * 0.5f;
				int priority = 0;

				if (type == "Tunnel")
				{
					//	scaleは(半径, 長さ)。posは端なので、長さの半分だけ進んだ所が中心
					const Matrix4x4 rot = Matrix4x4::CreateFromYawPitchRoll(srt.rot.y, srt.rot.x, srt.rot.z);
					center += Vector3::Transform(Vector3(0.0f, 1.0f, 0.0f), rot) * (srt.scale.y * 0.5f);
					half = Vector3(srt.scale.x, srt.scale.y * 0.5f, srt.scale.x);
					priority = 1;
				}
				else if (type == "StreetLight")
				{
					center.y += 15.0f;
					half = Vector3(5.0f, 15.0f, 5.0f);
				}
				else if (GameObjects::Ground* pGround = dynamic_cast<GameObjects::Ground*>(pObject))
				{
					const Vector3 size = pGround->GetScale();
					half = Vector3(size.x * 0.5f, 0.1f, size.z * 0.5f);
					priority = 2;	//	ほかに何も無い所をクリックしたときだけ選ぶ
				}
				else if (type == "CameraPointGroup" || type == "SpeedArea")
				{
					priority = 1;	//	中にほかの物が入る範囲は、後回しにする
				}

				//	小さすぎる物もクリックできるようにする
				if (priority != 2)
				{
					half = Vector3(std::max(std::fabs(half.x), 3.0f), std::max(std::fabs(half.y), 3.0f), std::max(std::fabs(half.z), 3.0f));
				}

				float distance = 0.0f;
				if (RayHitBox(origin, dir, center, srt.rot, half, distance))
				{
					hits.push_back({ { priority, distance }, name });
				}
			}

			if (hits.empty())
			{
				return;
			}
			std::sort(hits.begin(), hits.end());

			//	選択中の物をもう一度クリックしたら、その奥の物へ順に切り替える
			size_t index = 0;
			for (size_t i = 0; i < hits.size(); i++)
			{
				if (hits[i].second == m_selectedName)
				{
					index = (i + 1) % hits.size();
					break;
				}
			}
			SelectGameObject(_gameObjectManager, hits[index].second);
		}

		//	名前のオブジェクトを選んで、今の値を入力欄に読み込む(一覧と、画面のクリックで共通)
		void PreviewModeUI::SelectGameObject(GameObject::GameObjectManager& _gameObjectManager, const std::string& _name)
		{
			m_selectedName = _name;

			//	選択が変わった瞬間だけ、そのオブジェクトの今のSRTをTransform欄に読み込む
			GameObject::GameObject* pSelected = _gameObjectManager.GetGameObject<GameObject::GameObject>(m_selectedName);
			if (pSelected)
			{
				SRT srt = pSelected->GetSRT();
				m_pos = srt.pos;
				m_rot = srt.rot;
				m_scale = srt.scale;

				//	作った地面は、Scale欄に大きさ(メッシュのX,Z)を出す
				GameObjects::Ground* pGround = dynamic_cast<GameObjects::Ground*>(pSelected);
				if (pGround && pGround->IsDeletable())
				{
					const Vector3 size = pGround->GetScale();
					m_scale = Vector3(size.x, 1.0f, size.z);
				}
			}

			//	CameraPointならHitRadius/NextPointも読み込む(それ以外なら前回選択時の値が残らないよう初期値に戻す)
			GameObjects::CameraPoint* pCameraPoint = _gameObjectManager.GetGameObject<GameObjects::CameraPoint>(m_selectedName);
			if (pCameraPoint)
			{
				m_hitRadius = pCameraPoint->GetHitRadius();
				m_nextPointName = pCameraPoint->GetNextPointName();
				m_groupName = pCameraPoint->GetGroupName();
				m_cameraOffset[0] = pCameraPoint->GetCameraOffset().x;
				m_cameraOffset[1] = pCameraPoint->GetCameraOffset().y;
				m_cameraOffset[2] = pCameraPoint->GetCameraOffset().z;
				m_isLookatTarget = pCameraPoint->IsLookatTarget();
			}
			else
			{
				m_hitRadius = 30.0f;
				m_nextPointName.clear();
				m_groupName.clear();
				m_cameraOffset[0] = m_cameraOffset[1] = m_cameraOffset[2] = 0.0f;
				m_isLookatTarget = true;
			}

			//	CameraPointGroupなら専用の値も読み込む(それ以外なら前回選択時の値が残らないよう初期値に戻す)
			GameObjects::CameraPointGroup* pCameraPointGroup = _gameObjectManager.GetGameObject<GameObjects::CameraPointGroup>(m_selectedName);
			m_groupPointTurnSpeed = pCameraPointGroup ? pCameraPointGroup->GetPointTurnSpeed() : 0.0f;
		}

		void PreviewModeUI::DebugDraw()
		{
			System::Scene::Scene* pScene = System::Scene::SceneManager::GetInstanse().GetMainScene();
			if (!pScene)
			{
				return;
			}

			//	プレビュー(自由視点)モード中だけウィンドウを出す
			if (pScene->GetCamera().GetMode() != Camera::CameraMode::Preview)
			{
				return;
			}

			GameObject::GameObjectManager& gameObjectManager = pScene->GetGameObjectManager();

			//	画面を左クリックした物を選ぶ
			SelectByClick(gameObjectManager, pScene->GetCamera().GetViewMatrix(), pScene->GetCamera().GetProjMatrix());

			ImGui::SetNextWindowPos(ImVec2(623.0f, 6.0f), ImGuiCond_FirstUseEver);
			ImGui::SetNextWindowSize(ImVec2(529.0f, 637.0f), ImGuiCond_FirstUseEver);
			ImGui::Begin("GameObjectManager");

			//	ウィンドウは1つにまとめ、タブで「共通操作」と「オブジェクト固有の設定」を切り替える
			if (ImGui::BeginTabBar("GameObjectManagerTabs"))
			{
				//	オブジェクトの共有設定を描画
				if (ImGui::BeginTabItem("Common"))
				{
					DebugDrawSelectGameObject(gameObjectManager);
					DebugDrawDeleteButton(gameObjectManager);

					bool changed = DebugDrawTransformFields();

					DebugDrawCreateGameObject(gameObjectManager);

					ApplyTransformToSelected(gameObjectManager, changed);

					DebugDrawSaveButton(gameObjectManager);

					ImGui::EndTabItem();
				}

				//	オブジェクト固有の設定を描画
				if (ImGui::BeginTabItem("Object Details"))
				{
					bool cameraPointChanged = DebugDrawCameraPointFields(gameObjectManager);
					ApplyCameraPointFieldsToSelected(gameObjectManager, cameraPointChanged);

					bool cameraPointGroupChanged = DebugDrawCameraPointGroupFields(gameObjectManager);
					ApplyCameraPointGroupFieldsToSelected(gameObjectManager, cameraPointGroupChanged);

					//	選択中のオブジェクトが調整項目を持っていれば(Playerなど)、その調整欄を描画する
					if (!m_selectedName.empty())
					{
						GameObject::GameObject* pTuningTarget = gameObjectManager.GetGameObjectBase(m_selectedName);
						if (pTuningTarget && pTuningTarget->HasTuning())
						{
							pTuningTarget->DebugDrawTuningUI();
						}
						if (pTuningTarget)
						{
								pTuningTarget->DebugDrawRegisteredUI();	//	持っている物(カメラ・エフェクトなど)の調整欄
						}
					}

					ImGui::EndTabItem();
				}

				//	追従カメラの位置・追従の速さの調整と、その保存
				if (ImGui::BeginTabItem("Camera"))
				{
					CameraTuning::GetInstance().DebugDrawUI();

					ImGui::EndTabItem();
				}

				//	空・太陽・影の調整
				if (ImGui::BeginTabItem("Sky Dome"))
				{
					Camera& camera = pScene->GetCamera();
					pScene->GetSkyDome().DebugDrawImGui(camera.GetLookat() - camera.GetPosition());

					ImGui::EndTabItem();
				}

				ImGui::EndTabBar();
			}

			ImGui::End();
		}

		//	色相(0〜1)から、彩度・明度が最大の虹色を作る
		static Color HueToColor(float _hue)
		{
			float h = _hue * 6.0f;
			float r = std::clamp(std::fabs(h - 3.0f) - 1.0f, 0.0f, 1.0f);
			float g = std::clamp(2.0f - std::fabs(h - 2.0f), 0.0f, 1.0f);
			float b = std::clamp(2.0f - std::fabs(h - 4.0f), 0.0f, 1.0f);
			return Color(r, g, b, 1.0f);
		}

		void PreviewModeUI::DrawSelectionMarker(GameObject::GameObjectManager& _gameObjectManager, const Vector3& _cameraPos)
		{
			if (m_selectedName.empty())
			{
				return;
			}

			//	名前で毎回引き直す(削除・追加されてもダングリングポインタにならない)
			GameObject::GameObject* pSelected = _gameObjectManager.GetGameObjectBase(m_selectedName);
			if (!pSelected)
			{
				return;
			}

			Vector3 pos = pSelected->GetSRT().pos;
			float dx = pos.x - _cameraPos.x;
			float dy = pos.y - _cameraPos.y;
			float dz = pos.z - _cameraPos.z;
			float distance = std::sqrt(dx * dx + dy * dy + dz * dz);
			float radius = std::max(distance * 0.03f, 3.0f);	//	距離に比例(画面上でほぼ一定の大きさ)。近すぎて消えない下限つき

			//	他のオブジェクトに隠れないよう、描く間だけ深度テストを切る
			Renderer::SetDepthEnable(false);
			//	虹色: 時間で色相を回し、内側の球は半周ずらして外側と別の色にする
			float hue = std::fmod(static_cast<float>(std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count()) * 0.5f, 1.0f);
			SphereDrawerDrawWire(pos, radius, HueToColor(hue));
			SphereDrawerDrawWire(pos, radius * 0.4f, HueToColor(std::fmod(hue + 0.5f, 1.0f)));
			Renderer::SetDepthEnable(true);
		}

		//	今存在するオブジェクトを名前で選ぶコンボを描画し、選択が変わったらTransform欄を読み込む
		void PreviewModeUI::DebugDrawSelectGameObject(GameObject::GameObjectManager& _gameObjectManager)
		{
			ImGui::Separator();
			ImGui::Text("Select GameObject (or left click in the view)");

			//	今存在する名前を全部取ってくる
			std::vector<std::string> names = _gameObjectManager.GetAllNames();

			//	名前の一覧をドロップダウンとして表示
			if (ImGui::BeginCombo("Select", m_selectedName.c_str()))
			{
				for (auto& name : names)	//	存在する名前を1個ずつ選択肢として並べる
				{
					bool isSelected = (name == m_selectedName);	//	今の選択と同じ名前ならハイライト表示にする

					if (ImGui::Selectable(name.c_str(), isSelected))	//	クリックされた瞬間だけtrue
					{
						SelectGameObject(_gameObjectManager, name);
					}
				}
				ImGui::EndCombo();
			}
		}

		//	選択中のオブジェクトを削除するボタンを描画する(GameObject::IsDeletable()がtrueのものだけ削除できる)
		void PreviewModeUI::DebugDrawDeleteButton(GameObject::GameObjectManager& _gameObjectManager)
		{
			//	選択中のオブジェクトだけ削除できるようにする(未選択なら何も出さない)
			if (m_selectedName.empty())
			{
				return;
			}

			//	削除してよい型かどうかを調べる(Player・Groundなどシーン側が生ポインタで持つオブジェクトは対象外)
			//	削除できないオブジェクトの場合は、そもそもボタン自体を出さない
			GameObject::GameObject* pTarget = _gameObjectManager.GetGameObjectBase(m_selectedName);
			if (!pTarget || !pTarget->IsDeletable())
			{
				return;
			}

			if (ImGui::Button("Delete"))
			{
				_gameObjectManager.RemoveGameObject(m_selectedName);
				m_selectedName.clear();
			}
		}

		//	Transform欄(Position/Rotation/Scale)を描画する
		bool PreviewModeUI::DebugDrawTransformFields()
		{
			//	何も選択していなければ生成用の値、何か選択していれば選択中オブジェクトの編集用の値になる
			ImGui::Separator();
			ImGui::Text("Transfrom");

			bool changed = false;	//	このフレームでTransform欄の値が変更されたかどうか
			changed |= ImGui::InputFloat3("Position", &m_pos.x);
			changed |= ImGui::InputFloat3("Rotation", &m_rot.x);
			changed |= ImGui::InputFloat3("Scale", &m_scale.x);

			return changed;
		}

		//	生成する種類を選ぶコンボと生成ボタンを描画する
		void PreviewModeUI::DebugDrawCreateGameObject(GameObject::GameObjectManager& _gameObjectManager)
		{
			ImGui::Separator();
			ImGui::Text("Create GameObject");

			const char* typeNames[] = { "Wall", "CameraPoint", "Gool", "StreetLight", "Tunnel", "Slope", "CameraPointGroup", "SpeedArea", "MidPoint", "Ground", "OneWayWall", "MonitorObject" };
			ImGui::Combo("Type", &m_createTypeIndex, typeNames, IM_ARRAYSIZE(typeNames));

			if (!ImGui::Button("Create"))
			{
				return;
			}

			//	最終的にCombo内で選ばれたオブジェクトを作成する
			switch (static_cast<CreatableType>(m_createTypeIndex))
			{
			case CreatableType::Wall:
				CreateGameObject<GameObjects::Wall>(_gameObjectManager, "DebugWall");
				break;
			case CreatableType::CameraPoint:
				CreateGameObject<GameObjects::CameraPoint>(_gameObjectManager, "DebugCameraPoint");
				break;
			case CreatableType::Gool:
				CreateGameObject<GameObjects::Gool>(_gameObjectManager, "DebugGool");
				break;
			case CreatableType::StreetLight:
				CreateGameObject<GameObjects::StreetLight>(_gameObjectManager, "DebugStreetLight");
				break;
				case CreatableType::Slope:
					CreateGameObject<GameObjects::Slope>(_gameObjectManager, "DebugSlope");
					break;
			case CreatableType::Tunnel:
				CreateGameObject<GameObjects::Tunnel>(_gameObjectManager, "DebugTunnel");
				break;
			case CreatableType::CameraPointGroup:
				CreateGameObject<GameObjects::CameraPointGroup>(_gameObjectManager, "DebugCameraPointGroup");
				break;
			case CreatableType::SpeedArea:
				CreateGameObject<GameObjects::SpeedArea>(_gameObjectManager, "DebugSpeedArea");
				break;
			case CreatableType::MidPoint:
				CreateGameObject<GameObjects::MidPoint>(_gameObjectManager, "DebugMidPoint");
				break;
			case CreatableType::Ground:
				CreateGameObject<GameObjects::Ground>(_gameObjectManager, "DebugGround");
				break;
			case CreatableType::MonitorObject:
				CreateGameObject<GameObjects::MonitorObject>(_gameObjectManager, "DebugMonitor");
				break;
			case CreatableType::OneWayWall:
				CreateGameObject<GameObjects::OneWayWall>(_gameObjectManager, "DebugOneWayWall");
				break;
			}
		}

		//	Transform欄の値で指定した型のオブジェクトを1つ生成する(複製にも使える)
		template<typename T>
		void PreviewModeUI::CreateGameObject(GameObject::GameObjectManager& _gameObjectManager, const std::string& _namePrefix)
		{
			//	CSVから読み込んだ名前などと被らないよう、まだ使われていない名前になるまで連番を進める
			//	(被ったままだとAddGameObjectが無視され、既存オブジェクトのSRTを上書きしてしまう)
			std::string name;
			do
			{
				name = _namePrefix + std::to_string(m_createCount++);
			} while (_gameObjectManager.GetGameObjectBase(name) != nullptr);

			_gameObjectManager.AddGameObject<T>(name);
			T* pObject = _gameObjectManager.GetGameObject<T>(name);
			if (pObject)
			{
				SRT srt = pObject->GetSRT();
				srt.pos = m_pos;
				srt.rot = m_rot;
				srt.scale = m_scale;

				//	地面は大きさをメッシュ側で持つ(SRTのスケールは1)。Scale欄のX,Zを大きさにする(1以下のままなら既定の大きさ)
				GameObjects::Ground* pGround = dynamic_cast<GameObjects::Ground*>(pObject);
				if (pGround)
				{
					constexpr float DEFAULT_GROUND_SIZE = 100.0f;
					pGround->SetDeletable(true);	//	ここで作った地面は、パターンのオブジェクトとして削除・保存できる
					pGround->SetScale(m_scale.x > 1.0f ? m_scale.x : DEFAULT_GROUND_SIZE, m_scale.z > 1.0f ? m_scale.z : DEFAULT_GROUND_SIZE);
					pGround->RebuildMesh();
					srt.scale = Vector3(1.0f, 1.0f, 1.0f);
				}


				//	一方通行の壁は板なので、Scale欄が既定のままなら幅40・高さ20にする
				if (dynamic_cast<GameObjects::OneWayWall*>(pObject) && srt.scale.x <= 1.0f && srt.scale.y <= 1.0f)
				{
					srt.scale = Vector3(40.0f, 20.0f, 1.0f);
				}
				//	モニターは、Scale欄が既定のままなら16:9(80x45)にする
				if (dynamic_cast<GameObjects::MonitorObject*>(pObject) && srt.scale.x <= 1.0f && srt.scale.y <= 1.0f)
				{
					srt.scale = Vector3(80.0f, 45.0f, 1.0f);
				}
				pObject->SetSRT(srt);

				//	CameraPointならHitRadius/NextPointも一緒に反映する
				GameObjects::CameraPoint* pCameraPoint = dynamic_cast<GameObjects::CameraPoint*>(pObject);
				if (pCameraPoint)
				{
					pCameraPoint->SetHitRadius(m_hitRadius);
					pCameraPoint->SetNextPointName(m_nextPointName);
					pCameraPoint->SetGroupName(m_groupName);
					pCameraPoint->SetCameraOffset(Vector3(m_cameraOffset[0], m_cameraOffset[1], m_cameraOffset[2]));
					pCameraPoint->SetLookatTarget(m_isLookatTarget);
				}
			}
		}

		//	Transform欄が変更されていれば、選択中のオブジェクトへ書き戻す
		void PreviewModeUI::ApplyTransformToSelected(GameObject::GameObjectManager& _gameObjectManager, bool _changed)
		{
			if (m_selectedName.empty())
			{
				return;
			}

			GameObject::GameObject* pSelected = _gameObjectManager.GetGameObject<GameObject::GameObject>(m_selectedName);
			if (!pSelected)
			{
				//	選択していたオブジェクトが消えていたら選択を解除する
				m_selectedName.clear();
				return;
			}

			//	変更があったときだけ、実際のオブジェクトに書き戻す
			if (_changed)
			{
				SRT srt = pSelected->GetSRT();
				srt.pos = m_pos;
				srt.rot = m_rot;
				srt.scale = m_scale;

				//	作った地面は、Scale欄の値を大きさとしてメッシュを作り直す(変わったときだけ)
				GameObjects::Ground* pGround = dynamic_cast<GameObjects::Ground*>(pSelected);
				if (pGround && pGround->IsDeletable())
				{
					const Vector3 size = pGround->GetScale();
					if (m_scale.x >= 1.0f && m_scale.z >= 1.0f && (size.x != m_scale.x || size.z != m_scale.z))
					{
						pGround->SetScale(m_scale.x, m_scale.z);
						pGround->RebuildMesh();
					}
					srt.scale = Vector3(1.0f, 1.0f, 1.0f);
				}

				pSelected->SetSRT(srt);
			}
		}

		/// <summary>
		/// 選択中がCameraPoint、または(未選択で)生成タイプがCameraPointの時だけ、
		/// 当たり判定半径と次のポイントの選択欄を描画する
		/// </summary>
		/// <returns>このフレームで値が変更されたか</returns>
		bool PreviewModeUI::DebugDrawCameraPointFields(GameObject::GameObjectManager& _gameObjectManager)
		{
			//	選択中ならそのオブジェクトがCameraPointかどうか、未選択なら生成タイプがCameraPointかどうかで表示を決める
			bool isRelevant = false;
			if (!m_selectedName.empty())
			{
				GameObject::GameObject* pSelected = _gameObjectManager.GetGameObjectBase(m_selectedName);
				isRelevant = pSelected && pSelected->GetTypeName() == "CameraPoint";
			}
			else
			{
				isRelevant = static_cast<CreatableType>(m_createTypeIndex) == CreatableType::CameraPoint;
			}

			if (!isRelevant)
			{
				return false;
			}

			ImGui::Separator();
			ImGui::Text("CameraPoint");

			bool changed = false;
			changed |= ImGui::InputFloat("HitRadius", &m_hitRadius);

			//	このポイントのカメラ位置(CameraPosition)のオフセット(ポイントの向き基準。右 / 上 / 後ろ)
			changed |= ImGui::InputFloat3("Camera offset (R/U/Back)", m_cameraOffset);

			//	グループ内の注視点を、このポイント寄り(プレイヤーとの間)に向けるか。プレイヤーに一番近いポイントが向け先になるので、
			//	レールの始点と終点で別々に切り替えられる(Debug Information の「Group Lookat」がOFFのときは、この設定に関係なく向けない)
			changed |= ImGui::Checkbox("Group lookat target", &m_isLookatTarget);

			//	次のポイントを選ぶコンボ(自分自身は選べないようにする)
			if (ImGui::BeginCombo("NextPoint", m_nextPointName.empty() ? "(None)" : m_nextPointName.c_str()))
			{
				if (ImGui::Selectable("(None)", m_nextPointName.empty()))
				{
					m_nextPointName.clear();
					changed = true;
				}

				for (auto& name : _gameObjectManager.GetAllNames())
				{
					if (name == m_selectedName)
					{
						continue;	//	自分自身は次のポイントにできない
					}

					GameObject::GameObject* pObject = _gameObjectManager.GetGameObjectBase(name);
					if (!pObject || pObject->GetTypeName() != "CameraPoint")
					{
						continue;
					}

					bool isSelected = (name == m_nextPointName);
					if (ImGui::Selectable(name.c_str(), isSelected))
					{
						m_nextPointName = name;
						changed = true;
					}
				}
				ImGui::EndCombo();
			}

			//	所属するグループを選ぶコンボ(CameraPointGroupだけが候補)
			if (ImGui::BeginCombo("Group", m_groupName.empty() ? "(None)" : m_groupName.c_str()))
			{
				if (ImGui::Selectable("(None)", m_groupName.empty()))
				{
					m_groupName.clear();
					changed = true;
				}

				for (auto& name : _gameObjectManager.GetAllNames())
				{
					GameObject::GameObject* pObject = _gameObjectManager.GetGameObjectBase(name);
					if (!pObject || pObject->GetTypeName() != "CameraPointGroup")
					{
						continue;
					}

					if (ImGui::Selectable(name.c_str(), name == m_groupName))
					{
						m_groupName = name;
						changed = true;
					}
				}
				ImGui::EndCombo();
			}

			return changed;
		}

		//	選択中がCameraPointGroupの時だけ、専用の値の入力欄を描画する
		bool PreviewModeUI::DebugDrawCameraPointGroupFields(GameObject::GameObjectManager& _gameObjectManager)
		{
			if (m_selectedName.empty())
			{
				return false;
			}

			GameObject::GameObject* pSelected = _gameObjectManager.GetGameObjectBase(m_selectedName);
			if (!pSelected || pSelected->GetTypeName() != "CameraPointGroup")
			{
				return false;
			}

			ImGui::Separator();
			ImGui::Text("CameraPointGroup");

			//	このグループに所属するCameraPointの球の中での、カメラの向きの追従の速さ。0以下なら、カメラ調整タブの共通値を使う
			bool changed = ImGui::InputFloat("Point turn speed (0 = common)", &m_groupPointTurnSpeed);
			if (changed && m_groupPointTurnSpeed < 0.0f)
			{
				m_groupPointTurnSpeed = 0.0f;
			}

			return changed;
		}

		//	CameraPointGroup欄が変更されていれば、選択中のオブジェクトへ書き戻す
		void PreviewModeUI::ApplyCameraPointGroupFieldsToSelected(GameObject::GameObjectManager& _gameObjectManager, bool _changed)
		{
			if (m_selectedName.empty() || !_changed)
			{
				return;
			}

			GameObjects::CameraPointGroup* pSelected = _gameObjectManager.GetGameObject<GameObjects::CameraPointGroup>(m_selectedName);
			if (!pSelected)
			{
				return;
			}

			pSelected->SetPointTurnSpeed(m_groupPointTurnSpeed);
		}

		//	CameraPoint欄が変更されていれば、選択中のオブジェクトへ書き戻す
		void PreviewModeUI::ApplyCameraPointFieldsToSelected(GameObject::GameObjectManager& _gameObjectManager, bool _changed)
		{
			if (m_selectedName.empty() || !_changed)
			{
				return;
			}

			GameObjects::CameraPoint* pSelected = _gameObjectManager.GetGameObject<GameObjects::CameraPoint>(m_selectedName);
			if (!pSelected)
			{
				return;
			}

			pSelected->SetHitRadius(m_hitRadius);
			pSelected->SetNextPointName(m_nextPointName);
			pSelected->SetGroupName(m_groupName);
			pSelected->SetCameraOffset(Vector3(m_cameraOffset[0], m_cameraOffset[1], m_cameraOffset[2]));
			pSelected->SetLookatTarget(m_isLookatTarget);
		}

		//	ファイル名入力欄とSaveボタンを描画し、押されたら全オブジェクトをCSVへ書き出す
		void PreviewModeUI::DebugDrawSaveButton(GameObject::GameObjectManager& _gameObjectManager)
		{
			ImGui::Separator();
			ImGui::Text("Save");
			ImGui::InputText("File", m_saveFileNameBuf, sizeof(m_saveFileNameBuf));

			if (ImGui::Button("Save"))
			{
				//	共通CSVと、専用設定を持つ種類ごとの専用CSVをまとめて書き出す
				bool isSaved = System::StageFile::Save(_gameObjectManager, m_saveFileNameBuf);
				m_saveMessage = isSaved ? std::string("Saved: ") + m_saveFileNameBuf : std::string("Save failed: ") + m_saveFileNameBuf;
			}

			if (!m_saveMessage.empty())
			{
				ImGui::TextWrapped("%s", m_saveMessage.c_str());
			}
		}

	}
}
