#pragma once
#include<string>
#include<unordered_map>
#include<memory>
#include<vector>
#include<typeinfo>

namespace System
{
	namespace GameObject
	{
		class GameObject;

		/// <summary>
		/// ゲームオブジェクトマネージャー
		/// オブジェクトの生成管理削除を担当
		/// 全てのオブジェクトの所有権を持つ
		/// </summary>
		class GameObjectManager
		{
		private:
			std::unordered_map<std::string, std::unique_ptr<GameObject>> m_gameObjectMap;
			bool m_isDebugDraw = true;	//	デバッグ用の見た目(OnDebugDraw)を描画するか

		public:
			//	自動生成(MapGeneratorなど)のオブジェクト名の先頭に付ける予約接頭辞
			//	手動で登録する名前(CSVの行・パターン・プレビューで作る物)には使わない。
			//	これで手動の名前と自動生成の名前がぶつからず、保存対象から外す判定にも使える
			static constexpr const char* AutoPrefix = "Auto_";

			//	自動生成された名前かどうか。以前の接頭辞"Gen_"も、古いCSVに残っている分を弾くため自動生成として扱う
			static bool IsAutoName(const std::string& _name)
			{
				return _name.starts_with(AutoPrefix) || _name.starts_with("Gen_");
			}

			//	手動で登録する名前(CSVの行など)が予約接頭辞で始まっていたら、警告を出してtrueを返す(呼ぶ側はその行を飛ばす)
			static bool RejectAutoName(const std::string& _name);

			GameObjectManager() = default;
			~GameObjectManager();

			void Init();
			void Uninit();
			void Update(const std::uint64_t _deltaTime);
			void Draw();
			//	影を落とすオブジェクト(CastsShadowがtrue)だけを描画する(シャドウマップの記録用)
			void DrawShadowCasters();
			//	全オブジェクトのデバッグ用の見た目を描画する(SetDebugDrawがfalseなら何もしない)
			void DebugDraw();
			void SetDebugDraw(bool _enabled) { m_isDebugDraw = _enabled; }
			bool IsDebugDraw() const { return m_isDebugDraw; }

			//	追加できたらそのポインタを返す。同じ名前が既にあれば追加せず、警告を出してnullptrを返す
			//	(戻り値を使えば、取得し直さずにそのまま設定でき、nullptrの確認で重複に気づける)
			template<typename T>
			T* AddGameObject(std::string _gameObjectName);

			template<typename T>
			T* GetGameObject(std::string _gameObjectName);

			//	今保持しているオブジェクトの中から、指定した型のものだけを毎回スキャンして集める(キャッシュしない。呼ぶ側でメンバーに保持しないこと)
			template<typename T>
			std::vector<T*> GetAllOfType();

			//	今保持している全オブジェクトの名前を取得する(デバッグUIの選択リストなどに使う)
			std::vector<std::string> GetAllNames();

			//	型を問わず、名前だけでGameObject*(基底クラス)を取得する
			//	SRTの読み書きなど、基底クラスの機能だけで十分な場合に使う
			GameObject* GetGameObjectBase(std::string _gameObjectName);

			//	指定したオブジェクトが何という名前で登録されているかを調べる(見つからなければ空文字)
			std::string GetNameOf(const GameObject* _pObject) const;

			//	指定した名前のオブジェクトを終了処理してから削除する(存在しなければ何もしない)
			void RemoveGameObject(const std::string& _gameObjectName);

			//	パターンに入れられる種類の名前か(AddGameObjectByTypeName で生成できる種類)
			static bool IsPatternTypeName(const std::string& _typeName);

			//	種類名(GameObject::GetTypeName()と同じ名前)からオブジェクトを生成して追加する。パターンの読み込みなど、種類が名前で決まるときに使う
			//	未対応の種類、または同じ名前が既にあれば nullptr
			GameObject* AddGameObjectByTypeName(const std::string& _typeName, const std::string& _gameObjectName);

		private:
			//	同じ名前の追加を弾いたことを、出力ウィンドウとコンソールに警告する(既存の種類と追加しようとした種類も出す)
			void ReportDuplicateName(const std::string& _name, const char* _newTypeName) const;
		};

	}
}

#include"System/GameObject.h"
namespace System
{
	namespace GameObject
	{
		/// <summary>
		/// ゲームオブジェクトを追加し、初期化をする
		/// シーン内で同じ名前をつけれないようにしている
		/// </summary>
		/// <typeparam name="T">派生ゲームオブジェクト</typeparam>
		/// <param name="_gameObjectName">Tに付けたい名前</param>
		template<typename T>
		inline T* GameObjectManager::AddGameObject(std::string _gameObjectName)
		{
			//	引数と同じ名前が使われているなら、黙らずに警告を出して弾く(戻り値はnullptr)
			if(m_gameObjectMap.contains(_gameObjectName))
			{
				ReportDuplicateName(_gameObjectName, typeid(T).name());
				return nullptr;
			}

			//	生成し初期化
			T* pObject = new T();
			m_gameObjectMap[_gameObjectName] = std::unique_ptr<GameObject>(pObject);
			pObject->Init();
			return pObject;
		}

		/// <summary>
		///	保持しているゲームオブジェクトをTでキャストし取得。
		/// AddGameObject()で使用したのTと引数名を使う
		/// </summary>
		/// <typeparam name="T">取得したい派生ゲームオブジェクト</typeparam>
		/// <param name="_gameObjectName">取得したいオブジェクト名</param>
		/// <returns></returns>
		template<typename T>
		inline T* GameObjectManager::GetGameObject(std::string _gameObjectName)
		{
			// 名前が存在しないなら nullptr
			if (!m_gameObjectMap.contains(_gameObjectName))
			{
				return nullptr;
			}

			// GameObject* を取得
			GameObject* pGameObject = m_gameObjectMap[_gameObjectName].get();

			// T* にキャストして返す（失敗したら nullptr）
			return dynamic_cast<T*>(pGameObject);
		}

		/// <summary>
		/// 今保持しているオブジェクトの中から、指定した型のものだけを毎回スキャンして集める
		/// </summary>
		/// <typeparam name="T">集めたい派生ゲームオブジェクト</typeparam>
		/// <returns>該当するオブジェクトのポインタ一覧(キャッシュしないので、呼ぶ側で保持し続けないこと)</returns>
		template<typename T>
		inline std::vector<T*> GameObjectManager::GetAllOfType()
		{
			std::vector<T*> result;

			for (auto& pair : m_gameObjectMap)
			{
				T* pObject = dynamic_cast<T*>(pair.second.get());
				if (pObject)
				{
					result.push_back(pObject);
				}
			}

			return result;
		}

	}
}
