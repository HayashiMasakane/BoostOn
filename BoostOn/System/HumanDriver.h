#pragma once

/**
 * @file HumanDriver.h
 * @brief 道の真ん中の線を目安に、人が運転しているように走らせる「運転役」。車そのものは動かさず、操作入力(左右・アクセル・ドリフト)だけを決める
 *
 * 使い方: 毎フレーム Update() に道の線(MapGenerator::GetCenterPaths())とプレイヤーの状態を渡し、
 *         返ってきた入力を Player::SetAutoInput() へ渡す。位置や向きを直接書き換えないので、曲がり方は手で操作したときと同じになる。
 *
 *   ・アクセル : 常に押したまま。ブレーキは使わない
 *   ・曲がり角 : 道の線から90度の角の位置を調べ、角のすぐ手前でドリフトに入る。ドリフト中は車体の向きだけが回り、車は元の向きへ滑り続けるので、
 *                角に着くまでに出口の向きへ回し、角に着いた瞬間にドリフトを解除して向きを切り替える
 *                短い距離で回りきるように、自動操縦の間だけドリフト中の回転を速くする(Player::SetAutoDriftRotateScale)
 *   ・直線     : ドリフトしない。真ん中の線から左右に少しずれた所を狙う(ずれは時間でゆっくりランダムに変わり、角の手前では無くす)。ハンドルは遅れてなめらかに追いつく
 *   ・ばらつき : 角ごとに、ドリフトを始める位置と解除する位置を少し変える
 *   ・うまさ   : 下手・普通・上手の3段階。下手と普通は、ドリフトのたびに決まった確率で解除し損ね、角の先の壁に当たる
 */

#include <random>
#include <vector>
#include "System/CommonTypes.h"

namespace System
{
	class HumanDriver
	{
	public:
		//	運転のうまさ
		enum class Skill
		{
			Beginner,	//	下手
			Normal,		//	普通
			Expert,		//	上手
		};

		struct Params
		{
			float wanderWidth = 20.0f;			//	直線で、真ん中の線から左右にずれる幅の最大(道の幅は100)
			float steerAngleDegrees = 20.0f;	//	向きのずれがこの角度以上なら、ハンドルをいっぱいに切る(ドリフト中は使わない)
			float steerResponseSeconds = 0.12f;	//	ハンドルが目標に追いつくまでの時間の目安(大きいほどゆったり)
			float lookAhead = 150.0f;			//	直線で、どれだけ先の点を見てハンドルを切るか
			float driftAngleDegrees = 25.0f;	//	これ以上向きが変わる角は、ドリフトで曲がる
			float driftStartDistance = 120.0f;	//	角のこの距離手前でドリフトに入る
			float driftStartRandom = 20.0f;		//	角ごとに、ドリフトに入る距離を前後させる幅の最大
			float driftFinishFrames = 4.0f;		//	角に着く何フレーム前に、車体を回し終えるか
			float driftRotateScale = 8.0f;		//	自動操縦中の、ドリフトの回転の倍率(手で操作するときの値は2)
			float releaseJitter = 8.0f;			//	角ごとに、ドリフトを解除する位置を前後させる幅の最大
			float beginnerCrashRate = 0.7f;		//	下手が、ドリフトで壁に当たる確率(0〜1)
			float normalCrashRate = 0.3f;		//	普通が、ドリフトで壁に当たる確率(0〜1)
			float expertCrashRate = 0.0f;		//	上手が、ドリフトで壁に当たる確率(0〜1)
		};

		//	毎フレーム渡す、車の状態
		struct CarState
		{
			Vector3 position;
			float yawRadians = 0.0f;			//	車体の向き(0が+Z)
			Vector3 moveDirection;				//	実際に進んでいる向き(ドリフト中は車体の向きと違う)
			float moveSpeed = 0.0f;				//	実際の移動の速さ(ワールド単位/秒)
			float driftTurnPerFrame = 0.02f;	//	ドリフト中にハンドルをいっぱいに切ったとき、1フレームで車体が回る角度(ラジアン)
			bool isHitWall = false;				//	壁に当たっているか
		};

		//	Player::SetAutoInput() へ渡す入力
		struct Output
		{
			float inputX = 0.0f;
			float inputZ = 1.0f;	//	+1: アクセル(常に押す)
			bool drift = false;
		};

	private:
		Params m_params;
		std::mt19937 m_random{ std::random_device{}() };
		unsigned int m_seed = 0;		//	角ごとのばらつきを決める値(Resetのたびに変える)

		float m_offset = 0.0f;			//	今の左右のずれ(+が右)
		float m_offsetGoal = 0.0f;		//	向かっている左右のずれ
		float m_offsetTimer = 0.0f;		//	次にずれを選び直すまでの時間
		float m_steer = 0.0f;			//	今のハンドル(-1〜1)

		bool m_isDrifting = false;
		Vector3 m_driftCorner;			//	ドリフトで曲がっている角
		bool m_hasPassed = false;		//	通り過ぎた角を覚えているか
		Vector3 m_passedCorner;			//	最後に通り過ぎた角
		int m_driftCount = 0;
		Skill m_skill = Skill::Expert;	//	運転のうまさ(Resetでは変えない)
		bool m_isMissing = false;		//	今のドリフトを失敗する(解除せず、壁に当たるまで滑る)

		float RandomRange(float _min, float _max);

	public:
		void Reset();

		//	_paths: 道の真ん中の線(XZの折れ線)。一番近い線を使う
		Output Update(float _deltaTime, const std::vector<std::vector<Vector3>>& _paths, const CarState& _car);

		Params& GetParams() { return m_params; }
		Skill GetSkill() const { return m_skill; }
		void SetSkill(Skill _skill) { m_skill = _skill; }
		float GetCrashRate() const;		//	今のうまさで、ドリフトを失敗する確率
		bool IsMissing() const { return m_isMissing; }
		float GetOffset() const { return m_offset; }
		float GetSteer() const { return m_steer; }
		bool IsDrifting() const { return m_isDrifting; }
		int GetDriftCount() const { return m_driftCount; }
	};
}
