#pragma once
#include "Scene/GameRule.h"

namespace Scenes
{
	//	ゲームが終了した理由
	enum class EndReason
	{
		None,		//	まだ終了していない
		Goal,		//	ゴールに触れた
		Crash,		//	死亡した回数が上限に達した
		TimeUp,		//	制限時間が過ぎた
	};

	/// <summary>
	/// ゲームの審判。ルール(GameRule)と今の状況を比べて、終了したかを判定する
	/// 判定だけを行う。シーンの遷移や演出は、シーンが GetEndReason() / ShouldChangeScene() を見て行う
	/// </summary>
	class GameReferee
	{
	private:
		//	1フレームで進める時間の上限(秒)。読み込み直後の長いフレームで、制限時間が一気に減らないようにする
		static constexpr float MAX_DELTA_TIME = 0.1f;

		GameRule m_rule;
		EndReason m_reason = EndReason::None;
		float m_elapsedTime = 0.0f;		//	開始からの経過時間(秒。終了した後は増えない)
		float m_countdown = 0.0f;		//	終了してから、リザルトに移動するまでの残り時間(秒)

	private:
		void Finish(EndReason _reason, float _delay);

	public:
		//	ルールを受け取り、状態を最初に戻す
		void Start(const GameRule& _rule);

		/// <summary>
		/// 毎フレーム呼ぶ。同じフレームに複数の条件を満たしたら、ゴール → 死亡回数 → 制限時間 の順で優先する
		/// </summary>
		/// <param name="_dt">前のフレームからの経過時間(秒)</param>
		/// <param name="_crashCount">これまでに死亡した回数</param>
		/// <param name="_isGoal">今ゴールに触れているか</param>
		void Update(float _dt, int _crashCount, bool _isGoal);

		EndReason GetEndReason() const { return m_reason; }
		bool IsFinished() const { return m_reason != EndReason::None; }					//	終了条件を満たしたか
		bool ShouldChangeScene() const { return IsFinished() && m_countdown <= 0.0f; }	//	待ち時間も終わったか
		float GetElapsedTime() const { return m_elapsedTime; }
		const GameRule& GetRule() const { return m_rule; }
	};
}
