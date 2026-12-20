#include"System/OffscreenSystem.h"
#include"System/Renderer.h"
#include<iostream>

namespace System
{
	//	全インスタンスで共通(撮影中に、別の撮影を重ねて始めないため)
	bool OffscreenSystem::s_isCapturing = false;

	/// <summary>
	/// 指定した大きさの描画先と深度を作る
	/// </summary>
	bool OffscreenSystem::Init(UINT _width, UINT _height)
	{
		m_isReady = SUCCEEDED(m_renderTarget.Create(DXGI_FORMAT_R8G8B8A8_UNORM, _width, _height))
			&& SUCCEEDED(m_depthStencil.Create(_width, _height, true));

		if (!m_isReady)
		{
			std::cerr << "オフスクリーンの描画先の作成に失敗しました" << std::endl;
		}
		return m_isReady;
	}

	/// <summary>
	/// 作った描画先と深度を手放して、作る前の状態に戻す
	/// </summary>
	void OffscreenSystem::Uninit()
	{
		m_renderTarget = RenderTarget();
		m_depthStencil = DepthStencil();
		m_savedRTV.Reset();
		m_savedDSV.Reset();
		m_isReady = false;
		m_isDrawing = false;
	}

	/// <summary>
	/// 今の描画先を覚えてから、オフスクリーンに切り替えてクリアする
	/// </summary>
	bool OffscreenSystem::Begin(const float* _clearColor)
	{
		if (!m_isReady || s_isCapturing)
		{
			return false;
		}

		ID3D11DeviceContext* context = Renderer::GetDeviceContext();

		//	今の描画先とビューポートを覚える(End()で戻すため)
		context->OMGetRenderTargets(1, m_savedRTV.ReleaseAndGetAddressOf(), m_savedDSV.ReleaseAndGetAddressOf());
		UINT viewportCount = 1;
		context->RSGetViewports(&viewportCount, &m_savedViewport);

		//	前のフレームで貼ったテクスチャが残っていると、描画先にできないので外す
		ID3D11ShaderResourceView* nullSrv = nullptr;
		context->PSSetShaderResources(0, 1, &nullSrv);

		//	描画先を、自分のテクスチャと深度に切り替える
		ID3D11RenderTargetView* rtv = m_renderTarget.GetView();
		context->OMSetRenderTargets(1, &rtv, m_depthStencil.GetDepthStencilView());

		//	描く範囲を、テクスチャの大きさに合わせる
		D3D11_VIEWPORT viewport{};
		viewport.Width = static_cast<float>(m_renderTarget.GetWidth());
		viewport.Height = static_cast<float>(m_renderTarget.GetHeight());
		viewport.MaxDepth = 1.0f;
		context->RSSetViewports(1, &viewport);

		//	前のフレームの絵と深度を消す
		m_renderTarget.Clear(_clearColor);
		m_depthStencil.Clear();

		m_isDrawing = true;
		s_isCapturing = true;
		return true;
	}

	/// <summary>
	/// 描画先とビューポートを、Begin()の前に戻す
	/// </summary>
	void OffscreenSystem::End()
	{
		if (!m_isDrawing)
		{
			return;
		}

		ID3D11DeviceContext* context = Renderer::GetDeviceContext();
		context->OMSetRenderTargets(1, m_savedRTV.GetAddressOf(), m_savedDSV.Get());
		context->RSSetViewports(1, &m_savedViewport);

		//	バックバッファへの参照を持ち続けると、画面サイズの変更に失敗するので手放す
		m_savedRTV.Reset();
		m_savedDSV.Reset();
		m_isDrawing = false;
		s_isCapturing = false;
	}
}
