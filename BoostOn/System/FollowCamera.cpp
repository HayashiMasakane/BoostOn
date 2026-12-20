#include "System/FollowCamera.h"
#include <algorithm>
#include <array>
#include <cmath>
#include <unordered_set>
#include <DirectXMath.h>
#include "Application.h"
#include "System/CameraTuning.h"
#include "System/Cube.h"
#include "System/FPS.h"
#include "GameObject/CameraPoint.h"
#include "GameObject/CameraPointGroup.h"
#include "GameObject/Tunnel.h"

namespace System
{
	std::vector<Collision::BoundingBoxOBB> GetTunnelWallOBBs(GameObject::GameObjectManager& _manager)
	{
		std::vector<Collision::BoundingBoxOBB> obbs;

		//	キャッシュせず、その場でGameObjectManagerから今存在するTunnel全部を調べる
		for (auto* pTunnel : _manager.GetAllOfType<GameObjects::Tunnel>())
		{
			std::array<SRT, 3> wallSRTs = pTunnel->GetWallCollisionSRTs();

			for (auto& wallSRT : wallSRTs)
			{
				obbs.push_back(Collision::SetOBB(
					wallSRT.rot,
					wallSRT.pos,
					wallSRT.scale.x,
					wallSRT.scale.y,
					wallSRT.scale.z));
			}
		}

		return obbs;
	}

	void UpdateCameraPointPositions(GameObject::GameObjectManager& _manager, GameObjects::Player& _player)
	{
		const Vector3 playerPos = _player.GetSRT().pos;
		std::vector<GameObjects::CameraPoint*> points = _manager.GetAllOfType<GameObjects::CameraPoint>();

		//	サブカメラ用のポイントは、メインカメラには使わない
		for (auto it = points.begin(); it != points.end();)
		{
			if ((*it)->HasSubCamera())
			{
				(*it)->SetCameraPositionActive(false);
				(*it)->ClearRailPosition();
				it = points.erase(it);
			}
			else
			{
				++it;
			}
		}

		//	レールの一部(次を持つ、または誰かの次になっている)かを調べる。一部のポイントは、触れても単体では有効にしない
		std::unordered_set<std::string> railMembers;
		for (auto* pPoint : points)
		{
			if (pPoint->HasNextPoint())
			{
				railMembers.insert(_manager.GetNameOf(pPoint));
				railMembers.insert(pPoint->GetNextPointName());
			}
		}

		//	レールは、車に一番近い区間(始点→次)だけを有効にする。値は、始点と次のポイントのカメラ位置を、区間上の位置で混ぜる
		GameObjects::CameraPoint* pActiveSegment = nullptr;
		Vector3 activeEye = Vector3(0.0f, 0.0f, 0.0f);
		float nearestDistSq = 0.0f;
		for (auto* pPoint : points)
		{
			pPoint->ClearRailPosition();
			if (!pPoint->HasNextPoint())
			{
				continue;
			}
			GameObjects::CameraPoint* pNext = _manager.GetGameObject<GameObjects::CameraPoint>(pPoint->GetNextPointName());
			if (pNext == nullptr)
			{
				continue;
			}

			System::Collision::Segment segment;
			segment.startpoint = pPoint->GetSRT().pos;
			segment.endpoint = pNext->GetSRT().pos;
			Vector3 closestPoint;
			float segmentT = 0.0f;
			System::Collision::calcPointSegmentDist(playerPos, segment, closestPoint, segmentT);

			//	区間の両端の半径の大きい方の範囲内にいる区間だけが対象
			const float range = std::max(pPoint->GetHitRadius(), pNext->GetHitRadius());
			const float distSq = (playerPos - closestPoint).LengthSquared();
			if (distSq > range * range || (pActiveSegment != nullptr && distSq >= nearestDistSq))
			{
				continue;
			}
			pActiveSegment = pPoint;
			nearestDistSq = distSq;
			activeEye = Vector3::Lerp(pPoint->GetCameraPosition().GetCameraPosition(), pNext->GetCameraPosition().GetCameraPosition(), segmentT);
		}
		if (pActiveSegment != nullptr)
		{
			pActiveSegment->SetRailPosition(activeEye);
		}

		//	レールの一部ではない(単体の)ポイントは、触れている間だけ有効にする
		for (auto* pPoint : points)
		{
			const bool isTouched = (playerPos - pPoint->GetSRT().pos).Length() <= pPoint->GetHitRadius();
			const bool isRailMember = railMembers.count(_manager.GetNameOf(pPoint)) > 0;
			pPoint->SetCameraPositionActive(isTouched && !isRailMember);
			pPoint->SetFaceTarget(playerPos);
		}
	}

	/// <summary>
	/// つながっている CameraPoint を結ぶレールと、カメラが実際に通る位置のレールを描く(デバッグ表示。TestScene と GameStage01 で共通)
	/// 終点の名前解決(GameObjectManagerが必要な部分)だけをここで行い、実際の描画方法自体はCameraPointに任せる
	/// 
	/// カメラが通る位置のレールは、各ポイントのカメラ位置(CameraPosition)が決める位置を結んで描く
	/// オフセットが0のポイントだけで構成されたレールは、中心のレールと重なるので描かない
	/// </summary>
	/// <param name="_pPlayer">プレイヤー(nullptr なら、中心のレールだけを描く)</param>
	void DrawCameraRails(GameObject::GameObjectManager& _manager, GameObjects::Player* _pPlayer)
	{
		for (auto* pPoint : _manager.GetAllOfType<GameObjects::CameraPoint>())
		{
			if (!pPoint->HasNextPoint())
			{
				continue;
			}

			GameObjects::CameraPoint* pNext = _manager.GetGameObject<GameObjects::CameraPoint>(pPoint->GetNextPointName());
			pPoint->DrawRail(pNext);
		}

		//	ここから、カメラが実際に通る位置のレール
		if (_pPlayer == nullptr || !_manager.IsDebugDraw())
		{
			return;
		}

		for (auto* pPoint : _manager.GetAllOfType<GameObjects::CameraPoint>())
		{
			GameObjects::CameraPoint* pNext = nullptr;
			if (pPoint->HasNextPoint())
			{
				pNext = _manager.GetGameObject<GameObjects::CameraPoint>(pPoint->GetNextPointName());
			}

			//	カメラ位置(CameraPosition)が決めるカメラの位置を、ポイントからの差にして渡す
			Vector3 selfOffsetWorld = pPoint->GetCameraPosition().GetCameraPosition() - pPoint->GetSRT().pos;
			Vector3 nextOffsetWorld = pNext ? pNext->GetCameraPosition().GetCameraPosition() - pNext->GetSRT().pos : Vector3(0.0f, 0.0f, 0.0f);

			const float epsilon = 0.000001f;
			if (selfOffsetWorld.LengthSquared() < epsilon && nextOffsetWorld.LengthSquared() < epsilon)
			{
				continue;
			}

			pPoint->DrawOffsetRail(pNext, selfOffsetWorld, nextOffsetWorld);
		}
	}

	/// <summary>
	/// 今の調整値とプレイヤー位置から、追従カメラの位置・注視点・視野角を求める
	/// 速度はCameraタブのSpeed rateを使う(アンカー寄せ・レール・追従の遅れは含まない)
	/// </summary>
	void FollowCamera::CalcPreviewPose(GameObjects::Player& _player, Vector3& _outEye, Vector3& _outLookat, float& _outFov) const
	{
		const Debug::CameraTuning& tuningUI = Debug::CameraTuning::GetInstance();
		const Debug::CameraTuning::Params& tuning = tuningUI.params;

		Vector3 playerPos = _player.GetSRT().pos;
		const Vector3 worldUp = Vector3(0.0f, 1.0f, 0.0f);

		//	UpdateFollow と同じ式で、速度割合から距離と高さを求める
		Vector3 bezier = m_cameraPosBezierCurve.Evaluate(tuningUI.previewSpeedRate);
		float back = bezier.z + tuning.backOffset;
		float height = bezier.y + tuning.heightOffset;

		Quaternion yawRot = Quaternion::CreateFromAxisAngle(worldUp, _player.GetSRT().rot.y);
		Vector3 forward = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), yawRot);
		Vector3 right = worldUp.Cross(forward);

		_outEye = playerPos - forward * back + worldUp * height + right * tuning.sideOffset;
		_outLookat = playerPos + right * tuning.lookatRight + worldUp * tuning.lookatUp + forward * tuning.lookatForward;
		_outFov = tuning.fov + tuning.fovSpeedAdd * tuningUI.previewSpeedRate;

		if (tuning.fovKeepSize >= 0.5f)
		{
			//	画面のカメラはプレビューの視点なので、追従カメラの姿勢を持つ一時的なCameraで計算する
			_outEye = ::Camera(_outEye, _outLookat, worldUp).CalcPositionForFov(_outFov);
		}
	}

	/// <summary>
	/// プレビュー中のカメラに、Cameraタブの調整値を反映する
	/// 視野角は常に反映する。「View from follow camera」がONなら、位置と向きも追従カメラに合わせる
	/// ゲームに戻れば、追従カメラが毎フレーム設定し直すので、ここの値は残らない
	/// </summary>
	void FollowCamera::ApplyPreview(::Camera& _camera, GameObjects::Player* _pPlayer) const
	{
		const Debug::CameraTuning& tuningUI = Debug::CameraTuning::GetInstance();
		const Debug::CameraTuning::Params& tuning = tuningUI.params;

		_camera.SetFieldOfView(tuning.fov + tuning.fovSpeedAdd * tuningUI.previewSpeedRate);

		if (!tuningUI.lookThroughFollow || _pPlayer == nullptr)
		{
			return;
		}

		Vector3 eye;
		Vector3 lookat;
		float fov = 0.0f;
		CalcPreviewPose(*_pPlayer, eye, lookat, fov);

		//	注視点のオフセットはプレビュー中のカメラでは足されないので、ここで足す
		::Camera followCamera(eye, lookat, Vector3(0.0f, 1.0f, 0.0f));
		followCamera.SetOffset(tuning.offset);
		_camera.SetPreviewView(eye, lookat + followCamera.GetOffsetWorld());
	}

	/// <summary>
	/// プレビューモード(自由視点)中に、ゲーム中の追従カメラの位置と視線を目印として描く
	/// プレビュー中は追従カメラの更新が止まっているので、調整値(Cameraタブ)とプレイヤー位置から、
	/// 「今の設定ならゲーム中のカメラはここに来る」という位置を計算し直して表示する
	/// </summary>
	void FollowCamera::DrawPreviewMarker(::Camera& _camera, GameObjects::Player* _pPlayer) const
	{
		const Debug::CameraTuning& tuningUI = Debug::CameraTuning::GetInstance();
		//	追従カメラの映りを表示している間は、目印の中から見ることになるので描かない
		if (_camera.GetMode() != ::Camera::CameraMode::Preview || !tuningUI.showMarker || tuningUI.lookThroughFollow || _pPlayer == nullptr)
		{
			return;
		}

		const Vector3 worldUp = Vector3(0.0f, 1.0f, 0.0f);

		Vector3 cameraPos;
		Vector3 lookatPos;
		float markerFov = 0.0f;
		CalcPreviewPose(*_pPlayer, cameraPos, lookatPos, markerFov);

		//	カメラの形の目印(緑。四角い本体と、画角に合わせて開く三角錐の枠)は、Cameraが持つ部品に姿勢を渡して描かせる
		//	(プレビューモード中だけ描かれる)。注視点は赤い立方体で示す
		_camera.SetGizmoPose(cameraPos, lookatPos, worldUp, markerFov);
		_camera.DrawGizmo();

		Primitive::Cube cube;
		cube.Draw(Matrix4x4::CreateScale(3.0f) * Matrix4x4::CreateTranslation(lookatPos), Color(1.0f, 0.0f, 0.0f, 1.0f));

		//	カメラ位置から注視点へ向かう視線(水色)
		Vector3 sightVec = lookatPos - cameraPos;
		float sightLength = sightVec.Length();
		if (sightLength > 0.0001f)
		{
			Vector3 sightDir = sightVec / sightLength;
			Vector3 sightUp = (std::abs(sightDir.y) > 0.99f) ? Vector3(0.0f, 0.0f, 1.0f) : worldUp;	//	真上・真下を向くときは向きが定まらないので別の軸を使う

			const float sightThickness = 0.8f;
			Matrix4x4 sightMtx =
				Matrix4x4::CreateScale(sightThickness, sightThickness, sightLength) *
				Matrix4x4::CreateWorld((cameraPos + lookatPos) * 0.5f, sightDir, sightUp);
			cube.Draw(sightMtx, Color(0.0f, 0.8f, 1.0f, 1.0f));
		}
	}

	void FollowCamera::ResetSpring()
	{
		m_cameraSpringOffset = 0.0f;
		m_cameraSpringVelocity = 0.0f;
		m_justLanded = false;
	}

	void FollowCamera::OnLanded(float _landingSpeed)
	{
		m_justLanded = true;
		m_landingSpeed = _landingSpeed;
	}

	void FollowCamera::RestartBehind(float _yawRadians)
	{
		//	距離・高さの曲線はシーンが設定したものなので、残す
		const Math::BezierCurve3 curve = m_cameraPosBezierCurve;
		//	このフレームに渡された姿勢は残す(消すと、復帰の直後に追従カメラの値から補間してしまう)
		const bool hasEye = m_hasBaseEye, hasLookat = m_hasBaseLookat;
		const Vector3 eye = m_baseEye, lookat = m_baseLookat;
		const void* eyeSource = m_eyeSource;
		const void* lookatSource = m_lookatSource;
		const float eyeBlendTime = m_eyeBlendTime, lookatBlendTime = m_lookatBlendTime;
		Reset();
		m_cameraPosBezierCurve = curve;
		m_hasBaseEye = hasEye;
		m_hasBaseLookat = hasLookat;
		m_baseEye = eye;
		m_baseLookat = lookat;
		m_eyeSource = eyeSource;
		m_lookatSource = lookatSource;
		m_eyeBlendTime = eyeBlendTime;
		m_lookatBlendTime = lookatBlendTime;

		//	前の向きから回り込まないよう、向きも最初からプレイヤーに合わせる
		m_cameraRotation = Quaternion::CreateFromAxisAngle(Vector3(0.0f, 1.0f, 0.0f), _yawRadians);
		m_driftStartYaw = _yawRadians;
	}

	void FollowCamera::Update(::Camera& _camera, GameObject::GameObjectManager& _manager, GameObjects::Player& _player)
	{
		//	死亡から復帰したフレームは、車が瞬間移動している。死んだ場所で持っていた状態
		//	(レール・アンカーへの寄り・向きなど)を引きずると、カメラが遠くに残ってゆっくり戻るので、車の後ろから始め直す
		const bool isPlayerDead = _player.IsDead();
		if (m_wasPlayerDead && !isPlayerDead)
		{
			RestartBehind(_player.GetSRT().rot.y);
		}
		m_wasPlayerDead = isPlayerDead;

		m_pCamera = &_camera;
		m_pManager = &_manager;
		m_pPlayer = &_player;

		//	止めていた後は、描いていたCameraの値を、書き換える前に控える
		if (m_isSuspended)
		{
			m_resumeEye = _camera.GetPosition();
			m_resumeLookat = _camera.GetLookat();
		}
		BeginSwitchBlend();
		UpdateFollow();
		EndSwitchBlend();

		m_pCamera = nullptr;
		m_pManager = nullptr;
		m_pPlayer = nullptr;
	}

	/// <summary>
	/// 位置・注視点の持ち主(CameraPositionと追従カメラ)が切り替わったときの補間の準備(1フレームに1回、追従の計算の前に呼ぶ)
	/// 補間は追従の計算の途中(位置と注視点が決まった直後)でかける。そうすると、そのあとに作る視線・上方向・傾き・壁の回避が、
	/// 補間後の位置から計算されるので、上方向と視線がずれて画面が傾くことがない
	/// </summary>
	void FollowCamera::BeginSwitchBlend()
	{
		m_blendResumed = m_isSuspended;

		//	止めていた間はCameraの値で描いていたので、そこから始める。それ以外は、車が進んだ分を足した前の値から始める
		m_blendMoved = m_blendResumed ? Vector3(0.0f, 0.0f, 0.0f) : m_pPlayer->GetSRT().pos - m_lastPlayerPos;
		if (m_blendResumed)
		{
			m_eyeBlend.last = m_resumeEye;
			m_lookatBlendSwitch.last = m_resumeLookat;
		}
	}

	/// <summary>
	/// 切り替えの補間。「前の値 - 新しい値」の差を0へ近づけるので、切り替えの途中でも新しい値の動き(車への追従)はそのまま残る
	/// </summary>
	/// <param name="_blend">位置か注視点の補間の状態</param>
	/// <param name="_source">今の値の持ち主(追従カメラの値のときはnullptr)</param>
	/// <param name="_time">持ち主が切り替わるのにかける時間(秒)</param>
	/// <param name="_target">補間する前の、今の値</param>
	/// <returns>補間した値</returns>
	Vector3 FollowCamera::BlendSwitchValue(SwitchBlend& _blend, const void* _source, float _time, const Vector3& _target)
	{
		if (m_hasLastPose && (m_blendResumed || _source != _blend.source))
		{
			_blend.offset = _blend.last + m_blendMoved - _target;
			_blend.progress = 0.0f;
			//	追従カメラの値へ戻るときは持ち主が無いので、直前の持ち主の時間のままにする
			if (_source != nullptr)
			{
				_blend.time = _time;
			}
		}
		_blend.source = _source;
		if (_source != nullptr && _blend.progress >= 1.0f)
		{
			_blend.time = _time;	//	調整画面で変えた値を、次の切り替えに使えるよう覚えておく
		}
		const float dt = System::FPS::GetDeltaSeconds();
		_blend.progress = (_blend.time > 0.0f) ? std::min(_blend.progress + dt / _blend.time, 1.0f) : 1.0f;

		const float rate = _blend.progress * _blend.progress * (3.0f - 2.0f * _blend.progress);
		_blend.last = _target + _blend.offset * (1.0f - rate);
		return _blend.last;
	}

	/// <summary>
	/// 切り替えの補間の後始末(1フレームに1回、追従の計算のあとに呼ぶ)
	/// </summary>
	void FollowCamera::EndSwitchBlend()
	{
		m_lastPlayerPos = m_pPlayer->GetSRT().pos;
		m_hasLastPose = true;
		m_isSuspended = false;
	}

	/// <summary>
	/// カメラの位置を更新
	/// カメラをプレイヤーの背後に滑らかに移動する。
	/// </summary>
	void FollowCamera::UpdateFollow()
	{
		//	ImGui(プレビューモードのCameraタブ)で調整した値
		const System::Debug::CameraTuning::Params& tuning = System::Debug::CameraTuning::GetInstance().params;

		Vector3 playerPos = m_pPlayer->GetSRT().pos;
		float playerSpeed = m_pPlayer->GetSpeed();
		float playerGetSpeedLimit = m_pPlayer->GetSpeedLimit();
		float cameraMinPosZ = 0.0f;
		float cameraMaxPosZ = playerGetSpeedLimit;	//	プレイヤーの最高速度に合わせる

		// スピード補正
		playerSpeed = std::clamp(playerSpeed, cameraMinPosZ, cameraMaxPosZ);

		// ベジェ曲線で目標の距離と高さを取得
		Vector3 cameraBezierCurve = m_cameraPosBezierCurve.Evaluate(playerSpeed / playerGetSpeedLimit);
		float targetCameraBack = cameraBezierCurve.z;
		float targetCameraHeight = cameraBezierCurve.y;

		//	ドリフトブーストなどで速度が瞬間的に変わっても、距離感が急に飛ばないよう目標値へなめらかに近づける
		{
			float dt = System::FPS::GetDeltaSeconds();
			float distanceLerpRate = 1.0f - std::expf(-tuning.distanceSmoothSpeed * dt);	//	小さいほど遅れが大きくなる
			m_cameraBack += (targetCameraBack - m_cameraBack) * distanceLerpRate;
			m_cameraHeight += (targetCameraHeight - m_cameraHeight) * distanceLerpRate;
		}

		//	速いほど視野角を広げて、スピード感を出す
		//	設定値(tuning.fov)への上乗せ分だけをなめらかに動かすので、UIでFOVを変えるとすぐ反映される
		{
			const float speedRate = (playerGetSpeedLimit > 0.0f) ? playerSpeed / playerGetSpeedLimit : 0.0f;
			const float fovLerpRate = 1.0f - std::expf(-tuning.fovSmoothSpeed * System::FPS::GetDeltaSeconds());
			m_cameraSpeedFov += (tuning.fovSpeedAdd * speedRate - m_cameraSpeedFov) * fovLerpRate;
		}
		const float cameraFov = tuning.fov + m_cameraSpeedFov;

		float cameraBack = m_cameraBack + tuning.backOffset;
		float cameraHeight = m_cameraHeight + tuning.heightOffset;

		// ------------------------------------------------------
		// ★ ドリフト中はプレイヤーYawを使わず、保存したYawを使う
		// ------------------------------------------------------
		float playerYaw;

		if (m_pPlayer->GetIsDrifting())
		{
			playerYaw = m_driftStartYaw;   // ← カメラ固定
		}
		else
		{
			playerYaw = m_pPlayer->GetSRT().rot.y;  // ← 通常追従
			m_driftStartYaw = playerYaw;
		}

		//	ヨーの回転軸はワールドの上方向で固定する
		//	（下でカメラのupをロールさせるため、GetCamera().GetUP()を使うと
		//	次のフレームでヨーの軸自体が傾いてしまい、計算がおかしくなる）
		const Vector3 worldUp = Vector3(0.0f, 1.0f, 0.0f);
		Quaternion playerRot = Quaternion::CreateFromAxisAngle(worldUp, playerYaw);

		// カメラの現在の回転
		Quaternion camRot = m_cameraRotation;

		// Dot
		float dot = camRot.Dot(playerRot);

		// 反転防止
		if (dot < 0.0f)
		{
			playerRot = -playerRot;
			dot = -dot;
		}

		// 角度差
		float angle = std::acos(dot) * 2.0f;

		// 補間強度
		float followRate = (angle > tuning.rotThreshold) ? tuning.rotFollowFar : tuning.rotFollowNear;

		// Slerp
		camRot = Quaternion::Slerp(camRot, playerRot, followRate);
		m_cameraRotation = camRot;

		// forward ベクトル
		Vector3 forward = Vector3::Transform(Vector3(0, 0, 1), camRot);

		// 元のカメラ位置
		//	プレイヤーの実際の進行方向は forward の逆側(pos += moveDir*speed で、
		//	moveDirがforwardと同じ式のため)なので、カメラは forward と逆側(背後)に置く
		Vector3 cameraPos;
		//	着地のカメラばね: 着地した瞬間に沈む向きの速度を与え、あとは減衰振動で元の高さへ戻す
		{
			if (m_justLanded)
			{
				m_justLanded = false;
				float dip = std::min(m_landingSpeed * m_cameraSpringImpactScale, m_cameraSpringMaxDip);
				m_cameraSpringVelocity -= dip * std::sqrt(m_cameraSpringStiffness);
			}

			float springDt = std::min(System::FPS::GetDeltaSeconds(), 1.0f / 30.0f);	//	フレームが落ちたときに発散しないよう上限を設ける
			float springAccel = -m_cameraSpringStiffness * m_cameraSpringOffset - m_cameraSpringDamping * m_cameraSpringVelocity;
			m_cameraSpringVelocity += springAccel * springDt;
			m_cameraSpringOffset += m_cameraSpringVelocity * springDt;
		}

		cameraPos.x = playerPos.x - forward.x * cameraBack;
		cameraPos.z = playerPos.z - forward.z * cameraBack;
		cameraPos.y = playerPos.y + cameraHeight + m_cameraSpringOffset;

		//	カメラの右方向(左手系なのでup × 視線方向)へ、調整値ぶんずらす
		Vector3 cameraRight = worldUp.Cross(forward);
		cameraPos += cameraRight * tuning.sideOffset;

		//	CameraPositionが姿勢を決めているときは、それを元の位置にする。回り込みの中心も車ではなく注視点にする
		if (m_hasBaseEye)
		{
			cameraPos = m_baseEye;
		}
		//	切り替えの補間は、視線と上方向を作る前にかける(あとでかけると、上方向が古いままになり画面が傾く)
		cameraPos = BlendSwitchValue(m_eyeBlend, m_eyeSource, m_eyeBlendTime, cameraPos);
		const Vector3 pivotPos = m_hasBaseLookat ? m_baseLookat : playerPos;

		// ------------------------------------------------------
		// 注視点
		// 普段はプレイヤーを見る。CameraPointGroupのBoxに入っている間だけ、所属するポイントのうち
		// プレイヤーに一番近い1つへ向ける。寄り具合(0〜1)と向け先の座標の両方をなめらかに動かす
		// ------------------------------------------------------
		Vector3 lookatPos = playerPos + cameraRight * tuning.lookatRight + worldUp * tuning.lookatUp + forward * tuning.lookatForward;
		if (m_hasBaseLookat)
		{
			lookatPos = m_baseLookat;
		}
		{
			Vector3 groupTarget;
			//	Debug Informationの「Group Lookat」がOFFのときは、向け先を探さない(寄り具合が滑らかに0へ戻り、常にプレイヤーを見る)
			//	また、レール(つながったCameraPoint)の一部のポイントの球に当たっている間も、向け先を探さない(単体のポイントでは止めない)
			const bool stopByRailPoint = (tuning.groupLookatOffOnRail >= 0.5f) && IsPlayerHittingRailPoint(playerPos);
			bool hasGroupTarget = (tuning.groupLookatEnabled >= 0.5f) && !stopByRailPoint && FindGroupLookatTarget(playerPos, groupTarget);

			float dt = System::FPS::GetDeltaSeconds();
			float lookatLerpRate = 1.0f - std::expf(-tuning.groupLookatSpeed * dt);

			if (hasGroupTarget)
			{
				//	ほぼプレイヤーを見ている(＝向け先が画面に影響していない)間は、向け先を瞬間的に合わせてよい
				if (m_lookatBlend < 0.001f)
				{
					m_lookatFocusPos = groupTarget;
				}
				else
				{
					m_lookatFocusPos = Vector3::Lerp(m_lookatFocusPos, groupTarget, lookatLerpRate);
				}
			}
			//	グループの外では向け先は動かさず（最後の向け先のまま）、寄り具合だけ0へ戻す

			float targetLookatBlend = hasGroupTarget ? 1.0f : 0.0f;
			m_lookatBlend += (targetLookatBlend - m_lookatBlend) * lookatLerpRate;

			if (m_lookatBlend > 0.001f)
			{
				//	ポイントそのものではなく、プレイヤーとポイントの間(groupLookatRatioの位置)を見る。0.5なら中間地点
				lookatPos = Vector3::Lerp(lookatPos, m_lookatFocusPos, m_lookatBlend * tuning.groupLookatRatio);
			}
		}

		//	注視点も、視線を作る前に補間する
		lookatPos = BlendSwitchValue(m_lookatBlendSwitch, m_lookatSource, m_lookatBlendTime, lookatPos);

		// ------------------------------------------------------
		// 酔い対策の切り替え(調整タブ「Motion sickness countermeasure」: 0=なし / 1=案1 / 2=案2)
		// ------------------------------------------------------
		const int countermeasureMode = static_cast<int>(tuning.countermeasureMode + 0.5f);

		// ------------------------------------------------------
		// 案2:チルト(カメラの上下の向き)の制限
		// カメラがプレイヤーの真上に来て真下を向くと、視線とupがほぼ平行になり、画面の上下の向きが
		// 一瞬で180度近く回って酔う。そもそもその向きにならないよう、視線の上下の角度に上限を掛ける。
		// 上限を超えた分は、視線の水平方向を「カメラからプレイヤーへの向き」から「プレイヤーの進行方向」へ
		// 角度でなめらかに切り替える(真下に近いほど進行方向。水平方向が定まらず回るのを防ぐ)
		// ------------------------------------------------------
		if (countermeasureMode == 2)
		{
			Vector3 viewDir = lookatPos - cameraPos;
			float viewLength = viewDir.Length();
			if (viewLength > 0.0001f)
			{
				viewDir /= viewLength;

				float pitchDeg = DirectX::XMConvertToDegrees(std::asinf(std::min(std::max(viewDir.y, -1.0f), 1.0f)));	//	水平が0、上向きが正
				float limitedPitchDeg = pitchDeg;
				float excessDeg = 0.0f;		//	上限を超えた角度
				float excessRangeDeg = 1.0f;	//	超えた角度が、上限から鉛直までのどれだけに当たるかの分母

				if (pitchDeg < -tuning.tiltMaxDown)
				{
					limitedPitchDeg = -tuning.tiltMaxDown;
					excessDeg = -pitchDeg - tuning.tiltMaxDown;
					excessRangeDeg = std::max(90.0f - tuning.tiltMaxDown, 1.0f);
				}
				else if (pitchDeg > tuning.tiltMaxUp)
				{
					limitedPitchDeg = tuning.tiltMaxUp;
					excessDeg = pitchDeg - tuning.tiltMaxUp;
					excessRangeDeg = std::max(90.0f - tuning.tiltMaxUp, 1.0f);
				}

				if (excessDeg > 0.0f)
				{
					float w = std::min(excessDeg / excessRangeDeg, 1.0f);
					w = w * w * (3.0f - 2.0f * w);

					//	水平方向の向き(yaw)。視線がほぼ鉛直で水平成分が無いときは進行方向を使う
					float forwardYaw = std::atan2f(forward.x, forward.z);
					float viewYaw = (viewDir.x * viewDir.x + viewDir.z * viewDir.z > 0.000001f) ? std::atan2f(viewDir.x, viewDir.z) : forwardYaw;

					float yawDiff = forwardYaw - viewYaw;
					if (yawDiff > DirectX::XM_PI)
					{
						yawDiff -= DirectX::XM_2PI;
					}
					else if (yawDiff < -DirectX::XM_PI)
					{
						yawDiff += DirectX::XM_2PI;
					}
					float yaw = viewYaw + yawDiff * w;

					float pitch = DirectX::XMConvertToRadians(limitedPitchDeg);
					Vector3 limitedDir(std::sinf(yaw) * std::cosf(pitch), std::sinf(pitch), std::cosf(yaw) * std::cosf(pitch));
					lookatPos = cameraPos + limitedDir * viewLength;
				}
			}
		}

		// カメラにセット（基準位置）
		GetCamera().SetPosition(cameraPos);
		GetCamera().SetLookat(lookatPos);
		GetCamera().SetOffset(tuning.offset);	//	注視点のオフセット(カメラシェイクとは別)。描画のときに足される
		GetCamera().SetFieldOfView(cameraFov);

		//	視野角に合わせて距離を変える(調整タブの「fov」欄でONのときだけ)
		//	cameraPosは毎フレーム作り直した位置なので、補正が重なっていくことはない
		if (tuning.fovKeepSize >= 0.5f)
		{
			cameraPos = GetCamera().CalcPositionForFov(cameraFov);
			GetCamera().SetPosition(cameraPos);
		}

		//	壁・トンネルに埋もれないようにする(車との間に壁があれば、手前まで寄せる)
		cameraPos = AvoidWalls(playerPos, cameraPos);

		//	プレイヤーに近づきすぎないようにする(壁よけで寄せたあとに行う)
		if (tuning.collisionEnabled >= 0.5f)
		{
			cameraPos = KeepAwayFromPlayer(playerPos, cameraPos, forward);
		}
		GetCamera().SetPosition(cameraPos);

		// ------------------------------------------------------
		// カメラのロール（傾き）
		// プレイヤー（車）の傾き(rot.z)を取得し、その分だけカメラのupベクトルを
		// カメラの前方軸まわりに回転させることで、カメラ自体も車と一緒に傾ける
		// ------------------------------------------------------
		{
			//	車の傾きをそのまま使うと酔いやすいので、控えめな量だけ反映する
			float targetRoll = m_pPlayer->GetSRT().rot.z * tuning.rollScale;

			//	目標のロール角に瞬時に合わせず、少し遅れてなめらかに近づける（指数減衰）
			//	フレームレートが変わっても遅れ具合が変わらない
			float dt = System::FPS::GetDeltaSeconds();
			float rollLerpRate = 1.0f - std::expf(-tuning.rollSmoothSpeed * dt);	//	小さいほど遅れが大きくなる
			m_cameraRoll += (targetRoll - m_cameraRoll) * rollLerpRate;

			Quaternion rollRot = Quaternion::CreateFromAxisAngle(forward, m_cameraRoll);
			Vector3 rolledUp = Vector3::Transform(worldUp, rollRot);

			//	カメラがプレイヤーのほぼ真上(真下)に来て、鉛直に近い向きを見るとき、
			//	視線とupがほぼ平行になり、目標の向き(特に画面の上の向き)が一瞬で180度近く回る。
			//	目標の向きへ一気に合わせず、鉛直に近いときだけ向き(クオータニオン)の追従をゆっくりにして、
			//	カメラをゆっくり下へ向けるように回す(鉛直から遠いときは今までどおり瞬時に合わせる)
			//	(案1。調整タブの「Motion sickness countermeasure」で選んだときだけ働く)
			if (countermeasureMode == 1)
			{
				Vector3 viewDir = lookatPos - cameraPos;
				float viewLength = viewDir.Length();
				if (viewLength > 0.0001f)
				{
					viewDir /= viewLength;

					//	目標の向き(右・上・前の3軸)。upと視線が平行で右が決まらないときは、今の向きの右を使う
					Vector3 targetRight = rolledUp.Cross(viewDir);
					if (targetRight.LengthSquared() < 0.000001f)
					{
						targetRight = m_hasCameraViewRot ? Vector3::Transform(Vector3(1.0f, 0.0f, 0.0f), m_cameraViewRot) : Vector3(1.0f, 0.0f, 0.0f);
					}
					targetRight.Normalize();
					Vector3 targetUp = viewDir.Cross(targetRight);

					Matrix4x4 basis = Matrix4x4::Identity;
					basis._11 = targetRight.x;	basis._12 = targetRight.y;	basis._13 = targetRight.z;
					basis._21 = targetUp.x;		basis._22 = targetUp.y;		basis._23 = targetUp.z;
					basis._31 = viewDir.x;		basis._32 = viewDir.y;		basis._33 = viewDir.z;
					Quaternion targetRot = Quaternion::CreateFromRotationMatrix(basis);

					if (!m_hasCameraViewRot)
					{
						m_cameraViewRot = targetRot;
						m_hasCameraViewRot = true;
					}

					//	鉛直に近いほど(0〜1)、向きの追従をゆっくりにする
					const float startVertical = std::cosf(DirectX::XMConvertToRadians(tuning.verticalTurnAngle));
					const float endVertical = std::cosf(DirectX::XMConvertToRadians(tuning.verticalTurnAngle * 0.45f));
					float t = (std::abs(viewDir.y) - startVertical) / (endVertical - startVertical);
					t = std::min(std::max(t, 0.0f), 1.0f);
					t = t * t * (3.0f - 2.0f * t);

					//	プレイヤーがどれかのCameraPointの当たり判定(球)の中にいるか。いる間も向きの追従をゆっくりにする
					//	(キャッシュせず毎回取得。出入りで追従率が飛ばないよう、0〜1の寄り具合をなめらかに動かす)
					//	複数の球に同時に入っているときは、プレイヤーに一番近いポイントを使う
					//	その球の速さは、そのポイントが所属するCameraPointGroupが持つ値があればそれを、無ければ共通値を使う
					bool isInsideCameraPoint = false;
					float nearestInsideDistSq = 0.0f;
					float targetPointTurnSpeed = tuning.pointTurnSpeed;
					for (auto* pPoint : GetGameObjectManager().GetAllOfType<GameObjects::CameraPoint>())
					{
						if (pPoint->HasSubCamera())
						{
							continue;	//	サブカメラ用のポイントは、メインカメラの追従を遅くしない
						}
						float pointRadius = pPoint->GetHitRadius();
						float distSq = (pPoint->GetSRT().pos - playerPos).LengthSquared();
						if (distSq < pointRadius * pointRadius && (!isInsideCameraPoint || distSq < nearestInsideDistSq))
						{
							isInsideCameraPoint = true;
							nearestInsideDistSq = distSq;

							targetPointTurnSpeed = tuning.pointTurnSpeed;
							if (pPoint->HasGroup())
							{
								GameObjects::CameraPointGroup* pGroup = GetGameObjectManager().GetGameObject<GameObjects::CameraPointGroup>(pPoint->GetGroupName());
								if (pGroup != nullptr && pGroup->HasPointTurnSpeed())
								{
									targetPointTurnSpeed = pGroup->GetPointTurnSpeed();
								}
							}
						}
					}
					float dtTurn = System::FPS::GetDeltaSeconds();
					float pointBlendRate = 1.0f - std::expf(-tuning.pointTurnBlendSpeed * dtTurn);
					m_pointTurnBlend += ((isInsideCameraPoint ? 1.0f : 0.0f) - m_pointTurnBlend) * pointBlendRate;

					//	球の外にいる間(ゆっくり度合いがほぼ0)は、速さを今の目標に合わせておく。球の中で別グループの球に移ったときだけ、
					//	速さが急に変わらないよう、ゆっくり度合いの切り替えと同じ速さで近づける
					if (m_pointTurnBlend < 0.001f || m_pointTurnSpeedCurrent <= 0.0f)
					{
						m_pointTurnSpeedCurrent = targetPointTurnSpeed;
					}
					else if (isInsideCameraPoint)
					{
						m_pointTurnSpeedCurrent += (targetPointTurnSpeed - m_pointTurnSpeedCurrent) * pointBlendRate;
					}

					//	遅い側の追従率を使う。どちらも遠い(0)なら1(瞬時に合わせる)
					//	鉛直に近いほど / CameraPointの中にいるほど、指数減衰の遅い追従率へ近づける
					float slowRateVertical = 1.0f - std::expf(-tuning.verticalTurnSpeed * dtTurn);
					float slowRatePoint = 1.0f - std::expf(-m_pointTurnSpeedCurrent * dtTurn);
					float turnRateVertical = 1.0f + (slowRateVertical - 1.0f) * t;
					//	CameraPositionの注視点を中心に寄るときは遅らせない(向きが遅れると、注視点が画面の中心から流れる)
					const float pointSlowAmount = (m_hasBaseEye || m_hasBaseLookat) ? 0.0f : m_pointTurnBlend;
					float turnRatePoint = 1.0f + (slowRatePoint - 1.0f) * pointSlowAmount;
					float turnRate = std::min(turnRateVertical, turnRatePoint);

					m_cameraViewRot = Quaternion::Slerp(m_cameraViewRot, targetRot, turnRate);
					m_cameraViewRot.Normalize();

					//	なめらかにした向きから、カメラの視線とupを作り直す(位置と注視点までの距離は変えない)
					Vector3 smoothForward = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), m_cameraViewRot);
					rolledUp = Vector3::Transform(Vector3(0.0f, 1.0f, 0.0f), m_cameraViewRot);
					GetCamera().SetLookat(cameraPos + smoothForward * viewLength);
				}
			}
			else
			{
				//	案1を使っていない間は状態を捨てる(次に案1へ切り替えたとき、古い向きから追いかけ始めないように)
				m_hasCameraViewRot = false;
				m_pointTurnBlend = 0.0f;
			}

			GetCamera().SetUP(rolledUp);
		}

		// ------------------------------------------------------
		// プレイヤーを画面内に収める(Keep player in frame)
		// カーブなどでプレイヤーが画面の端へ寄ったとき、「許す範囲」(画面の中央から端までを1とした割合)を超えそうなら、
		// カメラの向きだけを最小限回して、プレイヤーを範囲の縁へ戻す。範囲の内側では何もしない
		// (案1のゆっくりした追従などは、範囲の内側ではそのまま働き、縁に来たときだけ強制的に追従する)
		// 酔い対策の処理の後に行い、案1が持つ「なめらかにした向き」も、直した結果に更新する
		// 上方向は今のまま(水平の傾きを増やさない)にするため、1回の回転では少し誤差が残る。誤差が小さくなるまで数回繰り返す
		// 注意:プレイヤーがカメラの後ろ側(視線の向きと逆)にいるときは、回転だけでは映せないので何もしない
		// ------------------------------------------------------
		if (tuning.keepInFrameEnabled >= 0.5f)
		{
			const Vector3 camPos = GetCamera().GetPosition();
			const Vector3 camUp = GetCamera().GetUP();
			//	描画時に足されるオフセットも含めた視線で、プレイヤーが画面のどこに映るかを調べる
			//	(含めないと、オフセットで画面の下へずらした分だけ、範囲の判定がずれる)
			const Vector3 offsetWorld = GetCamera().GetOffsetWorld();
			Vector3 camForward = GetCamera().GetLookat() + offsetWorld - camPos;
			const float viewLength = camForward.Length();

			//	プレイヤーの位置(足元より少し上)
			const float playerFocusHeight = 3.0f;
			const Vector3 toPlayer = (playerPos + Vector3(0.0f, playerFocusHeight, 0.0f)) - camPos;
			const Vector3 playerDir = (toPlayer.LengthSquared() > 0.000001f) ? toPlayer / toPlayer.Length() : Vector3(0.0f, 0.0f, 1.0f);

			const float aspect = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());
			const float tanHalfV = std::tanf(DirectX::XMConvertToRadians(cameraFov * 0.5f));
			const float tanHalfH = tanHalfV * aspect;
			const float allowed = std::min(std::max(tuning.keepInFrameRatio, 0.0f), 1.0f);
			const float tolerance = 0.002f;	//	これ以下のずれは、直さない(誤差の収束判定)

			bool corrected = false;

			if (viewLength > 0.0001f)
			{
				camForward /= viewLength;

				for (int iteration = 0; iteration < 4; iteration++)
				{
					//	今のカメラの座標系(右・上・前)
					Vector3 camRight = camUp.Cross(camForward);
					if (camRight.LengthSquared() < 0.000001f)
					{
						break;
					}
					camRight.Normalize();
					const Vector3 camTrueUp = camForward.Cross(camRight);

					//	プレイヤーの画面上の位置(中央が0、画面の端が±1)
					const float localX = toPlayer.Dot(camRight);
					const float localY = toPlayer.Dot(camTrueUp);
					const float localZ = toPlayer.Dot(camForward);
					if (localZ <= 0.0001f)
					{
						break;	//	プレイヤーがカメラの後ろ側にいる
					}
					const float screenX = (localX / localZ) / tanHalfH;
					const float screenY = (localY / localZ) / tanHalfV;

					if (std::abs(screenX) <= allowed + tolerance && std::abs(screenY) <= allowed + tolerance)
					{
						break;	//	範囲の中(または誤差の範囲で縁)
					}

					//	プレイヤーを置きたい画面上の位置(範囲の縁)と、その位置に見える方向
					const float targetX = std::min(std::max(screenX, -allowed), allowed);
					const float targetY = std::min(std::max(screenY, -allowed), allowed);
					Vector3 wantedDir = camRight * (targetX * tanHalfH) + camTrueUp * (targetY * tanHalfV) + camForward;
					wantedDir.Normalize();

					//	wantedDir を playerDir へ回す最小の回転(ロドリゲスの回転公式)を、カメラの視線に掛ける
					Vector3 axis = wantedDir.Cross(playerDir);
					const float sinAngle = axis.Length();
					if (sinAngle < 0.000001f)
					{
						break;
					}
					axis /= sinAngle;
					const float cosAngle = std::min(std::max(wantedDir.Dot(playerDir), -1.0f), 1.0f);
					Vector3 newForward =
						camForward * cosAngle +
						axis.Cross(camForward) * sinAngle +
						axis * (axis.Dot(camForward) * (1.0f - cosAngle));
					newForward.Normalize();

					//	視線が上方向とほぼ平行になる場合は、上方向との関係が崩れるので打ち切る
					if (std::abs(newForward.Dot(camUp)) > 0.999f * camUp.Length())
					{
						break;
					}

					camForward = newForward;
					corrected = true;
				}
			}

			if (corrected)
			{
				//	オフセットは描画時に足されるので、注視点には、オフセットを引いた分を入れる
				const Vector3 correctedLookat = camPos + camForward * viewLength - offsetWorld;
				GetCamera().SetLookat(correctedLookat);

				//	案1の「なめらかにした向き」も、直した結果に合わせる(合わせないと、次のフレームで遅い追従が打ち消す)
				//	この向きはオフセットを含まない視線なので、引いた後の注視点から求める
				Vector3 baseForward = correctedLookat - camPos;
				if (m_hasCameraViewRot && baseForward.LengthSquared() > 0.000001f)
				{
					baseForward.Normalize();
					Vector3 newRight = camUp.Cross(baseForward);
					if (newRight.LengthSquared() > 0.000001f)
					{
						newRight.Normalize();
						const Vector3 newTrueUp = baseForward.Cross(newRight);

						Matrix4x4 basis = Matrix4x4::Identity;
						basis._11 = newRight.x;		basis._12 = newRight.y;		basis._13 = newRight.z;
						basis._21 = newTrueUp.x;	basis._22 = newTrueUp.y;	basis._23 = newTrueUp.z;
						basis._31 = baseForward.x;	basis._32 = baseForward.y;	basis._33 = baseForward.z;
						m_cameraViewRot = Quaternion::CreateFromRotationMatrix(basis);
					}
				}
			}
		}

		//	カウンターウェイトはCameraが持つ(描画の直前に働く)。ここでは調整値の強さを渡すだけ
		GetCamera().SetCounterWeightSpeed(tuning.counterWeightSpeed);
	}

	/// <summary>
	/// 指定した座標(コーナーカメラアンカー)が壁またはトンネルに埋まっているかどうかを判定する
	/// </summary>
	/// <param name="_pos">判定したい座標</param>
	/// <returns>埋まっているならtrue</returns>
	/// <summary>
	/// 車からカメラへ向かう線が、壁・トンネルに当たる位置を調べる
	/// 各板をカメラの余白ぶん太らせた箱として、線がいちばん手前で入る割合を返す
	/// </summary>
	/// <returns>0(車の位置)〜1(当たらない=カメラの位置まで届く)</returns>
	float FollowCamera::FindWallHitRatio(const Vector3& _from, const Vector3& _to)
	{
		const float margin = 2.0f;	//	カメラと壁の間にあける距離(ニアクリップ1.0より大きくする)

		//	壁(Wall)はCollisionManagerに聞く。トンネルは当たり判定をまだ持っていないので、ここで板を調べる
		float nearest = Collision::CollisionManager::GetInstance().FindLineHitRatio(_from, _to, margin);
		for (const auto& obb : GetTunnelWallOBBs(GetGameObjectManager()))
		{
			nearest = std::min(nearest, Collision::LineBoxHitRatio(obb, _from, _to, margin));
		}

		return nearest;
	}

	/// <summary>
	/// プレイヤーの球とカメラの球が重ならないように、カメラを外へ押し出す
	/// 球の中心はプレイヤー(車の中)とカメラ。2つの半径の合計より近づいたら、プレイヤーから見た同じ向きのまま、その距離まで離す
	/// 位置は球の表面へ動くだけなので、カメラが球の中を通る動きでも、位置は途切れずにつながる
	/// </summary>
	/// <param name="_playerPos">プレイヤーの座標</param>
	/// <param name="_cameraPos">押し出す前のカメラの座標</param>
	/// <param name="_forward">プレイヤーの進行方向(カメラが球の中心にあって向きが決まらないときに、その反対へ出す)</param>
	/// <returns>押し出したあとのカメラの座標</returns>
	Vector3 FollowCamera::KeepAwayFromPlayer(const Vector3& _playerPos, const Vector3& _cameraPos, const Vector3& _forward)
	{
		const Debug::CameraTuning::Params& tuning = Debug::CameraTuning::GetInstance().params;
		const float focusHeight = 6.0f;	//	壁よけと同じ、プレイヤーの球の中心の高さ
		const float minDistance = tuning.playerCollisionRadius + tuning.cameraCollisionRadius;

		const Vector3 focus = _playerPos + Vector3(0.0f, focusHeight, 0.0f);
		Vector3 toCamera = _cameraPos - focus;
		const float distance = toCamera.Length();
		if (distance >= minDistance)
		{
			return _cameraPos;
		}

		//	ほぼ真上・中心に重なっていて向きが決まらないときは、進行方向の反対へ出す
		if (distance < 0.0001f)
		{
			toCamera = -_forward;
			if (toCamera.LengthSquared() < 0.000001f)
			{
				toCamera = Vector3(0.0f, 0.0f, -1.0f);
			}
		}
		toCamera.Normalize();
		return focus + toCamera * minDistance;
	}

	/// <summary>
	/// 壁・トンネルに埋もれないカメラ位置を返す
	/// 間に壁があれば手前まで寄せる。寄せた分だけ高くして、車の中に入らず、車が見下ろせるようにする
	/// 寄せるのはすぐに行い(埋もれないように)、戻るのはゆっくりにする(急に離れないように)
	/// </summary>
	/// <param name="_playerPos">車の位置</param>
	/// <param name="_cameraPos">壁を考えないときのカメラ位置</param>
	Vector3 FollowCamera::AvoidWalls(const Vector3& _playerPos, const Vector3& _cameraPos)
	{
		const float focusHeight = 6.0f;		//	線を引き始める高さ(車の中)
		const float extraHeight = 20.0f;	//	車の位置まで寄せきったときに、追加で上げる高さ
		const float returnSpeed = 4.0f;		//	元の距離へ戻る速さ(小さいほどゆっくり)

		const Vector3 focus = _playerPos + Vector3(0.0f, focusHeight, 0.0f);

		const float hitRatio = FindWallHitRatio(focus, _cameraPos);
		if (hitRatio < m_cameraWallRatio)
		{
			m_cameraWallRatio = hitRatio;
		}
		else
		{
			const float rate = 1.0f - std::expf(-returnSpeed * System::FPS::GetDeltaSeconds());
			m_cameraWallRatio += (hitRatio - m_cameraWallRatio) * rate;
		}

		if (m_cameraWallRatio > 0.999f)
		{
			return _cameraPos;
		}

		//	水平方向は壁の手前まで寄せ、高さは元の高さより下げない(寄せるほど高くする)
		Vector3 result = focus + (_cameraPos - focus) * m_cameraWallRatio;
		result.y = std::max(result.y, _cameraPos.y + (1.0f - m_cameraWallRatio) * extraHeight);

		//	高くした先にトンネルの天井などがあれば、その手前で止める
		const float raisedRatio = FindWallHitRatio(focus, result);
		return focus + (result - focus) * raisedRatio;
	}

	/// <summary>
	/// プレイヤーが、レール(つながったCameraPoint)の一部のポイントの球に入っているかを調べる
	/// 「レールの一部」とは、次のポイントを持つポイント、または他のポイントの「次のポイント」になっているポイント(終点)。
	/// どこにもつながっていない単体のポイントは含めない
	/// </summary>
	/// <param name="_playerPos">プレイヤーの座標</param>
	/// <returns>レールの一部のポイントの球(HitRadius)に入っているならtrue</returns>
	bool FollowCamera::IsPlayerHittingRailPoint(const Vector3& _playerPos)
	{
		//	キャッシュせず毎回取得する(PreviewModeUIで削除・追加されても最新の状態が反映される)
		std::vector<GameObjects::CameraPoint*> cameraPoints = GetGameObjectManager().GetAllOfType<GameObjects::CameraPoint>();

		//	他のポイントから「次のポイント」として指されている名前の一覧(終点を見つけるため)
		std::unordered_set<std::string> referencedNames;
		for (auto* pPoint : cameraPoints)
		{
			if (pPoint->HasNextPoint())
			{
				referencedNames.insert(pPoint->GetNextPointName());
			}
		}

		for (auto* pPoint : cameraPoints)
		{
			const bool isRailMember = pPoint->HasNextPoint() || referencedNames.contains(GetGameObjectManager().GetNameOf(pPoint));
			if (!isRailMember || pPoint->HasSubCamera())
			{
				continue;
			}

			const float radius = pPoint->GetHitRadius();
			if ((pPoint->GetSRT().pos - _playerPos).LengthSquared() < radius * radius)
			{
				return true;
			}
		}

		return false;
	}

	/// <summary>
	/// プレイヤーが入っているCameraPointGroupを探し、そのグループに所属する(GroupNameが一致する)
	/// CameraPointのうち、プレイヤーに一番近いものの座標を取得する
	/// 複数のグループに同時に入っている場合は、最初に見つかったポイント持ちのグループを使う
	/// </summary>
	/// <param name="_playerPos">プレイヤーの座標</param>
	/// <param name="_outTarget">見つかった場合の注視先の座標</param>
	/// <returns>Boxの中にいて、かつ所属ポイントが1つ以上あるならtrue</returns>
	bool FollowCamera::FindGroupLookatTarget(const Vector3& _playerPos, Vector3& _outTarget)
	{
		//	キャッシュせず毎回取得する(PreviewModeUIで削除・追加されても最新の状態が反映される)
		std::vector<GameObjects::CameraPoint*> cameraPoints = GetGameObjectManager().GetAllOfType<GameObjects::CameraPoint>();

		for (auto* pGroup : GetGameObjectManager().GetAllOfType<GameObjects::CameraPointGroup>())
		{
			if (!pGroup->Contains(_playerPos))
			{
				continue;
			}

			std::string groupName = GetGameObjectManager().GetNameOf(pGroup);

			GameObjects::CameraPoint* pNearest = nullptr;
			float nearestDistSq = 0.0f;

			for (auto* pPoint : cameraPoints)
			{
				if (pPoint->HasSubCamera() || !pPoint->HasGroup() || pPoint->GetGroupName() != groupName)
				{
					continue;
				}

				float distSq = (pPoint->GetSRT().pos - _playerPos).LengthSquared();
				if (pNearest == nullptr || distSq < nearestDistSq)
				{
					nearestDistSq = distSq;
					pNearest = pPoint;
				}
			}

			//	プレイヤーに一番近いポイントが、向け先の候補。そのポイントが「向け先にしない」設定なら、このグループでは向けない
			//	(OFFのポイントを飛ばして別のポイントを向けると、遠いポイントへ急に振られるため、一番近いポイントで決める)
			//	これで、レールの始点では向け、終点では向けない、のようにポイントごとに切り替えられる
			if (pNearest != nullptr && pNearest->IsLookatTarget())
			{
				_outTarget = pNearest->GetSRT().pos;
				return true;
			}
		}

		return false;
	}
}
