#include"System/StageFile.h"
#include"System/GameObjectManager.h"
#include"System/GameObject.h"
#include"System/LoadFile.h"
#include<algorithm>
#include<filesystem>
#include<map>
#include<set>

namespace System::StageFile
{
	namespace
	{
		//	共通CSVのパスと型名から、専用CSVのパスを作る(例: A/Stage.csv + CameraPoint -> A/Stage_CameraPoint.csv)
		std::string MakeExtraPath(const std::string& _path, const std::string& _typeName)
		{
			std::filesystem::path base(_path);
			return (base.parent_path() / (base.stem().string() + "_" + _typeName + ".csv")).generic_string();
		}
	}

	/// <summary>
	/// 今存在する全オブジェクトを共通CSVへ書き出し、専用設定を持つ種類は専用CSVも書き出す
	/// </summary>
	/// <param name="_gameObjectManager">書き出すオブジェクトを持つマネージャー</param>
	/// <param name="_path">共通CSVのパス</param>
	/// <returns>共通CSVの書き出しに成功したらtrue</returns>
	bool Save(GameObject::GameObjectManager& _gameObjectManager, const std::string& _path)
	{
		FileLoad::CSVReader commonCSV;
		commonCSV.AddRow({ "ObjectId", "Type", "PosX", "PosY", "PosZ", "RotX", "RotY", "RotZ", "ScaleX", "ScaleY", "ScaleZ" });

		//	専用設定を持つ種類ごとに、そのオブジェクト名を集める
		std::map<std::string, std::vector<std::string>> extraNamesByType;

		std::vector<std::string> names = _gameObjectManager.GetAllNames();
		std::sort(names.begin(), names.end());

		for (auto& name : names)
		{
			//	自動生成のオブジェクトは毎回作り直せるので保存しない(読み込み後の再生成で名前がぶつかるのを防ぐ)
			if (GameObject::GameObjectManager::IsAutoName(name))
			{
				continue;
			}

			GameObject::GameObject* pObject = _gameObjectManager.GetGameObjectBase(name);
			if (!pObject)
			{
				continue;
			}

			SRT srt = pObject->GetSRT();
			commonCSV.AddRow({
				name,
				pObject->GetTypeName(),
				std::to_string(srt.pos.x), std::to_string(srt.pos.y), std::to_string(srt.pos.z),
				std::to_string(srt.rot.x), std::to_string(srt.rot.y), std::to_string(srt.rot.z),
				std::to_string(srt.scale.x), std::to_string(srt.scale.y), std::to_string(srt.scale.z)
				});

			if (!pObject->GetExtraColumnNames().empty())
			{
				extraNamesByType[pObject->GetTypeName()].push_back(name);
			}
		}

		bool isSaved = commonCSV.Save(_path);

		//	専用CSV(種類ごと)
		for (auto& [typeName, objectNames] : extraNamesByType)
		{
			FileLoad::CSVReader extraCSV;

			std::vector<std::string> header = { "ObjectId" };
			std::vector<std::string> columnNames = _gameObjectManager.GetGameObjectBase(objectNames[0])->GetExtraColumnNames();
			header.insert(header.end(), columnNames.begin(), columnNames.end());
			extraCSV.AddRow(header);

			for (auto& name : objectNames)
			{
				std::vector<std::string> row = { name };
				std::vector<std::string> values = _gameObjectManager.GetGameObjectBase(name)->GetExtraValues();
				row.insert(row.end(), values.begin(), values.end());
				extraCSV.AddRow(row);
			}

			extraCSV.Save(MakeExtraPath(_path, typeName));
		}

		return isSaved;
	}

	/// <summary>
	/// 生成済みのオブジェクトへ、専用CSVの値をObjectIdで照合して反映する
	/// </summary>
	/// <param name="_gameObjectManager">反映先のオブジェクトを持つマネージャー</param>
	/// <param name="_path">共通CSVのパス(専用CSVはここから作る)</param>
	void LoadExtraSettings(GameObject::GameObjectManager& _gameObjectManager, const std::string& _path)
	{
		std::map<std::string, FileLoad::CSVReader> loadedTables;	//	種類ごとに一度だけ読み込む
		std::set<std::string> missingTypes;						//	専用CSVが無かった種類

		for (auto& name : _gameObjectManager.GetAllNames())
		{
			GameObject::GameObject* pObject = _gameObjectManager.GetGameObjectBase(name);
			if (!pObject)
			{
				continue;
			}

			std::vector<std::string> columnNames = pObject->GetExtraColumnNames();
			if (columnNames.empty())
			{
				continue;
			}

			std::string typeName = pObject->GetTypeName();
			if (missingTypes.contains(typeName))
			{
				continue;
			}

			if (!loadedTables.contains(typeName))
			{
				if (!loadedTables[typeName].Load(MakeExtraPath(_path, typeName)))
				{
					loadedTables.erase(typeName);
					missingTypes.insert(typeName);
					continue;
				}
			}

			FileLoad::CSVReader& table = loadedTables[typeName];
			if (table.RowCount() < 1)
			{
				continue;
			}

			//	ヘッダーの列名から、専用設定の各列が何列目にあるかを調べる(列の並びが変わっても読めるようにする)
			std::vector<std::string> header = table.GetRow(0);

			for (int rowIndex = 1; rowIndex < table.RowCount(); rowIndex++)
			{
				std::vector<std::string>& row = table.GetRow(rowIndex);
				if (row.empty() || row[0] != name)
				{
					continue;
				}

				//	CSVReaderは行末の空欄を読み飛ばすので、足りない分は空文字として渡す
				std::vector<std::string> values;
				for (auto& columnName : columnNames)
				{
					auto it = std::find(header.begin(), header.end(), columnName);
					size_t columnIndex = static_cast<size_t>(it - header.begin());
					values.push_back((it != header.end() && columnIndex < row.size()) ? row[columnIndex] : "");
				}

				pObject->SetExtraValues(values);
				break;
			}
		}
	}
}
