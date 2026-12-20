#pragma once
#include <memory>
#include <string>
#include <vector>
#include "UI.h"
#include "UI/Text.h"
#include "System/Sprite.h"
#include "Scene/DriftResult.h"
#include "Scene/GameReferee.h"

namespace UIs
{
	/// <summary>
	/// ゲーム画面に重ねて出すリザルト表示
	/// 半透明の背景の上に、終了した理由と、ドリフトを解除したときの壁との距離(DriftResult)を文字で表示する
	///   位置: SRTのpos(画面中央からのずれ)がパネルの中心。Show()の前に決める
	/// UIManagerは描く順番を保証しないので、背景と文字はこの部品がまとめて持ち、「背景 → 文字」の順に描く
	/// </summary>
	class ResultPanel :public System::UI::UI
	{
	private:
		static constexpr float PANEL_WIDTH = 860.0f;	//	背景の幅(ピクセル)
		static constexpr float PANEL_HEIGHT = 690.0f;	//	背景の高さ(ピクセル)
		static constexpr float PANEL_OPACITY = 0.65f;	//	背景の不透明度

		std::unique_ptr<Sprite> m_background;			//	単色の背景(Show()するまで空)
		std::vector<std::unique_ptr<Text>> m_texts;		//	追加した順に描く

	private:
		void OnInit()override;
		void OnUninit()override;
		void OnUpdate(const std::uint64_t& _deltaTime)override;
		void OnDraw()override;

		//	背景用の、白1ピクセルの板を作る(色はマテリアルで付ける。画像ファイルは要らない)
		void CreateBackground();

		//	文字を1つ追加する。_x, _y はパネルの中心からのずれ(ピクセル。+Xが右、+Yが下)
		void AddText(const std::wstring& _text, int _fontHeight, float _x, float _y,
			const Color& _color = Color(1.0f, 1.0f, 1.0f, 1.0f));

	public:
		ResultPanel() = default;
		~ResultPanel() = default;

		/// <summary>
		/// 内容を作って表示する(文字の画像を作るので、毎フレームは呼ばない)
		/// </summary>
		/// <param name="_reason">ゲームが終了した理由(見出しになる)</param>
		/// <param name="_result">今回の走行のドリフトの記録</param>
		void Show(Scenes::EndReason _reason, const Scenes::DriftResult& _result);
	};
}
