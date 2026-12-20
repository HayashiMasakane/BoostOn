#include "System/PointLight.h"

namespace System
{
	namespace Light
	{
		/**
		 * @brief コンストラクタです。
		 */
		PointLight::PointLight() = default;

		/**
		 * @brief 光が届く範囲(半径)を設定します。
		 */
		void PointLight::SetRange(float _range)
		{
			m_range = _range;
		}

		/**
		 * @brief 設定されている範囲(半径)を取得します。
		 */
		float PointLight::GetRange() const
		{
			return m_range;
		}

		/**
		 * @brief SRTの位置と色をRenderer側のポイントライト配列へ反映します。
		 */
		void PointLight::Apply()
		{
			Vector3 pos = GetSRT().pos;

			POINTLIGHT pointLight{};
			pointLight.Enable = GetEnable();
			pointLight.Position = Vector4(pos.x, pos.y, pos.z, 1.0f);
			pointLight.Diffuse = GetDiffuse();
			pointLight.Range = m_range;

			Renderer::SetPointLight(GetIndex(), pointLight);
		}
	}
}