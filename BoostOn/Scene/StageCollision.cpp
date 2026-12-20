#include"Scene/StageCollision.h"
#include"System/Collision.h"
#include"System/Plane.h"
#include"System/Ray.h"
#include"System/FPS.h"
#include<algorithm>
#include<array>
#include<cmath>

namespace Scenes::StageCollision
{
	namespace
	{
		//	複数の壁に押し出されても、めり込みが無くなるまで繰り返す最大回数
		constexpr int WALL_RESOLVE_MAX = 4;

		//	車体の大きさから作る、当たり判定の球
		System::Collision::BoundingSphere MakePlayerSphere(GameObjects::Player& _player)
		{
			const SRT srt = _player.GetSRT();
			System::Collision::BoundingSphere sphere;
			sphere.center = srt.pos;
			sphere.radius = std::max(srt.scale.x, srt.scale.z) * 0.5f;
			return sphere;
		}

		//	オブジェクトの SRT をそのまま箱(OBB)にする
		System::Collision::BoundingBoxOBB MakeBox(const SRT& _srt)
		{
			return System::Collision::SetOBB(_srt.rot, _srt.pos, _srt.scale.x, _srt.scale.y, _srt.scale.z);
		}

		//	トンネルの壁(横2枚・天井1枚の板で近似)から押し出す。天井は水平の向きが無いので対象外。当たったらtrue
		bool PushOutOfTunnels(GameObjects::Player& _player, const std::vector<GameObjects::Tunnel*>& _tunnels, const Vector3& _prevPos, float _radius)
		{
			SRT playerSRT = _player.GetSRT();

			//	移動前(前フレームの補正後)の位置。壁のどちら側にいたかの基準にする
			const Vector3 basePos = _prevPos;
			Vector3 nextPos = playerSRT.pos;

			System::Collision::BoundingSphere playerCollision;
			playerCollision.radius = _radius;

			bool isHit = false;
			bool isHitThisLoop = false;

			for (int loopCount = 0; loopCount < WALL_RESOLVE_MAX; loopCount++)
			{
				isHitThisLoop = false;

				for (auto* pTunnel : _tunnels)
				{
					for (const SRT& plateSRT : pTunnel->GetWallCollisionSRTs())
					{
						SRT plateRotSRT = plateSRT;
						plateRotSRT.scale = Vector3(1.0f, 1.0f, 1.0f);
						Matrix4x4 plateRotMtx = plateRotSRT.GetMatrix();

						const bool isThinX = plateSRT.scale.x <= plateSRT.scale.z;
						Vector3 normal = isThinX ? plateRotMtx.Right() : plateRotMtx.Forward();
						normal.y = 0.0f;
						if (normal.LengthSquared() < 1e-6f)
						{
							continue;
						}
						normal.Normalize();
						const float halfThick = (isThinX ? plateSRT.scale.x : plateSRT.scale.z) * 0.5f;

						//	移動前にいた側を壁の表とする(法線をプレイヤー側へ向ける)
						if (normal.Dot(basePos - plateSRT.pos) < 0.0f)
						{
							normal = -normal;
						}

						//	壁の表面までの距離。半径以上はなれていれば、めり込んでいない
						const float faceDist = normal.Dot(nextPos - plateSRT.pos) - halfThick;
						if (faceDist >= _radius)
						{
							continue;
						}

						//	板の端より外を通るときは当たらない
						playerCollision.center = nextPos;
						if (!System::Collision::CollisionSphereOBB(playerCollision,
							System::Collision::SetOBB(plateSRT.rot, plateSRT.pos, plateSRT.scale.x, plateSRT.scale.y, plateSRT.scale.z)))
						{
							continue;
						}

						//	足りない分だけ押し戻す(壁の判定と同じく、わずかに余分に押す)
						nextPos += normal * (_radius - faceDist + 0.01f);
						_player.ReportWallHit(normal);

						isHitThisLoop = true;
						isHit = true;
					}
				}

				if (!isHitThisLoop)
				{
					break;
				}
			}

			//	繰り返しても解決しない(板と板に挟まれた)場合は、その場で止まる
			if (isHitThisLoop)
			{
				nextPos = basePos;
			}

			if (isHit)
			{
				//	高さは地面・坂の処理に任せるので、水平方向だけ反映する
				playerSRT.pos.x = nextPos.x;
				playerSRT.pos.z = nextPos.z;
				_player.SetSRT(playerSRT);
			}

			return isHit;
		}

		//	坂の側面や、坂の中に入り込んでいたら、坂の外へ水平に押し出す。当たったらtrue
		bool PushOutOfSlopes(GameObjects::Player& _player, const std::vector<GameObjects::Slope*>& _slopes, const Vector3& _prevPos, const SlopeState& _state)
		{
			SRT playerSRT = _player.GetSRT();
			const float pushPadding = std::max(playerSRT.scale.x, playerSRT.scale.z) * 0.5f + 1.0f;	//	押し出した後に坂の縁から離す距離(ワールド単位)

			bool isHit = false;

			for (auto* pSlope : _slopes)
			{
				float surfaceY = 0.0f;
				Vector3 surfaceNormal;
				if (!pSlope->GetSurface(playerSRT.pos, surfaceY, surfaceNormal))
				{
					continue;
				}

				const SRT slopeSRT = pSlope->GetSRT();
				SRT slopeWorldSRT = slopeSRT;
				const Matrix4x4 world = slopeWorldSRT.GetMatrix();
				const Matrix4x4 inverse = world.Invert();
				Vector3 local = Vector3::Transform(playerSRT.pos, inverse);
				const Vector3 prevLocal = Vector3::Transform(_prevPos, inverse);
				const float padX = pushPadding / std::max(std::fabs(slopeSRT.scale.x), 0.001f);

				//	前フレームには坂の横幅の外にいた = 側面(三角形の壁)から入り込んだ
				//	手前の低い部分でも壁として扱う(吸着の許容値を使うと、低い部分から横入りして坂を登れてしまう)
				if (std::fabs(prevLocal.x) > 0.5f)
				{
					//	段差程度の低い角と、壁より十分高い位置(ジャンプで側面の上から来たなど)は、ぶつからない
					if (surfaceY <= _state.curbHeight || playerSRT.pos.y >= surfaceY + _state.sideWallMargin)
					{
						continue;
					}

					//	入ってきた側へ押し戻す
					local.x = (prevLocal.x > 0.0f) ? (0.5f + padX) : (-0.5f - padX);
				}
				//	前フレームには奥の面より後ろにいた = 奥の垂直な面から入り込んだ
				else if (prevLocal.z > 0.5f)
				{
					//	足元との段差が小さい(坂の上端の高さから続けて入った、上から来た、低い坂など)なら、そのまま乗せる
					//	(坂は吸着の許容値より低いことがあるので、許容値ではなく段差の高さで調べる)
					if (surfaceY - playerSRT.pos.y <= _state.curbHeight)
					{
						continue;
					}

					//	奥へ押し戻す
					local.z = 0.5f + pushPadding / std::max(std::fabs(slopeSRT.scale.z), 0.001f);
				}
				else
				{
					//	表面の近くにいるなら、坂に乗っている(ぶつかっていない)
					if (playerSRT.pos.y >= surfaceY - _state.snapHeight)
					{
						continue;
					}

					//	坂の中に入り込んでいるので、一番近い縁の外側へ押し出す
					const float padZ = pushPadding / std::max(std::fabs(slopeSRT.scale.z), 0.001f);
					const float toRight = 0.5f - local.x;
					const float toLeft = local.x + 0.5f;
					const float toBack = 0.5f - local.z;
					const float toFront = local.z + 0.5f;
					const float nearest = std::min(std::min(toRight, toLeft), std::min(toBack, toFront));
					if (nearest == toRight)			local.x = 0.5f + padX;
					else if (nearest == toLeft)		local.x = -0.5f - padX;
					else if (nearest == toBack)		local.z = 0.5f + padZ;
					else							local.z = -0.5f - padZ;
				}

				isHit = true;

				//	高さは変えず、水平の位置だけを押し出し後の位置にする
				const Vector3 pushed = Vector3::Transform(local, world);
				playerSRT.pos.x = pushed.x;
				playerSRT.pos.z = pushed.z;
				_player.SetSRT(playerSRT);
			}

			return isHit;
		}

		//	一方通行の壁: 板を三角形2枚として、レイが表から当たったら押し戻す。当たったらtrue
		bool PushOutOfOneWayWalls(GameObjects::Player& _player, const std::vector<GameObjects::OneWayWall*>& _oneWayWalls, const Vector3& _prevPos, float _radius)
		{
			//	1フレームでこれより長い移動は、復帰などの瞬間移動とみなして判定しない
			constexpr float WARP_DISTANCE = 100.0f;

			SRT playerSRT = _player.GetSRT();
			const Vector3 start(_prevPos.x, playerSRT.pos.y, _prevPos.z);	//	このフレームの移動の始点(水平)

			bool isHit = false;
			for (auto* pWall : _oneWayWalls)
			{
				Vector3 normal = pWall->GetNormal();
				normal.y = 0.0f;
				if (normal.LengthSquared() < 1e-6f)
				{
					continue;
				}
				normal.Normalize();

				//	法線の向きへ進んでいる(通れる向き)ときは、調べない
				const Vector3 move = playerSRT.pos - start;
				const float length = move.Length();
				if (length < 0.0001f || length > WARP_DISTANCE || move.Dot(normal) > -0.0001f * length)
				{
					continue;
				}

				//	プレイヤーが持つレイを、始点から、移動後の球の壁側の端へ向ける
				System::Ray& ray = _player.GetMoveRay();
				ray.SetFromTo(start, playerSRT.pos - normal * _radius);

				//	板(半径ぶん広げる)のある平面とレイの交点が、レイの長さの中にあるか
				const std::array<Vector3, 4> corner = pWall->GetCorners(_radius);
				System::Primitive::Plane plane;
				plane.MakeEquatation(corner[0], corner[1], corner[2]);

				float distance = 0.0f;
				Vector3 point;
				if (!System::Collision::LinetoPlaneCross(plane.GetPlaneInfo().plane, ray.GetOrigin(), ray.GetDirection(), distance, point) ||
					distance < -0.001f || distance > ray.GetLength())
				{
					continue;
				}

				//	交点が、板の三角形2枚のどちらかの内側か
				if (!System::Collision::CheckInTriangle(corner[0], corner[1], corner[2], point) &&
					!System::Collision::CheckInTriangle(corner[0], corner[2], corner[3], point))
				{
					continue;
				}

				//	表側の半径の位置まで押し戻す(壁に沿う動きは残る)
				playerSRT.pos += normal * (_radius - (playerSRT.pos - pWall->GetSRT().pos).Dot(normal));
				_player.ReportWallHit(normal);	//	今の壁と同じく、当たり方を報告する
				isHit = true;
			}

			if (isHit)
			{
				_player.SetSRT(playerSRT);
			}
			return isHit;
		}
	}

	StageObjects CollectStageObjects(System::GameObject::GameObjectManager& _manager)
	{
		StageObjects objects;
		objects.walls = _manager.GetAllOfType<GameObjects::Wall>();
		objects.tunnels = _manager.GetAllOfType<GameObjects::Tunnel>();
		objects.slopes = _manager.GetAllOfType<GameObjects::Slope>();
		objects.oneWayWalls = _manager.GetAllOfType<GameObjects::OneWayWall>();
		objects.speedAreas = _manager.GetAllOfType<GameObjects::SpeedArea>();
		objects.checkpoints = _manager.GetAllOfType<GameObjects::Checkpoint>();
		objects.gools = _manager.GetAllOfType<GameObjects::Gool>();
		return objects;
	}

	bool ResolveObstacles(GameObjects::Player& _player, const StageObjects& _objects,
		const Vector3& _prevPos, float _radius, const SlopeState& _state)
	{
		_player.ClearWallHitInfo();	//	壁の当たり方(まっすぐ/斜め)は毎フレーム取り直す
		//	壁(Wall)との判定はCollisionManagerが次のUpdateの最初に行い、Playerが自分で押し戻る
		_player.SetBodyRadius(_radius);
		const bool isHitBody = _player.IsBodyHit();

		//	坂の押し出しは壁より先に行う(後にすると、坂から押し出した先が壁にめり込んだまま残る)
		const bool isHitSlope = PushOutOfSlopes(_player, _objects.slopes, _prevPos, _state);
		const bool isHitTunnel = PushOutOfTunnels(_player, _objects.tunnels, _prevPos, _radius);
		const bool isHitOneWay = PushOutOfOneWayWalls(_player, _objects.oneWayWalls, _prevPos, _radius);

		//	壁に押し出された先が坂の中だった(壁と坂の角に挟まれた)場合は、前フレームの位置に戻して止める
		const bool isPushedIntoSlope = (isHitTunnel || isHitOneWay)
			&& PushOutOfSlopes(_player, _objects.slopes, _prevPos, _state);
		if (isPushedIntoSlope)
		{
			SRT playerSRT = _player.GetSRT();
			playerSRT.pos.x = _prevPos.x;
			playerSRT.pos.z = _prevPos.z;
			_player.SetSRT(playerSRT);
		}

		//	当たっていないフレームも毎回設定する(true にするだけだと、離れた後も壁ずりの上限速度のままになる)
		_player.SetIsHitWall(isHitSlope || isHitTunnel || isHitBody || isHitOneWay || isPushedIntoSlope);

		//	前のセンサーを壁と照合し、前が塞がれているかをプレイヤーへ渡す(押し出しの後の位置で調べる)
		_player.UpdateFrontSensor();
		_player.UpdateFrontBlocked(IsInsideWalls(_player.GetFrontSensor(), _objects), System::FPS::GetDeltaSeconds());
		return isHitTunnel;
	}

	bool IsInsideWalls(const System::Collision::BoundingSphere& _sensor, const StageObjects& _objects)
	{
		for (GameObjects::Wall* wall : _objects.walls)
		{
			if (System::Collision::CollisionSphereOBB(_sensor, MakeBox(wall->GetSRT())))
			{
				return true;
			}
		}
		for (GameObjects::Tunnel* tunnel : _objects.tunnels)
		{
			for (const SRT& plate : tunnel->GetWallCollisionSRTs())
			{
				if (System::Collision::CollisionSphereOBB(_sensor, MakeBox(plate)))
				{
					return true;
				}
			}
		}
		return false;
	}

	bool LandOnGround(GameObjects::Player& _player, float _groundY, SlopeState& _state, System::FollowCamera& _camera)
	{
		SRT playerSRT = _player.GetSRT();
		if (playerSRT.pos.y > _groundY)
		{
			return false;
		}

		const float verticalSpeed = _player.GetVerticalSpeed();
		if (_state.isAirborne)
		{
			//	飛び出して上昇している最中は、地面に届いても着地しない
			if (verticalSpeed > 0.0f)
			{
				return false;
			}

			_camera.OnLanded(-verticalSpeed);
			_state.isAirborne = false;
		}

		playerSRT.pos.y = _groundY;
		_player.SetSRT(playerSRT);
		_player.SetVerticalSpeed(0.0f);
		return true;
	}

	void FitToSlopeSurface(GameObjects::Player& _player, const std::vector<GameObjects::Slope*>& _slopes,
		const std::function<float(const Vector3&)>& _groundHeight, SlopeState& _state, System::FollowCamera& _camera)
	{

		SRT srt = _player.GetSRT();
		const float dt = System::FPS::GetDeltaSeconds();
		const Vector3 heading = Vector3(std::sinf(srt.rot.y), 0.0f, std::cosf(srt.rot.y));

		//	指定した位置の真下にある坂の表面の高さを調べる(乗っていなければ地面の高さ)
		//	表面から離れた高さにいる間(ジャンプ中の上空や、坂の中など)は、その坂に吸着させない
		auto sampleHeight = [&](const Vector3& _point, bool& _outOnSlope) -> float
		{
			float best = _groundHeight(_point);
			_outOnSlope = false;

			for (auto* pSlope : _slopes)
			{
				float height = 0.0f;
				Vector3 normal = Vector3(0.0f, 1.0f, 0.0f);

				if (!pSlope->GetSurface(_point, height, normal))
				{
					continue;
				}

				//	車体の中心が坂の横幅の外にある間は、前端・後端だけが坂にかかっていても乗せない
				//	(横から近づいただけで、側面の壁に当たる前に車が持ち上がってしまうため)
				SRT slopeSRT = pSlope->GetSRT();
				const Matrix4x4 slopeWorld = slopeSRT.GetMatrix();
				const Vector3 centerLocal = Vector3::Transform(srt.pos, slopeWorld.Invert());
				if (std::fabs(centerLocal.x) > 0.5f)
				{
					continue;
				}

				//	同じ理由で、車体の中心が奥の面より後ろにいて、足元より奥の面が高い(下から近づいている)間も乗せない
				//	(坂の上から奥へ出ていくときは、足元が奥の面の上端の近くにあるので、後端はそのまま支える)
				if (centerLocal.z > 0.5f
					&& Vector3::Transform(Vector3(centerLocal.x, 0.5f, 0.5f), slopeWorld).y - srt.pos.y > _state.curbHeight)
				{
					continue;
				}

				if (std::fabs(srt.pos.y - height) > _state.snapHeight)
				{
					continue;
				}

				//	重なっている場合は一番高い表面を使う
				if (!_outOnSlope || height > best)
				{
					best = height;
					_outOnSlope = true;
				}
			}

			return best;
		};

		bool centerOnSlope = false;
		bool frontOnSlope = false;
		bool rearOnSlope = false;
		const float centerHeight = sampleHeight(srt.pos, centerOnSlope);
		const float frontHeight = sampleHeight(srt.pos + heading * _state.halfLength, frontOnSlope);
		const float rearHeight = sampleHeight(srt.pos - heading * _state.halfLength, rearOnSlope);
		const bool onSlope = centerOnSlope || frontOnSlope || rearOnSlope;

		//	登っていた坂の外へ中心が出た瞬間に、登っていた勢いを初速にして飛び出す
		//	(後端はまだ坂の上にあるが、そこで吸着すると車体が坂に引きずられて前のめりになるため、
		//	飛び出した後は坂・地面のサンプルを使わず、重力だけで運動させる)
		if (!_state.isAirborne && _state.wasOnSlope && !centerOnSlope && _state.riseSpeed > _state.takeoffMinRiseSpeed)
		{
			_state.isAirborne = true;
			_player.SetVerticalSpeed(_state.riseSpeed);
		}

		if (_state.isAirborne)
		{
			//	宙に浮いている間は車体の傾きを変えない(飛び出したときの姿勢のまま飛ぶ)
			//	落ちている最中に、真下の地面か坂の表面へ届いたら着地する
			const float verticalSpeed = _player.GetVerticalSpeed();
			if (verticalSpeed <= 0.0f && srt.pos.y <= centerHeight)
			{
				_camera.OnLanded(-verticalSpeed);
				srt.pos.y = centerHeight;
				_player.SetSRT(srt);
				_player.SetVerticalSpeed(0.0f);
				_state.isAirborne = false;
			}

			_state.riseSpeed = 0.0f;
			_state.wasCenterOnSlope = false;
			_state.wasOnSlope = false;
			return;
		}

		//	前端と後端の高さの差から、前後の傾き(ピッチ)の目標を決める
		//	登りは機首が上がる向き(rot.xはマイナスで機首が上がる)。坂の外では前後とも地面なので水平に戻る
		const float targetPitch = -std::atanf((frontHeight - rearHeight) / (_state.halfLength * 2.0f));
		srt.rot.x += (targetPitch - srt.rot.x) * _state.pitchRate;

		//	実際の傾きのまま、前端・後端・中心がどれも表面より下にならない一番低い高さを求める
		//	(傾きはなめらかに追従させているので、目標ではなく今の傾きで計算する)
		const float frontOffset = -std::tanf(srt.rot.x) * _state.halfLength;	//	中心から見た前端の高さ(機首が上がっていると正)
		const float floorY = std::fmax(centerHeight, std::fmax(frontHeight - frontOffset, rearHeight + frontOffset));

		if (onSlope)
		{
			//	表面に合わせる
			//	(高さの補正量の変化ではなく表面そのものの変化から求めるので、停止中や傾きの補正中に値が出ない)
			if (dt > 0.0f)
			{
				_state.riseSpeed = (centerOnSlope && _state.wasCenterOnSlope) ? (centerHeight - _state.prevCenterHeight) / dt : 0.0f;
			}
			srt.pos.y = floorY;
			_player.SetVerticalSpeed(0.0f);
		}
		else if (srt.pos.y <= floorY)
		{
			//	地面にめり込んだ(または傾きが残って前端・後端が埋まる)ので、持ち上げて縦の速度を止める
			srt.pos.y = floorY;
			_player.SetVerticalSpeed(0.0f);
		}

		_player.SetSRT(srt);

		_state.wasCenterOnSlope = centerOnSlope;
		_state.prevCenterHeight = centerHeight;
		_state.wasOnSlope = onSlope;
	}

	void ApplySpeedArea(GameObjects::Player& _player, const std::vector<GameObjects::SpeedArea*>& _speedAreas)
	{
		const System::Collision::BoundingSphere sphere = MakePlayerSphere(_player);

		float boostMultiplier = 1.0f;	//	範囲外に出たら1.0に戻す
		for (auto* pSpeedArea : _speedAreas)
		{
			if (System::Collision::CollisionSphereOBB(sphere, MakeBox(pSpeedArea->GetSRT())))
			{
				boostMultiplier = pSpeedArea->GetSpeedBoostMultiplier();
				break;
			}
		}
		_player.SetSpeedBoostMultiplier(boostMultiplier);
	}

	std::vector<GameObjects::Checkpoint*> FindTouchedCheckpoints(GameObjects::Player& _player,
		const std::vector<GameObjects::Checkpoint*>& _checkpoints)
	{
		const System::Collision::BoundingSphere sphere = MakePlayerSphere(_player);

		std::vector<GameObjects::Checkpoint*> touched;
		for (auto* pCheckpoint : _checkpoints)
		{
			if (System::Collision::CollisionSphereOBB(sphere, MakeBox(pCheckpoint->GetSRT())))
			{
				touched.push_back(pCheckpoint);
			}
		}
		return touched;
	}

	GameObjects::Gool* FindTouchedGool(GameObjects::Player& _player, const std::vector<GameObjects::Gool*>& _gools)
	{
		const System::Collision::BoundingBoxOBB playerBox = MakeBox(_player.GetSRT());
		for (auto* pGool : _gools)
		{
			if (System::Collision::CollisionOBB(playerBox, MakeBox(pGool->GetSRT())))
			{
				return pGool;
			}
		}
		return nullptr;
	}

	bool PushCameraOutOfTunnels(Camera& _camera, const std::vector<GameObjects::Tunnel*>& _tunnels, float _radius)
	{
		bool isHit = false;
		for (auto* pTunnel : _tunnels)
		{
			for (const SRT& plate : pTunnel->GetWallCollisionSRTs())
			{
				System::Collision::BoundingSphere sphere;
				sphere.center = _camera.GetPosition();
				sphere.radius = _radius;

				const System::Collision::BoundingBoxOBB box = MakeBox(plate);
				if (System::Collision::CollisionSphereOBB(sphere, box))
				{
					_camera.SetPosition(System::Collision::PushSphereOutOfOBB(sphere, box));
					isHit = true;
				}
			}
		}
		return isHit;
	}
}
