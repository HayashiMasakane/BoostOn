#pragma once
#include<memory>
#include<string>
#include<vector>
#include<algorithm>
#include<unordered_map>
#include"System/SceneRegistry.h"
#include<future>
#include<chrono>
#include"Scene/LoadScene.h"
#include"Scene/ScreenFade.h"


namespace System
{
	namespace Scene
	{
		class Scene;

		/// <summary>
		/// シーンの生成管理をするシングルトンクラス
		/// シーンはマップで管理する
		/// シーンの追加はSceneRegistry()でやる
		/// </summary>
		class SceneManager
		{
		private:
			friend void System::SceneRegistry();	//	scene追加関数

			std::unordered_map < std::string, std::unique_ptr<Scene>> m_sceneMap;

			Scene* m_mainScene = nullptr;
			std::string m_naxtMainSceneName;

			//	--- 非同期の読み込み ---
			//	読み込み中のシーン(nullptrでなければ読み込み中。この間は、ロードシーンを更新・描画する)
			Scene* m_loadingTarget = nullptr;
			std::string m_loadingSceneName;
			std::future<void> m_loadFuture;					//	別スレッドで動く Init の完了待ち
			std::chrono::steady_clock::time_point m_loadBegin;	//	読み込みを始めた時刻(ログ用)
			int m_loadFrameCount = 0;						//	読み込み中に回ったフレーム数(ログ用)
			Scenes::LoadScene m_loadScene;

			//	--- シーン切り替えの演出 ---
			//	切り替えは FadeOut → Loading → LoadingOut → FadeIn → Idle の順に進む
			enum class TransitionPhase
			{
				Idle,		//	切り替え中ではない
				FadeOut,	//	今のシーンを暗くしていく(シーンの更新は止める)
				Loading,	//	ロード画面を明るくして表示し、読み込み完了と最低表示時間を待つ
				LoadingOut,	//	ロード画面を暗くしていく
				FadeIn,		//	次のシーンを明るくしていく
			};
			static constexpr float MAX_FADE_STEP_SECONDS = 0.05f;	//	処理が重いフレームで、フェードが一気に飛ばないための上限
			TransitionPhase m_phase = TransitionPhase::Idle;
			float m_fadeAlpha = 0.0f;		//	画面に重ねる黒の濃さ(0=見えない、1=真っ黒)
			float m_fadeSeconds = 0.5f;		//	フェードアウト・フェードインにそれぞれかける秒数
			float m_minLoadSeconds = 2.0f;	//	ロード画面を最低でも表示する秒数
			Scenes::ScreenFade m_screenFade;

		private:
			//	今のシーンを終了して、予約されたシーンの読み込みを裏で始める
			void BeginLoad();
			SceneManager()=default;
			~SceneManager();
			SceneManager(const SceneManager&) = delete;
			SceneManager operator= (const SceneManager&) = delete;


			template<typename T>
			void AddScene(std::string _sceneName);

		public:
			static SceneManager& GetInstanse();

			void Init();
			void Uninit();
			void Update(const float& _time);
			void Draw();

			void ChangeMainScene(std::string _sceneName);

			//	ロード画面を最低でも何秒表示するかを決める(読み込みが早く終わっても、この秒数は待つ)
			//	読み込みの方が長くかかる場合は、読み込みが終わるまで表示する
			void SetMinLoadSeconds(float _seconds) { m_minLoadSeconds = (std::max)(_seconds, 0.0f); }

			//	フェードアウト・フェードインにそれぞれ何秒かけるかを決める(0でフェードなし)
			void SetFadeSeconds(float _seconds) { m_fadeSeconds = (std::max)(_seconds, 0.0f); }

			//	今のメインシーンを最初から読み込み直す(初期位置に戻す)。次のUpdateで、終了処理→初期化が行われる
			void ReloadMainScene()
			{
				for (auto& pair : m_sceneMap)
				{
					if (pair.second.get() == m_mainScene)
					{
						m_naxtMainSceneName = pair.first;
						return;
					}
				}
			}

			//	次のシーンを裏で読み込んでいる最中か
			//	この間は、読み込み中のシーンや、Initが書き込む共有の物に、本体側から触れないこと
			bool IsLoading() const { return m_loadingTarget != nullptr; }

			//	現在描画・更新されているメインシーンを取得(ないならnullptr。読み込み中もnullptr)
			Scene* GetMainScene() const { return m_mainScene; }

			//	今のメインシーンの登録名を取得する(メインシーンがなければ空文字)
			std::string GetMainSceneName() const
			{
				for (const auto& pair : m_sceneMap)
				{
					if (pair.second.get() == m_mainScene)
					{
						return pair.first;
					}
				}
				return std::string();
			}

			//	登録されている全シーンの名前を、名前順で取得する(デバッグUIのシーン切り替え用)
			std::vector<std::string> GetSceneNames() const
			{
				std::vector<std::string> names;
				names.reserve(m_sceneMap.size());
				for (const auto& pair : m_sceneMap)
				{
					names.push_back(pair.first);
				}
				std::sort(names.begin(), names.end());
				return names;
			}

		};

	}


}

#include<Windows.h>
namespace System
{
	namespace Scene
	{
		/// <summary>
		/// シーンを追加するプライベート関数
		/// フレンドである SceneRegistry からのみ呼び出される
		/// </summary>
		/// <typeparam name="T">派生シーンクラス</typeparam>
		/// <param name="_sceneName">登録するシーン名</param>
		template<typename T>
		inline void SceneManager::AddScene(std::string _sceneName)
		{
			// すでに存在するなら警告して終了
			if (m_sceneMap.contains(_sceneName))
			{
				std::string msg = "[" + _sceneName + "] はすでに登録されています。";
				MessageBoxA(nullptr, msg.c_str(), "警告", MB_OK | MB_ICONWARNING);
				return;
			}

			// Scene を継承しているかチェック（コンパイル時）
			static_assert(std::is_base_of<Scene, T>::value,
				"AddScene<T> : T は Scene を継承している必要があります");

			// シーンを生成して map に登録
			m_sceneMap[_sceneName] = std::make_unique<T>();
		}

	}


}
