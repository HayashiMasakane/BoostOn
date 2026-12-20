#include "System/HumanDriver.h"
#include <algorithm>
#include <cfloat>
#include <cmath>

namespace System
{
	namespace
	{
		constexpr float PI = 3.14159265358979f;
		constexpr float PLAN_MIN_SPEED = 250.0f;	//	加速の途中でも足りなくならないよう、これより遅いとは見積もらない
		constexpr float LOST_DISTANCE = 130.0f;		//	覚えている角からの区間をこれ以上はなれたら、角を探し直す
		constexpr float SHIFT_MIN_WIDTH = 50.0f;	//	まっすぐな部分どうしが横にこれ以上ずれていたら、斜めの車線移動とみなす(道の幅は100)
		constexpr float MISS_MAX_OVERSHOOT = 200.0f;	//	失敗したドリフトで、壁に当たらないまま角をこれだけ過ぎたら解除する

		float WrapRadians(float _radians)
		{
			while (_radians > PI) { _radians -= PI * 2.0f; }
			while (_radians < -PI) { _radians += PI * 2.0f; }
			return _radians;
		}

		float YawOf(float _dx, float _dz)
		{
			return std::atan2(_dx, _dz);
		}

		//	点 _p から線分 _a-_b までの距離の2乗(XZ)
		float DistanceSqToSegment(const Vector3& _p, const Vector3& _a, const Vector3& _b)
		{
			const float dx = _b.x - _a.x;
			const float dz = _b.z - _a.z;
			const float lengthSq = dx * dx + dz * dz;
			const float rate = lengthSq < 1e-6f ? 0.0f : std::clamp(((_p.x - _a.x) * dx + (_p.z - _a.z) * dz) / lengthSq, 0.0f, 1.0f);
			const float ex = _a.x + dx * rate - _p.x;
			const float ez = _a.z + dz * rate - _p.z;
			return ex * ex + ez * ez;
		}

		//	道の線の中の、まっすぐ縦か横に進んでいる部分
		struct Run
		{
			bool isVertical = true;	//	Z方向に進むか
			float sign = 1.0f;		//	進む向き(+1か-1)
			float cross = 0.0f;		//	縦ならX、横ならZの位置
			Vector3 start;			//	この部分の始まり
			Vector3 end;			//	この部分の終わり
		};

		//	走る目印。道の始まり・曲がり角・道の終わり
		struct Waypoint
		{
			Vector3 pos;			//	目指す位置(ずらし曲がりやばらつきで、角からずれることがある)
			Vector3 corner;			//	角そのものの位置(同じ角かどうかを見分けるのに使う)
			Vector3 inDir;			//	角に入る向き
			Vector3 outDir;			//	角から出る向き
		};

		//	道の線(角を丸めた折れ線)から、縦横にまっすぐな部分を取り出し、その交点を角にする
		std::vector<Waypoint> FindCorners(const std::vector<Vector3>& _path)
		{
			std::vector<Run> runs;
			for (int i = 0; i + 1 < static_cast<int>(_path.size()); ++i)
			{
				const float dx = _path[i + 1].x - _path[i].x;
				const float dz = _path[i + 1].z - _path[i].z;
				const float length = std::sqrt(dx * dx + dz * dz);
				if (length < 0.5f)
				{
					continue;
				}

				Run run;
				if (std::abs(dx) < length * 0.03f)
				{
					run = { true, dz > 0.0f ? 1.0f : -1.0f, _path[i].x };
				}
				else if (std::abs(dz) < length * 0.03f)
				{
					run = { false, dx > 0.0f ? 1.0f : -1.0f, _path[i].z };
				}
				else
				{
					continue;	//	角の丸めの斜めの部分
				}

				run.start = _path[i];
				run.end = _path[i + 1];

				if (runs.empty() || runs.back().isVertical != run.isVertical || runs.back().sign != run.sign || std::abs(runs.back().cross - run.cross) > 2.0f)
				{
					runs.push_back(run);
				}
				else
				{
					runs.back().end = run.end;
				}
			}

			auto direction = [](const Run& _run)
			{
				return _run.isVertical ? Vector3(0.0f, 0.0f, _run.sign) : Vector3(_run.sign, 0.0f, 0.0f);
			};

			std::vector<Waypoint> corners;
			for (int i = 0; i + 1 < static_cast<int>(runs.size()); ++i)
			{
				const Run& a = runs[i];
				const Run& b = runs[i + 1];
				if (a.isVertical == b.isVertical)
				{
					//	同じ向きのまま横にずれる所は、斜めに車線を移っている。斜めに入る所と出る所の2つを角にする
					//	(角にしないと、ずれる手前の遠くから次の角へ一直線に向かい、壁を横切ろうとする)
					if (a.sign == b.sign && std::abs(a.cross - b.cross) > SHIFT_MIN_WIDTH)
					{
						Vector3 shiftDir = b.start - a.end;
						shiftDir.Normalize();
						corners.push_back({ a.end, a.end, direction(a), shiftDir });
						corners.push_back({ b.start, b.start, shiftDir, direction(b) });
					}
					continue;
				}
				const Vector3 pos = a.isVertical ? Vector3(a.cross, 0.0f, b.cross) : Vector3(b.cross, 0.0f, a.cross);
				corners.push_back({ pos, pos, direction(a), direction(b) });
			}
			return corners;
		}

		//	角の位置と _seed から決まる、-1〜1のばらつき(同じ角では、毎フレーム同じ値になる)
		float CornerNoise(const Vector3& _corner, unsigned int _seed)
		{
			unsigned int h = _seed;
			h ^= static_cast<unsigned int>(static_cast<int>(std::floor(_corner.x + 0.5f))) * 73856093u;
			h ^= static_cast<unsigned int>(static_cast<int>(std::floor(_corner.z + 0.5f))) * 19349663u;
			h ^= h >> 13;
			h *= 1274126177u;
			h ^= h >> 16;
			return static_cast<float>(h % 2001u) / 1000.0f - 1.0f;
		}

		std::vector<Waypoint> BuildWaypoints(const std::vector<Vector3>& _path, const HumanDriver::Params& _params, unsigned int _seed)
		{
			std::vector<Waypoint> corners = FindCorners(_path);

			//	曲がる位置を、角ごとに少し前後させる
			for (Waypoint& corner : corners)
			{
				corner.pos += corner.inDir * (CornerNoise(corner.corner, _seed) * _params.releaseJitter);
			}

			std::vector<Waypoint> result;
			result.push_back({ _path.front(), _path.front(), Vector3(), Vector3() });
			result.insert(result.end(), corners.begin(), corners.end());
			result.push_back({ _path.back(), _path.back(), Vector3(), Vector3() });
			return result;
		}
	}

	float HumanDriver::RandomRange(float _min, float _max)
	{
		return std::uniform_real_distribution<float>(_min, (std::max)(_min, _max))(m_random);
	}

	float HumanDriver::GetCrashRate() const
	{
		switch (m_skill)
		{
		case Skill::Beginner:	return m_params.beginnerCrashRate;
		case Skill::Normal:		return m_params.normalCrashRate;
		default:				return m_params.expertCrashRate;
		}
	}

	void HumanDriver::Reset()
	{
		m_seed = m_random();
		m_offset = 0.0f;
		m_offsetGoal = 0.0f;
		m_offsetTimer = 0.0f;
		m_steer = 0.0f;
		m_isDrifting = false;
		m_hasPassed = false;
		m_driftCount = 0;
		m_isMissing = false;
	}

	HumanDriver::Output HumanDriver::Update(float _deltaTime, const std::vector<std::vector<Vector3>>& _paths, const CarState& _car)
	{
		Output out;
		const Vector3& position = _car.position;

		//	一番近い道の線を選ぶ
		const std::vector<Vector3>* pPath = nullptr;
		float bestDistanceSq = FLT_MAX;
		for (const std::vector<Vector3>& path : _paths)
		{
			for (int i = 0; i + 1 < static_cast<int>(path.size()); ++i)
			{
				const float distanceSq = DistanceSqToSegment(position, path[i], path[i + 1]);
				if (distanceSq < bestDistanceSq)
				{
					bestDistanceSq = distanceSq;
					pPath = &path;
				}
			}
		}
		if (pPath == nullptr)
		{
			m_isDrifting = false;
			return out;
		}

		const std::vector<Waypoint> points = BuildWaypoints(*pPath, m_params, m_seed);
		const int last = static_cast<int>(points.size()) - 1;

		//	覚えている角が、今の線の何番目か(無ければ-1)
		auto findCorner = [&points, last](const Vector3& _corner)
		{
			for (int i = 1; i < last; ++i)
			{
				const float dx = points[i].corner.x - _corner.x;
				const float dz = points[i].corner.z - _corner.z;
				if (dx * dx + dz * dz < 4.0f)
				{
					return i;
				}
			}
			return -1;
		};

		//	次に目指す目印: ドリフト中はその角。それ以外は、最後に通り過ぎた角の次。覚えていない・見つからないときは、一番近い区間の先
		int next = -1;
		if (m_isDrifting)
		{
			next = findCorner(m_driftCorner);
			m_isDrifting = (next >= 0);
		}
		if (next < 0 && m_hasPassed)
		{
			const int passed = findCorner(m_passedCorner);
			if (passed >= 0 && DistanceSqToSegment(position, points[passed].pos, points[passed + 1].pos) <= LOST_DISTANCE * LOST_DISTANCE)
			{
				next = passed + 1;
			}
		}
		if (next < 0)
		{
			float nearestSq = FLT_MAX;
			for (int i = 0; i < last; ++i)
			{
				const float distanceSq = DistanceSqToSegment(position, points[i].pos, points[i + 1].pos);
				if (distanceSq < nearestSq)
				{
					nearestSq = distanceSq;
					next = i + 1;
				}
			}
		}

		const Waypoint& target = points[next];
		const Vector3 heading(std::sin(_car.yawRadians), 0.0f, std::cos(_car.yawRadians));
		Vector3 moveDir(_car.moveDirection.x, 0.0f, _car.moveDirection.z);
		if (moveDir.LengthSquared() < 1e-6f)
		{
			moveDir = heading;
		}
		moveDir.Normalize();

		const float frameTime = std::clamp(_deltaTime, 1.0f / 240.0f, 1.0f / 30.0f);
		const float step = (std::max)(_car.moveSpeed, PLAN_MIN_SPEED) * frameTime;	//	1フレームで進む距離の見積もり

		//	目印に着くまでの距離(進んでいる向きに測る)
		const Vector3 travelDir = m_isDrifting ? moveDir : heading;
		const float remaining = (target.pos.x - position.x) * travelDir.x + (target.pos.z - position.z) * travelDir.z;

		//	目印に着いた所から、次の目印へ向かう向き
		float exitYaw = _car.yawRadians;
		if (next < last)
		{
			const Vector3 reachPoint = position + travelDir * remaining;
			exitYaw = YawOf(points[next + 1].pos.x - reachPoint.x, points[next + 1].pos.z - reachPoint.z);
		}

		//	--- ドリフトの開始: 角のすぐ手前に来たときだけ(直線の途中ではドリフトしない) ---
		if (!m_isDrifting && next < last)
		{
			const float turn = std::abs(WrapRadians(exitYaw - _car.yawRadians));
			const float startDistance = m_params.driftStartDistance + CornerNoise(target.corner, m_seed + 1) * m_params.driftStartRandom;
			if (turn > m_params.driftAngleDegrees * PI / 180.0f && remaining <= startDistance)
			{
				m_isDrifting = true;
				m_driftCorner = target.corner;
				++m_driftCount;
				//	このドリフトを失敗するかは、始めるときに1回だけ決める
				m_isMissing = RandomRange(0.0f, 1.0f) < GetCrashRate();
			}
		}

		//	--- 目印に着いた: ドリフトを解除して(ここで進む向きが車体の向きになる)、次の目印へ ---
		//	失敗するドリフトは、角を過ぎても解除せずに滑り続け、壁に当たってから(当たらなければ行き過ぎてから)解除する
		const bool isSliding = m_isDrifting && m_isMissing
			&& !(remaining < 0.0f && _car.isHitWall) && remaining > -MISS_MAX_OVERSHOOT;
		if (next < last && remaining <= step * 0.5f && !isSliding)
		{
			m_isMissing = false;
			m_isDrifting = false;
			m_hasPassed = true;
			m_passedCorner = target.corner;
			m_steer = 0.0f;
			return out;
		}

		if (m_isDrifting)
		{
			//	角に着く少し前に回し終わるように、残りのフレームで割って、車体を出口の向きへ回す(回し終えたら、その向きを保つ)
			const float frames = (std::max)(remaining / step - m_params.driftFinishFrames, 1.0f);
			const float perFrame = WrapRadians(exitYaw - _car.yawRadians) / frames;
			float input = std::clamp(perFrame / (std::max)(_car.driftTurnPerFrame, 0.001f), -1.0f, 1.0f);
			if (std::abs(input) < 0.0001f)
			{
				input = 0.0001f;	//	0だと、Playerは前の目標の向きへ回り続けてしまう
			}
			m_steer = 0.0f;
			out.inputX = input;
			out.drift = true;
			return out;
		}

		//	--- 直線: 区間の線の少し先(左右にずらした所)へ向ける ---
		m_offsetTimer -= _deltaTime;
		if (m_offsetTimer <= 0.0f)
		{
			m_offsetGoal = RandomRange(-m_params.wanderWidth, m_params.wanderWidth);
			m_offsetTimer = RandomRange(0.6f, 1.8f);
		}
		m_offset += (m_offsetGoal - m_offset) * (std::min)(1.0f, _deltaTime * 2.0f);

		const Vector3& from = points[next - 1].pos;
		Vector3 along(target.pos.x - from.x, 0.0f, target.pos.z - from.z);
		const float length = along.Length();
		Vector3 aim = target.pos;
		if (length > 1e-3f)
		{
			along /= length;
			const float done = (position.x - from.x) * along.x + (position.z - from.z) * along.z;
			const float aimDistance = (std::max)(done, 0.0f) + m_params.lookAhead;
			if (aimDistance < length)
			{
				//	角のドリフトに入る手前では、ずれを無くして角をまっすぐ狙う
				const float fade = std::clamp((length - done - m_params.driftStartDistance - 100.0f) / 200.0f, 0.0f, 1.0f);
				aim = from + along * aimDistance;
				aim.x += along.z * m_offset * fade;	//	線の向きに対して右の方向は (z, -x)
				aim.z -= along.x * m_offset * fade;
			}
		}

		const float yawDiff = WrapRadians(YawOf(aim.x - position.x, aim.z - position.z) - _car.yawRadians);
		const float wanted = std::clamp(yawDiff / (m_params.steerAngleDegrees * PI / 180.0f), -1.0f, 1.0f);
		m_steer += (wanted - m_steer) * (std::min)(1.0f, _deltaTime / (std::max)(m_params.steerResponseSeconds, 0.001f));
		out.inputX = m_steer;
		return out;
	}
}
