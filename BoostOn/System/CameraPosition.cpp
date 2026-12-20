#include "System/CameraPosition.h"
#include "System/CameraPositionManager.h"
#include "System/Camera.h"
#include "System/Renderer.h"
#include "System/DebugUI.h"
#include "System/LoadFile.h"
#include "System/StringConverter.h"
#include <cmath>
#include <filesystem>

namespace System
{
	CameraPosition::CameraPosition()
	{
		CameraPositionManager::GetInstance().Add(this);
	}

	CameraPosition::~CameraPosition()
	{
		CameraPositionManager::GetInstance().Remove(this);
	}

	Vector3 CameraPosition::ToWorld(const Vector3& _local) const
	{
		const Vector3 forward(std::sin(m_srt.rot.y), 0.0f, std::cos(m_srt.rot.y));
		const Vector3 right(forward.z, 0.0f, -forward.x);
		return m_srt.pos + right * _local.x + Vector3(0.0f, _local.y, 0.0f) - forward * _local.z;
	}

	Vector3 CameraPosition::GetCameraPosition() const
	{
		return ToWorld(m_offset);
	}

	Vector3 CameraPosition::GetLookatPosition() const
	{
		return ToWorld(m_look);
	}

	void CameraPosition::Apply(Camera& _camera) const
	{
		if (m_isPositionEnabled)
		{
			_camera.SetPosition(GetCameraPosition());
		}
		if (m_isLookatEnabled)
		{
			_camera.SetLookat(GetLookatPosition());
		}
	}

	bool CameraPosition::Save(const std::string& _path) const
	{
		//	保存先のフォルダが無ければ作る
		const std::filesystem::path parent = std::filesystem::path(_path).parent_path();
		if (!parent.empty())
		{
			std::error_code ec;
			std::filesystem::create_directories(parent, ec);
		}

		FileLoad::CSVReader csv;
		csv.AddRow({ "Name", "Value" });
		csv.AddRow({ "LookRight", std::to_string(m_look.x) });
		csv.AddRow({ "LookUp", std::to_string(m_look.y) });
		csv.AddRow({ "LookBack", std::to_string(m_look.z) });
		csv.AddRow({ "PositionEnabled", m_isPositionEnabled ? "1" : "0" });
		csv.AddRow({ "LookatEnabled", m_isLookatEnabled ? "1" : "0" });
		csv.AddRow({ "Priority", std::to_string(m_priority) });
		csv.AddRow({ "BlendTime", std::to_string(m_blendTime) });
		return csv.Save(_path);
	}

	bool CameraPosition::Load(const std::string& _path)
	{
		FileLoad::CSVReader csv;
		if (!csv.Load(_path))
		{
			return false;
		}

		const std::vector<std::string> names = csv.GetColumn(0);
		const std::vector<std::string> values = csv.GetColumn(1);

		//	1行目はヘッダ。名前が一致した項目だけ上書きする
		for (size_t row = 1; row < names.size() && row < values.size(); row++)
		{
			if (names[row] == "LookRight") { m_look.x = Convert::String::ToFloat(values[row]); }
			else if (names[row] == "LookUp") { m_look.y = Convert::String::ToFloat(values[row]); }
			else if (names[row] == "LookBack") { m_look.z = Convert::String::ToFloat(values[row]); }
			else if (names[row] == "PositionEnabled") { m_isPositionEnabled = Convert::String::ToFloat(values[row]) != 0.0f; }
			else if (names[row] == "LookatEnabled") { m_isLookatEnabled = Convert::String::ToFloat(values[row]) != 0.0f; }
			else if (names[row] == "Priority") { m_priority = static_cast<int>(Convert::String::ToFloat(values[row])); }
			else if (names[row] == "BlendTime") { SetBlendTime(Convert::String::ToFloat(values[row])); }
		}
		return true;
	}

	void CameraPosition::DebugDraw(bool _drawCamera)
	{
		if (!m_cube)
		{
			m_cube = std::make_unique<Primitive::Cube>();
		}

		const Color positionColor(1.0f, 0.9f, 0.0f, 1.0f);	//	黄: カメラポジションの位置
		const Color cameraColor(0.0f, 0.9f, 1.0f, 1.0f);	//	水色: カメラ自身の位置(オフセット)
		const Color lookColor(1.0f, 1.0f, 1.0f, 1.0f);		//	白: ルック

		const Vector3 cameraPos = GetCameraPosition();
		const Vector3 lookPos = GetLookatPosition();

		auto drawPoint = [this](const Vector3& _pos, float _size, const Color& _color)
			{
				m_cube->Draw(Matrix4x4::CreateScale(_size) * Matrix4x4::CreateTranslation(_pos), _color);
			};
		auto drawLine = [this](const Vector3& _from, const Vector3& _to, const Color& _color)
			{
				Vector3 dir = _to - _from;
				const float length = dir.Length();
				if (length < 0.0001f)
				{
					return;
				}
				dir /= length;
				const Vector3 up = (std::abs(dir.y) > 0.99f) ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
				m_cube->Draw(Matrix4x4::CreateScale(0.4f, 0.4f, length) * Matrix4x4::CreateWorld((_from + _to) * 0.5f, dir, up), _color);
			};

		//	車の中にある点も見えるように、奥行きを無視して重ねて描く
		Renderer::SetDepthEnable(false);
		if (_drawCamera)
		{
			drawLine(m_srt.pos, cameraPos, positionColor);	//	位置 → カメラ(オフセット)
			drawLine(cameraPos, lookPos, cameraColor);		//	カメラ → ルック(視線)
			drawPoint(cameraPos, 6.0f, cameraColor);
		}
		//	位置とルックが同じ場所でも両方見えるように、ルックを小さくして後に描く
		drawPoint(m_srt.pos, 4.0f, positionColor);
		drawPoint(lookPos, 2.0f, lookColor);
		Renderer::SetDepthEnable(true);
	}

	void CameraPosition::DebugDrawTuningUI(bool _isOwnedByObject)
	{
		if (_isOwnedByObject)
		{
			//	有効の切り替えは持ち主(触れたかどうか)が決める。保存も持ち主のデータに入るので、ここには出さない
			ImGui::InputInt("Priority", &m_priority);
			if (ImGui::InputFloat("Blend time (s)", &m_blendTime, 0.1f, 0.5f, "%.2f"))
			{
				SetBlendTime(m_blendTime);
			}
			ImGui::Text("Position: %.1f, %.1f, %.1f", m_srt.pos.x, m_srt.pos.y, m_srt.pos.z);
			ImGui::DragFloat3("Offset R/U/B", &m_offset.x, 0.5f);
			ImGui::DragFloat3("Look R/U/B", &m_look.x, 0.5f);
			ImGui::Text("yellow:pos  cyan:camera  white:look");
			return;
		}

		ImGui::Checkbox("Position enabled", &m_isPositionEnabled);
		ImGui::Checkbox("Lookat enabled", &m_isLookatEnabled);
		ImGui::InputInt("Priority", &m_priority);
		if (ImGui::InputFloat("Blend time (s)", &m_blendTime, 0.1f, 0.5f, "%.2f"))
		{
			SetBlendTime(m_blendTime);
		}
		ImGui::Text("Position: %.1f, %.1f, %.1f", m_srt.pos.x, m_srt.pos.y, m_srt.pos.z);
		ImGui::Text("Offset (right, up, back): %.1f, %.1f, %.1f", m_offset.x, m_offset.y, m_offset.z);
		ImGui::DragFloat3("Look R/U/B", &m_look.x, 0.5f);
		if (ImGui::Button("Save"))
		{
			m_fileMessage = Save(GetDefaultPath()) ? "Saved" : "Save failed";
		}
		ImGui::SameLine();
		if (ImGui::Button("Load"))
		{
			m_fileMessage = Load(GetDefaultPath()) ? "Loaded" : "Load failed";
		}
		ImGui::SameLine();
		ImGui::TextUnformatted(m_fileMessage.c_str());
		ImGui::Text("yellow:pos  cyan:camera  white:look");
	}
}
