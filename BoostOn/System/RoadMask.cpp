#include "System/RoadMask.h"
#include <algorithm>
#include <cmath>
#include <cstring>
#include <iostream>
#include "System/Renderer.h"

namespace System
{
	namespace
	{
		//	シェーダー(groundRoadBase.hlsli の RoadMaskBuffer)と同じ並び
		struct RoadMaskConstants
		{
			float minX = 0.0f;			//	範囲の最小のワールドX(マスの左の縁)
			float minZ = 0.0f;			//	範囲の最小のワールドZ(マスの下の縁)
			float invCellSize = 0.0f;	//	1 / マスの大きさ
			float enable = 0.0f;		//	1 なら道路マスクを使う
		};

		//	点 (px, pz) から線分 (ax, az)-(bx, bz) までの距離
		float DistanceToSegment(float _px, float _pz, float _ax, float _az, float _bx, float _bz)
		{
			const float abx = _bx - _ax;
			const float abz = _bz - _az;
			const float lengthSquared = abx * abx + abz * abz;
			float t = 0.0f;
			if (lengthSquared > 1.0e-6f)
			{
				t = ((_px - _ax) * abx + (_pz - _az) * abz) / lengthSquared;
				t = (std::max)(0.0f, (std::min)(1.0f, t));
			}
			const float dx = _px - (_ax + abx * t);
			const float dz = _pz - (_az + abz * t);
			return std::sqrt(dx * dx + dz * dz);
		}

		//	線分 a-b を、太さ LINE_HALF_WIDTH x 2 の線として、_buffer(LINE_TEXTURE_SIZE 四方、最小の角が (_minX, _minZ))に焼く
		//	画素には、線のかかり具合(0〜1)を入れる。重なる所は大きい方
		void DrawSegment(std::vector<unsigned char>& _buffer, float _minX, float _minZ, const Vector3& _a, const Vector3& _b)
		{
			const float texel = RoadMask::LINE_TEXEL_SIZE;
			const float reach = RoadMask::LINE_HALF_WIDTH + texel;	//	線の縁から、かかり具合が0になるまで
			const int size = RoadMask::LINE_TEXTURE_SIZE;

			const int x0 = (std::max)(0, static_cast<int>(std::floor((((std::min)(_a.x, _b.x) - reach) - _minX) / texel)));
			const int x1 = (std::min)(size - 1, static_cast<int>(std::ceil((((std::max)(_a.x, _b.x) + reach) - _minX) / texel)));
			const int z0 = (std::max)(0, static_cast<int>(std::floor((((std::min)(_a.z, _b.z) - reach) - _minZ) / texel)));
			const int z1 = (std::min)(size - 1, static_cast<int>(std::ceil((((std::max)(_a.z, _b.z) + reach) - _minZ) / texel)));

			for (int ty = z0; ty <= z1; ++ty)
			{
				const float worldZ = _minZ + (ty + 0.5f) * texel;	//	画素の中心のワールド座標
				for (int tx = x0; tx <= x1; ++tx)
				{
					const float worldX = _minX + (tx + 0.5f) * texel;
					const float d = DistanceToSegment(worldX, worldZ, _a.x, _a.z, _b.x, _b.z);
					const float coverage = (std::max)(0.0f, (std::min)(1.0f, (RoadMask::LINE_HALF_WIDTH + texel * 0.5f - d) / texel));
					const unsigned char value = static_cast<unsigned char>(coverage * 255.0f + 0.5f);
					unsigned char& pixel = _buffer[static_cast<size_t>(ty) * size + tx];
					pixel = (std::max)(pixel, value);
				}
			}
		}

		//	DYNAMICなR8テクスチャとそのSRVを作る
		bool CreateDynamicTexture(ID3D11Device* _pDevice, int _size, Microsoft::WRL::ComPtr<ID3D11Texture2D>& _texture, Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& _srv)
		{
			D3D11_TEXTURE2D_DESC textureDesc = {};
			textureDesc.Width = _size;
			textureDesc.Height = _size;
			textureDesc.MipLevels = 1;
			textureDesc.ArraySize = 1;
			textureDesc.Format = DXGI_FORMAT_R8_UNORM;
			textureDesc.SampleDesc.Count = 1;
			textureDesc.Usage = D3D11_USAGE_DYNAMIC;
			textureDesc.BindFlags = D3D11_BIND_SHADER_RESOURCE;
			textureDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
			return SUCCEEDED(_pDevice->CreateTexture2D(&textureDesc, nullptr, _texture.GetAddressOf()))
				&& SUCCEEDED(_pDevice->CreateShaderResourceView(_texture.Get(), nullptr, _srv.GetAddressOf()));
		}
	}

	/// <summary>
	/// 道路マスクと中央線のテクスチャ、定数バッファ、作業用の配列を作る(作成済みのものは作り直す)
	/// </summary>
	/// <returns>失敗したら false。テクスチャや定数バッファを作れなかった場合は、全て解放した状態になる</returns>
	bool RoadMask::Init()
	{
		Uninit();

		ID3D11Device* pDevice = Renderer::GetDevice();
		if (pDevice == nullptr)
		{
			return false;
		}

		//	道路マスク(1マス = 1画素)と、中央線(1画素 = LINE_TEXEL_SIZE ワールド単位)。毎回CPUから書き換えるので DYNAMIC
		if (!CreateDynamicTexture(pDevice, WINDOW_CELLS, m_texture, m_srv)
			|| !CreateDynamicTexture(pDevice, LINE_TEXTURE_SIZE, m_lineTexture, m_lineSrv))
		{
			std::cout << "RoadMask: テクスチャを作れませんでした" << std::endl;
			Uninit();
			return false;
		}

		//	範囲の位置を渡す定数バッファ
		D3D11_BUFFER_DESC bufferDesc = {};
		bufferDesc.ByteWidth = sizeof(RoadMaskConstants);
		bufferDesc.Usage = D3D11_USAGE_DYNAMIC;
		bufferDesc.BindFlags = D3D11_BIND_CONSTANT_BUFFER;
		bufferDesc.CPUAccessFlags = D3D11_CPU_ACCESS_WRITE;
		if (FAILED(pDevice->CreateBuffer(&bufferDesc, nullptr, m_constantBuffer.GetAddressOf())))
		{
			std::cout << "RoadMask: 定数バッファを作れませんでした" << std::endl;
			Uninit();
			return false;
		}

		m_lineBuffer.assign(static_cast<size_t>(LINE_TEXTURE_SIZE) * LINE_TEXTURE_SIZE, 0);
		m_hasCell = false;
		return true;
	}

	/// <summary>
	/// テクスチャ・定数バッファ・作業用の配列を解放し、範囲の中心のマスを未設定に戻す
	/// </summary>
	void RoadMask::Uninit()
	{
		m_constantBuffer.Reset();
		m_lineSrv.Reset();
		m_lineTexture.Reset();
		m_srv.Reset();
		m_texture.Reset();
		m_lineBuffer.clear();
		m_lineBuffer.shrink_to_fit();
		m_hasCell = false;
	}

	/// <summary>
	/// _center を中心とする範囲のマスクと中央線を作り直す
	/// 範囲の中心は、_center があるマスの中心にそろえる(範囲の端がマスの境目になり、画素とマスがずれない)
	/// </summary>
	void RoadMask::Update(const Vector3& _center, const RoadFunction& _isRoad, const LinesFunction& _lines, bool _forceRefresh)
	{
		if (!IsReady() || !_isRoad)
		{
			return;
		}

		const int cellX = static_cast<int>(std::floor(_center.x / CELL_SIZE + 0.5f));	//	マスの中心は CELL_SIZE の整数倍
		const int cellZ = static_cast<int>(std::floor(_center.z / CELL_SIZE + 0.5f));
		if (!_forceRefresh && m_hasCell && cellX == m_cellX && cellZ == m_cellZ)
		{
			return;
		}
		m_cellX = cellX;
		m_cellZ = cellZ;
		m_hasCell = true;

		//	範囲の最小のワールド座標(マスの左下の角)
		const float minX = (cellX - WINDOW_CELLS / 2) * CELL_SIZE - CELL_SIZE * 0.5f;
		const float minZ = (cellZ - WINDOW_CELLS / 2) * CELL_SIZE - CELL_SIZE * 0.5f;

		ID3D11DeviceContext* pContext = Renderer::GetDeviceContext();

		//	道路マスク
		D3D11_MAPPED_SUBRESOURCE mapped = {};
		if (SUCCEEDED(pContext->Map(m_texture.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &mapped)))
		{
			unsigned char* pRows = static_cast<unsigned char*>(mapped.pData);
			for (int ty = 0; ty < WINDOW_CELLS; ++ty)
			{
				unsigned char* pRow = pRows + static_cast<size_t>(ty) * mapped.RowPitch;
				const float worldZ = minZ + (ty + 0.5f) * CELL_SIZE;	//	マスの中心のワールド座標
				for (int tx = 0; tx < WINDOW_CELLS; ++tx)
				{
					const float worldX = minX + (tx + 0.5f) * CELL_SIZE;
					pRow[tx] = _isRoad(Vector3(worldX, 0.0f, worldZ)) ? 255 : 0;
				}
			}
			pContext->Unmap(m_texture.Get(), 0);
		}

		//	中央線: 折れ線の各線分を作業用の配列に焼いてから、テクスチャへ写す
		std::fill(m_lineBuffer.begin(), m_lineBuffer.end(), static_cast<unsigned char>(0));
		if (_lines)
		{
			for (const std::vector<Vector3>& polyline : _lines())
			{
				for (size_t i = 0; i + 1 < polyline.size(); ++i)
				{
					DrawSegment(m_lineBuffer, minX, minZ, polyline[i], polyline[i + 1]);
				}
			}
		}
		D3D11_MAPPED_SUBRESOURCE lineMapped = {};
		if (SUCCEEDED(pContext->Map(m_lineTexture.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &lineMapped)))
		{
			unsigned char* pRows = static_cast<unsigned char*>(lineMapped.pData);
			for (int ty = 0; ty < LINE_TEXTURE_SIZE; ++ty)
			{
				std::memcpy(pRows + static_cast<size_t>(ty) * lineMapped.RowPitch, &m_lineBuffer[static_cast<size_t>(ty) * LINE_TEXTURE_SIZE], LINE_TEXTURE_SIZE);
			}
			pContext->Unmap(m_lineTexture.Get(), 0);
		}

		D3D11_MAPPED_SUBRESOURCE constantMapped = {};
		if (SUCCEEDED(pContext->Map(m_constantBuffer.Get(), 0, D3D11_MAP_WRITE_DISCARD, 0, &constantMapped)))
		{
			RoadMaskConstants constants;
			constants.minX = minX;
			constants.minZ = minZ;
			constants.invCellSize = 1.0f / CELL_SIZE;
			constants.enable = m_isBaseAsphalt ? 2.0f : 1.0f;
			*static_cast<RoadMaskConstants*>(constantMapped.pData) = constants;
			pContext->Unmap(m_constantBuffer.Get(), 0);
		}
	}

	/// <summary>
	/// 道路マスク(t1)・中央線(t2)・範囲の位置の定数バッファ(b11)を、ピクセルシェーダーに設定する
	/// 地面を描く直前に呼ぶ。まだ一度も Update で作っていなければ何もしない
	/// </summary>
	void RoadMask::Bind() const
	{
		//	まだ一度も作っていないときは何も渡さない(定数バッファが未設定 = 全て0 なので、シェーダーは草だけにする)
		if (!IsReady() || !m_hasCell)
		{
			return;
		}

		ID3D11DeviceContext* pContext = Renderer::GetDeviceContext();
		ID3D11ShaderResourceView* pSrvs[2] = { m_srv.Get(), m_lineSrv.Get() };
		pContext->PSSetShaderResources(1, 2, pSrvs);	//	t1 = 道路マスク、t2 = 中央線
		ID3D11Buffer* pBuffer = m_constantBuffer.Get();
		pContext->PSSetConstantBuffers(11, 1, &pBuffer);
	}
}
