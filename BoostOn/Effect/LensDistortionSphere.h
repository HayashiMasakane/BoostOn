#pragma once

/**
 * @file LensDistortionSphere.h
 * @brief 球体のシルエットの内側だけ、奥の景色をレンズのように歪ませるLensDistortionSphereクラスの宣言
 */

#include "System/Effect.h"
#include "System/Shader.h"
#include "System/VertexBuffer.h"
#include "System/IndexBuffer.h"
#include "System/CommonTypes.h"
#include <d3d11.h>
#include <wrl/client.h>

class Camera;

namespace Effects
{
	/**
	 * @class LensDistortionSphere
	 * @brief 不透明物を描き終えた直後の画面をまるごとコピーし、球体メッシュの法線でUVをずらしてサンプリングすることで、
	 * 球の内側から奥の景色が歪んで見えるようにするエフェクト
	 *
	 * ポストプロセスと違い、発生源の座標をどこにも伝える必要がない。球のSRT(位置・大きさ)がそのまま歪みの範囲になる。
	 * 手前のオブジェクトに隠れているかどうかはEffectManagerの深度テストにまかせ、このクラスでは扱わない。
	 * GetEffectManager().AddEffect<LensDistortionSphere>(名前)で生成する。
	 */
	class LensDistortionSphere : public System::Effect::Effect
	{
	private:
		struct DistortionParam
		{
			Vector2 ScreenSize;
			float Strength;
			float BlurStrength;
		};

	private:
		Shader m_shader;
		VertexBuffer<VERTEX_3D> m_vertexBuffer;
		IndexBuffer m_indexBuffer;
		unsigned int m_indexCount = 0;

		Microsoft::WRL::ComPtr<ID3D11Buffer> m_paramBuffer;

		//	不透明物を描き終えた画面のコピー先。画面サイズが変わったら作り直す
		Microsoft::WRL::ComPtr<ID3D11Texture2D> m_sceneCopyTexture;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> m_sceneCopySRV;
		unsigned int m_sceneCopyWidth = 0;
		unsigned int m_sceneCopyHeight = 0;

		float m_strength = 0.08f;		//	歪みの強さ。UVをずらす最大量
		float m_blurStrength = 2.0f;	//	ぼかしの強さ。0でぼかし無し

	private:
		void CreateSphereMesh(int _latitudeSegments, int _longitudeSegments);
		void CaptureSceneTexture();

	public:
		LensDistortionSphere();

		//	歪みの強さを設定する
		void SetStrength(float _strength);

		//	ぼかしの強さを設定する
		void SetBlurStrength(float _blurStrength);

		void Update(float _deltaSeconds) override;
		void Draw(const Camera& _camera) override;
		BlendType GetBlendType() const override;
	};
}
