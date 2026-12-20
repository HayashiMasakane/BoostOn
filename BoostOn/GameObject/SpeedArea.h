#pragma once
#include"System/GameObject.h"
#include<memory>
#include"System/Cube.h"


namespace GameObjects
{
	//	範囲内に入ったプレイヤーの速度を上げるブーストエリア
	//	当たり判定自体はScene側で行い、ここでは形状と倍率だけを持つ
	class SpeedArea :public System::GameObject::GameObject
	{
	private:

		std::unique_ptr<System::Primitive::Cube> m_cube;

		float m_speedBoostMultiplier = 1.5f;	//	範囲内にいる間、プレイヤーの速度にかける倍率


	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw() override;

	public:
		std::string GetTypeName() const override;

		void SetSpeedBoostMultiplier(float _multiplier);
		float GetSpeedBoostMultiplier()const;

	};



}
