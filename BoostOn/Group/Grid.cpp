#include "Group/Grid.h"
#include "System/InputManager.h"
#include <Windows.h>

namespace UIGroups
{
	void Grid::OnInit()
	{

	}

	void Grid::OnUninit()
	{
		Clear();
	}

	/// <summary>
	/// 並べ直し、キー入力で選択を移す。その後、保存しているUIを更新する
	/// </summary>
	void Grid::OnUpdate(const std::uint64_t& _deltaTime)
	{
		//	グリッドのSRT(中心位置)が変えられても追従できるよう、毎フレーム並べ直す
		Relayout();

		System::Input::KeyboardInput& keyboard = System::Input::InputManager::GetInstance().GetKeyBoradInput();

		if (keyboard.GetKeyTrigger('A'))
		{
			MoveSelection(true, -1);
		}
		if (keyboard.GetKeyTrigger('D'))
		{
			MoveSelection(true, +1);
		}
		if (keyboard.GetKeyTrigger('W'))
		{
			MoveSelection(false, -1);
		}
		if (keyboard.GetKeyTrigger('S'))
		{
			MoveSelection(false, +1);
		}

		for (auto& item : m_items)
		{
			item->Update(_deltaTime);
		}
	}

	void Grid::OnDraw()
	{
		for (auto& item : m_items)
		{
			item->Draw();
		}
	}

	/// <summary>
	/// 追加した順に、左上から右へ並べる。格子全体の中心が、グリッド自身のposになる
	/// </summary>
	void Grid::Relayout()
	{
		const int count = GetCount();
		if (count == 0)
		{
			return;
		}

		const int rows = (count + m_columns - 1) / m_columns;
		const float totalWidth = m_columns * m_cellSize.x + (m_columns - 1) * m_spacing.x;
		const float totalHeight = rows * m_cellSize.y + (rows - 1) * m_spacing.y;
		const SRT gridSrt = GetSRT();

		for (int i = 0; i < count; ++i)
		{
			const int row = i / m_columns;
			const int column = i % m_columns;

			SRT srt = m_items[i]->GetSRT();
			srt.pos.x = gridSrt.pos.x - totalWidth * 0.5f + m_cellSize.x * 0.5f + column * (m_cellSize.x + m_spacing.x);
			srt.pos.y = gridSrt.pos.y - totalHeight * 0.5f + m_cellSize.y * 0.5f + row * (m_cellSize.y + m_spacing.y);
			srt.pos.z = 0.0f;
			srt.scale.x = m_cellSize.x;
			srt.scale.y = m_cellSize.y;
			m_items[i]->SetSRT(srt);
		}
	}

	/// <summary>
	/// 選択中のUIが並んでいる「行」(横)または「列」(縦)の中だけで、選択を移す
	/// その行・列に実在するマスだけを並べて、前後に進める
	/// </summary>
	void Grid::MoveSelection(bool _isHorizontal, int _step)
	{
		const int count = GetCount();
		if (count == 0 || m_selectedIndex < 0)
		{
			return;
		}

		//	選択中のUIと同じ行(横移動)または列(縦移動)にある、実在するマスの番号を順に集める
		std::vector<int> line;
		if (_isHorizontal)
		{
			const int row = m_selectedIndex / m_columns;
			for (int column = 0; column < m_columns; ++column)
			{
				const int index = row * m_columns + column;
				if (index < count)
				{
					line.push_back(index);
				}
			}
		}
		else
		{
			const int column = m_selectedIndex % m_columns;
			for (int index = column; index < count; index += m_columns)
			{
				line.push_back(index);
			}
		}

		//	集めた並びの中での、今の位置
		int linePos = 0;
		for (int i = 0; i < static_cast<int>(line.size()); ++i)
		{
			if (line[i] == m_selectedIndex)
			{
				linePos = i;
				break;
			}
		}

		const int lineSize = static_cast<int>(line.size());
		for (int k = 1; k <= lineSize; ++k)
		{
			int next = linePos + _step * k;

			if (m_isLoop)
			{
				next = ((next % lineSize) + lineSize) % lineSize;
			}
			else if (next < 0 || next >= lineSize)
			{
				return;		//	端で止まる
			}

			//	無効なUIは飛ばして、有効なUIを探す
			if (m_items[line[next]]->IsEnabled())
			{
				Select(line[next]);
				return;
			}
		}
	}

	void Grid::Select(int _index)
	{
		if (_index < 0 || _index >= GetCount() || !m_items[_index]->IsEnabled())
		{
			return;
		}

		if (m_selectedIndex >= 0 && m_selectedIndex != _index)
		{
			m_items[m_selectedIndex]->Deselect();
		}
		m_selectedIndex = _index;
		m_items[m_selectedIndex]->Select();
	}

	void Grid::Clear()
	{
		for (auto& item : m_items)
		{
			item->Uninit();
		}
		m_items.clear();
		m_names.clear();
		m_selectedIndex = -1;
	}

	/// <summary>
	/// 名前から、追加した順の番号を調べる(見つからなければ-1)
	/// </summary>
	int Grid::FindIndex(const std::string& _name) const
	{
		for (size_t i = 0; i < m_names.size(); ++i)
		{
			if (m_names[i] == _name)
			{
				return static_cast<int>(i);
			}
		}
		return -1;
	}

	/// <summary>
	/// 選択中のUIの名前を返す。何も選ばれていなければ空文字
	/// </summary>
	const std::string& Grid::GetSelectedName() const
	{
		static const std::string noName;
		if (m_selectedIndex < 0 || m_selectedIndex >= static_cast<int>(m_names.size()))
		{
			return noName;
		}
		return m_names[m_selectedIndex];
	}

	System::UI::Input* Grid::GetSelected()
	{
		if (m_selectedIndex < 0 || m_selectedIndex >= GetCount())
		{
			return nullptr;
		}
		return m_items[m_selectedIndex].get();
	}
}
