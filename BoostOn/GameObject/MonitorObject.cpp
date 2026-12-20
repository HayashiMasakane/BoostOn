#include"GameObject/MonitorObject.h"
#include"System/Renderer.h"
#include"System/imgui/imgui.h"
#include<vector>

namespace GameObjects
{
	/// <summary>
	/// 画面の大きさを16:9(80x45)にして、シェーダーと板を作る
	/// </summary>
	void MonitorObject::OnInit()
	{
		SRT srt = GetSRT();
		srt.scale = Vector3(80.0f, 45.0f, 1.0f);
		SetSRT(srt);

		m_shader = Shader::Load("shader/unlitTextureVS.hlsl", "shader/monitorPS.hlsl");

		//	中心が原点の1x1の板。頂点順は左上・右上・左下・右下
		std::vector<VERTEX_3D> vertices(4);
		vertices[0].Position = Vector3(-0.5f, 0.5f, 0.0f);
		vertices[1].Position = Vector3(0.5f, 0.5f, 0.0f);
		vertices[2].Position = Vector3(-0.5f, -0.5f, 0.0f);
		vertices[3].Position = Vector3(0.5f, -0.5f, 0.0f);
		vertices[0].TexCoord = Vector2(0.0f, 0.0f);
		vertices[1].TexCoord = Vector2(1.0f, 0.0f);
		vertices[2].TexCoord = Vector2(0.0f, 1.0f);
		vertices[3].TexCoord = Vector2(1.0f, 1.0f);
		m_vertexBuffer.Create(vertices);

		std::vector<unsigned int> indices = { 0, 1, 2, 3 };
		m_indexBuffer.Create(indices);
	}

	/// <summary>
	/// 絵の持ち主はシーンなので、ここではポインタを外すだけ
	/// </summary>
	void MonitorObject::OnUninit()
	{
		//	共有しているシェーダを手放す(他に使っているオブジェクトがいれば残り、最後の1つなら解放される)
		m_shader.reset();
		m_pSource = nullptr;
	}

	/// <summary>
	/// 動きが無いので、何もしない
	/// </summary>
	void MonitorObject::OnUpdate(const std::uint64_t& _deltaTime)
	{

	}

	/// <summary>
	/// 渡された絵を板に貼って描く。絵が指定されていなければ真っ黒になる
	/// </summary>
	void MonitorObject::OnDraw()
	{
		//	撮影中は何も描かない(撮っている絵を、その絵自身には貼れないため。モニターは撮った絵に映らない)
		if (System::OffscreenSystem::IsCapturing())
		{
			return;
		}

		ID3D11DeviceContext* context = Renderer::GetDeviceContext();

		//	板の位置・向き・大きさを渡す
		Matrix4x4 world = GetSRT().GetMatrix();
		Renderer::SetWorldMatrix(&world);

		//	4頂点を三角形2枚として描く設定
		context->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
		m_shader->SetGPU();
		m_vertexBuffer.SetGPU();
		m_indexBuffer.SetGPU();

		//	貼る絵をピクセルシェーダーの t0 に設定する
		ID3D11ShaderResourceView* srv = (m_isOn && m_pSource != nullptr) ? m_pSource->GetSRV() : nullptr;
		context->PSSetShaderResources(0, 1, &srv);

		context->DrawIndexed(4, 0, 0);

		//	次のフレームで描画先にするので、外しておく
		ID3D11ShaderResourceView* nullSrv = nullptr;
		context->PSSetShaderResources(0, 1, &nullSrv);
	}

	/// <summary>
	/// 保存した専用設定を反映する。知らない名前は Surveillance にする
	/// </summary>
	void MonitorObject::SetExtraValues(const std::vector<std::string>& _values)
	{
		if (!_values.empty())
		{
			m_cameraName = (_values[0] == SUB_CAMERA_LOOK_AHEAD) ? SUB_CAMERA_LOOK_AHEAD : SUB_CAMERA_SURVEILLANCE;
		}
	}

	void MonitorObject::DebugDrawTuningUI()
	{
		int index = (m_cameraName == SUB_CAMERA_LOOK_AHEAD) ? 1 : 0;
		if (ImGui::Combo("Camera", &index, "Surveillance\0LookAhead\0"))
		{
			m_cameraName = (index == 1) ? SUB_CAMERA_LOOK_AHEAD : SUB_CAMERA_SURVEILLANCE;
		}
	}

	/// <summary>
	/// 種類名を返す
	/// </summary>
	std::string MonitorObject::GetTypeName() const
	{
		return "MonitorObject";
	}
}
