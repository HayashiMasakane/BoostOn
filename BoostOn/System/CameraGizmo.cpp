#include"System/CameraGizmo.h"
#include"System/Cube.h"
#include<cmath>

namespace System
{
	namespace Debug
	{
		namespace
		{
			//	2点を結ぶ細い直方体(線の代わり)を描く
			void DrawEdge(System::Primitive::Cube& _cube, const Vector3& _a, const Vector3& _b, const Vector3& _up, float _thickness, const Color& _color)
			{
				Vector3 vec = _b - _a;
				float length = vec.Length();
				if (length < 0.0001f)
				{
					return;
				}

				Vector3 dir = vec / length;

				//	線が真上・真下を向くときはupと平行になって向きが定まらないので、別の軸を使う
				Vector3 up = (std::abs(dir.Dot(_up)) > 0.99f) ? Vector3(1.0f, 0.0f, 0.0f) : _up;

				Matrix4x4 mtx =
					Matrix4x4::CreateScale(_thickness, _thickness, length) *
					Matrix4x4::CreateWorld((_a + _b) * 0.5f, dir, up);
				_cube.Draw(mtx, _color);
			}
		}

		void CameraGizmo::Draw() const
		{
			Vector3 forward = m_lookat - m_eye;
			if (forward.LengthSquared() < 0.0001f)
			{
				return;
			}
			forward.Normalize();

			//	左手系なので、右 = 上 × 前
			Vector3 right = m_up.Cross(forward);
			if (right.LengthSquared() < 0.0001f)
			{
				return;
			}
			right.Normalize();
			Vector3 up = forward.Cross(right);

			System::Primitive::Cube cube;

			//	--- 本体(四角) ---
			//	レンズ(m_eye)の後ろ側に置く
			const float bodyWidth = 10.0f;
			const float bodyHeight = 7.0f;
			const float bodyDepth = 12.0f;
			Matrix4x4 bodyMtx =
				Matrix4x4::CreateScale(bodyWidth, bodyHeight, bodyDepth) *
				Matrix4x4::CreateWorld(m_eye - forward * (bodyDepth * 0.5f), forward, up);
			cube.Draw(bodyMtx, m_color);

			//	本体の上にファインダー(小さい出っ張り)をつけて、上下が分かるようにする
			Matrix4x4 finderMtx =
				Matrix4x4::CreateScale(3.0f, 2.0f, 4.0f) *
				Matrix4x4::CreateWorld(m_eye - forward * (bodyDepth * 0.7f) + up * (bodyHeight * 0.5f + 1.0f), forward, up);
			cube.Draw(finderMtx, m_color);

			//	--- 画角(三角錐の枠) ---
			//	レンズの位置を頂点に、前方の四角形へ向かって広がる4本の辺と、その四角形の枠
			const float coneLength = 30.0f;
			float halfHeight = coneLength * std::tan(DirectX::XMConvertToRadians(m_fovDeg) * 0.5f);
			float halfWidth = halfHeight * m_aspect;

			Vector3 farCenter = m_eye + forward * coneLength;
			Vector3 corners[4] = {
				farCenter + right * halfWidth + up * halfHeight,
				farCenter - right * halfWidth + up * halfHeight,
				farCenter - right * halfWidth - up * halfHeight,
				farCenter + right * halfWidth - up * halfHeight,
			};

			const float edgeThickness = 0.6f;
			for (int i = 0; i < 4; i++)
			{
				DrawEdge(cube, m_eye, corners[i], up, edgeThickness, m_color);
				DrawEdge(cube, corners[i], corners[(i + 1) % 4], up, edgeThickness, m_color);
			}
		}
	}
}
