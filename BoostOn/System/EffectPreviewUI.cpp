#include "System/EffectPreviewUI.h"
#include "System/EffectManager.h"
#include "System/Camera.h"
#include "System/DebugUI.h"

namespace System
{
	namespace Debug
	{
		/// <summary>
		/// プレビューモード中だけ、エフェクトの一覧と、選択中のエフェクトの操作欄を描く
		/// </summary>
		/// <param name="_effectManager">表示するシーンのEffectManager</param>
		/// <param name="_camera">プレビューモードかどうかの判定と、「カメラの前に置く」の基準に使うカメラ</param>
		void EffectPreviewUI::DebugDraw(Effect::EffectManager& _effectManager, const Camera& _camera)
		{
			if (_camera.GetMode() != Camera::CameraMode::Preview)
			{
				return;
			}

			ImGui::SetNextWindowPos(ImVec2(310.0f, 6.0f), ImGuiCond_Once);	//	GameObjectManagerの左隣
			ImGui::SetNextWindowSize(ImVec2(310.0f, 637.0f), ImGuiCond_Once);

			if (ImGui::Begin("EffectManager"))
			{
				DebugDrawEffectList(_effectManager);

				//	名前で毎回引き直す(シーンを切り替えて無くなった名前なら、何も出ない)
				Effect::Effect* pSelected = _effectManager.GetEffect<Effect::Effect>(m_selectedName);
				if (pSelected)
				{
					DebugDrawSelectedEffect(*pSelected, _camera);
				}
			}

			ImGui::End();
		}

		/// <summary>
		/// 全エフェクトの表。有効の切り替え、選択、発動を行う
		/// </summary>
		void EffectPreviewUI::DebugDrawEffectList(Effect::EffectManager& _effectManager)
		{
			const std::vector<std::string> names = _effectManager.GetAllNames();
			if (names.empty())
			{
				ImGui::TextUnformatted("No effects in this scene.");
				return;
			}

			if (!ImGui::BeginTable("EffectList", 3, ImGuiTableFlags_Borders | ImGuiTableFlags_RowBg))
			{
				return;
			}

			ImGui::TableSetupColumn("On", ImGuiTableColumnFlags_WidthFixed);
			ImGui::TableSetupColumn("Name", ImGuiTableColumnFlags_WidthStretch);
			ImGui::TableSetupColumn("Play", ImGuiTableColumnFlags_WidthFixed, 50.0f);
			ImGui::TableHeadersRow();

			for (const std::string& name : names)
			{
				Effect::Effect* pEffect = _effectManager.GetEffect<Effect::Effect>(name);
				if (!pEffect)
				{
					continue;
				}

				ImGui::PushID(name.c_str());
				ImGui::TableNextRow();

				ImGui::TableNextColumn();
				bool isEnabled = pEffect->GetEnable();
				if (ImGui::Checkbox("##enable", &isEnabled))
				{
					pEffect->SetEnable(isEnabled);
				}

				ImGui::TableNextColumn();
				if (ImGui::Selectable(name.c_str(), name == m_selectedName))
				{
					m_selectedName = name;
				}

				ImGui::TableNextColumn();
				if (pEffect->CanPreviewPlay() && ImGui::Button("Play"))
				{
					//	無効なエフェクトは更新も描画もされないので、有効にしてから発動する
					pEffect->SetEnable(true);
					pEffect->PreviewPlay();
					m_selectedName = name;
				}

				ImGui::PopID();
			}

			ImGui::EndTable();
		}

		/// <summary>
		/// 選択中のエフェクトの、位置・向き・大きさと、種類ごとの調整欄
		/// </summary>
		void EffectPreviewUI::DebugDrawSelectedEffect(Effect::Effect& _effect, const Camera& _camera)
		{
			ImGui::Separator();
			ImGui::Text("Selected: %s", m_selectedName.c_str());

			SRT srt = _effect.GetSRT();
			bool changed = false;

			changed |= ImGui::DragFloat3("Position", &srt.pos.x, 1.0f);

			//	向きは、度で見せる(中身はラジアン)。触っていないフレームは書き戻さない
			Vector3 degrees = srt.rot * RAD_TO_DEG;
			if (ImGui::DragFloat3("Rotation", &degrees.x, 1.0f))
			{
				srt.rot = degrees * DEG_TO_RAD;
				changed = true;
			}

			changed |= ImGui::DragFloat3("Scale", &srt.scale.x, 0.1f, 0.0f, 1000.0f);

			if (ImGui::Button("Move in front of camera"))
			{
				Vector3 forward = _camera.GetLookat() - _camera.GetPosition();
				forward.Normalize();
				srt.pos = _camera.GetPosition() + forward * m_placeDistance;
				changed = true;
			}
			ImGui::SliderFloat("Distance", &m_placeDistance, 20.0f, 300.0f, "%.0f");

			if (changed)
			{
				_effect.SetSRT(srt);
			}

			if (!_effect.CanPreviewPlay())
			{
				ImGui::TextUnformatted("Runs continuously while On.");
			}

			ImGui::TextWrapped("Position/rotation/scale are not saved. In game mode the player overwrites them for effects that follow the car.");

			_effect.DebugDrawTuningUI();
		}
	}
}
