#pragma once
#include "UI.h"

namespace System
{
	namespace UI
	{
		/// <summary>
		/// 入力できるUIの基底クラス(選ばれる・外れる・決定される、を受けるUI)
		/// Groups::Gridは、このクラスを継承したUIをすべて保存できる(ボタン、将来のスライダーなど)
		/// 自分が選ばれているかと、決定されたかどうかしか知らない。並びや、誰が次に選ばれるかは知らない
		///
		/// 注意: この名前空間の中で、既存のSystem::Inputを指すときは必ず System::Input:: と書くこと
		///       (ただのInput::と書くと、このクラスを指してしまう)
		/// </summary>
		class Input :public UI
		{
		private:
			bool m_isSelected = false;
			bool m_isEnabled = true;

		protected:
			//	派生UIの記述をする
			virtual void OnSelected() {}		//	選ばれたとき
			virtual void OnDeselected() {}		//	選びから外れたとき
			virtual void OnDecided() = 0;		//	決定されたとき

		public:
			virtual ~Input() = default;

			//	Gridが呼ぶ。同じ状態への変更(選ばれている状態でSelectなど)は何もしない
			void Select();
			void Deselect();
			//	決定されたときの見た目の変化などを付けたいときに呼ぶ。無効(SetEnabled(false))のときは何もしない
			//	今のGridは呼ばない(決定されたかどうかは、シーンが決定キーを見て確かめる)
			void Decide();

			bool IsSelected() const { return m_isSelected; }

			//	無効にすると、Gridの選択から飛ばされ、決定もされない
			void SetEnabled(bool _enabled) { m_isEnabled = _enabled; }
			bool IsEnabled() const { return m_isEnabled; }
		};
	}
}
