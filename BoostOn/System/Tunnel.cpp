#include"System/Tunnel.h"
#include"System/TunnelDrawer.h"
namespace System::Primitive
{
	/// <summary>
	/// サイズを渡すコンストラクタ
	/// </summary>
	/// <param name="_radius">半径</param>
	/// <param name="_height">長さ</param>
	Tunnel::Tunnel(float _radius, float _height) :m_radius(_radius), m_height(_height)
	{

	}

	/// <summary>
	/// SRTに対応した描画関数
	/// </summary>
	/// <param name="srt">SRT</param>
	/// <param name="col">色</param>
	void Tunnel::Draw(SRT srt, Color col)
	{
		srt.scale = Vector3(m_radius, m_height, m_radius);
		TunnelDrawerDraw(srt, col);
	}

	/// <summary>
	/// Matrix4x4に対応した描画関数
	/// </summary>
	/// <param name="mtx">Matrix4x4</param>
	/// <param name="col">色</param>
	void Tunnel::Draw(Matrix4x4 mtx, Color col)
	{
		Matrix4x4 scale = Matrix4x4::CreateScale(m_radius, m_height, m_radius);
		mtx = scale * mtx;
		TunnelDrawerDraw(mtx, col);
	}

	/// <summary>
	/// サイズをセットする
	/// </summary>
	/// <param name="radius">半径</param>
	/// <param name="height">長さ</param>
	/// <param name="depth">対象なし</param>
	void Tunnel::SetScale(float radius, float height, float depth)
	{
		m_radius = radius;
		m_height = height;
	}

	/// <summary>
	/// 半径を取得
	/// </summary>
	/// <returns>半径</returns>
	float Tunnel::GetRadius() const
	{
		return m_radius;
	}

	/// <summary>
	/// 長さを取得
	/// </summary>
	/// <returns>長さ</returns>
	float Tunnel::GetHeight() const
	{
		return m_height;
	}

}
