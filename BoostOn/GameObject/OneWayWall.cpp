#include "GameObject/OneWayWall.h"
#include "System/OneWayWallDrawer.h"
#include "System/BoxDrawer.h"
#include "System/StringConverter.h"
#include "System/imgui/imgui.h"
#include <algorithm>

namespace GameObjects
{
	void OneWayWall::OnInit()
	{
		OneWayWallDrawerInit();
	}

	Matrix4x4 OneWayWall::GetFrontMatrix()
	{
		SRT srt = GetSRT();
		srt.scale = Vector3(1.0f, 1.0f, 1.0f);
		const Matrix4x4 flip = m_isReversed ? Matrix4x4::CreateRotationY(DirectX::XM_PI) : Matrix4x4::Identity;
		return flip * srt.GetMatrix();
	}

	std::array<Vector3, 4> OneWayWall::GetCorners(float _margin)
	{
		const SRT srt = GetSRT();
		const float halfWidth = srt.scale.x * 0.5f + _margin;
		const float halfHeight = srt.scale.y * 0.5f + _margin;
		const Matrix4x4 front = GetFrontMatrix();
		return {
			Vector3::Transform(Vector3(-halfWidth, halfHeight, 0.0f), front),
			Vector3::Transform(Vector3(halfWidth, halfHeight, 0.0f), front),
			Vector3::Transform(Vector3(halfWidth, -halfHeight, 0.0f), front),
			Vector3::Transform(Vector3(-halfWidth, -halfHeight, 0.0f), front) };
	}

	Vector3 OneWayWall::GetNormal()
	{
		Vector3 normal = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), GetFrontMatrix());
		normal.Normalize();
		return normal;
	}

	void OneWayWall::OnDraw()
	{
		const SRT srt = GetSRT();
		const Matrix4x4 front = GetFrontMatrix();

		OneWayWallDrawerDrawPanel(Matrix4x4::CreateScale(srt.scale.x, srt.scale.y, 1.0f) * front, Color(0.0f, 0.8f, 1.0f, 0.35f));

		//	矢印は、板の短い辺に合わせた大きさで、板より少し手前(表側)に描く
		const float size = (std::min)(srt.scale.x, srt.scale.y) * 0.8f;
		const Matrix4x4 arrow =
			Matrix4x4::CreateScale(size, size, 1.0f) *
			Matrix4x4::CreateRotationZ(DirectX::XMConvertToRadians(m_arrowDegrees)) *
			Matrix4x4::CreateTranslation(Vector3(0.0f, 0.0f, 0.1f)) *
			front;
		OneWayWallDrawerDrawArrow(arrow, Color(1.0f, 1.0f, 1.0f, 0.9f));
	}

	void OneWayWall::OnDebugDraw()
	{
		const SRT srt = GetSRT();
		const Matrix4x4 front = GetFrontMatrix();

		//	板の範囲と、法線の向き(板の中心から表へ伸びる線)
		BoxDrawerDrawCollision(Matrix4x4::CreateScale(srt.scale.x, srt.scale.y, 0.2f) * front);
		BoxDrawerDrawUnlit(Matrix4x4::CreateScale(0.5f, 0.5f, 10.0f) * Matrix4x4::CreateTranslation(Vector3(0.0f, 0.0f, 5.0f)) * front,
			Color(1.0f, 1.0f, 0.0f, 1.0f));
	}

	std::vector<std::string> OneWayWall::GetExtraValues() const
	{
		return { m_isReversed ? "1" : "0", std::to_string(m_arrowDegrees) };
	}

	void OneWayWall::SetExtraValues(const std::vector<std::string>& _values)
	{
		if (_values.size() > 0 && !_values[0].empty())
		{
			m_isReversed = System::Convert::String::ToFloat(_values[0]) >= 0.5f;
		}
		if (_values.size() > 1 && !_values[1].empty())
		{
			m_arrowDegrees = System::Convert::String::ToFloat(_values[1]);
		}
	}

	void OneWayWall::DebugDrawTuningUI()
	{
		ImGui::Checkbox("Reverse pass direction", &m_isReversed);
		ImGui::SliderFloat("Arrow angle", &m_arrowDegrees, 0.0f, 360.0f, "%.0f");
		ImGui::TextUnformatted("0=Up 90=Right 180=Down 270=Left");
	}
}
