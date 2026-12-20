#pragma once
#include <memory>
#include <string>
#include <type_traits>
#include <vector>
#include "UI.h"
#include "Input.h"

namespace UIGroups
{
	/// <summary>
	/// グリッド。入力できるUI(System::UI::Inputを継承したUI)を格子状に並べて保存し、
	/// W/A/S/D の十字方向で選択をマスごとに移す
	/// 決定キーは見ない。決定されたかどうかはシーン側で確かめ、GetSelectedName()(または GetSelectedIndex())で選択中のUIを聞いて処理を決める
	/// 入力できるUIは、Add<T>("名前")で名前をつけて登録する(UIManager::AddUIなど、ほかのAddと同じ形)。名前はこのグリッドの中で重ならないようにする
	/// キャラクター選択画面のように、縦横に選ぶ画面向け
	///
	/// 並べ方: 追加した順に、左上から右へ、列数に達したら次の行へ並べる(最後の行は左詰め)
	///   グリッド自身のSRTの pos が、格子全体の中心(画面中央からのずれ)になる
	///   並べたUIの pos と scale(xy) は、グリッドが毎フレーム決める(scale = 1マスの大きさ)
	///   rot・pivot・scale.zは、UI自身のSRTの値を使う
	///
	/// 選択の移動: 端まで進むと反対側へ回り込む(SetLoopで変えられる)。無効なUIは飛ばす
	///   ←→はその行の中だけ、↑↓はその列の中だけを動く(最後の行が足りないマスは通らない)
	///
	///   例: auto* grid = GetUIManager().GetUI<UIGroups::Grid>("CharaSelect");
	///       grid->SetColumns(5);
	///       auto* chara = grid->Add<UIs::Button>("Chara01");
	///
	///       //	シーンのOnUpdateで、決定キーが押されたら、選択中の名前を確かめる
	///       if (キーボード.GetKeyTrigger('F')) { const std::string& selected = grid->GetSelectedName(); }
	/// </summary>
	class Grid :public System::UI::UI
	{
	private:
		std::vector<std::unique_ptr<System::UI::Input>> m_items;
		std::vector<std::string> m_names;			//	m_itemsと同じ順の名前(AddとClearだけが変える。常に同じ数)
		int m_selectedIndex = -1;					//	-1は何も選ばれていない

		int m_columns = 3;							//	1行に並べる数
		Vector2 m_cellSize = Vector2(120.0f, 120.0f);	//	1マスの大きさ(ピクセル)
		Vector2 m_spacing = Vector2(16.0f, 16.0f);		//	マスとマスの間隔(ピクセル)
		bool m_isLoop = true;

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;

		//	並べたUIの位置と大きさを、格子の設定にしたがって決め直す
		void Relayout();

		//	横(_isHorizontal=true)または縦に、_step(+1/-1)の方向へ、有効なUIまで選択を移す。移れなければ今のまま
		void MoveSelection(bool _isHorizontal, int _step);

	public:
		Grid() = default;
		~Grid() = default;

		/// <summary>
		/// 入力できるUIを、名前をつけて生成し、末尾のマスに保存する。最初に追加したUIが選ばれた状態になる
		/// 同じ名前がすでに使われているときは、追加せず、すでにあるUIを返す(Tと型が違えばnullptr)
		/// </summary>
		/// <typeparam name="T">System::UI::Inputを継承したUI</typeparam>
		/// <param name="_name">このUIにつける名前(Get()・GetSelectedName()で使う)</param>
		/// <returns>追加したUI</returns>
		template<typename T>
		T* Add(const std::string& _name);

		/// <summary>
		/// 名前でUIを取得する。Add()で使ったTと名前を使う
		/// </summary>
		/// <returns>見つからない、またはTでキャストできない場合はnullptr</returns>
		template<typename T>
		T* Get(const std::string& _name);

		/// <summary>
		/// 名前から、追加した順の番号を調べる(見つからなければ-1)
		/// </summary>
		int FindIndex(const std::string& _name) const;

		/// <summary>
		/// 保存しているUIをすべて削除する
		/// </summary>
		void Clear();

		/// <summary>
		/// 指定した番号(追加した順)のUIを選ぶ(範囲外・無効なUIなら何もしない)
		/// </summary>
		void Select(int _index);

		/// <summary>
		/// 1行に並べる数を決める(1未満は1にする)
		/// </summary>
		void SetColumns(int _columns) { m_columns = (_columns < 1) ? 1 : _columns; }
		void SetCellSize(const Vector2& _cellSize) { m_cellSize = _cellSize; }
		void SetSpacing(const Vector2& _spacing) { m_spacing = _spacing; }
		void SetLoop(bool _isLoop) { m_isLoop = _isLoop; }

		int GetColumns() const { return m_columns; }
		int GetSelectedIndex() const { return m_selectedIndex; }
		int GetCount() const { return static_cast<int>(m_items.size()); }
		System::UI::Input* GetSelected();

		//	選択中のUIの名前。何も選ばれていなければ空文字
		const std::string& GetSelectedName() const;
	};

	template<typename T>
	inline T* Grid::Add(const std::string& _name)
	{
		static_assert(std::is_base_of_v<System::UI::Input, T>, "Gridに保存できるのは、System::UI::Inputを継承したUIだけ");

		//	引数と同じ名前が使われているなら、追加せず、すでにあるUIを返す
		const int existingIndex = FindIndex(_name);
		if (existingIndex >= 0)
		{
			return dynamic_cast<T*>(m_items[existingIndex].get());
		}

		std::unique_ptr<T> item = std::make_unique<T>();
		T* pItem = item.get();
		pItem->Init();
		m_items.push_back(std::move(item));
		m_names.push_back(_name);

		//	追加した直後から正しい位置に出るよう、並べ直す
		Relayout();

		//	最初に追加したUIを選ばれた状態にする
		if (m_selectedIndex < 0)
		{
			Select(static_cast<int>(m_items.size()) - 1);
		}
		return pItem;
	}

	template<typename T>
	inline T* Grid::Get(const std::string& _name)
	{
		const int index = FindIndex(_name);
		if (index < 0)
		{
			return nullptr;
		}

		//	T*にキャストして返す(失敗したらnullptr)
		return dynamic_cast<T*>(m_items[index].get());
	}
}
