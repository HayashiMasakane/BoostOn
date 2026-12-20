#include "Scene/ScreenFade.h"
#include "System/Renderer.h"
#include "System/Transform.h"
#include "Application.h"

namespace Scenes
{
	void ScreenFade::Init()
	{
		//	unlitTexturePS は薄い画素を捨てる(濃さ0.1未満が描けない)ので、フェード専用のシェーダーを使う
		m_shader.Create("shader/unlitTextureVS.hlsl", "shader/fadePS.hlsl");

		//	板は1x1で作り、描くときに画面の大きさにする
		m_panel = std::make_unique<Sprite>(1, 1, TEXTURE_PATH);
		m_panel->SetShader(&m_shader);
	}

	void ScreenFade::Uninit()
	{
		m_panel.reset();
	}

	void ScreenFade::Draw(float _alpha)
	{
		if (!m_panel || _alpha <= 0.0f)
		{
			return;
		}

		const float width = static_cast<float>(Application::GetWidth());
		const float height = static_cast<float>(Application::GetHeight());

		SRT srt;
		srt.scale = Vector3(width, height, 1.0f);
		srt.rot = Vector3(0.0f, 0.0f, 0.0f);
		srt.pos = Vector3(width * 0.5f, height * 0.5f, 0.0f);

		MATERIAL material{};
		material.Diffuse = Color(0.0f, 0.0f, 0.0f, _alpha);

		//	描いている途中で、読み込み側が描画の設定を書き換えないように、終わるまで待たせる
		Renderer::LockContext();

		Renderer::SetDepthEnable(false);
		Renderer::SetBlendState(BS_ALPHABLEND);

		m_panel->ModifyMtrl(material);
		m_panel->Draw(srt.GetMatrix());

		Renderer::SetDepthEnable(true);

		Renderer::UnlockContext();
	}
}
