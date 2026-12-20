#pragma once
#include<string>
#include<vector>
#include"GameObject/Player.h"
#include"GameObject/Wall.h"
#include"GameObject/Tunnel.h"

namespace Scenes
{
	/// <summary>
	/// ドリフト中に、進行方向の壁へ近づくほどプレイヤーを遅くする
	/// プレイヤーと壁の両方を使う計算なので、オブジェクトには持たせず、ステージ側で行って結果(倍率)だけをPlayerへ渡す
	/// 値はImGuiで変更でき、減速する範囲(減速エリア)を地面に描ける
	/// </summary>
	class DriftWallBrake
	{
	private:
		static constexpr const char* CSV_PATH = "Data/Player/DriftBrake.csv";

		float m_range = 200.0f;		//	壁までの距離がこれより短くなったら遅くし始める
		float m_minRate = 0.2f;		//	壁の目の前での移動量の倍率
		bool m_isShowArea = true;	//	減速エリアを描くか(「Debug Draw」がONのとき)

		float m_lastDistance = -1.0f;	//	直近に調べた、進行方向の壁までの距離(調べていない・壁が無いときは負)
		float m_lastRate = 1.0f;		//	直近にプレイヤーへ渡した倍率
		std::string m_message;			//	直近の保存・読み込みの結果

		//	壁1枚ぶんの減速エリアを、プレイヤーがいる側の地面に描く
		void DrawWallArea(const SRT& _wall, const Vector3& _playerPos, float _playerRadius) const;

	public:
		/// <summary>
		/// 進行方向の壁までの距離を調べて、移動量の倍率をプレイヤーへ渡す(当たり判定の後に毎フレーム呼ぶ)
		/// ドリフト中でない・自動操縦中は1(遅くしない)
		/// </summary>
		/// <param name="_player">プレイヤー</param>
		/// <param name="_walls">ステージの壁</param>
		/// <param name="_tunnels">ステージのトンネル</param>
		/// <param name="_playerRadius">壁との当たり判定に使う、プレイヤーの球の半径</param>
		void Apply(GameObjects::Player& _player,
			const std::vector<GameObjects::Wall*>& _walls,
			const std::vector<GameObjects::Tunnel*>& _tunnels,
			float _playerRadius);

		//	減速エリア(壁に近いほど赤く、遠いほど黄色く薄い)を描く。OnDebugDraw から呼ぶ
		void DrawArea(const Vector3& _playerPos,
			const std::vector<GameObjects::Wall*>& _walls,
			const std::vector<GameObjects::Tunnel*>& _tunnels,
			float _playerRadius) const;

		//	値の調整欄(ImGuiのウィンドウ「Drift Brake」)
		void DrawPanel();

		//	値の読み込み・保存(CSV)。ファイルが無ければ初期値のまま
		bool Load();
		bool Save() const;
	};
}
