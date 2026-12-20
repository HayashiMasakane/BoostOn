#include "GameObject/Tunnel.h"
#include "System/TunnelDrawer.h"

namespace GameObjects
{
    void Tunnel::OnInit()
    {
        m_pTunnel = std::make_unique<System::Primitive::Tunnel>();

        m_pWallLeft = std::make_unique<System::Primitive::Cube>();
        m_pWallRight = std::make_unique<System::Primitive::Cube>();
        m_pCeiling = std::make_unique<System::Primitive::Cube>();

        UpdateWallCollisionSRTs();
    }

    void Tunnel::OnUninit()
    {

    }

    void Tunnel::OnUpdate(const std::uint64_t& _deltaTime)
    {
        UpdateWallCollisionSRTs();

    }


    void Tunnel::OnDraw()
    {
        m_pTunnel->Draw(GetSRT().GetMatrix(), Color(1.0f, 1.0f, 1.0f, 1.0f));
    }

    void Tunnel::OnDebugDraw()
    {
        //	当たり判定確認用に、3枚のキューブも描画しておく
        //	Cube::Draw(SRT, Color)はSRTのscaleを無視してCube自身のm_width/m_height/m_depth
        //	（既定値1,1,1）で上書きしてしまうため、Matrix版を使ってscaleを正しく反映させる
        m_pWallLeft->Draw(m_wallLeftSRT.GetMatrix(), Color(1.0f, 0.0f, 0.0f, 1.0f));
        m_pWallRight->Draw(m_wallRightSRT.GetMatrix(), Color(1.0f, 0.0f, 0.0f, 1.0f));
        m_pCeiling->Draw(m_ceilingSRT.GetMatrix(), Color(1.0f, 0.0f, 0.0f, 1.0f));
    }

    /// <summary>
    /// 左の壁・右の壁・天井のSRTを、現在のトンネルの姿勢から計算してメンバーへ書き込む
    /// トンネルの姿勢（SRT.rot）に合わせて、ワールドの上方向に一番近い局所軸を天井、
    /// もう一方の局所軸を左右として使う（トンネルがどんな向きに置かれていても正しく動く）
    /// </summary>
    void Tunnel::UpdateWallCollisionSRTs()
    {
        SRT tunnelSRT = GetSRT();
        const float radius = tunnelSRT.scale.x;
        const float height = tunnelSRT.scale.y;
        const float thickness = radius * TUNNEL_THICKNESS_RATIO;

        //	円周に沿った幅いっぱい（直径分）だと隣の板と大きく重なって不格好になるので、
        //	円に内接する正方形に近い幅（直径の約70%）に抑える
        const float span = radius * 1.4f;

        Matrix4x4 rotMtx = Matrix4x4::CreateFromYawPitchRoll(tunnelSRT.rot.y, tunnelSRT.rot.x, tunnelSRT.rot.z);

        //	トンネルの断面を構成する2つの局所軸（局所X・局所Z）をワールド空間に変換する
        Vector3 localXInWorld = Vector3::Transform(Vector3(1.0f, 0.0f, 0.0f), rotMtx);
        Vector3 localZInWorld = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), rotMtx);
        Vector3 lengthDir = Vector3::Transform(Vector3(0.0f, 1.0f, 0.0f), rotMtx);	//	トンネルの長さ方向（局所Y）

        //	トンネルの中心（長さ方向の真ん中）
        Vector3 center = tunnelSRT.pos + lengthDir * (height * 0.5f);

        //	局所X・局所Zのうち、ワールドの上方向により近い方を天井方向として使う
        bool xIsUp = fabs(localXInWorld.y) > fabs(localZInWorld.y);

        Vector3 upDir = xIsUp ? localXInWorld : localZInWorld;
        if (upDir.y < 0.0f) { upDir = -upDir; }
        upDir.Normalize();

        Vector3 sideDir = xIsUp ? localZInWorld : localXInWorld;
        sideDir.Normalize();

        SRT wallSRT;
        wallSRT.rot = tunnelSRT.rot;

        if (xIsUp)
        {
            //	天井（局所X方向が上）：局所Xが薄く、局所Zがspan幅
            wallSRT.pos = center + upDir * (radius + thickness * 0.5f);
            wallSRT.scale = Vector3(thickness, height, span);
            m_ceilingSRT = wallSRT;

            //	左右の壁（局所Z方向）：局所Zが薄く、局所Xがspan幅
            wallSRT.scale = Vector3(span, height, thickness);

            wallSRT.pos = center - sideDir * (radius + thickness * 0.5f);
            m_wallLeftSRT = wallSRT;

            wallSRT.pos = center + sideDir * (radius + thickness * 0.5f);
            m_wallRightSRT = wallSRT;
        }
        else
        {
            //	天井（局所Z方向が上）：局所Zが薄く、局所Xがspan幅
            wallSRT.pos = center + upDir * (radius + thickness * 0.5f);
            wallSRT.scale = Vector3(span, height, thickness);
            m_ceilingSRT = wallSRT;

            //	左右の壁（局所X方向）：局所Xが薄く、局所Zがspan幅
            wallSRT.scale = Vector3(thickness, height, span);

            wallSRT.pos = center - sideDir * (radius + thickness * 0.5f);
            m_wallLeftSRT = wallSRT;

            wallSRT.pos = center + sideDir * (radius + thickness * 0.5f);
            m_wallRightSRT = wallSRT;
        }
    }

    /// <summary>
    /// 左の壁・右の壁・天井の当たり判定用SRTを取得する
    /// </summary>
    std::array<SRT, 3> Tunnel::GetWallCollisionSRTs() const
    {
        return { m_wallLeftSRT, m_wallRightSRT, m_ceilingSRT };
    }

	std::string Tunnel::GetTypeName() const
	{
		return "Tunnel";
	}

}
