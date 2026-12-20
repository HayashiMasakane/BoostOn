#include "System/BillboardQuad.h"
#include "System/Camera.h"
#include "System/Renderer.h"
#include <algorithm>
#include <cmath>

namespace System
{
	namespace Effect
	{
		/// <summary>
		/// シェーダー・マテリアル・板ポリゴンを用意する。テクスチャはSetTexturePixels()で別に作る
		/// 頂点順はSpriteと同じ時計回り(左上・右上・左下・右下)
		/// </summary>
		BillboardQuad::BillboardQuad()
		{
			m_shader.Create("shader/unlitTextureVS.hlsl", "shader/unlitTexturePS.hlsl");

			MATERIAL mtrl;
			mtrl.Ambient = Color(0, 0, 0, 0);
			mtrl.Diffuse = Color(1, 1, 1, 1);
			mtrl.Emission = Color(0, 0, 0, 0);
			mtrl.Specular = Color(0, 0, 0, 0);
			mtrl.Shiness = 0;
			mtrl.TextureEnable = TRUE;
			m_material.Create(mtrl);

			std::vector<VERTEX_3D> vertices(4);

			vertices[0].Position = Vector3(-0.5f, 0.5f, 0.0f);
			vertices[1].Position = Vector3(0.5f, 0.5f, 0.0f);
			vertices[2].Position = Vector3(-0.5f, -0.5f, 0.0f);
			vertices[3].Position = Vector3(0.5f, -0.5f, 0.0f);

			Vector2 uv[4] = { Vector2(0, 0), Vector2(1, 0), Vector2(0, 1), Vector2(1, 1) };

			for (int i = 0; i < 4; ++i)
			{
				vertices[i].Diffuse = Color(1, 1, 1, 1);
				vertices[i].TexCoord = uv[i];
			}

			m_vertexBuffer.Create(vertices);

			std::vector<unsigned int> indices = { 0, 1, 2, 3 };
			m_indexBuffer.Create(indices);
		}

		/// <summary>
		/// ビュー行列の回転部分の逆(転置)を返す
		/// </summary>
		Matrix4x4 BillboardQuad::CreateBillboardMatrix(const Camera& _camera)
		{
			Matrix4x4 billboard = _camera.GetViewMatrix();
			billboard._41 = 0.0f;
			billboard._42 = 0.0f;
			billboard._43 = 0.0f;

			return billboard.Transpose();
		}

		/// <summary>
		/// RGBAの画像データからテクスチャを作る
		/// </summary>
		/// <param name="_rgba">RGBA各8bitの画素を、左上から右へ・上から下へ並べたもの。_size*_size*4バイト</param>
		/// <param name="_size">一辺のピクセル数</param>
		void BillboardQuad::SetTexturePixels(const std::vector<unsigned char>& _rgba, int _size)
		{
			D3D11_TEXTURE2D_DESC desc{};
			desc.Width = _size;
			desc.Height = _size;
			desc.MipLevels = 1;
			desc.ArraySize = 1;
			desc.Format = DXGI_FORMAT_R8G8B8A8_UNORM;
			desc.SampleDesc.Count = 1;
			desc.Usage = D3D11_USAGE_DEFAULT;
			desc.BindFlags = D3D11_BIND_SHADER_RESOURCE;

			D3D11_SUBRESOURCE_DATA subResource{};
			subResource.pSysMem = _rgba.data();
			subResource.SysMemPitch = _size * 4;

			ID3D11Device* pDevice = Renderer::GetDevice();

			ComPtr<ID3D11Texture2D> texture;
			pDevice->CreateTexture2D(&desc, &subResource, texture.GetAddressOf());

			ComPtr<ID3D11ShaderResourceView> srv;
			pDevice->CreateShaderResourceView(texture.Get(), nullptr, srv.GetAddressOf());

			m_texture.SetSRV(srv.Get());
		}

		/// <summary>
		/// 画像ファイルを読み込んでテクスチャにする
		/// </summary>
		/// <param name="_path">画像ファイルのパス(png/jpg等)</param>
		/// <returns>読み込みに成功したらtrue</returns>
		bool BillboardQuad::LoadTexture(const std::string& _path)
		{
			return m_texture.Load(_path);
		}

		/// <summary>
		/// 板・シェーダー・テクスチャをGPUへセットする
		/// </summary>
		void BillboardQuad::Begin()
		{
			ID3D11DeviceContext* pContext = Renderer::GetDeviceContext();
			pContext->IASetPrimitiveTopology(D3D11_PRIMITIVE_TOPOLOGY_TRIANGLESTRIP);
			m_shader.SetGPU();
			m_vertexBuffer.SetGPU();
			m_indexBuffer.SetGPU();
			m_texture.SetGPU();
		}

		/// <summary>
		/// 板にかける色をマテリアルへセットする
		/// </summary>
		void BillboardQuad::SetDiffuse(const Color& _color)
		{
			MATERIAL mtrl;
			mtrl.Ambient = Color(0, 0, 0, 0);
			mtrl.Diffuse = _color;
			mtrl.Emission = Color(0, 0, 0, 0);
			mtrl.Specular = Color(0, 0, 0, 0);
			mtrl.Shiness = 0;
			mtrl.TextureEnable = TRUE;
			m_material.SetMaterial(mtrl);
		}

		/// <summary>
		/// 板を1枚描く
		/// </summary>
		/// <param name="_billboard">カメラの方を向ける回転行列(CreateBillboardMatrix()の結果)</param>
		/// <param name="_pos">ワールド上の位置</param>
		/// <param name="_size">板の一辺の長さ</param>
		/// <param name="_roll">カメラの向きを軸にした回転(ラジアン)</param>
		/// <param name="_color">板にかける色(アルファは濃さ)</param>
		void BillboardQuad::Draw(const Matrix4x4& _billboard, const Vector3& _pos, float _size, float _roll, const Color& _color)
		{
			Matrix4x4 world = Matrix4x4::CreateScale(_size) * Matrix4x4::CreateRotationZ(_roll) * _billboard * Matrix4x4::CreateTranslation(_pos);
			Renderer::SetWorldMatrix(&world);

			SetDiffuse(_color);

			Renderer::GetDeviceContext()->DrawIndexed(4, 0, 0);
		}

		/// <summary>
		/// 板を線のように引き伸ばして1枚描く
		/// 線の先端と尾をカメラ空間へ写して遠近を考えた画面上の向きと長さを求め、カメラに近い方の奥行きの面に、カメラの方を向けた板を置く
		/// カメラの奥や手前へ伸びる線は、画面上では先端から放射状に伸びる線として見える
		/// </summary>
		/// <param name="_camera">描画に使うカメラ</param>
		/// <param name="_head">線の先端(テクスチャの右端)のワールド上の位置</param>
		/// <param name="_direction">先端が進む向き(ワールドの単位ベクトル)。線は先端から見てこの逆向きへ伸びる</param>
		/// <param name="_length">線のワールド上での長さ</param>
		/// <param name="_width">線の太さ</param>
		/// <param name="_color">板にかける色(アルファは濃さ)</param>
		void BillboardQuad::DrawStretched(const Camera& _camera, const Vector3& _head, const Vector3& _direction, float _length, float _width, const Color& _color)
		{
			//	これより手前の点は描かない(カメラの真横や後ろは、遠近の計算ができない)
			constexpr float nearDepth = 0.5f;

			Matrix4x4 view = _camera.GetViewMatrix();
			Vector3 viewHead = Vector3::Transform(_head, view);
			if (viewHead.z < nearDepth)
			{
				return;
			}

			//	尾がカメラの手前(近く)に入り込む場合は、近くの面で線を切る
			Vector3 viewTail = Vector3::Transform(_head - _direction * _length, view);
			if (viewTail.z < nearDepth)
			{
				viewTail = Vector3::Lerp(viewHead, viewTail, (nearDepth - viewHead.z) / (viewTail.z - viewHead.z));
			}

			//	板は先端と尾のうちカメラに近い方の奥行きに置く
			//	遠い方(先端)の奥行きに置くと、上から見下ろしたときに板の下側が地面に埋まって切れてしまう
			float planeDepth = (std::min)(viewHead.z, viewTail.z);

			//	先端と尾を、画面上の同じ位置に見える点として、板の面の上に写す
			float headX = viewHead.x / viewHead.z * planeDepth;
			float headY = viewHead.y / viewHead.z * planeDepth;
			float tailX = viewTail.x / viewTail.z * planeDepth;
			float tailY = viewTail.y / viewTail.z * planeDepth;

			float offsetX = tailX - headX;
			float offsetY = tailY - headY;

			float screenLength = std::sqrtf(offsetX * offsetX + offsetY * offsetY);

			//	カメラの正面へ向かう線は点にしかならない。向きが決まらないので、太さの分だけの丸い点にする
			float roll = 0.0f;
			if (screenLength > 0.0001f)
			{
				roll = std::atan2f(-offsetY, -offsetX);
			}

			//	板を手前に置いた分、画面上での太さが変わらないよう太さも縮める
			float width = _width * planeDepth / viewHead.z;
			float length = (std::max)(screenLength, width);

			//	板の中心は、先端と尾の真ん中に置く。カメラ空間の位置をワールドへ戻す
			Vector3 viewCenter((headX + tailX) * 0.5f, (headY + tailY) * 0.5f, planeDepth);
			Vector3 center = Vector3::Transform(viewCenter, view.Invert());

			Matrix4x4 world = Matrix4x4::CreateScale(length, width, 1.0f) * Matrix4x4::CreateRotationZ(roll) * CreateBillboardMatrix(_camera) * Matrix4x4::CreateTranslation(center);
			Renderer::SetWorldMatrix(&world);

			SetDiffuse(_color);

			Renderer::GetDeviceContext()->DrawIndexed(4, 0, 0);
		}
	}
}
