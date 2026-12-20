#include "FPS.h"

//	何分の何秒にするかを決める
uint64_t MICROSECONDS_TO_SECONDS = 1000000;	//	マイクロ秒

//	スタティックメンバー変数宣言
uint64_t System::FPS::m_deltaTime = 0.0f;

namespace System
{
	/// <summary>
	/// FPSを指定して初期化
	/// </summary>
	/// <param name="fps">目標FPS</param>
	FPS::FPS(uint64_t fps) : m_MicrosecondsPerFrame(MICROSECONDS_TO_SECONDS / fps)
	{
		if (fps == 0)
		{
			throw std::invalid_argument("fps must not be zero");
		}

		auto now = std::chrono::steady_clock::now();

		m_frameStartTime = now;
		m_prevFrameStartTime = now;
	}



	/// <summary>
	/// 前フレームから今回までの経過時間を返す
	/// </summary>
	/// <returns>経過時間（マイクロ秒）</returns>
	uint64_t FPS::BeginFrame()
	{
		auto now = std::chrono::steady_clock::now();

		auto delta_us =
			std::chrono::duration_cast<std::chrono::microseconds>(
				now - m_prevFrameStartTime
			).count();

		m_prevFrameStartTime = now;
		m_frameStartTime = now;

		m_deltaTime = static_cast<uint64_t>(delta_us);
		return m_deltaTime;
	}

	/// <summary>
	/// 目標fpsになるまで処理を止める
	/// </summary>
	void FPS::EndFrame() const
	{
		auto targetTime =
			m_frameStartTime +
			std::chrono::microseconds(m_MicrosecondsPerFrame);

		std::this_thread::sleep_until(targetTime);
	}


	/// <summary>
	/// デルタタイム（マイクロ秒）を秒数に変換して返す
	/// </summary>
	/// <returns>秒数を返す</returns>
	float FPS::GetDeltaSeconds()
	{
		return static_cast<float>(m_deltaTime)/ MICROSECONDS_TO_SECONDS;
	}



}

