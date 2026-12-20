#pragma once
#include <vector>

namespace System
{
	class CameraPosition;

	/// <summary>
	/// 今ある CameraPosition の一覧。CameraPosition が作られると自動で登録し、壊されると外れる
	/// どれを使うかは、有効なものの中で優先度(GetPriority)が一番高いもの(同じなら先に登録したもの)。
	/// 位置と注視点は別々に選ぶので、ある CameraPosition の位置と、別の CameraPosition の注視点を組み合わせられる
	/// </summary>
	class CameraPositionManager
	{
	private:
		std::vector<CameraPosition*> m_list;	//	持ち主ではない(持ち主はゲームオブジェクト)

		CameraPositionManager() = default;

	public:
		CameraPositionManager(const CameraPositionManager&) = delete;
		CameraPositionManager& operator=(const CameraPositionManager&) = delete;

		static CameraPositionManager& GetInstance();

		//	CameraPosition のコンストラクタ・デストラクタが呼ぶ
		void Add(CameraPosition* _pPosition);
		void Remove(CameraPosition* _pPosition);

		//	位置・注視点に使うもの(有効なものが無ければ nullptr)
		const CameraPosition* FindPosition() const;
		const CameraPosition* FindLookat() const;
	};
}
