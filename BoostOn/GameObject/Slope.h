#pragma once
#include"System/GameObject.h"


namespace GameObjects
{
	//	プレイヤーが登れる坂
	//	形は1x1x1のくさび(Z-側が低く、Z+側が高い)。大きさ・向きはSRTで決める
	//	  SRT.scale : x=幅 / y=高さ / z=長さ
	//	  SRT.pos   : 中心。底面を地面(y=0)に置くならpos.y = scale.y / 2
	//	  SRT.rot.y : 登る向き(0のとき+Z方向へ登る)
	class Slope :public System::GameObject::GameObject
	{
	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;	//	当たり判定(坂の表面と、側面・奥の垂直な面の範囲)を赤いワイヤーフレームで表示する

	public:
		std::string GetTypeName() const override;

		bool CastsShadow() const override { return true; }

		/// <summary>
		/// ワールド座標の(x,z)の真下/真上にある坂の表面の情報を取得する
		/// </summary>
		/// <param name="_worldPos">調べるワールド座標(yは坂の底より下かどうかの判定にだけ使う)</param>
		/// <param name="_outHeight">表面のワールド座標でのy</param>
		/// <param name="_outNormal">表面のワールド座標での法線(上向き)</param>
		/// <returns>坂の範囲内ならtrue</returns>
		bool GetSurface(const Vector3& _worldPos, float& _outHeight, Vector3& _outNormal);

		/// <summary>
		/// ワールド座標が、坂の横幅の範囲内(登る向きと直角な方向)にあるかを調べる。長さ・高さは見ない
		/// </summary>
		bool IsWithinWidth(const Vector3& _worldPos);	};

}
