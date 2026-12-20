#pragma once

/**
 * @file EffectPreviewUI.h
 * @brief プレビューモード中に、EffectManagerのエフェクトを一覧・調整・発動するImGuiウィンドウ(EffectPreviewUI)の宣言
 */

#include <string>

class Camera;

namespace System
{
	namespace Effect
	{
		class Effect;
		class EffectManager;
	}

	namespace Debug
	{
		/**
		 * @class EffectPreviewUI
		 * @brief プレビュー(自由視点)モード中だけ出る「EffectManager」ウィンドウ
		 *
		 * シーンのEffectManagerが持つ全エフェクトを一覧にして、有効の切り替え、位置・向き・大きさの編集、
		 * 発動(再生できる種類だけ)、調整値の編集とCSVへの保存を行う。プレビュー中もエフェクトは更新されるので、その場で動きを確認できる。
		 * 位置・向き・大きさは保存しない。車を追従するエフェクトは、ゲームモードに戻るとプレイヤーが上書きする。
		 */
		class EffectPreviewUI
		{
		private:
			std::string m_selectedName;			//	選択中のエフェクトの名前(未選択なら空文字)
			float m_placeDistance = 50.0f;		//	「カメラの前に置く」ときの、カメラからの距離(追従カメラから車ぐらいの距離。遠くすると地面の下に出やすい)

		private:
			void DebugDrawEffectList(Effect::EffectManager& _effectManager);
			void DebugDrawSelectedEffect(Effect::Effect& _effect, const Camera& _camera);

		public:
			//	毎フレーム、DebugUIから呼ぶ。プレビューモード中でなければ何も描かない
			void DebugDraw(Effect::EffectManager& _effectManager, const Camera& _camera);
		};
	}
}
