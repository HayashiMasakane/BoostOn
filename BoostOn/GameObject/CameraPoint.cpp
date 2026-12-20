#include "GameObject/CameraPoint.h"
#include "GameObject/MonitorObject.h"
#include "System/imgui/imgui.h"
#include "System/Renderer.h"
#include "System/SphereDrawer.h"
#include "System/ConeDrawer.h"
#include "System/StringConverter.h"

namespace GameObjects
{
    namespace
    {
        //	2点を、指定した太さの細長い立方体で結んで描画する(レールや補助線の描画に使う)
        void DrawBar(const Vector3& _from, const Vector3& _to, float _thickness, const Color& _color)
        {
            Vector3 segmentVec = _to - _from;
            float segmentLength = segmentVec.Length();

            if (segmentLength <= 0.0001f)
            {
                return;
            }

            Vector3 direction = segmentVec / segmentLength;
            //	真上・真下に伸びるときは上方向と平行になって向きが定まらないので、別の軸を使う
            Vector3 up = (std::abs(direction.y) > 0.99f) ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);

            Matrix4x4 segmentMtx =
                Matrix4x4::CreateScale(_thickness, _thickness, segmentLength) *
                Matrix4x4::CreateWorld((_from + _to) * 0.5f, direction, up);

            System::Primitive::Cube cube;
            cube.Draw(segmentMtx, _color);
        }
    }

    CameraPoint::CameraPoint()
    {
        //	触れるまでは無効。注視点は使わない(ふだんの追従カメラの向きのまま)
        m_cameraPosition.SetPositionEnabled(false);
        m_cameraPosition.SetLookatEnabled(false);
        m_cameraPosition.SetPriority(1);
        m_railPosition.SetPositionEnabled(false);
        m_railPosition.SetLookatEnabled(false);
        m_railPosition.SetPriority(1);
    }

    void CameraPoint::OnInit()
    {
        m_cube = std::make_unique<System::Primitive::Cube>();
        m_modelShader = Shader::Load("shader/toonVS.hlsl", "shader/toonPS.hlsl");
        m_model3D.SetId("Drone_embedded.fbx");
        m_model3D.SetDirectoryFile("Asset/model/Drone_embedded.fbx", "Asset/model/");
        m_model3D.Init("Drone_embedded.fbx", "Asset/model/Drone_embedded.fbx", "Asset/model/", true);
    }

    void CameraPoint::OnUninit()
    {
        //	共有しているシェーダを手放す(他に使っているオブジェクトがいれば残り、最後の1つなら解放される)
        m_modelShader.reset();
    }

    void CameraPoint::OnUpdate(const std::uint64_t& _deltaTime)
    {

        SyncCameraPosition();
    }

    void CameraPoint::OnDraw()
    {
        //	ドローンのモデルは元が大きいので、ポイントの大きさより縮めて描く(当たり判定などの大きさは変えない)
        constexpr float DRONE_MODEL_SCALE = 0.04f;	//	ポイントの倍率5のとき、車と同じくらいの大きさ
        SRT modelSrt = GetSRT();
        modelSrt.scale *= DRONE_MODEL_SCALE;
        m_modelShader->SetGPU();
        m_model3D.Draw(modelSrt.GetMatrix());

        //	カメラの模型(テスト)。カメラ位置の座標に置き、円錐の頂点を、渡された座標(プレイヤー)へ常に向ける
        if (m_hasFaceTarget)
        {
            SyncCameraPosition();
            const float coneRadius = 5.0f;
            const float coneLength = 15.0f;
            //	カメラ位置(CameraPosition)のオフセットを足した座標。実際にカメラが置かれる位置
            const Vector3 position = m_cameraPosition.GetCameraPosition();
            Vector3 direction = m_faceTarget - position;
            if (direction.LengthSquared() > 0.0001f)
            {
                direction.Normalize();
                //	真上・真下を向くときは上方向と平行になって向きが定まらないので、別の軸を使う
                const Vector3 up = (std::abs(direction.y) > 0.99f) ? Vector3(0.0f, 0.0f, 1.0f) : Vector3(0.0f, 1.0f, 0.0f);
                const Matrix4x4 mtx = Matrix4x4::CreateScale(coneRadius, coneRadius, coneLength) * Matrix4x4::CreateWorld(position, direction, up);
                ConeDrawerDraw(mtx, Color(0.2f, 0.8f, 1.0f, 1.0f));
            }
        }
    }

    void CameraPoint::OnDebugDraw()
    {
        //	壁と見分けやすいように緑色で描画する
        m_cube->Draw(GetSRT().GetMatrix(), Color(0.0f, 1.0f, 0.0f, 1.0f));

        //	当たり判定(球)は、判定と同じ中心・半径のワイヤーフレームの球で可視化する
        SphereDrawerDrawWire(GetSRT().pos, m_hitRadius, Color(1.0f, 1.0f, 0.0f, 1.0f));

        //	このポイントのカメラ位置の目印(カメラ自身の位置は、実際のカメラとは別に常に描く)
        SyncCameraPosition();
        m_cameraPosition.DebugDraw(true);
    }
    void CameraPoint::SetRailPosition(const Vector3& _eyeWorld)
    {
        //	座標=カメラを置く位置、向きとオフセットは0にして、そのまま使えるようにする
        SRT srt;
        srt.pos = _eyeWorld;
        m_railPosition.SetSRT(srt);
        m_railPosition.SetOffset(Vector3(0.0f, 0.0f, 0.0f));
        m_railPosition.SetBlendTime(m_cameraPosition.GetBlendTime());
        m_railPosition.SetPositionEnabled(true);
    }

    void CameraPoint::ClearRailPosition()
    {
        m_railPosition.SetPositionEnabled(false);
    }

    void CameraPoint::GetDebugUIs()
    {
        SetDebugUI("Camera Position", [this]() { SyncCameraPosition(); m_cameraPosition.DebugDrawTuningUI(true); });
        SetDebugUI("Sub Camera", [this]()
            {
                //	名前を選ぶと、このポイントはサブカメラ用になる(Noneはメインカメラ用)
                int index = (m_subCameraName == SUB_CAMERA_SURVEILLANCE) ? 1 : 0;
                if (ImGui::Combo("Sub Camera", &index, "None\0Surveillance\0"))
                {
                    m_subCameraName = (index == 1) ? SUB_CAMERA_SURVEILLANCE : "";
                }
            });
    }


    std::string CameraPoint::GetTypeName() const
    {
        return "CameraPoint";
    }

    //	順番は、パターンのCSVに書かれた「10列目以降」と同じ。OffsetRight/Up/Backはカメラ位置(CameraPosition)のオフセットで、
    //	古い列(SnapSpeedなど)は使わなくなったので無い。後ろの列(Look以降)は、無くても初期値で読める
    std::vector<std::string> CameraPoint::GetExtraColumnNames() const
    {
        return { "HitRadius", "NextPointName", "GroupName", "OffsetRight", "OffsetUp", "OffsetBack", "GroupLookat",
            "LookRight", "LookUp", "LookBack", "BlendTime", "Priority", "SubCameraName" };
    }

    std::vector<std::string> CameraPoint::GetExtraValues() const
    {
        const Vector3& offset = m_cameraPosition.GetOffset();
        const Vector3& look = m_cameraPosition.GetLook();
        return { std::to_string(m_hitRadius), m_nextPointName, m_groupName,
            std::to_string(offset.x), std::to_string(offset.y), std::to_string(offset.z),
            std::string(m_isLookatTarget ? "1" : "0"),
            std::to_string(look.x), std::to_string(look.y), std::to_string(look.z),
            std::to_string(m_cameraPosition.GetBlendTime()), std::to_string(m_cameraPosition.GetPriority()), m_subCameraName };
    }


    void CameraPoint::SetExtraValues(const std::vector<std::string>& _values)
    {
        //	空欄や不正な値のときは、初期値のままにする
        const auto readFloat = [&](size_t _index, float _default)
        {
            if (_values.size() > _index && !_values[_index].empty())
            {
                try
                {
                    return System::Convert::String::ToFloat(_values[_index]);
                }
                catch (const std::exception&)
                {
                }
            }
            return _default;
        };

        m_hitRadius = readFloat(0, m_hitRadius);

        if (_values.size() > 1)
        {
            m_nextPointName = _values[1];
        }

        if (_values.size() > 2)
        {
            m_groupName = _values[2];
        }

        //	カメラ位置のオフセット(古いCSVにはこの列が無く、空欄で渡されるので、その場合は0のままにする)
        const Vector3 offset = m_cameraPosition.GetOffset();
        m_cameraPosition.SetOffset(Vector3(readFloat(3, offset.x), readFloat(4, offset.y), readFloat(5, offset.z)));

        //	グループ内の注視点の向け先にするか(空欄ならtrue(向ける)のまま)
        if (_values.size() > 6 && !_values[6].empty())
        {
            m_isLookatTarget = (_values[6] != "0");
        }

        //	カメラ位置のルック・切り替え時間・優先度(古いCSVにはこの列が無いので、その場合は初期値のままにする)
        const Vector3 look = m_cameraPosition.GetLook();
        m_cameraPosition.SetLook(Vector3(readFloat(7, look.x), readFloat(8, look.y), readFloat(9, look.z)));
        m_cameraPosition.SetBlendTime(readFloat(10, m_cameraPosition.GetBlendTime()));
        m_cameraPosition.SetPriority(static_cast<int>(readFloat(11, static_cast<float>(m_cameraPosition.GetPriority()))));

        if (_values.size() > 12)
        {
            m_subCameraName = _values[12];
        }
    }

    /// <summary>
    /// 自分から、指定した次のポイントまでを直線で結んでレールとして描画する
    /// （始点→中間点→…→終点、と複数のCameraPointを鎖状に繋ぐことで疑似的に曲線を作る）
    /// </summary>
    /// <param name="_pNext">レールの次のポイントとして使うCameraPoint(名前解決は呼び出し側で済ませておくこと)</param>
    void CameraPoint::DrawRail(CameraPoint* _pNext)
    {
        if (_pNext == nullptr)
        {
            return;
        }

        //	当たり判定の球(黄色)と見分けやすいようにオレンジ色で描画する
        DrawBar(GetSRT().pos, _pNext->GetSRT().pos, 3.0f, Color(1.0f, 0.5f, 0.0f, 1.0f));
    }

    /// <summary>
    /// オフセットを足した位置(実際にカメラが通る位置)を結ぶレールを、中心のレールとは別に描画する(デバッグ表示)
    /// 各ポイントの中心とオフセット位置もつなぎ、どのポイントのオフセットかが分かるようにする
    /// オフセットはプレイヤーの向き基準なので、ワールド座標に直したものを呼び出し側から渡してもらう
    /// </summary>
    /// <param name="_pNext">レールの次のポイント(nullなら、自分のオフセット位置だけ描画する)</param>
    /// <param name="_selfOffsetWorld">自分のオフセット(ワールド座標に直したもの)</param>
    /// <param name="_nextOffsetWorld">次のポイントのオフセット(ワールド座標に直したもの)</param>
    void CameraPoint::DrawOffsetRail(CameraPoint* _pNext, const Vector3& _selfOffsetWorld, const Vector3& _nextOffsetWorld)
    {
        const Color offsetColor(0.0f, 0.9f, 1.0f, 1.0f);		//	水色。中心のレール(オレンジ)・当たり判定(黄)と見分ける
        const Color connectColor(0.6f, 0.6f, 0.6f, 1.0f);		//	中心とオフセット位置をつなぐ線(灰色)

        Vector3 selfOffsetPos = GetSRT().pos + _selfOffsetWorld;
        DrawBar(GetSRT().pos, selfOffsetPos, 1.0f, connectColor);

        //	オフセット位置の目印
        System::Primitive::Cube marker;
        marker.Draw(Matrix4x4::CreateScale(8.0f) * Matrix4x4::CreateTranslation(selfOffsetPos), offsetColor);

        if (_pNext != nullptr)
        {
            Vector3 nextOffsetPos = _pNext->GetSRT().pos + _nextOffsetWorld;
            DrawBar(selfOffsetPos, nextOffsetPos, 3.0f, offsetColor);
        }
    }

}
