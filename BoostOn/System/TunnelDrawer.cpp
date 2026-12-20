#include	<iostream>
#include	"CommonTypes.h"
#include	"MeshRenderer.h"
#include	"Material.h"
#include	"System/TunnelMesh.h"
#include	"System/TunnelDrawer.h"
#include	"Shader.h"
#include	"Transform.h"

namespace
{
	TunnelMesh g_mesh;
	MeshRenderer g_renderer;
	Material g_material;
	Shader g_shader;
}

/// <summary>
/// トンネル描画に使う共有メッシュ・シェーダー・マテリアルの初期化
/// </summary>
void TunnelDrawerInit()
{
	g_mesh.Init(50,			// 分割数
		1,					// 半径
		1,					// 長さ
		TUNNEL_THICKNESS_RATIO,	// 厚み（半径に対する比率。当たり判定側とも共有する）
		Color(1, 1, 1, 1));

	g_renderer.Init(g_mesh);

	MATERIAL mtrl;
	// マテリアル生成
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(1, 1, 0, 1);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = FALSE;

	g_material.Create(mtrl);

	// シェーダーの初期化
	g_shader.Create(
		"shader/toonVS.hlsl",				// 頂点シェーダー
		"shader/toonPS.hlsl");			// ピクセルシェーダー

}

void TunnelDrawerDraw(float _radius, float _height, Color _col, float _posx, float _posy, float _posz)
{
	Matrix4x4 mtx = Matrix4x4::CreateScale(_radius, _height, _radius);

	mtx._41 = _posx;
	mtx._42 = _posy;
	mtx._43 = _posz;

	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(_col);
	g_material.Update();

	g_material.SetGPU();
	g_shader.SetGPU();
	g_renderer.Draw();
}

void TunnelDrawerDraw(SRT _srt, Color _col)
{
	Matrix4x4 mtx = _srt.GetMatrix();

	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(_col);
	g_material.Update();

	g_material.SetGPU();
	g_shader.SetGPU();
	g_renderer.Draw();
}

void TunnelDrawerDraw(Matrix4x4 _mtx, Color _col)
{
	Renderer::SetWorldMatrix(&_mtx);
	g_material.SetDiffuse(_col);
	g_material.Update();

	g_shader.SetGPU();

	g_material.SetGPU();
	g_renderer.Draw();
}
