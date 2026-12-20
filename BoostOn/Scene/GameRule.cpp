#include "Scene/GameRule.h"
#include "System/LoadFile.h"
#include "System/StringConverter.h"
#include <iostream>
#include <vector>

namespace Scenes
{
	bool GameRule::Load(const std::string& _path)
	{
		*this = GameRule();

		System::FileLoad::CSVReader csv;
		if (!csv.Load(_path))
		{
			std::cout << "GameRule: ルールのCSVが無いため既定値を使います: " << _path << std::endl;
			return false;
		}

		for (int rowNum = 1; rowNum < csv.RowCount(); rowNum++)
		{
			const std::vector<std::string>& row = csv.GetRow(rowNum);
			if (row.size() < 2)
			{
				continue;
			}

			const std::string& key = row[0];
			const std::string& value = row[1];

			//	値が数でない行は、知らせて飛ばす(その項目は初期値のまま)
			try
			{
				if (key == "MaxCrashCount")
				{
					maxCrashCount = System::Convert::String::ToInt(value);
				}
				else if (key == "TimeLimit")
				{
					timeLimit = System::Convert::String::ToFloat(value);
				}
				else if (key == "EndOnGoal")
				{
					isEndOnGoal = System::Convert::String::ToInt(value) != 0;
				}
				else if (key == "CrashResultDelay")
				{
					crashResultDelay = System::Convert::String::ToFloat(value);
				}
				else if (key == "GoalResultDelay")
				{
					goalResultDelay = System::Convert::String::ToFloat(value);
				}
				else if (key == "DeathHitSpeed")
				{
					deathHitSpeed = System::Convert::String::ToFloat(value);
				}
				else if (key == "DriftEndStopDuration")
				{
					driftEndStopDuration = System::Convert::String::ToFloat(value);
				}
				else if (key == "WallDeathFrontOnly")
				{
					isWallDeathFrontOnly = System::Convert::String::ToInt(value) != 0;
				}
				else if (key == "FrontBlockedDeath")
				{
					isFrontBlockedDeath = System::Convert::String::ToInt(value) != 0;
				}
				else if (key == "FrontBlockedDistance")
				{
					frontBlockedDistance = System::Convert::String::ToFloat(value);
				}
				else if (key == "FrontBlockedRadius")
				{
					frontBlockedRadius = System::Convert::String::ToFloat(value);
				}
				else if (key == "FrontBlockedTime")
				{
					frontBlockedTime = System::Convert::String::ToFloat(value);
				}
				else if (key == "FrontBlockedMaxSpeed")
				{
					frontBlockedMaxSpeed = System::Convert::String::ToFloat(value);
				}
				else if (key == "WallHeadOnAngle")
				{
					wallHeadOnAngle = System::Convert::String::ToFloat(value);
				}
				else
				{
					std::cout << "GameRule: 知らない項目名です: " << key << std::endl;
				}
			}
			catch (...)
			{
				std::cout << "GameRule: " << key << " の値が数ではありません: " << value << std::endl;
			}
		}

		std::cout << "GameRule: MaxCrashCount = " << maxCrashCount << ", TimeLimit = " << timeLimit
			<< ", EndOnGoal = " << (isEndOnGoal ? 1 : 0) << std::endl;
		return true;
	}

	bool GameRule::Save(const std::string& _path) const
	{
		System::FileLoad::CSVReader csv;
		csv.AddRow({ "Key", "Value" });
		csv.AddRow({ "MaxCrashCount", std::to_string(maxCrashCount) });
		csv.AddRow({ "TimeLimit", std::to_string(timeLimit) });
		csv.AddRow({ "EndOnGoal", isEndOnGoal ? "1" : "0" });
		csv.AddRow({ "CrashResultDelay", std::to_string(crashResultDelay) });
		csv.AddRow({ "GoalResultDelay", std::to_string(goalResultDelay) });
		csv.AddRow({ "DeathHitSpeed", std::to_string(deathHitSpeed) });
		csv.AddRow({ "DriftEndStopDuration", std::to_string(driftEndStopDuration) });
		csv.AddRow({ "WallDeathFrontOnly", isWallDeathFrontOnly ? "1" : "0" });
		csv.AddRow({ "WallHeadOnAngle", std::to_string(wallHeadOnAngle) });
		csv.AddRow({ "FrontBlockedDeath", isFrontBlockedDeath ? "1" : "0" });
		csv.AddRow({ "FrontBlockedDistance", std::to_string(frontBlockedDistance) });
		csv.AddRow({ "FrontBlockedRadius", std::to_string(frontBlockedRadius) });
		csv.AddRow({ "FrontBlockedTime", std::to_string(frontBlockedTime) });
		csv.AddRow({ "FrontBlockedMaxSpeed", std::to_string(frontBlockedMaxSpeed) });
		return csv.Save(_path);
	}
}
