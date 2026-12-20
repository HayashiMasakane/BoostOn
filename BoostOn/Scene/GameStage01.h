#pragma once
#include"System/Scene.h"
#include<memory>
#include<vector>
#include "System/Cube.h"
#include"System/Beziercurve.h"

#include"GameObject/Player.h"
#include"GameObject/StartObject.h"
#include"GameObject/Wall.h"
#include"GameObject/Ground.h"
#include"Scene/DriftWallBrake.h"
#include"Scene/StageCollision.h"
#include"GameObject/Gool.h"
#include"GameObject/Tunnel.h"
#include"GameObject/Slope.h"
#include"System/MapGenerator.h"
#include"Scene/GameReferee.h"
#include"System/HumanDriver.h"
#include"System/FollowCamera.h"
#include"GameObject/CameraPoint.h"
#include"GameObject/CameraPointGroup.h"


namespace Scenes
{


	class GameStage01 :public System::Scene::Scene
	{
	private:
		BGM* m_pBgm = nullptr;	//	ステージの曲(所有はSoundManager)

		GameObjects::Player* m_pPlayer;
		Vector3 m_prevPlayerPos = Vector3(0.0f, 0.0f, 0.0f);	//	壁ずり計算用。前フレーム(壁判定後)のプレイヤー座標
		float m_playerWallRadius = 5.0f;						//	壁との当たり判定に使うプレイヤーの球の半径
		DriftWallBrake m_driftBrake;	//	ドリフト中の壁の手前の減速(計算・調整欄・減速エリアの描画)
		//	地面は1枚だけ(最初の状態のまま)。プレイヤーが進むごとに、その真下へ移す(FollowGround)
		static constexpr float GROUND_DIVIDE_COUNT = 100.0f;	//	地面のメッシュの分割数(Ground の既定値 m_divx と同じ。テクスチャは1分割ごとに繰り返す)
		GameObjects::Ground* m_pGround = nullptr;

		//	マップ自動生成。プレイヤーの位置に合わせて、パターンを2つ先まで生成する
		System::MapGenerator m_mapGenerator;
		static constexpr int CHECKPOINT_AFTER_PATTERNS = 5;	//	何個パターンを生成するごとに、チェックポイントを置くか

		//	自動運転(確認用)。ONの間は、道の真ん中の線を目安に、人が運転しているようにプレイヤーを走らせる。パネルは「Auto Drive」
		System::HumanDriver m_humanDriver;
		bool m_isAutoDrive = false;

		//	地面に投影する道路マスク(自動生成したパターンの、壁が占めていないマスが道路)
		System::RoadMask m_roadMask;
		Vector3 m_goalPos = Vector3(0.0f, 0.0f, 0.0f);	//	触れたゴールの位置(ゴール演出のカメラの位置)

		//	地面・坂に乗る処理の状態と調整値
		StageCollision::SlopeState m_slope;

		//	カメラ関係
		System::Math::BezierCurve3 m_cameraFovBezierCurve;		//	カメラのFov
		float m_cameraScale = 1.0f;								//	カメラのサイズ



		//	追従カメラ(CameraPoint によるアンカー・レール・注視点も含む。TestScene と同じ処理)
		System::FollowCamera m_followCamera;

		//	プレイヤーが位置を決めるカメラ(TestSceneと同じ)。カメラポイントや壁の回避が働く間は、追従カメラを使う


		//	ゲームの終了判定(ルールは GameRule::DEFAULT_PATH のCSV)
		GameReferee m_referee;

		//	復帰地点(通過中のパターンのスタート)
		//	スタート画面(3・2・1・START)。情報はすべて StartObject が持つ。Scene は、作る・車を止める・消す、だけを行う
		GameObjects::StartObject* m_pStart = nullptr;	//	削除したらnullptr
		bool m_hasPatternStart = false;								//	パターンのスタートを、復帰地点に登録したことがあるか
		Vector3 m_patternStartPos = Vector3(0.0f, 0.0f, 0.0f);		//	最後に登録したパターンのスタート(別のパターンに移ったときだけ登録し直すため)

		//	ドリフト解除の記録(記録先は DriftResult::GetLast())
		bool m_wasDrifting = false;		//	直前フレームにドリフトしていたか(解除した瞬間を検出するため)
		float m_driftSpeed = 0.0f;		//	ドリフト中の直近の速さ(解除した瞬間はブーストが乗るので、その直前の値を覚えておく)

		//	リザルト表示
		bool m_isResultShown = false;	//	リザルトのパネルを出したか(出した後は、Spaceでタイトルへ移る)


	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate()override;
		void OnDraw()override;
		void OnDebugDraw()override;
		void OnPreviewUpdate()override;	//	プレビュー中のカメラに、Cameraタブの調整値を反映する
		float GetFocusYaw() const override { return m_pPlayer ? m_pPlayer->GetSRT().rot.y : 0.0f; }
		float GetCameraPointBlend() const override { return m_followCamera.GetCameraPointBlend(); }
		//	被写界深度の自動ピントは、車(少し上)に合わせる
		bool GetFocusPosition(Vector3& _outPosition) const override
		{
			if (m_pPlayer == nullptr)
			{
				return false;
			}
			_outPosition = m_pPlayer->GetSRT().pos + Vector3(0.0f, 4.0f, 0.0f);
			return true;
		}


		//	自動運転
		void UpdateAutoDrive();			//	ONの間、運転役が決めた入力をプレイヤーへ渡す
		void DebugDrawAutoDrivePanel();	//	ON/OFFと走り方の調整

		//	ゴールの演出
		void UpdateGoolDirection();	//	ゴールの演出

		//	リザルトを、ゲーム画面に重ねて出す。出した後は、Spaceでタイトルへ移る(ゲーム終了後、毎フレーム呼ぶ)
		void UpdateResult();
		//	スタート画面を進める。数えている間は車を止める。STARTを出し終わったら、スタートオブジェクトを消す
		void UpdateStart();
		static constexpr int MONITOR_CAMERA_COUNT = 2;	//	このシーンで使うモニター用カメラの台数(最大5。増やすほど重くなる)
		//	役割ごとのサブカメラ(Surveillance・LookAhead)を動かして、モニターに映す
		void UpdateMonitorCamera();
		bool m_hasSurveillanceEye = false;		//	Surveillance用のCameraPointを一度でも通ったか
		bool m_wasPlayerDead = false;			//	前のフレームで車が死亡していたか(復帰を見つける)
		//	モニターのためにカメラを動かす範囲(車からの前後の距離)。これより遠いモニターは黒くして、撮る負荷を減らす
		static constexpr float MONITOR_ACTIVE_AHEAD = 2000.0f;
		static constexpr float MONITOR_ACTIVE_BEHIND = 200.0f;
		Vector3 m_surveillanceEye{};			//	Surveillanceカメラの位置(次のポイントを通るまで保つ)

		//	復帰地点を、通過中のパターンのスタートにする(古いパターンは消えるので、後ろの地点に戻らないように)
		void UpdateRespawnPoint();

		//	ドリフトの記録
		void UpdateDriftRecord(const std::vector<GameObjects::Wall*>& _walls);	//	ドリフトを解除した瞬間に、壁との距離と速さを記録する
		float GetNearestWallDistance(const Vector3& _pos, const std::vector<GameObjects::Wall*>& _walls) const;	//	車の当たり判定の球から、一番近い壁までの水平方向の距離(触れていれば0。壁が無ければ最大値)


		//	カメラ関係

		//	地面の移動と高さ、当たった後の扱い(判定そのものは StageCollision)
		void FollowGround();	//	地面を、プレイヤーの真下へ移す(テクスチャの模様が流れないよう、マスの大きさの整数倍の位置に揃える)
		float SampleGroundHeight(const Vector3& _pos) const;	//	指定位置(XZ)の真下の地面の高さ(地面の範囲の外なら0)
		bool UpdateCollisionPlayerGool(const std::vector<GameObjects::Gool*>& _gools);	//	ゴールに触れたらtrue
		void UpdateCheckpoint(const std::vector<GameObjects::Checkpoint*>& _checkpoints);	//	チェックポイントに触れたら、プレイヤーのリスポーン地点として登録する


		//	デバック関係
		void Debug_CameraPos();
		void Debug_Player();

	public:
		GameStage01() = default;
		~GameStage01() = default;

	};

}
