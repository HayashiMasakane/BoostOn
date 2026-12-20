/**
 * @file Renderer.cpp
 * @brief DirectX を用いたレンダリング処理を実装する Renderer クラスの定義（実装部）。
 *
 * このファイルでは、Direct3D デバイス、スワップチェーン、レンダーターゲット、定数バッファなどの
 * 初期化と解放、描画の開始・終了処理、各種レンダリング状態（深度、ブレンド、マトリックスなど）の設定を行います。
 */

#include <stdexcept>
#include <d3d11_4.h>
#include "System/Renderer.h"
#include "Application.h"
#include "PostProcess.h"

 //------------------------------------------------------------------------------
 // スタティックメンバ変数の初期化
 //------------------------------------------------------------------------------

D3D_FEATURE_LEVEL       Renderer::m_FeatureLevel = D3D_FEATURE_LEVEL_11_0;

ComPtr<ID3D11Device> Renderer::m_Device;
ComPtr<ID3D11DeviceContext> Renderer::m_DeviceContext;
ComPtr<IDXGISwapChain> Renderer::m_SwapChain;
ComPtr<ID3D11RenderTargetView> Renderer::m_RenderTargetView;
ComPtr<ID3D11DepthStencilView> Renderer::m_DepthStencilView;

ComPtr<ID3D11Buffer> Renderer::m_WorldBuffer;
ComPtr<ID3D11Buffer> Renderer::m_ViewBuffer;
ComPtr<ID3D11Buffer> Renderer::m_ProjectionBuffer;
ComPtr<ID3D11Buffer> Renderer::m_WVPBuffer;
Matrix4x4 Renderer::m_currentViewMatrix;
Matrix4x4 Renderer::m_currentProjectionMatrix;
ComPtr<ID3D11Buffer> Renderer::m_MaterialBuffer;
ComPtr<ID3D11Buffer> Renderer::m_LightBuffer;
ComPtr<ID3D11Buffer> Renderer::m_SpotLightBuffer;
ComPtr<ID3D11Buffer> Renderer::m_PointLightBuffer;
ComPtr<ID3D11Buffer> Renderer::m_AreaLightBuffer;
ComPtr<ID3D11Buffer> Renderer::m_LightCountBuffer;

ComPtr<ID3D11DepthStencilState> Renderer::m_DepthStateEnable;
ComPtr<ID3D11DepthStencilState> Renderer::m_DepthStateDisable;

ComPtr<ID3D11BlendState> Renderer::m_BlendState[MAX_BLENDSTATE];
ComPtr<ID3D11BlendState> Renderer::m_BlendStateATC;

LIGHT Renderer::m_Lights[MAX_LIGHT];
SPOTLIGHT Renderer::m_SpotLights[MAX_SPOTLIGHT];
POINTLIGHT Renderer::m_PointLights[MAX_POINTLIGHT];
AREALIGHT Renderer::m_AreaLights[MAX_AREALIGHT];

D3D11_FILL_MODE Renderer::m_currentFillMode = D3D11_FILL_SOLID;
D3D11_CULL_MODE Renderer::m_currentCullMode = D3D11_CULL_BACK;

//------------------------------------------------------------------------------
// Renderer クラスの各関数の実装
//------------------------------------------------------------------------------

/**
 * @brief Renderer の初期化処理を行います。
 *
 * Direct3D デバイスとスワップチェーンの作成、レンダーターゲットビュー、デプスステンシルビュー、
 * ビューポート、ラスタライザ、ブレンドステート、深度ステンシルステート、サンプラーステート、
 * 定数バッファの生成、初期ライトおよびマテリアルの設定などを実施します。
 */
void Renderer::Init()
{
	HRESULT hr = S_OK;

	DXGI_SWAP_CHAIN_DESC swapChainDesc{};
	swapChainDesc.BufferCount = 1;
	swapChainDesc.BufferDesc.Width = Application::GetWidth();
	swapChainDesc.BufferDesc.Height = Application::GetHeight();
	swapChainDesc.BufferDesc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
	swapChainDesc.BufferDesc.RefreshRate.Numerator = 60;
	swapChainDesc.BufferDesc.RefreshRate.Denominator = 1;
	swapChainDesc.BufferUsage = DXGI_USAGE_RENDER_TARGET_OUTPUT;
	swapChainDesc.OutputWindow = Application::GetWindow();
	swapChainDesc.SampleDesc.Count = 1;
	swapChainDesc.SampleDesc.Quality = 0;
	swapChainDesc.Windowed = TRUE;

	hr = D3D11CreateDeviceAndSwapChain(
		nullptr, D3D_DRIVER_TYPE_HARDWARE, nullptr, D3D11_CREATE_DEVICE_BGRA_SUPPORT,
		nullptr, 0, D3D11_SDK_VERSION, &swapChainDesc,
		m_SwapChain.GetAddressOf(),
		m_Device.GetAddressOf(),
		&m_FeatureLevel,
		m_DeviceContext.GetAddressOf());

	//	シーンの初期化を別のスレッドで行うので、描画の命令役を複数のスレッドから使えるようにする
	//	(命令1つずつが、同時に実行されないように守られる)
	{
		ComPtr<ID3D11Multithread> multithread;
		if (SUCCEEDED(m_DeviceContext.As(&multithread)))
		{
			multithread->SetMultithreadProtected(TRUE);
		}
	}


	//  レンダーターゲット作成
	ComPtr<ID3D11Texture2D> renderTarget;
	hr = m_SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(renderTarget.GetAddressOf()));
	if (SUCCEEDED(hr) && renderTarget) {
		m_Device->CreateRenderTargetView(renderTarget.Get(), nullptr, m_RenderTargetView.GetAddressOf());
	}
	else {
		throw std::runtime_error("Failed to retrieve render target buffer.");
	}

	ComPtr<ID3D11Texture2D> depthStencil;
	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = swapChainDesc.BufferDesc.Width;
	textureDesc.Height = swapChainDesc.BufferDesc.Height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	//  textureDesc.Format = DXGI_FORMAT_D16_UNORM;
	textureDesc.Format = DXGI_FORMAT_D32_FLOAT_S8X24_UINT;	//	深度32bit + ステンシル
	textureDesc.SampleDesc = swapChainDesc.SampleDesc;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;
	hr = m_Device->CreateTexture2D(&textureDesc, nullptr, depthStencil.GetAddressOf());
	if (FAILED(hr)) {
		throw std::runtime_error("Failed to create depthStencil.");
	}

	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	hr = m_Device->CreateDepthStencilView(depthStencil.Get(), &depthStencilViewDesc, m_DepthStencilView.GetAddressOf());
	if (FAILED(hr)) {
		throw std::runtime_error("Failed to create depthStencilView.");
	}

	m_DeviceContext->OMSetRenderTargets(1, m_RenderTargetView.GetAddressOf(), m_DepthStencilView.Get());

	D3D11_VIEWPORT viewport;
	viewport.Width = static_cast<FLOAT>(Application::GetWidth());
	viewport.Height = static_cast<FLOAT>(Application::GetHeight());
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	viewport.TopLeftX = 0;
	viewport.TopLeftY = 0;
	m_DeviceContext->RSSetViewports(1, &viewport);


	// --- ラスタライザステート設定 ---
	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = D3D11_FILL_SOLID;
	rasterizerDesc.CullMode = D3D11_CULL_BACK;
	rasterizerDesc.DepthClipEnable = TRUE;

	ComPtr<ID3D11RasterizerState> rs;
	m_Device->CreateRasterizerState(&rasterizerDesc, rs.GetAddressOf());
	m_DeviceContext->RSSetState(rs.Get());

	// --- ブレンドステートの生成 ---
	D3D11_BLEND_DESC BlendDesc{};
	BlendDesc.AlphaToCoverageEnable = FALSE;
	BlendDesc.IndependentBlendEnable = TRUE;
	BlendDesc.RenderTarget[0].BlendEnable = FALSE;
	BlendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_SRC_ALPHA;
	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_INV_SRC_ALPHA;
	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
	BlendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ONE;
	BlendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ZERO;
	BlendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
	BlendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;

	m_Device->CreateBlendState(&BlendDesc, m_BlendState[0].GetAddressOf());
	BlendDesc.RenderTarget[0].BlendEnable = TRUE;
	m_Device->CreateBlendState(&BlendDesc, m_BlendState[1].GetAddressOf());
	m_Device->CreateBlendState(&BlendDesc, m_BlendStateATC.GetAddressOf());

	BlendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_ONE;
	m_Device->CreateBlendState(&BlendDesc, m_BlendState[2].GetAddressOf());

	BlendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_REV_SUBTRACT;
	m_Device->CreateBlendState(&BlendDesc, m_BlendState[3].GetAddressOf());

	SetBlendState(BS_ALPHABLEND);

	// --- 深度ステンシルステートの設定 ---
	D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
	depthStencilDesc.DepthEnable = TRUE;
	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	depthStencilDesc.DepthFunc = D3D11_COMPARISON_LESS_EQUAL;
	depthStencilDesc.StencilEnable = FALSE;

	m_Device->CreateDepthStencilState(&depthStencilDesc, m_DepthStateEnable.GetAddressOf());

	depthStencilDesc.DepthEnable = FALSE;
	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ZERO;
	m_Device->CreateDepthStencilState(&depthStencilDesc, m_DepthStateDisable.GetAddressOf());

	m_DeviceContext->OMSetDepthStencilState(m_DepthStateEnable.Get(), 0);

	// --- サンプラーステート設定 ---
	D3D11_SAMPLER_DESC samplerDesc{};
	samplerDesc.Filter = D3D11_FILTER_ANISOTROPIC;
	samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_WRAP;
	samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_WRAP;
	//    samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_CLAMP;
	//    samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_CLAMP;
	//    samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_CLAMP;
	samplerDesc.MaxAnisotropy = 4;
	samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;

	ComPtr<ID3D11SamplerState> samplerState;
	m_Device->CreateSamplerState(&samplerDesc, samplerState.GetAddressOf());
	m_DeviceContext->PSSetSamplers(0, 1, samplerState.GetAddressOf());

	// --- 定数バッファ生成 ---
	D3D11_BUFFER_DESC bufferDesc{};
	bufferDesc.ByteWidth = sizeof(Matrix4x4);
	bufferDesc.Usage = D3D11_USAGE_DEFAULT;
	bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	bufferDesc.CPUAccessFlags = 0;
	bufferDesc.MiscFlags = 0;
	bufferDesc.StructureByteStride = sizeof(float);

	m_Device->CreateBuffer(&bufferDesc, nullptr, m_WorldBuffer.GetAddressOf());
	m_DeviceContext->VSSetConstantBuffers(0, 1, m_WorldBuffer.GetAddressOf());

	m_Device->CreateBuffer(&bufferDesc, nullptr, m_ViewBuffer.GetAddressOf());
	m_DeviceContext->VSSetConstantBuffers(1, 1, m_ViewBuffer.GetAddressOf());

	m_Device->CreateBuffer(&bufferDesc, nullptr, m_ProjectionBuffer.GetAddressOf());
	m_DeviceContext->VSSetConstantBuffers(2, 1, m_ProjectionBuffer.GetAddressOf());

	//	GY31方式(unlitTextureVS/PS実験)用。World+View+Projectionをまとめて1本にしたバッファ(VS b10)
	D3D11_BUFFER_DESC wvpBufferDesc{};
	wvpBufferDesc.ByteWidth = sizeof(Matrix4x4) * 3;
	wvpBufferDesc.Usage = D3D11_USAGE_DEFAULT;
	wvpBufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
	m_Device->CreateBuffer(&wvpBufferDesc, nullptr, m_WVPBuffer.GetAddressOf());
	m_DeviceContext->VSSetConstantBuffers(10, 1, m_WVPBuffer.GetAddressOf());

	bufferDesc.ByteWidth = sizeof(MATERIAL);
	m_Device->CreateBuffer(&bufferDesc, nullptr, m_MaterialBuffer.GetAddressOf());

	bufferDesc.ByteWidth = sizeof(LIGHT) * MAX_LIGHT;
	m_Device->CreateBuffer(&bufferDesc, nullptr, m_LightBuffer.GetAddressOf());

	bufferDesc.ByteWidth = sizeof(SPOTLIGHT) * MAX_SPOTLIGHT;
	m_Device->CreateBuffer(&bufferDesc, nullptr, m_SpotLightBuffer.GetAddressOf());

	bufferDesc.ByteWidth = sizeof(POINTLIGHT) * MAX_POINTLIGHT;
	m_Device->CreateBuffer(&bufferDesc, nullptr, m_PointLightBuffer.GetAddressOf());

	bufferDesc.ByteWidth = sizeof(AREALIGHT) * MAX_AREALIGHT;
	m_Device->CreateBuffer(&bufferDesc, nullptr, m_AreaLightBuffer.GetAddressOf());

	bufferDesc.ByteWidth = sizeof(LIGHTCOUNT);
	m_Device->CreateBuffer(&bufferDesc, nullptr, m_LightCountBuffer.GetAddressOf());

	// --- ライト初期化 ---
	LIGHT light{};
	light.Enable = true;
	light.Direction = Vector4(0.5f, -1.0f, 0.8f, 0.0f);
	light.Direction.Normalize();
	light.Ambient = Color(0.2f, 0.2f, 0.2f, 1.0f);
	light.Diffuse = Color(1.5f, 1.5f, 1.5f, 1.0f);
	SetLight(0, light);

	// --- スポットライト初期化（全て無効な状態でGPUへ転送しておく） ---
	SetSpotLight(0, SPOTLIGHT{});

	// --- ポイントライト初期化（全て無効な状態でGPUへ転送しておく） ---
	SetPointLight(0, POINTLIGHT{});

	// --- エリアライト初期化（全て無効な状態でGPUへ転送しておく） ---
	SetAreaLight(0, AREALIGHT{});

	// --- ライトの数の初期化（使うライトは無し） ---
	SetLightCount(0, 0, 0);

	// --- マテリアル初期化 ---
	MATERIAL material{};
	material.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
	material.Ambient = Color(1.0f, 1.0f, 1.0f, 1.0f);
	SetMaterial(material);

	m_DeviceContext->VSSetConstantBuffers(3, 1, m_MaterialBuffer.GetAddressOf());
	m_DeviceContext->PSSetConstantBuffers(3, 1, m_MaterialBuffer.GetAddressOf());

	m_DeviceContext->VSSetConstantBuffers(4, 1, m_LightBuffer.GetAddressOf());
	m_DeviceContext->PSSetConstantBuffers(4, 1, m_LightBuffer.GetAddressOf());

	m_DeviceContext->PSSetConstantBuffers(7, 1, m_SpotLightBuffer.GetAddressOf());
	m_DeviceContext->PSSetConstantBuffers(8, 1, m_PointLightBuffer.GetAddressOf());
	m_DeviceContext->PSSetConstantBuffers(9, 1, m_AreaLightBuffer.GetAddressOf());

}

/**
 * @brief 使用していたリソースを全て解放します。
 *
 * @details
 * Direct3Dのリソースは明示的に解放しないとメモリリークが発生するため、
 * ComPtr::Reset()で安全にリソースを開放しています。
 */
void Renderer::Uninit()
{
	for (auto& bs : m_BlendState) {
		bs.Reset();
	}
	m_BlendStateATC.Reset();
	m_DepthStateEnable.Reset();
	m_DepthStateDisable.Reset();
	m_WorldBuffer.Reset();
	m_ViewBuffer.Reset();
	m_ProjectionBuffer.Reset();
	m_LightBuffer.Reset();
	m_SpotLightBuffer.Reset();
	m_PointLightBuffer.Reset();
	m_AreaLightBuffer.Reset();
	m_LightCountBuffer.Reset();
	m_MaterialBuffer.Reset();
	m_RenderTargetView.Reset();
	m_SwapChain.Reset();
	m_DeviceContext.Reset();
	m_Device.Reset();
}

/**
 * @brief 1フレームの描画を開始します。
 *
 * @details
 * - 画面を指定色（青色）でクリア
 * - 深度バッファも初期化
 *
 * 毎フレーム必ず呼び出して、前のフレームの残像を消します。
 */
void Renderer::Begin()
{
	float clearColor[4] = { 0.10f, 0.18f, 0.55f, 1.0f };

	m_DeviceContext->ClearRenderTargetView(m_RenderTargetView.Get(), clearColor);
	m_DeviceContext->ClearDepthStencilView(m_DepthStencilView.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);
}





/**
 * @brief 描画を終了して、画面に表示します。
 *
 * @details
 * Presentでバックバッファとフロントバッファを入れ替えます。
 */
void Renderer::End()
{
	m_SwapChain->Present(1, 0);
}

/**
 * @brief 深度テスト（Zバッファ）の有効/無効を切り替えます。
 * @param Enable trueなら有効、falseなら無効
 * @details
 * 深度テストは、奥にあるものを正しく手前のものの裏に描画するための機能です。
 */
void Renderer::LockContext()
{
	ComPtr<ID3D11Multithread> multithread;
	if (SUCCEEDED(m_DeviceContext.As(&multithread)))
	{
		multithread->Enter();
	}
}

void Renderer::UnlockContext()
{
	ComPtr<ID3D11Multithread> multithread;
	if (SUCCEEDED(m_DeviceContext.As(&multithread)))
	{
		multithread->Leave();
	}
}

void Renderer::SetDepthEnable(bool Enable)
{
	m_DeviceContext->OMSetDepthStencilState(
		Enable ? m_DepthStateEnable.Get() : m_DepthStateDisable.Get(), 0);
}

/**
 * @brief Alpha To Coverage（半透明表現用）のON/OFFを切り替えます。
 * @param Enable trueならATC有効、falseなら無効
 * @details
 * マルチサンプリング＋アルファブレンドの高度な合成を行う機能です。
 */
void Renderer::SetATCEnable(bool Enable)
{
	float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
	m_DeviceContext->OMSetBlendState(
		Enable ? m_BlendStateATC.Get() : m_BlendState[0].Get(),
		blendFactor, 0xffffffff);
}

/**
 * @brief 2D描画用に、単純なワールド・ビュー・プロジェクション行列をセットします。
 *
 * @details
 * 画面左上を原点とする2D直交投影行列を生成し、各行列バッファに設定します。
 */
void Renderer::SetWorldViewProjection2D()
{
	Matrix4x4 world = Matrix4x4::Identity.Transpose();
	m_DeviceContext->UpdateSubresource(m_WorldBuffer.Get(), 0, nullptr, &world, 0, 0);

	Matrix4x4 view = Matrix4x4::Identity;
	m_currentViewMatrix = view;	//	GY31方式(unlitTextureVS/PS実験)用のm_WVPBuffer合成に使うキャッシュ。ここを更新しないと、このあとのSetWorldMatrix()が古い3D用Viewと混ざってしまう
	Matrix4x4 viewT = view.Transpose();
	m_DeviceContext->UpdateSubresource(m_ViewBuffer.Get(), 0, nullptr, &viewT, 0, 0);

	Matrix4x4 projection =
		DirectX::XMMatrixOrthographicOffCenterLH(
			0.0f,
			static_cast<float>(Application::GetWidth()),
			static_cast<float>(Application::GetHeight()),
			0.0f,
			0.0f,
			1.0f);
	m_currentProjectionMatrix = projection;	//	GY31方式(unlitTextureVS/PS実験)用のm_WVPBuffer合成に使うキャッシュ
	Matrix4x4 projectionT = projection.Transpose();
	m_DeviceContext->UpdateSubresource(m_ProjectionBuffer.Get(), 0, nullptr, &projectionT, 0, 0);
}

/**
 * @brief 任意のワールド行列をシェーダーにセットします。
 * @param WorldMatrix ワールド行列へのポインタ
 */
void Renderer::SetWorldMatrix(Matrix4x4* WorldMatrix)
{
	Matrix4x4 mat = WorldMatrix->Transpose();
	m_DeviceContext->UpdateSubresource(m_WorldBuffer.Get(), 0, nullptr, &mat, 0, 0);

	//	GY31方式(unlitTextureVS/PS実験)用。World・View・Projectionをまとめて1本のバッファ(VS b10)へ送る
	struct WVPBufferData { Matrix4x4 World; Matrix4x4 View; Matrix4x4 Projection; };
	WVPBufferData wvp{};
	wvp.World = WorldMatrix->Transpose();
	wvp.View = m_currentViewMatrix.Transpose();
	wvp.Projection = m_currentProjectionMatrix.Transpose();
	m_DeviceContext->UpdateSubresource(m_WVPBuffer.Get(), 0, nullptr, &wvp, 0, 0);
}

/**
 * @brief 任意のビュー行列をシェーダーにセットします。
 * @param ViewMatrix ビュー行列へのポインタ
 */
void Renderer::SetViewMatrix(Matrix4x4* ViewMatrix)
{
	m_currentViewMatrix = *ViewMatrix;	//	GY31方式(unlitTextureVS/PS実験)用のm_WVPBuffer合成に使うキャッシュ

	Matrix4x4 mat = ViewMatrix->Transpose();
	m_DeviceContext->UpdateSubresource(m_ViewBuffer.Get(), 0, nullptr, &mat, 0, 0);
}

/**
 * @brief 任意のプロジェクション行列をシェーダーにセットします。
 * @param ProjectionMatrix 射影行列へのポインタ
 */
void Renderer::SetProjectionMatrix(Matrix4x4* ProjectionMatrix)
{
	m_currentProjectionMatrix = *ProjectionMatrix;	//	GY31方式(unlitTextureVS/PS実験)用のm_WVPBuffer合成に使うキャッシュ

	Matrix4x4 mat = ProjectionMatrix->Transpose();
	m_DeviceContext->UpdateSubresource(m_ProjectionBuffer.Get(), 0, nullptr, &mat, 0, 0);
}

/**
 * @brief マテリアル（表面材質）情報をセットします。
 * @param Material マテリアル情報
 */
void Renderer::SetMaterial(MATERIAL Material)
{
	m_DeviceContext->UpdateSubresource(m_MaterialBuffer.Get(), 0, nullptr, &Material, 0, 0);
}

/**
 * @brief ライト（光源）情報をセットします。
 * @param index セットするライトの配列番号（0～MAX_LIGHT-1）
 * @param Light ライト情報
 */
void Renderer::SetLight(int index, LIGHT Light)
{
	if (index < 0 || index >= MAX_LIGHT) {
		return;
	}

	m_Lights[index] = Light;
	m_DeviceContext->UpdateSubresource(m_LightBuffer.Get(), 0, nullptr, m_Lights, 0, 0);
	m_DeviceContext->VSSetConstantBuffers(4, 1, m_LightBuffer.GetAddressOf());
	m_DeviceContext->PSSetConstantBuffers(4, 1, m_LightBuffer.GetAddressOf());
}

/**
 * @brief ライト（光源）情報を取得します
 * @param index 取得するライトの配列番号（0～MAX_LIGHT-1）
 */
LIGHT Renderer::GetLight(int index)
{
	if (index < 0 || index >= MAX_LIGHT) {
		return LIGHT{};
	}

	return m_Lights[index];
}

/**
 * @brief スポットライト情報をセットします。
 * @param index セットするスポットライトの配列番号（0～MAX_SPOTLIGHT-1）
 * @param SpotLight スポットライト情報
 */
void Renderer::SetSpotLight(int index, SPOTLIGHT SpotLight)
{
	if (index < 0 || index >= MAX_SPOTLIGHT) {
		return;
	}

	m_SpotLights[index] = SpotLight;
	m_DeviceContext->UpdateSubresource(m_SpotLightBuffer.Get(), 0, nullptr, m_SpotLights, 0, 0);
	m_DeviceContext->PSSetConstantBuffers(7, 1, m_SpotLightBuffer.GetAddressOf());
}

/**
 * @brief スポットライト情報を取得します
 * @param index 取得するスポットライトの配列番号（0～MAX_SPOTLIGHT-1）
 */
SPOTLIGHT Renderer::GetSpotLight(int index)
{
	if (index < 0 || index >= MAX_SPOTLIGHT) {
		return SPOTLIGHT{};
	}

	return m_SpotLights[index];
}

/**
 * @brief ポイントライト情報をセットします。
 * @param index セットするポイントライトの配列番号（0～MAX_POINTLIGHT-1）
 * @param PointLight ポイントライト情報
 */
void Renderer::SetPointLight(int index, POINTLIGHT PointLight)
{
	if (index < 0 || index >= MAX_POINTLIGHT) {
		return;
	}

	m_PointLights[index] = PointLight;
	m_DeviceContext->UpdateSubresource(m_PointLightBuffer.Get(), 0, nullptr, m_PointLights, 0, 0);
	m_DeviceContext->PSSetConstantBuffers(8, 1, m_PointLightBuffer.GetAddressOf());
}

/**
 * @brief ポイントライト情報を取得します
 * @param index 取得するポイントライトの配列番号（0～MAX_POINTLIGHT-1）
 */
POINTLIGHT Renderer::GetPointLight(int index)
{
	if (index < 0 || index >= MAX_POINTLIGHT) {
		return POINTLIGHT{};
	}

	return m_PointLights[index];
}

/**
 * @brief エリアライト情報をセットします。
 * @param index セットするエリアライトの配列番号（0～MAX_AREALIGHT-1）
 * @param AreaLight エリアライト情報
 */
void Renderer::SetAreaLight(int index, AREALIGHT AreaLight)
{
	if (index < 0 || index >= MAX_AREALIGHT) {
		return;
	}

	m_AreaLights[index] = AreaLight;
	m_DeviceContext->UpdateSubresource(m_AreaLightBuffer.Get(), 0, nullptr, m_AreaLights, 0, 0);
	m_DeviceContext->PSSetConstantBuffers(9, 1, m_AreaLightBuffer.GetAddressOf());
}

/**
 * @brief 今フレーム使うライトの数をセットします。
 * @details 各種類のライトは配列の0番から詰めて登録されている前提で、シェーダーはこの数だけループします。
 * @param spotCount スポットライトの数
 * @param pointCount ポイントライトの数
 * @param areaCount エリアライトの数
 */
void Renderer::SetLightCount(int spotCount, int pointCount, int areaCount)
{
	const LIGHTCOUNT count{ spotCount, pointCount, areaCount, 0 };
	m_DeviceContext->UpdateSubresource(m_LightCountBuffer.Get(), 0, nullptr, &count, 0, 0);
	m_DeviceContext->PSSetConstantBuffers(13, 1, m_LightCountBuffer.GetAddressOf());
}

/**
 * @brief エリアライト情報を取得します
 * @param index 取得するエリアライトの配列番号（0～MAX_AREALIGHT-1）
 */
AREALIGHT Renderer::GetAreaLight(int index)
{
	if (index < 0 || index >= MAX_AREALIGHT) {
		return AREALIGHT{};
	}

	return m_AreaLights[index];
}

/// <summary>
/// レンダラーの現在のレンダーターゲットビューを取得します。
/// </summary>
/// <returns>レンダーターゲットビューへのポインター。レンダーターゲットが設定されていない場合や取得に失敗した場合は nullptr を返します。</returns>
ID3D11RenderTargetView* Renderer::GetRenderTargetView()
{
	return m_RenderTargetView.Get();
}

/// <summary>
/// レンダラーに関連付けられた深度ステンシルビューへのポインタを取得します。存在しない場合は nullptr を返します。
/// </summary>
/// <returns>ID3D11DepthStencilView へのポインタ。深度ステンシルビューが利用できない場合は nullptr。</returns>
ID3D11DepthStencilView* Renderer::GetDepthStencilView()
{
	return m_DepthStencilView.Get();
}

/**
 * @brief 指定したブレンドステートをセットします。
 * @param nBlendState 使用するブレンドステートの種類
 */
void Renderer::SetBlendState(int nBlendState)
{
	if (nBlendState >= 0 && nBlendState < MAX_BLENDSTATE) {
		float blendFactor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		m_DeviceContext->OMSetBlendState(m_BlendState[nBlendState].Get(), blendFactor, 0xffffffff);
	}
}

/**
 * @brief 面の除外（カリング）を無効または有効にします。
 * @param cullflag trueでカリングON（通常）、falseでカリングOFF（両面描画）
 */
void Renderer::DisableCulling(bool cullflag)
{
	m_currentCullMode = cullflag ? D3D11_CULL_BACK : D3D11_CULL_NONE;

	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = m_currentFillMode;	//	SetFillModeで設定中のフィルモードを保つ
	rasterizerDesc.CullMode = m_currentCullMode;
	rasterizerDesc.FrontCounterClockwise = FALSE;
	rasterizerDesc.DepthBias = 0;
	rasterizerDesc.SlopeScaledDepthBias = 0.0f;
	rasterizerDesc.DepthClipEnable = TRUE;
	rasterizerDesc.ScissorEnable = FALSE;
	rasterizerDesc.MultisampleEnable = FALSE;
	rasterizerDesc.AntialiasedLineEnable = FALSE;

	ComPtr<ID3D11RasterizerState> pRasterizerState;
	HRESULT hr = m_Device->CreateRasterizerState(&rasterizerDesc, pRasterizerState.GetAddressOf());
	if (FAILED(hr))
		return;

	m_DeviceContext->RSSetState(pRasterizerState.Get());
}


/**
 * @brief ラスタライザステートのフィルモード（塗りつぶし/ワイヤーフレーム）を設定します。
 * @param FillMode D3D11_FILL_SOLID または D3D11_FILL_WIREFRAME
 */
void Renderer::SetFillMode(D3D11_FILL_MODE FillMode)
{
	m_currentFillMode = FillMode;

	D3D11_RASTERIZER_DESC rasterizerDesc{};
	rasterizerDesc.FillMode = m_currentFillMode;
	rasterizerDesc.CullMode = m_currentCullMode;	//	DisableCullingで設定中のカリングを保つ
	rasterizerDesc.DepthClipEnable = TRUE;
	rasterizerDesc.MultisampleEnable = FALSE;

	ComPtr<ID3D11RasterizerState> rs;
	m_Device->CreateRasterizerState(&rasterizerDesc, rs.GetAddressOf());
	m_DeviceContext->RSSetState(rs.Get());
}

/**
 * @brief 深度テストを常にパスさせる設定に変更します。
 *
 * @details
 * - 深度テストは有効（DepthEnable = TRUE）
 * - ただし、常に「描画OK」（DepthFunc = D3D11_COMPARISON_ALWAYS）
 * - 深度バッファにも書き込む（DepthWriteMask = ALL）
 */
void Renderer::SetDepthAllwaysWrite()
{
	D3D11_DEPTH_STENCIL_DESC depthStencilDesc{};
	depthStencilDesc.DepthEnable = TRUE;
	depthStencilDesc.DepthFunc = D3D11_COMPARISON_ALWAYS; // 常に深度テスト合格
	depthStencilDesc.DepthWriteMask = D3D11_DEPTH_WRITE_MASK_ALL;
	depthStencilDesc.StencilEnable = FALSE; // ステンシルテストは無効

	ComPtr<ID3D11DepthStencilState> pDepthStencilState;
	HRESULT hr = m_Device->CreateDepthStencilState(&depthStencilDesc, pDepthStencilState.GetAddressOf());
	if (SUCCEEDED(hr))
	{
		m_DeviceContext->OMSetDepthStencilState(pDepthStencilState.Get(), 0);
	}
}

/**
 * @brief 画面サイズ変更に合わせて、スワップチェーンと深度バッファを作り直します。
 * @param _width 新しい横幅(ピクセル)
 * @param _height 新しい縦幅(ピクセル)
 * @details バックバッファを参照しているビューを全て手放してからResizeBuffersを呼ぶ必要があります。
 * ポストプロセス側が保持している参照はPostProcess::ReleaseBackBufferRefs()で先に解放しておいてください。
 */
void Renderer::Resize(UINT _width, UINT _height)
{
	if (!m_SwapChain || _width == 0 || _height == 0)
	{
		return;
	}

	m_DeviceContext->OMSetRenderTargets(0, nullptr, nullptr);
	m_RenderTargetView.Reset();
	m_DepthStencilView.Reset();

	HRESULT hr = m_SwapChain->ResizeBuffers(0, _width, _height, DXGI_FORMAT_UNKNOWN, 0);
	if (FAILED(hr))
	{
		throw std::runtime_error("Failed to resize swap chain buffers.");
	}

	ComPtr<ID3D11Texture2D> backBuffer;
	hr = m_SwapChain->GetBuffer(0, __uuidof(ID3D11Texture2D), reinterpret_cast<void**>(backBuffer.GetAddressOf()));
	if (FAILED(hr))
	{
		throw std::runtime_error("Failed to retrieve render target buffer.");
	}
	hr = m_Device->CreateRenderTargetView(backBuffer.Get(), nullptr, m_RenderTargetView.GetAddressOf());
	if (FAILED(hr))
	{
		throw std::runtime_error("Failed to create render target view.");
	}

	D3D11_TEXTURE2D_DESC textureDesc{};
	textureDesc.Width = _width;
	textureDesc.Height = _height;
	textureDesc.MipLevels = 1;
	textureDesc.ArraySize = 1;
	textureDesc.Format = DXGI_FORMAT_D32_FLOAT_S8X24_UINT;	//	深度32bit + ステンシル
	textureDesc.SampleDesc.Count = 1;
	textureDesc.Usage = D3D11_USAGE_DEFAULT;
	textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL;

	ComPtr<ID3D11Texture2D> depthStencil;
	hr = m_Device->CreateTexture2D(&textureDesc, nullptr, depthStencil.GetAddressOf());
	if (FAILED(hr))
	{
		throw std::runtime_error("Failed to create depthStencil.");
	}

	D3D11_DEPTH_STENCIL_VIEW_DESC depthStencilViewDesc{};
	depthStencilViewDesc.Format = textureDesc.Format;
	depthStencilViewDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;
	hr = m_Device->CreateDepthStencilView(depthStencil.Get(), &depthStencilViewDesc, m_DepthStencilView.GetAddressOf());
	if (FAILED(hr))
	{
		throw std::runtime_error("Failed to create depthStencilView.");
	}

	m_DeviceContext->OMSetRenderTargets(1, m_RenderTargetView.GetAddressOf(), m_DepthStencilView.Get());

	D3D11_VIEWPORT viewport{};
	viewport.Width = static_cast<FLOAT>(_width);
	viewport.Height = static_cast<FLOAT>(_height);
	viewport.MinDepth = 0.0f;
	viewport.MaxDepth = 1.0f;
	m_DeviceContext->RSSetViewports(1, &viewport);
}
