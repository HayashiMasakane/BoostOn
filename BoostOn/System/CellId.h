#pragma once

/**
 * @file CellId.h
 * @brief 格子のマスの番号を表すCellIdの宣言
 */

namespace System
{
	/**
	 * @struct CellId
	 * @brief マスの番号。世界に固定された整数の組(x, z)
	 *
	 * 表示の窓を動かしても、同じ場所のマスは同じ番号のまま変わらない。
	 * 位置からの求め方は Grid::GetCellId() を参照。
	 */
	struct CellId
	{
		int x = 0;
		int z = 0;

		bool operator==(const CellId& _other) const { return x == _other.x && z == _other.z; }
		bool operator!=(const CellId& _other) const { return !(*this == _other); }
	};
}