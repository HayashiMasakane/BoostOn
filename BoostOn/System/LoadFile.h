#pragma once
#include <string>
#include <vector>

namespace System
{
	namespace FileLoad
	{
		/// <summary>
		/// CSV演算子の内部のデータを扱えるようにするクラス
		/// </summary>
		class CSVReader 
		{
		private:
			std::vector<std::vector<std::string>> m_table;

		public:
			// CSV読み込み
			bool Load(const std::string& _path);
			bool Save(const std::string& _path) const;

			//	行を1行追加する(セーブ用にテーブルを組み立てる際に使う)
			void AddRow(const std::vector<std::string>& _row);

			void SetRow(int _row, const std::vector<std::string>& _newRow);
			std::vector<std::string>& GetRow(int _row);

			void SetColumn(int _col, const std::vector<std::string>& _newColumn);
			std::vector<std::string> GetColumn(int _col);

			// 行数
			int RowCount() const { return m_table.size(); }

			// 列数（最初の行を基準）
			int ColumnCount() const { return m_table.empty() ? 0 : m_table[0].size(); }
		};




	}
}