#pragma once

/**
 * @file OneWayWall.h
 * @brief 一方通行の壁。同じ向きの法線を持つ三角形2枚の板
 *
 * 法線の側(表)から法線に逆らって進むとぶつかり、法線の向き(裏から表)へは通り抜ける。
 * 板は表からだけ見える(裏から見ると透明)。
 * 大きさはSRTのscale(x=幅, y=高さ)。判定はシーンが、GetCorners の三角形2枚と Collision の関数で行う。
 */

#include <array>
#include <string>
#include <vector>
#include "System/GameObject.h"
#include "System/CommonTypes.h"

namespace GameObjects
{
	class OneWayWall :public System::GameObject::GameObject
	{
	private:
		bool m_isReversed = false;		//	trueなら、通れる向き(法線)を回転の前後逆にする
		float m_arrowDegrees = 0.0f;	//	板に描く矢印の向き(度)。表から見て 0=上, 90=右, 180=下, 270=左

	private:
		void OnInit()override;
		void OnUninit()override {}
		void OnUpdate(const std::uint64_t& _deltaTime)override {}
		void OnDraw()override;
		void OnDebugDraw() override;

	public:
		std::string GetTypeName() const override { return "OneWayWall"; }

		//	半透明なので、ほかのオブジェクトの後に描く
		bool IsTransparent() const override { return true; }

		//	表を向いた回転と位置(大きさは含まない)。局所+Zが法線、局所Xが幅の向き
		Matrix4x4 GetFrontMatrix();

		//	板の4頂点(ワールド座標)。三角形は(0,1,2)と(0,2,3)。_marginだけ上下左右に広げる
		std::array<Vector3, 4> GetCorners(float _margin);

		//	法線(通れる向き)
		Vector3 GetNormal();

		//	専用設定(CSV・パターンに保存する)
		std::vector<std::string> GetExtraColumnNames() const override { return { "Reversed", "ArrowAngle" }; }
		std::vector<std::string> GetExtraValues() const override;
		void SetExtraValues(const std::vector<std::string>& _values) override;

		bool HasTuning() const override { return true; }
		void DebugDrawTuningUI() override;
	};
}
