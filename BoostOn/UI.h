#pragma once
#include <cstdint>
#include <string>
#include "System/Transform.h"

namespace System
{
	namespace UI
	{
		/// <summary>
		/// UIの基底クラス
		/// GameObjectを2Dで表示するイメージ。座標・大きさ・回転はSRTで持つ
		///   pos.x, pos.y     : 画面中央からのずれ(ピクセル)。+Xが右、+Yが下
		///   scale.x, scale.y : 見た目の大きさ(ピクセル)
		///   rot.z            : 回転(ラジアン)
		///   pivot.x, pivot.y : 回転の中心(部品の中心からのずれ)
		/// </summary>
		class UI
		{
		private:
			SRT m_srt;

		protected:
			//	派生UIの記述をする
			virtual void OnInit() = 0;
			virtual void OnUninit() = 0;
			virtual void OnUpdate(const std::uint64_t& _deltaTime) = 0;
			virtual void OnDraw() = 0;

			//	描画用のSRTを返す。pos(画面中央からのずれ)を、画面左上が原点のピクセル座標に変換したもの
			//	派生UIは、これをSprite::Draw(GetScreenSRT().GetMatrix())のように使う(奥行きは使わないのでpos.zは0にする)
			SRT GetScreenSRT() const;

		public:
			//	派生クラスをunique_ptr<UI>経由でdeleteするため、仮想デストラクタにする
			virtual ~UI() = default;

			void Init();
			void Uninit();
			void Update(const std::uint64_t& _deltaTime);
			void Draw();

			void SetSRT(SRT _srt);
			SRT GetSRT();
		};
	}
}
