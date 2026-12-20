#pragma once
#include <cstdint>

//	ゲーム関係関数をまとめているファイル


void GameInit();
void GameUninit();

void GameLoop();
void GameUpdate(const std::uint64_t& _deltaTime);
void GameDraw();

void GameResize(std::uint32_t _width, std::uint32_t _height);
