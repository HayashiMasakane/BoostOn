#include"System/DepthStencil.h"
#include"System/Renderer.h"

namespace System
{
	void DepthStencil::Clear()
	{
		Renderer::GetDeviceContext()->ClearDepthStencilView(m_DSV.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
	}

	/// <summary>
	/// 幅・高さとステンシルの有無に応じた深度ステンシル用テクスチャリソースを作成します。適切な typeless フォーマットを設定し、深度ステンシルバインドフラグを付与して CreateResource を呼び出します。
	/// </summary>
	/// <param name="width">作成するテクスチャの幅（ピクセル）。</param>
	/// <param name="height">作成するテクスチャの高さ（ピクセル）。</param>
	/// <param name="useStencil">ステンシルバッファを含めるかを指定します。true の場合は R32G8X24_TYPELESS（深度 + ステンシル）、false の場合は R32_TYPELESS（深度のみ）を使用します。</param>
	/// <returns>CreateResource の結果を表す HRESULT。成功時は S_OK 等の成功コード、失敗時はエラーの HRESULT を返します。</returns>
	HRESULT DepthStencil::Create(UINT width, UINT height, bool useStencil)
	{
		// https://docs.microsoft.com/ja-jp/windows/win32/direct3d11/d3d10-graphics-programming-guide-depth-stencil#compositing
		D3D11_TEXTURE2D_DESC desc = MakeTexDesc(useStencil ? DXGI_FORMAT_R32G8X24_TYPELESS : DXGI_FORMAT_R32_TYPELESS, width, height);
		desc.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
		return CreateResource(desc);
	}



	/// <summary>
	/// DepthStencil オブジェクトに使用する深度ステンシルビューを設定します。
	/// </summary>
	/// <param name="_pDSV">設定する ID3D11DepthStencilView へのポインタ。nullptr を渡すと現在のビューを解除します。</param>
	void DepthStencil::SetDepthStencilView(ID3D11DepthStencilView* _pDSV)
	{
		m_DSV = _pDSV;
	}

	/// <summary>
	/// DepthStencil オブジェクトが保持する深度ステンシルビューへの生ポインタを返します。
	/// </summary>
	/// <returns>保持している ID3D11DepthStencilView への生ポインタ。所有権は移動せず、nullptr を返すことがあり、参照カウントは増加しません（内部の ComPtr::Get と同等の動作）。</returns>
	ID3D11DepthStencilView* DepthStencil::GetDepthStencilView() const
	{
		return m_DSV.Get();
	}



	void DepthStencil::SetWidth(UINT _width)
	{
		m_width = _width;
	}

	UINT DepthStencil::GetWidth() const
	{
		return m_width;
	}


	void DepthStencil::SetHeight(UINT _height)
	{
		m_height = _height;
	}

	UINT DepthStencil::GetHeight() const
	{
		return m_height;
	}


	HRESULT DepthStencil::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
	{
		// ステンシル使用判定
		bool useStencil = (desc.Format == DXGI_FORMAT_R32G8X24_TYPELESS);

		// リソース生成
		desc.BindFlags |= D3D11_BIND_DEPTH_STENCIL;
		HRESULT hr = CreateTextureResource(desc, nullptr);
		
		if (FAILED(hr)) { return hr; }

		// 設定
		D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc = {};
		dsvDesc.Format = useStencil ? DXGI_FORMAT_D32_FLOAT_S8X24_UINT : DXGI_FORMAT_D32_FLOAT;
		dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

		// 生成
		return Renderer::GetDevice()->CreateDepthStencilView(m_Tex.Get(), &dsvDesc, &m_DSV);
	}


	HRESULT DepthStencil::CreateTextureResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
	{
		HRESULT hr = E_FAIL;

		// テクスチャ作成
		D3D11_SUBRESOURCE_DATA data = {};
		data.pSysMem = pData;
		data.SysMemPitch = desc.Width * 4;
		hr = Renderer::GetDevice()->CreateTexture2D(&desc, pData ? &data : nullptr, &m_Tex);
		if (FAILED(hr)) { return hr; }

		// 設定
		D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc = {};
		switch (desc.Format)
		{
		default:						srvDesc.Format = desc.Format;			break;
		case DXGI_FORMAT_R32_TYPELESS: 	srvDesc.Format = DXGI_FORMAT_R32_FLOAT;	break;
		case DXGI_FORMAT_R32G8X24_TYPELESS: 	srvDesc.Format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;	break;
		}
		srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
		srvDesc.Texture2D.MipLevels = 1;
		// 生成
		hr = Renderer::GetDevice()->CreateShaderResourceView(m_Tex.Get(), &srvDesc, &m_SRV);
		if (SUCCEEDED(hr))
		{
			m_width = desc.Width;
			m_height = desc.Height;
		}
		return hr;
	}

	D3D11_TEXTURE2D_DESC DepthStencil::MakeTexDesc(DXGI_FORMAT _format, UINT _width, UINT _height)
	{

		D3D11_TEXTURE2D_DESC desc = {};
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.Format = _format;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
		desc.Width = _width;
		desc.Height = _height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.SampleDesc.Count = 1;
		return desc;
	}
}