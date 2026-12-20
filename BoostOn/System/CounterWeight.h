#pragma once
#include<algorithm>
#include<cmath>
#include"System/CommonTypes.h"

namespace System
{
	/// <summary>
	/// カメラの上方向を、いつもワールドの水平(ロールなし)へ戻そうとする重り
	///
	/// 覚えるのは「水平からの傾きの残り」で、毎フレーム少しずつ0へ戻す。
	/// 水平の向きはそのときの視線から求めるので、視線が速く回っても、遅れによる傾きは出ない。
	/// 視線は変えないので、画面の中の車の位置はずれない。
	/// 視線が真下・真上に近いときは「水平」が決まらないので、前の上方向を保つ。
	/// </summary>
	class CounterWeight
	{
	private:
		Vector3 m_up = Vector3(0.0f, 1.0f, 0.0f);	//	前のフレームの上方向(視線が縦に近いときに使う)
		float m_tilt = 0.0f;						//	水平からの傾きの残り(ラジアン。視線のまわり)
		bool m_hasUp = false;						//	m_upとm_tiltが入っているか
		bool m_snapWhenFlipped = false;				//	上下が反転した(傾きが90度を超えた)ら、すぐ水平にするか

		//	level が水平とみなせる度合い(視線が水平なら1、真上・真下なら0)が、この範囲の間で、前の上方向から水平へ切り替える
		static constexpr float VERTICAL_WEIGHT = 0.1f;
		static constexpr float LEVEL_WEIGHT = 0.4f;
		//	水平へ戻る速さの上限(ラジアン/秒)。真上を通り過ぎた後などに、画面が一気に回らないようにする
		static constexpr float MAX_RESTORE_SPEED = 2.0f;
		//	これより大きいずれは、切り替えの混ぜ方では詰めず、上限の速さで戻す
		static constexpr float JUMP_ANGLE = 0.5f;

	public:
		static constexpr float MAX_SPEED = 30.0f;	//	戻す強さの最大。この値なら、すぐに水平にする

		void SetSnapWhenFlipped(bool _snap) { m_snapWhenFlipped = _snap; }

		//	次に使うとき、そのときの上方向から始める
		void Reset() { m_hasUp = false; }

		//	_forward: 視線の向き(長さは問わない) / _up: 今の上方向 / _speed: 戻す強さ / _deltaSeconds: 経過時間
		//	戻り値: 水平へ近づけた上方向。視線の長さが0なら、_upのまま
		Vector3 Apply(const Vector3& _forward, const Vector3& _up, float _speed, float _deltaSeconds)
		{
			if (_forward.LengthSquared() < 0.000001f)
			{
				return _up;
			}
			Vector3 forward = _forward;
			forward.Normalize();

			//	上方向から、視線の成分を取り除く(視線に直角にする)
			const auto flatten = [&](const Vector3& _v) { return _v - forward * _v.Dot(forward); };

			const Vector3 rawUp = flatten(_up);
			Vector3 previous = flatten(m_hasUp ? m_up : _up);
			if (previous.LengthSquared() < 0.000001f)
			{
				previous = rawUp;
			}
			if (previous.LengthSquared() < 0.000001f)
			{
				return _up;
			}
			previous.Normalize();

			//	傾きゼロの上方向。長さは、視線が水平なら1、真上・真下なら0
			Vector3 level = flatten(Vector3(0.0f, 1.0f, 0.0f));
			const float weight = level.Length();
			Vector3 result = previous;
			if (weight > 0.001f)
			{
				level /= weight;
				//	level から _v まで、視線のまわりに何ラジアン傾いているか
				const auto tiltOf = [&](const Vector3& _v) { return std::atan2(level.Cross(_v).Dot(forward), level.Dot(_v)); };

				if (!m_hasUp)
				{
					m_tilt = tiltOf(previous);	//	始めは今の傾きから戻す
				}
				if (_speed >= MAX_SPEED)
				{
					m_tilt = 0.0f;
				}
				else
				{
					const float limit = MAX_RESTORE_SPEED * _deltaSeconds;
					m_tilt -= std::clamp(m_tilt * (1.0f - std::exp(-_speed * _deltaSeconds)), -limit, limit);
				}

				//	視線が縦に近いほど、前の上方向を保つ
				const float blend = std::clamp((weight - VERTICAL_WEIGHT) / (LEVEL_WEIGHT - VERTICAL_WEIGHT), 0.0f, 1.0f);
				const float previousTilt = tiltOf(previous);
				const float difference = std::remainder(m_tilt - previousTilt, DirectX::XM_2PI);
				//	ずれが大きいときは、今の傾きから始めて、次のフレームから少しずつ戻す
				m_tilt = (std::abs(difference) > JUMP_ANGLE) ? previousTilt : previousTilt + difference * blend;
				if (m_snapWhenFlipped && std::abs(previousTilt) > DirectX::XM_PIDIV2)
				{
					m_tilt = 0.0f;
				}
				result = Vector3::Transform(level, Quaternion::CreateFromAxisAngle(forward, m_tilt));
			}

			m_up = result;
			m_hasUp = true;
			return result;
		}
	};
}
