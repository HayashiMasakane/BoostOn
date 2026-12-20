#include "GameObject/SpeedArea.h"
#include "System/BoxDrawer.h"

namespace GameObjects
{
    void SpeedArea::OnInit()
    {
        m_cube = std::make_unique<System::Primitive::Cube>();
    }

    void SpeedArea::OnUninit()
    {

    }

    void SpeedArea::OnUpdate(const std::uint64_t& _deltaTime)
    {

    }

    void SpeedArea::OnDraw()
    {
        //	ブーストエリアだとわかりやすいように黄色で描画する
        m_cube->Draw(GetSRT().GetMatrix(), Color(1.0f, 1.0f, 0.0f, 1.0f));
    }

    void SpeedArea::OnDebugDraw()
    {
    	//	Collision shape (red wireframe)
    	BoxDrawerDrawCollision(GetSRT().GetMatrix());
    }

    std::string SpeedArea::GetTypeName() const
    {
        return "SpeedArea";
    }

    /// <summary>
    /// 範囲内にいる間プレイヤーの速度にかける倍率をセットする
    /// </summary>
    /// <param name="_multiplier">速度の倍率</param>
    void SpeedArea::SetSpeedBoostMultiplier(float _multiplier)
    {
        m_speedBoostMultiplier = _multiplier;
    }

    /// <summary>
    /// 範囲内にいる間プレイヤーの速度にかける倍率を取得する
    /// </summary>
    /// <returns>m_speedBoostMultiplier</returns>
    float SpeedArea::GetSpeedBoostMultiplier()const
    {
        return m_speedBoostMultiplier;
    }

}
