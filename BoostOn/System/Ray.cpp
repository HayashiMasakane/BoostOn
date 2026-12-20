#include "System/Ray.h"
#include "System/Transform.h"
#include "System/BoxDrawer.h"
#include <cmath>

namespace System
{
	void Ray::SetFromTo(const Vector3& _from, const Vector3& _to)
	{
		m_origin = _from;
		const Vector3 move = _to - _from;
		m_length = move.Length();
		if (m_length < 0.0001f)
		{
			m_length = 0.0f;
			return;	//	向きは前のまま
		}
		m_direction = move / m_length;
	}

	void Ray::DebugDraw(const Color& _color) const
	{
		if (m_length <= 0.0f)
		{
			return;
		}

		//	始点から終点まで伸ばした細い箱を、線の代わりに描く
		const Vector3 up = (std::abs(m_direction.y) < 0.99f) ? Vector3(0.0f, 1.0f, 0.0f) : Vector3(1.0f, 0.0f, 0.0f);
		BoxDrawerDrawUnlit(
			Matrix4x4::CreateScale(0.3f, 0.3f, m_length) *
			Matrix4x4::CreateWorld(GetPoint(m_length * 0.5f), m_direction, up),
			_color);
	}
}
