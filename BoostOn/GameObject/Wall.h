#pragma once
#include"System/GameObject.h"
#include<memory>
#include"System/Cube.h"


namespace GameObjects
{
	class Wall :public System::GameObject::GameObject
	{
	private:


		std::unique_ptr<System::Primitive::Cube> m_cube;


	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;

	public:
		std::string GetTypeName() const override;

		bool CastsShadow() const override { return true; }
	};



}

