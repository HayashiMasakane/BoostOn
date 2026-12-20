#pragma once

/**
 * @file SpotLight.h
 * @brief 街灯のようにワールドへ配置して使うスポットライトのSpotLightクラスの宣言
 */

#include "Light.h"

namespace System
{
	namespace Light
	{
		/**
		 * @class SpotLight
		 * @brief Lightを継承した、円錐状に照らすスポットライトクラス
		 *
		 * SRTのposを光源の位置、rotから求めた向きを照射方向として扱う。
		 * GetLightManager().AddLight<SpotLight>(名前)で生成し、LightManagerが所有・管理する。
		 */
		class SpotLight : public Light
		{
		private:
			float m_range = 10.0f;
			float m_angle = DirectX::XMConvertToRadians(30.0f);

		public:
			//	コンストラクタ
			SpotLight();

			//	光が届く範囲(半径)を設定する
			void SetRange(float _range);
			//	設定されている範囲(半径)を取得する
			float GetRange() const;

			//	光が広がる角度(円錐の開き角)を設定する
			void SetAngle(float _angle);
			//	設定されている角度を取得する
			float GetAngle() const;

			void Apply() override;
		};
	}
}