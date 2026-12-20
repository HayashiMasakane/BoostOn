#pragma once
#include<d3d11.h>
#include"System/CommonTypes.h"
#include"System/Shader.h"

namespace System
{
	namespace Shadow
	{
		/// <summary>
		/// シャドウマップ。太陽から見た深度を記録し、描き終えた画面の影になる画素を暗くする
		///
		/// 使う順番
		///   1. Begin  → 影を落とす物を描く → End   (画面を描く前)
		///   2. いつも通り画面を描く
		///   3. Apply                                 (影を受ける物を描き終えた後)
		/// </summary>
		class ShadowMap
		{
		public:
			//	影の設定値(SkyDomeのImGuiで変更できる)
			struct Settings
			{
				//	下の色に掛ける色。小さいほど濃い影になる
				//	初期値は、日なたの平らな面が toonPS.hlsl の一番暗い段の色(青みがかった影)になる割合
				Vector3 color{ 0.46f, 0.48f, 0.57f };
				float edgeSoftness = 0.15f;		//	影の縁のなめらかさ(小さいほどくっきり)
				float areaSize = 500.0f;		//	影を作る範囲の一辺(ワールド単位)。小さいほど影の縁が細かくなる
				float depthBias = 0.4f;			//	自分の影が縞模様になるのを防ぐための余裕(ワールド単位)
			};

		private:
			static constexpr UINT MAP_SIZE = 4096;			//	シャドウマップの一辺の画素数
			static constexpr float DEPTH_RANGE = 500.0f;	//	中心から太陽側・反対側へ、深度を記録する距離
			static constexpr float SLOPE_BIAS = 1.5f;		//	光に対して斜めの面ほど増やす余裕

			Settings m_settings;

			//	定数バッファ(shader/shadowApplyPS.hlsl の ShadowBuffer と並びを揃える)
			struct ConstantData
			{
				Matrix4x4 invViewProjection;	//	カメラの画面座標 → ワールド座標
				Matrix4x4 lightViewProjection;	//	ワールド座標 → シャドウマップ
				Vector4 toLight;				//	xyz = 太陽の方向, w = 深度の余裕(シャドウマップの深度の単位)
				Vector4 cameraPosition;			//	xyz = カメラの位置, w = 1 / シャドウマップの画素数
				Vector4 viewport;				//	x,y = 描画先の左上, z,w = 描画先の大きさ
				Vector4 shadowColor;			//	rgb = 影の色, a = 影の縁のなめらかさ
			};

			Shader m_applyShader;

			//	太陽から見た深度
			ComPtr<ID3D11DepthStencilView> m_mapDSV;
			ComPtr<ID3D11ShaderResourceView> m_mapSRV;

			//	カメラから見た深度の写し(描画に使用中の深度は直接読めないので、写してから読む)
			ComPtr<ID3D11Texture2D> m_sceneDepthCopy;
			ComPtr<ID3D11ShaderResourceView> m_sceneDepthSRV;

			ComPtr<ID3D11RasterizerState> m_casterRasterizer;	//	深度を記録するとき
			ComPtr<ID3D11RasterizerState> m_applyRasterizer;	//	画面全体を塗るとき
			ComPtr<ID3D11BlendState> m_multiplyBlend;
			ComPtr<ID3D11SamplerState> m_compareSampler;
			ComPtr<ID3D11Buffer> m_constantBuffer;

			//	Beginで退避して、Endで戻す描画先
			ComPtr<ID3D11RenderTargetView> m_savedRTV;
			ComPtr<ID3D11DepthStencilView> m_savedDSV;
			D3D11_VIEWPORT m_savedViewport{};
			ComPtr<ID3D11RasterizerState> m_savedRasterizer;

			Matrix4x4 m_lightViewProjection;
			Vector3 m_toLight;
			bool m_isReady = false;
			bool m_hasMap = false;		//	このフレームの深度を記録できたか

			//	各種ステート・定数バッファ・シェーダを作る。作成済みなら何もせず true、失敗したら false
			bool CreateResources();
			//	シャドウマップのテクスチャを作る。作成済みなら何もせず true、失敗したら false
			bool CreateMapTexture();
			//	画面の深度を、シェーダから読める写しにコピーする(大きさが変わっていたら写し先を作り直す)。失敗したら false
			bool UpdateSceneDepthCopy(ID3D11DepthStencilView* _pSceneDSV);

		public:
			//	影の設定値を参照で返す(値を書き換えると、次の描画から反映される)
			Settings& GetSettings() { return m_settings; }

			/// <summary>
			/// 太陽から見た深度の記録を始める。ビュー・プロジェクション行列を太陽のものに差し替えるので、
			/// この後にカメラの行列をセットし直すこと
			/// </summary>
			/// <param name="_center">影を作る範囲の中心</param>
			/// <param name="_lightDirection">光が進む向き(太陽なら下向き)</param>
			/// <returns>始められたらtrue。falseのときは何も描かず、Endも呼ばない</returns>
			bool Begin(const Vector3& _center, const Vector3& _lightDirection);
			//	太陽から見た深度の記録を終えて、Beginで退避した描画先・ビューポート・ラスタライザに戻す
			void End();

			/// <summary>
			/// いまの描画先の影になる画素を暗くする
			/// </summary>
			/// <param name="_view">画面を描いたカメラのビュー行列</param>
			/// <param name="_projection">画面を描いたカメラのプロジェクション行列</param>
			void Apply(const Matrix4x4& _view, const Matrix4x4& _projection);

			//	大きいテクスチャを手放す(影の設定値は残る)。次に影を描くときに作り直す
			void ReleaseTextures();
		};
	}
}
