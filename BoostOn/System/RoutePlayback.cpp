#include "System/RoutePlayback.h"
#include "System/Constants.h"
#include <algorithm>
#include <cmath>

namespace System
{
	namespace
	{
		float SegmentLength(const RouteFile::Route& _route, int _segment)
		{
			const RouteFile::Point& a = _route.points[_segment];
			const RouteFile::Point& b = _route.points[_segment + 1];
			return std::hypot(b.x - a.x, b.z - a.z);
		}

		float SegmentYaw(const RouteFile::Route& _route, int _segment)
		{
			const RouteFile::Point& a = _route.points[_segment];
			const RouteFile::Point& b = _route.points[_segment + 1];
			return std::atan2(b.x - a.x, b.z - a.z);
		}

		//	最後の区間の番号(点が2つ未満なら -1)
		int LastSegment(const RouteFile::Route& _route)
		{
			return static_cast<int>(_route.points.size()) - 2;
		}
	}

	void RoutePlayback::SetRoute(const RouteFile::Route& _route)
	{
		m_route = _route;
		m_segment = 0;
		m_distance = 0.0f;
		m_segmentTime = 0.0f;
		m_isFinished = LastSegment(m_route) < 0;
		m_pose = Pose();
		m_pose.isFinished = m_isFinished;
		if (!m_isFinished)
		{
			UpdatePose();
		}
	}

	void RoutePlayback::Update(float _deltaTime)
	{
		if (m_isFinished)
		{
			return;
		}

		m_segmentTime += _deltaTime;

		if (!IsSlideSegment(m_segment))
		{
			m_distance += (std::max)(m_route.points[m_segment].speed, MIN_SPEED) * _deltaTime;

			//	区間の終わりを越えたら、次の区間へ(滑る区間に入ったら、始点から始める)
			while (m_segment < LastSegment(m_route) && m_distance >= SegmentLength(m_route, m_segment))
			{
				m_distance -= SegmentLength(m_route, m_segment);
				m_segment++;
				m_segmentTime = 0.0f;
				if (IsSlideSegment(m_segment))
				{
					m_distance = 0.0f;
					break;
				}
			}
		}

		UpdatePose();
	}

	bool RoutePlayback::IsSlideSegment(int _segment) const
	{
		return _segment > 0 && _segment == LastSegment(m_route) && m_route.points[_segment].drift;
	}

	void RoutePlayback::UpdatePose()
	{
		const RouteFile::Point& from = m_route.points[m_segment];
		const RouteFile::Point& to = m_route.points[m_segment + 1];
		const float length = SegmentLength(m_route, m_segment);
		const bool isSlide = IsSlideSegment(m_segment);
		const bool isDriftPoint = m_segment > 0 && from.drift;

		//	位置: 滑る区間は減速しながら、それ以外は走った距離のとおり
		float rate = 1.0f;
		float driftRate = (std::min)(m_segmentTime / DRIFT_DURATION, 1.0f);
		if (isSlide)
		{
			const float speed = (std::max)(m_route.points[m_segment - 1].speed, MIN_SPEED);
			const float duration = std::clamp(2.0f * length / speed, DRIFT_DURATION, 2.0f);
			driftRate = (std::min)(m_segmentTime / duration, 1.0f);
			rate = 1.0f - (1.0f - driftRate) * (1.0f - driftRate);
			m_isFinished = driftRate >= 1.0f;
		}
		else if (length > 0.0f)
		{
			rate = (std::min)(m_distance / length, 1.0f);
			m_isFinished = m_segment == LastSegment(m_route) && m_distance >= length;
		}

		m_pose.position = Vector3(from.x + (to.x - from.x) * rate, 0.0f, from.z + (to.z - from.z) * rate);

		//	向き: 区間が変わったら、TURN_TIME で前の向きから回す。ドリフトの点は、行き過ぎてから戻る
		const float yaw = SegmentYaw(m_route, m_segment);
		float turn = 0.0f;	//	前の区間から曲がった角度
		float curve = 1.0f;
		if (m_segment > 0)
		{
			turn = std::remainder(yaw - SegmentYaw(m_route, m_segment - 1), 2.0f * PI);
			curve = (std::min)(m_segmentTime / TURN_TIME, 1.0f);
			if (isDriftPoint)
			{
				constexpr float OVER = 1.7f;
				const float back = curve - 1.0f;
				curve = 1.0f + (OVER + 1.0f) * back * back * back + OVER * back * back;
			}
		}
		m_pose.yaw = yaw - turn * (1.0f - curve);

		m_pose.isDrifting = isDriftPoint && driftRate < 1.0f;
		m_pose.roll = m_pose.isDrifting ? std::copysign(ROLL, turn) * std::sin(driftRate * PI) : 0.0f;
		m_pose.isFinished = m_isFinished;
	}

	float RoutePlayback::GetViewYawDegrees(const RouteFile::Route& _route)
	{
		const int last = LastSegment(_route);
		if (last > 0 && _route.points[last].drift)
		{
			return SegmentYaw(_route, last - 1) * RAD_TO_DEG;
		}
		return RouteFile::ResolveYawDegrees(_route, static_cast<int>(_route.points.size()) - 1);
	}
}
