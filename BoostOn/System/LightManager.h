#pragma once

/**
 * @file LightManager.h
 * @brief Lightを継承する全種類のライトをまとめて生成・所有するLightManagerクラスの宣言
 */

#include <string>
#include <unordered_map>
#include <memory>
#include <type_traits>
#include <iostream>
#include "CommonTypes.h"
#include "Light.h"
#include "DirectionalLight.h"

namespace System
{
	namespace Light
	{
		/**
		 * @class LightManager
		 * @brief GameObjectManagerと同じ形で、Lightを継承する全種類のライト（DirectionalLight/SpotLight/PointLight/AreaLightなど）をまとめて管理するクラス
		 *
		 * オブジェクトの生成・所有・削除を担当し、全てのライトの所有権を持つ。
		 * シーン内で同じ名前をつけれないようにしている点もGameObjectManagerに合わせている。
		 */
		class LightManager
		{
		private:
			std::unordered_map<std::string, std::unique_ptr<Light>> m_lightMap;

		public:
			LightManager() = default;
			~LightManager() = default;


			void Init();
			void Uninit();

			//	毎フレーム呼ぶ。保持している全ライトを種類ごとに視点に近い順で選び直し、GPUへ反映する
			void UpdateAll(const Vector3& _viewPos);

			//	ライトを追加する。シーン内で同じ名前をつけれないようにしている
			template<typename _T>
			void AddLight(std::string _lightName);

			//	保持しているライトを_Tでキャストし取得する
			template<typename _T>
			_T* GetLight(std::string _lightName);
		};

		/// <summary>
		/// ライトを追加する
		/// AddLight()で使用した_Tと引数名を、GetLight()でも使う
		/// </summary>
		/// <typeparam name="_T">追加する派生ライト</typeparam>
		/// <param name="_lightName">_Tに付けたい名前</param>
		template<typename _T>
		inline void LightManager::AddLight(std::string _lightName)
		{
			//	DirectionalLightはシーンにつき常に1つだけという想定なので、
			//	既に1つ生成されている場合は警告を出して追加しない
			if constexpr (std::is_same_v<_T, DirectionalLight>)
			{
				if (DirectionalLight::IsUsed())
				{
					std::cout << "警告: DirectionalLightは既に1つ登録されているため追加できません（" << _lightName << "）" << std::endl;
					return;
				}
			}

			//	引数と同じ名前が使われているなら弾く
			if (m_lightMap.contains(_lightName))
			{
				return;
			}

			m_lightMap[_lightName] = std::make_unique<_T>();
		}

		/// <summary>
		/// 保持しているライトを_Tでキャストし取得。
		/// AddLight()で使用した_Tと引数名を使う
		/// </summary>
		/// <typeparam name="_T">取得したい派生ライト</typeparam>
		/// <param name="_lightName">取得したいライト名</param>
		template<typename _T>
		inline _T* LightManager::GetLight(std::string _lightName)
		{
			//	名前が存在しないなら nullptr
			if (!m_lightMap.contains(_lightName))
			{
				return nullptr;
			}

			Light* light = m_lightMap[_lightName].get();

			//	_T* にキャストして返す（失敗したら nullptr）
			return dynamic_cast<_T*>(light);
		}
	}
}