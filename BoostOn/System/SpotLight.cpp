#include "System/SpotLight.h"

namespace System
{
	namespace Light
	{
		/**
		 * @brief コンストラクタです。
		 */
		SpotLight::SpotLight() = default;

		/**
		 * @brief 光が届く範囲(半径)を設定します。
		 */
		void SpotLight::SetRange(float _range)
		{
			m_range = _range;
		}

		/**
		 * @brief 設定されている範囲(半径)を取得します。
		 */
		float SpotLight::GetRange() const
		{
			return m_range;
		}

		/**
		 * @brief 光が広がる角度(円錐の開き角)を設定します。
		 */
		void SpotLight::SetAngle(float _angle)
		{
			m_angle = _angle;
		}

		/**
		 * @brief 設定されている角度を取得します。
		 */
		float SpotLight::GetAngle() const
		{
			return m_angle;
		}

		/**
		 * @brief SRTの位置・向きと色をRenderer側のスポットライト配列へ反映します。
		 */
		void SpotLight::Apply()
		{
			Vector3 direction = GetDirectionFromRot();
			Vector3 pos = GetSRT().pos;

			SPOTLIGHT spotLight{};
			spotLight.Enable = GetEnable();
			spotLight.Position = Vector4(pos.x, pos.y, pos.z, 1.0f);
			spotLight.Direction = Vector4(direction.x, direction.y, direction.z, 0.0f);
			spotLight.Diffuse = GetDiffuse();
			spotLight.Range = m_range;
			spotLight.Angle = m_angle;

			Renderer::SetSpotLight(GetIndex(), spotLight);
		}
	}
}