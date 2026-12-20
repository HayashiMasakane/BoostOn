#pragma once
#include	"CommonTypes.h"
#include	"Mesh.h"


/// <summary>
/// 坂(くさび形)のメッシュ。
/// 1x1x1の立方体を斜めに切った形で、Z-側が低く、Z+側が高い。
/// 上面の高さはローカル座標でy=zになる(z=-0.5でy=-0.5、z=+0.5でy=+0.5)。
/// 大きさ・向きはオブジェクトのSRTで決める。
/// </summary>
class SlopeMesh : public Mesh
{
public:
	/// <param name="_sidesOnly">trueなら左右の側面(三角形の壁)だけを作る。側面の当たり判定の表示用</param>
	void Init(Color color, bool _sidesOnly = false)
	{
		CreateVertex(color, _sidesOnly);
	}

private:
	//	三角形を1枚追加する。頂点は外側から見て時計回りに渡すこと。法線は面ごとに計算する(フラットシェーディング)
	void AddTriangle(const Vector3& p0, const Vector3& p1, const Vector3& p2, Color color)
	{
		Vector3 normal = (p1 - p0).Cross(p2 - p0);
		normal.Normalize();

		const Vector3 positions[3] = { p0, p1, p2 };
		for (const Vector3& position : positions)
		{
			VERTEX_3D vertex{};
			vertex.Position = position;
			vertex.Normal = normal;
			vertex.Diffuse = color;
			m_vertices.push_back(vertex);
			m_indices.push_back(static_cast<uint32_t>(m_indices.size()));
		}
	}

	void CreateVertex(Color color, bool _sidesOnly)
	{
		m_vertices.clear();
		m_indices.clear();

		//	底面の4点(A,B=手前 / C,D=奥)と、奥側の上の2点(E,F)
		const Vector3 a(-0.5f, -0.5f, -0.5f);
		const Vector3 b(0.5f, -0.5f, -0.5f);
		const Vector3 c(0.5f, -0.5f, 0.5f);
		const Vector3 d(-0.5f, -0.5f, 0.5f);
		const Vector3 e(-0.5f, 0.5f, 0.5f);
		const Vector3 f(0.5f, 0.5f, 0.5f);

		if (!_sidesOnly)
		{
			//	底面
			AddTriangle(a, b, c, color);
			AddTriangle(a, c, d, color);

			//	奥の垂直な面
			AddTriangle(d, c, f, color);
			AddTriangle(d, f, e, color);

			//	斜面(上面)
			AddTriangle(a, e, f, color);
			AddTriangle(a, f, b, color);
		}

		//	左右の側面
		AddTriangle(a, d, e, color);
		AddTriangle(b, f, c, color);
	}
};
