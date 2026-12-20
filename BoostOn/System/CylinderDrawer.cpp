#include	<iostream>
#include	"CommonTypes.h"
#include	"MeshRenderer.h"
#include	"Material.h"
#include	"CylinderMesh.h"
#include	"Shader.h"
#include	"Transform.h"

static CylinderMesh g_mesh;
static MeshRenderer g_renderer;
static Material g_material;
static Shader g_shader;



void CylinderDrawerDraw(float radius, float hieght, Color col, float posx, float posy, float posz);

void CylinderDrawerInit()
{
	g_mesh.Init(50,			// 分割数
		1,					// 半径
		1,					// 高さ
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

void CylinderDrawerDraw(float radius, float height, Color col, float posx, float posy, float posz)
{
	Matrix4x4 mtx = Matrix4x4::CreateScale(radius, height, radius);

	mtx._41 = posx;
	mtx._42 = posy;
	mtx._43 = posz;

	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();

	g_material.SetGPU();
	g_shader.SetGPU();
	g_renderer.Draw();
}

void CylinderDrawerDraw(SRT rts, Color col)
{
	Matrix4x4 mtx = rts.GetMatrix();

	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();

	g_material.SetGPU();
	g_shader.SetGPU();
	g_renderer.Draw();
}

void CylinderDrawerDraw(Matrix4x4 mtx, Color col)
{
	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();

	g_shader.SetGPU();

	g_material.SetGPU();
	g_renderer.Draw();
}
