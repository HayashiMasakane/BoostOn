#pragma once

/**
 * @file RoadMask.h
 * @brief 地面に投影する「道路マスク」と「中央線」のテクスチャ
 *
 * --- 仕組み ---
 *   プレイヤーの周り(一辺 WINDOW_CELLS マス)の範囲について、2枚のテクスチャを作る。
 *
 *   1. 道路マスク(t1): 1マス = 1画素のR8テクスチャ(道路 = 255、草 = 0)。
 *      マスの中心のワールド座標が道路か、は呼び出し側が渡す関数(例: MapGenerator::IsRoadAt)で決める。
 *      地面のシェーダー(groundRoadPS.hlsl)は、道路のマスの、隣が道路ではない側の縁に、白い実線を引く(= 道の輪郭)。
 *      画素は補間せずに1つずつ読むので、線はマスの境目に正確に沿い、太さも一定になる。
 *
 *   2. 中央線(t2): 1画素 = LINE_TEXEL_SIZE ワールド単位の細かいR8テクスチャ。
 *      呼び出し側が渡す折れ線(例: MapGenerator::GetCenterPaths = 道の真ん中を通る経路)を、太さ LINE_HALF_WIDTH x 2 の線として焼く。
 *      画素には線のかかり具合(0〜1)を入れるので、補間して読むと、縁がなめらかな細い線になる。
 *      シェーダーは、これを道路の上に、白い実線として重ねる。
 *
 *   範囲の中心はマス目の整数倍にそろえる。プレイヤーが別のマスへ移ったとき、または _forceRefresh のとき(パターンが増減したとき)だけ作り直す。
 */

#include <d3d11.h>
#include <wrl/client.h>
#include <functional>
#include <vector>
#include "System/Transform.h"

namespace System
{
	class RoadMask
	{
	public:
		static constexpr float CELL_SIZE = 100.0f;		//	1マスの大きさ(MapGenerator::MAP_CELL_SIZE と同じ)
		static constexpr int WINDOW_CELLS = 40;			//	範囲の一辺のマス数(地面の一辺 1000 より十分大きくして、地面の端でマスクが切れないようにする)

		//	中央線のテクスチャ: 1画素の大きさと、線の太さの半分(ワールド単位)。線の太さは LINE_HALF_WIDTH x 2
		static constexpr float LINE_TEXEL_SIZE = 2.0f;
		static constexpr float LINE_HALF_WIDTH = 1.5f;
		static constexpr int LINE_TEXTURE_SIZE = static_cast<int>(WINDOW_CELLS * CELL_SIZE / LINE_TEXEL_SIZE);

		//	ワールド座標(XZ)が道路なら true
		using RoadFunction = std::function<bool(const Vector3&)>;

		//	中央線にする折れ線(ワールド座標。XZだけを使う)の一覧
		using PolylineList = std::vector<std::vector<Vector3>>;
		using LinesFunction = std::function<PolylineList()>;

	private:
		Microsoft::WRL::ComPtr<ID3D11Texture2D> m_texture;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_srv;
		Microsoft::WRL::ComPtr<ID3D11Texture2D> m_lineTexture;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_lineSrv;
		Microsoft::WRL::ComPtr<ID3D11Buffer> m_constantBuffer;
		std::vector<unsigned char> m_lineBuffer;	//	中央線を焼くための作業用の配列(毎回使い回す)

		int m_cellX = 0;		//	範囲の中心のマス番号
		int m_cellZ = 0;
		bool m_hasCell = false;	//	m_cellX / m_cellZ が有効か(最初の作成の前は false)
		bool m_isBaseAsphalt = false;	//	道路以外の地面も、草ではなくアスファルトの色にするか

	public:
		//	テクスチャと定数バッファを作る。失敗したら false(その場合 IsReady() は false のまま。地面は草だけになる)
		bool Init();
		//	テクスチャ・定数バッファ・作業用の配列を解放する
		void Uninit();
		//	道路マスクと中央線のテクスチャを作成済みで、使える状態か
		//	道路以外の地面もアスファルトの色にする(最初の Update の前に呼ぶ)
		void SetBaseAsphalt(bool _isBaseAsphalt) { m_isBaseAsphalt = _isBaseAsphalt; }
		bool IsReady() const { return m_srv != nullptr && m_lineSrv != nullptr; }

		//	_center(通常はプレイヤーの位置)を中心とする範囲を作り直す
		//	_isRoad: マスの中心が道路かを答える関数。_lines: 中央線にする折れ線を返す関数(空でもよい。作り直すときだけ呼ばれる)
		//	中心のマスが前回と同じで、_forceRefresh も false なら何もしない
		void Update(const Vector3& _center, const RoadFunction& _isRoad, const LinesFunction& _lines, bool _forceRefresh);

		//	ピクセルシェーダーの t1 / t2 / b11 へ渡す(地面を描く直前に呼ぶ)
		void Bind() const;
	};
}
