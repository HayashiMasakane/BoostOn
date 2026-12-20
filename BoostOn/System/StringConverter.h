#pragma once
#include<string>

namespace System
{
	namespace Convert
	{
		/// <summary>
		/// ストリング型を数値に変更するシステム群
		/// </summary>
		namespace String
		{
			inline int ToInt(const std::string& s)
			{
				return std::stoi(s);
			}

			// float に変換
			inline float ToFloat(const std::string& s)
			{
				return std::stof(s);
			}

			// double に変換
			inline double ToDouble(const std::string& s)
			{
				return std::stod(s);
			}
		}

	}



}