#include "Scene/LoadScene.h"
#include <cmath>
#include "System/Renderer.h"
#include "System/Transform.h"
#include "Application.h"

namespace Scenes
{
	namespace
	{
		//	1x1の板を、左上を原点とした画面座標の(中心 x, y)・大きさ(width, height)で描く
		void DrawRect(Sprite& _sprite, float _x, float _y, float _width, float _height)
		{
			SRT srt;
			srt.scale = Vector3(_width, _height, 1.0f);
			srt.rot = Vector3(0.0f, 0.0f, 0.0f);
			srt.pos = Vector3(_x, _y, 0.0f);
			_sprite.Draw(srt.GetMatrix());	//	2D用の射影もここで設定される
		}
	}

	void LoadScene::Init()
	{
		m_shader.Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");

		//	板は1x1で作り、描くときに大きさを決める
		m_background = std::make_unique<Sprite>(1, 1, BACKGROUND_PATH);
		m_background->SetShader(&m_shader);
		m_bar = std::make_unique<Sprite>(1, 1, BAR_PATH);
		m_bar->SetShader(&m_shader);
	}

	void LoadScene::Uninit()
	{
		m_background.reset();
		m_bar.reset();
	}

	void LoadScene::Enter()
	{
		m_time = 0.0f;
	}

	void LoadScene::Update(float _deltaTime)
	{
		m_time += _deltaTime;
	}

	void LoadScene::Draw()
	{
		if (!m_background || !m_bar)
		{
			return;
		}

		const float width = static_cast<float>(Application::GetWidth());
		const float height = static_cast<float>(Application::GetHeight());
		const float scaleX = width / 1280.0f;
		const float scaleY = height / 720.0f;

		//	描いている途中で、読み込み側が描画の設定を書き換えないように、終わるまで待たせる
		Renderer::LockContext();

		//	2D用の状態(深度を使わない)にして描き、3D用の状態に戻す
		Renderer::SetDepthEnable(false);
		Renderer::SetBlendState(BS_ALPHABLEND);

		DrawRect(*m_background, width * 0.5f, height * 0.5f, width, height);

		//	バーを左右に往復させる(画面が止まっていないことが分かるように)
		const float t = 0.5f - 0.5f * std::cos(m_time * BAR_SPEED);	//	0〜1
		const float barX = BAR_LEFT + BAR_WIDTH * 0.5f + (BAR_RIGHT - BAR_LEFT - BAR_WIDTH) * t;
		DrawRect(*m_bar, barX * scaleX, BAR_Y * scaleY, BAR_WIDTH * scaleX, BAR_HEIGHT * scaleY);

		Renderer::SetDepthEnable(true);

		Renderer::UnlockContext();
	}
}
