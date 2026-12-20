#include "GameObject/CameraPointGroup.h"
#include "System/BoxDrawer.h"
#include "System/Collision.h"
#include "System/Renderer.h"
#include "System/StringConverter.h"

namespace GameObjects
{
    void CameraPointGroup::OnInit()
    {
        m_cube = std::make_unique<System::Primitive::Cube>();
    }

    void CameraPointGroup::OnUninit()
    {

    }

    void CameraPointGroup::OnUpdate(const std::uint64_t& _deltaTime)
    {

    }

    void CameraPointGroup::OnDraw()
    {
        //	範囲を示すだけのオブジェクトなので、本番用の見た目はない(可視化はOnDebugDraw)
    }

    void CameraPointGroup::OnDebugDraw()
    {
        //	範囲だけが分かればよいので、CameraPoint(緑)・SpeedArea(黄)と見分けやすいシアンのワイヤーフレームで描画する
        //	Boxの内側(プレイヤーやカメラがBoxの中にいる状態)でも見えるよう、描画中だけカリングを切る
        Renderer::DisableCulling(false);
        Renderer::SetFillMode(D3D11_FILL_WIREFRAME);
        //	裏面はライトの向きによって真っ黒になるので、ライティングを受けない描画で色をそのまま出す
        BoxDrawerDrawUnlit(GetSRT().GetMatrix(), Color(0.0f, 1.0f, 1.0f, 1.0f));
        Renderer::SetFillMode(D3D11_FILL_SOLID);
        Renderer::DisableCulling(true);
    }

    std::string CameraPointGroup::GetTypeName() const
    {
        return "CameraPointGroup";
    }

    std::vector<std::string> CameraPointGroup::GetExtraColumnNames() const
    {
        return { "PointTurnSpeed" };
    }

    std::vector<std::string> CameraPointGroup::GetExtraValues() const
    {
        return { std::to_string(m_pointTurnSpeed) };
    }

    void CameraPointGroup::SetExtraValues(const std::vector<std::string>& _values)
    {
        //	空欄や不正な値のときは、初期値(0 = 共通値を使う)のままにする
        if (_values.size() > 0 && !_values[0].empty())
        {
            try
            {
                m_pointTurnSpeed = System::Convert::String::ToFloat(_values[0]);
            }
            catch (const std::exception&)
            {
            }
        }
    }

    /// <summary>
    /// 指定した座標が、このグループのBoxの中にあるかを調べる
    /// Boxの解釈はSpeedAreaと同じ(SRTのscaleをそのままOBBの大きさとして渡す)
    /// </summary>
    /// <param name="_pos">調べる座標(プレイヤーの座標など)</param>
    /// <returns>Boxの中ならtrue</returns>
    bool CameraPointGroup::Contains(const Vector3& _pos)
    {
        SRT srt = GetSRT();
        System::Collision::BoundingBoxOBB box =
            System::Collision::SetOBB(srt.rot, srt.pos, srt.scale.x, srt.scale.y, srt.scale.z);

        //	点として扱いたいので、半径0の球で判定する
        System::Collision::BoundingSphere point;
        point.center = _pos;
        point.radius = 0.0f;

        return System::Collision::CollisionSphereOBB(point, box);
    }

}
