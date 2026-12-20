#pragma once

/**
 * @file AreaLight.h
 * @brief 矩形の発光面を持つエリアライトのAreaLightクラスの宣言
 */

#include "Light.h"

namespace System
{
	namespace Light
	{
		/**
		 * @class AreaLight
		 * @brief Lightを継承した、矩形の発光面を持つエリアライトクラス
		 *
		 * SRTのposを発光面の中心位置、rotから求めた向きを発光面の法線として扱う。
		 * GetLightManager().AddLight<AreaLight>(名前)で生成し、LightManagerが所有・管理する。
		 */
		class AreaLight : public Light
		{
		private:
			float m_width = 5.0f;
			float m_height = 5.0f;
			float m_range = 10.0f;

		public:
			//	コンストラクタ
			AreaLight();

			//	発光面の幅を設定する
			void SetWidth(float _width);
			//	設定されている発光面の幅を取得する
			float GetWidth() const;

			//	発光面の高さを設定する
			void SetHeight(float _height);
			//	設定されている発光面の高さを取得する
			float GetHeight() const;

			//	光が届く範囲を設定する
			void SetRange(float _range);
			//	設定されている範囲を取得する
			float GetRange() const;

			void Apply() override;
		};
	}
}