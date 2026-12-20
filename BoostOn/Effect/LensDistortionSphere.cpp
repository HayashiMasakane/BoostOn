#include "Effect/LensDistortionSphere.h"
#include "System/Renderer.h"
#include <vector>
#include <cmath>

namespace Effects
{
	LensDistortionSphere::LensDistortionSphere()
	{
		m_shader.Create("shader/lensDistortionSphereVS.hlsl", "shader/lensDistortionSpherePS.hlsl");

		CreateSphereMesh(16, 24);

		D3D11_BUFFER_DESC desc{};
		desc.ByteWidth = sizeof(DistortionParam);
		desc.Usage = D3D11_USAGE_DEFAULT;
		desc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		Renderer::GetDevice()->CreateBuffer(&desc, nullptr, m_paramBuffer.GetAddressOf());

		System::Effect::EffectSettings& settings = Settings();
		settings.Add("Strength", m_strength, 0.0f, 0.5f);
		settings.Add("BlurStrength", m_blurStrength, 0.0f, 10.0f);
		InitSettings("Data/Effect/LensDistortionSphere.csv");
	}

	/// <summary>
	/// 緯度・経度で分割した半径1の球を作る。実際の大きさはSRTのscaleで決まる
	/// </summary>
	void LensDistortionSphere::CreateSphereMesh(int _latitudeSegments, int _longitudeSegments)
	{
		std::vector<VERTEX_3D> vertices;

		for (int lat = 0; lat <= _latitudeSegments; ++lat)
		{
			float v = static_cast<float>(lat) / _latitudeSegments;
			float theta = v * PI;

			for (int lon = 0; lon <= _longitudeSegments; ++lon)
			{
				float u = static_cast<float>(lon) / _longitudeSegments;
				float phi = u * PI * 2.0f;

				//	半径1の球面上の点。中心からの向きがそのまま法線になる
				Vector3 normal(
					std::sinf(theta) * std::cosf(phi),
					std::cosf(theta),
					std::sinf(theta) * std::sinf(phi));

				VERTEX_3D vertex{};
				vertex.Position = normal;
				vertex.Normal = normal;
				vertex.Diffuse = Color(1.0f, 1.0f, 1.0f, 1.0f);
				vertex.TexCoord = Vector2(u, v);
				vertices.push_back(vertex);
			}
		}

		std::vector<unsigned int> indices;
		unsigned int ringVertexCount = static_cast<unsigned int>(_longitudeSegments) + 1;

		for (int lat = 0; lat < _latitudeSegments; ++lat)
		{
			for (int lon = 0; lon < _longitudeSegments; ++lon)
			{
				unsigned int current = static_cast<unsigned int>(lat) * ringVertexCount + static_cast<unsigned int>(lon);
				unsigned int next = current + ringVertexCount;

				indices.push_back(current);
				indices.push_back(next);
				indices.push_back(current + 1);

				indices.push_back(current + 1);
				indices.push_back(next);
				indices.push_back(next + 1);
			}
		}

		m_vertexBuffer.Create(vertices);
		m_indexBuffer.Create(indices);
		m_indexCount = static_cast<unsigned int>(indices.size());
	}

	/// <summary>
	/// 今まさに描かれている画面を、歪ませてサンプリングする元絵として丸ごとコピーする
	/// 手前のオブジェクトも一緒に写り込むが、このエフェクトでは気にしない
	/// スワップチェーンのバックバッファを決め打ちで掴むと、PostProcessが有効な間(描画先がオフスクリーンに
	/// 切り替わっている間)は前フレームの古い絵を掴んでしまうため、今実際に描画先になっているレンダーターゲットから取る
	/// </summary>
	void LensDistortionSphere::CaptureSceneTexture()
	{
		auto* dc = Renderer::GetDeviceContext();

		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> currentRTV;
		dc->OMGetRenderTargets(1, currentRTV.GetAddressOf(), nullptr);

		Microsoft::WRL::ComPtr<ID3D11Resource> currentResource;
		currentRTV->GetResource(currentResource.GetAddressOf());

		Microsoft::WRL::ComPtr<ID3D11Texture2D> sceneTexture;
		currentResource.As(&sceneTexture);

		D3D11_TEXTURE2D_DESC sceneDesc{};
		sceneTexture->GetDesc(&sceneDesc);

		//	画面サイズが変わった(初回も含む)ら、コピー先テクスチャを作り直す
		if (!m_sceneCopyTexture || m_sceneCopyWidth != sceneDesc.Width || m_sceneCopyHeight != sceneDesc.Height)
		{
			D3D11_TEXTURE2D_DESC desc = sceneDesc;
			desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.CPUAccessFlags = 0;
			desc.MiscFlags = 0;

			Renderer::GetDevice()->CreateTexture2D(&desc, nullptr, m_sceneCopyTexture.ReleaseAndGetAddressOf());
			Renderer::GetDevice()->CreateShaderResourceView(m_sceneCopyTexture.Get(), nullptr, m_sceneCopySRV.ReleaseAndGetAddressOf());

			m_sceneCopyWidth = sceneDesc.Width;
			m_sceneCopyHeight = sceneDesc.Height;
		}

		dc->CopyResource(m_sceneCopyTexture.Get(), sceneTexture.Get());
	}

	/// <summary>
	/// 歪みの強さを設定する
	/// </summary>
	void LensDistortionSphere::SetStrength(float _strength)
	{
		m_strength = _strength;
	}

	/// <summary>
	/// ぼかしの強さを設定する
	/// </summary>
	void LensDistortionSphere::SetBlurStrength(float _blurStrength)
	{
		m_blurStrength = _blurStrength;
	}

	void LensDistortionSphere::Update(float _deltaSeconds)
	{
	}

	void LensDistortionSphere::Draw(const Camera& _camera)
	{
		CaptureSceneTexture();

		DistortionParam param{};
		param.ScreenSize = Vector2(static_cast<float>(m_sceneCopyWidth), static_cast<float>(m_sceneCopyHeight));
		param.Strength = m_strength;
		param.BlurStrength = m_blurStrength;

		auto* dc = Renderer::GetDeviceContext();
		dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &param, 0, 0);
		dc->PSSetConstantBuffers(0, 1, m_paramBuffer.GetAddressOf());
		dc->PSSetShaderResources(0, 1, m_sceneCopySRV.GetAddressOf());

		dc->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		m_shader.SetGPU();
		m_vertexBuffer.SetGPU();
		m_indexBuffer.SetGPU();

		SRT srt = GetSRT();
		Matrix4x4 world = Matrix4x4::CreateScale(srt.scale) * Matrix4x4::CreateTranslation(srt.pos);
		Renderer::SetWorldMatrix(&world);

		dc->DrawIndexed(m_indexCount, 0, 0);
	}

	System::Effect::Effect::BlendType LensDistortionSphere::GetBlendType() const
	{
		//	加算合成だと背景と足し合わされてしまうので、そのまま上書きするアルファブレンド(アルファ1)で描く
		return BlendType::Alpha;
	}
}
