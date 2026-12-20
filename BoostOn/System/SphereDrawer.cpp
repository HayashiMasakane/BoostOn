#include "SphereDrawer.h"
#include "Mesh.h"
#include "MeshRenderer.h"
#include "Material.h"
#include "Shader.h"

namespace
{
	//	半径1の球を、緯線と経線のラインリストで持つメッシュ
	class SphereLineMesh : public Mesh
	{
	public:
		void Init(int _stacks, int _slices)
		{
			m_vertices.clear();
			m_indices.clear();

			//	頂点: 北極から南極まで(_stacks + 1段) × 経度(_slices個)
			for (int i = 0; i <= _stacks; i++)
			{
				float phi = DirectX::XM_PI * static_cast<float>(i) / static_cast<float>(_stacks);
				for (int j = 0; j < _slices; j++)
				{
					float theta = DirectX::XM_2PI * static_cast<float>(j) / static_cast<float>(_slices);

					VERTEX_3D v;
					v.Position = Vector3(std::sinf(phi) * std::cosf(theta), std::cosf(phi), std::sinf(phi) * std::sin(theta));
					v.Normal = v.Position;
					v.Diffuse = Color(1, 1, 1, 1);
					m_vertices.push_back(v);
				}
			}

			auto index = [_slices](int _stack, int _slice) { return static_cast<uint32_t>(_stack * _slices + (_slice % _slices)); };

			//	緯線(同じ段をぐるっと一周)
			for (int i = 1; i < _stacks; i++)
			{
				for (int j = 0; j < _slices; j++)
				{
					m_indices.push_back(index(i, j));
					m_indices.push_back(index(i, j + 1));
				}
			}

			//	経線(北極から南極まで縦につなぐ)
			for (int j = 0; j < _slices; j++)
			{
				for (int i = 0; i < _stacks; i++)
				{
					m_indices.push_back(index(i, j));
					m_indices.push_back(index(i + 1, j));
				}
			}
		}
	};

	SphereLineMesh g_mesh;
	MeshRenderer g_renderer;
	Material g_material;
	Shader g_shader;
	bool g_isInit = false;

	void Init()
	{
		g_mesh.Init(12, 24);
		g_renderer.Init(g_mesh);

		g_shader.Create(
			"shader/toonVS.hlsl",
			"shader/toonPS.hlsl");

		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(0, 0, 0, 1);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = FALSE;
		g_material.Create(mtrl);

		g_isInit = true;
	}
}

void SphereDrawerDrawWire(const Vector3& _center, float _radius, Color _color)
{
	if (!g_isInit)
	{
		Init();
	}

	Matrix4x4 mtx = Matrix4x4::CreateScale(_radius) * Matrix4x4::CreateTranslation(_center);

	Renderer::SetWorldMatrix(&mtx);
	//	ライティングを受けないよう、色はEmissionだけで出す
	g_material.SetDiffuse(Color(0, 0, 0, _color.A()));
	g_material.SetEmission(_color);
	g_material.Update();
	g_material.SetGPU();

	g_shader.SetGPU();

	g_renderer.Draw(D3D11_PRIMITIVE_TOPOLOGY_LINELIST);

	//	マテリアルは他の描画と共有しているので戻す
	g_material.SetEmission(Color(0, 0, 0, 0));
}
