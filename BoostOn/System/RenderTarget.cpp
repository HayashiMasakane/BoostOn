#include"System/RenderTarget.h"
#include"System/Renderer.h"

namespace System
{
	/// <summary>
	/// 指定されたフォーマットとサイズを持つ2DテクスチャのD3D11_TEXTURE2D_DESC構造体を作成します。
	/// </summary>
	/// <param name="format">テクスチャのピクセルフォーマットを示すDXGI_FORMAT。</param>
	/// <param name="width">テクスチャの幅（ピクセル）。</param>
	/// <param name="height">テクスチャの高さ（ピクセル）。</param>
	/// <returns>UsageがD3D11_USAGE_DEFAULT、BindFlagsがD3D11_BIND_SHADER_RESOURCE、MipLevels=1、ArraySize=1、SampleDesc.Count=1に設定された、初期化済みのD3D11_TEXTURE2D_DESCを返します。
	D3D11_TEXTURE2D_DESC RenderTarget::MakeTexDesc(DXGI_FORMAT _format, UINT _width, UINT _height)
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


	/// <summary>
	///	レンダーターゲットに使うキャンパス上の色を初期化する処理
	/// 内部の指定は黒色
	/// </summary>
	void RenderTarget::Clear()
	{
		static float color[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		Clear(color);
	}

	/// <summary>
	/// レンダーターゲットに使うキャンパス上の色を初期化する処理
	/// </summary>
	/// <param name="color">指定したい色</param>
	void RenderTarget::Clear(const float* color)
	{

		Renderer::GetDeviceContext()->ClearRenderTargetView(m_RTV.Get(), color);
	}

	/// <summary>
	/// 指定したフォーマットとサイズでレンダーターゲットを作成する。テクスチャ記述子を生成し、D3D11_BIND_RENDER_TARGET フラグを設定してからリソースを作成する。
	/// </summary>
	/// <param name="format">レンダーターゲットのピクセルフォーマット。DXGI_FORMAT の値。</param>
	/// <param name="width">レンダーターゲットの幅（ピクセル単位）。</param>
	/// <param name="height">レンダーターゲットの高さ（ピクセル単位）。</param>
	/// <returns>HRESULT。成功時は S_OK 等の成功コード、失敗時は対応するエラーコードを返す。</returns>
	HRESULT RenderTarget::Create(DXGI_FORMAT _format, UINT _width, UINT _height)
	{
		D3D11_TEXTURE2D_DESC desc = MakeTexDesc(_format, _width, _height);
		desc.BindFlags |= D3D11_BIND_RENDER_TARGET;
		return CreateResource(desc);
	}

	/// <summary>
	/// バックバッファからテクスチャを取得してレンダーターゲットビューを作成し、テクスチャの幅と高さをメンバに設定する。
	/// </summary>
	/// <returns>HRESULT。バックバッファ取得やレンダーターゲットビュー作成の結果を示す。成功時は成功コード（例: S_OK）、失敗時は対応するエラーコードを返す。</returns>
	HRESULT RenderTarget::CreateFromScreen()
	{
		HRESULT hr;

		// バックバッファのポインタを取得
		ID3D11Texture2D* pBackBuffer = NULL;
		hr = Renderer::GetSwapChain()->GetBuffer(0, __uuidof(ID3D11Texture2D), (LPVOID*)&m_Tex);
		if (FAILED(hr)) { return hr; }

		// バックバッファへのポインタを指定してレンダーターゲットビューを作成
		D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
		rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;
		rtvDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM_SRGB;
		rtvDesc.Texture2D.MipSlice = 0;
		hr = Renderer::GetDevice()->CreateRenderTargetView(m_Tex.Get(), &rtvDesc, &m_RTV);
		if (SUCCEEDED(hr))
		{
			D3D11_TEXTURE2D_DESC desc;
			m_Tex->GetDesc(&desc);
			m_width = desc.Width;
			m_height = desc.Height;
		}
		return hr;
	}

	/// <summary>
	/// レンダーターゲットに使用するレンダーターゲットビューを設定します。
	/// </summary>
	/// <param name="_pRTV">設定する ID3D11RenderTargetView へのポインタ。関数内で参照先は変更されません。nullptr を渡すとレンダーターゲットビューが解除されます。</param>
	void RenderTarget::SetRenderTargetView(ID3D11RenderTargetView* _pRTV)
	{
		m_RTV = _pRTV;
	}

	/// <summary>
	/// レンダーターゲットビューへのポインタを取得します。内部の m_RTV スマートポインタが保持する生ポインタを返します。
	/// </summary>
	/// <returns>ID3D11RenderTargetView*: 内部のスマートポインタ m_RTV が保持する生ポインタ。呼び出し元は所有権を持ちません。</returns>
	ID3D11RenderTargetView* RenderTarget::GetView() const
	{
		return m_RTV.Get();
	}

	/// <summary>
	/// テクスチャリソースを作成し、対応するレンダーターゲットビューを生成してメンバーに格納します。
	/// </summary>
	/// <param name="desc">作成する2Dテクスチャの設定を表す D3D11_TEXTURE2D_DESC の参照。フォーマットや幅・高さなどの情報を含みます。</param>
	/// <param name="pData">リソース初期化用の生データへのポインタ（省略可能）。この実装では使用されず、CreateTextureResource には nullptr が渡されます。</param>
	/// <returns>HRESULT。CreateTextureResource または CreateRenderTargetView の結果を返し、成功なら S_OK 相当、失敗ならエラーコードを返します。</returns>
	HRESULT RenderTarget::CreateResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
	{

		// テクスチャリソース作成
		HRESULT hr = CreateTextureResource(desc, nullptr);
		if (FAILED(hr)) { return hr; }

		// 設定
		D3D11_RENDER_TARGET_VIEW_DESC rtvDesc = {};
		rtvDesc.Format = desc.Format;
		rtvDesc.ViewDimension = D3D11_RTV_DIMENSION_TEXTURE2D;

		// 生成
		return Renderer::GetDevice()->CreateRenderTargetView(m_Tex.Get(), &rtvDesc, &m_RTV);
	}

	/// <summary>
	/// 2D テクスチャとそれに対応するシェーダーリソースビューを作成する。
	/// </summary>
	/// <param name="desc">作成するテクスチャの設定を格納した D3D11_TEXTURE2D_DESC の参照（幅、フォーマットなどを指定）。</param>
	/// <param name="pData">テクスチャの初期データへのポインタ。nullptr の場合は初期データなしで作成される。</param>
	/// <returns>作成結果を示す HRESULT。成功時 (SUCCEEDED) はリソースが m_Tex と m_SRV に格納され、m_width と m_height が更新される。失敗時はエラーコードを返す。</returns>
	HRESULT RenderTarget::CreateTextureResource(D3D11_TEXTURE2D_DESC& desc, const void* pData)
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


	void RenderTarget::SetWidth(UINT _width)
	{
		m_width = _width;
	}

	UINT RenderTarget::GetWidth() const
	{
		return m_width;
	}


	void RenderTarget::SetHeight(UINT _height)
	{
		m_height = _height;
	}

	UINT RenderTarget::GetHeight() const
	{
		return m_height;
	}

	ID3D11ShaderResourceView* RenderTarget::GetSRV() const
	{
		return m_SRV.Get();
	}
}