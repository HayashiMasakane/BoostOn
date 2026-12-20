#pragma once
#include"System/GameObject.h"
#include"System/OffscreenSystem.h"
#include"System/Shader.h"
#include"System/VertexBuffer.h"
#include"System/IndexBuffer.h"
#include"System/CommonTypes.h"
#include<string>
#include<vector>

namespace GameObjects
{
	//	役割ごとのサブカメラの名前(モニターと CameraPoint が、この名前で指定する)
	inline constexpr const char* SUB_CAMERA_SURVEILLANCE = "Surveillance";	//	CameraPointで決めた位置から車を映す
	inline constexpr const char* SUB_CAMERA_LOOK_AHEAD = "LookAhead";		//	車の上から、先の道を見下ろす

	/// <summary>
	/// 渡された絵(オフスクリーン)を画面に映すモニター
	/// 位置・向きはSRTのpos・rot、画面の幅と高さはscaleのx・y。表は-Z側(rotが0のとき)
	/// </summary>
	class MonitorObject :public System::GameObject::GameObject
	{
	private:
		std::string m_cameraName = SUB_CAMERA_SURVEILLANCE;	//	映すサブカメラの名前(パターンCSVに保存する)
		bool m_isOn = true;									//	falseなら黒い画面にする

		//	映す絵。持ち主はシーンのサブカメラ(ここでは借りるだけ)
		const System::OffscreenSystem* m_pSource = nullptr;

		//	画面の板を描くためのシェーダーと頂点
		std::shared_ptr<Shader> m_shader;
		VertexBuffer<VERTEX_3D> m_vertexBuffer;
		IndexBuffer m_indexBuffer;

	private:
		//	大きさの初期値を決めて、板を作る
		void OnInit()override;
		//	借りている絵を手放す
		void OnUninit()override;
		//	モニターは動かないので、何もしない
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		//	板に絵を貼って描く
		void OnDraw()override;

	public:
		//	種類名("MonitorObject")
		std::string GetTypeName() const override;

		//	映す絵を指定する。nullptrなら真っ黒
		void SetSource(const System::OffscreenSystem* _pSource) { m_pSource = _pSource; }
		//	今映している絵。指定していなければnullptr
		const System::OffscreenSystem* GetSource() const { return m_pSource; }

		const std::string& GetCameraName() const { return m_cameraName; }
		//	画面の入り切り。切ると、絵が指定されていても黒になる
		void SetOn(bool _isOn) { m_isOn = _isOn; }

		//	パターンCSVに保存する専用設定(映すカメラの名前)
		std::vector<std::string> GetExtraColumnNames() const override { return { "CameraName" }; }
		std::vector<std::string> GetExtraValues() const override { return { m_cameraName }; }
		void SetExtraValues(const std::vector<std::string>& _values) override;

		//	Object Detailsに出す、映すカメラの選択欄
		bool HasTuning() const override { return true; }
		void DebugDrawTuningUI() override;
	};
}
