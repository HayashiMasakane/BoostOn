#include    "CommonTypes.h"
#include	<iostream>

#include	"transform.h"
#include	"MeshRenderer.h"
#include	"Material.h"
#include	"BoxMesh.h"
#include    "Shader.h"

static BoxMesh g_mesh;
static MeshRenderer g_renderer;
static Material g_material;
static Shader g_shader;

void BoxDrawerInit()
{
	g_mesh.Init(
		1,					// 幅
		1,					// 高さ
		1,					// 奥行
		Color(1,1,1,1));

	g_renderer.Init(g_mesh);

	// シェーダーの初期化
//	g_shader.Create(
//		"shader/unlitTextureVS.hlsl",				// 頂点シェーダー
//		"shader/unlitTexturePS.hlsl");			// ピクセルシェーダー

	g_shader.Create(
		"shader/toonVS.hlsl",				// 頂点シェーダー
		"shader/toonPS.hlsl");			// ピクセルシェーダー

	MATERIAL mtrl;
	// マテリアル生成
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(1, 1, 0, 1);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = FALSE;
	g_material.Create(mtrl);
}

void BoxDrawerDraw(float width, float height, float depth, 
	Color col, float posx, float posy, float posz)
{
	Matrix4x4 mtx = Matrix4x4::CreateScale(width,height,depth);

	mtx._41 = posx;
	mtx._42 = posy;
	mtx._43 = posz;

	g_shader.SetGPU();

	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();

	g_material.SetGPU();
	g_renderer.Draw();
}

void BoxDrawerDraw(SRT rts,Color col)
{
	Matrix4x4 mtx = rts.GetMatrix();

	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();
	g_material.SetGPU();

	g_shader.SetGPU();

	g_renderer.Draw();
}

void BoxDrawerDraw(Matrix4x4 mtx, Color col)
{
	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();
	g_material.SetGPU();

	g_shader.SetGPU();

	g_renderer.Draw();
}

// Draws without lighting: color goes through Emission only (used for debug shapes seen from inside, e.g. CameraPointGroup)
void BoxDrawerDrawUnlit(Matrix4x4 mtx, Color col)
{
	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(Color(0, 0, 0, col.A()));
	g_material.SetEmission(col);
	g_material.Update();
	g_material.SetGPU();

	g_shader.SetGPU();

	g_renderer.Draw();

	// restore: the material is shared with the lit draws
	g_material.SetEmission(Color(0, 0, 0, 0));
}

// Draws a collision shape: red wireframe without lighting. Slightly enlarged so it does not z-fight with the solid mesh
void BoxDrawerDrawCollision(Matrix4x4 mtx)
{
	Matrix4x4 enlarged = Matrix4x4::CreateScale(1.005f) * mtx;
	Renderer::DisableCulling(false);
	Renderer::SetFillMode(D3D11_FILL_WIREFRAME);
	BoxDrawerDrawUnlit(enlarged, Color(1.0f, 0.0f, 0.0f, 1.0f));
	Renderer::SetFillMode(D3D11_FILL_SOLID);
	Renderer::DisableCulling(true);
}
