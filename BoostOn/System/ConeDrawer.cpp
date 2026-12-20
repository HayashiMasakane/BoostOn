#include	<cmath>
#include	"System/ConeDrawer.h"
#include	"CommonTypes.h"
#include	"MeshRenderer.h"
#include	"Material.h"
#include	"Mesh.h"
#include	"Shader.h"
#include	"Transform.h"

namespace
{
	//	円錐のメッシュ(底の半径1、底は z=0、頂点は z=1)
	//	側面と底面は法線が違うので、頂点を共有しない
	class ConeMesh : public Mesh
	{
	public:
		void Init(int _division, Color _color)
		{
			m_vertices.clear();
			m_indices.clear();

			const unsigned int div = static_cast<unsigned int>(_division < 3 ? 3 : _division);
			const float twoPi = 6.28318530718f;

			auto AddVertex = [&](const Vector3& _position, Vector3 _normal)
				{
					VERTEX_3D v{};
					v.Position = _position;
					_normal.Normalize();
					v.Normal = _normal;
					v.Diffuse = _color;
					m_vertices.emplace_back(v);
				};

			//	側面。法線は、底の円の外向き(x, y)に、斜面の傾きぶんの前向き(z)を足したもの(底の半径1、高さ1なので、等しい)
			const unsigned int sideRingStart = static_cast<unsigned int>(m_vertices.size());
			for (unsigned int i = 0; i <= div; ++i)
			{
				const float a = twoPi * static_cast<float>(i) / static_cast<float>(div);
				const float c = std::cosf(a);
				const float s = std::sinf(a);
				AddVertex(Vector3(c, s, 0.0f), Vector3(c, s, 1.0f));
			}

			//	頂点は、1枚の三角形ごとに法線を変えたいので、輪の数だけ別に作る(法線は、その輪の中間の向き)
			const unsigned int apexStart = static_cast<unsigned int>(m_vertices.size());
			for (unsigned int i = 0; i < div; ++i)
			{
				const float a = twoPi * (static_cast<float>(i) + 0.5f) / static_cast<float>(div);
				AddVertex(Vector3(0.0f, 0.0f, 1.0f), Vector3(std::cosf(a), std::sinf(a), 1.0f));
			}

			//	側面(外から見て表になる向き)
			for (unsigned int i = 0; i < div; ++i)
			{
				m_indices.emplace_back(sideRingStart + i);
				m_indices.emplace_back(sideRingStart + i + 1);
				m_indices.emplace_back(apexStart + i);
			}

			//	底面(法線は -Z)
			const unsigned int baseCenter = static_cast<unsigned int>(m_vertices.size());
			AddVertex(Vector3(0.0f, 0.0f, 0.0f), Vector3(0.0f, 0.0f, -1.0f));
			const unsigned int baseRingStart = static_cast<unsigned int>(m_vertices.size());
			for (unsigned int i = 0; i <= div; ++i)
			{
				const float a = twoPi * static_cast<float>(i) / static_cast<float>(div);
				AddVertex(Vector3(std::cosf(a), std::sinf(a), 0.0f), Vector3(0.0f, 0.0f, -1.0f));
			}
			for (unsigned int i = 0; i < div; ++i)
			{
				m_indices.emplace_back(baseCenter);
				m_indices.emplace_back(baseRingStart + i + 1);
				m_indices.emplace_back(baseRingStart + i);
			}
		}
	};

	ConeMesh g_mesh;
	MeshRenderer g_renderer;
	Material g_material;
	Shader g_shader;
}

void ConeDrawerInit()
{
	g_mesh.Init(32, Color(1, 1, 1, 1));
	g_renderer.Init(g_mesh);

	MATERIAL mtrl;
	mtrl.Ambient = Color(0, 0, 0, 0);
	mtrl.Diffuse = Color(1, 1, 0, 1);
	mtrl.Emission = Color(0, 0, 0, 0);
	mtrl.Specular = Color(0, 0, 0, 0);
	mtrl.Shiness = 0;
	mtrl.TextureEnable = FALSE;
	g_material.Create(mtrl);

	g_shader.Create(
		"shader/toonVS.hlsl",
		"shader/toonPS.hlsl");
}

void ConeDrawerDraw(Matrix4x4 mtx, Color col)
{
	Renderer::SetWorldMatrix(&mtx);
	g_material.SetDiffuse(col);
	g_material.Update();

	g_shader.SetGPU();
	g_material.SetGPU();
	g_renderer.Draw();
}
