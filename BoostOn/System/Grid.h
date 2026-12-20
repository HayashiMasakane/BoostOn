#pragma once

/**
 * @file Grid.h
 * @brief ワールドの地面(XZ平面)を、同じ大きさの四角いマスで区切る格子を表すGridクラスの宣言
 */

#include <algorithm>
#include <cstdint>
#include "System/CommonTypes.h"
#include "System/Transform.h"
#include "System/CellId.h"

namespace System
{
	/**
	 * @class Grid
	 * @brief 地面を、同じ大きさの四角いマスで区切る格子。マスの数は作るときに決める。マスの大きさ(整数)は、あとから SetCellSize() で変えられる
	 *
	 * --- 決まっていること ---
	 *   マスの数       : X方向・Z方向それぞれ MIN_COUNT 〜 MAX_COUNT 個。コンストラクタで決め、あとから変えられない
	 *   マスの大きさ   : 整数のみ。MIN_CELL_SIZE 〜 MAX_CELL_SIZE
	 *   基準(アンカー) : 格子全体の中心がワールドの (0, 0, 0) に来る(マスの数が奇数なら、中央のマスの中心が原点)
	 *   見た目の範囲   : 存在範囲に固定(カメラには追従しない)
	 *
	 * --- 構造 ---
	 *
	 * [論理のマス]
	 *   マス番号 CellId は、整数の組(x, z)。範囲に制限はなく、負の値もある
	 *
	 *     x = floor((位置X - 基準X - ずれX) / cellSize)
	 *     z = floor((位置Z - 基準Z - ずれZ) / cellSize)
	 *
	 *   ずれ = マスの数が奇数のときだけ -cellSize / 2、偶数なら 0
	 *   (奇数だと、そのままでは原点がマスの角に来て、中央のマスが原点からずれてしまうため)
	 *   マス n は [ずれ + n * cellSize, ずれ + (n + 1) * cellSize) の範囲を覆う(境界は番号の大きい方のマスに属す)。
	 *   マスの中心 = 基準 + ずれ + (n + 0.5) * cellSize
	 *
	 *   マスそのものは記録せず、番号は位置から計算で求める。
	 *
	 * [存在範囲] 格子として扱う番号の範囲(マスの数で決まる)
	 *   原点を中心に N 個: 番号 -(N/2) 〜 -(N/2) + N - 1(両端を含む)。50 個なら -25 〜 24、5 個なら -2 〜 2
	 *
	 * [見た目の範囲] 存在範囲と同じ範囲を描く
	 *   カメラの位置などには追従しない。線は論理のマスの境界の上に重なる
	 */
	class Grid
	{
	public:
		//	--- 値の範囲・既定値 ---
		static constexpr int DEFAULT_COUNT = 50;		//	マスの数の既定値(X方向・Z方向とも)
		static constexpr int MIN_COUNT = 1;				//	マスの数の下限
		static constexpr int MAX_COUNT = 200;			//	マスの数の上限(線を描く数が増えすぎないための上限)
		static constexpr int DEFAULT_CELL_SIZE = 60;	//	マスの大きさの既定値(60 x 50 = 3000。地面の大きさに合わせた値)
		static constexpr int MIN_CELL_SIZE = 1;			//	マスの大きさの下限
		static constexpr int MAX_CELL_SIZE = 1000;		//	マスの大きさの上限
		static constexpr int DEFAULT_ACTIVE_RADIUS = 11;	//	有効範囲の半径の既定値(マスの数)

	private:
		//	--- 基準(固定) ---
		static constexpr float ANCHOR_X = 0.0f;			//	基準のX。変更できない
		static constexpr float ANCHOR_Y = 0.0f;			//	基準の高さ(描く高さの基準)。変更できない
		static constexpr float ANCHOR_Z = 0.0f;			//	基準のZ。変更できない

		int m_cellSize = DEFAULT_CELL_SIZE;				//	1マスの一辺の長さ(整数)
		int m_countX = DEFAULT_COUNT;					//	X方向のマスの数。コンストラクタで決まる
		int m_countZ = DEFAULT_COUNT;					//	Z方向のマスの数。コンストラクタで決まる

		//	マスの数が奇数のとき、格子の中心(原点)を中央のマスの中心に合わせるための、半マスぶんのずれ
		float GetOffsetX() const { return (m_countX % 2 != 0) ? -0.5f * static_cast<float>(m_cellSize) : 0.0f; }
		float GetOffsetZ() const { return (m_countZ % 2 != 0) ? -0.5f * static_cast<float>(m_cellSize) : 0.0f; }

		//	--- 有効範囲(論理の判定用。見た目とは無関係) ---
		CellId m_activeCenter;							//	有効範囲の中心のマス番号(SetActiveRange()で、位置から求めて入れる)
		int m_activeRadius = DEFAULT_ACTIVE_RADIUS;		//	中心から何マス先までを有効にするか

		bool m_isVisible = false;						//	描くか
		float m_height = 0.5f;							//	地面からどれだけ上に描くか
		float m_lineThickness = 1.5f;					//	線の太さ
		Color m_lineColor = Color(0.95f, 0.95f, 0.95f, 1.0f);	//	線の色

	public:
		//	=================================================
		//	生成
		//	=================================================

		//	マスの大きさ(整数)とマスの数を指定して作る
		//	範囲の外の値は、MIN 〜 MAX の範囲に収める。作ったあとで変えられるのは、マスの大きさだけ
		explicit Grid(int _cellSize = DEFAULT_CELL_SIZE, int _countX = DEFAULT_COUNT, int _countZ = DEFAULT_COUNT);

		//	=================================================
		//	マスの大きさ・マスの数
		//	=================================================

		//	1マスの大きさ(整数)
		int GetCellSize() const { return m_cellSize; }
		//	1マスの大きさを変える。範囲の外の値は、MIN 〜 MAX の範囲に収める
		void SetCellSize(int _cellSize) { m_cellSize = std::clamp(_cellSize, MIN_CELL_SIZE, MAX_CELL_SIZE); }

		//	マスの数
		int GetCountX() const { return m_countX; }
		int GetCountZ() const { return m_countZ; }

		//	存在範囲(基準を中心に、マスの数だけ。両端を含む)
		int GetRangeMinX() const { return -(m_countX / 2); }
		int GetRangeMaxX() const { return GetRangeMinX() + m_countX - 1; }
		int GetRangeMinZ() const { return -(m_countZ / 2); }
		int GetRangeMaxZ() const { return GetRangeMinZ() + m_countZ - 1; }

		//	格子全体の大きさ(マスの大きさ x マスの数)
		int GetTotalSizeX() const { return m_cellSize * m_countX; }
		int GetTotalSizeZ() const { return m_cellSize * m_countZ; }

		//	基準(固定)
		static Vector3 GetAnchor() { return Vector3(ANCHOR_X, ANCHOR_Y, ANCHOR_Z); }

		//	ワールド座標が属するマス番号を求める。存在範囲の外でも計算する。高さは使わない
		CellId GetCellId(const Vector3& _position) const;

		//	SRT の位置(pos)が属するマス番号を求める。回転・スケールは使わない
		CellId GetCellId(const SRT& _srt) const;

		//	位置・SRT が属するマスを、1つの64bit整数(キー)で求める。MakeKey(GetCellId(...)) と同じ
		//	マップ(表)のキーや、マスの同一判定にそのまま使える
		int64_t GetCellKey(const Vector3& _position) const;
		int64_t GetCellKey(const SRT& _srt) const;

		//	マス番号のマスの中心のワールド座標(高さは基準と同じ)
		Vector3 GetCellCenter(const CellId& _id) const;

		//	マス番号の組を、マップのキーなどに使える1つの64bit整数にまとめる
		static int64_t MakeKey(const CellId& _id)
		{
			return (static_cast<int64_t>(_id.x) << 32) | static_cast<uint32_t>(_id.z);
		}

		//	マス番号が存在範囲の中か
		bool Contains(const CellId& _id) const;

		//	=================================================
		//	有効範囲(エフェクトなどを、カメラの近くだけ処理・描画するための判定用。見た目とは無関係)
		//	=================================================

		//	_position(普通はカメラの位置)のマスを中心にする。高さは使わない
		//	格子の表示とは別。格子を非表示にしても、有効範囲は動く
		//	使う側(EffectManager::UpdateAll など)より前に、毎フレーム呼ぶ
		void SetActiveRange(const Vector3& _position);

		//	マス番号が、有効範囲(中心 ± 半径。両端を含む)の中か
		bool IsInActiveRange(const CellId& _id) const;

		//	有効範囲の半径(マスの数)。0未満は0にする
		void SetActiveRadius(int _radius) { m_activeRadius = (std::max)(_radius, 0); }
		int GetActiveRadius() const { return m_activeRadius; }

		//	有効範囲の中心のマス番号
		const CellId& GetActiveCenter() const { return m_activeCenter; }

		//	=================================================
		//	見た目(表示範囲は存在範囲と同じ)
		//	=================================================

		void SetVisible(bool _visible) { m_isVisible = _visible; }
		bool IsVisible() const { return m_isVisible; }

		void SetHeight(float _height) { m_height = _height; }
		float GetHeight() const { return m_height; }

		void SetLineThickness(float _thickness) { m_lineThickness = _thickness; }
		float GetLineThickness() const { return m_lineThickness; }
		void SetLineColor(const Color& _color) { m_lineColor = _color; }

		//	窓の格子線を、地面の上に描く。非表示のときは何もしない
		//	専用のライン描画がないため、細い直方体を線の代わりに並べる
		void Draw() const;
	};
}
