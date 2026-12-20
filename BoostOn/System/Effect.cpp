#include "System/Effect.h"
#include "System/DebugUI.h"

namespace System
{
	namespace Effect
	{
		void Effect::InitSettings(const std::string& _path)
		{
			m_settingsPath = _path;
			LoadSettings();
		}

		/// <summary>
		/// 調整値をCSVから読み直す(再生中でも呼べる)。CSVが無いとき、項目が無いときは、初期値になる
		/// </summary>
		std::string Effect::LoadSettings()
		{
			int warningCount = 0;
			const bool isLoaded = m_settings.Load(m_settingsPath, warningCount);
			warningCount += OnSettingsChanged();

			if (!isLoaded)
			{
				m_settingsMessage = "CSV not found (default values)";
			}
			else if (warningCount > 0)
			{
				m_settingsMessage = "Loaded with " + std::to_string(warningCount) + " warning(s). See console";
			}
			else
			{
				m_settingsMessage = "Loaded";
			}
			return m_settingsMessage;
		}

		/// <summary>
		/// 今の調整値をCSVに保存する。次にこのエフェクトを作るときから、この値になる
		/// </summary>
		std::string Effect::SaveSettings()
		{
			m_settingsMessage = m_settings.Save(m_settingsPath) ? "Saved" : "Save failed (is the file open?)";
			return m_settingsMessage;
		}

		/// <summary>
		/// 確認ウィンドウの調整欄。値の変更はすぐに反映し、残したいときは「Save CSV」で保存する
		/// </summary>
		void Effect::DebugDrawTuningUI()
		{
			if (m_settings.IsEmpty())
			{
				return;
			}

			ImGui::Separator();
			ImGui::TextUnformatted("Parameters");
			ImGui::TextDisabled("%s", m_settingsPath.c_str());

			if (ImGui::Button("Save CSV"))
			{
				SaveSettings();
			}
			ImGui::SameLine();
			if (ImGui::Button("Reload CSV"))
			{
				LoadSettings();
			}
			ImGui::SameLine();
			if (ImGui::Button("Default"))
			{
				m_settings.ResetToDefaults();
				OnSettingsChanged();
				m_settingsMessage = "Default values (not saved)";
			}
			if (!m_settingsMessage.empty())
			{
				ImGui::TextUnformatted(m_settingsMessage.c_str());
			}

			ImGui::PushID("Parameters");
			ImGui::PushItemWidth(-ImGui::GetFontSize() * 10.0f);	//	長い項目名が切れないよう、右側に名前の幅を空ける
			if (m_settings.DebugDraw())
			{
				OnSettingsChanged();
				m_settingsMessage = "Changed (not saved)";
			}
			ImGui::PopItemWidth();
			ImGui::PopID();
		}

		/// <summary>
		/// SRT(位置・回転・スケール)を設定する
		/// </summary>
		void Effect::SetSRT(SRT _srt)
		{
			m_srt = _srt;
		}

		/// <summary>
		/// 設定されているSRTを取得する
		/// </summary>
		SRT Effect::GetSRT() const
		{
			return m_srt;
		}

		/// <summary>
		/// エフェクトの有効/無効を設定する。無効の間はUpdate()もDraw()も呼ばれない
		/// </summary>
		void Effect::SetEnable(bool _enable)
		{
			m_enable = _enable;
		}

		/// <summary>
		/// エフェクトが有効かどうかを取得する
		/// </summary>
		bool Effect::GetEnable() const
		{
			return m_enable;
		}

		/// <summary>
		/// _min以上_max以下のランダムな値を返す
		/// </summary>
		float Effect::RandomRange(float _min, float _max)
		{
			std::uniform_real_distribution<float> distribution(_min, _max);
			return distribution(m_random);
		}
	}
}
