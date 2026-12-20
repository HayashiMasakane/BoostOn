#pragma once
#include"System/GameObject.h"
#include<string>
#include<memory>
#include<array>
#include<vector>
#include "System/Cube.h"
#include"System/Beziercurve.h"
#include"System/CameraPosition.h"
#include"System/Ray.h"
#include"System/Collision.h"
#include"System/ButtonSensor.h"
#include"System/Model3D.h"
#include"System/Shader.h"
#include"System/SoundData.h"
#include"System/SpotLight.h"
#include"Effect/EngineFlare.h"
#include"Effect/GroundDust.h"
#include"Effect/LensDistortionSphere.h"
#include"Effect/WindSwirl.h"
#include"Effect/Explosion.h"
#include"Effect/ShockWave.h"

namespace GameObjects
{
	class Player :public System::GameObject::GameObject
	{
	public:
		//	調整欄・CSVの保存/読み込みで使う、項目名と値(と調整できる範囲)の対応表
		struct TuningEntry
		{
			const char* name;
			float* pValue;
			float min;
			float max;
		};

		//	前が塞がれたときの死亡の設定(ゲームルールの値。調整欄から直接書き換える)
		struct FrontBlockedParams
		{
			bool isEnabled = true;		//	前が塞がれたら死亡するか
			float distance = 10.0f;		//	センサーを、車の中心から前へ置く距離
			float radius = 1.0f;		//	センサーの球の半径(小さいほど「センサーの中心が壁の中」に近い)
			float deathTime = 0.3f;		//	塞がれた状態がこの時間(秒)続いたら死亡する
			float maxSpeed = 50.0f;		//	前へ進む速さがこれ未満のときだけ「進めない」とみなす(壁に沿って滑っている間は含めない)
		};

	private:
		//	ステータス
		float m_speed = 0.0f;			//	現在速度
		float m_maxSpeed = 0.0f;		//	最大速度
		float m_acceleration = 0.0f;	//	加速度
		float m_deceleration = 0.0f;	//	減速度
		float m_valueRotateModel = 0.01f;//	回転量
		float m_rateRotateModel = 0.01f;	//	回転の滑らかさ

		//	以下はData/Player/のCSVから読み込む値(CSVが無い・項目が無いときは、ここの初期値のまま動く)
		float m_driftRotateScale = 2.0f;	//	ドリフト中の回転量にかける倍率
		float m_maxRoll = 0.35f;			//	車体の最大の傾き(ラジアン。約20度)
		float m_rollSmooth = 0.1f;			//	傾きが目標へ近づく割合(1フレームあたり)
		float m_wallSlideRate = 0.2f;		//	壁に当たっている間の上限速度(最大速度に対する割合)
		float m_wallDecelScale = 2.0f;		//	壁ずりの上限を超えているときの減速倍率
		std::array<float, 4> m_curvePoints = { 0.0f, 100.0f, 250.0f, 300.0f };	//	速度→移動量のベジェ曲線の制御点(縦の値)


		bool m_isDrifting = false;

		float m_wallAheadRate = 1.0f;			//	移動量にかける倍率(進行方向の壁が近いときにSceneが下げる)

		//	自動操縦(ルートエディタなど)。有効な間は、キーボードのかわりにSetAutoInput()で渡した入力で動く
		bool m_autoInputEnabled = false;
		float m_autoInputX = 0.0f;		//	左右(-1〜1。+で右へ回る)
		float m_autoInputZ = 0.0f;		//	前後(+1でアクセル、0で離す)
		float m_autoBrake = 0.0f;		//	ブレーキの強さ(0〜1)
		bool m_autoInputDrift = false;	//	ドリフトキーを押している扱いにするか
		float m_autoTargetSpeed = -1.0f;	//	目標の移動の速さ(GetMoveSpeed()の値)。0以上なら、アクセル/ブレーキのかわりにこの速さへ合わせる。負なら使わない
		float m_autoDriftRotateScale = 0.0f;	//	自動操縦中のドリフトの回転の倍率。0以下ならm_driftRotateScaleを使う
		//	ドリフト解除ブースト(m_speedには直接足さず、移動量計算のときだけ加算する)
		bool m_wasDriftingForSpeedBoost = false;	//	直前フレームのドリフト状態(解除した瞬間を検出するため。速度ブースト専用)
		float m_driftBoostAmount = 0.0f;			//	現在の速度ブースト量。移動量計算時に速度へ加算する
		float m_driftBoostPower = 150.0f;			//	ドリフトを解除した瞬間にm_driftBoostAmountへ入れる量
		float m_driftBoostTimer = 0.0f;				//	m_driftBoostAmountが0まで下がりきるまでの残り時間(秒)
		float m_driftBoostDuration = 3.0f;			//	ブーストが0まで下がりきるのにかける時間(秒)

		float m_driftEndStopTimer = 0.0f;			//	ドリフト解除直後に移動を止める残り時間(秒)
		float m_driftEndStopDuration = 0.15f;		//	ドリフト解除直後に移動を止める時間(秒)。ゲームルールの値を、SetDriftEndStopDuration()で受け取る



		//	当たり判定系
		bool m_isHitWall = false;	//	壁にあたっているかどうか

		//	壁への当たり方(まっすぐ/斜め)の判定
		//	進行方向と「壁の面に垂直な向き」のなす角が、この値以下ならまっすぐ、超えたら斜め(度。CSVのWallHeadOnAngleで調整)
		float m_wallHeadOnAngleDeg = 30.0f;
		bool m_isWallDeathFrontOnly = true;	//	壁で死亡するのは、車の正面で当たったときだけか(横・斜めなら生き残る。ゲームルールの値をSceneが渡す)

		//	前が塞がれたときの死亡。車の前に置いた小さな球(センサー)が壁の中に入り、しかも前へ進めていない状態が続くと、
		//	正面に当たったのと同じ扱いで死亡する(角に挟まったときなど、斜めに当たっても進めない場合のため)
		FrontBlockedParams m_frontBlockedParams;
		System::Collision::Collider* m_bodyCollider = nullptr;	//	車体の当たり判定(所有は基底クラス)
		//	ボタン型の当たり判定。押されたら、次のOnUpdateで死亡する(CollisionManagerに登録した壁が相手)
		System::Collision::ButtonSensor m_button;
		float m_bodyRadius = 0.0f;		//	車体の当たり判定の半径(Sceneが渡した値)
		bool m_wasButtonPressed = false;
		bool m_isStageHeadOnHit = false;	//	ボタンが当たらない壁(トンネル・一方通行)に、正面で当たったか
		System::Collision::BoundingSphere m_frontSensor = { Vector3(0.0f, 0.0f, 0.0f), 1.0f };	//	前のセンサー(位置はUpdateFrontSensorが車に合わせる。壁との照合はSceneが行う)
		float m_frontBlockedTimer = 0.0f;			//	前が塞がれている状態が続いている時間(秒)
		bool m_isFrontBlockedDeath = false;			//	前が塞がれて、死亡する時間に達したか
		Vector3 m_frontBlockedPrevPos = Vector3(0.0f, 0.0f, 0.0f);	//	前回のUpdateFrontBlockedのときの位置(前へ進めた量を測る)
		bool m_hasWallHitInfo = false;		//	今フレーム、壁の当たり方が報告されているか
		bool m_isHeadOnWallHit = false;		//	今フレームの当たりが、まっすぐか(死亡判定の対象)
		float m_wallHitAngleDeg = 0.0f;		//	今フレームの、進行方向と壁の垂直方向のなす角(度。0がまっすぐ、90が壁と平行)

		//	壁にまっすぐ当たったときの死亡と、リスポーン
		float m_deathHitSpeed = 200.0f;		//	この速さ(GetMoveSpeed()の値)以上で壁に当たると死亡する。値はゲームルールからSceneが渡す
		bool m_hasRespawnPoint = false;		//	リスポーン地点が登録されているか(未登録なら、最初の更新時の位置・向きを登録する)
		Vector3 m_respawnPos = Vector3(0.0f, 0.0f, 0.0f);	//	リスポーンする位置
		float m_respawnYaw = 0.0f;			//	リスポーン後に向く向き(ラジアン)
		int m_deathCount = 0;				//	これまでに死亡した回数
		bool m_isDead = false;				//	死亡中か(リスポーンするまでの間。操作・移動は止まり、車体は描かない)
		float m_deadTimer = 0.0f;			//	リスポーンまでの残り時間(秒)
		float m_respawnDelay = 2.0f;		//	死亡してからリスポーンするまでの時間(秒。CSVのRespawnDelayで調整)
		bool m_isFrozen = false;			//	停止中か(SetFrozen()。操作・移動・死亡・リスポーンを行わない)

		float m_speedBoostMultiplier = 1.0f;	//	スピードエリアの範囲内にいる間、移動量にかける倍率


		//	重力(定数はSystem/Constants.h。地面や坂との当たり判定はSceneが行う)
		float m_verticalSpeed = 0.0f;		//	上下方向の速度(上が正。毎フレーム重力で下向きに加速する)

		Vector3 m_move = Vector3(0.0f, 0.0f, 0.0f);//	動かす量
		Vector3 m_moveDriftDir = Vector3(0.0f, 0.0f, 0.0f);	//	ドリフト用の動かす量
		Vector3 m_moveDir = Vector3(0.0f, 0.0f, 0.0f);//	動かす量
		Vector3 m_destrot = Vector3(0.0f, 0.0f, 0.0f);	//	目標姿勢


		System::Math::BezierCurve3 m_bezierCurve3;

		//	描画モデル
		System::Model3D m_model3D;

		//	トゥーンシェーダ(OnInitで読み込み、OnDrawでモデルを描く前にセットする)
		Shader m_toonShader;

		//	ヘッドライト(LightManagerが所有するSpotLightへのポインタ。SetHeadlight()で外部から渡される)
		System::Light::SpotLight* m_pHeadlight = nullptr;
		float m_headlightForwardOffset = 5.0f;	//	車体中心からヘッドライトを前方にずらす距離
		float m_headlightHeightOffset = 2.0f;	//	車体中心からヘッドライトを上にずらす距離
		float m_headlightPitchOffset = 0.0f;	//	車体の向きに対して、ヘッドライトを車体から見て下向きに倒す角度(ラジアン)

		//	砂埃(EffectManagerが所有するGroundDustへのポインタ。SetGroundDust()で外部から渡される)
		Effects::GroundDust* m_pGroundDust = nullptr;

		//	カメラの位置(持ち主は車。CreateCameraPositionで作る)。下の値は、UpdateCameraPosが毎フレーム少しずつ目標へ近づける
		std::unique_ptr<System::CameraPosition> m_pCameraPosition;

		System::Ray m_moveRay;	//	このフレームの移動を表すレイ(一方通行の壁の判定に使う。向きはシーンが決める)
		float m_cameraBackNear = 45.0f;		//	停止中の、車からカメラまでの後ろ距離
		float m_cameraBackFar = 60.0f;		//	最高速のときの後ろ距離
		float m_cameraBaseHeight = 16.0f;	//	車からの高さ
		float m_cameraBack = 41.5f;			//	今の後ろ距離
		float m_cameraYaw = 0.0f;			//	今のカメラの向き(ラジアン)
		float m_cameraDriftYaw = 0.0f;		//	ドリフト中に向け続ける向き
		bool m_isCameraRestart = false;		//	復帰した直後は、車の後ろから始め直す
		float m_groundDustHeightOffset = 0.0f;	//	車体中心から砂埃の出る位置を上にずらす距離(地面の高さに合わせる)

		//	エンジンフレア(EffectManagerが所有するEngineFlareへのポインタ。SetEngineFlare()で外部から渡される)
		Effects::EngineFlare* m_pEngineFlare = nullptr;
		float m_engineFlareBackOffset = 11.5f;		//	車体中心からエンジンフレアを後方にずらす距離
		float m_engineFlareHeightOffset = 3.5f;		//	車体中心からエンジンフレアを上にずらす距離
		float m_engineFlareIdleIntensity = 0.25f;	//	停止中(アイドリング)のフレアの強さ
		float m_engineFlareBoostIntensity = 0.3f;	//	ブースト中に上乗せするフレアの強さ
		Color m_engineFlareNormalColor = Color(1.0f, 0.45f, 0.1f, 0.55f);	//	通常時のフレアの色
		Color m_engineFlareBoostColor = Color(0.3f, 0.6f, 1.0f, 0.55f);		//	ブースト中のフレアの色

		//	レンズ歪み球(EffectManagerが所有するLensDistortionSphereへのポインタ。SetLensDistortion()で外部から渡される)
		Effects::LensDistortionSphere* m_pLensDistortion = nullptr;
		float m_lensDistortionBackOffset = 11.5f;	//	車体中心からレンズ歪み球を後方にずらす距離
		float m_lensDistortionHeightOffset = 3.5f;	//	車体中心からレンズ歪み球を上にずらす距離
		float m_lensDistortionRadius = 16.0f;		//	レンズ歪み球の通常時の半径

		bool m_wasDrifting = false;						//	直前フレームのドリフト状態(解除した瞬間を検出するため)
		float m_lensDistortionBoostRadius = 16.0f;			//	ドリフトを解除した瞬間の半径
		float m_lensDistortionBoostTimer = 0.0f;			//	拡大が通常の大きさへ戻るまでの残り時間(秒)
		float m_lensDistortionBoostDuration = 1.5f;		//	拡大から通常の大きさへ戻るまでにかける時間
		float m_lensDistortionCurrentRadius = 6.0f;		//	今フレームの実際の半径(UpdateLensDistortionが更新し、WindSwirlの追従に使う)

		//	風の渦(EffectManagerが所有するWindSwirlへのポインタ。SetWindSwirl()で外部から渡される)
		//	LensDistortionSphereと同じ位置・半径を追従させるので、専用のオフセットは持たない
		Effects::WindSwirl* m_pWindSwirl = nullptr;

		//	爆発(EffectManagerが所有するExplosionへのポインタ。SetExplosion()で外部から渡される)。Die()で車の位置に発動する
		Effects::Explosion* m_pExplosion = nullptr;
		float m_explosionHeightOffset = 3.0f;	//	車体の足元から、爆発の中心を上にずらす距離
		float m_explosionScale = 1.0f;			//	爆発の大きさの倍率

		//	衝撃波(EffectManagerが所有するShockWaveへのポインタ。SetShockWave()で外部から渡される)。ドリフト解除のブーストで発動し、車に追従する
		Effects::ShockWave* m_pShockWave = nullptr;
		bool m_isEffectWaveEnabled = true;		//	ブーストの衝撃波(m_pShockWaveがあるとき)を出すか


	private:
		void OnInit()override;

		std::vector<TuningEntry> GetSpeedEntries();		//	Data/Player/PlayerSpeed.csv の項目
		std::vector<TuningEntry> GetRotationEntries();	//	Data/Player/PlayerRotation.csv の項目
		void ApplyCurvePoints();						//	m_curvePointsをベジェ曲線へ反映する
		std::string m_tuningMessage;					//	直近の保存・読み込みの結果(調整欄に表示)
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;

		Vector3& UpdateDirection(const float& _inputX, const float& _inputZ, const SRT& _srt);	//	ベクトルの計算
		Vector3 UpdateSpeed(const float& _inputZ, const float& _dt);							//	スピードの計算
		Vector3 UpdateRot(const Vector3& _rot, const float& _inputX);							//	車の回転の計算
		void UpdateDriftBoost(float _dt);	//	ドリフトを解除した瞬間にブーストを始め、一定時間かけて0まで下げる
		void ApplyPushBack();	//	当たり判定の結果で壁の外へ戻り、当たり方を記録する
		bool ShouldDieByWall()const;	//	壁に当たって死亡するか(ゲームルールの速さ以上で当たったら死亡)
		void SetFollowEffectsEnabled(bool _enabled);	//	車に追従するエフェクト・ヘッドライトの表示を切り替える(死亡中は消す)
		Vector3 GetBodyPoint(const SRT& _srt, const Vector3& _localOffset) const;	//	車体から見た位置(前後・上下・左右)を、車体の傾きも含めてワールド座標に直す
		SRT MakeRearEffectSRT(const SRT& _srt) const;	//	レンズ歪み球・風の渦を置く位置(車体の後方)と大きさ
		void UpdateGravity(SRT& _srt, float _dt);	//	重力を受けて落下する(地面・坂に乗せる処理はSceneが行う)
		void UpdateHeadlight(const SRT& _srt);	//	ヘッドライトの位置・向きの更新
		void UpdateEngineFlare(const SRT& _srt);	//	エンジンフレアの位置・強さ・色の更新
		void UpdateGroundDust(const SRT& _srt);	//	砂埃の出る位置の更新
		void UpdateLensDistortion(const SRT& _srt);	//	レンズ歪み球の位置・大きさの更新
		void UpdateWindSwirl(const SRT& _srt);	//	風の渦の位置・大きさの更新(レンズ歪み球に追従)
		void UpdateShockWave(const SRT& _srt);	//	衝撃波(エフェクト)の位置と向きを、車に合わせる

	public:
		//	Sceneが地面・坂との当たり判定で、縦の動きを書き換えるための窓口
		float GetVerticalSpeed()const { return m_verticalSpeed; }
		void SetVerticalSpeed(float _verticalSpeed) { m_verticalSpeed = _verticalSpeed; }
		void RefreshEffects();	//	SceneがSRTを書き換えた後に、ライトやエフェクトを新しい姿勢に合わせ直す

		//	カメラの位置を置くオブジェクトを渡す(エフェクトと同じ使い方。nullptrなら何もしない)
		//	車が使うカメラ位置を作る(作ってあれば、それを返す)。使わないシーンでは呼ばない
		System::CameraPosition& CreateCameraPosition();
		System::CameraPosition* GetCameraPosition() const { return m_pCameraPosition.get(); }	//	作っていなければnullptr
		bool HasCameraPosition() const { return m_pCameraPosition != nullptr; }	//	カメラ位置を持っているか

		//	移動を表すレイ(位置の補正はシーンが行うので、始点と終点はシーンが設定する)
		System::Ray& GetMoveRay() { return m_moveRay; }
		//	カメラの後ろ距離(停止中・最高速)。ステージの追従カメラに合わせるときに使う
		void SetCameraDistance(float _near, float _far) { m_cameraBackNear = _near; m_cameraBackFar = _far; }
		//	車の速さ・向きから、カメラの位置を決めて渡す(毎フレーム1回。当たり判定で車の位置が決まった後に呼ぶ)
		void UpdateCameraPos();

	private:
		//	持っているカメラの位置・エフェクトの調整欄の登録(GetDebugUIsから呼ぶ)
		void SetEffectDebugUI(const std::string& _name, System::Effect::Effect* _pEffect);
		void DebugDrawCameraUI();	//	カメラの位置の調整欄
		void GetDebugUIs() override;

	public:

		float GetSpeed()const;
		float GetSpeedLimit()const;
		const Vector3& GetMoveDir()const;

		void SetIsHitWall(bool _hit);
		bool GetIsHitWall()const;

		//	壁の当たり方の判定。Sceneが壁との判定のたびに、プレイヤー側を向いた壁の面の法線を渡す
		//	複数の壁に当たった場合は、一番まっすぐに近いものを採用する
		void SetBodyRadius(float _radius) { m_bodyRadius = _radius; m_bodyCollider->SetRadius(_radius); m_bodyCollider->SetDebugColor(Color(1.0f, 0.0f, 1.0f, 1.0f)); }	//	車体の当たり判定の半径(0なら判定しない)
		bool IsBodyHit()const { return m_bodyCollider->IsHit(); }					//	今フレーム、車体が壁に当たったか
		void ClearWallHitInfo();								//	当たり方の情報を消す(毎フレーム、壁の判定を始める前に呼ぶ)
		void ReportWallHit(const Vector3& _wallNormal);			//	壁の法線(水平・プレイヤー側向き)を報告する
		bool HasWallHitInfo()const { return m_hasWallHitInfo; }
		bool IsHeadOnWallHit()const { return m_hasWallHitInfo && m_isHeadOnWallHit; }	//	まっすぐ当たったか
		bool IsGlancingWallHit()const { return m_hasWallHitInfo && !m_isHeadOnWallHit; }	//	斜めに当たったか
		float GetWallHitAngleDeg()const { return m_wallHitAngleDeg; }
		float GetWallHeadOnAngleDeg()const { return m_wallHeadOnAngleDeg; }
		void SetWallHeadOnAngleDeg(float _deg) { m_wallHeadOnAngleDeg = _deg; }
		void SetWallDeathFrontOnly(bool _isFrontOnly) { m_isWallDeathFrontOnly = _isFrontOnly; }

		FrontBlockedParams& GetFrontBlockedParams() { return m_frontBlockedParams; }
		const FrontBlockedParams& GetFrontBlockedParams()const { return m_frontBlockedParams; }

		//	センサーを今の車の位置・向きに合わせ、壁と照合するためにSceneへ渡す
		void UpdateFrontSensor();
		const System::Collision::BoundingSphere& GetFrontSensor()const { return m_frontSensor; }
		//	壁との照合の結果を受け取り、塞がれている時間を進める(Sceneが、壁の押し出しの後に毎フレーム1回呼ぶ)
		void UpdateFrontBlocked(bool _isSensorInsideWall, float _dt);
		float GetFrontBlockedTimer()const { return m_frontBlockedTimer; }
		bool IsWallDeathFrontOnly()const { return m_isWallDeathFrontOnly; }

		//	リスポーン。最後に触れたチェックポイントの位置・向きを、Sceneが登録する
		void SetRespawnPoint(const Vector3& _pos, float _yawRadians);
		void Die();								//	死亡する。その場で止まり、m_respawnDelay秒後に自動でRespawn()する
		void Respawn();							//	登録されたリスポーン地点へ戻し、動きを止める(死亡状態も解除する)
		bool IsDead()const { return m_isDead; }
		float GetRespawnDelay()const { return m_respawnDelay; }
		void SetRespawnDelay(float _seconds) { m_respawnDelay = _seconds; }
		int GetDeathCount()const { return m_deathCount; }
		void SetDeathHitSpeed(float _speed) { m_deathHitSpeed = _speed; }
		float GetDeathHitSpeed()const { return m_deathHitSpeed; }
		void SetDriftEndStopDuration(float _seconds) { m_driftEndStopDuration = (_seconds > 0.0f) ? _seconds : 0.0f; }
		float GetDriftEndStopDuration()const { return m_driftEndStopDuration; }

		//	その場で停止させる。解除するまで、操作・移動・死亡・リスポーンをすべて行わない(リザルト表示中など)
		void SetFrozen(bool _isFrozen);
		bool IsFrozen()const { return m_isFrozen; }

		//	進行方向の壁が近いときの移動量の倍率(0〜1)。壁との距離の計算はSceneが行う
		void SetWallAheadRate(float _rate) { m_wallAheadRate = _rate; }

		void SetSpeedBoostMultiplier(float _multiplier);
		float GetSpeedBoostMultiplier()const;

		bool GetIsDrifting()const;

		//	自動操縦。_enabledがfalseのときは、これまでどおりキーボードで動く
		//	_inputX: 左右(-1〜1) / _inputZ: +1でアクセル、0で離す / _brake: ブレーキ(0〜1) / _drift: ドリフト
		//	_targetMoveSpeed: 0以上なら、その移動の速さ(GetMoveSpeed()の値)へ合わせる(_inputZ・_brakeより優先)。負なら使わない
		void SetAutoInput(bool _enabled, float _inputX, float _inputZ, float _brake, bool _drift, float _targetMoveSpeed = -1.0f);
		bool IsAutoInput()const { return m_autoInputEnabled; }
		//	自動操縦中だけ使う、ドリフトの回転の倍率。0以下なら、手で操作するときと同じ値(CSVのDriftRotateScale)
		void SetAutoDriftRotateScale(float _scale) { m_autoDriftRotateScale = _scale; }
		float GetDriftRotateScale()const { return (m_autoInputEnabled && m_autoDriftRotateScale > 0.0f) ? m_autoDriftRotateScale : m_driftRotateScale; }
		//	ドリフト中に左右の入力が最大のとき、1フレームで車体が回る角度(ラジアン)。自動操縦が、回す量を決めるのに使う
		float GetDriftTurnPerFrame()const { return m_valueRotateModel * GetDriftRotateScale() * m_rateRotateModel; }

		//	今フレームの実際の移動の速さ(m_speedをベジェ曲線で補正した値。ワールド単位/秒)
		float GetMoveSpeed()const;

		//	速度・ドリフト・ブーストの状態を止まった状態に戻し、向き(ラジアン)を合わせる
		void ResetMotion(float _yawRadians);
		Vector3 GetModelCenter();

		std::string GetTypeName() const override;

		bool CastsShadow() const override { return true; }

		//	Object Detailsの調整欄(速度・回転)と、Data/Player/のCSVの保存・読み込み
		bool HasTuning() const override { return true; }
		void DebugDrawTuningUI() override;
		bool LoadTuning() override;
		bool SaveTuning() override;

		bool IsDeletable() const override { return false; }

		//	ヘッドライトとして追従させるSpotLightを設定する(生成・所有はScene側のLightManager)
		void SetHeadlight(System::Light::SpotLight* _pHeadlight);

		//	エンジンフレアとして追従させるEngineFlareを設定する(生成・所有はScene側のEffectManager)
		void SetEngineFlare(Effects::EngineFlare* _pEngineFlare);

		//	砂埃として追従させるGroundDustを設定する(生成・所有はScene側のEffectManager)
		void SetGroundDust(Effects::GroundDust* _pGroundDust);

		//	レンズ歪み球として追従させるLensDistortionSphereを設定する(生成・所有はScene側のEffectManager)
		void SetLensDistortion(Effects::LensDistortionSphere* _pLensDistortion);

		//	風の渦として追従させるWindSwirlを設定する(生成・所有はScene側のEffectManager)
		void SetWindSwirl(Effects::WindSwirl* _pWindSwirl);

		//	爆発として使うExplosionを設定する(生成・所有はScene側のEffectManager)。Die()のときに、車の位置で発動する
		void SetExplosion(Effects::Explosion* _pExplosion);

		//	衝撃波として使うShockWaveを設定する(生成・所有はScene側のEffectManager)
		void SetShockWave(Effects::ShockWave* _pShockWave) { m_pShockWave = _pShockWave; }

		//	ドリフト解除のブーストで衝撃波を出すか
		void SetEffectWaveEnabled(bool _isEnabled) { m_isEffectWaveEnabled = _isEnabled; }
		//	衝撃波を、今の車の位置に出す(ブーストがかかったときに呼ぶ。確認用にも使える)
		void PlayBoostWave();



	};


}
