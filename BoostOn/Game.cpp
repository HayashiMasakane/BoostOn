#include "Game.h"
#include"System/FPS.h"
#include"System/Renderer.h"
#include"System/SceneManager.h"
#include"System/SceneRegistry.h"
#include"System/InputManager.h"
#include"System/DebugUI.h"
#include"System/Scene.h"
#include"System/PostProcess.h"
#include<Windows.h>
#include<objbase.h>
#include<iostream>


namespace
{
	bool g_isComInitialized = false;	//	COMの開始に成功したか(成功したときだけ、終了を呼ぶ)
}

/// <summary>
/// ゲームに必要な物を初期化
/// </summary>
void GameInit()
{
	//	COM(音の再生で使うWindowsの仕組み)は、ゲーム全体で1回だけ、本体側のスレッドで開始する
	//	マルチスレッド指定にしておくと、シーンを読み込む別スレッドからも、音の部品を作れる
	const HRESULT comResult = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
	g_isComInitialized = SUCCEEDED(comResult);
	if (!g_isComInitialized)
	{
		std::cout << "COMの開始に失敗しました: " << std::hex << comResult << std::dec << std::endl;
	}

	Renderer::Init();

	//	ポストプロセスは、Rendererと同じ全部staticのクラス。アプリで1組だけ作る(Rendererの初期化の後)
	System::PostProcess::Init();

	System::Debug::DebugUI::Init(Renderer::GetDevice(), Renderer::GetDeviceContext());


	//	シーン関係の初期化
	System::Scene::SceneManager::GetInstanse().Init();
	System::SceneRegistry();


}

/// <summary>
/// GameInit()で初期化した物を終了処理
/// </summary>
void GameUninit()
{
	System::Scene::SceneManager::GetInstanse().Uninit();

	System::Debug::DebugUI::DisposeUI();

	//	ポストプロセスの手放しは、Rendererの終了処理より前
	System::PostProcess::Uninit();

	Renderer::Uninit();

	//	音の部品の後始末(SceneManagerの終了処理)がすべて済んでから、COMを終了する
	if (g_isComInitialized)
	{
		CoUninitialize();
		g_isComInitialized = false;
	}

}

/// <summary>
/// ゲームループ
/// </summary>
void GameLoop()
{
	uint64_t deltaTime = 0;

	// フレームの待ち時間を計算する
	static System::FPS fpsrate(60);

	// 前回実行されてからの経過時間を計算する
	deltaTime = fpsrate.BeginFrame();

	GameUpdate(deltaTime);
	GameDraw();

	fpsrate.EndFrame();
}

/// <summary>
///	ゲームの更新
/// </summary>
void GameUpdate(const uint64_t& _deltaTime)
{
	System::Input::InputManager::GetInstance().Update();

	System::Scene::SceneManager::GetInstanse().Update(_deltaTime);

}

/// <summary>
/// ゲーム画面の描画
/// </summary>
void GameDraw()
{
	Renderer::Begin();

	// シーンマネージャの描画
	System::Scene::SceneManager::GetInstanse().Draw();

	//	アイリスフェードは、ゲーム画面(UIを含む)の上から覆う。デバッグUIは操作できるように、この後に描く
	System::PostProcess::DrawIris();

	// デバッグUIの描画
	System::Debug::DebugUI::Render();

	// レンダリング後処理
	Renderer::End();

}

/// <summary>
/// 画面サイズ変更時の処理
/// バックバッファへの参照を手放してからスワップチェーンを作り直し、ポストプロセスの描画先も作り直す
/// (ポストプロセスは全シーンで1組なので、どのシーンにいても、これで足りる)
/// </summary>
void GameResize(std::uint32_t _width, std::uint32_t _height)
{
	System::PostProcess::ReleaseBackBufferRefs();

	Renderer::Resize(_width, _height);

	System::PostProcess::Resize();
}
