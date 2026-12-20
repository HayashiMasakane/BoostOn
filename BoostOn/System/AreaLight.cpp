#include "System/AreaLight.h"

namespace System
{
	namespace Light
	{
		/**
		 * @brief コンストラクタです。
		 */
		AreaLight::AreaLight() = default;

		/**
		 * @brief 発光面の幅を設定します。
		 */
		void AreaLight::SetWidth(float _width)
		{
			m_width = _width;
		}

		/**
		 * @brief 設定されている発光面の幅を取得します。
		 */
		float AreaLight::GetWidth() const
		{
			return m_width;
		}

		/**
		 * @brief 発光面の高さを設定します。
		 */
		void AreaLight::SetHeight(float _height)
		{
			m_height = _height;
		}

		/**
		 * @brief 設定されている発光面の高さを取得します。
		 */
		float AreaLight::GetHeight() const
		{
			return m_height;
		}

		/**
		 * @brief 光が届く範囲を設定します。
		 */
		void AreaLight::SetRange(float _range)
		{
			m_range = _range;
		}

		/**
		 * @brief 設定されている範囲を取得します。
		 */
		float AreaLight::GetRange() const
		{
			return m_range;
		}

		/**
		 * @brief SRTの位置・向きと色をRenderer側のエリアライト配列へ反映します。
		 */
		void AreaLight::Apply()
		{
			Matrix4x4 rotmtx = GetRotationMatrix();
			Vector3 pos = GetSRT().pos;

			Vector3 normal = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), rotmtx);
			Vector3 right = Vector3::TransformNormal(Vector3(1.0f, 0.0f, 0.0f), rotmtx);
			Vector3 up = Vector3::TransformNormal(Vector3(0.0f, 1.0f, 0.0f), rotmtx);
			normal.Normalize();
			right.Normalize();
			up.Normalize();

			AREALIGHT areaLight{};
			areaLight.Enable = GetEnable();
			areaLight.Position = Vector4(pos.x, pos.y, pos.z, 1.0f);
			areaLight.Normal = Vector4(normal.x, normal.y, normal.z, 0.0f);
			areaLight.Right = Vector4(right.x, right.y, right.z, 0.0f);
			areaLight.Up = Vector4(up.x, up.y, up.z, 0.0f);
			areaLight.Diffuse = GetDiffuse();
			areaLight.Width = m_width;
			areaLight.Height = m_height;
			areaLight.Range = m_range;

			Renderer::SetAreaLight(GetIndex(), areaLight);
		}
	}
}