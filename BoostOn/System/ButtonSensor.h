#pragma once
#include"System/CollisionManager.h"

namespace System
{
	namespace Collision
	{
		/// <summary>
		/// ボタンのように、勢いよく押し込まれたことを調べる当たり判定
		/// 奥の「ボタン(●)」と、その手前で壁に当たる「先端(◯)」を持つ。◯はばねで元の位置に戻ろうとし、
		/// 壁に押された勢いで縮んで●に届くと、Updateがtrueを返す。壁のことは知らない(押し戻すのはCollisionManager)
		/// ◯のずれは持ち主を基準(前後・左右)に持つので、持ち主が加速しても曲がってもばねは伸びない
		/// </summary>
		class ButtonSensor
		{
		public:
			/// <summary>
			/// 持ち主が動いた後に毎フレーム呼ぶ
			/// </summary>
			/// <param name="_ownerPos">持ち主の位置</param>
			/// <param name="_ownerYaw">持ち主の向き(ラジアン)。この向きが「正面」</param>
			/// <param name="_ownerPush">このフレームに、持ち主の体が壁から押し戻された量</param>
			/// <param name="_ownerRadius">持ち主の体の当たり判定の半径(0以下なら調べない)</param>
			/// <param name="_triggerSpeed">この速さ以上で正面から当たると押される</param>
			/// <param name="_dt">デルタタイム(秒)</param>
			/// <returns>ボタンが押されたらtrue</returns>
			bool Update(const Vector3& _ownerPos, float _ownerYaw, const Vector3& _ownerPush,
				float _ownerRadius, float _triggerSpeed, float _dt);

			//	◯を元の位置に戻し、勢いを消す(死亡・リスポーンで呼ぶ)
			void Reset();

			ButtonSensor();

		private:
			static constexpr float TIP_DISTANCE = 10.0f;		//	持ち主の中心から◯の元の位置まで(前)
			static constexpr float BUTTON_DISTANCE = 0.0f;		//	持ち主の中心から●まで(前)
			static constexpr float TIP_RADIUS = 1.0f;			//	◯の半径
			static constexpr float BUTTON_RADIUS = 1.0f;		//	●の半径
			static constexpr float RETURN_DAMPING = 0.6f;		//	戻るときだけかける減衰(1で揺れずに戻る)
			static constexpr int SUB_STEPS = 8;					//	ばねの計算を1フレームで分ける回数(速いばねでも崩れないように)

			SRT m_tipSrt;										//	◯の位置(当たり判定が参照する)
			Collider m_tipCollider{ m_tipSrt, ColliderShape::Sphere, true };

			SRT m_buttonSrt;									//	●の位置
			//	●は動かない球として登録する(壁との判定はしない。表示のため)
			Collider m_buttonCollider{ m_buttonSrt, ColliderShape::Sphere, false };

			//	◯の元の位置からのずれと速さ。x=右、z=前(持ち主を基準にした向き)
			Vector3 m_offset;
			Vector3 m_velocity;
			Vector3 m_lastSpringMove;	//	前のフレームに、ばねで動いた量(壁を押した分を、勢いから除くため)

		};
	}
}
