#include "System/OneWayWallDrawer.h"
#include "System/Renderer.h"
#include "System/MeshRenderer.h"
#include "System/Material.h"
#include "System/Mesh.h"
#include "System/Shader.h"

namespace
{
	//	+Z を表にした平らなメッシュ
	class FlatMesh : public Mesh
	{
	public:
		void AddTriangle(const Vector2& _p0, Vector2 _p1, Vector2 _p2)
		{
			//	表(+Z)から見て時計回りにそろえる
			if ((_p1 - _p0).x * (_p2 - _p0).y - (_p1 - _p0).y * (_p2 - _p0).x < 0.0f)
			{
				std::swap(_p1, _p2);
			}
			for (const Vector2& position : { _p0, _p1, _p2 })
			{
				VERTEX_3D vertex{};
				vertex.Position = Vector3(position.x, position.y, 0.0f);
				vertex.Normal = Vector3(0.0f, 0.0f, 1.0f);
				vertex.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
				m_vertices.push_back(vertex);
				m_indices.push_back(static_cast<uint32_t>(m_indices.size()));
			}
		}
	};

	FlatMesh g_panel;
	FlatMesh g_arrow;
	MeshRenderer g_panelRenderer;
	MeshRenderer g_arrowRenderer;
	Material g_material;
	Shader g_shader;
	bool g_isInitialized = false;

	//	ライティングを受けない単色で描く
	void Draw(MeshRenderer& _renderer, Matrix4x4 _mtx, const Color& _col)
	{
		OneWayWallDrawerInit();
		Renderer::SetWorldMatrix(&_mtx);
		g_material.SetDiffuse(Color(0.0f, 0.0f, 0.0f, _col.A()));
		g_material.SetEmission(_col);
		g_material.Update();
		g_material.SetGPU();
		g_shader.SetGPU();
		_renderer.Draw();
	}
}

void OneWayWallDrawerInit()
{
	if (g_isInitialized)
	{
		return;
	}

	g_panel.AddTriangle(Vector2(-0.5f, 0.5f), Vector2(0.5f, 0.5f), Vector2(0.5f, -0.5f));
	g_panel.AddTriangle(Vector2(-0.5f, 0.5f), Vector2(0.5f, -0.5f), Vector2(-0.5f, -0.5f));
	g_panelRenderer.Init(g_panel);

	//	上向きの矢印(三角の先端と、四角い軸)
	g_arrow.AddTriangle(Vector2(0.0f, 0.45f), Vector2(0.3f, 0.05f), Vector2(-0.3f, 0.05f));
	g_arrow.AddTriangle(Vector2(-0.1f, 0.05f), Vector2(0.1f, 0.05f), Vector2(0.1f, -0.45f));
	g_arrow.AddTriangle(Vector2(-0.1f, 0.05f), Vector2(0.1f, -0.45f), Vector2(-0.1f, -0.45f));
	g_arrowRenderer.Init(g_arrow);

	g_shader.Create("shader/toonVS.hlsl", "shader/toonPS.hlsl");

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

void OneWayWallDrawerDrawPanel(Matrix4x4 _mtx, Color _col)
{
	Draw(g_panelRenderer, _mtx, _col);
}

void OneWayWallDrawerDrawArrow(Matrix4x4 _mtx, Color _col)
{
	Draw(g_arrowRenderer, _mtx, _col);
}
