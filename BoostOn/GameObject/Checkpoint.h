#pragma once
#include"System/GameObject.h"
#include<string>

//	見た目は持たない(当たり判定の箱だけ)。Debug Drawがオンのときだけ、赤いワイヤーフレームで表示する


namespace GameObjects
{
	//	チェックポイント
	//	プレイヤーが触れると、その位置・向きが「リスポーン地点」としてプレイヤーに登録される(触れたかどうかの判定はScene側で行う)
	//	  SRT.pos     : 箱の中心(リスポーンするXZ座標。高さはプレイヤーが触れたときの高さを使う)
	//	  SRT.rot.y   : リスポーン後にプレイヤーが向く向き(ラジアン。0で+Z方向)
	//	  SRT.scale   : 触れたと判定する箱の大きさ(幅・高さ・奥行き)
	class Checkpoint :public System::GameObject::GameObject
	{
	private:
		bool m_isActivated = false;	//	プレイヤーが一度でも触れたか
		bool m_hasRespawnPosition = false;				//	箱の中心とは別の、戻る位置を決めてあるか
		Vector3 m_respawnPosition = Vector3(0.0f, 0.0f, 0.0f);	//	その位置

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;

	public:
		std::string GetTypeName() const override;

		void SetActivated(bool _activated);
		bool IsActivated()const;

		//	リスポーン後にプレイヤーが向く向き(ラジアン)
		float GetRespawnYaw();

		//	戻る位置を、箱の中心とは別に決める(自動生成のチェックポイントは、箱が列の幅いっぱいで、戻る位置は道の上にする)
		void SetRespawnPosition(const Vector3& _pos);
		//	戻る位置(決めていなければ箱の中心)
		Vector3 GetRespawnPosition();
	};
}
