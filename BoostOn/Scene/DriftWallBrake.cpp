#include"Scene/DriftWallBrake.h"
#include"System/Collision.h"
#include"System/Renderer.h"
#include"System/BoxDrawer.h"
#include"System/EnsureBoxDrawer.h"
#include"System/LoadFile.h"
#include"System/StringConverter.h"
#include"System/imgui/imgui.h"
#include<algorithm>
#include<cfloat>
#include<cmath>

namespace Scenes
{
	void DriftWallBrake::Apply(GameObjects::Player& _player,
		const std::vector<GameObjects::Wall*>& _walls,
		const std::vector<GameObjects::Tunnel*>& _tunnels,
		float _playerRadius)
	{
		m_lastDistance = -1.0f;
		m_lastRate = 1.0f;

		if (_player.GetIsDrifting() && !_player.IsAutoInput())
		{
			const Vector3 position = _player.GetSRT().pos;
			const Vector3 direction = _player.GetMoveDir();	//	車体の向きではなく、実際に進んでいる向き

			//	進行方向にある壁のうち、一番近いものまでの距離を求める
			float nearest = FLT_MAX;
			const auto check = [&](const SRT& _wall)
			{
				float distance = 0.0f;
				if (System::Collision::RayWallDistance(position, direction, _wall, _playerRadius, distance))
				{
					nearest = (std::min)(nearest, distance);
				}
			};

			for (auto* wall : _walls)
			{
				check(wall->GetSRT());
			}
			for (auto* tunnel : _tunnels)
			{
				for (const SRT& plate : tunnel->GetWallCollisionSRTs())
				{
					check(plate);
				}
			}

			if (nearest < FLT_MAX)
			{
				m_lastDistance = nearest;
				const float nearRate = std::clamp(nearest / (std::max)(m_range, 1.0f), 0.0f, 1.0f);
				m_lastRate = m_minRate + (1.0f - m_minRate) * nearRate;
			}
		}

		_player.SetWallAheadRate(m_lastRate);
	}

	void DriftWallBrake::DrawWallArea(const SRT& _wall, const Vector3& _playerPos, float _playerRadius) const
	{
		constexpr int STEPS = 5;				//	色を分ける段の数
		constexpr float THICKNESS = 0.4f;		//	地面に置く板の厚み
		constexpr float LIFT = 0.6f;			//	地面からの高さ
		constexpr float REACH_HEIGHT = 20.0f;	//	壁の下端がこれより高い物(天井など)は描かない

		const float bottom = _wall.pos.y - _wall.scale.y * 0.5f;
		if (bottom > _playerPos.y + REACH_HEIGHT)
		{
			return;
		}

		SRT rotation = _wall;
		rotation.scale = Vector3(1.0f, 1.0f, 1.0f);
		const Matrix4x4 matrix = rotation.GetMatrix();

		//	壁の面の向き: 局所のX軸・Z軸のうち、厚みが薄いほう
		const bool isThinX = _wall.scale.x <= _wall.scale.z;
		Vector3 normal = isThinX ? matrix.Right() : matrix.Forward();
		normal.y = 0.0f;
		if (normal.LengthSquared() < 1e-6f)
		{
			return;
		}
		normal.Normalize();

		//	プレイヤーがいる側にだけ描く(壁の裏側には描かない)
		if (normal.Dot(_playerPos - _wall.pos) < 0.0f)
		{
			normal = -normal;
		}

		const float halfThick = (isThinX ? _wall.scale.x : _wall.scale.z) * 0.5f;
		const float length = isThinX ? _wall.scale.z : _wall.scale.x;
		const float reach = m_range + _playerRadius;	//	面からエリアの端まで(車の中心の位置で表す)
		const float stepDepth = reach / STEPS;
		const float yaw = std::atan2(normal.x, normal.z);

		for (int i = 0; i < STEPS; i++)
		{
			const float offset = halfThick + stepDepth * (i + 0.5f);
			Vector3 center = _wall.pos + normal * offset;
			center.y = (std::max)(bottom, 0.0f) + LIFT;

			const Matrix4x4 box = Matrix4x4::CreateScale(length, THICKNESS, stepDepth)
				* Matrix4x4::CreateRotationY(yaw)
				* Matrix4x4::CreateTranslation(center);

			//	壁の近く(i = 0)ほど赤く濃く、端ほど黄色く薄くする
			const float far01 = static_cast<float>(i) / (STEPS - 1);
			BoxDrawerDrawUnlit(box, Color(1.0f, 0.85f * far01, 0.0f, 0.6f - 0.4f * far01));
		}
	}

	void DriftWallBrake::DrawArea(const Vector3& _playerPos,
		const std::vector<GameObjects::Wall*>& _walls,
		const std::vector<GameObjects::Tunnel*>& _tunnels,
		float _playerRadius) const
	{
		if (!m_isShowArea)
		{
			return;
		}

		System::EnsureBoxDrawerInitialized();
		Renderer::SetBlendState(BS_ALPHABLEND);

		for (auto* wall : _walls)
		{
			DrawWallArea(wall->GetSRT(), _playerPos, _playerRadius);
		}
		for (auto* tunnel : _tunnels)
		{
			for (const SRT& plate : tunnel->GetWallCollisionSRTs())
			{
				DrawWallArea(plate, _playerPos, _playerRadius);
			}
		}
	}

	void DriftWallBrake::DrawPanel()
	{
		ImGui::SetNextWindowPos(ImVec2(940.0f, 10.0f), ImGuiCond_FirstUseEver);
		ImGui::Begin("Drift Brake", nullptr, ImGuiWindowFlags_AlwaysAutoResize);

		ImGui::PushItemWidth(150.0f);
		ImGui::SliderFloat("Range", &m_range, 10.0f, 1000.0f, "%.0f");
		ImGui::SliderFloat("Min Rate", &m_minRate, 0.0f, 1.0f, "%.2f");
		ImGui::PopItemWidth();
		ImGui::Checkbox("Show Area (Debug Draw)", &m_isShowArea);

		ImGui::Separator();
		if (m_lastDistance >= 0.0f)
		{
			ImGui::Text("Wall ahead: %.0f", m_lastDistance);
		}
		else
		{
			ImGui::Text("Wall ahead: -");
		}
		ImGui::Text("Speed rate: %.2f", m_lastRate);

		ImGui::Separator();
		if (ImGui::Button("Save"))
		{
			m_message = Save() ? "Saved" : "Save failed";
		}
		ImGui::SameLine();
		if (ImGui::Button("Load"))
		{
			m_message = Load() ? "Loaded" : "Load failed (file not found)";
		}
		if (!m_message.empty())
		{
			ImGui::Text("%s", m_message.c_str());
		}

		ImGui::End();
	}

	bool DriftWallBrake::Load()
	{
		System::FileLoad::CSVReader csv;
		if (!csv.Load(CSV_PATH))
		{
			return false;
		}

		const std::vector<std::string> names = csv.GetColumn(0);
		const std::vector<std::string> values = csv.GetColumn(1);
		for (size_t row = 1; row < names.size() && row < values.size(); row++)
		{
			if (names[row] == "Range")
			{
				m_range = System::Convert::String::ToFloat(values[row]);
			}
			else if (names[row] == "MinRate")
			{
				m_minRate = System::Convert::String::ToFloat(values[row]);
			}
		}
		return true;
	}

	bool DriftWallBrake::Save() const
	{
		System::FileLoad::CSVReader csv;
		csv.AddRow({ "Name", "Value" });
		csv.AddRow({ "Range", std::to_string(m_range) });
		csv.AddRow({ "MinRate", std::to_string(m_minRate) });
		return csv.Save(CSV_PATH);
	}
}
