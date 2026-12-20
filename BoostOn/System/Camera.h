#pragma once

#include	"System/Commontypes.h"
#include	"System/Renderer.h"
#include	"System/Polar3D.h"
#include	"Application.h"
#include	"System/CameraGizmo.h"
#include	"System/OffscreenSystem.h"
#include	"System/CounterWeight.h"

//	画面に映すカメラと、モニターなどに映す絵を撮るカメラ(サブカメラ)の両方に使う
//	InitOffscreen()で書き込み先を作ったカメラは、画面ではなく書き込み先へ撮る
class Camera
{
protected:
	float m_fieldOfView = 45.0f;	//	視野角

	Vector3	m_position = Vector3(0.0f, 50.0f, -100.0f);	// カメラ位置

	Vector3		m_lookat{ 0,0,0 };				// 注視点
	Vector3		m_up = { 0,1,0 };		// アップベクトル
	Matrix4x4	m_viewmtx{};			// ビュー変換行列
	Matrix4x4   m_projmtx{};			// プロジェクション行列



	//	カメラシェイク
	struct CameraShake
	{
		bool alive = false;          // シェイク中かどうか
		float shakeDuration = 0.0f;  // 残り時間
		float shakeAmpX = 0.0f;      // 横揺れの強さ
		float shakeAmpY = 0.0f;      // 縦揺れの強さ
		float shakeAmpZ = 0.0f;      // 奥行揺れの強さ
		float shakeFreq = 0.0f;      // 揺れる速さ

		Vector3 offset = { 0,0,0 };    // 実際にカメラに加算する揺れ量
	};

	CameraShake m_cameraShake;

	//	注視点のオフセット(カメラシェイクとは別物。シェイクはm_cameraShake.offsetで、位置と注視点を同じだけ動かす)
	//	カメラから見た向きで指定する(x=右、y=上、z=前)。注視点だけをずらすので、カメラが回って、映るものが画面上でずれる
	//	例: yを+にすると、カメラが少し上を向いて、プレイヤーが画面の下へ寄る
	//	描画のときに足すだけで、m_lookat自体は書き換えない(プレビューモードでは使わない)
	Vector3 m_offset = Vector3(0.0f, 0.0f, 0.0f);

	//	「ゲーム中のカメラ」の位置・向き・画角をカメラの形で示す目印(プレビューモード中だけ描く)
	System::Debug::CameraGizmo m_gizmo;

public:
	//	カメラの動作モード
	enum class CameraMode
	{
		Game,		//	ゲーム中の通常カメラ(シーンが管理)
		Preview,	//	Maya/Unityみたいな自由視点プレビューカメラ
	};

private:
	CameraMode	m_mode = CameraMode::Game;

	System::OffscreenSystem m_offscreen;	//	絵の書き込み先(画面に映すカメラでは作らない)
	bool m_isUsed = true;				//	書き込み先へ撮るかどうか。falseなら撮らない

	//	上方向をワールドの水平へ戻す重り(傾きと、真下を向くときの画面の回転を抑える)。描画の直前に働く。プレビューモード中は働かない
	static constexpr float DEFAULT_COUNTER_WEIGHT_SPEED = 8.0f;
	System::CounterWeight m_counterWeight;
	float m_counterWeightSpeed = DEFAULT_COUNTER_WEIGHT_SPEED;	//	戻す強さ。0なら使わない、30ならすぐ水平

	//	プレビューカメラ用の向き(ヨー/ピッチ)と速度
	float	m_previewYaw = 0.0f;
	float	m_previewPitch = 0.0f;
	float	m_previewMoveSpeed = 200.0f;

public:
	virtual ~Camera() {}
	Camera() = default;

	Camera(Vector3 pos, Vector3 lookat, Vector3 up)
		:m_position(pos), m_lookat(lookat), m_up(up) {
	}

	void Init();
	void Uninit();
	void Update(const float& _time);
	void Draw();
	void SetPosition(const Vector3& position) { m_position = position; }
	void SetLookat(const Vector3& position) { m_lookat = position; }
	void SetUP(const Vector3& up) { m_up = up; }

	//	カウンターウェイトの強さ
	void SetCounterWeightSpeed(float _speed) { m_counterWeightSpeed = _speed; }
	float GetCounterWeightSpeed() const { return m_counterWeightSpeed; }
	//	上下が反転したら、すぐ水平にするか(初期値はしない)
	void SetSnapWhenFlipped(bool _snap) { m_counterWeight.SetSnapWhenFlipped(_snap); }
	//	カメラの位置が一瞬で飛ぶときに呼ぶ。前の場所の傾きを引き継がず、水平から始める
	void ResetCounterWeight() { m_counterWeight.Reset(); m_up = Vector3(0.0f, 1.0f, 0.0f); }

	//	注視点のオフセット(カメラから見た向き。x=右、y=上、z=前)。カメラシェイクとは別に効く
	void SetOffset(const Vector3& _offset) { m_offset = _offset; }
	const Vector3& GetOffset() const { return m_offset; }
	//	オフセットをワールドの向きに直した量(今のm_position・m_lookat・m_upから計算する。プレビューモード中は0)
	Vector3 GetOffsetWorld() const;
	void SetFieldOfView(float _fieldOfView);
	Vector3 CalcPositionForFov(float newFovDeg)const;	//	視野角を変えても注視点との距離感を変えない

	//	カメラを初期化して、書き込み先を作る。作れなければfalse(縦横比はDraw()がウィンドウから決めるので、同じ比にすること)
	bool InitOffscreen(UINT _width, UINT _height);
	//	書き込み先を手放す
	void UninitOffscreen();
	//	falseにすると撮影をやめて、書き込み先を真っ黒にする
	void SetUsed(bool _isUsed);
	bool IsUsed() const { return m_isUsed; }
	//	このカメラの書き込み先(撮るときと、絵を貼る側に渡すときに使う)
	System::OffscreenSystem& GetOffscreen() { return m_offscreen; }

	void Draw2D() {
		Renderer::SetWorldViewProjection2D();
	}

	Matrix4x4 GetViewMatrix() const { return m_viewmtx; }
	Matrix4x4 GetProjMatrix() const { return m_projmtx; }

	Vector3 GetPosition() const {
		return m_position;
	}
	Vector3 GetLookat() const {
		return m_lookat;
	}
	Vector3 GetUP() const {
		return m_up;
	}
	Vector3 GetRotation()const;



	void SetCameraShake(float _shakeAmpX, float _shakeAmpY,float _shakeAmpZ, float _shakeDuration);

	//	目印に示す「ゲーム中のカメラ」の姿勢を設定する(プレビュー中はこのカメラ自身が自由視点で動くため、別に渡す)
	void SetGizmoPose(const Vector3& _eye, const Vector3& _lookat, const Vector3& _up, float _fovDeg);

	//	目印を描く。プレビューモードでなければ何も描かない(ゲーム中には出ない)
	void DrawGizmo() const;

	//	このカメラ自身の位置と向きに目印を描く(サブカメラのデバッグ表示用。モードに関係なく描く)
	void DrawPoseGizmo();

	//	カメラモードの切り替え(Game -> Previewへ移行するとき、現在の向きを引き継ぐ)
	void SetMode(CameraMode _mode);
	CameraMode GetMode() const { return m_mode; }

	//	プレビューモード用の自由視点更新(Scene::Update()内で、OnUpdate()の後に呼ばれる)
	//	Previewモードでないときは何もしない
	void UpdatePreview();

	//	プレビューの視点を、指定した位置と注視点へ移す(このあと自由視点で動かすと、その向きから始まる)
	void SetPreviewView(const Vector3& _eye, const Vector3& _lookat);

};
