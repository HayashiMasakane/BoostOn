#include "System/GameObjectManager.h"
#include<iostream>
#include<windows.h>
#include"GameObject/Wall.h"
#include "GameObject/OneWayWall.h"
#include"GameObject/Slope.h"
#include"GameObject/StreetLight.h"
#include"GameObject/Tunnel.h"
#include"GameObject/SpeedArea.h"
#include"GameObject/MidPoint.h"
#include"GameObject/Gool.h"
#include"GameObject/Ground.h"
#include"GameObject/CameraPoint.h"
#include"GameObject/CameraPointGroup.h"
#include"GameObject/MonitorObject.h"
namespace System::GameObject
{
	/// <summary>
	/// 削除できていないゲームオブジェクトを削除
	/// </summary>
	GameObjectManager::~GameObjectManager()
	{
		std::cout << "削除できていないオブジェクト数を確認：" << m_gameObjectMap.size() << std::endl;

		std::cout << "オブジェクトを削除" << std::endl;
		for (auto& gameObject : m_gameObjectMap)
		{
			std::cout << gameObject.first << std::endl;
			gameObject.second->Uninit();
		}
		m_gameObjectMap.clear();

	}

	void GameObjectManager::Init()
	{

	}
	void GameObjectManager::Uninit()
	{
		std::cout << "各オブジェクトの終了処理開始" << std::endl;
		for (auto& gameObject : m_gameObjectMap)
		{
			std::cout << gameObject.first << std::endl;
			gameObject.second->Uninit();
		}
		m_gameObjectMap.clear();
		std::cout << "各オブジェクトの終了処理完了" << std::endl;

	}
	void GameObjectManager::Update(const std::uint64_t _deltaTime)
	{
		for (auto& gameObject : m_gameObjectMap)
		{
			gameObject.second->Update(_deltaTime);
		}
	}
	void GameObjectManager::Draw()
	{
		//	半透明のものは、後ろのものが透けて見えるように後で描く
		for (const bool isTransparentPass : { false, true })
		{
			for (auto& gameObject : m_gameObjectMap)
			{
				if (gameObject.second->IsTransparent() == isTransparentPass)
				{
					gameObject.second->Draw();
				}
			}
		}
	}

	void GameObjectManager::DrawShadowCasters()
	{
		for (auto& gameObject : m_gameObjectMap)
		{
			if (gameObject.second->CastsShadow())
			{
				gameObject.second->Draw();
			}
		}
	}

	void GameObjectManager::DebugDraw()
	{
		if (!m_isDebugDraw)
		{
			return;
		}

		for (auto& gameObject : m_gameObjectMap)
		{
			gameObject.second->DebugDraw();
		}
	}

	/// <summary>
	/// 今保持している全オブジェクトの名前を取得する
	/// </summary>
	/// <returns>登録されている名前の一覧</returns>
	std::vector<std::string> GameObjectManager::GetAllNames()
	{
		std::vector<std::string> names;

		for (auto& gameObject : m_gameObjectMap)
		{
			names.push_back(gameObject.first);
		}

		return names;
	}

	/// <summary>
	/// 手動で登録する名前が自動生成用の予約接頭辞で始まっていないか調べる
	/// </summary>
	/// <param name="_name">調べる名前</param>
	/// <returns>予約接頭辞で始まっていたらtrue(警告を出す)</returns>
	bool GameObjectManager::RejectAutoName(const std::string& _name)
	{
		if (!IsAutoName(_name))
		{
			return false;
		}

		std::string message = "[GameObjectManager] Reserved name skipped: '" + _name
			+ "' (names starting with '" + AutoPrefix + "' are for auto-generated objects)\n";
		OutputDebugStringA(message.c_str());
		std::cerr << message;
		return true;
	}

	/// <summary>
	/// 同じ名前の追加を弾いたことを警告する。既存の種類と、追加しようとした種類を並べて出す
	/// </summary>
	void GameObjectManager::ReportDuplicateName(const std::string& _name, const char* _newTypeName) const
	{
		std::string existingType = "?";
		auto it = m_gameObjectMap.find(_name);
		if (it != m_gameObjectMap.end())
		{
			existingType = it->second->GetTypeName();
		}

		std::string message = "[GameObjectManager] Duplicate name rejected: '" + _name
			+ "' (existing: " + existingType + ", new: " + _newTypeName + ")\n";
		OutputDebugStringA(message.c_str());
		std::cerr << message;
	}

	/// <summary>
	/// 型を問わず、名前だけでGameObject*(基底クラス)を取得する
	/// </summary>
	/// <param name="_gameObjectName">取得したいオブジェクト名</param>
	/// <returns>見つからなければnullptr</returns>
	GameObject* GameObjectManager::GetGameObjectBase(std::string _gameObjectName)
	{
		if (!m_gameObjectMap.contains(_gameObjectName))
		{
			return nullptr;
		}

		return m_gameObjectMap[_gameObjectName].get();
	}

	/// <summary>
	/// 指定したオブジェクトが何という名前で登録されているかを調べる
	/// </summary>
	/// <param name="_pObject">名前を調べたいオブジェクト</param>
	/// <returns>見つからなければ空文字</returns>
	std::string GameObjectManager::GetNameOf(const GameObject* _pObject) const
	{
		for (auto& gameObject : m_gameObjectMap)
		{
			if (gameObject.second.get() == _pObject)
			{
				return gameObject.first;
			}
		}

		return "";
	}

	/// <summary>
	/// 指定した名前のオブジェクトを終了処理してから削除する(存在しなければ何もしない)
	/// </summary>
	/// <param name="_gameObjectName">削除したいオブジェクト名</param>
	void GameObjectManager::RemoveGameObject(const std::string& _gameObjectName)
	{
		//	もし引数のオブジェクトがないならはじく
		auto it = m_gameObjectMap.find(_gameObjectName);
		if (it == m_gameObjectMap.end())
		{
			return;
		}

		//	オブジェクトの削除処理
		it->second->Uninit();
		m_gameObjectMap.erase(it);
	}

	/// <summary>
	/// パターンに入れられる種類の名前か(AddGameObjectByTypeName で生成できる種類)
	/// </summary>
	bool GameObjectManager::IsPatternTypeName(const std::string& _typeName)
	{
		static const char* const NAMES[] = { "Wall", "Slope", "StreetLight", "Tunnel", "SpeedArea", "MidPoint", "Gool", "Ground", "CameraPoint", "CameraPointGroup", "OneWayWall", "MonitorObject" };
		for (const char* name : NAMES)
		{
			if (_typeName == name)
			{
				return true;
			}
		}
		return false;
	}

	/// <summary>
	/// 種類名(GameObject::GetTypeName()と同じ名前)から、オブジェクトを生成して追加する
	/// </summary>
	/// <returns>生成したオブジェクト。未対応の種類、または同じ名前が既にあれば nullptr</returns>
	GameObject* GameObjectManager::AddGameObjectByTypeName(const std::string& _typeName, const std::string& _gameObjectName)
	{
		if (_typeName == "Wall") { return AddGameObject<GameObjects::Wall>(_gameObjectName); }
		if (_typeName == "OneWayWall") { return AddGameObject<GameObjects::OneWayWall>(_gameObjectName); }
		if (_typeName == "Slope") { return AddGameObject<GameObjects::Slope>(_gameObjectName); }
		if (_typeName == "StreetLight") { return AddGameObject<GameObjects::StreetLight>(_gameObjectName); }
		if (_typeName == "Tunnel") { return AddGameObject<GameObjects::Tunnel>(_gameObjectName); }
		if (_typeName == "SpeedArea") { return AddGameObject<GameObjects::SpeedArea>(_gameObjectName); }
		if (_typeName == "MidPoint") { return AddGameObject<GameObjects::MidPoint>(_gameObjectName); }
		if (_typeName == "Gool") { return AddGameObject<GameObjects::Gool>(_gameObjectName); }
		if (_typeName == "Ground")
		{
			//	種類名から作る地面はパターンのオブジェクトなので、削除できるようにする(シーンが持つ地面は削除できないまま)
			GameObjects::Ground* pGround = AddGameObject<GameObjects::Ground>(_gameObjectName);
			if (pGround != nullptr)
			{
				pGround->SetDeletable(true);
			}
			return pGround;
		}
		if (_typeName == "CameraPoint") { return AddGameObject<GameObjects::CameraPoint>(_gameObjectName); }
		if (_typeName == "MonitorObject") { return AddGameObject<GameObjects::MonitorObject>(_gameObjectName); }
		if (_typeName == "CameraPointGroup") { return AddGameObject<GameObjects::CameraPointGroup>(_gameObjectName); }
		return nullptr;
	}
}

