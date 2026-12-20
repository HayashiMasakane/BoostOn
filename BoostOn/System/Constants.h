#pragma once
#include <numbers>

//	ゲーム全体で共通の定数(数学・重力)。各ファイルで宣言せず、ここのものを使う。値を変えたいときは、ここだけを直す
//	System/CommonTypes.h が読み込むので、CommonTypes.h を読み込むファイルは、そのまま使える

//	--- 数学 ---
constexpr float PI = std::numbers::pi_v<float>;	//	円周率(ラジアンで180度)
constexpr float TWO_PI = PI * 2.0f;				//	1周(ラジアンで360度)
constexpr float DEG_TO_RAD = PI / 180.0f;		//	度の値に掛けると、ラジアンになる
constexpr float RAD_TO_DEG = 180.0f / PI;		//	ラジアンの値に掛けると、度になる

//	--- 重力 ---
constexpr float GRAVITY_ACCELERATION = 800.0f;	//	重力加速度(距離/秒^2。下向きに働く大きさ。符号は使う側で付ける)
