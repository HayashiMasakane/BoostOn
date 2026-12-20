#pragma once
#include "System/Cube.h"
#include "System/CommonTypes.h"
#include "System/Transform.h"
#include <memory>
#include <string>

class Camera;

namespace System
{
	/// <summary>
	/// カメラの位置を持つクラス(ゲームオブジェクトではなく、カメラまわりのシステム)
	///
	/// SetSRT で渡した位置が「カメラポジションの位置」、rot.y が向きの基準。
	/// カメラ自身の位置(オフセット)と見る場所(ルック)は、どちらもこの位置から見た座標(右・上・後ろ)で持ち、
	/// Apply でワールド座標にしてカメラへ渡す。
	/// 持ち主(シーンなど)がメンバとして持ち、必要なときに DebugDraw / DebugDrawTuningUI を呼ぶ。
	/// </summary>
	class CameraPosition
	{
	private:
		SRT m_srt;

		//	カメラ自身の位置(オフセット。x=右、y=上、z=後ろ。CameraPointと同じ向き)
		Vector3 m_offset = Vector3(0.0f, 0.0f, 0.0f);

		//	カメラの見る場所(ルック。座標の取り方はオフセットと同じ)
		Vector3 m_look = Vector3(0.0f, 0.0f, 0.0f);

		//	目印の見た目(最初に描くときに作る)
		std::unique_ptr<Primitive::Cube> m_cube;

		//	位置と注視点の有効(別々に切り替える)。無効にした側は、追従カメラの値を使う
		bool m_isPositionEnabled = true;
		bool m_isLookatEnabled = true;

		//	複数あるときに、どれを使うかの優先度(大きいほど優先)
		int m_priority = 0;

		//	このCameraPositionへ切り替わるのにかける時間(秒。0なら一瞬)。追従カメラの値へ戻るときにも使う
		float m_blendTime = 0.5f;

		//	保存・読み込みの結果(パネルに出す)
		std::string m_fileMessage;

		//	この位置から見た座標(右・上・後ろ)を、ワールド座標にする
		Vector3 ToWorld(const Vector3& _local) const;

	public:
		//	作ると CameraPositionManager に登録され、壊すと外れる。一覧がアドレスを持つので、コピーと移動はできない
		CameraPosition();
		~CameraPosition();
		CameraPosition(const CameraPosition&) = delete;
		CameraPosition& operator=(const CameraPosition&) = delete;

		void SetSRT(const SRT& _srt) { m_srt = _srt; }
		const SRT& GetSRT() const { return m_srt; }
		void SetOffset(const Vector3& _offset) { m_offset = _offset; }
		const Vector3& GetOffset() const { return m_offset; }
		void SetLook(const Vector3& _look) { m_look = _look; }
		const Vector3& GetLook() const { return m_look; }

		void SetPositionEnabled(bool _enabled) { m_isPositionEnabled = _enabled; }
		bool IsPositionEnabled() const { return m_isPositionEnabled; }
		void SetLookatEnabled(bool _enabled) { m_isLookatEnabled = _enabled; }
		bool IsLookatEnabled() const { return m_isLookatEnabled; }
		void SetPriority(int _priority) { m_priority = _priority; }
		int GetPriority() const { return m_priority; }
		void SetBlendTime(float _seconds) { m_blendTime = (_seconds > 0.0f) ? _seconds : 0.0f; }
		float GetBlendTime() const { return m_blendTime; }

		Vector3 GetCameraPosition() const;	//	カメラを置くワールド座標
		Vector3 GetLookatPosition() const;	//	注視点のワールド座標

		void Apply(Camera& _camera) const;	//	有効な側(位置・注視点)だけを、カメラに設定する

		//	ルックと有効の保存・読み込み(CSV)。読み込みは、ファイルが無ければ今の値のままでfalse
		static const char* GetDefaultPath() { return "Data/Camera/CameraPosition.csv"; }
		bool Save(const std::string& _path) const;
		bool Load(const std::string& _path);

		//	位置・ルック・カメラ(オフセット)を描く。_drawCameraはカメラがそこにないとき(プレビュー中など)にtrue
		void DebugDraw(bool _drawCamera);
		//	_isOwnedByObject: ゲームオブジェクトが持つもの用(オフセットも入力でき、有効の切り替えと保存・読み込みは出さない)
		void DebugDrawTuningUI(bool _isOwnedByObject = false);	//	ImGuiの調整欄(ウィンドウの中で呼ぶ)
	};
}
