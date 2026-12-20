#include"System/ShadowMap.h"
#include"System/Renderer.h"
#include<cmath>
#include<iostream>

namespace System
{
	namespace Shadow
	{
		namespace
		{
			constexpr UINT CONSTANT_SLOT = 12;	//	ピクセルシェーダの定数バッファ b12
		}

		/// <summary>
		/// 太陽から見た深度を記録するテクスチャ(大きいので、使わない間は ReleaseTextures で手放す)を作る
		/// 作成済みなら何もしない
		/// </summary>
		/// <returns>使える状態なら true。作成に失敗したら false</returns>
		bool ShadowMap::CreateMapTexture()
		{
			if (m_mapDSV != nullptr && m_mapSRV != nullptr)
			{
				return true;
			}

			ID3D11Device* device = Renderer::GetDevice();

			//	太陽から見た深度(書くときは深度、読むときは1成分のテクスチャ)
			D3D11_TEXTURE2D_DESC textureDesc{};
			textureDesc.Width = MAP_SIZE;
			textureDesc.Height = MAP_SIZE;
			textureDesc.MipLevels = 1;
			textureDesc.ArraySize = 1;
			textureDesc.Format = DXGI_FORMAT_R32_TYPELESS;
			textureDesc.SampleDesc.Count = 1;
			textureDesc.Usage = D3D11_USAGE_DEFAULT;
			textureDesc.BindFlags = D3D11_BIND_DEPTH_STENCIL | D3D11_BIND_SHADER_RESOURCE;

			ComPtr<ID3D11Texture2D> mapTexture;
			if (FAILED(device->CreateTexture2D(&textureDesc, nullptr, mapTexture.GetAddressOf())))
			{
				std::cerr << "ShadowMap: CreateTexture2D failed" << std::endl;
				return false;
			}

			D3D11_DEPTH_STENCIL_VIEW_DESC dsvDesc{};
			dsvDesc.Format = DXGI_FORMAT_D32_FLOAT;
			dsvDesc.ViewDimension = D3D11_DSV_DIMENSION_TEXTURE2D;

			D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
			srvDesc.Format = DXGI_FORMAT_R32_FLOAT;
			srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
			srvDesc.Texture2D.MipLevels = 1;

			if (FAILED(device->CreateDepthStencilView(mapTexture.Get(), &dsvDesc, m_mapDSV.ReleaseAndGetAddressOf())) ||
				FAILED(device->CreateShaderResourceView(mapTexture.Get(), &srvDesc, m_mapSRV.ReleaseAndGetAddressOf())))
			{
				std::cerr << "ShadowMap: depth view creation failed" << std::endl;
				return false;
			}

			return true;
		}

		/// <summary>
		/// 大きいテクスチャ(シャドウマップと、画面の深度の写し)を手放す。次に影を描くときに作り直す
		/// </summary>
		void ShadowMap::ReleaseTextures()
		{
			m_mapDSV.Reset();
			m_mapSRV.Reset();
			m_sceneDepthSRV.Reset();
			m_sceneDepthCopy.Reset();
			m_hasMap = false;
		}

		/// <summary>
		/// 影の描画に使う小さいGPUのリソースを作る(ラスタライザ・乗算ブレンド・比較サンプラー・定数バッファ・シェーダ)
		/// 最初に使うときに1回だけ作り、作成済みなら何もしない
		/// </summary>
		/// <returns>使える状態なら true。作成に失敗したら false</returns>
		bool ShadowMap::CreateResources()
		{
			if (m_isReady)
			{
				return true;
			}

			ID3D11Device* device = Renderer::GetDevice();

			//	深度を記録するときは両面を描き、斜めの面には余裕を足す
			D3D11_RASTERIZER_DESC rasterizerDesc{};
			rasterizerDesc.FillMode = D3D11_FILL_SOLID;
			rasterizerDesc.CullMode = D3D11_CULL_NONE;
			rasterizerDesc.DepthClipEnable = TRUE;
			rasterizerDesc.SlopeScaledDepthBias = SLOPE_BIAS;
			HRESULT result = device->CreateRasterizerState(&rasterizerDesc, m_casterRasterizer.ReleaseAndGetAddressOf());

			rasterizerDesc.SlopeScaledDepthBias = 0.0f;
			if (SUCCEEDED(result))
			{
				result = device->CreateRasterizerState(&rasterizerDesc, m_applyRasterizer.ReleaseAndGetAddressOf());
			}

			//	出力の色 = 下の色 x 影の色
			D3D11_BLEND_DESC blendDesc{};
			blendDesc.RenderTarget[0].BlendEnable = TRUE;
			blendDesc.RenderTarget[0].SrcBlend = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].DestBlend = D3D11_BLEND_SRC_COLOR;
			blendDesc.RenderTarget[0].BlendOp = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].SrcBlendAlpha = D3D11_BLEND_ZERO;
			blendDesc.RenderTarget[0].DestBlendAlpha = D3D11_BLEND_ONE;
			blendDesc.RenderTarget[0].BlendOpAlpha = D3D11_BLEND_OP_ADD;
			blendDesc.RenderTarget[0].RenderTargetWriteMask = D3D11_COLOR_WRITE_ENABLE_ALL;
			if (SUCCEEDED(result))
			{
				result = device->CreateBlendState(&blendDesc, m_multiplyBlend.ReleaseAndGetAddressOf());
			}

			//	深度の比較(手前に何もなければ1)。範囲の外は日なた
			D3D11_SAMPLER_DESC samplerDesc{};
			samplerDesc.Filter = D3D11_FILTER_COMPARISON_MIN_MAG_LINEAR_MIP_POINT;
			samplerDesc.AddressU = D3D11_TEXTURE_ADDRESS_BORDER;
			samplerDesc.AddressV = D3D11_TEXTURE_ADDRESS_BORDER;
			samplerDesc.AddressW = D3D11_TEXTURE_ADDRESS_BORDER;
			samplerDesc.ComparisonFunc = D3D11_COMPARISON_LESS_EQUAL;
			samplerDesc.BorderColor[0] = 1.0f;
			samplerDesc.MaxLOD = D3D11_FLOAT32_MAX;
			if (SUCCEEDED(result))
			{
				result = device->CreateSamplerState(&samplerDesc, m_compareSampler.ReleaseAndGetAddressOf());
			}

			D3D11_BUFFER_DESC bufferDesc{};
			bufferDesc.ByteWidth = sizeof(ConstantData);
			bufferDesc.Usage = D3D11_USAGE_DEFAULT;
			bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
			if (SUCCEEDED(result))
			{
				result = device->CreateBuffer(&bufferDesc, nullptr, m_constantBuffer.ReleaseAndGetAddressOf());
			}

			if (FAILED(result))
			{
				std::cerr << "ShadowMap: state creation failed" << std::endl;
				return false;
			}

			m_applyShader.Create("shader/fullscreenVS.hlsl", "shader/shadowApplyPS.hlsl");

			m_isReady = true;
			return true;
		}

		/// <summary>
		/// 太陽から見た深度の記録を始める
		/// いまの描画先などを退避して、描画先をシャドウマップに、ビュー・プロジェクション行列を太陽の平行投影に差し替える
		/// </summary>
		/// <param name="_center">影を作る範囲の中心</param>
		/// <param name="_lightDirection">光が進む向き(太陽なら下向き)</param>
		/// <returns>始められたら true。太陽が地平線より下(ほぼ水平を含む)、またはリソースを作れないときは false</returns>
		bool ShadowMap::Begin(const Vector3& _center, const Vector3& _lightDirection)
		{
			m_hasMap = false;

			Vector3 direction = _lightDirection;
			direction.Normalize();

			//	太陽が地平線より下のときは影を作らない
			if (direction.y > -0.05f || !CreateResources() || !CreateMapTexture())
			{
				return false;
			}

			m_toLight = -direction;

			//	太陽の向きを向いた座標系。中心をシャドウマップの画素の大きさにそろえて、影の縁がちらつくのを防ぐ
			const Vector3 up = (std::fabs(direction.y) > 0.99f) ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
			const Matrix4x4 lightView = DirectX::XMMatrixLookAtLH(Vector3(0.0f, 0.0f, 0.0f), direction, up);

			Vector3 center = Vector3::Transform(_center, lightView);
			const float texelSize = m_settings.areaSize / static_cast<float>(MAP_SIZE);
			center.x = std::floor(center.x / texelSize) * texelSize;
			center.y = std::floor(center.y / texelSize) * texelSize;

			const float half = m_settings.areaSize * 0.5f;
			const Matrix4x4 lightProjection = DirectX::XMMatrixOrthographicOffCenterLH(
				center.x - half, center.x + half,
				center.y - half, center.y + half,
				center.z - DEPTH_RANGE, center.z + DEPTH_RANGE);
			m_lightViewProjection = lightView * lightProjection;

			ID3D11DeviceContext* context = Renderer::GetDeviceContext();

			//	いまの描画先などを退避する
			UINT viewportCount = 1;
			context->OMGetRenderTargets(1, m_savedRTV.ReleaseAndGetAddressOf(), m_savedDSV.ReleaseAndGetAddressOf());
			context->RSGetViewports(&viewportCount, &m_savedViewport);
			context->RSGetState(m_savedRasterizer.ReleaseAndGetAddressOf());

			//	色は描かず、深度だけを書く
			context->OMSetRenderTargets(0, nullptr, m_mapDSV.Get());
			context->ClearDepthStencilView(m_mapDSV.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);

			D3D11_VIEWPORT viewport{};
			viewport.Width = static_cast<float>(MAP_SIZE);
			viewport.Height = static_cast<float>(MAP_SIZE);
			viewport.MaxDepth = 1.0f;
			context->RSSetViewports(1, &viewport);
			context->RSSetState(m_casterRasterizer.Get());
			Renderer::SetDepthEnable(true);

			//	物はいつもの描画処理で描く。カメラの代わりに太陽の行列を使う
			Matrix4x4 view = lightView;
			Matrix4x4 projection = lightProjection;
			Renderer::SetViewMatrix(&view);
			Renderer::SetProjectionMatrix(&projection);

			return true;
		}

		/// <summary>
		/// 太陽から見た深度の記録を終えて、Beginで退避した描画先・ビューポート・ラスタライザに戻す
		/// ビュー・プロジェクション行列は戻さないので、この後にカメラの行列をセットし直すこと
		/// </summary>
		void ShadowMap::End()
		{
			ID3D11DeviceContext* context = Renderer::GetDeviceContext();

			context->OMSetRenderTargets(1, m_savedRTV.GetAddressOf(), m_savedDSV.Get());
			context->RSSetViewports(1, &m_savedViewport);
			context->RSSetState(m_savedRasterizer.Get());

			m_savedRTV.Reset();
			m_savedDSV.Reset();
			m_savedRasterizer.Reset();

			m_hasMap = true;
		}

		/// <summary>
		/// 画面の深度を、シェーダから読める写しにコピーする(描画に使用中の深度は直接読めないため)
		/// 画面の大きさが変わっていたら、写し先のテクスチャを作り直す
		/// </summary>
		/// <param name="_pSceneDSV">画面を描くのに使った深度ステンシルビュー</param>
		/// <returns>コピーできたら true</returns>
		bool ShadowMap::UpdateSceneDepthCopy(ID3D11DepthStencilView* _pSceneDSV)
		{
			ComPtr<ID3D11Resource> resource;
			_pSceneDSV->GetResource(resource.GetAddressOf());

			ComPtr<ID3D11Texture2D> source;
			if (FAILED(resource.As(&source)))
			{
				return false;
			}

			D3D11_TEXTURE2D_DESC sourceDesc{};
			source->GetDesc(&sourceDesc);

			//	大きさが変わったとき(画面サイズの変更など)は、写し先を作り直す
			D3D11_TEXTURE2D_DESC copyDesc{};
			if (m_sceneDepthCopy != nullptr)
			{
				m_sceneDepthCopy->GetDesc(&copyDesc);
			}

			if (copyDesc.Width != sourceDesc.Width || copyDesc.Height != sourceDesc.Height)
			{
				ID3D11Device* device = Renderer::GetDevice();

				//	画面の深度は「深度32bit + ステンシル」(Renderer と PostProcess の深度バッファ)
				copyDesc = sourceDesc;
				copyDesc.Format = DXGI_FORMAT_R32G8X24_TYPELESS;
				copyDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

				D3D11_SHADER_RESOURCE_VIEW_DESC srvDesc{};
				srvDesc.Format = DXGI_FORMAT_R32_FLOAT_X8X24_TYPELESS;
				srvDesc.ViewDimension = D3D11_SRV_DIMENSION_TEXTURE2D;
				srvDesc.Texture2D.MipLevels = 1;

				m_sceneDepthSRV.Reset();
				if (FAILED(device->CreateTexture2D(&copyDesc, nullptr, m_sceneDepthCopy.ReleaseAndGetAddressOf())) ||
					FAILED(device->CreateShaderResourceView(m_sceneDepthCopy.Get(), &srvDesc, m_sceneDepthSRV.GetAddressOf())))
				{
					std::cerr << "ShadowMap: scene depth copy creation failed" << std::endl;
					m_sceneDepthCopy.Reset();
					return false;
				}
			}

			Renderer::GetDeviceContext()->CopyResource(m_sceneDepthCopy.Get(), source.Get());
			return true;
		}

		/// <summary>
		/// いまの描画先の影になる画素を暗くする
		/// 画面の深度から各画素のワールド座標を求め、シャドウマップと比べて、影なら影の色を掛ける
		/// このフレームの深度を記録できていないときは何もしない。描画先・ブレンドなどの設定は、終わったら元に戻す
		/// </summary>
		/// <param name="_view">画面を描いたカメラのビュー行列</param>
		/// <param name="_projection">画面を描いたカメラのプロジェクション行列</param>
		void ShadowMap::Apply(const Matrix4x4& _view, const Matrix4x4& _projection)
		{
			if (!m_hasMap)
			{
				return;
			}

			ID3D11DeviceContext* context = Renderer::GetDeviceContext();

			//	いまの描画先と設定を退避する
			ComPtr<ID3D11RenderTargetView> renderTarget;
			ComPtr<ID3D11DepthStencilView> depthStencil;
			context->OMGetRenderTargets(1, renderTarget.GetAddressOf(), depthStencil.GetAddressOf());
			if (renderTarget == nullptr || depthStencil == nullptr)
			{
				return;
			}

			ComPtr<ID3D11BlendState> blendState;
			float blendFactor[4] = {};
			UINT sampleMask = 0;
			context->OMGetBlendState(blendState.GetAddressOf(), blendFactor, &sampleMask);

			ComPtr<ID3D11RasterizerState> rasterizerState;
			context->RSGetState(rasterizerState.GetAddressOf());

			D3D11_PRIMITIVE_TOPOLOGY topology{};
			context->IAGetPrimitiveTopology(&topology);

			D3D11_VIEWPORT viewport{};
			UINT viewportCount = 1;
			context->RSGetViewports(&viewportCount, &viewport);

			//	深度は書き換えないので外しておき、写しを読む
			context->OMSetRenderTargets(1, renderTarget.GetAddressOf(), nullptr);

			if (UpdateSceneDepthCopy(depthStencil.Get()))
			{
				const Matrix4x4 viewProjection = _view * _projection;

				ConstantData data{};
				data.invViewProjection = viewProjection.Invert().Transpose();
				data.lightViewProjection = m_lightViewProjection.Transpose();
				data.toLight = Vector4(m_toLight.x, m_toLight.y, m_toLight.z, m_settings.depthBias / (DEPTH_RANGE * 2.0f));
				data.shadowColor = Vector4(m_settings.color.x, m_settings.color.y, m_settings.color.z, m_settings.edgeSoftness);
				const Vector3 cameraPosition = _view.Invert().Translation();
				data.cameraPosition = Vector4(cameraPosition.x, cameraPosition.y, cameraPosition.z, 1.0f / static_cast<float>(MAP_SIZE));
				data.viewport = Vector4(viewport.TopLeftX, viewport.TopLeftY, viewport.Width, viewport.Height);
				context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &data, 0, 0);
				context->PSSetConstantBuffers(CONSTANT_SLOT, 1, m_constantBuffer.GetAddressOf());

				ID3D11ShaderResourceView* views[2] = { m_sceneDepthSRV.Get(), m_mapSRV.Get() };
				context->PSSetShaderResources(0, 2, views);
				context->PSSetSamplers(1, 1, m_compareSampler.GetAddressOf());

				const float factor[4] = {};
				context->OMSetBlendState(m_multiplyBlend.Get(), factor, 0xffffffff);
				context->RSSetState(m_applyRasterizer.Get());

				//	頂点バッファを使わずに、画面全体を覆う三角形を1枚描く
				m_applyShader.SetGPU();
				context->IASetInputLayout(nullptr);
				context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
				context->Draw(3, 0);

				//	次のフレームでシャドウマップへ書けるように、読み込みを外す
				ID3D11ShaderResourceView* nullViews[2] = {};
				context->PSSetShaderResources(0, 2, nullViews);
			}

			//	元の設定に戻す
			context->OMSetRenderTargets(1, renderTarget.GetAddressOf(), depthStencil.Get());
			context->OMSetBlendState(blendState.Get(), blendFactor, sampleMask);
			context->RSSetState(rasterizerState.Get());
			context->IASetPrimitiveTopology(topology);
		}
	}
}
