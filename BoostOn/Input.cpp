#include "Input.h"

namespace System::UI
{
	void Input::Select()
	{
		if (m_isSelected)
		{
			return;
		}
		m_isSelected = true;
		OnSelected();
	}

	void Input::Deselect()
	{
		if (!m_isSelected)
		{
			return;
		}
		m_isSelected = false;
		OnDeselected();
	}

	void Input::Decide()
	{
		if (!m_isEnabled)
		{
			return;
		}
		OnDecided();
	}
}
