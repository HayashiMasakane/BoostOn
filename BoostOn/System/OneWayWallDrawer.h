#pragma once
#include "CommonTypes.h"

//	一方通行の壁の板と矢印。大きさ1で、局所のXY平面にあり、+Z側からだけ見える
void OneWayWallDrawerInit();
void OneWayWallDrawerDrawPanel(Matrix4x4 _mtx, Color _col);
void OneWayWallDrawerDrawArrow(Matrix4x4 _mtx, Color _col);
