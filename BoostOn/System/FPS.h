#pragma once
#include <chrono>
#include <thread>
#include <cstdint>
#include <stdexcept>
#include"Game.h"

void GameLoop();

namespace System
{
	/// <summary>
	/// fpsの計算をするクラス
	/// インスタンスはゲームループのみが持つ
	/// フレンドでゲームループ関数をフレンドとする
	/// </summary>
	class FPS
	{
	private:
		//	フレンド宣言
		friend void ::GameLoop();

		static uint64_t m_deltaTime;


		uint64_t m_MicrosecondsPerFrame = 0;
		std::chrono::steady_clock::time_point m_frameStartTime;
		std::chrono::steady_clock::time_point m_prevFrameStartTime;

	private:
		FPS() = delete;
		explicit FPS(uint64_t fps);

		uint64_t BeginFrame();
		void EndFrame() const;

	public:
		static float GetDeltaSeconds();




	};

}


