#pragma once
#include"System/GameObject.h"
#include<string>
#include"System/Cube.h"


namespace GameObjects
{
	/// <summary>
	/// あたるとリザルトシーンに移動するオブジェクトクラス
	/// </summary>
	class Gool :public System::GameObject::GameObject
	{
	private:
		System::Primitive::Cube m_cube;
		bool m_isDeletable = true;	//	プレビューモードで削除してよいか




	private:
		void OnInit()override;
		void OnUninit() override;
		void OnUpdate(const std::uint64_t& _deltaTime) override;
		void OnDraw() override;
		void OnDebugDraw() override;


	public:
		std::string GetTypeName() const override;

		//	削除してよいか。既定はtrue。シーンが生ポインタで持つ場合(GameStage01)だけ、SetDeletable(false)で削除できなくする
		bool IsDeletable() const override { return m_isDeletable; }
		void SetDeletable(bool _isDeletable) { m_isDeletable = _isDeletable; }


	};



}

