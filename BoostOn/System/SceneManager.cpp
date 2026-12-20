#include "System/SceneManager.h"
#include<iostream>
#include"System/FPS.h"
#include"System/Scene.h"


namespace System::Scene
{
	/// <summary>
	/// デストラクタ
	/// 通常は先に Uninit() が呼ばれている。呼ばれていなかったときのために、ここでも Uninit() を呼ぶ
	/// </summary>
	SceneManager::~SceneManager()
	{
		if (!m_sceneMap.empty())
		{
			Uninit();
		}
	}

	/// <summary>
	/// インスタンスを取得
	/// </summary>
	/// <returns>インスタンス参照</returns>
	SceneManager& SceneManager::GetInstanse()
	{
		static SceneManager instanse;
		return instanse;
	}

	/// <summary>
	/// 初期化クラス
	/// </summary>
	void SceneManager::Init()
	{
		//	ロードシーンの素材は、最初に読み込んでおく(読み込みスレッドを使う前に、本体側で行う)
		m_loadScene.Init();
		m_screenFade.Init();
	}

	/// <summary>
	/// 終了処理
	/// </summary>
	void SceneManager::Uninit()
	{
		std::cout << "SceneManager終了処理開始" << std::endl;

		//	読み込み中にウィンドウを閉じたときは、読み込みが終わるまで待つ。読み込んだシーンは初期化済みなので、後始末の対象にする
		if (m_loadFuture.valid())
		{
			m_loadFuture.wait();
		}
		if (m_loadingTarget)
		{
			m_mainScene = m_loadingTarget;
			m_loadingTarget = nullptr;
		}

		//	後始末をするのは、今開いているシーンだけ
		//	(前に開いていたシーンは切り替えのときに後始末済み。一度も開いていないシーンは、何もしなくてよい)
		if (m_mainScene)
		{
			std::cout << "終了するシーン:" << GetMainSceneName() << std::endl;
			m_mainScene->Uninit();
			m_mainScene = nullptr;
		}

		m_sceneMap.clear();
		m_loadScene.Uninit();
		m_screenFade.Uninit();
		m_phase = TransitionPhase::Idle;
		m_fadeAlpha = 0.0f;
		std::cout << "SceneManager終了処理完了" << std::endl;
	}

	/// <summary>
	/// 今のシーンを終了して、予約されたシーンの読み込みを裏で始める
	/// 画面が真っ黒の状態(またはまだシーンがない起動直後)で呼ぶ
	/// </summary>
	void SceneManager::BeginLoad()
	{
		//	現在のシーンの終了処理を回す(本体側で行う)
		if (m_mainScene)
		{
			m_mainScene->Uninit();
			m_mainScene = nullptr;
		}

		std::cout << "シーン変更:" << m_naxtMainSceneName << std::endl;

		m_loadingSceneName = m_naxtMainSceneName;
		m_naxtMainSceneName.clear();
		m_loadingTarget = m_sceneMap[m_loadingSceneName].get();
		m_loadBegin = std::chrono::steady_clock::now();
		m_loadFrameCount = 0;
		m_loadScene.Enter();

		//	ロード画面は、真っ黒から明るくしていく
		m_phase = TransitionPhase::Loading;
		m_fadeAlpha = 1.0f;

		//	次のシーンの初期化を、別のスレッドで始める
		m_loadFuture = std::async(std::launch::async, [pScene = m_loadingTarget]() { pScene->Init(); });
	}

	/// <summary>
	/// 更新処理
	/// 現在選ばれているシーンを更新する。シーンの切り替え中は、フェードとロード画面を進める
	/// </summary>
	void SceneManager::Update(const float& _time)
	{
		//	このフレームでフェードの濃さを変える量
		const float deltaSeconds = (std::min)(System::FPS::GetDeltaSeconds(), MAX_FADE_STEP_SECONDS);
		const float fadeStep = (m_fadeSeconds > 0.0f) ? deltaSeconds / m_fadeSeconds : 1.0f;

		switch (m_phase)
		{
		case TransitionPhase::Idle:
			//	シーンの予約が入っているなら、切り替えを始める
			if (!m_naxtMainSceneName.empty())
			{
				if (m_mainScene)
				{
					m_phase = TransitionPhase::FadeOut;
				}
				else
				{
					//	起動直後は暗くするシーンがないので、すぐに読み込む
					BeginLoad();
				}
				return;
			}
			break;

		case TransitionPhase::FadeOut:
			//	今のシーンは止めたまま暗くする(ゴールなどの切り替え条件が、何度も実行されないように)
			m_fadeAlpha = (std::min)(m_fadeAlpha + fadeStep, 1.0f);
			if (m_fadeAlpha >= 1.0f)
			{
				BeginLoad();
			}
			return;

		case TransitionPhase::Loading:
		{
			++m_loadFrameCount;
			m_loadScene.Update(deltaSeconds);
			m_fadeAlpha = (std::max)(m_fadeAlpha - fadeStep, 0.0f);

			//	裏の初期化が終わったかを調べる(待たない)
			const bool isReady = m_loadFuture.wait_for(std::chrono::seconds(0)) == std::future_status::ready;
			const std::chrono::duration<float> shown = std::chrono::steady_clock::now() - m_loadBegin;

			//	読み込みが終わり、最低表示時間が過ぎ、ロード画面が明るくなりきったら、次へ進む
			if (isReady && shown.count() >= m_minLoadSeconds && m_fadeAlpha <= 0.0f)
			{
				m_phase = TransitionPhase::LoadingOut;
			}
			return;
		}

		case TransitionPhase::LoadingOut:
		{
			++m_loadFrameCount;
			m_loadScene.Update(deltaSeconds);
			m_fadeAlpha = (std::min)(m_fadeAlpha + fadeStep, 1.0f);
			if (m_fadeAlpha < 1.0f)
			{
				return;
			}

			//	真っ黒になった: ロード画面を閉じて、次のシーンに移る
			m_loadFuture.get();	//	裏で例外が起きていたら、ここで本体側に伝わる
			m_mainScene = m_loadingTarget;
			m_loadingTarget = nullptr;
			m_phase = TransitionPhase::FadeIn;

			const auto elapsed = std::chrono::duration_cast<std::chrono::milliseconds>(std::chrono::steady_clock::now() - m_loadBegin);
			std::cout << "シーン読み込み完了:" << m_loadingSceneName << " (" << elapsed.count() << "ms, ロードシーン " << m_loadFrameCount << "フレーム)" << std::endl;
			m_loadingSceneName.clear();

			//	描く前に1回更新して、カメラやライトを整える
			m_mainScene->Update(_time);
			return;
		}

		case TransitionPhase::FadeIn:
			//	明るくしている途中で次の予約が入ったら、今の濃さから暗くする
			if (!m_naxtMainSceneName.empty())
			{
				m_phase = TransitionPhase::FadeOut;
				return;
			}
			m_fadeAlpha = (std::max)(m_fadeAlpha - fadeStep, 0.0f);
			if (m_fadeAlpha <= 0.0f)
			{
				m_phase = TransitionPhase::Idle;
			}
			break;
		}

		//	メインシーンが入っているかどうかを判断
		if (!m_mainScene)
		{
			std::cout << "メインシーンがないぞ" << std::endl;
			return;
		}

		m_mainScene->Update(_time);
	}

	/// <summary>
	/// 描画処理
	/// </summary>
	void SceneManager::Draw()
	{
		//	読み込み中はロードシーン、それ以外はメインシーンを描く
		if (m_loadingTarget)
		{
			m_loadScene.Draw();
		}
		else if (m_mainScene)
		{
			m_mainScene->Draw();
		}
		else
		{
			std::cout << "メインシーンがないぞ" << std::endl;
			return;
		}

		//	フェードの黒い板を、一番上に重ねる
		m_screenFade.Draw(m_fadeAlpha);
	}

	/// <summary>
	/// シーンの変更予約をする
	/// 変更自体はUpdate()内でやる
	/// </summary>
	/// <param name="_sceneName"></param>
	void SceneManager::ChangeMainScene(std::string _sceneName)
	{
		//	引数名が登録されているかを見る
		if (!m_sceneMap.contains(_sceneName))
		{
			std::cout << "ChangeMainSceneの引数[" << _sceneName << "]はありません" << std::endl;
			return;
		}

		//	シーンの予約をする
		m_naxtMainSceneName = _sceneName;
	}
}


