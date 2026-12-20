#pragma once
#include"System/CommonTypes.h"
#include"System/Transform.h"

//	トンネルの壁の厚み（半径に対する比率）。見た目の厚みと当たり判定の厚みをずれさせないよう、
//	両方からこの値を参照する
constexpr float TUNNEL_THICKNESS_RATIO = 0.1f;

void TunnelDrawerInit();
void TunnelDrawerDraw(
	float _radius, float _height,
	Color _col, float _posx, float _posy, float _posz);
void TunnelDrawerDraw(SRT _srt, Color _col);
void TunnelDrawerDraw(Matrix4x4 _mtx, Color _col);
