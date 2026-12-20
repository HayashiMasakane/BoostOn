#include "GameObject/Player.h"
#include<iostream>
#include<algorithm>
#include<cmath>
#include"System/FPS.h"
#include"System/InputManager.h"
#include"System/Constants.h"
#include"System/CameraTuning.h"
#include"System/LoadFile.h"
#include"System/StringConverter.h"
#include"System/imgui/imgui.h"
#include<vector>
#include<filesystem>

namespace GameObjects
{
	void Player::OnInit()
	{
		//	車体の当たり判定(壁に当たったら押し戻される)。半径はSceneが渡す
		m_bodyCollider = AddCollider(System::Collision::ColliderShape::Sphere, true);
		m_model3D.SetId("car000.x");
		m_model3D.SetDirectoryFile("Asset/model/car000.x", "Asset/model/");
		m_model3D.Init("car000.x", "Asset/model/car000.x", "Asset/model/",true);
		//	ステータスの初期化
		m_acceleration = 100.0f;
		m_deceleration = 100.0f;
		m_maxSpeed = 1000.0f;

		m_valueRotateModel = 0.1f;
		m_rateRotateModel = 0.1f;

		//	トゥーンシェーダを読み込む
		m_toonShader.Create("shader/toonVS.hlsl", "shader/toonPS.hlsl");

		//	CSVがあれば、上の値や初期値を上書きする(速度・回転)
		LoadTuning();

		//	ベジェ曲線でのスピードを初期化
		ApplyCurvePoints();

	}

	namespace
	{
		const char* const kSpeedCsvPath = "Data/Player/PlayerSpeed.csv";
		const char* const kRotationCsvPath = "Data/Player/PlayerRotation.csv";
	}

	void Player::ApplyCurvePoints()
	{
		std::array<Vector3, 4> arrayPos; 
		for (size_t i = 0; i < arrayPos.size(); i++)
		{
			arrayPos[i] = Vector3(0.0f, m_curvePoints[i], 0.0f);
		}
		m_bezierCurve3.SetPoints(arrayPos);
	}

	//	速度のCSV項目。最後の2つの値は、調整欄で動かせる範囲
	std::vector<Player::TuningEntry> Player::GetSpeedEntries()
	{
		return {
			{ "Acceleration", &m_acceleration, 10.0f, 5000.0f },
			{ "Deceleration", &m_deceleration, 10.0f, 5000.0f },
			{ "MaxSpeed", &m_maxSpeed, 100.0f, 3000.0f },
			{ "CurveP0", &m_curvePoints[0], 0.0f, 600.0f },
			{ "CurveP1", &m_curvePoints[1], 0.0f, 600.0f },
			{ "CurveP2", &m_curvePoints[2], 0.0f, 600.0f },
			{ "CurveP3", &m_curvePoints[3], 0.0f, 600.0f },
			{ "WallSlideRate", &m_wallSlideRate, 0.0f, 1.0f },
			{ "WallDecelScale", &m_wallDecelScale, 0.0f, 10.0f },
			{ "RespawnDelay", &m_respawnDelay, 0.0f, 10.0f },
			{ "BoostPower", &m_driftBoostPower, 0.0f, 1000.0f },
			{ "BoostDuration", &m_driftBoostDuration, 0.1f, 10.0f },
		};
	}

	//	回転のCSV項目
	std::vector<Player::TuningEntry> Player::GetRotationEntries()
	{
		return {
			{ "RotateValue", &m_valueRotateModel, 0.01f, 0.5f },
			{ "RotateRate", &m_rateRotateModel, 0.01f, 1.0f },
			{ "DriftRotateScale", &m_driftRotateScale, 0.1f, 5.0f },
			{ "MaxRoll", &m_maxRoll, 0.0f, 1.0f },
			{ "RollSmooth", &m_rollSmooth, 0.01f, 1.0f },
		};
	}

	namespace
	{
		//	CSV(Name,Value)から、名前が一致した項目だけ上書きする。ファイルを読めたらtrue
		bool LoadEntries(const std::string& _path, const std::vector<Player::TuningEntry>& _entries)
		{
			System::FileLoad::CSVReader csv;
			if (!csv.Load(_path))
			{
				return false;
			}

			std::vector<std::string> names = csv.GetColumn(0);
			std::vector<std::string> values = csv.GetColumn(1);

			//	1行目はヘッダなので飛ばす。CSVに無い項目は、今の値のまま
			for (const Player::TuningEntry& entry : _entries)
			{
				for (size_t row = 1; row < names.size() && row < values.size(); row++)
				{
					if (names[row] == entry.name)
					{
						*entry.pValue = System::Convert::String::ToFloat(values[row]);
						break;
					}
				}
			}
			return true;
		}

		bool SaveEntries(const std::string& _path, const std::vector<Player::TuningEntry>& _entries)
		{
			//	保存先のフォルダが無ければ作る
			std::filesystem::path parent = std::filesystem::path(_path).parent_path();
			if (!parent.empty())
			{
				std::error_code ec;
				std::filesystem::create_directories(parent, ec);
			}

			System::FileLoad::CSVReader csv;
			csv.AddRow({ "Name", "Value" });
			for (const Player::TuningEntry& entry : _entries)
			{
				csv.AddRow({ entry.name, std::to_string(*entry.pValue) });
			}
			return csv.Save(_path);
		}

		//	スライダーの横に数値の入力欄を並べる(どちらで変えても範囲内に収める)
		bool DebugSliderWithInput(const Player::TuningEntry& _entry)
		{
			ImGui::PushID(_entry.name);

			ImGui::SetNextItemWidth(180.0f);
			bool changed = ImGui::SliderFloat("##slider", _entry.pValue, _entry.min, _entry.max);

			ImGui::SameLine();
			ImGui::SetNextItemWidth(80.0f);
			changed |= ImGui::InputFloat("##input", _entry.pValue, 0.0f, 0.0f, "%.3f");

			ImGui::SameLine();
			ImGui::TextUnformatted(_entry.name);

			ImGui::PopID();

			if (changed)
			{
				*_entry.pValue = (std::min)((std::max)(*_entry.pValue, _entry.min), _entry.max);
			}
			return changed;
		}
	}

	/// <summary>
	/// Data/Player/のCSVから、速度と回転の値を読み込む。
	/// ファイルが無い、または一部の項目が無い場合、その値は今のまま(コードの初期値)で動く。
	/// </summary>
	bool Player::LoadTuning()
	{
		bool loadedSpeed = LoadEntries(kSpeedCsvPath, GetSpeedEntries());
		bool loadedRotation = LoadEntries(kRotationCsvPath, GetRotationEntries());

		//	ベジェの制御点が変わっている可能性があるので、曲線へ反映する
		ApplyCurvePoints();

		return loadedSpeed || loadedRotation;
	}

	bool Player::SaveTuning()
	{
		bool savedSpeed = SaveEntries(kSpeedCsvPath, GetSpeedEntries());
		bool savedRotation = SaveEntries(kRotationCsvPath, GetRotationEntries());
		return savedSpeed && savedRotation;
	}

	/// <summary>
	/// プレビューモードのObject Detailsに出す、速度・回転の調整欄。
	/// 値はメンバ変数そのものを書き換えるので、変えた瞬間に動きへ反映される(ベジェの制御点だけ曲線へ入れ直す)。
	/// </summary>
	void Player::DebugDrawTuningUI()
	{
		bool curveChanged = false;

		ImGui::Separator();
		ImGui::Text("Speed");
		for (const TuningEntry& entry : GetSpeedEntries())
		{
			bool changed = DebugSliderWithInput(entry);

			//	CurveP0〜P3のどれかが変わったら、曲線へ入れ直す
			if (changed && std::string(entry.name).rfind("CurveP", 0) == 0)
			{
				curveChanged = true;
			}
		}

		ImGui::Separator();
		ImGui::Text("Rotation");
		for (const TuningEntry& entry : GetRotationEntries())
		{
			DebugSliderWithInput(entry);
		}

		if (curveChanged)
		{
			ApplyCurvePoints();
		}

		//	壁の当たり方の確認表示
		ImGui::Separator();
		ImGui::Text("Wall Hit");
		if (m_hasWallHitInfo)
		{
			ImGui::Text("%s  (angle %.1f / limit %.1f deg)",
				m_isHeadOnWallHit ? "HEAD-ON" : "GLANCING", m_wallHitAngleDeg, m_wallHeadOnAngleDeg);
		}
		else
		{
			ImGui::Text("no wall hit (limit %.1f deg)", m_wallHeadOnAngleDeg);
		}

		ImGui::Separator();
		ImGui::Text("Save / Load (Data/Player/)");

		if (ImGui::Button("Save"))
		{
			m_tuningMessage = SaveTuning() ? "Saved" : "Save failed";
		}
		ImGui::SameLine();
		if (ImGui::Button("Load"))
		{
			m_tuningMessage = LoadTuning() ? "Loaded" : "Load failed (file not found)";
		}

		if (!m_tuningMessage.empty())
		{
			ImGui::Text("%s", m_tuningMessage.c_str());
		}
	}

	void Player::OnUninit()
	{

	}

	void Player::OnUpdate(const std::uint64_t& _deltaTime)
	{
		//	変数の初期化
		float dt = System::FPS::GetDeltaSeconds();
		auto& inputKey = System::Input::InputManager::GetInstance().GetKeyBoradInput();

		//	リスポーン地点が未登録なら、最初の位置・向きを登録する(チェックポイントに触れる前に死んだときの戻り先)
		if (!m_hasRespawnPoint)
		{
			SetRespawnPoint(GetSRT().pos, GetSRT().rot.y);
		}

		//	フレームの最初に調べた当たり判定の分だけ、壁の外へ戻る
		ApplyPushBack();

		//	停止中(リザルト表示中など)は、操作・移動・死亡・リスポーンをすべて止める
		if (m_isFrozen)
		{
			RefreshEffects();
			return;
		}

		//	死亡中は、操作も移動も止めて、時間が経ったらリスポーン地点へ戻る
		if (m_isDead)
		{
			m_deadTimer -= dt;
			if (m_deadTimer <= 0.0f)
			{
				Respawn();
			}
			else
			{
				RefreshEffects();	//	止まった状態に合わせて、エンジンフレアなどを更新する
				return;
			}
		}

		//	前フレームの壁の判定(Sceneが更新)で、まっすぐ速く当たっていたら死亡する(リスポーンは、一定時間後)
		if (ShouldDieByWall())
		{
			Die();
			return;
		}

		SRT srt = GetSRT();


		Vector3 moveDir = Vector3(0.0f, 0.0f, 0.0f);	//	どの方向に行くかを入れる変数
		Vector3 bezierSpeed = Vector3(0.0f, 0.0f, 0.0f);//	速度を入れる
		Vector3 move = Vector3(0.0f, 0.0f, 0.0f);		//	最終的な移動量を入れる変数

		//	入力情報を変数として持つ
		float inputX = 0.0f;
		float inputZ = 0.0f;
		float inputY = 0.0f;
		float inputDrift = 0.0f;


		//	入力の更新
		if (inputKey.GetKeyPress(VK_W) || inputKey.GetKeyPress(VK_UP))
		{
			inputZ += 1.0f;
		}
		if (inputKey.GetKeyPress(VK_A) || inputKey.GetKeyPress(VK_LEFT))
		{
			inputX -= 1.0f;
		}
		if (inputKey.GetKeyPress(VK_D) || inputKey.GetKeyPress(VK_RIGHT))
		{
			inputX += 1.0f;
		}
		if (inputKey.GetKeyPress(VK_SPACE))
		{
			inputDrift = 1.0f;
		}


		//	自動操縦中は、キーボードのかわりに渡された入力を使う
		if (m_autoInputEnabled)
		{
			inputX = m_autoInputX;
			inputZ = m_autoInputZ;
			inputDrift = m_autoInputDrift ? 1.0f : 0.0f;
		}

		//	次に向かう方向の計算をする(m_isDriftingを今フレームの値に更新する)
		moveDir = UpdateDirection(inputX, inputZ, srt);

		//	ドリフト解除ブーストの計算。m_speedへ直接反映するので、スピードの計算より前に呼ぶ
		UpdateDriftBoost(dt);

		//	スピードの計算
		bezierSpeed = UpdateSpeed(inputZ, dt);

		//	次向かう座標を計算（スピードエリアの範囲内にいる間は倍率がかかる）
		//	ドリフト解除直後は少しの間だけ位置を動かさない(速度とブーストはそのまま保つ)
		if (m_driftEndStopTimer > 0.0f)
		{
			m_driftEndStopTimer = (std::max)(0.0f, m_driftEndStopTimer - dt);
		}
		else
		{
			move.x += moveDir.x * bezierSpeed.y * m_speedBoostMultiplier * m_wallAheadRate * dt;
			move.z += moveDir.z * bezierSpeed.y * m_speedBoostMultiplier * m_wallAheadRate * dt;
		}


		//	SRTを計算し、入れる
		srt.rot = UpdateRot(srt.rot, inputX);
		srt.pos += move;
		UpdateGravity(srt, dt);
		SetSRT(srt);

		//	ヘッドライトを車体に追従させる
		UpdateHeadlight(srt);

		//	エンジンフレアを車体に追従させる
		UpdateEngineFlare(srt);

		//	砂埃を車の足元に追従させる
		UpdateGroundDust(srt);

		//	レンズ歪み球を車体に追従させる
		UpdateLensDistortion(srt);

		//	風の渦をレンズ歪み球に追従させる
		UpdateWindSwirl(srt);

		//	衝撃波を、車に追従させる
		UpdateShockWave(srt);

		//	ボタン型の当たり判定(移動した後の位置に合わせる)
		const bool isButtonPressed = m_button.Update(srt.pos, srt.rot.y, GetPushBack(), m_bodyRadius, m_deathHitSpeed, dt);
		if (isButtonPressed && !m_wasButtonPressed)
		{
			std::cout << "Button: 押されました (速さ " << GetMoveSpeed() << ")" << std::endl;
		}
		//	死亡の判定は、次のOnUpdateで行う
		m_wasButtonPressed = isButtonPressed;

	}




	void Player::OnDraw()
	{
		//	死亡中は車体を描かない(今後ここに爆発のエフェクトを出す)
		if (m_isDead)
		{
			return;
		}

		//	トゥーンシェーダでモデルを描画
		m_toonShader.SetGPU();
		m_model3D.Draw(GetSRT().GetMatrix());
	}


	/// <summary>
	/// 次向かうベクトルの計算をする
	/// 結果をメンバ変数のm_destrotに格納
	/// </summary>
	/// <param name="_inputX">左右の入力結果</param>
	/// <param name="_inputZ">前後の入力結果</param>
	/// <param name="_srt">自身のSRT</param>
	Vector3& Player::UpdateDirection(const float& _inputX, const float& _inputZ, const SRT& _srt)
	{
		float yaw = _srt.rot.y;

		bool driftKey = m_autoInputEnabled ? m_autoInputDrift : System::Input::InputManager::GetInstance().GetKeyBoradInput().GetKeyPress(VK_SHIFT);

		// ★ ドリフト開始
		if (driftKey)
		{
			m_isDrifting = true;
			m_moveDriftDir = m_moveDir;   // ← 直前の進行方向を固定
		}



		// ★ ドリフト終了
		if (!driftKey)
		{
			m_isDrifting = false;
			// 車体の向きに進行方向を合わせる
			m_moveDir.x = std::sinf(yaw);
			m_moveDir.z = std::cosf(yaw);
		}

		// ★ ドリフト中の挙動
		if (driftKey)
		{
			// 進行方向は固定（横滑り）
			m_moveDir = m_moveDriftDir;

			// 車体だけ回転（通常の曲がり方は無効）
			if (_inputX != 0.0f)
			{
				m_destrot.y = yaw + _inputX * m_valueRotateModel * GetDriftRotateScale(); // ← ドリフト中は回転強め
			}

			return m_moveDir;
		}

		float forwardX = std::sinf(yaw);
		float forwardZ = std::cosf(yaw);

		m_moveDir.x = forwardX;
		m_moveDir.z = forwardZ;

		//	前進入力があるときは、目標の向きを今の向きにする(左右キーを離した後の回り残りを止める)
		if (_inputZ != 0.0f)
		{
			m_destrot.y = yaw;
		}

		// 左右キーで回転
		if (_inputX != 0.0f)
		{
			m_destrot.y = yaw + _inputX * m_valueRotateModel;
		}

		return m_moveDir;
	}

	/// <summary>
	/// スピードの計算をする
	/// </summary>
	/// <param name="_moveDer">前方入力</param>
	/// <param name="_dt">デルタタイム</param>
	/// <returns>3次ベジェ曲線</returns>
	Vector3 Player::UpdateSpeed(const float& _inputZ, const float& _dt)
	{
		Vector3 bezier;

		if (m_isHitWall)
		{
			const float wallSlideMaxSpeed = m_maxSpeed * m_wallSlideRate;		//	壁に当たっている間の上限速度

			if (_inputZ != 0.0f)
			{
				if (m_speed < wallSlideMaxSpeed)
				{
					//	壁ずりの上限まで、通常通り加速する
					m_speed += m_acceleration * _dt;

					if (m_speed > wallSlideMaxSpeed)
					{
						m_speed = wallSlideMaxSpeed;
					}
				}
				else
				{
					//	上限を超えている（勢いよく当たった直後など）なら、
					//	急停止させずなめらかに上限まで落とす
					const float wallDeceleration = m_deceleration * m_wallDecelScale;
					m_speed -= wallDeceleration * _dt;

					if (m_speed < wallSlideMaxSpeed)
					{
						m_speed = wallSlideMaxSpeed;
					}
				}
			}
			else
			{
				//	入力していないなら、壁に当たっていても通常通り減速して止まる
				//	（常に動き続けてしまわないようにするため）
				m_speed -= m_deceleration * _dt;

				if (m_speed < 0.0f)
				{
					m_speed = 0.0f;
				}
			}
		}
		else if (m_autoInputEnabled && m_autoTargetSpeed >= 0.0f)
		{
			//	自動操縦の目標速度: 実際の移動の速さ(ベジェ曲線の出力)がその値になるm_speedを求め、そこへ近づける
			//	(速度が上限に張り付いていても、遅くしたいときは確実に落とせる)
			float lo = 0.0f;
			float hi = 1.0f;
			for (int i = 0; i < 20; ++i)
			{
				const float mid = (lo + hi) * 0.5f;
				if (m_bezierCurve3.Evaluate(mid).y < m_autoTargetSpeed)
				{
					lo = mid;
				}
				else
				{
					hi = mid;
				}
			}
			const float targetM = hi * m_maxSpeed;

			if (m_speed < targetM)
			{
				m_speed = (std::min)(targetM, m_speed + m_acceleration * _dt);
			}
			else if (m_driftBoostTimer <= 0.0f)	//	ドリフト解除ブーストの間は、ブーストの勢いを残す
			{
				m_speed = (std::max)(targetM, m_speed - m_deceleration * 3.0f * _dt);
			}
		}
		else if (_inputZ != 0.0f)
		{
			m_speed += m_acceleration * _dt;

			if (m_speed > m_maxSpeed)
			{
				m_speed = m_maxSpeed;
			}
		}
		else
		{
			m_speed -= m_deceleration * _dt;

			if (m_speed < 0.0f)
			{
				m_speed = 0.0f;
			}
		}

		//	自動操縦のブレーキ(通常の減速より強く、速度を落とす)
		if (m_autoInputEnabled && m_autoBrake > 0.0f)
		{
			m_speed -= m_deceleration * 3.0f * m_autoBrake * _dt;
			if (m_speed < 0.0f)
			{
				m_speed = 0.0f;
			}
		}

		// ベジェ曲線で速度補正
		bezier = m_bezierCurve3.Evaluate(m_speed / m_maxSpeed);

		return bezier;

	}


	/// <summary>
	///	回転量を計算
	/// m_rateRotateModelを使って滑らかな回転を作っている
	/// </summary>
	/// <param name="_rot">モデルの回転（SRT.rotを使用）</param>
	/// <returns>回転量の計算結果</returns>
	Vector3 Player::UpdateRot(const Vector3& _rot, const float& _inputX)
	{
		Vector3 rot = _rot;

		float diff = m_destrot.y - rot.y;

		if (diff > PI)  diff -= PI * 2.0f;
		if (diff < -PI) diff += PI * 2.0f;

		rot.y += diff * m_rateRotateModel;

		// -------------------------
		// ★ 速度依存の傾き（ロール）処理
		// -------------------------

		// 最大傾き角（ラジアン）
		float baseMaxRoll = m_maxRoll; // 0.35で約20度

		// 速度割合（0.0 ～ 1.0）
		float speedRate = m_speed / m_maxSpeed;

		// 速度が速いほど傾きが強くなる
		float maxRoll = baseMaxRoll * speedRate;

		// 目標ロール角（右に曲がると右に倒れる）
		float targetRoll = -_inputX * maxRoll;

		// スムーズに補間
		rot.z += (targetRoll - rot.z) * m_rollSmooth;


		// 角度正規化
		if (rot.y > PI)  rot.y -= PI * 2.0f;
		if (rot.y < -PI) rot.y += PI * 2.0f;

		return rot;
	}

	/// <summary>
	/// ドリフトを解除した瞬間にブーストを始める
	/// 解除の瞬間にm_driftBoostPower分をm_speedへ直接足し、その後は足した分(m_driftBoostAmountで管理)を
	/// 一定時間かけて0になるよう少しずつm_speedから差し引いていく(通常の加減速はUpdateSpeed側でそのまま働き続ける)
	/// </summary>
	/// <param name="_dt">デルタタイム(秒)</param>
	void Player::UpdateDriftBoost(float _dt)
	{
		//	ドリフトしていた状態から、していない状態に変わった瞬間だけブーストを始める
		if (m_wasDriftingForSpeedBoost && !m_isDrifting)
		{
			m_speed += m_driftBoostPower;
			m_driftBoostAmount = m_driftBoostPower;
			m_driftBoostTimer = m_driftBoostDuration;

			//	ブーストがかかった瞬間、波紋を広げる
			PlayBoostWave();

			//	ドリフトを終えた直後、少しだけ移動を止める
			m_driftEndStopTimer = m_driftEndStopDuration;
		}

		m_wasDriftingForSpeedBoost = m_isDrifting;

		if (m_driftBoostTimer <= 0.0f)
		{
			return;
		}

		m_driftBoostTimer = (std::max)(0.0f, m_driftBoostTimer - _dt);

		//	残り時間の割合から、今フレームまでにm_speedへ残っているべきブースト量を求め、
		//	減った分だけm_speedから差し引く(既に減速などでm_speedが下がっていても、その分をさらに引く形になる)
		float newAmount = m_driftBoostPower * (m_driftBoostTimer / m_driftBoostDuration);
		float decayed = m_driftBoostAmount - newAmount;

		m_speed -= decayed;
		if (m_speed < 0.0f)
		{
			m_speed = 0.0f;
		}

		m_driftBoostAmount = newAmount;
	}

	/// <summary>
	/// ヘッドライトの位置・向きを車体に合わせて更新する
	/// m_pHeadlightが未設定(nullptr)の場合は何もしない
	/// </summary>
	/// <param name="_srt">更新後の自身のSRT</param>
	void Player::UpdateHeadlight(const SRT& _srt)
	{
		if (m_pHeadlight == nullptr)
		{
			return;
		}

		SRT headlightSRT;
		headlightSRT.pos = GetBodyPoint(_srt, Vector3(0.0f, m_headlightHeightOffset, m_headlightForwardOffset));

		//	光の向きはyawなどの角度を足し引きせず、車体の前方ベクトルと上ベクトルから作る
		Matrix4x4 bodyRotation = Matrix4x4::CreateFromYawPitchRoll(_srt.rot.y, _srt.rot.x, _srt.rot.z);
		Vector3 forward = Vector3::TransformNormal(Vector3(0.0f, 0.0f, 1.0f), bodyRotation);
		Vector3 up = Vector3::TransformNormal(Vector3(0.0f, 1.0f, 0.0f), bodyRotation);
		Vector3 lightDir = forward * std::cosf(m_headlightPitchOffset) - up * std::sinf(m_headlightPitchOffset);
		lightDir.Normalize();

		//	SpotLightは向きをrotから読むので、ベクトルを最後に1回だけ角度へ直して渡す(rollは向きに影響しないので0)
		headlightSRT.rot.y = std::atan2f(lightDir.x, lightDir.z);
		headlightSRT.rot.x = -std::asinf(std::clamp(lightDir.y, -1.0f, 1.0f));
		headlightSRT.rot.z = 0.0f;

		m_pHeadlight->SetSRT(headlightSRT);
	}

	/// <summary>
	/// ヘッドライトとして追従させるSpotLightを設定する
	/// </summary>
	/// <param name="_pHeadlight">Scene側のLightManagerが生成・所有するSpotLight</param>
	void Player::SetHeadlight(System::Light::SpotLight* _pHeadlight)
	{
		m_pHeadlight = _pHeadlight;
	}

	/// <summary>
	/// エンジンフレアの位置・強さ・色を車体に合わせて更新する
	/// 位置は車体の後方、強さは速度の割合、色はスピードエリアのブースト中かどうかで決まる
	/// ドリフト中と、止まっている(速度が0)ときは消える
	/// m_pEngineFlareが未設定(nullptr)の場合は何もしない
	/// </summary>
	/// <param name="_srt">更新後の自身のSRT</param>
	void Player::UpdateEngineFlare(const SRT& _srt)
	{
		if (m_pEngineFlare == nullptr)
		{
			return;
		}

		//	車体の傾き(坂・空中での前後の傾き)も含めて、車体の後方に置く
		SRT flareSRT;
		flareSRT.pos = GetBodyPoint(_srt, Vector3(0.0f, m_engineFlareHeightOffset, -m_engineFlareBackOffset));
		flareSRT.rot = _srt.rot;

		m_pEngineFlare->SetSRT(flareSRT);

		float speedRate = 0.0f;
		if (m_maxSpeed > 0.0f)
		{
			speedRate = std::clamp(std::fabsf(m_speed) / m_maxSpeed, 0.0f, 1.0f);
		}

		float intensity = m_engineFlareIdleIntensity + (1.0f - m_engineFlareIdleIntensity) * speedRate;

		bool isBoosting = m_speedBoostMultiplier > 1.0f;
		if (isBoosting)
		{
			intensity += m_engineFlareBoostIntensity;
		}

		m_pEngineFlare->SetIntensity(intensity);
	//	m_pEngineFlare->SetColor(isBoosting ? m_engineFlareBoostColor : m_engineFlareNormalColor);

		//	ドリフト中と、止まっている(速度が0)ときはエンジンフレアを消す。無効な間はEffectManagerが更新も描画もしない
		bool isStopped = std::fabsf(m_speed) < 0.01f;
		m_pEngineFlare->SetEnable(!m_isDrifting && !isStopped);
	}

	/// <summary>
	/// エンジンフレアとして追従させるEngineFlareを設定する
	/// </summary>
	/// <param name="_pEngineFlare">Scene側のEffectManagerが生成・所有するEngineFlare</param>
	void Player::SetEngineFlare(Effects::EngineFlare* _pEngineFlare)
	{
		m_pEngineFlare = _pEngineFlare;
	}

	/// <summary>
	/// 砂埃の出る位置を、車の足元の地面に合わせて更新する
	/// m_pGroundDustが未設定(nullptr)の場合は何もしない
	/// </summary>
	/// <param name="_srt">更新後の自身のSRT</param>
	void Player::UpdateGroundDust(const SRT& _srt)
	{
		if (m_pGroundDust == nullptr)
		{
			return;
		}

		SRT dustSRT;
		dustSRT.pos = _srt.pos;
		dustSRT.pos.y += m_groundDustHeightOffset;
		dustSRT.rot = _srt.rot;

		m_pGroundDust->SetSRT(dustSRT);
	}

	/// <summary>
	/// 砂埃として追従させるGroundDustを設定する
	/// </summary>
	/// <param name="_pGroundDust">Scene側のEffectManagerが生成・所有するGroundDust</param>
	void Player::SetGroundDust(Effects::GroundDust* _pGroundDust)
	{
		m_pGroundDust = _pGroundDust;
	}

	/// <summary>
	/// レンズ歪み球の位置・大きさを車体に合わせて更新する
	/// 今は常時有効。位置はエンジンフレアと同じく車体の後方
	/// ドリフトを解除した瞬間に半径が大きくなり、そこから通常の大きさへなめらかに戻る
	/// ドリフト検出・半径計算は無条件で行い、各エフェクトへの反映だけをそれぞれ個別にnullチェックする
	/// (LensDistortionSphereが未設定でも、WindSwirl側のTriggerが止まらないようにするため)
	/// </summary>
	/// <param name="_srt">更新後の自身のSRT</param>
	void Player::UpdateLensDistortion(const SRT& _srt)
	{
		//	ドリフトしていた状態から、していない状態に変わった瞬間だけ拡大を開始する
		if (m_wasDrifting && !m_isDrifting)
		{
			m_lensDistortionBoostTimer = m_lensDistortionBoostDuration;

			//	同じ瞬間に、風の渦も出し始める
			if (m_pWindSwirl != nullptr)
			{
				m_pWindSwirl->Trigger();
			}
		}

		m_wasDrifting = m_isDrifting;

		float radius = m_lensDistortionRadius;
		if (m_lensDistortionBoostTimer > 0.0f)
		{
			float dt = System::FPS::GetDeltaSeconds();
			m_lensDistortionBoostTimer = (std::max)(0.0f, m_lensDistortionBoostTimer - dt);

			//	残り時間の割合(1で拡大直後、0で通常)だけ、通常の半径との間を補間する
			float rate = m_lensDistortionBoostTimer / m_lensDistortionBoostDuration;
			radius = m_lensDistortionRadius + (m_lensDistortionBoostRadius - m_lensDistortionRadius) * rate;
		}

		//	WindSwirlが同じ半径を使えるよう覚えておく
		m_lensDistortionCurrentRadius = radius;

		SRT lensSRT = MakeRearEffectSRT(_srt);

		if (m_pLensDistortion != nullptr)
		{
			m_pLensDistortion->SetSRT(lensSRT);
		}
	}

	/// <summary>
	/// 風の渦(WindSwirl)の位置・半径を更新する
	/// レンズ歪み球(UpdateLensDistortion)と全く同じ位置・半径を使い、球の表面に沿って見えるようにする
	/// m_pWindSwirlが未設定(nullptr)の場合は何もしない
	/// </summary>
	/// <param name="_srt">更新後の自身のSRT</param>
	void Player::UpdateWindSwirl(const SRT& _srt)
	{
		if (m_pWindSwirl == nullptr)
		{
			return;
		}

		m_pWindSwirl->SetSRT(MakeRearEffectSRT(_srt));
	}

	/// <summary>
	/// 車体から見た位置(x=右 / y=上 / z=前)を、車体の向きと傾き(坂・空中での前後の傾きや、曲がるときの左右の傾き)も含めてワールド座標に直す
	/// </summary>
	/// <param name="_srt">自身のSRT</param>
	/// <param name="_localOffset">車体の中心からのずれ(車体から見た向き)</param>
	/// <returns>ワールド座標</returns>
	Vector3 Player::GetBodyPoint(const SRT& _srt, const Vector3& _localOffset) const
	{
		Matrix4x4 rotation = Matrix4x4::CreateFromYawPitchRoll(_srt.rot.y, _srt.rot.x, _srt.rot.z);
		return _srt.pos + Vector3::Transform(_localOffset, rotation);
	}

	/// <summary>
	/// レンズ歪み球・風の渦を置くSRTを作る(位置は車体の後方、大きさは今の半径)
	/// </summary>
	/// <param name="_srt">自身のSRT</param>
	SRT Player::MakeRearEffectSRT(const SRT& _srt) const
	{
		SRT rearSRT;
		rearSRT.pos = GetBodyPoint(_srt, Vector3(0.0f, m_lensDistortionHeightOffset, -m_lensDistortionBackOffset));
		rearSRT.scale = Vector3(m_lensDistortionCurrentRadius, m_lensDistortionCurrentRadius, m_lensDistortionCurrentRadius);
		return rearSRT;
	}

	/// <summary>
	/// レンズ歪み球として追従させるLensDistortionSphereを設定する
	/// </summary>
	/// <param name="_pLensDistortion">Scene側のEffectManagerが生成・所有するLensDistortionSphere</param>
	void Player::SetLensDistortion(Effects::LensDistortionSphere* _pLensDistortion)
	{
	//	m_pLensDistortion = _pLensDistortion;
	}

	/// <summary>
	/// 風の渦として追従させるWindSwirlを設定する
	/// </summary>
	/// <param name="_pWindSwirl">Scene側のEffectManagerが生成・所有するWindSwirl</param>
	void Player::SetWindSwirl(Effects::WindSwirl* _pWindSwirl)
	{
		m_pWindSwirl = _pWindSwirl;
	}

	/// <summary>
	/// Object Detailsに出す調整欄の登録。持っている物を増やしたら、ここに1行足す
	/// </summary>
	void Player::OnDebugDraw()
	{
		m_moveRay.DebugDraw(Color(0.0f, 1.0f, 0.3f, 1.0f));
	}

	void Player::GetDebugUIs()
	{
		if (m_pCameraPosition != nullptr)
		{
			SetDebugUI("Camera Position", [this]() { DebugDrawCameraUI(); });
		}

		SetEffectDebugUI("Effect: Engine Flare", m_pEngineFlare);
		SetEffectDebugUI("Effect: Ground Dust", m_pGroundDust);
		SetEffectDebugUI("Effect: Wind Swirl", m_pWindSwirl);
		SetEffectDebugUI("Effect: Explosion", m_pExplosion);
		SetEffectDebugUI("Effect: Shock Wave", m_pShockWave);
	}

	void Player::SetEffectDebugUI(const std::string& _name, System::Effect::Effect* _pEffect)
	{
		if (_pEffect == nullptr)
		{
			return;
		}
		SetDebugUI(_name, [_pEffect]() { _pEffect->DebugDrawTuningUI(); });
	}

	/// <summary>
	/// カメラの位置の調整欄。後ろ距離と高さは車が持つ値、ルックはCameraPositionが持つ値
	/// </summary>
	void Player::DebugDrawCameraUI()
	{
		ImGui::DragFloat("Back (stopped)", &m_cameraBackNear, 0.5f, 0.0f, 300.0f);
		ImGui::DragFloat("Back (max speed)", &m_cameraBackFar, 0.5f, 0.0f, 300.0f);
		ImGui::DragFloat("Height", &m_cameraBaseHeight, 0.5f, -100.0f, 200.0f);
		m_pCameraPosition->DebugDrawTuningUI();
	}

	/// <summary>
	/// 爆発として使うExplosionを設定する
	/// </summary>
	/// <param name="_pExplosion">Scene側のEffectManagerが生成・所有するExplosion</param>
	void Player::SetExplosion(Effects::Explosion* _pExplosion)
	{
		m_pExplosion = _pExplosion;
	}

	/// <summary>
	/// 車に追従するエフェクト(エンジンフレア・砂埃・レンズ歪み・風の渦)とヘッドライトの表示を切り替える
	/// 死亡中は車体が無いので消し、リスポーンで戻す
	/// </summary>
	/// <param name="_enabled">表示するならtrue</param>
	void Player::SetFollowEffectsEnabled(bool _enabled)
	{
		if (m_pEngineFlare != nullptr)
		{
			m_pEngineFlare->SetEnable(_enabled);
		}
		if (m_pGroundDust != nullptr)
		{
			m_pGroundDust->SetEnable(_enabled);
		}
		if (m_pLensDistortion != nullptr)
		{
			m_pLensDistortion->SetEnable(_enabled);
		}
		if (m_pWindSwirl != nullptr)
		{
			m_pWindSwirl->SetEnable(_enabled);
		}
		if (m_pHeadlight != nullptr)
		{
			m_pHeadlight->SetEnable(_enabled);
		}
	}
	/// <summary>
	/// 現在の速度を渡す
	/// </summary>
	/// <returns>m_speed</returns>
	void Player::SetAutoInput(bool _enabled, float _inputX, float _inputZ, float _brake, bool _drift, float _targetMoveSpeed)
	{
		m_autoTargetSpeed = _targetMoveSpeed;
		m_autoInputEnabled = _enabled;
		m_autoInputX = (std::max)(-1.0f, (std::min)(1.0f, _inputX));
		m_autoInputZ = _inputZ;
		m_autoBrake = (std::max)(0.0f, (std::min)(1.0f, _brake));
		m_autoInputDrift = _drift;
	}

	float Player::GetMoveSpeed() const
	{
		return m_bezierCurve3.Evaluate(m_speed / m_maxSpeed).y;
	}

	void Player::ResetMotion(float _yawRadians)
	{
		m_speed = 0.0f;
		m_verticalSpeed = 0.0f;
		m_isDrifting = false;
		m_wasDriftingForSpeedBoost = false;
		m_wasDrifting = false;
		m_driftBoostAmount = 0.0f;
		m_driftBoostTimer = 0.0f;
		m_driftEndStopTimer = 0.0f;
		m_destrot.y = _yawRadians;
		m_moveDir = Vector3(std::sin(_yawRadians), 0.0f, std::cos(_yawRadians));
		m_moveDriftDir = m_moveDir;
	}

	/// <summary>
	/// その場で停止させる。解除するまで、操作・移動・死亡・リスポーンをすべて行わない
	/// 死亡中に停止すると、リスポーンせず、車体は消えたままになる
	/// </summary>
	/// <param name="_isFrozen">true で停止、false で解除</param>
	void Player::SetFrozen(bool _isFrozen)
	{
		m_isFrozen = _isFrozen;
		if (m_isFrozen)
		{
			ResetMotion(GetSRT().rot.y);	//	速さを0にして、加速中のエフェクトも止める
		}
	}

	float Player::GetSpeed() const
	{
		return m_speed;
	}

	/// <summary>
	/// このプレイヤーが出せる最大速度を返す
	/// </summary>
	/// <returns></returns>
	float Player::GetSpeedLimit() const
	{
		return m_maxSpeed;
	}



	/// <summary>
	/// 現在の方向に向ける
	/// </summary>
	/// <returns>次の向かうベクトル</returns>
	const Vector3& Player::GetMoveDir() const
	{
		return m_moveDir;
	}

	/// <summary>
	/// 壁にあたっているかどうかをセット
	/// </summary>
	/// <param name="_hit">あたっているならtrue</param>
	void Player::SetIsHitWall(bool _hit)
	{
		m_isHitWall = _hit;
	}

	/// <summary>
	/// 壁にあたっているかどうかを取得
	/// </summary>
	/// <returns>m_isHitWall</returns>
	bool Player::GetIsHitWall() const
	{
		return m_isHitWall;
	}

	/// <summary>
	/// 当たり判定の結果で壁の外へ戻る。当たった面の向きは、まっすぐか斜めかの判定に使う
	/// </summary>
	void Player::ApplyPushBack()
	{
		//	この時点の情報は、Sceneが報告した壁(トンネル・一方通行)のものだけ。車体が当たった壁を足す前に残す
		m_isStageHeadOnHit = IsHeadOnWallHit();

		if (!m_bodyCollider->IsHit())
		{
			return;
		}

		SRT srt = GetSRT();
		srt.pos += GetPushBack();
		SetSRT(srt);

		for (const Vector3& normal : m_bodyCollider->GetHitNormals())
		{
			ReportWallHit(normal);
		}
		m_isHitWall = true;
	}

	/// <summary>
	/// 壁に当たって死亡するかを返す(ゲームルールの速さ以上で当たったら死亡)
	/// </summary>
	bool Player::ShouldDieByWall()const
	{
		//	ゲームルールの速さ以上で壁に触れたら死亡する(手前の減速をかける前の速さで比べる。減速はかわすための猶予で、当たれば助からない)
		//	ゲームルールで「正面のときだけ」にしているときは、車の正面で当たった場合だけ死亡し、横・斜めなら生き残る
		//	前が塞がれて進めない状態が続いたら、速さに関係なく、正面に当たったのと同じ扱いで死亡する
		if (m_isFrontBlockedDeath)
		{
			return true;
		}
		//	「正面のときだけ」では、ボタンが押されたら死亡する。ボタンが当たらない壁は、速さと角度で調べる
		//	速さの設定が0(触れたら死亡)や、当たり方を問わない設定では、ボタンを使わず速さで調べる
		if (m_isWallDeathFrontOnly && m_deathHitSpeed > 0.0f)
		{
			return m_wasButtonPressed || (m_isStageHeadOnHit && GetMoveSpeed() >= m_deathHitSpeed);
		}
		return m_hasWallHitInfo && GetMoveSpeed() >= m_deathHitSpeed;
	}

	/// <summary>
	/// 前のセンサーを、今の車の位置・向きに合わせる(車の中心から、車体の向きへ distance だけ前)
	/// </summary>
	void Player::UpdateFrontSensor()
	{
		const SRT srt = GetSRT();
		m_frontSensor.center = srt.pos + Vector3(std::sinf(srt.rot.y), 0.0f, std::cosf(srt.rot.y)) * m_frontBlockedParams.distance;
		m_frontSensor.radius = m_frontBlockedParams.radius;
	}

	/// <summary>
	/// 前のセンサーが壁の中にあり、しかも前へ進めていない状態がどれだけ続いたかを数える
	/// 壁に沿って滑っているときは、前へ進めているので数えない。死亡する時間に達したら、次のOnUpdateで死亡する
	/// </summary>
	/// <param name="_isSensorInsideWall">センサーが壁の中にあるか(Sceneが壁と照合した結果)</param>
	/// <param name="_dt">デルタタイム(秒)</param>
	void Player::UpdateFrontBlocked(bool _isSensorInsideWall, float _dt)
	{
		const SRT srt = GetSRT();
		const Vector3 forward(std::sinf(srt.rot.y), 0.0f, std::cosf(srt.rot.y));
		const float forwardSpeed = (_dt > 0.0f) ? (srt.pos - m_frontBlockedPrevPos).Dot(forward) / _dt : 0.0f;
		m_frontBlockedPrevPos = srt.pos;

		const bool isBlocked = m_frontBlockedParams.isEnabled && !m_isDead && _isSensorInsideWall
			&& forwardSpeed < m_frontBlockedParams.maxSpeed;
		m_frontBlockedTimer = isBlocked ? (m_frontBlockedTimer + _dt) : 0.0f;
		if (isBlocked && m_frontBlockedTimer >= m_frontBlockedParams.deathTime)
		{
			m_isFrontBlockedDeath = true;
		}
	}

	/// <summary>
	/// リスポーン地点を登録する(チェックポイントに触れたときにSceneが呼ぶ)
	/// </summary>
	/// <param name="_pos">リスポーンする位置</param>
	/// <param name="_yawRadians">リスポーン後に向く向き(ラジアン)</param>
	void Player::SetRespawnPoint(const Vector3& _pos, float _yawRadians)
	{
		m_hasRespawnPoint = true;
		m_respawnPos = _pos;
		m_respawnYaw = _yawRadians;
	}

	/// <summary>
	/// 死亡する。その場で動きを止め、m_respawnDelay秒後にRespawn()でリスポーン地点へ戻る
	/// </summary>
	void Player::Die()
	{
		if (m_isDead)
		{
			return;
		}

		m_isDead = true;
		m_button.Reset();
		m_wasButtonPressed = false;
		m_isStageHeadOnHit = false;
		m_deadTimer = m_respawnDelay;
		m_deathCount++;
		m_frontBlockedTimer = 0.0f;
		m_isFrontBlockedDeath = false;

		//	その場で止める(向きは今のまま)。壁の判定も、死亡の原因なので消す
		ResetMotion(GetSRT().rot.y);
		m_isHitWall = false;
		ClearWallHitInfo();

		//	車体が無くなるので、追従するエフェクトとヘッドライトも消す
		SetFollowEffectsEnabled(false);

		//	車のいた位置で爆発を発動する
		if (m_pExplosion != nullptr)
		{
			Vector3 explosionPos = GetSRT().pos;
			explosionPos.y += m_explosionHeightOffset;
			m_pExplosion->Play(explosionPos, m_explosionScale);
		}

		std::cout << "Player: 壁に衝突して死亡 (" << m_deathCount << "回目)。" << m_respawnDelay << "秒後にリスポーン" << std::endl;
	}

	/// <summary>
	/// 登録されたリスポーン地点へ戻し、速度などの動きの状態を止める(死亡状態も解除する)
	/// </summary>
	void Player::Respawn()
	{
		m_isDead = false;
		m_button.Reset();
		m_wasButtonPressed = false;
		m_isStageHeadOnHit = false;
		m_deadTimer = 0.0f;
		m_isCameraRestart = true;
		m_frontBlockedTimer = 0.0f;
		m_isFrontBlockedDeath = false;

		//	消していたエフェクトとヘッドライトを戻す
		SetFollowEffectsEnabled(true);

		SRT srt = GetSRT();
		srt.pos = m_respawnPos;
		srt.rot.y = m_respawnYaw;
		SetSRT(srt);

		ResetMotion(m_respawnYaw);

		//	壁の判定も、前の位置のものなので消す
		m_isHitWall = false;
		ClearWallHitInfo();

		std::cout << "Player: リスポーン (" << m_respawnPos.x << ", " << m_respawnPos.y << ", " << m_respawnPos.z << ")" << std::endl;

		//	ライトやエフェクトを新しい位置へ合わせ直す
		RefreshEffects();
	}

	/// <summary>
	/// 壁の当たり方の情報を消す
	/// </summary>
	void Player::ClearWallHitInfo()
	{
		m_hasWallHitInfo = false;
		m_isHeadOnWallHit = false;
		m_wallHitAngleDeg = 0.0f;
	}

	/// <summary>
	/// 壁に当たったときの、進行方向と壁の面の垂直方向のなす角を求め、まっすぐか斜めかを判定する
	/// 複数の壁に当たったときは、一番まっすぐに近い(角度が小さい)ものを残す
	/// </summary>
	/// <param name="_wallNormal">プレイヤー側を向いた壁の面の法線</param>
	void Player::ReportWallHit(const Vector3& _wallNormal)
	{
		//	水平の成分だけで比べる。「正面」は車体の向き(ドリフト中に、横を向いたまま壁へ滑り込んだときは、横で当たったことになる)
		const float yaw = GetSRT().rot.y;
		Vector3 dir = Vector3(std::sinf(yaw), 0.0f, std::cosf(yaw));
		Vector3 normal = _wallNormal;
		dir.y = 0.0f;
		normal.y = 0.0f;
		if (dir.LengthSquared() < 1e-6f || normal.LengthSquared() < 1e-6f)
		{
			return;
		}
		dir.Normalize();
		normal.Normalize();

		//	車体の向きが壁に向かう向き(-法線)と、どれだけずれているか
		float cosAngle = std::clamp(dir.Dot(-normal), -1.0f, 1.0f);
		float angleDeg = std::acos(cosAngle) * RAD_TO_DEG;

		if (!m_hasWallHitInfo || angleDeg < m_wallHitAngleDeg)
		{
			m_hasWallHitInfo = true;
			m_wallHitAngleDeg = angleDeg;
			m_isHeadOnWallHit = (angleDeg <= m_wallHeadOnAngleDeg);
		}	}

	/// <summary>
	/// スピードエリアの範囲内にいる間、移動量にかける倍率をセットする
	/// </summary>
	/// <param name="_multiplier">移動量の倍率</param>
	void Player::SetSpeedBoostMultiplier(float _multiplier)
	{
		m_speedBoostMultiplier = _multiplier;
	}

	/// <summary>
	/// 現在かかっている移動量の倍率を取得する
	/// </summary>
	/// <returns>m_speedBoostMultiplier</returns>
	float Player::GetSpeedBoostMultiplier() const
	{
		return m_speedBoostMultiplier;
	}

	/// <summary>
	/// ドリフト中かどうかを取得
	/// </summary>
	/// <returns></returns>
	bool Player::GetIsDrifting() const
	{
		return m_isDrifting;
	}

	/// <summary>
	///	使用しているモデルの現在の中心点を取得
	/// </summary>
	/// <returns></returns>
	Vector3 Player::GetModelCenter()
	{
		// ローカル中心（モデルの原点基準）
		Vector3 localCenter = m_model3D.GetModelCenter();

		// ワールド行列
		Matrix4x4 m = GetSRT().GetMatrix();

		Vector3 worldCenter;

		// 行列 × ベクトル（スケール・回転・平行移動をすべて適用）
		worldCenter.x = localCenter.x * m.m[0][0] + localCenter.y * m.m[1][0] + localCenter.z * m.m[2][0] + m.m[3][0];
		worldCenter.y = localCenter.x * m.m[0][1] + localCenter.y * m.m[1][1] + localCenter.z * m.m[2][1] + m.m[3][1];
		worldCenter.z = localCenter.x * m.m[0][2] + localCenter.y * m.m[1][2] + localCenter.z * m.m[2][2] + m.m[3][2];

		return worldCenter;
	}

	std::string Player::GetTypeName() const
	{
		return "Player";
	}


	/// <summary>
	/// 重力を受けて落下する(プレイヤー自身の処理)
	/// 毎フレーム下向きに加速して高さを下げる。地面や坂にめり込んだ分を戻し、縦の速度を止めるのはSceneの当たり判定が行う
	/// </summary>
	/// <param name="_srt">今フレームの移動を反映済みの自身のSRT(高さを書き換える)</param>
	/// <param name="_dt">デルタタイム(秒)</param>
	void Player::UpdateGravity(SRT& _srt, float _dt)
	{
		m_verticalSpeed -= GRAVITY_ACCELERATION * _dt;
		_srt.pos.y += m_verticalSpeed * _dt;
	}
	System::CameraPosition& Player::CreateCameraPosition()
	{
		if (!m_pCameraPosition)
		{
			m_pCameraPosition = std::make_unique<System::CameraPosition>();
		}
		return *m_pCameraPosition;
	}


	/// <summary>
	/// 車とカメラの関係を計算して、CameraPositionへ渡す(追従カメラ FollowCamera の基本の計算と同じ)
	///   ・後ろ距離: 速いほど離れる(急に変わらないよう、なめらかに近づける)
	///   ・向き    : 車の向きを少し遅れて追う。ドリフト中は、ドリフトに入ったときの向きのまま
	///   ・調整値  : プレビューモードの Camera タブ(CameraTuning)
	/// CameraPointやトンネルの壁のように、ほかのオブジェクトが関わるものは、ここには入れない
	/// </summary>
	void Player::UpdateCameraPos()
	{
		if (m_pCameraPosition == nullptr)
		{
			return;
		}

		const System::Debug::CameraTuning::Params& tuning = System::Debug::CameraTuning::GetInstance().params;
		const float dt = System::FPS::GetDeltaSeconds();
		const SRT srt = GetSRT();

		//	速度の割合(0～1)から目標の後ろ距離を決める(両端がゆるやかな曲線)
		const float speedLimit = GetSpeedLimit();
		const float speedRate = (speedLimit > 0.0f) ? std::clamp(GetSpeed() / speedLimit, 0.0f, 1.0f) : 0.0f;
		const float curve = speedRate * speedRate * (3.0f - 2.0f * speedRate);
		const float targetBack = m_cameraBackNear + (m_cameraBackFar - m_cameraBackNear) * curve;
		m_cameraBack += (targetBack - m_cameraBack) * (1.0f - std::expf(-tuning.distanceSmoothSpeed * dt));

		if (m_isCameraRestart)
		{
			m_isCameraRestart = false;
			m_cameraYaw = srt.rot.y;
			m_cameraBack = targetBack;
		}

		if (!GetIsDrifting())
		{
			m_cameraDriftYaw = srt.rot.y;
		}
		const float yawDiff = std::remainder(m_cameraDriftYaw - m_cameraYaw, DirectX::XM_2PI);
		const float followRate = (std::abs(yawDiff) > tuning.rotThreshold) ? tuning.rotFollowFar : tuning.rotFollowNear;
		m_cameraYaw += yawDiff * followRate;

		//	位置は車。カメラ自身の位置は、車から見た座標(右・上・後ろ)で渡す
		//	ルック(見る場所)は CameraPosition が持つ値のまま(「Camera Position」パネルか SetLook で変える)
		SRT target;
		target.pos = srt.pos;
		target.rot.y = m_cameraYaw;
		m_pCameraPosition->SetSRT(target);
		m_pCameraPosition->SetOffset(Vector3(
			tuning.sideOffset,
			m_cameraBaseHeight + tuning.heightOffset,
			m_cameraBack + tuning.backOffset));
	}

	/// <summary>
	/// 現在のSRTに合わせて、ヘッドライト・エンジンフレア・砂埃・レンズ歪み球・風の渦の位置を合わせ直す
	/// OnUpdate()でエフェクトの位置を決めた後に、Sceneの当たり判定で高さ・傾きが変わったときに呼ぶ
	/// (位置だけを設定する。ドリフト解除の検出やタイマーはOnUpdate()側で1回だけ進める)
	/// </summary>
	void Player::RefreshEffects()
	{
		SRT srt = GetSRT();

		UpdateHeadlight(srt);
		UpdateEngineFlare(srt);
		UpdateGroundDust(srt);
		UpdateWindSwirl(srt);
		if (m_pLensDistortion != nullptr)
		{
			m_pLensDistortion->SetSRT(MakeRearEffectSRT(srt));
		}

		//	当たり判定で位置が直された後の車に、衝撃波を合わせる
		UpdateShockWave(srt);
	}

	/// <summary>
	/// 車の位置に、ブーストの衝撃波(車を包むソニックブーム風の輪のエフェクト)を出す
	/// </summary>
	void Player::PlayBoostWave()
	{
		if (m_isEffectWaveEnabled && m_pShockWave != nullptr)
		{
			UpdateShockWave(GetSRT());
			m_pShockWave->Play();
		}
	}

	/// <summary>
	/// 衝撃波(エフェクト)の中心を車の足元にし、向きを車に合わせる
	/// </summary>
	/// <param name="_srt">車のSRT</param>
	void Player::UpdateShockWave(const SRT& _srt)
	{
		if (m_pShockWave == nullptr)
		{
			return;
		}

		SRT waveSrt;
		waveSrt.pos = _srt.pos;
		waveSrt.rot = Vector3(_srt.rot.x, _srt.rot.y, 0.0f);	//	左右の傾きは、輪の見え方に影響しないので使わない
		m_pShockWave->SetSRT(waveSrt);
	}
}
