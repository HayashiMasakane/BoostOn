#include "GameObject/MidPoint.h"
#include "System/BoxDrawer.h"

namespace GameObjects
{
	void MidPoint::OnInit()
	{
	}

	void MidPoint::OnUninit()
	{
	}

	void MidPoint::OnUpdate(const std::uint64_t& _deltaTime)
	{
	}

	void MidPoint::OnDraw()
	{
		//	ゲーム中は見えない(当たり判定だけの箱)
	}

	void MidPoint::OnDebugDraw()
	{
		//	当たり判定の確認用に、赤いワイヤーフレームで表示する
		BoxDrawerDrawCollision(GetSRT().GetMatrix());
	}

	std::string MidPoint::GetTypeName() const
	{
		return "MidPoint";
	}
}
