#pragma once

/**
 * @file EffectSettings.h
 * @brief エフェクトの調整値を、画面(ImGui)で編集し、CSVに保存・読み込みするEffectSettingsクラスの宣言
 */

#include <array>
#include <string>
#include <vector>
#include "System/CommonTypes.h"

namespace System
{
	namespace Effect
	{
		/**
		 * @class EffectSettings
		 * @brief エフェクトのメンバー変数を「項目名と範囲」で登録しておき、編集・保存・読み込みをまとめて行う
		 *
		 * 登録した時点の値を初期値として覚える。CSVは Name,Value,Description の形で、色は 項目名+R/G/B/A、
		 * 向きは 項目名+X/Y/Z の行に分ける。Description は画面の項目にマウスを重ねると表示する。
		 * 登録した変数の場所を覚えるので、コピーはできない。
		 */
		class EffectSettings
		{
		private:
			enum class Kind
			{
				Float,
				Int,
				Color3,
				Color4,
				Vector3,
			};

			struct Item
			{
				std::string name;
				Kind kind = Kind::Float;
				float* pFloat = nullptr;		//	Int以外の値の先頭(色・向きは続けて並んでいる)
				int* pInt = nullptr;			//	Intの値
				float min = 0.0f;
				float max = 1.0f;
				std::array<float, 4> defaults{};
				std::array<std::string, 4> descriptions;	//	CSVから読んだ説明
			};

			std::vector<Item> m_items;

		private:
			static int GetComponentCount(Kind _kind);
			static std::string GetRowName(const Item& _item, int _component);
			static float GetValue(const Item& _item, int _component);
			static void SetValue(Item& _item, int _component, float _value);

			void AddItem(Item _item);

			//	CSVの項目名に対応する項目と、その何番目の値かを返す。無ければnullptr
			Item* FindRow(const std::string& _rowName, int& _component);

		public:
			EffectSettings() = default;
			EffectSettings(const EffectSettings&) = delete;
			EffectSettings& operator=(const EffectSettings&) = delete;

			void Add(const std::string& _name, float& _value, float _min, float _max);
			void Add(const std::string& _name, int& _value, int _min, int _max);
			void AddColor(const std::string& _name, Color& _value);			//	不透明度も含む色
			void AddColorRGB(const std::string& _name, Vector3& _value);	//	不透明度を持たない色
			void AddVector(const std::string& _name, Vector3& _value, float _min, float _max);

			bool IsEmpty() const { return m_items.empty(); }

			//	全部の値を、登録した時点の値に戻す
			void ResetToDefaults();

			/// <summary>
			/// 初期値に戻してから、CSVにある値を読み込む。範囲の外の値は、範囲内に直す
			/// </summary>
			/// <param name="_warningCount">読めなかった・直した項目の数(詳しくはコンソールに出す)</param>
			/// <returns>ファイルが無ければfalse</returns>
			bool Load(const std::string& _path, int& _warningCount);

			//	今の値をCSVに書き出す。ファイルがあれば、Valueの列だけを書き換える(説明や知らない行は残す)
			bool Save(const std::string& _path) const;

			//	全部の項目の編集欄を描く。どれかが変わったらtrue
			bool DebugDraw();
		};
	}
}
