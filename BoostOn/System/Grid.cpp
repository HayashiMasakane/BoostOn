#include "System/Grid.h"
#include "System/Transform.h"
#include "System/BoxDrawer.h"
#include <algorithm>
#include <cmath>
#include <cstdlib>

namespace System
{
	/// <summary>
	/// マスの大きさ(整数)とマスの数を指定して作る
	/// </summary>
	/// <param name="_cellSize">1マスの一辺の長さ(整数)。範囲の外は収める</param>
	/// <param name="_countX">X方向のマスの数。範囲の外は収める</param>
	/// <param name="_countZ">Z方向のマスの数。範囲の外は収める</param>
	Grid::Grid(int _cellSize, int _countX, int _countZ)
		: m_cellSize(std::clamp(_cellSize, MIN_CELL_SIZE, MAX_CELL_SIZE))
		, m_countX(std::clamp(_countX, MIN_COUNT, MAX_COUNT))
		, m_countZ(std::clamp(_countZ, MIN_COUNT, MAX_COUNT))
	{
	}

	/// <summary>
	/// ワールド座標が属するマス番号を求める(存在範囲の外でも計算する)
	/// </summary>
	/// <param name="_position">ワールド座標。高さは使わない</param>
	CellId Grid::GetCellId(const Vector3& _position) const
	{
		const float cellSize = static_cast<float>(m_cellSize);

		CellId id;
		id.x = static_cast<int>(std::floor((_position.x - ANCHOR_X - GetOffsetX()) / cellSize));
		id.z = static_cast<int>(std::floor((_position.z - ANCHOR_Z - GetOffsetZ()) / cellSize));
		return id;
	}

	/// <summary>
	/// SRT の位置(pos)が属するマス番号を求める
	/// 回転・スケール・ピボットは使わない
	/// </summary>
	/// <param name="_srt">マス番号を知りたい物の SRT</param>
	CellId Grid::GetCellId(const SRT& _srt) const
	{
		return GetCellId(_srt.pos);
	}

	/// <summary>
	/// 位置が属するマスを、1つの64bit整数(キー)で求める
	/// </summary>
	int64_t Grid::GetCellKey(const Vector3& _position) const
	{
		return MakeKey(GetCellId(_position));
	}

	/// <summary>
	/// SRT の位置(pos)が属するマスを、1つの64bit整数(キー)で求める
	/// </summary>
	int64_t Grid::GetCellKey(const SRT& _srt) const
	{
		return MakeKey(GetCellId(_srt.pos));
	}

	/// <summary>
	/// マス番号のマスの中心のワールド座標を返す
	/// </summary>
	Vector3 Grid::GetCellCenter(const CellId& _id) const
	{
		const float cellSize = static_cast<float>(m_cellSize);

		return Vector3(
			ANCHOR_X + GetOffsetX() + (_id.x + 0.5f) * cellSize,
			ANCHOR_Y,
			ANCHOR_Z + GetOffsetZ() + (_id.z + 0.5f) * cellSize);
	}

	/// <summary>
	/// マス番号が存在範囲の中か
	/// </summary>
	bool Grid::Contains(const CellId& _id) const
	{
		return _id.x >= GetRangeMinX() && _id.x <= GetRangeMaxX()
			&& _id.z >= GetRangeMinZ() && _id.z <= GetRangeMaxZ();
	}

	/// <summary>
	/// 有効範囲の中心を、渡された位置のマスにする
	/// 位置からマス番号を求めて保存するだけ。見た目の範囲は使わない
	/// </summary>
	/// <param name="_position">中心にする位置(カメラの位置など)。高さは使わない</param>
	void Grid::SetActiveRange(const Vector3& _position)
	{
		m_activeCenter = GetCellId(_position);
	}

	/// <summary>
	/// マス番号が、有効範囲(中心 ± 半径。両端を含む)の中か
	/// </summary>
	bool Grid::IsInActiveRange(const CellId& _id) const
	{
		return std::abs(_id.x - m_activeCenter.x) <= m_activeRadius
			&& std::abs(_id.z - m_activeCenter.z) <= m_activeRadius;
	}

	/// <summary>
	/// 格子線を地面の上に描く(範囲は存在範囲と同じ。カメラには追従しない)
	/// Z方向に伸びる線を (マスの数X + 1) 本、X方向に伸びる線を (マスの数Z + 1) 本並べる
	/// 線の位置は、論理のマスの境界(基準 + 番号 * マスの大きさ)
	/// </summary>
	void Grid::Draw() const
	{
		if (!m_isVisible)
		{
			return;
		}

		const float cellSize = static_cast<float>(m_cellSize);
		const float totalX = m_countX * cellSize;
		const float totalZ = m_countZ * cellSize;

		//	格子の左下の角と、格子の中心のワールド座標
		const float minXPos = ANCHOR_X + GetOffsetX() + GetRangeMinX() * cellSize;
		const float minZPos = ANCHOR_Z + GetOffsetZ() + GetRangeMinZ() * cellSize;
		const float centerXPos = minXPos + totalX * 0.5f;
		const float centerZPos = minZPos + totalZ * 0.5f;

		const float y = ANCHOR_Y + m_height;
		const float lineHeight = 0.4f;

		//	Z方向に伸びる線(Xの境界ごと)
		for (int i = 0; i <= m_countX; ++i)
		{
			Matrix4x4 mtx =
				Matrix4x4::CreateScale(m_lineThickness, lineHeight, totalZ) *
				Matrix4x4::CreateTranslation(minXPos + i * cellSize, y, centerZPos);
			BoxDrawerDraw(mtx, m_lineColor);
		}

		//	X方向に伸びる線(Zの境界ごと)
		for (int i = 0; i <= m_countZ; ++i)
		{
			Matrix4x4 mtx =
				Matrix4x4::CreateScale(totalX, lineHeight, m_lineThickness) *
				Matrix4x4::CreateTranslation(centerXPos, y, minZPos + i * cellSize);
			BoxDrawerDraw(mtx, m_lineColor);
		}
	}
}
