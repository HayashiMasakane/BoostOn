#include "System/CameraPositionManager.h"
#include "System/CameraPosition.h"
#include <algorithm>

namespace System
{
	CameraPositionManager& CameraPositionManager::GetInstance()
	{
		//	終了時に、残っているオブジェクトが外れに来ても安全なように、わざと破棄しない
		static CameraPositionManager* s_pInstance = new CameraPositionManager();
		return *s_pInstance;
	}

	void CameraPositionManager::Add(CameraPosition* _pPosition)
	{
		m_list.push_back(_pPosition);
	}

	void CameraPositionManager::Remove(CameraPosition* _pPosition)
	{
		m_list.erase(std::remove(m_list.begin(), m_list.end(), _pPosition), m_list.end());
	}

	const CameraPosition* CameraPositionManager::FindPosition() const
	{
		const CameraPosition* pFound = nullptr;
		for (const CameraPosition* p : m_list)
		{
			if (p->IsPositionEnabled() && (pFound == nullptr || p->GetPriority() > pFound->GetPriority()))
			{
				pFound = p;
			}
		}
		return pFound;
	}

	const CameraPosition* CameraPositionManager::FindLookat() const
	{
		const CameraPosition* pFound = nullptr;
		for (const CameraPosition* p : m_list)
		{
			if (p->IsLookatEnabled() && (pFound == nullptr || p->GetPriority() > pFound->GetPriority()))
			{
				pFound = p;
			}
		}
		return pFound;
	}
}
