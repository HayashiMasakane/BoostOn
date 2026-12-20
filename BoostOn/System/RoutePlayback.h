#pragma once

/**
 * @file RoutePlayback.h
 * @brief ルートから「直角にカクッと曲がるドリフト」の動きを計算する(タイトル画面と、ルートエディタの確認で使う)
 *
 * RouteDriver は操作入力を決めて車の物理で走らせるのに対して、こちらは位置と向きをそのまま計算する。
 *   ・区間(点i → 点i+1)は直線で、点i のスピードで走る(遅すぎる値は MIN_SPEED にする)
 *   ・Drift が付いた点(先頭と最後は除く)では、次の区間の向きまで一気に車体を回す
 *   ・最後の区間の始点に Drift が付いていれば、最後の区間は横に滑って減速しながら止まる
 *   ・周回(Loop)と、点ごとの手動の向きは使わない
 */

#include "System/RouteFile.h"
#include "System/CommonTypes.h"

namespace System
{
	class RoutePlayback
	{
	public:
		//	ある瞬間の車の姿勢
		struct Pose
		{
			Vector3 position;			//	Yは常に0
			float yaw = 0.0f;			//	向き(ラジアン。0が+Z)
			float roll = 0.0f;			//	車体の傾き(ラジアン)
			bool isDrifting = false;	//	ドリフト中(煙を出す)
			bool isFinished = false;	//	最後の点に着いた
		};

		static constexpr float MIN_SPEED = 150.0f;		//	点のスピードが遅くても、これより遅くしない
		static constexpr float DRIFT_DURATION = 0.45f;	//	ドリフト(煙と傾き)の時間(秒)。最後に滑る区間では、これが最短の時間
		static constexpr float TURN_TIME = 0.15f;		//	車体を回しきる時間(秒)。小さいほどカクッと曲がる
		static constexpr float ROLL = 0.14f;			//	ドリフト中の車体の傾き(ラジアン)

		void SetRoute(const RouteFile::Route& _route);	//	ルートを覚えて、最初から
		void Update(float _deltaTime);
		const Pose& GetPose() const { return m_pose; }

		//	最後のドリフトに入る前の進行方向(度)。カメラと道路の向きに使う
		static float GetViewYawDegrees(const RouteFile::Route& _route);

	private:
		bool IsSlideSegment(int _segment) const;	//	ドリフトで横に滑って止まる、最後の区間か
		void UpdatePose();							//	今の区間と経過時間から、姿勢を作る

		RouteFile::Route m_route;
		Pose m_pose;
		int m_segment = 0;				//	走っている区間(始点の番号)
		float m_distance = 0.0f;		//	区間の始点から走った距離
		float m_segmentTime = 0.0f;		//	区間に入ってからの時間(秒)
		bool m_isFinished = true;
	};
}
