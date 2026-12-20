#pragma once

#include <d3d11.h>
#include <wrl/client.h>

using Microsoft::WRL::ComPtr;



namespace System
{
	/// <summary>
	/// 深度テクスチャ
	/// </summary>
	class DepthStencil
	{


	protected:
		virtual HRESULT CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData = nullptr);

	private:
		ComPtr<ID3D11DepthStencilView> m_DSV;
		ComPtr<ID3D11ShaderResourceView> m_SRV;
		ComPtr<ID3D11Texture2D> m_Tex;
		UINT m_width;	///< 横幅
		UINT m_height;	///< 縦幅


	private:
		HRESULT CreateTextureResource(D3D11_TEXTURE2D_DESC& desc, const void* pData);
		D3D11_TEXTURE2D_DESC MakeTexDesc(DXGI_FORMAT format, UINT width, UINT height);


	public:
		DepthStencil() = default;
		~DepthStencil() = default;
		void Clear();
		HRESULT Create(UINT width, UINT height, bool useStencil);

		void SetDepthStencilView(ID3D11DepthStencilView* _pDSV);
		ID3D11DepthStencilView* GetDepthStencilView() const;
		ID3D11ShaderResourceView* GetSRV() const { return m_SRV.Get(); }


		void SetWidth(UINT _width);
		UINT GetWidth() const;
		void SetHeight(UINT _height);
		UINT GetHeight() const;

	};



}
