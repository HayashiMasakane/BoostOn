#include "System/EffectSettings.h"
#include "System/LoadFile.h"
#include "System/StringConverter.h"
#include "System/DebugUI.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <format>
#include <fstream>
#include <iostream>

namespace System
{
	namespace Effect
	{
		namespace
		{
			const char* const UTF8_BOM = "\xEF\xBB\xBF";
		}

		int EffectSettings::GetComponentCount(Kind _kind)
		{
			switch (_kind)
			{
			case Kind::Color3:
			case Kind::Vector3:
				return 3;
			case Kind::Color4:
				return 4;
			default:
				return 1;
			}
		}

		std::string EffectSettings::GetRowName(const Item& _item, int _component)
		{
			switch (_item.kind)
			{
			case Kind::Color3:
			case Kind::Color4:
				return _item.name + "RGBA"[_component];
			case Kind::Vector3:
				return _item.name + "XYZ"[_component];
			default:
				return _item.name;
			}
		}

		float EffectSettings::GetValue(const Item& _item, int _component)
		{
			return _item.pInt ? static_cast<float>(*_item.pInt) : _item.pFloat[_component];
		}

		void EffectSettings::SetValue(Item& _item, int _component, float _value)
		{
			if (_item.pInt)
			{
				*_item.pInt = static_cast<int>(std::lround(_value));
			}
			else
			{
				_item.pFloat[_component] = _value;
			}
		}

		void EffectSettings::AddItem(Item _item)
		{
			for (int i = 0; i < GetComponentCount(_item.kind); ++i)
			{
				_item.defaults[i] = GetValue(_item, i);
			}
			m_items.push_back(std::move(_item));
		}

		void EffectSettings::Add(const std::string& _name, float& _value, float _min, float _max)
		{
			AddItem({ _name, Kind::Float, &_value, nullptr, _min, _max });
		}

		void EffectSettings::Add(const std::string& _name, int& _value, int _min, int _max)
		{
			AddItem({ _name, Kind::Int, nullptr, &_value, static_cast<float>(_min), static_cast<float>(_max) });
		}

		void EffectSettings::AddColor(const std::string& _name, Color& _value)
		{
			AddItem({ _name, Kind::Color4, &_value.x, nullptr, 0.0f, 1.0f });
		}

		void EffectSettings::AddColorRGB(const std::string& _name, Vector3& _value)
		{
			AddItem({ _name, Kind::Color3, &_value.x, nullptr, 0.0f, 1.0f });
		}

		void EffectSettings::AddVector(const std::string& _name, Vector3& _value, float _min, float _max)
		{
			AddItem({ _name, Kind::Vector3, &_value.x, nullptr, _min, _max });
		}

		EffectSettings::Item* EffectSettings::FindRow(const std::string& _rowName, int& _component)
		{
			for (Item& item : m_items)
			{
				for (int i = 0; i < GetComponentCount(item.kind); ++i)
				{
					if (GetRowName(item, i) == _rowName)
					{
						_component = i;
						return &item;
					}
				}
			}
			return nullptr;
		}

		void EffectSettings::ResetToDefaults()
		{
			for (Item& item : m_items)
			{
				for (int i = 0; i < GetComponentCount(item.kind); ++i)
				{
					SetValue(item, i, item.defaults[i]);
				}
			}
		}

		bool EffectSettings::Load(const std::string& _path, int& _warningCount)
		{
			_warningCount = 0;
			ResetToDefaults();	//	CSVに無い項目は、初期値になる

			System::FileLoad::CSVReader csv;
			if (!csv.Load(_path))
			{
				return false;
			}

			//	0行目は見出し
			for (int row = 1; row < csv.RowCount(); ++row)
			{
				const std::vector<std::string>& cells = csv.GetRow(row);
				if (cells.empty() || cells[0].empty())
				{
					continue;
				}

				int component = 0;
				Item* pItem = FindRow(cells[0], component);
				if (!pItem)
				{
					std::cout << _path << ": 知らない項目名です: " << cells[0] << std::endl;
					++_warningCount;
					continue;
				}

				pItem->descriptions[component] = (cells.size() >= 3) ? cells[2] : std::string();

				float value = 0.0f;
				bool isNumber = true;
				try
				{
					value = System::Convert::String::ToFloat((cells.size() >= 2) ? cells[1] : std::string());
					isNumber = std::isfinite(value);
				}
				catch (...)
				{
					isNumber = false;
				}
				if (!isNumber)
				{
					std::cout << _path << ": " << cells[0] << " の値が数ではないため、初期値を使います" << std::endl;
					++_warningCount;
					continue;
				}

				const float clamped = std::clamp(value, pItem->min, pItem->max);
				if (clamped != value)
				{
					std::cout << _path << ": " << cells[0] << " は " << pItem->min << " ～ " << pItem->max << " の範囲です。"
						<< value << " を " << clamped << " にします" << std::endl;
					++_warningCount;
				}
				SetValue(*pItem, component, clamped);
			}

			return true;
		}

		bool EffectSettings::Save(const std::string& _path) const
		{
			//	書き出す行の名前と値
			std::vector<std::pair<std::string, std::string>> values;
			for (const Item& item : m_items)
			{
				for (int i = 0; i < GetComponentCount(item.kind); ++i)
				{
					const std::string value = item.pInt ? std::format("{}", *item.pInt) : std::format("{}", item.pFloat[i]);
					values.emplace_back(GetRowName(item, i), value);
				}
			}
			std::vector<bool> isWritten(values.size(), false);

			//	今あるファイルは、Valueの列だけを差し替える
			std::vector<std::string> lines;
			{
				std::ifstream input(_path, std::ios::binary);
				std::string line;
				while (std::getline(input, line))
				{
					if (!line.empty() && line.back() == '\r')
					{
						line.pop_back();
					}

					const size_t first = line.find(',');
					const std::string name = line.substr(0, first);
					for (size_t i = 0; i < values.size(); ++i)
					{
						if (values[i].first == name)
						{
							const size_t second = (first == std::string::npos) ? std::string::npos : line.find(',', first + 1);
							const std::string rest = (second == std::string::npos) ? std::string(",") : line.substr(second);
							line = name + "," + values[i].second + rest;
							isWritten[i] = true;
							break;
						}
					}
					lines.push_back(line);
				}
			}

			if (lines.empty())
			{
				lines.push_back(std::string(UTF8_BOM) + "Name,Value,Description");
			}
			for (size_t i = 0; i < values.size(); ++i)
			{
				if (!isWritten[i])
				{
					lines.push_back(values[i].first + "," + values[i].second + ",");
				}
			}

			std::error_code error;
			std::filesystem::create_directories(std::filesystem::path(_path).parent_path(), error);

			std::ofstream output(_path, std::ios::binary | std::ios::trunc);
			for (const std::string& line : lines)
			{
				output << line << "\r\n";
			}
			output.close();

			return !output.fail();	//	Excelで開いたままなどで書けないと失敗する
		}

		bool EffectSettings::DebugDraw()
		{
			bool isChanged = false;

			for (Item& item : m_items)
			{
				const char* label = item.name.c_str();
				const float speed = (item.max - item.min) / 500.0f;	//	ドラッグ1ピクセルで変わる量

				switch (item.kind)
				{
				case Kind::Float:
					isChanged |= ImGui::DragFloat(label, item.pFloat, speed, item.min, item.max, "%.3f", ImGuiSliderFlags_AlwaysClamp);
					break;
				case Kind::Int:
					isChanged |= ImGui::DragInt(label, item.pInt, 0.25f, static_cast<int>(item.min), static_cast<int>(item.max), "%d", ImGuiSliderFlags_AlwaysClamp);
					break;
				case Kind::Color3:
					isChanged |= ImGui::ColorEdit3(label, item.pFloat);
					break;
				case Kind::Color4:
					isChanged |= ImGui::ColorEdit4(label, item.pFloat);
					break;
				case Kind::Vector3:
					isChanged |= ImGui::DragFloat3(label, item.pFloat, speed, item.min, item.max, "%.3f", ImGuiSliderFlags_AlwaysClamp);
					break;
				}

				if (!item.descriptions[0].empty() && ImGui::IsItemHovered())
				{
					ImGui::SetTooltip("%s", item.descriptions[0].c_str());
				}
			}

			return isChanged;
		}
	}
}
