#pragma once

#include <d3d11.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;


//	todo:複数個所DepthStencilクラスと同じ関数があるので基底クラスを作成するのはアリヨリノアリ

namespace System
{


	class RenderTarget
	{
	private:
		ComPtr<ID3D11ShaderResourceView> m_SRV;	//	シェーダーリソースビュー
		ComPtr<ID3D11RenderTargetView> m_RTV;	//	レンダーターゲットビュー
		ComPtr<ID3D11Texture2D> m_Tex;			//	テクスチャ


		UINT m_width{};									// 幅
		UINT m_height{};								// 高さ
		int m_bpp{};									// BPP


	private:
		D3D11_TEXTURE2D_DESC MakeTexDesc(DXGI_FORMAT _format, UINT _width, UINT _height);
		HRESULT CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData = nullptr);
		HRESULT CreateTextureResource(D3D11_TEXTURE2D_DESC& desc, const void* pData);


	public:
		RenderTarget() = default;
		~RenderTarget() = default;
		void Clear();
		void Clear(const float* color);
		HRESULT Create(DXGI_FORMAT _format, UINT _width, UINT _height);
		HRESULT CreateFromScreen();

		void SetRenderTargetView(ID3D11RenderTargetView* _pRTV);
		ID3D11RenderTargetView* GetView() const;


		void SetWidth(UINT _width);
		UINT GetWidth() const;
		void SetHeight(UINT _height) ;
		UINT GetHeight() const;


		ID3D11ShaderResourceView* GetSRV()const;
	};






}
