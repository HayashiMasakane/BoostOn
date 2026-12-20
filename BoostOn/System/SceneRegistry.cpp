#include "System/SceneRegistry.h"
#include"System/SceneManager.h"

//	追加するシーンクラス
#include"Scene/TitleScene.h"
#include"Scene/GameStage01.h"


//	グローバル変数
bool g_registered = false;


/// <summary>
/// シーンを追加する関数。
/// 二回目以降は実行できない
/// </summary>
void System::SceneRegistry()
{
	//	実行済みなら弾く
	if (g_registered)
	{
		return;
	}
	g_registered = true;

	System::Scene::SceneManager::GetInstanse().AddScene<Scenes::GameStage01>("GameStage01");
	System::Scene::SceneManager::GetInstanse().AddScene<Scenes::TitleScene>("TitleScene");
	//	シーン切り替えの時間の設定(秒)
	System::Scene::SceneManager::GetInstanse().SetMinLoadSeconds(2.0f);	//	ロード画面を最低でもこの秒数は表示する
	System::Scene::SceneManager::GetInstanse().SetFadeSeconds(0.5f);		//	フェードアウト・フェードインにそれぞれかける秒数(0でフェードなし)

	//	最初のシーン
	System::Scene::SceneManager::GetInstanse().ChangeMainScene("TitleScene");

}
