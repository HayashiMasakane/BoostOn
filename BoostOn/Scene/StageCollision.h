#pragma once
#include<functional>
#include<vector>
#include"GameObject/Player.h"
#include"GameObject/Wall.h"
#include"GameObject/Tunnel.h"
#include"GameObject/Slope.h"
#include"GameObject/OneWayWall.h"
#include"GameObject/SpeedArea.h"
#include"GameObject/Checkpoint.h"
#include"GameObject/Gool.h"
#include"System/GameObjectManager.h"
#include"System/FollowCamera.h"

//	ステージのオブジェクト同士の当たり判定(TestScene と GameStage01 で共通)
//	オブジェクトの取得は、シーンが OnUpdate の最初に CollectStageObjects で行い、各判定へ渡す
namespace Scenes::StageCollision
{
	//	当たり判定の相手になるオブジェクトの一覧。そのフレームの間だけ使う(次のフレームには削除されているかもしれない)
	struct StageObjects
	{
		std::vector<GameObjects::Wall*> walls;
		std::vector<GameObjects::Tunnel*> tunnels;
		std::vector<GameObjects::Slope*> slopes;
		std::vector<GameObjects::OneWayWall*> oneWayWalls;
		std::vector<GameObjects::SpeedArea*> speedAreas;
		std::vector<GameObjects::Checkpoint*> checkpoints;
		std::vector<GameObjects::Gool*> gools;
	};

	//	地面・坂に乗る処理の状態と調整値(Playerは地面や坂を知らないので、Sceneが持つ)
	struct SlopeState
	{
		bool isAirborne = false;			//	坂から飛び出して宙に浮いている最中か(浮いている間は坂・地面に吸着せず、車体の傾きも変えない)
		bool wasCenterOnSlope = false;		//	直前フレームに車体の中心が坂の上にいたか(上昇速度の計算用)
		float prevCenterHeight = 0.0f;		//	直前フレームの、車体の中心の真下の坂の表面の高さ(上昇速度の計算用)
		bool wasOnSlope = false;			//	直前フレームに坂の上にいたか(坂から離れた瞬間を検出するため)
		float riseSpeed = 0.0f;				//	坂を登っている間の上昇速度(坂から飛び出すときの初速に使う)
		float snapHeight = 20.0f;			//	坂の表面からこれ以上離れた高さ(ジャンプ中の上空や、坂の中など)にいる間は坂に吸着しない
		float pitchRate = 0.15f;			//	坂に合わせて車体を前後に傾けるときのなめらかさ(0〜1)
		float sideWallMargin = 5.0f;		//	坂の側面(三角形の壁)の上端からこれ以上高い位置にいれば、側面にぶつからない
		float curbHeight = 5.0f;			//	側面の壁の高さがこれ以下の低い角は、壁ではなく段差として扱い、そのまま坂に乗れる
		float halfLength = 10.0f;			//	車体の前後の半分の長さ。この距離だけ前と後ろの地点でも高さを調べ、車体が坂にめり込まないようにする
		float takeoffMinRiseSpeed = 20.0f;	//	坂から飛び出すのに必要な、最低限の上昇速度(これ未満ならゆっくり下りるだけで飛び出さない)

		//	宙に浮いている・坂に乗っている状態を、最初に戻す(調整値は残す)
		void Reset()
		{
			isAirborne = false;
			wasCenterOnSlope = false;
			wasOnSlope = false;
			riseSpeed = 0.0f;
		}
	};

	StageObjects CollectStageObjects(System::GameObject::GameObjectManager& _manager);

	//	壁・トンネル・坂の側面・一方通行の壁にめり込んだ分を押し出し、当たった結果をプレイヤーへ渡す
	//	_prevPos は前フレームの判定後の座標、_radius は壁との判定に使うプレイヤーの球の半径
	//	戻り値: トンネルの壁に当たったら true
	bool ResolveObstacles(GameObjects::Player& _player, const StageObjects& _objects,
		const Vector3& _prevPos, float _radius, const SlopeState& _state);

	//	点・小さな球が、壁(Wall)かトンネルの壁の中にあるか(プレイヤーの前のセンサーが、壁に囲まれているかの確認に使う)
	bool IsInsideWalls(const System::Collision::BoundingSphere& _sensor, const StageObjects& _objects);

	//	地面にめり込んでいたら、地面の高さ(_groundY)まで戻す。戻したら true
	bool LandOnGround(GameObjects::Player& _player, float _groundY, SlopeState& _state, System::FollowCamera& _camera);

	//	坂の表面に乗せて傾ける。_groundHeight は、指定した位置の真下の地面の高さを返す
	void FitToSlopeSurface(GameObjects::Player& _player, const std::vector<GameObjects::Slope*>& _slopes,
		const std::function<float(const Vector3&)>& _groundHeight, SlopeState& _state, System::FollowCamera& _camera);

	//	スピードエリアの中にいる間は、速度に倍率をかける
	void ApplySpeedArea(GameObjects::Player& _player, const std::vector<GameObjects::SpeedArea*>& _speedAreas);

	//	プレイヤーが触れているチェックポイントを返す(登録などの扱いは、シーンが決める)
	std::vector<GameObjects::Checkpoint*> FindTouchedCheckpoints(GameObjects::Player& _player,
		const std::vector<GameObjects::Checkpoint*>& _checkpoints);

	//	プレイヤーが触れているゴールを返す(無ければ nullptr)
	GameObjects::Gool* FindTouchedGool(GameObjects::Player& _player, const std::vector<GameObjects::Gool*>& _gools);

	//	カメラがトンネルの壁にめり込んでいたら押し出す。当たったら true
	bool PushCameraOutOfTunnels(Camera& _camera, const std::vector<GameObjects::Tunnel*>& _tunnels, float _radius);
}
