#pragma once
#include "CommonTypes.h"

/**
 * @file SlopeDrawer.h
 * @brief 坂(くさび形)を描く、全ての坂で共有する描画の仕組み(BoxDrawer と同じ作り)
 *
 * メッシュ・シェーダ・マテリアルは、最初に描くときに1回だけ作り、全ての坂が使い回す。
 * 坂のオブジェクトごとにシェーダをコンパイルすると、1個につき約150msかかり、
 * マップ生成のたびに止まってしまうため、共有にしてある。
 */

//	共有の描画部品を作る(最初の描画のとき、自動で呼ばれる。先に呼んでおくこともできる)
void SlopeDrawerInit();

//	坂を描く(_mtx = 坂のワールド行列、_col = 色)
void SlopeDrawerDraw(Matrix4x4 _mtx, Color _col);

//	当たり判定の表示: 坂の表面を赤いワイヤーフレーム、側面をオレンジの塗りつぶしで重ねて描く(ライティングなし)
void SlopeDrawerDrawCollision(Matrix4x4 _mtx);
