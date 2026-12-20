#pragma once
#include"System/GameObject.h"
#include<memory>
#include"System/Cube.h"
#include"System/CommonTypes.h"


namespace GameObjects
{
	//	複数のCameraPointをまとめる、Box形状の当たり判定
	//	プレイヤーがこのBoxに入っている間、所属するCameraPointのうち一番近い1つへカメラの注視点を向ける
	//	また、所属するCameraPointの球の中での、カメラの向きの追従の速さを、グループごとに持てる(m_pointTurnSpeed)
	//	所属はCameraPoint側が持つ(GroupNameでこのグループの名前を指す)ので、ここはポイントの一覧を持たない
	//	マネージャーではなく、形状・「点が中にあるか」の判定・グループ専用の値だけを持つ。注視点の切り替えはScene側の責務
	class CameraPointGroup :public System::GameObject::GameObject
	{
	private:

		std::unique_ptr<System::Primitive::Cube> m_cube;

		//	このグループに所属するCameraPointの球の中にいるとき、カメラの向きがプレイヤーを追いかける速さ(案1の「Point turn speed」)
		//	0以下なら、カメラ調整タブの共通値を使う。グループごとに速さを変えたいときだけ設定する
		float m_pointTurnSpeed = 0.0f;

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;

	public:
		std::string GetTypeName() const override;

		//	種類ごとの専用設定(CSVへ保存・読み込みする値)
		std::vector<std::string> GetExtraColumnNames() const override;
		std::vector<std::string> GetExtraValues() const override;
		void SetExtraValues(const std::vector<std::string>& _values) override;

		//	所属ポイントの球の中での、カメラの向きの追従の速さ(0以下なら共通値を使う)
		float GetPointTurnSpeed() const { return m_pointTurnSpeed; }
		bool HasPointTurnSpeed() const { return m_pointTurnSpeed > 0.0f; }
		void SetPointTurnSpeed(float _speed) { m_pointTurnSpeed = _speed; }

		//	指定した座標が、このグループのBoxの中にあるか
		bool Contains(const Vector3& _pos);
	};

}
