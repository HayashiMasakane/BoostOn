#include "System/PatternFile.h"
#include "System/LoadFile.h"
#include "System/StringConverter.h"
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <iostream>

namespace System
{
	namespace PatternFile
	{
		namespace
		{
			//	CSVの種類名(特別な行)
			constexpr const char* TYPE_PATTERN = "Pattern";
			constexpr const char* TYPE_START = "Start";
			constexpr const char* TYPE_GOAL = "Goal";
				constexpr const char* TYPE_START_LEGACY = "Entrance";	//	古いCSVでの、Startの名前(読み込みだけ対応)
				constexpr const char* TYPE_GOAL_LEGACY = "Exit";		//	古いCSVでの、Goalの名前(読み込みだけ対応)

			//	行の _index 番目の列を取り出す。列が足りなければ空文字
			std::string Cell(const std::vector<std::string>& _row, size_t _index)
			{
				return _index < _row.size() ? _row[_index] : std::string();
			}

			//	文字列を数値にする。空文字や数値でなければ _default
			int ToIntOr(const std::string& _s, int _default)
			{
				try { return Convert::String::ToInt(_s); }
				catch (...) { return _default; }
			}

			//	文字列を実数にする。空文字や数値でなければ _default
			float ToFloatOr(const std::string& _s, float _default)
			{
				try { return Convert::String::ToFloat(_s); }
				catch (...) { return _default; }
			}

			//	オブジェクトの Lane・Row の書き出し。ずれが無ければ整数のまま、あれば小数で書く
			std::string CellValue(int _cell, float _shift)
			{
				return _shift == 0.0f ? std::to_string(_cell) : std::to_string(static_cast<float>(_cell) + _shift);
			}
		}

		/// <summary>
		/// パターンをCSVへ書き出す(同名ファイルがあれば上書き)
		/// </summary>
		bool Save(const Pattern& _pattern, const std::string& _path)
		{
			//	保存先のフォルダが無ければ作る
			std::error_code ec;
			const std::filesystem::path parent = std::filesystem::path(_path).parent_path();
			if (!parent.empty())
			{
				std::filesystem::create_directories(parent, ec);
			}

			FileLoad::CSVReader csv;
			csv.AddRow({ "Type", "ObjectId", "Lane", "Row", "PosY", "RotY", "ScaleX", "ScaleY", "ScaleZ" });

			//	1行目: Start、2行目: Goal(スタートとゴールのマス)
			csv.AddRow({ TYPE_START, "", std::to_string(_pattern.start.lane), std::to_string(_pattern.start.row),
				"0", "0", "1", "1", "1" });
			csv.AddRow({ TYPE_GOAL, "", std::to_string(_pattern.goal.lane), std::to_string(_pattern.goal.row),
				"0", "0", "1", "1", "1" });

			//	Pattern行: Lane=レーン数, Row=行数, ScaleX=マスの大きさ
			csv.AddRow({ TYPE_PATTERN, "", std::to_string(_pattern.laneCount), std::to_string(_pattern.rowCount),
					"0", "0", std::to_string(_pattern.cellSize), "0", "0" });

				//	2つ目以降のスタート(スタートを複数持つパターンだけ)
				for (const CellPoint& extra : _pattern.extraStarts)
				{
					csv.AddRow({ TYPE_START, "", std::to_string(extra.lane), std::to_string(extra.row),
						"0", "0", "1", "1", "1" });
				}

			for (const Object& object : _pattern.objects)
			{
				std::vector<std::string> row = {
					object.type,
					object.id,
					CellValue(object.cell.lane, object.laneShift),
					CellValue(object.cell.row, object.rowShift),
					std::to_string(object.posY),
					std::to_string(object.rotYDegrees),
					std::to_string(object.scale.x),
					std::to_string(object.scale.y),
					std::to_string(object.scale.z) };
				row.insert(row.end(), object.extraValues.begin(), object.extraValues.end());	//	種類ごとの専用設定
				csv.AddRow(row);
			}

			return csv.Save(_path);
		}

		/// <summary>
		/// CSVからパターンを読み込む
		/// Pattern・Start・Goal の行が揃っていなければ失敗にする(つなぎ位置が決まらないため)
		/// </summary>
		bool Load(const std::string& _path, Pattern& _out)
		{
			FileLoad::CSVReader csv;
			if (!csv.Load(_path))
			{
				return false;
			}

			Pattern pattern;
			pattern.objects.clear();
			bool hasPattern = false;
			bool hasStart = false;
			bool hasGoal = false;

			//	0行目は見出し
			for (int rowNum = 1; rowNum < csv.RowCount(); rowNum++)
			{
				const std::vector<std::string>& row = csv.GetRow(rowNum);
				const std::string type = Cell(row, 0);
				if (type.empty())
				{
					continue;
				}

				const int lane = ToIntOr(Cell(row, 2), 0);
				const int rowIndex = ToIntOr(Cell(row, 3), 0);

				if (type == TYPE_PATTERN)
				{
					pattern.laneCount = lane;
					pattern.rowCount = rowIndex;
					pattern.cellSize = ToIntOr(Cell(row, 6), pattern.cellSize);
					hasPattern = true;
				}
				else if (type == TYPE_START || type == TYPE_START_LEGACY)
				{
					//	最初のStartが代表のスタート。2つ目以降は追加のスタート
					if (hasStart)
					{
						pattern.extraStarts.push_back({ lane, rowIndex });
					}
					else
					{
						pattern.start = { lane, rowIndex };
						hasStart = true;
					}
				}
				else if (type == TYPE_GOAL || type == TYPE_GOAL_LEGACY)
				{
					pattern.goal = { lane, rowIndex };
					hasGoal = true;
				}
				else
				{
					Object object;
					object.type = type;
					object.id = Cell(row, 1);
					//	Lane・Row は小数も書ける。一番近いマスと、そのマスの中央からのずれに分ける
					const float laneValue = ToFloatOr(Cell(row, 2), 0.0f);
					const float rowValue = ToFloatOr(Cell(row, 3), 0.0f);
					object.cell = { static_cast<int>(std::floor(laneValue + 0.5f)), static_cast<int>(std::floor(rowValue + 0.5f)) };
					object.laneShift = laneValue - static_cast<float>(object.cell.lane);
					object.rowShift = rowValue - static_cast<float>(object.cell.row);
					object.posY = ToFloatOr(Cell(row, 4), 0.0f);
					object.rotYDegrees = ToFloatOr(Cell(row, 5), 0.0f);
					object.scale.x = ToFloatOr(Cell(row, 6), 1.0f);
					object.scale.y = ToFloatOr(Cell(row, 7), 1.0f);
					object.scale.z = ToFloatOr(Cell(row, 8), 1.0f);
					for (size_t i = 9; i < row.size(); ++i)	//	種類ごとの専用設定
					{
						object.extraValues.push_back(row[i]);
					}
					pattern.objects.push_back(object);
				}
			}

			if (!hasPattern || !hasStart || !hasGoal)
			{
				std::cout << "PatternFile::Load(): " << _path << " にPattern/Start/Goalの行が足りません。" << std::endl;
				return false;
			}

			_out = std::move(pattern);
			return true;
		}

		/// <summary>
		/// PATTERN_DIRECTORY にある .csv のファイル名を、名前順で返す
		/// </summary>
		std::vector<std::string> ListFiles()
		{
			std::vector<std::string> names;

			std::error_code ec;
			if (!std::filesystem::is_directory(PATTERN_DIRECTORY, ec))
			{
				return names;
			}

			for (const auto& entry : std::filesystem::directory_iterator(PATTERN_DIRECTORY, ec))
			{
				if (entry.is_regular_file() && entry.path().extension() == ".csv" &&
					entry.path().filename() != PATTERN_LIST_FILE_NAME)
				{
					names.push_back(entry.path().filename().string());
				}
			}

			std::sort(names.begin(), names.end());
			return names;
		}
	}
}
