#pragma once
#include"System/CommonTypes.h"
#include"System/Transform.h"

//	円錐の描画
//	形は、底の円(半径1)が z=0 の平面にあり、頂点が z=1 にある。つまり、ローカルの +Z へ向かって細くなる
//	Matrix4x4::CreateWorld(位置, 向きたい方向, 上方向) と、拡大(底の半径, 底の半径, 長さ)で、向きと大きさを決める
void ConeDrawerInit();
void ConeDrawerDraw(Matrix4x4 mtx, Color col);
