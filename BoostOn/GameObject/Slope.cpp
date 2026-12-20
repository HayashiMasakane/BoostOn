#include "GameObject/Slope.h"
#include"System/Renderer.h"
#include"System/SlopeDrawer.h"
#include<cmath>
#include<algorithm>

namespace GameObjects
{
	//	メッシュ・シェーダ・マテリアルは、全ての坂で共有する(System/SlopeDrawer)。
	//	坂ごとにシェーダをコンパイルすると約150msかかるため、Wallと同じく、このクラスは描画部品を持たない
	void Slope::OnInit()
	{
	}

	void Slope::OnUninit()
	{

	}

	void Slope::OnUpdate(const std::uint64_t& _deltaTime)
	{

	}

	void Slope::OnDraw()
	{
		SlopeDrawerDraw(GetSRT().GetMatrix(), Color(0.55f, 0.55f, 0.6f, 1.0f));
	}

	void Slope::OnDebugDraw()
	{
		//	当たり判定(坂の表面と側面)を重ねて表示する
		SlopeDrawerDrawCollision(GetSRT().GetMatrix());
	}

	std::string Slope::GetTypeName() const
	{
		return "Slope";
	}

	bool Slope::IsWithinWidth(const Vector3& _worldPos)
	{
		Matrix4x4 inverse = GetSRT().GetMatrix().Invert();
		Vector3 local = Vector3::Transform(_worldPos, inverse);
		return std::fabs(local.x) <= 0.5f;
	}

	bool Slope::GetSurface(const Vector3& _worldPos, float& _outHeight, Vector3& _outNormal)
	{
		Matrix4x4 world = GetSRT().GetMatrix();
		Matrix4x4 inverse = world.Invert();

		//	ローカル座標(1x1x1のくさび)に直して、範囲内かを調べる
		Vector3 local = Vector3::Transform(_worldPos, inverse);
		//	底面と地面は同じ高さ(y=0)に置くので、底面ぎりぎり(浮動小数点の誤差で下にはみ出す)の位置も範囲内として扱う
		//	(余裕を持たせないと、地面を走るプレイヤーが側面や奥の壁を素通りしてしまう)
		const float bottomMargin = 1.0f / std::max(std::fabs(GetSRT().scale.y), 0.001f);
		if (std::fabs(local.x) > 0.5f || std::fabs(local.z) > 0.5f || local.y < -0.5f - bottomMargin)
		{
			return false;
		}

		//	表面のローカル座標は(x, z, z)。それをワールド座標に直して高さを得る
		Vector3 surface = Vector3::Transform(Vector3(local.x, local.z, local.z), world);
		_outHeight = surface.y;

		//	表面の接線(斜面方向と横方向)から、ワールド座標での法線を作る
		Vector3 slopeDir = Vector3::TransformNormal(Vector3(0.0f, 1.0f, 1.0f), world);
		Vector3 sideDir = Vector3::TransformNormal(Vector3(1.0f, 0.0f, 0.0f), world);
		Vector3 normal = slopeDir.Cross(sideDir);
		normal.Normalize();
		if (normal.y < 0.0f)
		{
			normal = -normal;
		}
		_outNormal = normal;

		return true;
	}

}
