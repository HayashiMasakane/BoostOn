#pragma once
#include"System/GameObject.h"
#include<memory>
#include<string>
#include<vector>
#include"System/Cube.h"
#include"System/CommonTypes.h"
#include"System/CameraPosition.h"
#include"System/Model3D.h"
#include"System/Shader.h"



namespace GameObjects
{
	//	コーナーの内側などに手動で置く、カメラ専用のアンカー座標
	//	見た目は小さいCubeを目印として表示する。自分の座標を中心にした球の当たり判定を持つ
	//	次のポイント(別のCameraPointの名前)を持つ場合、自分は「レール」の一部として扱われる
	//	（始点→中間点→…→終点、と複数のCameraPointを鎖状につなぎ、直線で結ぶことで疑似的に曲線を作る）
	class CameraPoint :public System::GameObject::GameObject
	{
	private:

		std::unique_ptr<System::Primitive::Cube> m_cube;
		System::Model3D m_model3D;
        std::shared_ptr<Shader> m_modelShader;	//	ドローンの模型を描くシェーダ(指定しないと、直前に使ったシェーダで描かれてしまう)


		float m_hitRadius = 100.0f;			//	当たり判定として使う球の半径

		std::string m_nextPointName;		//	レールで次に繋がる、別のCameraPointの名前(空なら次無し＝単体アンカーか、レールの終点)

		std::string m_groupName;			//	所属するCameraPointGroupの名前(空なら無所属)。NextPointNameと同じ名前参照

		//	グループ内で、注視点をこのポイント寄り(プレイヤーとの間)に向ける対象にするか(既定はtrue)
		//	プレイヤーに一番近い所属ポイントが向け先になるので、始点と終点で別々に ON / OFF できる
		//	(カメラ調整の「Group Lookat」がOFFのときは、この値に関係なく向けない)
		bool m_isLookatTarget = true;


		//	登録したサブカメラの名前(空ならメインカメラ用)。名前があるポイントは、メインカメラには効かない
		std::string m_subCameraName;

		//	このポイントに触れている間だけ有効になるカメラ位置(ポイントの座標が基準。向きもポイントの向き)
		//	オフセット・ルック・優先度・切り替え時間は専用CSVに保存する。優先度は、車のカメラ位置(0)より高い1が既定
		System::CameraPosition m_cameraPosition;

		//	自分から次のポイントまでのレール区間で使う、実行時だけのカメラ位置(保存しない)。車の位置に応じて、シーンが毎フレーム値を渡す
		System::CameraPosition m_railPosition;

		//	描画する円錐(カメラの模型のテスト。カメラ位置の座標に置く)が向く先。Scene側が毎フレーム渡す(プレイヤーの位置)。渡されるまでは描かない
		Vector3 m_faceTarget = Vector3(0.0f, 0.0f, 0.0f);
		bool m_hasFaceTarget = false;


	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;
		void OnDebugDraw()override;
		void GetDebugUIs()override;

	public:
		//	専用設定(GetExtraValues)の中で、別のオブジェクトの名前が入る列の番号。名前を付け替えて生成するときに使う
		static constexpr size_t EXTRA_NEXT_POINT_NAME = 1;
		static constexpr size_t EXTRA_GROUP_NAME = 2;

		CameraPoint();

		std::string GetTypeName() const override;

		std::vector<std::string> GetExtraColumnNames() const override;
		std::vector<std::string> GetExtraValues() const override;
		void SetExtraValues(const std::vector<std::string>& _values) override;

		//	カメラ位置のオフセット座標(x=右、y=上、z=後ろ。このポイントの向き基準)。カメラ位置(CameraPosition)が持つ値
		const Vector3& GetCameraOffset() const { return m_cameraPosition.GetOffset(); }
		void SetCameraOffset(const Vector3& _offset) { m_cameraPosition.SetOffset(_offset); }

		//	グループ内の注視点を、このポイント寄りに向ける対象にするか
		bool IsLookatTarget() const { return m_isLookatTarget; }
		void SetLookatTarget(bool _isTarget) { m_isLookatTarget = _isTarget; }

		//	触れている間だけ、このポイントのカメラ位置の座標を有効にする(触れたかどうかはScene側で判定して渡す)
		void SetCameraPositionActive(bool _isActive) { m_cameraPosition.SetPositionEnabled(_isActive); }
		//	カメラ位置は、このポイントから見たローカル座標。返す前に、基準を今のポイントの位置・向きに合わせる
		System::CameraPosition& GetCameraPosition() { SyncCameraPosition(); return m_cameraPosition; }
		//	カメラ位置の基準を、今のポイントの位置・向きにする
		//	(OnUpdateはプレビュー中に呼ばれないので、使う所・描く所でも呼ぶ)
		void SyncCameraPosition() { m_cameraPosition.SetSRT(GetSRT()); }

		//	レール区間のカメラ位置を、今の位置へ置いて有効にする / 無効にする。切り替え時間は、このポイントのカメラ位置のものを使う
		void SetRailPosition(const Vector3& _eyeWorld);
		void ClearRailPosition();

		//	描画する円錐(カメラの模型のテスト)の頂点が向く座標を渡す。毎フレーム渡せば、常にその座標を向く
		void SetFaceTarget(const Vector3& _target) { m_faceTarget = _target; m_hasFaceTarget = true; }

		//	サブカメラ用のポイントか。車が球に入ると、そのサブカメラがこのポイントのカメラ位置へ切り替わる
		bool HasSubCamera() const { return !m_subCameraName.empty(); }
		const std::string& GetSubCameraName() const { return m_subCameraName; }
		//	サブカメラを置くワールド座標(このポイントのカメラ位置)
		Vector3 GetSubCameraEye()
		{
			return GetCameraPosition().GetCameraPosition();
		}

		float GetHitRadius() const { return m_hitRadius; }
		void SetHitRadius(float _radius) { m_hitRadius = _radius; }

		//	次のポイント(レールの続き)を持つかどうか
		bool HasNextPoint() const { return !m_nextPointName.empty(); }
		const std::string& GetNextPointName() const { return m_nextPointName; }
		void SetNextPointName(const std::string& _name) { m_nextPointName = _name; }

		//	所属するグループ(CameraPointGroupの名前)
		bool HasGroup() const { return !m_groupName.empty(); }
		const std::string& GetGroupName() const { return m_groupName; }
		void SetGroupName(const std::string& _name) { m_groupName = _name; }

		//	自分から、指定した次のポイントまでを直線で結んでレールとして描画する
		//	（次のポイントの名前解決はScene側の責務なので、呼び出し側で解決済みのポインタを渡すこと）
		void DrawRail(CameraPoint* _pNext);

		//	オフセットを足した位置(実際にカメラが通る位置)を結ぶレールを、中心のレールとは別に描画する(デバッグ表示)
		//	オフセットはプレイヤーの向き基準なので、ワールド座標に直したものを呼び出し側から渡す
		void DrawOffsetRail(CameraPoint* _pNext, const Vector3& _selfOffsetWorld, const Vector3& _nextOffsetWorld);
	};

}
