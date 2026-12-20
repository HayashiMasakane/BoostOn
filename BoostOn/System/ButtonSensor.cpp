#include"System/ButtonSensor.h"
#include<algorithm>
#include<cmath>

namespace System
{
	namespace Collision
	{
		ButtonSensor::ButtonSensor()
		{
			m_buttonCollider.SetDebugColor(Color(1.0f, 0.6f, 0.0f, 1.0f));
		}

		bool ButtonSensor::Update(const Vector3& _ownerPos, float _ownerYaw, const Vector3& _ownerPush,
			float _ownerRadius, float _triggerSpeed, float _dt)
		{
			if (_ownerRadius <= 0.0f || _dt <= 0.0f)
			{
				return false;
			}

			const Vector3 forward(std::sinf(_ownerYaw), 0.0f, std::cosf(_ownerYaw));
			const Vector3 right(std::cosf(_ownerYaw), 0.0f, -std::sinf(_ownerYaw));
			const auto toLocal = [&](const Vector3& _v) { return Vector3(_v.Dot(right), 0.0f, _v.Dot(forward)); };

			//	1. 壁に押されていたら、縮めて勢いをつける
			if (m_tipCollider.IsHit())
			{
				//	◯のずれは持ち主を基準にするので、持ち主の体が押し戻された分は引く
				const Vector3 tipPush = toLocal(m_tipCollider.GetPush());
				m_offset += tipPush - toLocal(_ownerPush);

				Vector3 normal = tipPush;
				if (normal.LengthSquared() > 1e-6f)
				{
					normal.Normalize();
					//	勢い = 壁に向かって近づいた量 ÷ 時間。ばねが壁を押した分は含めない
					const float springIntoWall = (std::max)(0.0f, -m_lastSpringMove.Dot(normal));
					const float impact = (std::max)(0.0f, tipPush.Dot(normal) - springIntoWall) / _dt;
					//	壁に向かう速さは打ち消し、勢いがそれより大きければ置き換える(跳ね返さない)
					const float current = m_velocity.Dot(normal);
					m_velocity += normal * ((std::max)(current, impact) - current);
				}
			}

			//	2. ばねで元の位置へ戻す
			//	ばねの強さは、_triggerSpeed の勢いで当たったときに、ちょうど●に届くように決める
			//	(ゆっくり触れても、体が壁で止まる分だけは縮むので、その分を除いた距離で計算する)
			const float pressDepth = TIP_DISTANCE - BUTTON_DISTANCE - (TIP_RADIUS + BUTTON_RADIUS);	//	押されるまでに縮む距離
			const float restDepth = (std::max)(0.0f, TIP_DISTANCE + TIP_RADIUS - _ownerRadius);		//	体が壁に触れただけで縮む距離
			const float extraDepth = std::sqrt((std::max)(1.0f, pressDepth * pressDepth - restDepth * restDepth));
			const float omega = (std::max)(1.0f, _triggerSpeed) / extraDepth;

			const Vector3 buttonLocal(0.0f, 0.0f, BUTTON_DISTANCE);
			const Vector3 tipRest(0.0f, 0.0f, TIP_DISTANCE);
			const float step = _dt / SUB_STEPS;
			const Vector3 before = m_offset;

			bool isPressed = false;
			for (int i = 0; i < SUB_STEPS; i++)
			{
				Vector3 acceleration = -m_offset * (omega * omega);
				//	縮むときは減衰させない(勢いがそのまま深さになる)。戻るときだけ揺れを抑える
				if (m_velocity.Dot(m_offset) < 0.0f)
				{
					acceleration -= m_velocity * (2.0f * RETURN_DAMPING * omega);
				}
				m_velocity += acceleration * step;
				m_offset += m_velocity * step;

				//	3. ◯が●に届いたら押された
				if ((tipRest + m_offset - buttonLocal).Length() <= TIP_RADIUS + BUTTON_RADIUS)
				{
					isPressed = true;
				}
			}
			m_lastSpringMove = m_offset - before;

			//	当たり判定と描画の位置を、持ち主に合わせる(次の判定で使われる)
			const Vector3 tipLocal = tipRest + m_offset;
			m_tipSrt.pos = _ownerPos + right * tipLocal.x + forward * tipLocal.z;
			m_buttonSrt.pos = _ownerPos + forward * BUTTON_DISTANCE;
			m_tipCollider.SetRadius(TIP_RADIUS);
			m_buttonCollider.SetRadius(BUTTON_RADIUS);
			//	押されている間は、●を白く表示する
			m_buttonCollider.SetDebugColor(isPressed ? Color(1.0f, 1.0f, 1.0f, 1.0f) : Color(1.0f, 0.6f, 0.0f, 1.0f));

			return isPressed;
		}

		void ButtonSensor::Reset()
		{
			m_offset = Vector3(0.0f, 0.0f, 0.0f);
			m_velocity = Vector3(0.0f, 0.0f, 0.0f);
			m_lastSpringMove = Vector3(0.0f, 0.0f, 0.0f);
			//	一度無効にすると「前の位置」が捨てられる
			m_tipCollider.SetEnabled(false);
			m_tipCollider.SetEnabled(true);
			m_tipCollider.SetRadius(0.0f);
		}
	}
}
