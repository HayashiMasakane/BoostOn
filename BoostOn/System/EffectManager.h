#pragma once

/**
 * @file EffectManager.h
 * @brief Effectを継承した各種エフェクトをまとめて生成・所有するEffectManagerクラスの宣言
 */

#include <string>
#include <unordered_map>
#include <vector>
#include <memory>
#include <d3d11.h>
#include <wrl/client.h>
#include "System/Effect.h"

namespace System
{
	namespace Effect
	{
		/**
		 * @class EffectManager
		 * @brief LightManagerと同じ形で、Effectを継承した全種類のエフェクトをまとめて管理するクラス
		 *
		 * エフェクトの生成・所有・削除を担当し、全エフェクトの所有権を持つ。
		 * 描画はまとめて、加算合成・深度書き込みなしの状態で行う(不透明物を描き終えた後に呼ぶこと)。
		 */
		class EffectManager
		{
		private:
			std::unordered_map<std::string, std::unique_ptr<Effect>> m_effectMap;
			Microsoft::WRL::ComPtr<ID3D11DepthStencilState> m_depthStateReadOnly;

		private:
			//	_blendTypeのエフェクトだけを、_blendStateの合成方法で描く
			void DrawPass(const Camera& _camera, Effect::BlendType _blendType, int _blendState);

		public:
			EffectManager() = default;
			~EffectManager() = default;

			void Init();
			void Uninit();

			//	毎フレーム呼ぶ。有効な全エフェクトを更新する
			void UpdateAll(float _deltaSeconds);

			//	有効な全エフェクトを描画する。アルファブレンドのエフェクトを先に、加算合成のエフェクトを後に描く
			void DrawAll(const Camera& _camera);

			//	保持している全エフェクトの名前を、名前順で返す
			std::vector<std::string> GetAllNames() const;

			//	エフェクトを追加する。同じ名前が既にあれば何もしない
			template<typename _T>
			_T* AddEffect(const std::string& _effectName);

			//	保持しているエフェクトを_Tでキャストして取得する
			template<typename _T>
			_T* GetEffect(const std::string& _effectName);
		};

		/// <summary>
		/// エフェクトを追加する
		/// GetEffect()と同じ_Tを使う
		/// </summary>
		/// <typeparam name="_T">追加する派生エフェクト</typeparam>
		/// <param name="_effectName">_Tに付ける名前</param>
		/// <returns>追加したエフェクト。既に同じ名前がある場合は、既存のものを_Tで取得して返す</returns>
		template<typename _T>
		inline _T* EffectManager::AddEffect(const std::string& _effectName)
		{
			if (m_effectMap.contains(_effectName))
			{
				return GetEffect<_T>(_effectName);
			}

			m_effectMap[_effectName] = std::make_unique<_T>();

			return GetEffect<_T>(_effectName);
		}

		/// <summary>
		/// 保持しているエフェクトを_Tでキャストして取得する
		/// AddEffect()で使用した_Tと同じものを使う
		/// </summary>
		/// <typeparam name="_T">取得したい派生エフェクト</typeparam>
		/// <param name="_effectName">取得したいエフェクト名</param>
		/// <returns>見つからない、または_Tでキャストできない場合はnullptr</returns>
		template<typename _T>
		inline _T* EffectManager::GetEffect(const std::string& _effectName)
		{
			if (!m_effectMap.contains(_effectName))
			{
				return nullptr;
			}

			return dynamic_cast<_T*>(m_effectMap[_effectName].get());
		}
	}
}
