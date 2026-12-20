#include"System/SkyDome.h"
#include"System/Renderer.h"
#include"System/imgui/imgui.h"
#include<algorithm>
#include<cmath>
#include<iostream>

namespace System
{
	namespace
	{
		constexpr UINT CONSTANT_SLOT = 12;	//	頂点・ピクセルシェーダの定数バッファ b12

		//	空を貼るドームの分割数(shader/skyDomeVS.hlsl の SLICES・STACKS と揃える)
		constexpr UINT DOME_SLICES = 32;
		constexpr UINT DOME_STACKS = 16;
		constexpr UINT DOME_VERTEX_COUNT = DOME_SLICES * DOME_STACKS * 6;

		constexpr const char* CITY_TEXTURE_PATH = "Asset/Texture/Sky/CitySkyline.png";

		constexpr float SUN_HEIGHT_MIN = 5.0f;	//	太陽の高さの下限(度)。低すぎると影を作れない
		constexpr float SUN_HEIGHT_MAX = 90.0f;	//	太陽の高さの上限(度。真上)

		/// <summary>
		/// 太陽の位置をドラッグで決める図。空を下から見上げた丸で、中心が真上、外周が地平線、上がカメラの前
		/// </summary>
		/// <param name="_heightDeg">太陽の高さ(度)</param>
		/// <param name="_lightYawDeg">光が進む向き(度)。太陽がある方向の反対</param>
		/// <param name="_viewYaw">カメラが向いている向き(ラジアン)</param>
		/// <param name="_sunColor">図に描く太陽の色</param>
		/// <returns>ドラッグで値を変えたらtrue</returns>
		bool DebugDrawSunPositionPad(float& _heightDeg, float& _lightYawDeg, float _viewYaw, const Vector3& _sunColor)
		{
			constexpr float PAD_SIZE = 220.0f;
			constexpr float LABEL_SPACE = 24.0f;	//	丸の外側に、向きの文字を書く余白
			constexpr float SUN_MARK_RADIUS = 8.0f;

			const ImVec2 origin = ImGui::GetCursorScreenPos();
			ImGui::InvisibleButton("SunPad", ImVec2(PAD_SIZE, PAD_SIZE));

			const float radius = PAD_SIZE * 0.5f - LABEL_SPACE;
			const ImVec2 center(origin.x + PAD_SIZE * 0.5f, origin.y + PAD_SIZE * 0.5f);

			//	押している間は、マウスの位置を太陽の位置にする(丸の外へ出ても追従する)
			const bool isDragging = ImGui::IsItemActive();
			if (isDragging)
			{
				const ImVec2 mouse = ImGui::GetIO().MousePos;
				const float x = mouse.x - center.x;
				const float y = mouse.y - center.y;
				const float length = std::sqrt(x * x + y * y);

				_heightDeg = std::clamp(SUN_HEIGHT_MAX * (1.0f - length / radius), SUN_HEIGHT_MIN, SUN_HEIGHT_MAX);

				//	中心(真上)では向きが決まらないので、今のままにする
				if (length > 1.0f)
				{
					const float sunYaw = _viewYaw + std::atan2(x, -y);
					_lightYawDeg = std::remainder(DirectX::XMConvertToDegrees(sunYaw) + 180.0f, 360.0f);
				}
			}

			ImDrawList* drawList = ImGui::GetWindowDrawList();
			const ImU32 lineColor = IM_COL32(255, 255, 255, 70);
			const ImU32 textColor = IM_COL32(255, 255, 255, 200);

			//	空の丸と、高さの目安(外側から 0度・30度・60度)
			drawList->AddCircleFilled(center, radius, IM_COL32(35, 60, 120, 255), 64);
			drawList->AddCircle(center, radius, textColor, 64);
			drawList->AddCircle(center, radius * 2.0f / 3.0f, lineColor, 64);
			drawList->AddCircle(center, radius / 3.0f, lineColor, 64);
			drawList->AddLine(ImVec2(center.x - radius, center.y), ImVec2(center.x + radius, center.y), lineColor);
			drawList->AddLine(ImVec2(center.x, center.y - radius), ImVec2(center.x, center.y + radius), lineColor);

			drawList->AddText(ImVec2(center.x - 18.0f, origin.y), textColor, "Front");
			drawList->AddText(ImVec2(center.x - 18.0f, center.y + radius + 2.0f), textColor, "Back");
			drawList->AddText(ImVec2(origin.x + 6.0f, center.y - 9.0f), textColor, "L");
			drawList->AddText(ImVec2(center.x + radius + 6.0f, center.y - 9.0f), textColor, "R");

			//	太陽の印。高さが高いほど中心に近い
			const float relativeYaw = DirectX::XMConvertToRadians(_lightYawDeg + 180.0f) - _viewYaw;
			const float distance = radius * (SUN_HEIGHT_MAX - _heightDeg) / SUN_HEIGHT_MAX;
			const ImVec2 sun(center.x + std::sin(relativeYaw) * distance, center.y - std::cos(relativeYaw) * distance);

			drawList->AddLine(center, sun, lineColor, 2.0f);
			drawList->AddCircleFilled(sun, SUN_MARK_RADIUS, ImGui::ColorConvertFloat4ToU32(ImVec4(_sunColor.x, _sunColor.y, _sunColor.z, 1.0f)));
			drawList->AddCircle(sun, SUN_MARK_RADIUS + 1.0f, isDragging ? IM_COL32(255, 200, 0, 255) : textColor, 0, 2.0f);

			return isDragging;
		}
	}

	/// <summary>
	/// 空を描くのに使う定数バッファ・ラスタライザ・シェーダを作る
	/// 最初に描くときに1回だけ作り、作成済みなら何もしない
	/// </summary>
	/// <returns>使える状態なら true。作成に失敗したら false</returns>
	bool SkyDome::CreateResources()
	{
		if (m_isReady)
		{
			return true;
		}

		ID3D11Device* device = Renderer::GetDevice();

		D3D11_BUFFER_DESC bufferDesc{};
		bufferDesc.ByteWidth = sizeof(ConstantData);
		bufferDesc.Usage = D3D11_USAGE_DEFAULT;
		bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;

		D3D11_RASTERIZER_DESC rasterizerDesc{};
		rasterizerDesc.FillMode = D3D11_FILL_SOLID;
		rasterizerDesc.CullMode = D3D11_CULL_NONE;
		rasterizerDesc.DepthClipEnable = TRUE;

		if (FAILED(device->CreateBuffer(&bufferDesc, nullptr, m_constantBuffer.ReleaseAndGetAddressOf())) ||
			FAILED(device->CreateRasterizerState(&rasterizerDesc, m_rasterizer.ReleaseAndGetAddressOf())))
		{
			std::cerr << "SkyDome: resource creation failed" << std::endl;
			return false;
		}

		m_skyShader.Create("shader/skyDomeVS.hlsl", "shader/skyDomePS.hlsl");

		m_cityShader.Create("shader/skyDomeVS.hlsl", "shader/skyCityPS.hlsl");
		m_hasCityTexture = m_cityTexture.Load(std::string(CITY_TEXTURE_PATH));

		m_isReady = true;
		return true;
	}

	/// <summary>
	/// カメラを中心にしたドームを描き、ピクセルシェーダで空のグラデーションと太陽を塗ってから、ビル群を重ねる
	/// 深度は書かないので、後から描く物は必ず空の手前になる。画面を描き始めた直後に呼ぶ
	/// 太陽(平行光)が無い・無効なとき、または「Show Sun」がOFFのときは、太陽を描かない
	/// </summary>
	/// <param name="_view">画面を描くカメラのビュー行列</param>
	/// <param name="_projection">画面を描くカメラのプロジェクション行列</param>
	void SkyDome::Draw(const Matrix4x4& _view, const Matrix4x4& _projection)
	{
		if (!CreateResources())
		{
			return;
		}

		ID3D11DeviceContext* context = Renderer::GetDeviceContext();

		D3D11_VIEWPORT viewport{};
		UINT viewportCount = 1;
		context->RSGetViewports(&viewportCount, &viewport);

		ComPtr<ID3D11RasterizerState> rasterizerState;
		context->RSGetState(rasterizerState.GetAddressOf());

		const Matrix4x4 viewProjection = _view * _projection;
		const Vector3 cameraPosition = _view.Invert().Translation();
		const bool hasSun = m_pSun != nullptr && m_pSun->GetEnable();
		const Vector3 toSun = hasSun ? -m_pSun->GetDirection() : Vector3(0.0f, 1.0f, 0.0f);

		ConstantData data{};
		data.invViewProjection = viewProjection.Invert().Transpose();
		data.cameraPosition = Vector4(cameraPosition.x, cameraPosition.y, cameraPosition.z, (hasSun && m_settings.showSun) ? 1.0f : 0.0f);
		data.toSun = Vector4(toSun.x, toSun.y, toSun.z, 0.0f);
		data.viewport = Vector4(viewport.TopLeftX, viewport.TopLeftY, viewport.Width, viewport.Height);

		const Vector3& horizon = m_settings.horizonColor;
		const Vector3& zenith = m_settings.zenithColor;
		const Vector3& sun = m_settings.sunColor;
		data.horizonColor = Vector4(horizon.x, horizon.y, horizon.z, 1.0f);
		data.zenithColor = Vector4(zenith.x, zenith.y, zenith.z, 1.0f);
		data.sunColor = Vector4(sun.x, sun.y, sun.z, std::cos(DirectX::XMConvertToRadians(m_settings.sunRadiusDeg)));
		data.city = Vector4(DirectX::XMConvertToRadians(m_settings.cityHeightDeg), 0.0f, 0.0f, 0.0f);
		data.viewProjection = viewProjection.Transpose();
		context->UpdateSubresource(m_constantBuffer.Get(), 0, nullptr, &data, 0, 0);
		context->VSSetConstantBuffers(CONSTANT_SLOT, 1, m_constantBuffer.GetAddressOf());
		context->PSSetConstantBuffers(CONSTANT_SLOT, 1, m_constantBuffer.GetAddressOf());

		//	空は深度を書かない(後から描く物が、必ず空の手前になる)
		Renderer::SetDepthEnable(false);
		context->RSSetState(m_rasterizer.Get());

		//	頂点バッファを使わずに、カメラを中心にしたドームのポリゴンを描く
		m_skyShader.SetGPU();
		context->IASetInputLayout(nullptr);
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLELIST);
		context->Draw(DOME_VERTEX_COUNT, 0);

		//	空を描き終えてから、その上にビル群を描く
		if (m_hasCityTexture && m_settings.showCity)
		{
			DrawCity();
		}

		Renderer::SetDepthEnable(true);
		context->RSSetState(rasterizerState.Get());
	}

	/// <summary>
	/// 描き終えた空の上に、ビル群の画像を半透明合成で重ねる(画像の透明な所は空がそのまま見える)
	/// 定数バッファ・深度・ラスタライザ・トポロジは、Draw() で空を描いたときの設定をそのまま使う
	/// </summary>
	void SkyDome::DrawCity()
	{
		ID3D11DeviceContext* context = Renderer::GetDeviceContext();

		//	合成の設定は、描き終えたら元に戻す
		ComPtr<ID3D11BlendState> blendState;
		FLOAT blendFactor[4]{};
		UINT sampleMask = 0;
		context->OMGetBlendState(blendState.GetAddressOf(), blendFactor, &sampleMask);
		Renderer::SetBlendState(BS_ALPHABLEND);

		m_cityShader.SetGPU();
		context->IASetInputLayout(nullptr);
		m_cityTexture.SetGPU();	//	ピクセルシェーダの t0
		context->Draw(DOME_VERTEX_COUNT, 0);

		context->OMSetBlendState(blendState.Get(), blendFactor, sampleMask);
	}

	/// <summary>
	/// 影を落とす物の記録(シャドウマップへの深度の描画)を始める
	/// 影が無効、または太陽が無い・無効なときは始めない
	/// </summary>
	/// <param name="_center">影を作る範囲の中心</param>
	/// <returns>始められたら true。true のときだけ、影を落とす物を描いてから EndShadowPass を呼ぶ</returns>
	bool SkyDome::BeginShadowPass(const Vector3& _center)
	{
		if (!m_isShadowEnabled || m_pSun == nullptr || !m_pSun->GetEnable())
		{
			return false;
		}

		return m_shadowMap.Begin(_center, m_pSun->GetDirection());
	}

	/// <summary>
	/// 記録した深度を使って、いまの画面の影になる画素を暗くする。影を受ける物を描き終えた後に呼ぶ
	/// 影が無効、または太陽が無い・無効なときは何もしない
	/// </summary>
	/// <param name="_view">画面を描いたカメラのビュー行列</param>
	/// <param name="_projection">画面を描いたカメラのプロジェクション行列</param>
	void SkyDome::ApplyShadow(const Matrix4x4& _view, const Matrix4x4& _projection)
	{
		if (!m_isShadowEnabled || m_pSun == nullptr || !m_pSun->GetEnable())
		{
			return;
		}

		m_shadowMap.Apply(_view, _projection);
	}

	/// <summary>
	/// 空の色・太陽の向きと見た目・影の調整欄を、いま開いているImGuiのウィンドウに描く
	/// 太陽の高さと向きは、平行光の回転を直接書き換える
	/// </summary>
	/// <param name="_viewDirection">カメラが向いている向き(太陽の位置を決める図の「前」になる)</param>
	void SkyDome::DebugDrawImGui(const Vector3& _viewDirection)
	{
		//	他の調整欄と同じ名前の項目があっても、混ざらないようにする
		ImGui::PushID("SkyDome");

		ImGui::Text("Sky");
		ImGui::ColorEdit3("Horizon Color", &m_settings.horizonColor.x);
		ImGui::ColorEdit3("Zenith Color", &m_settings.zenithColor.x);

		ImGui::Checkbox("Show City", &m_settings.showCity);
		ImGui::SliderFloat("City Height (deg)", &m_settings.cityHeightDeg, 15.0f, 90.0f);

		ImGui::Separator();
		ImGui::Text("Sun");

		//	太陽の向きは平行光の回転そのもの。変えると、物の陰影と影の向きも変わる
		if (m_pSun != nullptr)
		{
			SRT srt = m_pSun->GetSRT();
			float height = DirectX::XMConvertToDegrees(srt.rot.x);
			float direction = DirectX::XMConvertToDegrees(srt.rot.y);

			ImGui::Text("Drag the sun (center = overhead, edge = horizon)");
			const float viewYaw = std::atan2(_viewDirection.x, _viewDirection.z);
			bool changed = DebugDrawSunPositionPad(height, direction, viewYaw, m_settings.sunColor);

			//	数値でも指定できる
			changed |= ImGui::SliderFloat("Sun Height (deg)", &height, SUN_HEIGHT_MIN, SUN_HEIGHT_MAX);
			changed |= ImGui::SliderFloat("Light Direction (deg)", &direction, -180.0f, 180.0f);
			if (changed)
			{
				srt.rot.x = DirectX::XMConvertToRadians(height);
				srt.rot.y = DirectX::XMConvertToRadians(direction);
				m_pSun->SetSRT(srt);
			}

			//	物を照らす光の色(色の明るさが光の強さになる)
			Color lightColor = m_pSun->GetDiffuse();
			if (ImGui::ColorEdit3("Light Color", &lightColor.x))
			{
				m_pSun->SetDiffuse(lightColor);
			}
		}

		ImGui::Checkbox("Show Sun", &m_settings.showSun);
		ImGui::ColorEdit3("Sun Disc Color", &m_settings.sunColor.x);
		ImGui::SliderFloat("Sun Size (deg)", &m_settings.sunRadiusDeg, 0.5f, 15.0f);

		ImGui::Separator();
		ImGui::Text("Shadow");

		Shadow::ShadowMap::Settings& shadow = m_shadowMap.GetSettings();
		ImGui::Checkbox("Shadow Map", &m_isShadowEnabled);
		ImGui::ColorEdit3("Shadow Color", &shadow.color.x);
		ImGui::SliderFloat("Edge Softness", &shadow.edgeSoftness, 0.01f, 0.5f);
		ImGui::SliderFloat("Area Size", &shadow.areaSize, 100.0f, 1500.0f);
		ImGui::SliderFloat("Depth Bias", &shadow.depthBias, 0.0f, 3.0f);

		ImGui::Separator();

		//	空と影の値を初期値に戻す(太陽の向きと光の色は「Reset to start」で戻る)
		if (ImGui::Button("Reset Colors and Shadow"))
		{
			m_settings = Settings{};
			shadow = Shadow::ShadowMap::Settings{};
		}

		ImGui::PopID();
	}
}
