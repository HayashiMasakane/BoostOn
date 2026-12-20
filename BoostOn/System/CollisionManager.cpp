#include"System/CollisionManager.h"
#include"System/BoxDrawer.h"
#include"System/SphereDrawer.h"
#include"System/Renderer.h"
#include<algorithm>
#include<cmath>
#include<iostream>

namespace System
{
	namespace Collision
	{
		namespace
		{
			//	複数の壁に押し出されても、めり込みが無くなるまで繰り返す最大回数
			constexpr int RESOLVE_MAX = 4;
			//	1回の判定の間にこれより長く動いたら、復帰などの瞬間移動とみなして、前の位置を使わない
			constexpr float WARP_DISTANCE = 100.0f;

			//	マネージャーが壊れた後は、解除しようとしない(終了時に、当たり判定のほうが後に壊れる場合)
			bool g_isManagerAlive = false;

			BoundingBoxOBB MakeBox(const SRT& _srt)
			{
				return SetOBB(_srt.rot, _srt.pos, _srt.scale.x, _srt.scale.y, _srt.scale.z);
			}
		}

		//	箱の3方向それぞれで「線が範囲内にある区間」を求め、すべてが重なる区間があれば当たり
		float LineBoxHitRatio(const BoundingBoxOBB& _box, const Vector3& _from, const Vector3& _to, float _margin)
		{
			const Vector3 line = _to - _from;
			const Vector3 toStart = _from - _box.worldcenter;
			const Vector3 axes[3] = { _box.axisX, _box.axisY, _box.axisZ };
			const float halves[3] = { _box.lengthx * 0.5f + _margin, _box.lengthy * 0.5f + _margin, _box.lengthz * 0.5f + _margin };

			float enter = 0.0f;
			float exit = 1.0f;
			for (int i = 0; i < 3; i++)
			{
				const float start = toStart.Dot(axes[i]);
				const float step = line.Dot(axes[i]);
				if (std::abs(step) < 0.000001f)
				{
					if (std::abs(start) > halves[i])
					{
						return 1.0f;
					}
					continue;
				}

				float t0 = (-halves[i] - start) / step;
				float t1 = (halves[i] - start) / step;
				if (t0 > t1)
				{
					std::swap(t0, t1);
				}
				enter = (std::max)(enter, t0);
				exit = (std::min)(exit, t1);
				if (enter > exit)
				{
					return 1.0f;
				}
			}
			return enter;
		}

		float CollisionManager::FindLineHitRatio(const Vector3& _from, const Vector3& _to, float _margin)
		{
			std::lock_guard<std::mutex> lock(m_mutex);

			float nearest = 1.0f;
			for (const Collider* collider : m_colliders)
			{
				if (collider->m_isEnabled && !collider->m_isMovable && collider->m_shape == ColliderShape::Box)
				{
					nearest = (std::min)(nearest, LineBoxHitRatio(MakeBox(collider->m_srt), _from, _to, _margin));
				}
			}
			return nearest;
		}

		void CollisionManager::DebugDraw()
		{
			std::lock_guard<std::mutex> lock(m_mutex);

			//	箱(壁)は、奥行きを付けて描く
			for (const Collider* collider : m_colliders)
			{
				if (collider->m_isEnabled && collider->m_shape == ColliderShape::Box)
				{
					BoxDrawerDrawCollision(collider->m_srt.GetMatrix());
				}
			}

			//	球(車体やボタン)は、モデルの内側にあるので、隠れないように手前へ描く
			Renderer::SetDepthEnable(false);
			for (const Collider* collider : m_colliders)
			{
				if (collider->m_isEnabled && collider->m_shape == ColliderShape::Sphere && collider->m_radius > 0.0f)
				{
					SphereDrawerDrawWire(collider->m_srt.pos, collider->m_radius, collider->m_debugColor);
				}
			}
			Renderer::SetDepthEnable(true);
		}

		Collider::Collider(const SRT& _srt, ColliderShape _shape, bool _isMovable)
			: m_srt(_srt), m_shape(_shape), m_isMovable(_isMovable)
		{
			CollisionManager::GetInstance().Add(this);
		}

		Collider::~Collider()
		{
			if (g_isManagerAlive)
			{
				CollisionManager::GetInstance().Remove(this);
			}
		}

		CollisionManager& CollisionManager::GetInstance()
		{
			static CollisionManager instance;
			return instance;
		}

		CollisionManager::~CollisionManager()
		{
			if (!m_colliders.empty())
			{
				std::cout << "CollisionManager: 解除されていない当たり判定が " << m_colliders.size() << " 個あります" << std::endl;
			}
			g_isManagerAlive = false;
		}

		void CollisionManager::Add(Collider* _collider)
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			g_isManagerAlive = true;
			m_colliders.push_back(_collider);
		}

		void CollisionManager::Remove(Collider* _collider)
		{
			std::lock_guard<std::mutex> lock(m_mutex);
			std::erase(m_colliders, _collider);
		}

		void CollisionManager::Resolve()
		{
			std::lock_guard<std::mutex> lock(m_mutex);

			//	動かない箱を、最初にまとめる
			std::vector<const SRT*> boxes;
			std::vector<Collider*> spheres;		//	動く球
			for (Collider* collider : m_colliders)
			{
				collider->m_isHit = false;
				collider->m_push = Vector3(0.0f, 0.0f, 0.0f);
				collider->m_hitNormals.clear();
				collider->m_contacts.clear();
				if (!collider->m_isEnabled)
				{
					continue;
				}
				if (!collider->m_isMovable && collider->m_shape == ColliderShape::Box)
				{
					boxes.push_back(&collider->m_srt);
				}
				if (collider->m_isMovable && collider->m_shape == ColliderShape::Sphere && collider->m_radius > 0.0f)
				{
					spheres.push_back(collider);
				}
			}

			for (Collider* sphere : spheres)
			{
				const Vector3 currentPos = sphere->m_srt.pos;
				if (!sphere->m_hasPrevPos || (currentPos - sphere->m_prevPos).Length() > WARP_DISTANCE)
				{
					sphere->m_prevPos = currentPos;
					sphere->m_hasPrevPos = true;
				}
				sphere->m_workPos = currentPos;
			}

			//	「調べる」と「引き離す」を1組にして、当たらなくなるまで最大RESOLVE_MAX回くり返す
			for (int loopCount = 0; loopCount < RESOLVE_MAX; loopCount++)
			{
				bool isAnyHit = false;
				for (Collider* sphere : spheres)
				{
					isAnyHit = DetectContacts(*sphere, boxes) || isAnyHit;
				}
				if (!isAnyHit)
				{
					break;
				}
				for (Collider* sphere : spheres)
				{
					Separate(*sphere);
				}
			}

			for (Collider* sphere : spheres)
			{
				//	くり返しても離れきれない(壁と壁に挟まれた)場合は、前の位置まで戻す
				if (sphere->m_isHit && DetectContacts(*sphere, boxes))
				{
					sphere->m_workPos = sphere->m_prevPos;
				}

				const Vector3 currentPos = sphere->m_srt.pos;
				if (sphere->m_isHit)
				{
					//	高さは地面・坂の処理に任せるので、水平方向だけ戻す
					sphere->m_push = Vector3(sphere->m_workPos.x - currentPos.x, 0.0f, sphere->m_workPos.z - currentPos.z);
				}
				sphere->m_prevPos = currentPos + sphere->m_push;
			}
		}

		//	(1) 調べる
		bool CollisionManager::DetectContacts(Collider& _sphere, const std::vector<const SRT*>& _boxes) const
		{
			_sphere.m_contacts.clear();

			const float radius = _sphere.m_radius;
			//	移動前(前回の補正後)の位置。壁のどちら側にいたかの基準にする
			const Vector3 basePos = _sphere.m_prevPos;
			const Vector3 pos = _sphere.m_workPos;

			BoundingSphere sphere;
			sphere.center = pos;
			sphere.radius = radius;

			//	指定した点が、_self 以外の壁の中にあるか(壁の面が、隣の壁にふさがれているかを調べる)
			const auto isInsideOtherWall = [&_boxes](const Vector3& _point, const SRT* _self)
			{
				BoundingSphere point;
				point.center = _point;
				point.radius = 0.01f;
				for (const SRT* other : _boxes)
				{
					if (other != _self && CollisionSphereOBB(point, MakeBox(*other)))
					{
						return true;
					}
				}
				return false;
			};

			for (const SRT* wall : _boxes)
			{
				//	壁の向き(回転だけの行列から、横(X)と前(Z)の軸を取り出す)
				SRT wallRotSRT = *wall;
				wallRotSRT.scale = Vector3(1.0f, 1.0f, 1.0f);
				Matrix4x4 wallRotMtx = wallRotSRT.GetMatrix();

				//	壁の面の向き: 壁の局所X軸・Z軸のうち、移動前の位置が壁から一番はなれている軸の面を使う
				//	(正方形のブロックでも、動く物がいる側の面を基準にするので、面に沿って滑れる)
				Vector3 axisX = wallRotMtx.Right();
				Vector3 axisZ = wallRotMtx.Forward();
				axisX.y = 0.0f;
				axisZ.y = 0.0f;
				if (axisX.LengthSquared() < 1e-6f || axisZ.LengthSquared() < 1e-6f)
				{
					continue;
				}
				axisX.Normalize();
				axisZ.Normalize();

				const Vector3 localBase = basePos - wall->pos;
				const float baseX = axisX.Dot(localBase);
				const float baseZ = axisZ.Dot(localBase);
				const float halfX = wall->scale.x * 0.5f;
				const float halfZ = wall->scale.z * 0.5f;
				const bool useX = (std::fabs(baseX) - halfX) >= (std::fabs(baseZ) - halfZ);

				//	使う面の法線(動く物がいる側へ向ける)と、壁の中心から面までの距離
				Vector3 normal = useX ? axisX : axisZ;
				const float halfThick = useX ? halfX : halfZ;
				if ((useX ? baseX : baseZ) < 0.0f)
				{
					normal = -normal;
				}

				//	壁の表面までの距離。半径以上はなれていれば、めり込んでいない
				float faceDist = normal.Dot(pos - wall->pos) - halfThick;
				if (faceDist >= radius)
				{
					continue;
				}

				//	壁の板(OBB)と球で、板の範囲内かどうかを確かめる(板の端より外を通るときは当たらない)
				if (!CollisionSphereOBB(sphere, MakeBox(*wall)))
				{
					continue;
				}

				//	壁の継ぎ目: 選んだ面が隣の壁にふさがれているなら(まっすぐ続く壁の、次の壁の端の面など)、そこには当たれないので、
				//	もう一方の面で判定し直す(そのままだと、壁沿いに走っているだけで後ろへ押し戻され、正面衝突になる)
				const float baseSide = useX ? baseZ : baseX;		//	もう一方の軸での、移動前の位置
				const float halfSide = useX ? halfZ : halfX;
				if (std::fabs(baseSide) > halfSide)					//	移動前の位置が、もう一方の面より外側にあるときだけ
				{
					Vector3 sideNormal = useX ? axisZ : axisX;
					if (baseSide < 0.0f)
					{
						sideNormal = -sideNormal;
					}

					//	選んだ面のすぐ外側で、動く物の側の角の近くの点
					const Vector3 probe = wall->pos + normal * (halfThick + 0.5f) + sideNormal * (std::max)(halfSide - 0.5f, 0.0f);
					if (isInsideOtherWall(probe, wall))
					{
						normal = sideNormal;
						faceDist = normal.Dot(pos - wall->pos) - halfSide;
						if (faceDist >= radius)
						{
							continue;
						}
					}
				}

				//	わずかに余分に離す。ちょうど半径の距離だと、計算の誤差で「まだ触れている」と判定され、壁に沿って滑れなくなるため
				_sphere.m_contacts.push_back({ normal, radius - faceDist + 0.01f });
			}

			//	当たった面の向きは、くり返しで消えないように、この回の分を足していく(死亡の判定に使う)
			for (const auto& contact : _sphere.m_contacts)
			{
				_sphere.m_hitNormals.push_back(contact.normal);
				_sphere.m_isHit = true;
			}
			return !_sphere.m_contacts.empty();
		}

		//	(2) 引き離す
		void CollisionManager::Separate(Collider& _sphere) const
		{
			//	深い面から順にまとめる
			std::sort(_sphere.m_contacts.begin(), _sphere.m_contacts.end(),
				[](const auto& _a, const auto& _b) { return _a.depth > _b.depth; });

			//	今までのベクトルで足りている分を内積で引き、足りない分だけを足す
			//	(同じ向きの壁が2枚なら二重に押さず、角なら両方を足す)
			Vector3 total(0.0f, 0.0f, 0.0f);
			for (const auto& contact : _sphere.m_contacts)
			{
				const float shortage = contact.depth - total.Dot(contact.normal);
				if (shortage > 0.0f)
				{
					total += contact.normal * shortage;
				}
			}
			_sphere.m_workPos += total;
		}
	}
}
