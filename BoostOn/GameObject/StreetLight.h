#pragma once
#include"System/GameObject.h"
#include<string>
#include"System/Model3D.h"

namespace GameObjects
{
	/// <summary>
	/// 街灯ゲームオブジェクト
	/// </summary>
	class StreetLight :public System::GameObject::GameObject
	{
	private:
		//	描画モデル
		System::Model3D m_model3D;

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
