#pragma once

/**
 * @file PointLight.h
 * @brief 電球のようにワールドへ配置して使うポイントライトのPointLightクラスの宣言
 */

#include "Light.h"

namespace System
{
	namespace Light
	{
		/**
		 * @class PointLight
		 * @brief Lightを継承した、全方向に照らすポイントライトクラス
		 *
		 * SRTのposを光源の位置として扱う。向きの概念を持たないため、SRTのrotは使用しない。
		 * GetLightManager().AddLight<PointLight>(名前)で生成し、LightManagerが所有・管理する。
		 */
		class PointLight : public Light
		{
		private:
			float m_range = 10.0f;

		public:
			//	コンストラクタ
			PointLight();

			//	光が届く範囲(半径)を設定する
			void SetRange(float _range);
			//	設定されている範囲(半径)を取得する
			float GetRange() const;

			void Apply() override;
		};
	}
}