#pragma once
#include"System/GameObject.h"
#include<string>

namespace GameObjects
{
	//	中間ポイント
	//	パターンの中に置く、見えない当たり判定の箱。プレイヤーが触れると、これを含むパターンより前のパターンを全て消す
	//	(触れたかどうかの判定と、消す処理は、MapGenerator が行う。ここでは位置と大きさだけを持つ)
	//	  SRT.pos   : 中心
	//	  SRT.scale : 箱の大きさ(幅・高さ・奥行き)。パターンの横幅いっぱいに置くなら、幅をパターンの幅にする
	class MidPoint :public System::GameObject::GameObject
	{
	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;	//	当たり判定を、赤いワイヤーフレームで表示する

	public:
		std::string GetTypeName() const override;
	};
}
