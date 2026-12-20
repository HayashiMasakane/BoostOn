#pragma once
#include<d3d11.h>
#include"System/CommonTypes.h"
#include"System/Shader.h"
#include"System/Texture.h"
#include"System/ShadowMap.h"
#include"System/DirectionalLight.h"

namespace System
{
	/// <summary>
	/// 空と太陽。空のグラデーションと太陽を描き、その上に遠景のビル群を重ね、太陽の向きで影(ShadowMap)を作る
	/// 描画順が決まっているので GameObject にはせず、Scene がメンバ変数として持って順番に呼ぶ
	/// </summary>
	class SkyDome
	{
	public:
		//	空の見た目の設定値(DebugDrawImGuiで変更できる)
		struct Settings
		{
			Vector3 horizonColor{ 0.35f, 0.50f, 0.82f };	//	地平線の色
			Vector3 zenithColor{ 0.04f, 0.08f, 0.35f };		//	真上の色
			Vector3 sunColor{ 1.00f, 0.95f, 0.80f };		//	空に描く太陽の色
			float sunRadiusDeg = 2.1f;						//	空に描く太陽の大きさ(半径の角度)
			bool showSun = true;							//	空に太陽を描くか
			bool showCity = true;							//	遠景のビル群を描くか
			float cityHeightDeg = 24.0f;					//	ビル群の画像を貼る高さ(地平線から画像の上端までの角度)
		};

	private:
		//	定数バッファ(shader/skyDomePS.hlsl の SkyBuffer と並びを揃える)
		struct ConstantData
		{
			Matrix4x4 invViewProjection;	//	画面座標 → ワールド座標
			Vector4 cameraPosition;			//	xyz = カメラの位置, w = 太陽を描くなら1
			Vector4 toSun;					//	xyz = 太陽の方向
			Vector4 viewport;				//	x,y = 描画先の左上, z,w = 描画先の大きさ
			Vector4 horizonColor;			//	rgb = 地平線の色
			Vector4 zenithColor;			//	rgb = 真上の色
			Vector4 sunColor;				//	rgb = 太陽の色, a = 太陽の半径の角度のコサイン
			Vector4 city;					//	x = ビル群の画像を貼る高さ(ラジアン)
			Matrix4x4 viewProjection;		//	ワールド座標 → クリップ座標(ドームの頂点シェーダで使う)
		};

		Settings m_settings;

		Shader m_skyShader;					//	空と太陽
		Shader m_cityShader;				//	空の上に重ねるビル群
		Texture m_cityTexture;				//	横が360度ぶんのビル群の画像(上の方は透明)
		bool m_hasCityTexture = false;		//	画像を読み込めたか(失敗しても空は描く)
		ComPtr<ID3D11Buffer> m_constantBuffer;
		ComPtr<ID3D11RasterizerState> m_rasterizer;
		bool m_isReady = false;

		Shadow::ShadowMap m_shadowMap;
		Light::DirectionalLight* m_pSun = nullptr;	//	太陽(所有はLightManager。毎フレームSceneが渡す)
		bool m_isShadowEnabled = true;

		//	空を描くのに使う定数バッファ・ラスタライザ・シェーダを作る。作成済みなら何もせず true、失敗したら false
		bool CreateResources();
		//	描き終えた空の上に、ビル群の画像を半透明合成で重ねる。Draw() の中から、空を描いた直後に呼ぶ
		void DrawCity();

	public:
		//	太陽として使う平行光を設定する(nullptrなら太陽も影も無し)
		void SetSun(Light::DirectionalLight* _pSun) { m_pSun = _pSun; }

		//	空を描き、その上にビル群を描く。画面を描き始めた直後(他の物より先)に呼ぶ
		void Draw(const Matrix4x4& _view, const Matrix4x4& _projection);

		/// <summary>
		/// 影を落とす物の記録を始める。画面を描く前に呼ぶ
		/// </summary>
		/// <param name="_center">影を作る範囲の中心</param>
		/// <returns>trueのときだけ、影を落とす物を描いてから EndShadowPass を呼ぶ</returns>
		bool BeginShadowPass(const Vector3& _center);
		//	影を落とす物の記録を終えて、描画先を元に戻す。BeginShadowPass が true を返したときだけ呼ぶ
		void EndShadowPass() { m_shadowMap.End(); }

		//	影を画面に合成する。影を受ける物を描き終えた後に呼ぶ
		void ApplyShadow(const Matrix4x4& _view, const Matrix4x4& _projection);

		//	影用の大きいテクスチャを手放す。シーンの終了処理で呼ぶ(次に描くときに自動で作り直す)
		void ReleaseShadowTextures() { m_shadowMap.ReleaseTextures(); }

		//	シャドウマップの有効・無効(無効の間は影を描かない)
		void SetShadowEnabled(bool _enabled) { m_isShadowEnabled = _enabled; }
		//	シャドウマップが有効か
		bool IsShadowEnabled() const { return m_isShadowEnabled; }

		/// <summary>
		/// 空・太陽・影の調整欄を、いま開いているImGuiのウィンドウに描く(プレビューモードの「Sky Dome」タブで使う)
		/// </summary>
		/// <param name="_viewDirection">カメラが向いている向き(太陽の位置を決める図の「前」になる)</param>
		void DebugDrawImGui(const Vector3& _viewDirection);
	};
}
