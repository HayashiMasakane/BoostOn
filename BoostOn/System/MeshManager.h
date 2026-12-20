#pragma once
#include <memory>
#include <unordered_map>
#include <string>
#include "Mesh.h"
#include "MeshRenderer.h"
#include "Shader.h"
#include "RegisterError.h"
#include <typeinfo>

// 共通のリソース管理用テンプレートクラス
template <typename ResourceType>
class ResourceManager
{
	static inline std::unordered_map<std::string, std::unique_ptr<ResourceType>> m_container{};

private:
	ResourceManager(const ResourceManager&) = delete;
	ResourceManager& operator= (const ResourceManager&) = delete;

public:
	template<class T>
	static bool Register(const std::string& key, std::unique_ptr<T> data) {
		// 存在してる場合は何もしない
		if (m_container.contains(key)) { System::ReportDuplicateRegister(typeid(ResourceType).name(), key); return false; }

		// 存在していなければムーブして登録 (emplaceを使用すると効率的です)
		m_container.emplace(key, std::move(data));
		return true;
	}

	template<class T = ResourceType>
	static T* Get(const std::string& key) {
		// [重要] operator[] はキーが存在しない場合に空の要素を新規作成してしまうため find を使用する
		auto it = m_container.find(key);
		if (it != m_container.end()) {
			return static_cast<T*>(it->second.get());
		}
		return nullptr; // 見つからない場合は nullptr を返す
	}

	// コンテナに指定されたキーのリソースが存在するかチェックする
	static bool Contains(const std::string& key) {
		return m_container.contains(key);
	}
};

using ShaderManager = ResourceManager<Shader>;

class MeshManager
{
private:
	MeshManager(const MeshManager&) = delete;
	MeshManager operator= (const MeshManager&) = delete;


public:
	// --- Mesh ---
	template<class T>
	static bool RegisterMesh(const std::string& key, std::unique_ptr<T> meshdata) {
		return ResourceManager<Mesh>::Register(key, std::move(meshdata));
	}

	template<class T = Mesh>
	static T* getMesh(const std::string& key) {
		return ResourceManager<Mesh>::Get<T>(key);
	}

	// ▼ 追加: Meshの存在チェック
	static bool ContainsMesh(const std::string& key) {
		return ResourceManager<Mesh>::Contains(key);
	}

	// --- MeshRenderer ---
	template<class T>
	static bool RegisterMeshRenderer(const std::string& key, std::unique_ptr<T> data) {
		return ResourceManager<MeshRenderer>::Register(key, std::move(data));
	}

	template<class T = MeshRenderer>
	static T* getRenderer(const std::string& key) {
		return ResourceManager<MeshRenderer>::Get<T>(key);
	}

	// ▼ 追加: MeshRendererの存在チェック
	static bool ContainsRenderer(const std::string& key) {
		return ResourceManager<MeshRenderer>::Contains(key);
	}
};
