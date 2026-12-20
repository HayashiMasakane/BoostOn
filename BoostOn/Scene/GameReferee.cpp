#include "Scene/GameReferee.h"
#include <algorithm>
#include <iostream>

namespace Scenes
{
	void GameReferee::Start(const GameRule& _rule)
	{
		m_rule = _rule;
		m_reason = EndReason::None;
		m_elapsedTime = 0.0f;
		m_countdown = 0.0f;
	}

	void GameReferee::Update(float _dt, int _crashCount, bool _isGoal)
	{
		const float dt = (std::min)(_dt, MAX_DELTA_TIME);

		//	終了した後は、移動までの残り時間を減らすだけ(終了理由は変えない)
		if (IsFinished())
		{
			m_countdown -= dt;
			return;
		}

		m_elapsedTime += dt;

		if (m_rule.isEndOnGoal && _isGoal)
		{
			Finish(EndReason::Goal, m_rule.goalResultDelay);
		}
		else if (m_rule.maxCrashCount > 0 && _crashCount >= m_rule.maxCrashCount)
		{
			Finish(EndReason::Crash, m_rule.crashResultDelay);
		}
		else if (m_rule.timeLimit > 0.0f && m_elapsedTime >= m_rule.timeLimit)
		{
			Finish(EndReason::TimeUp, 0.0f);	//	時間切れは、すぐに移動する
		}
	}

	void GameReferee::Finish(EndReason _reason, float _delay)
	{
		m_reason = _reason;
		m_countdown = _delay;

		const char* name = (_reason == EndReason::Goal) ? "Goal" : (_reason == EndReason::Crash) ? "Crash" : "TimeUp";
		std::cout << "GameReferee: 終了 (" << name << ", 経過 " << m_elapsedTime << "秒)" << std::endl;
	}
}
