#include "DebugUI.h"
#include"Application.h"
#include "System/SceneManager.h"
#include "System/Scene.h"
#include "System/Camera.h"
#include "System/CameraTuning.h"
#include "System/PostProcess.h"
#include <algorithm>

namespace System
{
	namespace Debug
	{

		std::vector<std::pair<void*, std::function<void(void)>>> DebugUI::m_debugfunction;

		/// <summary>
		/// ImGuiの初期化を行う
		/// Game初期化時に1回だけ呼ぶ想定
		/// </summary>
		/// <param name="device">DirectX11のデバイス</param>
		/// <param name="context">DirectX11のデバイスコンテキスト</param>
		void DebugUI::Init(ID3D11Device* device, ID3D11DeviceContext* context)
		{

			IMGUI_CHECKVERSION();
			ImGui::CreateContext();
			ImGuiIO& io = ImGui::GetIO();
			io = ImGui::GetIO();
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;     // Enable Keyboard Controls
			io.ConfigFlags |= ImGuiConfigFlags_NavEnableGamepad;      // Enable Gamepad Controls

			// Setup Dear ImGui style
			ImGui::StyleColorsDark();
			//ImGui::StyleColorsLight();

			io.Fonts->Clear();

			ImFontConfig cfg;
			cfg.OversampleH = 2;
			cfg.OversampleV = 1;
			cfg.MergeMode = false;

			// メイリオ or Yu Gothic を推奨（Windows 11 標準搭載）
			io.Fonts->AddFontFromFileTTF(
				"C:\\Windows\\Fonts\\meiryo.ttc",
				18.0f,
				&cfg,
				io.Fonts->GetGlyphRangesJapanese()   // ← ここが重要
			);
			io.Fonts->Build();

			// Setup Platform/Renderer backends
			ImGui_ImplWin32_Init(Application::GetWindow());
			ImGui_ImplDX11_Init(device, context);
		}

		/// <summary>
		/// ImGuiの終了処理を行う
		/// Game終了時に1回だけ呼ぶ想定
		/// </summary>
		void DebugUI::DisposeUI() {
			// Cleanup
			ImGui_ImplDX11_Shutdown();
			ImGui_ImplWin32_Shutdown();
			ImGui::DestroyContext();
		}

		// デバッグ表示関数の登録

		/// <summary>
		/// IMGUIを登録する
		/// Scene::OnInit()で使う想定
		/// Releaseビルドではデバッグ表示を使わないので、登録しない
		/// </summary>
		/// <param name="_owner">シーンポインタ</param>
		/// <param name="f"></param>
		void DebugUI::RedistDebugFunction(void* _owner, std::function<void(void)> f) {
#ifdef _DEBUG
			m_debugfunction.emplace_back(_owner, std::move(f));
#endif
		}

		/// <summary>
		/// _ownerが登録した分だけまとめて削除する
		/// Scene::Uninit()で使う想定(シーンを行き来したときの二重登録を防ぐため)
		/// </summary>
		/// <param name="_owner">RedistDebugFunction()に渡したのと同じポインタ</param>
		void DebugUI::RemoveDebugFunctions(void* _owner) {
			m_debugfunction.erase(
				std::remove_if(
					m_debugfunction.begin(),
					m_debugfunction.end(),
					[_owner](const std::pair<void*, std::function<void(void)>>& entry)
					{
						return entry.first == _owner;
					}),
				m_debugfunction.end());
		}

		/// <summary>
		/// ImGuiの描画処理を行う
		/// 毎フレームGameDraw()から呼ぶ想定
		/// Releaseビルドではデバッグ画面を出さないので、何もしない
		/// </summary>
		void DebugUI::Render() {
#ifndef _DEBUG
			return;
#endif
			// ImGuiの新しいフレームを開始
			ImGui_ImplDX11_NewFrame();
			ImGui_ImplWin32_NewFrame();
			ImGui::NewFrame();

			//	F11で、デバッグの窓をまとめて隠す・戻す
			static bool s_isVisible = true;
			if (ImGui::IsKeyPressed(ImGuiKey_F11, false))
			{
				s_isVisible = !s_isVisible;
			}
			//	隠している間は窓を1つも作らない(見えない窓がマウスを受け取らないように、フレームはここで閉じる)
			if (!s_isVisible)
			{
				ImGui::EndFrame();
				return;
			}

			// ウィンドウとデバッグ情報の描画
			ImGui::Begin("Debug Information");
			ImGuiIO& io = ImGui::GetIO();
			ImGui::Text("Application average %.3f ms/frame (%.1f FPS)", 1000.0f / io.Framerate, io.Framerate);

			ImGui::Separator();


			// 画面サイズの変更(ウィンドウ枠のドラッグ・最大化でも変更できる)
			ImGui::Text("Screen Size: %u x %u", Application::GetWidth(), Application::GetHeight());
			{
				struct SizePreset { const char* label; uint32_t width; uint32_t height; };
				static const SizePreset presets[] =
				{
					{ "960x540", 960, 540 },
					{ "1280x720", 1280, 720 },
					{ "1600x900", 1600, 900 },
					{ "1920x1080", 1920, 1080 },
				};
				for (size_t i = 0; i < std::size(presets); ++i)
				{
					if (i > 0) { ImGui::SameLine(); }
					if (ImGui::Button(presets[i].label))
					{
						Application::SetScreenSize(presets[i].width, presets[i].height);
					}
				}
			}

			ImGui::Separator();

			//  シーンの切り替え。選んだシーンは次のUpdateで切り替わる(終了処理→初期化)
			{
				System::Scene::SceneManager& sceneManager = System::Scene::SceneManager::GetInstanse();
				const std::string currentSceneName = sceneManager.GetMainSceneName();
				if (ImGui::BeginCombo("Scene", currentSceneName.c_str()))
				{
					for (const std::string& sceneName : sceneManager.GetSceneNames())
					{
						const bool isCurrent = (sceneName == currentSceneName);
						if (ImGui::Selectable(sceneName.c_str(), isCurrent) && !isCurrent)
						{
							sceneManager.ChangeMainScene(sceneName);
						}
						if (isCurrent)
						{
							ImGui::SetItemDefaultFocus();
						}
					}
					ImGui::EndCombo();
				}
			}

			System::Scene::Scene* pScene = System::Scene::SceneManager::GetInstanse().GetMainScene();
			if (pScene)
			{
				// カメラモードの切り替えの現在モードを取得
				Camera& camera = pScene->GetCamera();
				bool isPreview = (camera.GetMode() == Camera::CameraMode::Preview);


				//  ImGui::Checkboxでプレビューモードの切り替え
				if (ImGui::Checkbox("Preview Camera", &isPreview))
				{

					camera.SetMode(isPreview ? Camera::CameraMode::Preview : Camera::CameraMode::Game);
				}

				//  デバッグ用の見た目(当たり判定・カメラレールなどの可視化)の切り替え。プレビューモードに入らなくても使える
				//  初期位置に戻す(シーンを最初から読み込み直す。プレイヤー・カメラが最初の状態になる)。プレビューカメラの右に置く
					//  カメラ調整の値はそのまま残る。プレビューモードで追加・移動した物は、保存していなければ元に戻る
					ImGui::SameLine();
					if (ImGui::Button("Reset to start"))
					{
						System::Scene::SceneManager::GetInstanse().ReloadMainScene();
					}

					bool isDebugDraw = pScene->GetGameObjectManager().IsDebugDraw();
				if (ImGui::Checkbox("Debug Draw", &isDebugDraw))
				{
					pScene->GetGameObjectManager().SetDebugDraw(isDebugDraw);
				}

				//  グループ内で注視点をカメラポイント寄り(プレイヤーとの間)にするかの切り替え。プレビューモードに入らなくても使える
				//  OFFなら常にプレイヤーを見る。寄せる割合と速さは、カメラ調整タブ(プレビューモード)で設定する
				CameraTuning& cameraTuning = CameraTuning::GetInstance();
				bool isGroupLookat = cameraTuning.params.groupLookatEnabled >= 0.5f;
				if (ImGui::Checkbox("Group Lookat", &isGroupLookat))
				{
					cameraTuning.params.groupLookatEnabled = isGroupLookat ? 1.0f : 0.0f;
				}

				//  レール(つながったCameraPoint)の一部のポイントに当たっている間、Group Lookatを止めるかの切り替え(単体のポイントでは止めない)
				bool isGroupLookatOffOnRail = cameraTuning.params.groupLookatOffOnRail >= 0.5f;
				if (ImGui::Checkbox("Group Lookat OFF on rail point", &isGroupLookatOffOnRail))
				{
					cameraTuning.params.groupLookatOffOnRail = isGroupLookatOffOnRail ? 1.0f : 0.0f;
				}

				//	セルルック調(ポストプロセス)の切り替えと調整。どのシーンでも共通
				{
					System::PostProcess::CelLookSettings& cel = System::PostProcess::celLook;
					ImGui::Checkbox("Cel Look", &cel.enabled);
					if (ImGui::TreeNode("Cel Look Settings"))
					{
						ImGui::PushItemWidth(120.0f);
						ImGui::SliderFloat("Levels", &cel.levels, 2.0f, 12.0f, "%.0f");
						ImGui::SliderFloat("Line Width", &cel.lineWidth, 0.5f, 4.0f, "%.1f");
						ImGui::SliderFloat("Line Strength", &cel.lineStrength, 0.0f, 1.0f, "%.2f");
						ImGui::SliderFloat("Depth Edge", &cel.depthEdge, 0.01f, 0.5f, "%.2f");
						ImGui::SliderFloat("Color Edge", &cel.colorEdge, 0.05f, 2.0f, "%.2f");
						ImGui::SliderFloat("Saturation", &cel.saturation, 0.0f, 2.0f, "%.2f");
						ImGui::PopItemWidth();
						if (ImGui::Button("Save##cel")) { cel.Save(); }
						ImGui::SameLine();
						if (ImGui::Button("Load##cel")) { cel.Load(); }
						ImGui::TreePop();
					}
				}

				//  現在のモードを表示
				if (isPreview)
				{
					ImGui::Text("PreviewMode");
				}
				else
				{
					ImGui::Text("GameMode");
				}

			}

			ImGui::End();

			// デバッグ関数の実行
			//	シーンの読み込み中は呼ばない(別スレッドの Init が一覧へ追加している最中で、シーンも作りかけのため)
			if (!System::Scene::SceneManager::GetInstanse().IsLoading())
			{
				for (auto& entry : m_debugfunction)
				{
					entry.second();
				}
			}

			// フレームのレンダリングを完了
			ImGui::Render();
			ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
		}

	}
}
