#include "renderer.h"
#include "camera.h"
#include "../application.h"
#include"System/RandomEngine.h"
#include"System/FPS.h"
#include"System/InputManager.h"
#include"System/MouseInput.h"
#include"System/imgui/imgui.h"
#include<algorithm>

void Camera::Init()
{
	m_fieldOfView = 45.0f;
	m_counterWeightSpeed = DEFAULT_COUNTER_WEIGHT_SPEED;
	ResetCounterWeight();
}

void Camera::Uninit()
{

}


void Camera::Update(const float& _time)
{

	// カメラシェイクの実装
	{
		if (m_cameraShake.alive)
		{
			// ランダムエンジン取得
			auto& rng = System::RandomEngine::tls();

			// ランダム方向（-1.0 ～ +1.0）
			float rx = rng.uniformReal(-1.0, 1.0);
			float ry = rng.uniformReal(-1.0, 1.0);
			float rz = rng.uniformReal(-1.0, 1.0); // 奥行き方向用

			// 揺れの速さを時間で変化させる
			float t = m_cameraShake.shakeDuration;

			// ランダム揺れを作る（sin と混ぜると自然）
			float shakeX = rx * sinf(t) * m_cameraShake.shakeAmpX;
			float shakeY = ry * sinf(t) * m_cameraShake.shakeAmpY;
			float shakeZ = rz * sinf(t) * m_cameraShake.shakeAmpZ; // 奥行き方向の揺れ

			// ---- カメラのローカル軸を作る ----
			Vector3 forward = (m_lookat - m_position);
			forward.Normalize();

			Vector3 right = forward.Cross(m_up);
			right.Normalize();

			Vector3 up = m_up; // すでに正規化されている前提

			// ---- ローカル軸で揺れを作る ----
			Vector3 localShake =
				right * shakeX +
				up * shakeY +
				forward * shakeZ;

			// 減衰（時間が進むほど弱くなる）
			float life = m_cameraShake.shakeDuration;
			m_cameraShake.offset = localShake * life;

			// 設定時間を超えたらカメラシェイクを止める
			if (m_cameraShake.shakeDuration < 0.0f)
			{
				m_cameraShake.alive = false;
				m_cameraShake.offset = Vector3(0.0f, 0.0f, 0.0f);
			}
			else
			{
				m_cameraShake.shakeDuration -= System::FPS::GetDeltaSeconds();
			}
		}
	}



}

/// <summary>
/// 注視点のオフセット(カメラから見た向き)を、ワールドの向きの量に直して返す
/// プレビューモード中、またはカメラの向きが決められない(注視点と位置が同じ・上方向と平行)ときは0を返す
/// </summary>
Vector3 Camera::GetOffsetWorld() const
{
	if (m_mode == CameraMode::Preview)
	{
		return Vector3(0.0f, 0.0f, 0.0f);
	}

	Vector3 forward = m_lookat - m_position;
	if (forward.LengthSquared() < 1e-6f)
	{
		return Vector3(0.0f, 0.0f, 0.0f);
	}
	forward.Normalize();

	Vector3 right = m_up.Cross(forward);	//	左手系: 上 x 前 = 右
	if (right.LengthSquared() < 1e-6f)
	{
		return Vector3(0.0f, 0.0f, 0.0f);
	}
	right.Normalize();

	const Vector3 trueUp = forward.Cross(right);

	return right * m_offset.x + trueUp * m_offset.y + forward * m_offset.z;
}

void Camera::Draw()
{
	//	位置と注視点が決まった後で、上方向を水平へ戻す(Draw()は1フレームに1回だけ呼ばれる)
	if (m_mode != CameraMode::Preview && m_counterWeightSpeed > 0.0f)
	{
		m_up = m_counterWeight.Apply(m_lookat + GetOffsetWorld() - m_position, m_up, m_counterWeightSpeed, System::FPS::GetDeltaSeconds());
	}
	else
	{
		m_counterWeight.Reset();
	}

	// ビュー変換後列作成
	//	注視点には、シェイクとは別に、オフセット(m_offset)も足す
	m_viewmtx =
		DirectX::XMMatrixLookAtLH(
			m_position + m_cameraShake.offset,
			m_lookat + GetOffsetWorld() + m_cameraShake.offset,
			m_up);				// 左手系にした　20230511 by suzuki.tomoki

	// DIRECTXTKのメソッドは右手系　20230511 by suzuki.tomoki
	// 右手系にすると３角形頂点が反時計回りになるので描画されなくなるので注意
	// このコードは確認テストのために残す
	//	m_ViewMatrix = m_ViewMatrix.CreateLookAt(m_Position, m_Target, up);

	Renderer::SetViewMatrix(&m_viewmtx);

	//プロジェクション行列の生成
	float fieldOfView = DirectX::XMConvertToRadians(m_fieldOfView);    // 視野角

	float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());	// アスペクト比
	float nearPlane = 1.0f;       // ニアクリップ
	float farPlane = 10000.0f;      // ファークリップ

	//プロジェクション行列の生成
	m_projmtx =
		DirectX::XMMatrixPerspectiveFovLH(
			fieldOfView,
			aspectRatio,
			nearPlane,
			farPlane);	// 左手系にした　20230511 by suzuki.tomoki

	// DIRECTXTKのメソッドは右手系　20230511 by suzuki.tomoki
	// 右手系にすると３角形頂点が反時計回りになるので描画されなくなるので注意
	// このコードは確認テストのために残す
//	projectionMatrix = DirectX::SimpleMath::Matrix::CreatePerspectiveFieldOfView(fieldOfView, aspectRatio, nearPlane, farPlane);

	Renderer::SetProjectionMatrix(&m_projmtx);
}



/// <summary>
/// 視野角の設定
/// </summary>
/// <param name="_fieldOfView">視野角</param>
void Camera::SetFieldOfView(float _fieldOfView)
{
	m_fieldOfView = _fieldOfView;
}



/// <summary>
/// 視野角(FOV)を変更した際に発生する「遠近感の変化(ブリージング)」を打ち消し、
/// 基準FOV(45度)で見えていた“注視点との見た目の距離”を維持するための補正位置を計算する。
/// こうすることで、FOVを広げてもオブジェクトが遠ざかって見える現象を防ぐ。
/// </summary>
/// <param name="newFovDeg">新しく設定したい視野角(度数法)</param>
/// <returns>補正後のカメラ座標(Vector3)</returns>
Vector3 Camera::CalcPositionForFov(float newFovDeg)const
{
	constexpr	float baseFovRad = DirectX::XMConvertToRadians(45.0f);
	float newFovRad = DirectX::XMConvertToRadians(newFovDeg);

	// 現在の距離（基準FOV時の距離）
	float baseDistance = (m_position - m_lookat).Length();

	// FOV補正係数
	float compensation = tan(baseFovRad * 0.5f) / tan(newFovRad * 0.5f);

	// 新しい距離
	float newDistance = baseDistance * compensation;

	// 注視点 → カメラ方向（正規化）
	Vector3 forward = (m_position - m_lookat);
	forward.Normalize();

	// 新しいカメラ位置を返す
	return m_lookat + forward * newDistance;
}






/// <summary>
/// カメラの角度を取得
/// カメラの角度は現在のm_position,m_lookat変数で求める
/// </summary>
/// <returns></returns>
Vector3 Camera::GetRotation() const
{
	// カメラの forward ベクトル（向いている方向）
	Vector3 forward = m_lookat - m_position;

	// 正規化
	forward.Normalize();

	Vector3 rot;

	// -------------------------
	// Yaw（水平回転）
	// -------------------------
	// XZ平面での向き
	rot.y = std::atan2(forward.x, forward.z);

	// -------------------------
	// Pitch（上下回転）
	// -------------------------
	// 上下方向の角度
	rot.x = std::atan2(-forward.y,
		std::sqrt(forward.x * forward.x + forward.z * forward.z));

	// -------------------------
	// Roll（横傾き）
	// -------------------------
	// カメラは position + look だけなので roll は 0
	rot.z = 0.0f;

	return rot;
}


/// <summary>
/// カメラシェイクをする
/// シェイク中ならはじく
/// 実際の動きは、Update()内に書いている
/// </summary>
/// <param name="_shakeAmpX">中央からどれぐらいの横幅ずらすか</param>
/// <param name="_shakeAmpY">中央からどれぐらいの縦幅ずらすか</param>
/// <param name="_shakeDuration">どれぐらいの秒数シェイクするか？</param>
void Camera::SetCameraShake(float _shakeAmpX, float _shakeAmpY, float _shakeAmpZ, float _shakeDuration)
{
	//	カメラシェイク実行中ならはじく
	if (m_cameraShake.alive)
	{
		return;
	}

	m_cameraShake.alive = true;
	m_cameraShake.shakeAmpX = _shakeAmpX;
	m_cameraShake.shakeAmpY = _shakeAmpY;
	m_cameraShake.shakeAmpZ = _shakeAmpZ;
	m_cameraShake.shakeDuration = _shakeDuration;

}


/// <summary>
/// 目印に示すカメラの姿勢を設定する
/// アスペクト比は画面サイズから求める
/// </summary>
/// <param name="_eye">示すカメラの位置</param>
/// <param name="_lookat">示すカメラの注視点</param>
/// <param name="_up">上方向</param>
/// <param name="_fovDeg">示すカメラの視野角(度)</param>
void Camera::SetGizmoPose(const Vector3& _eye, const Vector3& _lookat, const Vector3& _up, float _fovDeg)
{
	float aspectRatio = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());
	m_gizmo.SetPose(_eye, _lookat, _up, _fovDeg, aspectRatio);
}


/// <summary>
/// カメラの形の目印を描く
/// プレビューモード(自由視点)のときだけ描き、ゲームモードでは何も描かない
/// </summary>
void Camera::DrawPoseGizmo()
{
	SetGizmoPose(m_position, m_lookat, m_up, m_fieldOfView);
	m_gizmo.SetColor(Color(0.0f, 1.0f, 1.0f, 1.0f));
	m_gizmo.Draw();
}

void Camera::DrawGizmo() const
{
	if (m_mode != CameraMode::Preview)
	{
		return;
	}

	m_gizmo.Draw();
}


/// <summary>
/// カメラモードを切り替える
/// Game -> Previewへ移行するとき、今の視点(位置と注視点)から向き/ピッチを求めて、
/// カメラがスナップしないようにする
/// </summary>
/// <param name="_mode">切り替えるモード</param>
void Camera::SetMode(CameraMode _mode)
{
	if (_mode == CameraMode::Preview && m_mode != CameraMode::Preview)
	{
		Vector3 forward = m_lookat - m_position;
		forward.Normalize();

		//	GetRotation()と同じ式でヨー/ピッチを求める
		m_previewYaw = std::atan2(forward.x, forward.z);
		m_previewPitch = std::asin(std::clamp(forward.y, -1.0f, 1.0f));
	}

	m_mode = _mode;
}


/// <summary>
/// プレビューの視点を、指定した位置と注視点へ移す
/// 向き(ヨー/ピッチ)も合わせるので、このあと右クリックで動かしても前の向きへ戻らない
/// </summary>
/// <param name="_eye">カメラの位置</param>
/// <param name="_lookat">注視点</param>
void Camera::SetPreviewView(const Vector3& _eye, const Vector3& _lookat)
{
	m_position = _eye;
	m_lookat = _lookat;
	m_up = Vector3(0.0f, 1.0f, 0.0f);

	Vector3 forward = m_lookat - m_position;
	forward.Normalize();
	m_previewYaw = std::atan2(forward.x, forward.z);
	m_previewPitch = std::asin(std::clamp(forward.y, -1.0f, 1.0f));
}


/// <summary>
/// プレビューモード(Maya/Unityみたいな自由視点)の更新
/// Unityのシーンビューと同様、右クリックが押されている間にマウスでルック/ピッチし、
/// WASD・QEで移動する
/// </summary>
void Camera::UpdatePreview()
{
	if (m_mode != CameraMode::Preview)
	{
		return;
	}

	//	ImGuiがマウスを掴んでいる間は(UI操作)カメラを操作しない
	if (ImGui::GetIO().WantCaptureMouse)
	{
		return;
	}

	auto& mouse = System::Input::MouseInput::GetInstance();

	//	右クリックが押されていない間にカメラを止めにする(Unity準拠)
	if (!mouse.GetMouseRightButtonCheck())
	{
		return;
	}

	float deltaSeconds = System::FPS::GetDeltaSeconds();

	//	マウスで視界を制御
	constexpr float mouseSensitivity = 0.0025f;
	m_previewYaw += mouse.GetMouseDeltaX() * mouseSensitivity;
	m_previewPitch -= mouse.GetMouseDeltaY() * mouseSensitivity;

	//	真上を向いて反転しないようにピッチを制御
	constexpr float pitchLimit = DirectX::XM_PIDIV2 - 0.01f;
	m_previewPitch = std::clamp(m_previewPitch, -pitchLimit, pitchLimit);

	Vector3 forward(
		std::cos(m_previewPitch) * std::sin(m_previewYaw),
		std::sin(m_previewPitch),
		std::cos(m_previewPitch) * std::cos(m_previewYaw));
	forward.Normalize();

	Vector3 right = Vector3(0.0f, 1.0f, 0.0f).Cross(forward);
	right.Normalize();

	Vector3 up = forward.Cross(right);

	//	キーボードで移動
	auto& keyboard = System::Input::InputManager::GetInstance().GetKeyBoradInput();

	float speed = m_previewMoveSpeed;
	if (keyboard.GetKeyPress(VK_SHIFT))
	{
		speed *= 3.0f;
	}

	Vector3 move(0.0f, 0.0f, 0.0f);
	if (keyboard.GetKeyPress(VK_W)) move += forward;
	if (keyboard.GetKeyPress(VK_S)) move -= forward;
	if (keyboard.GetKeyPress(VK_D)) move += right;
	if (keyboard.GetKeyPress(VK_A)) move -= right;
	if (keyboard.GetKeyPress(VK_E)) move += Vector3(0.0f, 1.0f, 0.0f);
	if (keyboard.GetKeyPress(VK_Q)) move -= Vector3(0.0f, 1.0f, 0.0f);

	if (move.LengthSquared() > 0.0f)
	{
		move.Normalize();
		m_position += move * speed * deltaSeconds;
	}

	m_lookat = m_position + forward;
	m_up = up;
}

/// <summary>
/// カメラを初期化して、指定した大きさの書き込み先を作る。作れなければfalse
/// Draw()はウィンドウの縦横比を使うので、大きさも同じ比にすること
/// </summary>
bool Camera::InitOffscreen(UINT _width, UINT _height)
{
	Init();
	return m_offscreen.Init(_width, _height);
}

/// <summary>
/// 書き込み先を手放す(シーンの終了時に呼ぶ)
/// </summary>
void Camera::UninitOffscreen()
{
	m_offscreen.Uninit();
}

/// <summary>
/// 使うかどうかを切り替える。falseの間は撮らないので、シーンを描く負荷もかからない
/// </summary>
void Camera::SetUsed(bool _isUsed)
{
	m_isUsed = _isUsed;
	if (_isUsed)
	{
		ResetCounterWeight();	//	止めていた間の状態は使わない
	}
	if (!_isUsed)
	{
		//	黒で塗るだけ(電源を切ったように見せる)
		const float black[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
		if (m_offscreen.Begin(black))
		{
			m_offscreen.End();
		}
	}
}
