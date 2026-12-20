#pragma once
#include "CommonTypes.h"

//	当たり判定の球を、ワイヤーフレーム(緯線と経線)で描画する。デバッグ表示用
//	ライティングを受けず、カリングやフィルモードにも左右されないので、球の内側からでも色がそのまま見える
//	_center: 球の中心 / _radius: 球の半径(当たり判定のBoundingSphereと同じ値を渡す)
void SphereDrawerDrawWire(const Vector3& _center, float _radius, Color _color);
