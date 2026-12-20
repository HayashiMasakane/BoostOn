#pragma once
#include <cstdint>
#include <string>
#include <unordered_map>
#include <memory>

namespace System
{
	namespace UI
	{
		class UI;

		/// <summary>
		/// UIマネージャー
		/// UIの生成・管理・削除を担当
		/// 全てのUIの所有権を持つ
		/// </summary>
		class UIManager
		{
		private:
			std::unordered_map<std::string, std::unique_ptr<UI>> m_uiMap;

			//	シングルトン。ゲームオブジェクトなど、どこからでも使えるようにするため(Sceneが渡さなくてよい)
			UIManager() = default;
			UIManager(const UIManager&) = delete;
			UIManager& operator=(const UIManager&) = delete;

		public:
			static UIManager& GetInstance();
			~UIManager();

			//	Init / Uninit は、Scene が呼ぶ(シーンが変わるたびに、前のシーンのUIを残さないため。Uninit は持っているUIを全て終了して空にする)
			void Init();
			void Uninit();
			void Update(const std::uint64_t _deltaTime);
			//	深度をオフ・アルファブレンド・2D用の射影に切り替えて全UIを描画し、終わったら3D用の状態に戻す
			void Draw();

			template<typename T>
			void AddUI(std::string _uiName);

			template<typename T>
			T* GetUI(std::string _uiName);

			//	いま持っているUIの数
			size_t GetCount() const { return m_uiMap.size(); }

			//	指定した名前のUIを終了処理してから削除する(存在しなければ何もしない)
			void RemoveUI(const std::string& _uiName);
		};
	}
}

#include "UI.h"
namespace System
{
	namespace UI
	{
		/// <summary>
		/// UIを追加し、初期化をする
		/// シーン内で同じ名前をつけれないようにしている
		/// </summary>
		/// <typeparam name="T">派生UI</typeparam>
		/// <param name="_uiName">Tに付けたい名前</param>
		template<typename T>
		inline void UIManager::AddUI(std::string _uiName)
		{
			//	引数と同じ名前が使われているなら弾く
			if (m_uiMap.contains(_uiName))
			{
				return;
			}

			//	生成し初期化
			m_uiMap[_uiName] = std::make_unique<T>();
			m_uiMap[_uiName]->Init();
		}

		/// <summary>
		/// 保持しているUIをTでキャストし取得。
		/// AddUI()で使用したTと引数名を使う
		/// </summary>
		/// <typeparam name="T">取得したい派生UI</typeparam>
		/// <param name="_uiName">取得したいUI名</param>
		/// <returns>見つからない、またはTでキャストできない場合はnullptr</returns>
		template<typename T>
		inline T* UIManager::GetUI(std::string _uiName)
		{
			//	名前が存在しないならnullptr
			if (!m_uiMap.contains(_uiName))
			{
				return nullptr;
			}

			//	UI*を取得し、T*にキャストして返す(失敗したらnullptr)
			UI* pUI = m_uiMap[_uiName].get();
			return dynamic_cast<T*>(pUI);
		}
	}
}
