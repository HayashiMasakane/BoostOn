#include "UI/Text.h"
#include "System/Renderer.h"
#include <vector>
#include <cstdint>

#pragma comment(lib, "gdi32.lib")

namespace UIs
{
	namespace
	{
		constexpr const wchar_t* FONT_NAME = L"Meiryo";
		constexpr int PADDING = 4;	//	文字の周りの余白(端が欠けないように)

		/// <summary>
		/// 文字をGDIで描いて、白い文字(不透明度が文字の形)のRGBA画像にする
		/// </summary>
		bool RasterizeText(const std::wstring& _text, int _fontHeight, std::vector<std::uint32_t>& _outPixels, int& _outWidth, int& _outHeight)
		{
			HDC dc = CreateCompatibleDC(nullptr);
			if (dc == nullptr)
			{
				return false;
			}

			HFONT font = CreateFontW(-_fontHeight, 0, 0, 0, FW_BOLD, FALSE, FALSE, FALSE, DEFAULT_CHARSET,
				OUT_DEFAULT_PRECIS, CLIP_DEFAULT_PRECIS, ANTIALIASED_QUALITY, DEFAULT_PITCH | FF_DONTCARE, FONT_NAME);
			HGDIOBJ oldFont = SelectObject(dc, font);

			SIZE textSize{};
			GetTextExtentPoint32W(dc, _text.c_str(), static_cast<int>(_text.size()), &textSize);

			//	大きさは偶数にする(中心を合わせたときに、半端なピクセルになって文字がぼやけないように)
			const int width = (textSize.cx + PADDING * 2 + 1) & ~1;
			const int height = (textSize.cy + PADDING * 2 + 1) & ~1;

			BITMAPINFO info{};
			info.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
			info.bmiHeader.biWidth = width;
			info.bmiHeader.biHeight = -height;	//	負の値で、上の行から並ぶ
			info.bmiHeader.biPlanes = 1;
			info.bmiHeader.biBitCount = 32;
			info.bmiHeader.biCompression = BI_RGB;

			void* pBits = nullptr;
			HBITMAP bitmap = CreateDIBSection(dc, &info, DIB_RGB_COLORS, &pBits, nullptr, 0);
			const bool isCreated = (bitmap != nullptr && pBits != nullptr);

			if (isCreated)
			{
				//	作った直後の画像は黒。そこへ白で描くと、明るさがそのまま文字の濃さになる
				HGDIOBJ oldBitmap = SelectObject(dc, bitmap);
				SetBkMode(dc, TRANSPARENT);
				SetTextColor(dc, RGB(255, 255, 255));
				TextOutW(dc, PADDING, PADDING, _text.c_str(), static_cast<int>(_text.size()));
				GdiFlush();

				const std::uint32_t* pSource = static_cast<const std::uint32_t*>(pBits);
				_outPixels.resize(static_cast<size_t>(width) * height);
				for (size_t i = 0; i < _outPixels.size(); i++)
				{
					const std::uint32_t alpha = pSource[i] & 0xFF;
					_outPixels[i] = (alpha << 24) | 0x00FFFFFF;
				}
				_outWidth = width;
				_outHeight = height;

				SelectObject(dc, oldBitmap);
			}

			if (bitmap != nullptr)
			{
				DeleteObject(bitmap);
			}
			SelectObject(dc, oldFont);
			DeleteObject(font);
			DeleteDC(dc);
			return isCreated;
		}
	}

	void Text::OnInit()
	{

	}

	void Text::OnUninit()
	{
		m_sprite.reset();
	}

	void Text::OnUpdate(const std::uint64_t& _deltaTime)
	{

	}

	void Text::SetText(const std::wstring& _text, int _fontHeight)
	{
		m_sprite.reset();

		std::vector<std::uint32_t> pixels;
		if (_text.empty() || !RasterizeText(_text, _fontHeight, pixels, m_width, m_height))
		{
			return;
		}

		D3D11_TEXTURE2D_DESC desc{};
		desc.Width = m_width;
		desc.Height = m_height;
		desc.MipLevels = 1;
		desc.ArraySize = 1;
		desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
		desc.SampleDesc.Count = 1;
		desc.Usage = D3D11_USAGE_IMMUTABLE;
		desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

		D3D11_SUBRESOURCE_DATA data{};
		data.pSysMem = pixels.data();
		data.SysMemPitch = m_width * 4;

		Microsoft::WRL::ComPtr<ID3D11Texture2D> pTexture;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> pSrv;
		if (FAILED(Renderer::GetDevice()->CreateTexture2D(&desc, &data, pTexture.GetAddressOf())) ||
			FAILED(Renderer::GetDevice()->CreateShaderResourceView(pTexture.Get(), nullptr, pSrv.GetAddressOf())))
		{
			return;
		}

		//	1x1の板(左上が原点)を作り、描くときに文字の大きさへ拡大する
		m_sprite = std::make_unique<Sprite>();
		m_sprite->Init(1, 1);
		m_sprite->SetTextureSRV(pSrv.Get());	//	Sprite側が参照を持つ
	}

	void Text::OnDraw()
	{
		if (!m_sprite)
		{
			return;
		}

		//	背景が明るくても読めるように、黒い影を先に描く
		DrawSprite(Color(0.0f, 0.0f, 0.0f, m_color.w * 0.8f), SHADOW_OFFSET);
		DrawSprite(m_color, 0.0f);
	}

	void Text::DrawSprite(const Color& _color, float _offset)
	{
		MATERIAL mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = _color;
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = TRUE;
		m_sprite->ModifyMtrl(mtrl);

		SRT srt = GetScreenSRT();
		srt.scale.x *= static_cast<float>(m_width);
		srt.scale.y *= static_cast<float>(m_height);
		srt.pos.x += _offset;
		srt.pos.y += _offset;

		//	板の中心を原点にしてから、拡大・移動する
		m_sprite->Draw(Matrix4x4::CreateTranslation(-0.5f, -0.5f, 0.0f) * srt.GetMatrix());
	}
}
