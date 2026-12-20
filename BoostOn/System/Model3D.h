#pragma once
#include<string>
#include"CommonTypes.h"


namespace System
{

	/// <summary>
	/// モデルを描画するための機能を入れる
	/// </summary>
	class Model3D
	{
	private:
		std::string m_meshId;				//	モデルId
		std::string m_fileName;				//	モデル名
		std::string m_textureDirectoryName;	//	モデルに使うテクスチャ名

	public:
		Model3D() = default;
		~Model3D() = default;

		void Init(std::string _meshId, std::string _fileName, std::string _textureDirectoryName, bool _reverseOrientation = false);
		void Draw(Matrix4x4 _matrix);

		void SetId(std::string _meshId);
		std::string GetId()const;
		void SetDirectoryFile(std::string _fileName, std::string _textureDirectoryName);

		Vector3 GetModelCenter()const;

	};


}
