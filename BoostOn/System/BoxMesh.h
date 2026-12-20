#pragma once
#include	"CommonTypes.h"
#include	"Mesh.h"


//	直方体のメッシュ(壁・トンネルの壁・スピードエリアなど、Cube が使う)
//	各面に、その面に垂直な法線を持たせる。面ごとに頂点を分けて(1面 = 2三角形 = 6頂点、全部で36頂点)、
//	面の中ではどこでも同じ法線になるようにしてある。
//	以前は、8個の頂点を複数の面で共有し、法線を「頂点の位置を正規化したもの」にしていた(球の法線の作り方)。
//	そのため、1つの面の中で法線の向きが変わり、ライト(特にスポットライト)が当たった部分が丸い模様や隙間になっていた。
class BoxMesh : public Mesh
{
public:
	void Init(float width,
		float height,
		float depth,
		Color color)
	{
		// サイズを保存
		m_lengthx = width;
		m_lengthy = height;
		m_lengthz = depth;

		// カラー値を保存
		m_color = color;

		// 頂点データとインデックスデータを作成
		CreateMesh();
	}

	// 頂点データとインデックスデータを生成
	void CreateMesh() {
		// 直方体の8つの角(元の頂点番号 0〜7。手前 = -Z、奥 = +Z)
		const float hx = m_lengthx / 2.0f;
		const float hy = m_lengthy / 2.0f;
		const float hz = m_lengthz / 2.0f;
		const Vector3 corners[8] = {
			Vector3(-hx,  hy, -hz),	// 0
			Vector3( hx,  hy, -hz),	// 1
			Vector3( hx, -hy, -hz),	// 2
			Vector3(-hx, -hy, -hz),	// 3
			Vector3(-hx,  hy,  hz),	// 4
			Vector3( hx,  hy,  hz),	// 5
			Vector3( hx, -hy,  hz),	// 6
			Vector3(-hx, -hy,  hz),	// 7
		};

		// 12個の三角形(角の番号3つずつ。巻き順は、以前のインデックスと同じ)
		static const unsigned int FACES[12][3] = {
			{ 0, 1, 2 }, { 2, 3, 0 },	// 手前
			{ 5, 4, 7 }, { 7, 6, 5 },	// 奥
			{ 4, 0, 7 }, { 0, 3, 7 },	// 左側
			{ 1, 5, 6 }, { 1, 6, 2 },	// 右側
			{ 0, 4, 1 }, { 4, 5, 1 },	// 上側
			{ 3, 2, 7 }, { 6, 7, 2 },	// 下側
		};

		m_vertices.clear();
		m_indices.clear();
		m_vertices.reserve(36);
		m_indices.reserve(36);

		for (int f = 0; f < 12; f++) {
			const Vector3& a = corners[FACES[f][0]];
			const Vector3& b = corners[FACES[f][1]];
			const Vector3& c = corners[FACES[f][2]];

			// 三角形の面に垂直な単位ベクトル(法線)
			Vector3 normal = (b - a).Cross(c - a);
			normal.Normalize();

			// 巻き順に左右されないよう、箱の外側(中心から三角形の中心へ向かう側)を向くようにそろえる
			const Vector3 centroid = (a + b + c) / 3.0f;
			if (normal.Dot(centroid) < 0.0f) {
				normal = -normal;
			}

			for (int i = 0; i < 3; i++) {
				VERTEX_3D vertex{};
				vertex.Position = corners[FACES[f][i]];
				vertex.Normal = normal;
				vertex.Diffuse = m_color;
				m_vertices.emplace_back(vertex);
				m_indices.emplace_back(static_cast<uint32_t>(m_vertices.size() - 1));
			}
		}
	}


private:
	Color m_color;
	float m_lengthx = 0.0f;
	float m_lengthy = 0.0f;
	float m_lengthz = 0.0f;
};