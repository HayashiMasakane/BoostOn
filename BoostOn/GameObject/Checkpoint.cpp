#include "GameObject/Checkpoint.h"
#include "System/BoxDrawer.h"

namespace GameObjects
{
	void Checkpoint::OnInit()
	{
	}

	void Checkpoint::OnUninit()
	{
	}

	void Checkpoint::OnUpdate(const std::uint64_t& _deltaTime)
	{
	}

	void Checkpoint::OnDraw()
	{
		//	ゲーム中は見えない(当たり判定だけの箱。MidPointと同じ)
	}

	void Checkpoint::OnDebugDraw()
	{
		//	位置の確認用に、当たり判定の箱を、赤いワイヤーフレームだけで表示する(Debug Drawがオンのときだけ)
		BoxDrawerDrawCollision(GetSRT().GetMatrix());
	}

	std::string Checkpoint::GetTypeName() const
	{
		return "Checkpoint";
	}

	/// <summary>
	/// プレイヤーが触れたかどうかをセットする
	/// </summary>
	/// <param name="_activated">触れたならtrue</param>
	void Checkpoint::SetActivated(bool _activated)
	{
		m_isActivated = _activated;
	}

	/// <summary>
	/// プレイヤーが触れたかどうかを取得する
	/// </summary>
	/// <returns>m_isActivated</returns>
	bool Checkpoint::IsActivated()const
	{
		return m_isActivated;
	}

	/// <summary>
	/// リスポーン後にプレイヤーが向く向き(ラジアン)を取得する
	/// </summary>
	/// <returns>SRTの回転のY</returns>
	float Checkpoint::GetRespawnYaw()
	{
		return GetSRT().rot.y;
	}

	/// <summary>
	/// 戻る位置を、箱の中心とは別に決める
	/// </summary>
	void Checkpoint::SetRespawnPosition(const Vector3& _pos)
	{
		m_respawnPosition = _pos;
		m_hasRespawnPosition = true;
	}

	/// <summary>
	/// 戻る位置を取得する
	/// </summary>
	/// <returns>決めた位置。決めていなければSRTの位置</returns>
	Vector3 Checkpoint::GetRespawnPosition()
	{
		return m_hasRespawnPosition ? m_respawnPosition : GetSRT().pos;
	}
}
