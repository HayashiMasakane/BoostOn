#include "System/EffectManager.h"
#include "System/Renderer.h"
#include <algorithm>

namespace System
{
	namespace Effect
	{
		/// <summary>
		/// 初期化。エフェクト描画用の「深度テストのみ行い、深度は書き込まない」ステートを作る
		/// </summary>
		void EffectManager::Init()
		{
			D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
			depthStencilDesc.DepthEnable = TRUE;
			depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
			depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
			depthStencilDesc.StencilEnable = FALSE;

			Renderer::GetDevice()->CreateDepthStencilState(&depthStencilDesc, m_depthStateReadOnly.GetAddressOf());
		}

		/// <summary>
		/// 保持している全エフェクトを解放する
		/// </summary>
		void EffectManager::Uninit()
		{
			m_effectMap.clear();
			m_depthStateReadOnly.Reset();
		}

		/// <summary>
		/// 保持している全エフェクトの名前を、名前順で返す(確認用の一覧が、毎回同じ並びになるように)
		/// </summary>
		std::vector<std::string> EffectManager::GetAllNames() const
		{
			std::vector<std::string> names;
			names.reserve(m_effectMap.size());
			for (const auto& pair : m_effectMap)
			{
				names.push_back(pair.first);
			}

			std::sort(names.begin(), names.end());
			return names;
		}

		/// <summary>
		/// 有効な全エフェクトを更新する
		/// </summary>
		/// <param name="_deltaSeconds">前フレームからの経過秒数</param>
		void EffectManager::UpdateAll(float _deltaSeconds)
		{
			for (auto& pair : m_effectMap)
			{
				if (pair.second->GetEnable())
				{
					pair.second->Update(_deltaSeconds);
				}
			}
		}

		/// <summary>
		/// 有効な全エフェクトを描画する
		/// 深度テストのみ(書き込みなし)で、アルファブレンドのエフェクト、加算合成のエフェクトの順に描き、描画後は通常の状態に戻す
		/// </summary>
		/// <param name="_camera">ビルボードの向きを求めるためのカメラ</param>
		void EffectManager::DrawAll(const Camera& _camera)
		{
			if (m_effectMap.empty())
			{
				return;
			}

			Renderer::GetDeviceContext()->OMSetDepthStencilState(m_depthStateReadOnly.Get(), 0);
			Renderer::DisableCulling(false);	//	板ポリの裏表どちらにもテクスチャが見えるよう、カリングを無効化する

			DrawPass(_camera, Effect::BlendType::Alpha, BS_ALPHABLEND);
			DrawPass(_camera, Effect::BlendType::Additive, BS_ADDITIVE);

			Renderer::DisableCulling(true);	//	他の描画に影響しないよう、カリングを元に戻す
			Renderer::SetDepthEnable(true);
			Renderer::SetBlendState(BS_ALPHABLEND);
		}

		/// <summary>
		/// _blendTypeのエフェクトだけを、_blendStateの合成方法で描く
		/// </summary>
		/// <param name="_camera">ビルボードの向きを求めるためのカメラ</param>
		/// <param name="_blendType">描く対象の合成方法</param>
		/// <param name="_blendState">Rendererに設定する合成方法(EBlendState)</param>
		void EffectManager::DrawPass(const Camera& _camera, Effect::BlendType _blendType, int _blendState)
		{
			Renderer::SetBlendState(_blendState);

			for (auto& pair : m_effectMap)
			{
				if (pair.second->GetEnable() && pair.second->GetBlendType() == _blendType)
				{
					pair.second->Draw(_camera);
				}
			}
		}
	}
}
