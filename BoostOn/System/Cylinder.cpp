#include"System/Cylinder.h"
#include"System/CylinderDrawer.h"
namespace System::Primitive
{
	/// <summary>
	/// サイズを渡すコンストラクタ
	/// </summary>
	/// <param name="r"></param>
	/// <param name="h"></param>
	Cylinder::Cylinder(float _r, float _h) :m_radius(_r),m_height(_h)
	{

	}

	/// <summary>
	/// SRTに対応した描画関数
	/// </summary>
	/// <param name="srt">SRT</param>
	/// <param name="col">色</param>
	void Cylinder::Draw(SRT srt, Color col) 
	{
		srt.scale = Vector3(m_radius, m_height, m_radius);
		CylinderDrawerDraw(srt, col);
	}

	/// <summary>
	/// Matrix4x4に対応した描画関数
	/// </summary>
	/// <param name="srt">Matrix4x4</param>	
	/// <param name="col">色</param>
	void Cylinder::Draw(Matrix4x4 mtx, Color col) 
	{
		Matrix4x4 scale = Matrix4x4::CreateScale(m_radius, m_height, m_radius);
		mtx = scale * mtx;
		CylinderDrawerDraw(mtx, col);
	}

	/// <summary>
	/// サイズをセットする
	/// </summary>
	/// <param name="radius">半径</param>
	/// <param name="height">高さ</param>
	/// <param name="depth">対象なし</param>
	void Cylinder::SetScale(float radius, float height, float depth)
	{
		m_radius = radius;
		m_height = height;
	}

	/// <summary>
	/// 半径を取得
	/// </summary>
	/// <returns>半径</returns>
	float Cylinder::GetRadius() const
	{
		return m_radius;
	}

	/// <summary>
	/// 高さを取得
	/// </summary>
	/// <returns>高さ</returns>
	float Cylinder::GetHeight() const
	{
		return m_height;
	}

}