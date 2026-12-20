#pragma once
#include"System/GameObject.h"
#include<string>
#include<memory>
#include<array>
#include"System/Tunnel.h"
#include"System/Cube.h"


namespace GameObjects
{
	class Tunnel :public System::GameObject::GameObject
	{
	private:


		std::unique_ptr<System::Primitive::Tunnel> m_pTunnel;

		//	当たり判定用（左の壁・右の壁・天井）。見た目のトンネルメッシュとは別に、
		//	OBBで近似した3枚のキューブとして持たせておく
		std::unique_ptr<System::Primitive::Cube> m_pWallLeft;
		std::unique_ptr<System::Primitive::Cube> m_pWallRight;
		std::unique_ptr<System::Primitive::Cube> m_pCeiling;

		//	上の3つのキューブが使う姿勢情報。OnUpdate()で毎フレーム計算し直す
		SRT m_wallLeftSRT;
		SRT m_wallRightSRT;
		SRT m_ceilingSRT;


	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;

		//	トンネルの現在のSRTから、左の壁・右の壁・天井のSRTを計算してメンバーへ書き込む
		//	（トンネルの姿勢に合わせて、ワールドの上方向に一番近い局所軸を天井、
		//	もう一方の局所軸を左右として使う）
		void UpdateWallCollisionSRTs();

	public:
		//	左の壁・右の壁・天井の当たり判定用SRTを取得する
		std::array<SRT, 3> GetWallCollisionSRTs() const;

		std::string GetTypeName() const override;


	};



}

