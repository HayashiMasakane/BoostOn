#include "System/Light.h"

namespace System
{
	namespace Light
	{
		Light::Light() = default;

		Light::~Light() = default;

		/**
		 * @brief SRT(位置・回転・スケール)を設定します。
		 */
		void Light::SetSRT(SRT _srt)
		{
			m_srt = _srt;
		}

		/**
		 * @brief 設定されているSRTを取得します。
		 */
		SRT Light::GetSRT() const
		{
			return m_srt;
		}

		/**
		 * @brief 光の色(明るさ)を設定します。
		 */
		void Light::SetDiffuse(Color _diffuse)
		{
			m_diffuse = _diffuse;
		}

		/**
		 * @brief 設定されている光の色を取得します。
		 */
		Color Light::GetDiffuse() const
		{
			return m_diffuse;
		}

		/**
		 * @brief ライトの有効/無効を設定します。
		 */
		void Light::SetEnable(bool _enable)
		{
			m_enable = _enable;
		}

		/**
		 * @brief ライトが有効かどうかを取得します。
		 */
		bool Light::GetEnable() const
		{
			return m_enable;
		}

		/**
		 * @brief Renderer側のライト配列内での格納位置(インデックス)を設定します。
		 */
		void Light::SetIndex(int _index)
		{
			m_index = _index;
		}

		/**
		 * @brief Renderer側のライト配列内での格納位置(インデックス)を取得します。
		 */
		int Light::GetIndex() const
		{
			return m_index;
		}

		/**
		 * @brief SRTの回転から求めた回転行列を返します。
		 */
		Matrix4x4 Light::GetRotationMatrix() const
		{
			return Matrix4x4::CreateFromYawPitchRoll(m_srt.rot.y, m_srt.rot.x, m_srt.rot.z);
		}

		/**
		 * @brief SRTの回転から、ワールド空間での向き（+Z基準）を求めます。
		 */
		Vector3 Light::GetDirectionFromRot() const
		{
			Vector3 direction = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), GetRotationMatrix());
			direction.Normalize();
			return direction;
		}
	}
}