#pragma once
#include	"CommonTypes.h"
#include	"Mesh.h"

/// <summary>
/// トンネル（厚みのある円柱）メッシュを生成・管理するクラス。
/// 車がその中を通り抜けることを想定し、上下のフタは作らず、
/// 内側の壁（車から見える面）・外側の壁・両端の断面（厚みの部分）で構成している。
/// </summary>
class TunnelMesh : public Mesh
{
private:
	unsigned int m_division_x = 1;	//	円周方向の分割数
	float  m_radius = 100.0f;		//	内側の半径
	float  m_height = 100.0f;		//	長さ（奥行き）
	float  m_thickness = 10.0f;	//	壁の厚み（外側の半径は m_radius + m_thickness）
	float  m_width = 0.0f;			//	円周長（半径から自動計算）
	Color m_color;					//	頂点カラー

public:
	void Init(
		int		_divx,
		float	_radius,
		float	_height,
		float	_thickness,
		Color _color);

	/// <summary>
	/// 頂点データを生成する
	/// トンネル側面（内側向き）の頂点情報を生成する
	/// </summary>
	void CreateVertex();

};
