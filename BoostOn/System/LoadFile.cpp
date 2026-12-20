#include"System/LoadFile.h"
#include<fstream>
#include<sstream>
#include<iostream>

namespace System::FileLoad
{

	/// <summary>
	/// 指定されたパスのCSVファイルを読み込む
	/// 各行をカンマで分割したトークンの配列としてインスタンス に格納します。
	/// </summary>
	/// <param name="_path">読み込むCSVファイルのパス。</param>
	/// <returns>読み込みに成功した場合は true。ファイルを開けない場合は false を返します。</returns>
	bool CSVReader::Load(const std::string& _path)
	{
		std::string line;
		std::ifstream file(_path);


		//	引数のファイルがあるかを確認する
		if (!file.is_open())
		{
			std::cout << "CSVReader::Load()で指定されたファイル:" << _path << "はありません。" << std::endl;
			return false;
		}

		//	メンバ変数をクリア
		m_table.clear();



		//	読み込み処理
		//	行を読みこみ、その列を全てよみ終わったら次の行に行くを繰り返す
		while (std::getline(file, line))
		{
			//	BOM除去（EF BB BF）
			if (line.size() >= 3 &&
				(unsigned char)line[0] == 0xEF &&
				(unsigned char)line[1] == 0xBB &&
				(unsigned char)line[2] == 0xBF)
			{
				line.erase(0, 3);
			}

			std::vector<std::string> tokens;
			std::stringstream ss(line);
			std::string item;

			while (std::getline(ss, item, ','))
			{
				tokens.push_back(item);
			}
			m_table.push_back(tokens);
		}

		return true;
	}

	void CSVReader::AddRow(const std::vector<std::string>& _row)
	{
		m_table.push_back(_row);
	}

	bool CSVReader::Save(const std::string& _path) const
	{
		std::ofstream file(_path);
		if (!file.is_open())
		{
			std::cout << "CSVReader::Save()" << _path << " を開けません" << std::endl;
			return false;
		}

		for (const auto& row : m_table)
		{
			for (size_t i = 0; i < row.size(); i++)
			{
				file << row[i];
				if (i + 1 < row.size())
				{
					file << ",";
				}
			}
			file << "\n";
		}

		return true;
	}

	///// <summary>
	///// メンバ変数の値を変更する
	///// </summary>
	///// <param name="_row">どの列を書き換えるか</param>
	///// <param name="_newRow">変更したい値</param>
	//void CSVReader::SetRow(int _row, const std::vector<std::string>& _newRow)
	//{
	//	if (_row < m_table.size())
	//	{
	//		m_table[_row] = _newRow;
	//	}
	//}

	/// <summary>
	/// 引数の行を取得
	/// </summary>
	/// <param name="_row">何行目か</param>
	/// <returns>引数の行目のすべての列を取得</returns>
	std::vector<std::string>& CSVReader::GetRow(int _row)
	{
		return m_table[_row];
	}

	///// <summary>
	///// メンバ変数の値をへんこうする
	///// </summary>
	///// <param name="_col">どの行を変更するか</param>
	///// <param name="_newColumn">変更したい値</param>
	//void CSVReader::SetColumn(int _col, const std::vector<std::string>& _newColumn)
	//{
	//	for (int num = 0; num < m_table.size() && num < _newColumn.size(); num++)
	//	{
	//		if (col < m_table[num].size()) {
	//			m_table[num][_col] = _newColumn[i];
	//		}
	//	}
	//}

	/// <summary>
	/// 引数の列を取得
	/// </summary>
	/// <param name="_col">何列目か</param>
	/// <returns>引数の列目のすべての行を取得</returns>
	std::vector<std::string> CSVReader::GetColumn(int _col) 
	{
		std::vector<std::string> column;

		//	全て列を確認していく。_colを超えたら次の行へ移動
		for (const auto& row : m_table) 
		{
			if (_col < row.size())
			{
				column.push_back(row[_col]);
			}
		}
		return column;
	}





}