#pragma once

/**
 * @file Ray.h
 * @brief 長さを持つレイ(始点・向き・長さ)。どのクラスからも使える独立した仕組み
 *
 * 使うクラスは System::Ray をメンバー変数に持ち、毎フレーム SetFromTo で向きを決める。当たり判定は Collision の関数で行う。
 * ゲームオブジェクトのことは何も知らない。
 */

#include "System/CommonTypes.h"

namespace System
{
	class Ray
	{
	private:
		Vector3 m_origin = Vector3(0.0f, 0.0f, 0.0f);		//	始点
		Vector3 m_direction = Vector3(0.0f, 0.0f, 1.0f);	//	向き(長さ1)
		float m_length = 0.0f;								//	長さ(0なら何にも当たらない)

	public:
		//	_from から _to へ向かうレイにする。同じ点なら長さ0
		void SetFromTo(const Vector3& _from, const Vector3& _to);

		const Vector3& GetOrigin() const { return m_origin; }
		const Vector3& GetDirection() const { return m_direction; }
		float GetLength() const { return m_length; }
		Vector3 GetPoint(float _distance) const { return m_origin + m_direction * _distance; }

		//	デバッグ表示(レイを線で描く)
		void DebugDraw(const Color& _color) const;
	};
}
