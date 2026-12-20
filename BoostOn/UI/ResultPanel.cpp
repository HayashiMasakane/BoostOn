#include "UI/ResultPanel.h"
#include "System/Renderer.h"
#include <cmath>
#include <cstdint>

namespace UIs
{
	void ResultPanel::OnInit()
	{

	}

	void ResultPanel::OnUninit()
	{
		m_texts.clear();
		m_background.reset();
	}

	void ResultPanel::OnUpdate(const std::uint64_t& _deltaTime)
	{

	}

	void ResultPanel::OnDraw()
	{
		if (m_background)
		{
			SRT srt = GetScreenSRT();
			srt.scale.x *= PANEL_WIDTH;
			srt.scale.y *= PANEL_HEIGHT;

			//	板の中心を原点にしてから、拡大・移動する
			m_background->Draw(Matrix4x4::CreateTranslation(-0.5f, -0.5f, 0.0f) * srt.GetMatrix());
		}

		for (auto& text : m_texts)
		{
			text->Draw();
		}
	}

	void ResultPanel::Show(Scenes::EndReason _reason, const Scenes::DriftResult& _result)
	{
		using Scenes::DriftResult;

		m_texts.clear();
		CreateBackground();

		//	見出し(終了した理由)
		std::wstring headline = L"RESULT";
		Color headlineColor(1.0f, 1.0f, 1.0f, 1.0f);
		switch (_reason)
		{
		case Scenes::EndReason::Goal:
			headline = L"GOAL!";
			headlineColor = Color(1.0f, 0.85f, 0.3f, 1.0f);
			break;
		case Scenes::EndReason::Crash:
			headline = L"CRASH";
			headlineColor = Color(1.0f, 0.45f, 0.35f, 1.0f);
			break;
		case Scenes::EndReason::TimeUp:
			headline = L"TIME UP";
			headlineColor = Color(0.55f, 0.8f, 1.0f, 1.0f);
			break;
		default:
			break;
		}

		//	列の横の位置(パネルの中心からのずれ)
		const float labelX = -260.0f;
		const float countX = 80.0f;
		const float speedX = 300.0f;

		AddText(headline, 72, 0.0f, -260.0f, headlineColor);
		AddText(L"ドリフトを解除したときの壁との距離", 34, 0.0f, -170.0f);

		AddText(L"壁との距離", 28, labelX, -90.0f);
		AddText(L"回数", 28, countX, -90.0f);
		AddText(L"平均速度", 28, speedX, -90.0f);

		const std::wstring nearLimit = std::to_wstring(static_cast<int>(DriftResult::NEAR_LIMIT));
		const std::wstring farLimit = std::to_wstring(static_cast<int>(DriftResult::FAR_LIMIT));

		//	1行分の表示内容(DriftResult::Range の順)
		struct Row
		{
			std::wstring label;
			Color color;
		};
		const Row rows[DriftResult::RANGE_COUNT] =
		{
			{ L"近い（" + nearLimit + L"未満）",                   Color(1.0f, 0.45f, 0.35f, 1.0f) },
			{ L"中間（" + nearLimit + L"〜" + farLimit + L"）",    Color(1.0f, 0.85f, 0.3f, 1.0f) },
			{ L"遠い（" + farLimit + L"以上）",                    Color(0.55f, 0.8f, 1.0f, 1.0f) },
		};

		for (int i = 0; i < DriftResult::RANGE_COUNT; i++)
		{
			const DriftResult::Range range = static_cast<DriftResult::Range>(i);
			const float y = -20.0f + 70.0f * static_cast<float>(i);

			//	一度も解除していない範囲の速度は「-」
			const std::wstring speed = (_result.GetCount(range) > 0)
				? std::to_wstring(std::lround(_result.GetAverageSpeed(range)))
				: std::wstring(L"-");

			AddText(rows[i].label, 40, labelX, y, rows[i].color);
			AddText(std::to_wstring(_result.GetCount(range)) + L"回", 40, countX, y, rows[i].color);
			AddText(speed, 40, speedX, y, rows[i].color);
		}

		AddText(L"ドリフト解除の合計  " + std::to_wstring(_result.GetTotalCount()) + L"回", 32, 0.0f, 200.0f);
		AddText(L"SPACEキーでタイトルへ", 26, 0.0f, 290.0f);
	}

	void ResultPanel::CreateBackground()
	{
		m_background.reset();

		const std::uint32_t white = 0xFFFFFFFF;

		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = 1;
		desc.Height = 1;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		D3D11_SUBRESOURCE_DATA data{};
		data.pSysMem = &white;
		data.SysMemPitch = sizeof(white);

		Microsoft::WRL::ComPtr<ID3D11Texture2D> pTexture;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pSrv;
		if (FAILED(Renderer::GetDevice()->CreateTexture2D(&desc, &data, pTexture.GetAddressOf())) ||
			FAILED(Renderer::GetDevice()->CreateShaderResourceView(pTexture.Get(), nullptr, pSrv.GetAddressOf())))
		{
			return;
		}

		//	1x1の板(左上が原点)を作り、描くときにパネルの大きさへ拡大する
		m_background = std::make_unique<Sprite>();
		m_background->Init(1, 1);
		m_background->SetTextureSRV(pSrv.Get());	//	Sprite側が参照を持つ

		//	黒の半透明
		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(0.0f, 0.0f, 0.0f, PANEL_OPACITY);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = TRUE;
		m_background->ModifyMtrl(mtrl);
	}

	void ResultPanel::AddText(const std::wstring& _text, int _fontHeight, float _x, float _y, const Color& _color)
	{
		std::unique_ptr<Text> text = std::make_unique<Text>();
		text->Init();
		text->SetText(_text, _fontHeight);
		text->SetColor(_color);

		const Vector3 center = GetSRT().pos;
		SRT srt;
		srt.pos = Vector3(center.x + _x, center.y + _y, 0.0f);
		text->SetSRT(srt);

		m_texts.push_back(std::move(text));
	}
}
