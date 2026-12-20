#pragma once

/**
 * @file FollowCamera.h
 * @brief プレイヤーを追いかけるゲーム中のカメラ(TestScene と GameStage01 が同じ処理を使う)
 *
 * 背後からの追従・ドリフト中の向きの固定・着地のばね・ロールに加えて、
 * CameraPoint(単体のアンカー / レール)と CameraPointGroup(注視点)を、GameObjectManager から毎フレーム取り直して反映する。
 * 調整値は System::Debug::CameraTuning(プレビューモードの Camera タブ)。
 */

#include <string>
#include <vector>
#include "System/Camera.h"
#include "System/Beziercurve.h"
#include "System/Collision.h"
#include "System/CommonTypes.h"
#include "System/GameObjectManager.h"
#include "GameObject/Player.h"

namespace System
{
	//	今存在する全Tunnel分の横2枚・天井1枚のOBB(板)をまとめて返す(Tunnelごとに3枚ずつ)
	//	SRTの計算自体はGameObjects::Tunnel側が持っているので、ここではそれをOBBに変換するだけ
	std::vector<Collision::BoundingBoxOBB> GetTunnelWallOBBs(GameObject::GameObjectManager& _manager);

	//	つながっている CameraPoint を結ぶレールと、カメラが実際に通る位置のレールを描く(デバッグ表示。シーンの OnDebugDraw から呼ぶ)
	//	_pPlayer が nullptr なら、中心のレールだけを描く(ゲーム中のカメラでは、カメラが通る位置のレールが画面を隠すので nullptr を渡す)
	void DrawCameraRails(GameObject::GameObjectManager& _manager, GameObjects::Player* _pPlayer);

	//	車が触れている(当たり判定の球の中にいる)CameraPoint だけ、持っているカメラ位置の座標を有効にする(シーンの更新で、カメラ更新の前に呼ぶ)
	void UpdateCameraPointPositions(GameObject::GameObjectManager& _manager, GameObjects::Player& _player);

	class FollowCamera
	{
	private:
		//	Update の間だけ有効な参照先(フレームをまたいで持たない)
		::Camera* m_pCamera = nullptr;
		GameObject::GameObjectManager* m_pManager = nullptr;
		GameObjects::Player* m_pPlayer = nullptr;

		bool m_justLanded = false;				//	宙に浮いた状態から着地した直後か(カメラのばねが読み出すと下りる)
		float m_landingSpeed = 0.0f;			//	着地した瞬間の落下速度(正の値)
		bool m_wasPlayerDead = false;			//	直前の Update でプレイヤーが死亡中だったか(復帰した瞬間を知るため)

		//	追従の状態
		System::Math::BezierCurve3 m_cameraPosBezierCurve;		//	カメラの距離・高さ
		Quaternion m_cameraRotation;							//	カメラの回転クオータニオン
		float m_driftStartYaw = 0.0f;							//	ドリフト中の時にカメラの角度を維持する用
		float m_cameraRoll = 0.0f;								//	現在カメラに反映しているロール角
		Quaternion m_cameraViewRot;								//	なめらかにしたカメラの向き(鉛直に近いときに急に回らないよう、ゆっくり目標へ近づける)
		bool m_hasCameraViewRot = false;						//	m_cameraViewRotが初期化済みか
		float m_pointTurnSpeedCurrent = 0.0f;					//	CameraPointの球の中での、向きの追従の速さの現在値(グループごとの値へなめらかに近づける)
		float m_pointTurnBlend = 0.0f;							//	CameraPointの当たり判定の中にいる度合い(0〜1)。向きの追従をゆっくりにする量に使う
		float m_cameraScale = 13.0f;							//	カメラの当たり判定の半径
		float m_cameraWallRatio = 1.0f;							//	壁を避けて、車からの距離を何割にしているか(1=寄せていない)

		//	速度が急に変わっても(ドリフトブーストなど)距離感が瞬間的に飛ばないよう、なめらかに追従させた現在値
		float m_cameraBack = 41.5f;								//	現在カメラに反映している後方距離
		float m_cameraHeight = 16.0f;							//	現在カメラに反映している高さ
		float m_cameraSpeedFov = 0.0f;							//	現在カメラに反映している、速度による視野角の上乗せ(度)

		//	着地時のカメラのばね(カメラの高さにだけ作用する減衰振動。着地の衝撃でいったん沈み、揺れながら元に戻る)
		float m_cameraSpringOffset = 0.0f;						//	ばねによる現在のカメラの高さのずれ(下がると負)
		float m_cameraSpringVelocity = 0.0f;					//	ばねの速度
		float m_cameraSpringStiffness = 120.0f;					//	ばねの硬さ(大きいほど速く揺れる)
		float m_cameraSpringDamping = 10.0f;					//	減衰(大きいほど早く揺れが収まる)
		float m_cameraSpringImpactScale = 0.02f;				//	着地の落下速度から、最初に沈む量へ換算する係数
		float m_cameraSpringMaxDip = 10.0f;						//	最初に沈む量の上限




		//	注視点（CameraPointGroupのBoxに入っている間、所属するCameraPointのうち一番近い1つへ向ける。外ではプレイヤーを見る）
		float m_lookatBlend = 0.0f;										//	0 = プレイヤーを見る, 1 = グループのポイントを見る
		Vector3 m_lookatFocusPos = Vector3(0.0f, 0.0f, 0.0f);			//	向け先の座標（ポイントが切り替わっても瞬間移動しないよう、なめらかに動かした現在値）

		//	外(CameraPosition)から渡された、ふだんのカメラの姿勢。ある間は追従カメラの代わりに使い、CameraPointへはこの注視点を中心に寄る
		bool m_hasBaseEye = false;		//	位置を渡されているか
		bool m_hasBaseLookat = false;	//	注視点を渡されているか
		const void* m_eyeSource = nullptr;		//	今渡されている位置の持ち主(追従カメラの値を使うときはnullptr)
		const void* m_lookatSource = nullptr;	//	同じく注視点
		float m_eyeBlendTime = 0.0f;			//	渡された持ち主の切り替え時間(秒)
		float m_lookatBlendTime = 0.0f;

		//	持ち主が切り替わったときの補間。切り替わる直前の値との差を、時間をかけて0にする(車と一緒に動く)
		struct SwitchBlend
		{
			const void* source = nullptr;				//	今使っている持ち主
			Vector3 offset = Vector3(0.0f, 0.0f, 0.0f);	//	切り替わった瞬間の「前の値 - 新しい値」
			Vector3 last = Vector3(0.0f, 0.0f, 0.0f);	//	前のフレームに使った値
			float progress = 1.0f;						//	0〜1(1で切り替わり終わり)
			float time = 0.0f;							//	切り替えにかける時間(秒)
		};
		SwitchBlend m_eyeBlend;
		SwitchBlend m_lookatBlendSwitch;
		Vector3 m_lastPlayerPos = Vector3(0.0f, 0.0f, 0.0f);	//	前のフレームの車の位置
		bool m_hasLastPose = false;								//	前のフレームの値があるか
		bool m_isSuspended = false;								//	更新を止めている間(Cameraの値のまま描いている)
		Vector3 m_blendMoved = Vector3(0.0f, 0.0f, 0.0f);		//	このフレームで、車が進んだ量
		bool m_blendResumed = false;							//	このフレームは、止めていた後の再開か
		Vector3 m_resumeEye = Vector3(0.0f, 0.0f, 0.0f);		//	再開する直前のCameraの位置
		Vector3 m_resumeLookat = Vector3(0.0f, 0.0f, 0.0f);	//	再開する直前のCameraの注視点
		Vector3 m_baseEye = Vector3(0.0f, 0.0f, 0.0f);
		Vector3 m_baseLookat = Vector3(0.0f, 0.0f, 0.0f);

	private:
		::Camera& GetCamera() { return *m_pCamera; }
		GameObject::GameObjectManager& GetGameObjectManager() { return *m_pManager; }

		//	今の調整値での追従カメラの基本姿勢を求める(プレビュー用)
		void CalcPreviewPose(GameObjects::Player& _player, Vector3& _outEye, Vector3& _outLookat, float& _outFov) const;
		void UpdateFollow();//	カメラをプレイヤーの背後に滑らかに追従させる
		void RestartBehind(float _yawRadians);	//	追従の状態を捨てて、プレイヤーの向き(_yawRadians)の後ろから始め直す(復帰などの瞬間移動のとき)
		void BeginSwitchBlend();	//	切り替えの補間の準備と後始末(追従の計算の前後に1回ずつ)
		void EndSwitchBlend();
		Vector3 BlendSwitchValue(SwitchBlend& _blend, const void* _source, float _time, const Vector3& _target);	//	位置・注視点の持ち主が切り替わったら、なめらかにつなぐ
		float FindWallHitRatio(const Vector3& _from, const Vector3& _to);	//	線が壁・トンネルに当たる割合(1=当たらない)
		Vector3 AvoidWalls(const Vector3& _playerPos, const Vector3& _cameraPos);	//	壁・トンネルに埋もれないカメラ位置
		Vector3 KeepAwayFromPlayer(const Vector3& _playerPos, const Vector3& _cameraPos, const Vector3& _forward);	//	プレイヤーとカメラの球が重ならないよう、カメラを外へ押し出す
		bool IsPlayerHittingRailPoint(const Vector3& _playerPos);	//	プレイヤーが、レール(つながったCameraPoint)の一部のポイントの球に入っているか(単体のポイントは含めない)
		bool FindGroupLookatTarget(const Vector3& _playerPos, Vector3& _outTarget);	//	プレイヤーが入っているグループの、一番近い所属ポイントの座標を取得する(入っていなければfalse)

	public:
		//	最初の状態に戻す(距離・高さの曲線は、このあと DistanceCurve() で設定し直す)
		void Reset() { *this = FollowCamera(); }

		//	プレビューモード中のカメラに、調整値を反映する(シーンの OnPreviewUpdate から呼ぶ)
		void ApplyPreview(::Camera& _camera, GameObjects::Player* _pPlayer) const;

		//	プレビューモード中、追従カメラの位置と視線を目印として描く(シーンの OnDebugDraw から呼ぶ)
		void DrawPreviewMarker(::Camera& _camera, GameObjects::Player* _pPlayer) const;

		//	カメラポイントの影響の度合い(0〜1)。カメラが吸い付いている度合いと、注視点が寄っている度合いの大きい方
		float GetCameraPointBlend() const { return m_lookatBlend; }

		//	ふだんのカメラ位置だけを渡す(Update の前に毎フレーム呼ぶ。使わない側は ClearBasePose で消しておく)
		//	_source は値の持ち主(CameraPositionなど)。前のフレームと違うと、補間して切り替える
		void SetBaseEye(const Vector3& _eye, const void* _source, float _blendTime) { m_hasBaseEye = true; m_baseEye = _eye; m_eyeSource = _source; m_eyeBlendTime = _blendTime; }

		//	ふだんの注視点だけを渡す
		void SetBaseLookat(const Vector3& _lookat, const void* _source, float _blendTime) { m_hasBaseLookat = true; m_baseLookat = _lookat; m_lookatSource = _source; m_lookatBlendTime = _blendTime; }

		//	渡した姿勢を使うのをやめて、追従カメラの計算に戻す
		void ClearBasePose() { m_hasBaseEye = false; m_hasBaseLookat = false; m_eyeSource = nullptr; m_lookatSource = nullptr; }

		//	Updateを呼ばないフレームに呼ぶ。次のUpdateは、そのときのCameraの値から補間して始める
		void Suspend() { m_isSuspended = true; }

		//	着地のばねを止める
		void ResetSpring();

		//	車が瞬間移動したときに、追従の状態を捨てて、車の向き(_yawRadians)の後ろから始め直す(デモなどから使う)
		void RestartBehindPlayer(float _yawRadians) { RestartBehind(_yawRadians); }

		//	着地したことを伝える(次の Update で、落下速度に応じてカメラが沈む)
		void OnLanded(float _landingSpeed);

		//	カメラの位置・注視点・上方向を、プレイヤーに合わせて更新する(当たり判定でプレイヤーの位置が決まった後に呼ぶ)
		void Update(::Camera& _camera, GameObject::GameObjectManager& _manager, GameObjects::Player& _player);

		//	速度の割合(0〜1)に対する、カメラの距離(z)と高さ(y)の曲線
		Math::BezierCurve3& DistanceCurve() { return m_cameraPosBezierCurve; }

		//	カメラの当たり判定の半径
		float GetCollisionRadius() const { return m_cameraScale; }

	};
}
