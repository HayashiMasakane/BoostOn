#pragma once

/**
 * @file RegisterError.h
 * @brief 同じ名前でリソース(モデル・シェーダなど)を登録しようとしたときの、エラー表示
 *
 * 登録名が重複すると、後から登録した方は無視されて、見た目が意図と違うものになる原因になる。
 * そのため、気づけるようにメッセージボックスを出す。
 */

#include <string>
#include <windows.h>

namespace System
{
	//	メッセージボックスのタイトル(自動テストなどで、ウィンドウを探すときにも使う)
	inline const wchar_t* GetDuplicateRegisterTitle()
	{
		return L"登録名の重複エラー";
	}

	/// <summary>
	/// 同じ名前での登録があったことを、メッセージボックスで知らせる
	/// </summary>
	/// <param name="_kind">登録先の種類(型名など)</param>
	/// <param name="_key">重複した登録名</param>
	inline void ReportDuplicateRegister(const std::string& _kind, const std::string& _key)
	{
		//	登録名は、ファイル名などの文字列(ANSI)なので、ワイド文字に直して表示する
		auto toWide = [](const std::string& _s)
		{
			if (_s.empty())
			{
				return std::wstring();
			}
			const int length = MultiByteToWideChar(CP_ACP, 0, _s.c_str(), -1, nullptr, 0);
			std::wstring wide(length > 0 ? length - 1 : 0, L'\0');
			if (length > 1)
			{
				MultiByteToWideChar(CP_ACP, 0, _s.c_str(), -1, wide.data(), length);
			}
			return wide;
		};

		const std::wstring message =
			L"同じ名前で登録しようとしました。後から登録した方は無視されます。\n\n"
			L"登録名: " + toWide(_key) + L"\n種類: " + toWide(_kind);
		MessageBoxW(nullptr, message.c_str(), GetDuplicateRegisterTitle(), MB_OK | MB_ICONERROR);
	}
}
