#include	<iostream>
#include	"System/TunnelMesh.h"

/// <summary>
/// トンネルメッシュの初期化
/// 指定された分割数・半径・長さ・厚み・色に基づいてトンネルの頂点とインデックスを生成
/// </summary>
/// <param name="_divx">円周方向の分割数</param>
/// <param name="_radius">トンネルの内側の半径</param>
/// <param name="_height">トンネルの長さ（奥行き）</param>
/// <param name="_thickness">壁の厚み</param>
/// <param name="_color">頂点カラー</param>
void TunnelMesh::Init(
	int		_divx,
	float	_radius,
	float	_height,
	float	_thickness,
	Color _color)
{
	// サイズセット
	m_height = _height;
	m_width = 2.0f * PI * _radius;		// 直径×円周率
	m_radius = _radius;
	m_thickness = _thickness;

	// 分割数
	m_division_x = _divx;

	// 頂点カラー
	m_color = _color;

	// 頂点データ生成
	CreateVertex();
}

/// <summary>
///	トンネルの頂点とインデックスデータを生成する。
///	内側の壁（車から見える面）・外側の壁・両端の断面（厚みの部分）の
///	4つの面で構成し、上下の貫通口（車が通る部分）はフタをしない。
/// </summary>
void TunnelMesh::CreateVertex()
{
	// 頂点・インデックスデータクリア
	m_vertices.clear();
	m_indices.clear();

	// 分割数の安全対策
	if (m_division_x < 3) {
		m_division_x = 3;
	}

	// 半径・高さ・厚みの安全対策
	if (m_radius <= 0.0f) {
		m_radius = 1.0f;
	}

	if (m_height <= 0.0f) {
		m_height = 1.0f;
	}

	if (m_thickness <= 0.0f) {
		m_thickness = m_radius * 0.1f;
	}

	const unsigned int div = static_cast<unsigned int>(m_division_x);
	const float outerRadius = m_radius + m_thickness;

	auto AddVertex = [&](const Vector3& _position, const Vector3& _normal)
		{
			VERTEX_3D v{};

			v.Position = _position;

			v.Normal = _normal;
			v.Normal.Normalize();

			v.Diffuse = m_color;

			m_vertices.emplace_back(v);
		};

	// 円周上の1リング分の頂点を追加する（半径・高さ・法線の向きを指定する）
	auto AddRing = [&](float _ringRadius, float _y, bool _inward) -> unsigned int
		{
			const unsigned int start = static_cast<unsigned int>(m_vertices.size());

			for (unsigned int i = 0; i <= div; ++i)
			{
				const float azimuth =
					(2.0f * PI * static_cast<float>(i)) /
					static_cast<float>(div);

				const float c = cosf(azimuth);
				const float s = sinf(azimuth);

				Vector3 position(
					_ringRadius * c,
					_y,
					_ringRadius * s
				);

				Vector3 normal = _inward
					? Vector3(-c, 0.0f, -s)		// 内向き（中心軸方向）
					: Vector3(c, 0.0f, s);			// 外向き

				AddVertex(position, normal);
			}

			return start;
		};

	// ------------------------------------------------------------
	// 内側の壁（車から見える面）
	// 内側から見て表になるよう、巻き順を外側の壁とは逆にしている
	// ------------------------------------------------------------
	const unsigned int innerBottomStart = AddRing(m_radius, 0.0f, true);
	const unsigned int innerTopStart = AddRing(m_radius, m_height, true);

	for (unsigned int i = 0; i < div; ++i)
	{
		const unsigned int bottom0 = innerBottomStart + i;
		const unsigned int bottom1 = innerBottomStart + i + 1;
		const unsigned int top0 = innerTopStart + i;
		const unsigned int top1 = innerTopStart + i + 1;

		// 1枚目
		m_indices.emplace_back(bottom0);
		m_indices.emplace_back(bottom1);
		m_indices.emplace_back(top1);

		// 2枚目
		m_indices.emplace_back(bottom0);
		m_indices.emplace_back(top1);
		m_indices.emplace_back(top0);
	}

	// ------------------------------------------------------------
	// 外側の壁（厚みの分だけ半径を広げた面）
	// 外側から見て表になるよう、内側の壁とは逆の巻き順にしている
	// ------------------------------------------------------------
	const unsigned int outerBottomStart = AddRing(outerRadius, 0.0f, false);
	const unsigned int outerTopStart = AddRing(outerRadius, m_height, false);

	for (unsigned int i = 0; i < div; ++i)
	{
		const unsigned int bottom0 = outerBottomStart + i;
		const unsigned int bottom1 = outerBottomStart + i + 1;
		const unsigned int top0 = outerTopStart + i;
		const unsigned int top1 = outerTopStart + i + 1;

		// 1枚目
		m_indices.emplace_back(bottom0);
		m_indices.emplace_back(top1);
		m_indices.emplace_back(bottom1);

		// 2枚目
		m_indices.emplace_back(bottom0);
		m_indices.emplace_back(top0);
		m_indices.emplace_back(top1);
	}

	// ------------------------------------------------------------
	// 下側の断面（内側の壁と外側の壁をつなぐ、厚みのフタ）
	// 法線は下向き（トンネルの外へ向く）
	// ------------------------------------------------------------
	const unsigned int capBottomInnerStart = static_cast<unsigned int>(m_vertices.size());
	for (unsigned int i = 0; i <= div; ++i)
	{
		const float azimuth = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(div);
		const float c = cosf(azimuth);
		const float s = sinf(azimuth);
		AddVertex(Vector3(m_radius * c, 0.0f, m_radius * s), Vector3(0.0f, -1.0f, 0.0f));
	}

	const unsigned int capBottomOuterStart = static_cast<unsigned int>(m_vertices.size());
	for (unsigned int i = 0; i <= div; ++i)
	{
		const float azimuth = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(div);
		const float c = cosf(azimuth);
		const float s = sinf(azimuth);
		AddVertex(Vector3(outerRadius * c, 0.0f, outerRadius * s), Vector3(0.0f, -1.0f, 0.0f));
	}

	for (unsigned int i = 0; i < div; ++i)
	{
		const unsigned int inner0 = capBottomInnerStart + i;
		const unsigned int inner1 = capBottomInnerStart + i + 1;
		const unsigned int outer0 = capBottomOuterStart + i;
		const unsigned int outer1 = capBottomOuterStart + i + 1;

		// 1枚目
		m_indices.emplace_back(inner0);
		m_indices.emplace_back(outer0);
		m_indices.emplace_back(outer1);

		// 2枚目
		m_indices.emplace_back(inner0);
		m_indices.emplace_back(outer1);
		m_indices.emplace_back(inner1);
	}

	// ------------------------------------------------------------
	// 上側の断面（内側の壁と外側の壁をつなぐ、厚みのフタ）
	// 法線は上向き（トンネルの外へ向く）
	// ------------------------------------------------------------
	const unsigned int capTopInnerStart = static_cast<unsigned int>(m_vertices.size());
	for (unsigned int i = 0; i <= div; ++i)
	{
		const float azimuth = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(div);
		const float c = cosf(azimuth);
		const float s = sinf(azimuth);
		AddVertex(Vector3(m_radius * c, m_height, m_radius * s), Vector3(0.0f, 1.0f, 0.0f));
	}

	const unsigned int capTopOuterStart = static_cast<unsigned int>(m_vertices.size());
	for (unsigned int i = 0; i <= div; ++i)
	{
		const float azimuth = (2.0f * PI * static_cast<float>(i)) / static_cast<float>(div);
		const float c = cosf(azimuth);
		const float s = sinf(azimuth);
		AddVertex(Vector3(outerRadius * c, m_height, outerRadius * s), Vector3(0.0f, 1.0f, 0.0f));
	}

	for (unsigned int i = 0; i < div; ++i)
	{
		const unsigned int inner0 = capTopInnerStart + i;
		const unsigned int inner1 = capTopInnerStart + i + 1;
		const unsigned int outer0 = capTopOuterStart + i;
		const unsigned int outer1 = capTopOuterStart + i + 1;

		// 1枚目
		m_indices.emplace_back(inner0);
		m_indices.emplace_back(outer1);
		m_indices.emplace_back(outer0);

		// 2枚目
		m_indices.emplace_back(inner0);
		m_indices.emplace_back(inner1);
		m_indices.emplace_back(outer1);
	}

	//	トンネルは車が中を通り抜けるので、上下の貫通口自体にフタ（円盤）は作らない
}
