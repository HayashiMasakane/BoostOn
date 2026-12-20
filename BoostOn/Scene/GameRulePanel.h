#pragma once

namespace GameObjects
{
	class Player;
}

namespace Scenes
{
	struct GameRule;
}

namespace Scenes
{
	//	ImGuiのウィンドウ「Game Rule」を描く。壁で死亡する速さを変えると、その場でプレイヤーへ渡し、Saveでゲームルールに書き出す
	void DrawGameRulePanel(GameObjects::Player& _player);

	//	ゲームルールのCSVから、壁で死亡する速さを読んでプレイヤーへ渡す(シーンの初期化で呼ぶ)
	void ApplyGameRuleToPlayer(GameObjects::Player& _player);

	//	ゲームルールの「前が塞がれたら死亡」の設定を、プレイヤーへ渡す
	void SetFrontBlockedFromRule(GameObjects::Player& _player, const GameRule& _rule);
}
