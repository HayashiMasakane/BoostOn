#pragma once
#include<mutex>
#include<vector>
#include"System/Transform.h"
#include"System/Collision.h"

namespace System
{
	namespace Collision
	{
		//	当たり判定の形
		enum class ColliderShape
		{
			Sphere,		//	球(中心は持ち主の位置。大きさは半径で指定する)
			Box,		//	箱(持ち主の位置・回転・大きさをそのまま使う)
		};

		//	線が箱に最初に当たる位置の割合を返す(0〜1。当たらなければ1)。箱は各方向に _margin だけ太らせる
		float LineBoxHitRatio(const BoundingBoxOBB& _box, const Vector3& _from, const Vector3& _to, float _margin);

		/// <summary>
		/// 当たり判定1つ分。作るとCollisionManagerに登録し、壊すと解除する
		/// 持つのは自分の形と判定の結果だけで、当たった相手は持たない
		/// </summary>
		class Collider
		{
		public:
			//	_srt は持ち主の位置・回転・大きさ(当たり判定より長く残るものを渡すこと)
			Collider(const SRT& _srt, ColliderShape _shape, bool _isMovable);
			~Collider();
			//	登録しているのは自分のアドレスなので、コピーできないようにする
			Collider(const Collider&) = delete;
			Collider& operator=(const Collider&) = delete;

			//	falseなら判定しない(壁としても、動く物としても)
			void SetEnabled(bool _isEnabled) { m_isEnabled = _isEnabled; if (!_isEnabled) { m_hasPrevPos = false; } }

			//	球の半径。0以下なら判定しない
			void SetRadius(float _radius) { m_radius = _radius; }

			//	表示するときの球の色(箱は、いつも同じ色)
			void SetDebugColor(const Color& _color) { m_debugColor = _color; }

			//	ここから下は、直近の判定の結果
			bool IsHit() const { return m_isHit; }
			const Vector3& GetPush() const { return m_push; }							//	どの方向に、どれだけ戻すか
			const std::vector<Vector3>& GetHitNormals() const { return m_hitNormals; }	//	当たった面の向き(水平・自分のいる側向き)

		private:
			friend class CollisionManager;

			const SRT& m_srt;
			const ColliderShape m_shape;
			const bool m_isMovable;			//	押し戻して動かしてよいか
			float m_radius = 0.0f;
			bool m_isEnabled = true;
			Color m_debugColor = Color(0.0f, 1.0f, 0.3f, 1.0f);

			//	当たった面1つ分。面の向きに深さを掛けたものが、離れるためのベクトルになる
			struct Contact
			{
				Vector3 normal;		//	面の向き(水平・自分のいる側向き)
				float depth;		//	離れるのに必要な距離
			};
			std::vector<Contact> m_contacts;	//	DetectContactsが書き、Separateが読む(くり返しのたびに作り直す)
			Vector3 m_workPos;					//	引き離している途中の位置

			bool m_hasPrevPos = false;
			Vector3 m_prevPos;				//	前回の判定で押し戻した後の位置(壁のどちら側にいたかの基準)

			bool m_isHit = false;
			Vector3 m_push;
			std::vector<Vector3> m_hitNormals;
		};

		/// <summary>
		/// 登録された当たり判定をまとめて調べ、動く物の当たり判定に結果を書き込む
		/// 今は「動く球」と「動かない箱」の組み合わせだけを調べる
		/// </summary>
		class CollisionManager
		{
		public:
			static CollisionManager& GetInstance();

			//	すべて調べて結果を書き換える(基底シーンがUpdateの最初に呼ぶ)
			void Resolve();

			//	_from から _to へ引いた線が、動かない箱に最初に当たる位置の割合を返す(0〜1。当たらなければ1)
			//	箱は各方向に _margin だけ太らせて調べる。呼んだ時点の位置で調べるので、結果は遅れない(カメラ用)
			float FindLineHitRatio(const Vector3& _from, const Vector3& _to, float _margin);

			//	登録されている当たり判定をすべて描く(基底シーンが「Debug Draw」のときに呼ぶ)
			void DebugDraw();

		private:
			friend class Collider;

			CollisionManager() = default;
			~CollisionManager();

			void Add(Collider* _collider);
			void Remove(Collider* _collider);
			//	(1) 調べる: 今の位置で当たっている面を探し、m_contactsに書く。当たっていればtrue。位置は動かさない
			bool DetectContacts(Collider& _sphere, const std::vector<const SRT*>& _boxes) const;
			//	(2) 引き離す: 見つかった面の分だけ、動く物の位置(m_workPos)を動かす
			void Separate(Collider& _sphere) const;

			std::vector<Collider*> m_colliders;
			std::mutex m_mutex;			//	次のシーンは別のスレッドで読み込むので、登録と判定が重ならないようにする
		};
	}
}
