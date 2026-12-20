#include "System/RouteFile.h"
#include "System/LoadFile.h"
#include "System/StringConverter.h"
#include "System/Constants.h"
#include <algorithm>
#include <cmath>
#include <filesystem>

namespace System
{
	namespace RouteFile
	{
		namespace
		{
			constexpr const char* TYPE_POINT = "Point";
			constexpr const char* TYPE_LOOP = "Loop";

			std::string Cell(const std::vector<std::string>& _row, size_t _index)
			{
				return _index < _row.size() ? _row[_index] : std::string();
			}

			float ToFloatOr(const std::string& _s, float _default)
			{
				try { return Convert::String::ToFloat(_s); }
				catch (...) { return _default; }
			}

			//	2点間の方向(Y軸回転・度。0度が +Z 方向)
			float DirectionDegrees(const Point& _from, const Point& _to)
			{
				const float dx = _to.x - _from.x;
				const float dz = _to.z - _from.z;
				return std::atan2(dx, dz) * RAD_TO_DEG;
			}
		}

		float ResolveYawDegrees(const Route& _route, int _index)
		{
			const int count = static_cast<int>(_route.points.size());
			if (_index < 0 || _index >= count)
			{
				return 0.0f;
			}

			const Point& point = _route.points[_index];
			if (point.useYaw)
			{
				return point.yawDegrees;
			}

			if (_index + 1 < count)
			{
				return DirectionDegrees(point, _route.points[_index + 1]);
			}
			if (_route.isLoop && count >= 2)
			{
				return DirectionDegrees(point, _route.points[0]);
			}
			if (count >= 2)
			{
				return DirectionDegrees(_route.points[_index - 1], point);	//	最後の点は、直前の区間と同じ向き
			}
			return 0.0f;
		}

		bool Save(const Route& _route, const std::string& _path)
		{
			std::error_code ec;
			const std::filesystem::path parent = std::filesystem::path(_path).parent_path();
			if (!parent.empty())
			{
				std::filesystem::create_directories(parent, ec);
			}

			FileLoad::CSVReader csv;
			csv.AddRow({ "Type", "Index", "PosX", "PosZ", "Speed", "YawDeg", "UseYaw", "Drift" });
			csv.AddRow({ TYPE_LOOP, "", _route.isLoop ? "1" : "0", "0", "0", "0", "0", "0" });

			int index = 0;
			for (const Point& point : _route.points)
			{
				csv.AddRow({
					TYPE_POINT,
					std::to_string(index++),
					std::to_string(point.x),
					std::to_string(point.z),
					std::to_string(point.speed),
					std::to_string(point.yawDegrees),
					point.useYaw ? "1" : "0",
					point.drift ? "1" : "0" });
			}

			return csv.Save(_path);
		}

		bool Load(const std::string& _path, Route& _out)
		{
			FileLoad::CSVReader csv;
			if (!csv.Load(_path))
			{
				return false;
			}

			Route route;
			for (int rowNum = 1; rowNum < csv.RowCount(); rowNum++)
			{
				const std::vector<std::string>& row = csv.GetRow(rowNum);
				const std::string type = Cell(row, 0);

				if (type == TYPE_LOOP)
				{
					route.isLoop = ToFloatOr(Cell(row, 2), 0.0f) > 0.5f;
				}
				else if (type == TYPE_POINT)
				{
					Point point;
					point.x = ToFloatOr(Cell(row, 2), 0.0f);
					point.z = ToFloatOr(Cell(row, 3), 0.0f);
					point.speed = std::clamp(ToFloatOr(Cell(row, 4), DEFAULT_SPEED), MIN_SPEED, MAX_SPEED);
					point.yawDegrees = ToFloatOr(Cell(row, 5), 0.0f);
					point.useYaw = ToFloatOr(Cell(row, 6), 0.0f) > 0.5f;
					point.drift = ToFloatOr(Cell(row, 7), 0.0f) > 0.5f;
					route.points.push_back(point);
				}
			}

			_out = std::move(route);
			return true;
		}

		std::vector<std::string> ListFiles()
		{
			std::vector<std::string> names;

			std::error_code ec;
			if (!std::filesystem::is_directory(ROUTE_DIRECTORY, ec))
			{
				return names;
			}

			for (const auto& entry : std::filesystem::directory_iterator(ROUTE_DIRECTORY, ec))
			{
				if (entry.is_regular_file() && entry.path().extension() == ".csv")
				{
					names.push_back(entry.path().filename().string());
				}
			}

			std::sort(names.begin(), names.end());
			return names;
		}
	}
}
