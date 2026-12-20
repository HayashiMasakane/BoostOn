#include "System/DirectionalLight.h"

namespace System
{
	namespace Light
	{
		/**
		 * @brief コンストラクタです。生成数をカウントします。
		 */
		DirectionalLight::DirectionalLight()
		{
			++s_useCount;
		}

		/**
		 * @brief デストラクタです。生成数のカウントを減らします。
		 */
		DirectionalLight::~DirectionalLight()
		{
			--s_useCount;
		}

		/**
		 * @brief 既にDirectionalLightが1つ以上生成されているかどうかを取得します。
		 */
		bool DirectionalLight::IsUsed()
		{
			return s_useCount > 0;
		}

		/**
		 * @brief 環境光の色を設定します。
		 */
		void DirectionalLight::SetAmbient(Color _ambient)
		{
			m_ambient = _ambient;
		}

		/**
		 * @brief 設定されている環境光の色を取得します。
		 */
		Color DirectionalLight::GetAmbient() const
		{
			return m_ambient;
		}

		/**
		 * @brief SRTの向きと色をRenderer側のライト配列へ反映します。
		 */
		void DirectionalLight::Apply()
		{
			Vector3 direction = GetDirectionFromRot();

			LIGHT light{};
			light.Enable = GetEnable();
			light.Direction = Vector4(direction.x, direction.y, direction.z, 0.0f);
			light.Diffuse = GetDiffuse();
			light.Ambient = m_ambient;

			Renderer::SetLight(GetIndex(), light);
		}
	}
}