#include"System/Model3D.h"
#include"System/Transform.h"
//	描画に必要な物
#include"System/Renderer.h"
#include"System/Shader.h"
#include"System/MeshManager.h"
#include"System/StaticMeshRenderer.h"
#include"System/RegisterError.h"
#include<unordered_map>

namespace System
{

	void Model3D::Init(std::string _meshId, std::string _fileName, std::string _textureDirectoryName, bool _reverseOrientation)
	{
		//	変数を代入
		m_meshId = _meshId;				//	モデルId
		m_fileName = _fileName;				//	モデル名
		m_textureDirectoryName = _textureDirectoryName;	//	モデルに使うテクスチャ名

		//	同じ名前で登録済みなら、読み込まない
		//	・同じファイルなら、登録済みのモデルを使い回す(読み込みは最初の1回だけ)
		//	・違うファイルなら、名前が重複しているので、エラーを出す(後から来た方は無視される)
		static std::unordered_map<std::string, std::string> s_registeredFiles;
		if (MeshManager::ContainsMesh(m_meshId))
		{
			const auto registered = s_registeredFiles.find(m_meshId);
			if (registered == s_registeredFiles.end() || registered->second != m_fileName)
			{
				ReportDuplicateRegister("Model3D", m_meshId + " (" + m_fileName + ")");
			}
			return;
		}


		std::unique_ptr<StaticMesh> mesh{};
		mesh = std::make_unique<StaticMesh>();
		mesh->Load(m_fileName, m_textureDirectoryName, _reverseOrientation);

		std::unique_ptr<StaticMeshRenderer> meshrenderer{};
		meshrenderer = std::make_unique<StaticMeshRenderer>();
		meshrenderer->Init(*mesh.get());


		MeshManager::RegisterMesh<StaticMesh>(m_meshId, std::move(mesh));
		MeshManager::RegisterMeshRenderer<StaticMeshRenderer>(m_meshId, std::move(meshrenderer));
		s_registeredFiles[m_meshId] = m_fileName;	//	登録した名前とファイルを覚える(使い回しか、名前の重複かを見分けるため)

	}



	/// <summary>
	///	選択されたモデルをドローする‘
	/// </summary>
	void Model3D::Draw(Matrix4x4 _matrix)
	{
		Renderer::SetWorldMatrix(&_matrix);
		//	ShaderManager::Get<Shader>("Shader3D")->SetGPU();					// シェーダをセット
		MeshManager::getRenderer<StaticMeshRenderer>(m_meshId)->Draw();	// メッシュを描画

	}

	/// <summary>
	/// モデルに使うIdをセットする。
	/// 描画の際に使用
	/// </summary>
	/// <param name="_meshId"></param>
	void Model3D::SetId(std::string _meshId)
	{
		m_meshId = _meshId;
	}

	/// <summary>
	/// モデルのIdを取得
	/// </summary>
	/// <returns>id</returns>
	std::string Model3D::GetId() const
	{
		return m_meshId;
	}

	/// <summary>
	/// モデルに使用するid,ファイル位置を代入
	/// </summary>
	/// <param name="_fileName"></param>
	/// <param name="_textureDirectoryName"></param>
	void Model3D::SetDirectoryFile(std::string _fileName, std::string _textureDirectoryName)
	{
		m_fileName = _fileName;
		m_textureDirectoryName = _textureDirectoryName;

	}

	/// <summary>
	/// 使用しているモデルの中心を取得
	/// </summary>
	/// <returns>モデルの中心点を取得</returns>
	Vector3 Model3D::GetModelCenter() const
	{
		//	モデルを中心にするためにメッシュ情報の最大・最小値を取得
		StaticMesh* smesh = MeshManager::getMesh<StaticMesh>(m_meshId);
		const std::vector<VERTEX_3D>& vertices = smesh->GetVertices();
		Vector3 pos = Vector3(0.0f, 0.0f, 0.0f);
		Vector3 modelScaleMax = Vector3(0.0f, 0.0f, 0.0f);
		Vector3 modelScalemin = Vector3(0.0f, 0.0f, 0.0f);

		//	メッシュの位置を比べ最大・最小値を取得
		for (auto& vertex : vertices)
		{
			Vector3 vertexPos = vertex.Position;
			// 最大値
			if (vertexPos.x > modelScaleMax.x) modelScaleMax.x = vertexPos.x;
			if (vertexPos.y > modelScaleMax.y) modelScaleMax.y = vertexPos.y;
			if (vertexPos.z > modelScaleMax.z) modelScaleMax.z = vertexPos.z;

			// 最小値
			if (vertexPos.x < modelScalemin.x) modelScalemin.x = vertexPos.x;
			if (vertexPos.y < modelScalemin.y) modelScalemin.y = vertexPos.y;
			if (vertexPos.z < modelScalemin.z) modelScalemin.z = vertexPos.z;
		}

		//	メッシュの中心を取得する。これを戻り値とする
		pos = (modelScaleMax + modelScalemin) * 0.5f;
		return pos;

	}

}


