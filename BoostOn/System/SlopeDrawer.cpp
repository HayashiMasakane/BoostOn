#include "System/SlopeDrawer.h"
#include "System/Renderer.h"
#include "System/MeshRenderer.h"
#include "System/Material.h"
#include "System/SlopeMesh.h"
#include "System/Shader.h"

namespace
{
	//	全ての坂で共有する描画部品
	SlopeMesh g_mesh;			//	坂の全体の形
	MeshRenderer g_renderer;
	SlopeMesh g_sideMesh;		//	側面(三角形の壁)だけ。側面の当たり判定の表示用
	MeshRenderer g_sideRenderer;
	Material g_material;		//	色は描くときに、Diffuse / Emission で変える
	Shader g_shader;
	bool g_isInitialized = false;

	//	ライティングを受けない単色で描く準備(色は Emission だけで出す。ライトの向きで暗くならない)
	void SetUnlitColor(const Color& _col)
	{
		g_material.SetDiffuse(Color(0.0f, 0.0f, 0.0f, _col.A()));
		g_material.SetEmission(_col);
		g_material.Update();
		g_material.SetGPU();
	}
}

void SlopeDrawerInit()
{
	if (g_isInitialized)
	{
		return;
	}

	g_mesh.Init(Color(1.0f, 1.0f, 1.0f, 1.0f));
	g_renderer.Init(g_mesh);

	g_sideMesh.Init(Color(1.0f, 1.0f, 1.0f, 1.0f), true);
	g_sideRenderer.Init(g_sideMesh);

	g_shader.Create(
		"shader/toonVS.hlsl",
		"shader/toonPS.hlsl");

	MATERIAL mtrl;
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(1, 1, 1, 1);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = FALSE;
	g_material.Create(mtrl);

	g_isInitialized = true;
}

void SlopeDrawerDraw(Matrix4x4 _mtx, Color _col)
{
	SlopeDrawerInit();

	Renderer::SetWorldMatrix(&_mtx);
	g_material.SetEmission(Color(0, 0, 0, 0));
	g_material.SetDiffuse(_col);
	g_material.Update();
	g_material.SetGPU();

	g_shader.SetGPU();
	g_renderer.Draw();
}

void SlopeDrawerDrawCollision(Matrix4x4 _mtx)
{
	SlopeDrawerInit();

	g_shader.SetGPU();

	//	当たり判定の形は坂の見た目と同じくさびなので、ワイヤーフレームで重ねて描く
	//	同じ面に重なって点滅しないよう、ほんの少しだけ大きくして描く。裏面も線が見えるようにカリングを切る
	Matrix4x4 enlarged = Matrix4x4::CreateScale(1.005f) * _mtx;
	Renderer::SetWorldMatrix(&enlarged);
	SetUnlitColor(Color(1.0f, 0.0f, 0.0f, 1.0f));

	Renderer::DisableCulling(false);
	Renderer::SetFillMode(D3D11_FILL_WIREFRAME);
	g_renderer.Draw();
	Renderer::SetFillMode(D3D11_FILL_SOLID);

	//	側面の壁(横から入ると押し戻される範囲)を塗りつぶしで重ねる。左右の面から少し外へ離して描く
	Matrix4x4 sideMtx = Matrix4x4::CreateScale(1.02f, 1.0f, 1.0f) * _mtx;
	Renderer::SetWorldMatrix(&sideMtx);
	SetUnlitColor(Color(1.0f, 0.5f, 0.0f, 1.0f));
	g_sideRenderer.Draw();

	Renderer::DisableCulling(true);

	//	共有のマテリアルなので、光を受ける通常の描画のために戻しておく
	g_material.SetEmission(Color(0, 0, 0, 0));
}
