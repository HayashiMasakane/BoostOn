#pragma once

/**
 * @file DirectionalLight.h
 * @brief ワールドに配置して使う平行光源のDirectionalLightクラスの宣言
 */

#include "Light.h"

namespace System
{
	namespace Light
	{
		/**
		 * @class DirectionalLight
		 * @brief Lightを継承した平行光源クラス（太陽光のように向きだけを持つライト）
		 *
		 * SRTのrotから求めた向きと、Diffuse/Ambientの色をApply()でRenderer::SetLight()へ反映する。
		 * SRTのposは平行光源では使用されない。
		 * シーンにつき常に1つだけという想定のため、生成数をs_useCountで数えている（LightManagerの重複登録ガードに使う）。
		 */
		class DirectionalLight : public Light
		{
		private:
			Color m_ambient{ 1.0f, 1.0f, 1.0f, 1.0f };
			static inline int s_useCount = 0;	//	生成されているDirectionalLightのインスタンス数

		public:
			//	コンストラクタ。生成数をカウントする
			DirectionalLight();
			//	デストラクタ。生成数のカウントを減らす
			~DirectionalLight() override;

			//	現在、生成されているDirectionalLightがあるかどうか
			//	既にDirectionalLightが1つ以上生成されているかどうかを取得する
			static bool IsUsed();

			//	環境光の色を設定する
			void SetAmbient(Color _ambient);
			//	設定されている環境光の色を取得する
			Color GetAmbient() const;

			void Apply() override;

			// World-space direction the light travels in (from the SRT rotation)
			Vector3 GetDirection() const { return GetDirectionFromRot(); }
		};
	}
}