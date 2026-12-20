#include "System/LightManager.h"
#include "System/DirectionalLight.h"
#include "System/SpotLight.h"
#include "System/PointLight.h"
#include "System/AreaLight.h"
#include "System/Renderer.h"
#include <vector>
#include <algorithm>

namespace System
{
	namespace Light
	{
		/// <summary>
		/// _lightsの中から_viewPosに近い順に_max個だけを選び、GPUへ反映する（種類ごとの共通処理）
		/// 選ばれなかった分のスロットは無効化して、前フレームの表示が残らないようにする
		/// </summary>
		template<typename _T>
		static int UpdateGroup(std::vector<_T*>& _lights, int _max, const Vector3& _viewPos)
		{
			//	消灯中のライトは、スロットに入れない(渡す数の範囲には点灯中のライトだけが並ぶので、シェーダーは点灯の確認をしなくてよい)
			//	外すのは、この関数に渡された今フレームの一覧からだけで、ライト自体は残る
			std::erase_if(_lights, [](const _T* _light) { return !_light->GetEnable(); });

			std::sort(_lights.begin(), _lights.end(), [&_viewPos](const _T* _a, const _T* _b)
			{
				float distA = Vector3::DistanceSquared(_a->GetSRT().pos, _viewPos);
				float distB = Vector3::DistanceSquared(_b->GetSRT().pos, _viewPos);
				return distA < distB;
			});

			int shownCount = static_cast<int>((std::min)(_lights.size(), static_cast<size_t>(_max)));

			for (int i = 0; i < shownCount; ++i)
			{
				_lights[i]->SetIndex(i);
				_lights[i]->Apply();
			}

			//	選ばれなかったスロットは無効化しておく
			for (int i = shownCount; i < _max; ++i)
			{
				_T unused;
				unused.SetIndex(i);
				unused.SetEnable(false);
				unused.Apply();
			}

			return shownCount;	//	詰めた数(シェーダーのループの回数になる)
		}

		/// <summary>
		/// 初期化
		/// </summary>
		void LightManager::Init()
		{
			
		}

		/// <summary>
		/// 保持している全ライトを解放する
		/// </summary>
		void LightManager::Uninit()
		{
			m_lightMap.clear();
		}

		/// <summary>
		/// 保持している全ライトを種類ごとに振り分け、視点に近い順で選び直してGPUへ反映する
		/// </summary>
		/// <param name="_viewPos">視点（カメラ）位置。距離での優先度計算に使用する。</param>
		void LightManager::UpdateAll(const Vector3& _viewPos)
		{
			//	DirectionalLightは常に0～1個しか存在しない想定（DirectionalLight::IsUsed()で保証）なので、
			//	距離ソート自体は実質意味を持たないが、他の種類と同じ処理にまとめて扱う
			std::vector<DirectionalLight*> directionalLights;
			std::vector<SpotLight*> spotLights;
			std::vector<PointLight*> pointLights;
			std::vector<AreaLight*> areaLights;

			for (auto& pair : m_lightMap)
			{
				Light* light = pair.second.get();

				if (auto* p = dynamic_cast<SpotLight*>(light)) { spotLights.push_back(p); continue; }
				if (auto* p = dynamic_cast<PointLight*>(light)) { pointLights.push_back(p); continue; }
				if (auto* p = dynamic_cast<AreaLight*>(light)) { areaLights.push_back(p); continue; }
				if (auto* p = dynamic_cast<DirectionalLight*>(light)) { directionalLights.push_back(p); continue; }
			}

			UpdateGroup(directionalLights, MAX_LIGHT, _viewPos);
			const int spotCount = UpdateGroup(spotLights, MAX_SPOTLIGHT, _viewPos);
			const int pointCount = UpdateGroup(pointLights, MAX_POINTLIGHT, _viewPos);
			const int areaCount = UpdateGroup(areaLights, MAX_AREALIGHT, _viewPos);

			Renderer::SetLightCount(spotCount, pointCount, areaCount);
		}
	}
}