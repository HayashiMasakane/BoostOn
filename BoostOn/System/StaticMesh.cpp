#include	<memory>
#include	"StaticMesh.h"
#include    "commontypes.h"
#include	"AssimpPerse.h"


/// <summary>
/// モデル情報を作成
/// </summary>
/// <param name="filename">生成したいモデルのファイル位置、</param>
/// <param name="texturedirectory">生成したいモデルのテクスチャ位置</param>
void StaticMesh::Load(std::string filename, std::string texturedirectory, bool _reverseOrientation)
{
	std::vector<MyAssimp::SUBSET> subsets{};					// サブセット情報
	std::vector<std::vector<MyAssimp::VERTEX>> vertices{};	// 頂点データ（メッシュ単位）
	std::vector<std::vector<unsigned int>> indices{};					// インデックスデータ（メッシュ単位）
	std::vector<MyAssimp::MATERIAL> materials{};				// マテリアル
	std::vector<std::unique_ptr<Texture>> embededtextures{};			// 内蔵テクスチャ群

	// assimpを使用してモデルデータを取得
	MyAssimp::GetModelData(filename, texturedirectory);

	subsets = MyAssimp::GetSubsets();							// サブセット情報取得
	vertices = MyAssimp::GetVertices();						// 頂点データ（メッシュ単位）
	indices = MyAssimp::GetIndices();							// インデックスデータ（メッシュ単位）
	materials = MyAssimp::GetMaterials();						// マテリアル情報取得

	m_diffusetextures = MyAssimp::GetDiffuseTextures();		// ｄｉｆｆｕｓｅテクスチャ情報取得

	// 頂点データ作成
	int meshidx = 0;

	for (const auto& mv : vertices)
	{
		for (auto& v : mv)
		{
			//	Y軸180度回転(X・Zを反転)してモデルの向きを逆に読み込む
			//	回転(鏡像ではない)なのでポリゴンの表裏(ワインディング順序)は崩れない
			float flip = _reverseOrientation ? -1.0f : 1.0f;

			VERTEX_3D vertex{};
			vertex.Position = Vector3(v.pos.x * flip, v.pos.y, v.pos.z * flip);
			vertex.Normal = Vector3(v.normal.x * flip, v.normal.y, v.normal.z * flip);
			vertex.TexCoord = Vector2(v.texcoord.x, v.texcoord.y);
			vertex.Diffuse = Color(v.color.r, v.color.g, v.color.b, v.color.a);

			vertex.bonecnt = v.bonecnt;
			for (int i = 0; i < 4; i++)
			{
				vertex.BoneIndex[i] = 0;
				vertex.BoneWeight[i] = 0.0f;
				vertex.BoneName[i] = "";
			}

			for (int i = 0; i < v.bonecnt; i++)
			{
				vertex.BoneIndex[i] = v.BoneIndex[i];
				vertex.BoneWeight[i] = v.BoneWeight[i];
				vertex.BoneName[i] = v.BoneName[i];
			}

			m_vertices.emplace_back(vertex);
		}
	}

	// インデックスデータ作成
	for (const auto& mi : indices)
	{
		for (auto& index : mi)
		{
			m_indices.emplace_back(index);
		}
	}

	// サブセットデータ作成
	for (const auto& sub : subsets)
	{
		SUBSET subset{};
		subset.VertexBase = sub.VertexBase;
		subset.VertexNum = sub.VertexNum;
		subset.IndexBase = sub.IndexBase;
		subset.IndexNum = sub.IndexNum;
		subset.MtrlName = sub.mtrlname;
		subset.MaterialIdx = sub.materialindex;					//	マテリアル配列のインデックス
		m_subsets.emplace_back(subset);
	}

	// マテリアルデータ作成(表示のための)
	for (const auto& m : materials)
	{
		MATERIAL material{};
		material.Ambient = Color(m.Ambient.r, m.Ambient.g, m.Ambient.b, m.Ambient.a);
		material.Diffuse = Color(m.Diffuse.r, m.Diffuse.g, m.Diffuse.b, m.Diffuse.a);
		material.Specular = Color(m.Specular.r, m.Specular.g, m.Specular.b, m.Specular.a);
		material.Emission = Color(m.Emission.r, m.Emission.g, m.Emission.b, m.Emission.a);
		material.Shiness = m.Shiness;
		if (m.diffusetexturename.empty())
		{
			material.TextureEnable = FALSE;
			m_diffusetexturenames.emplace_back("");
		}
		else
		{
			material.TextureEnable = TRUE;
			m_diffusetexturenames.emplace_back(m.diffusetexturename);
		}

		m_materials.emplace_back(material);
	}
}
