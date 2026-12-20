#pragma once

/**
 * @file EngineFlare.h
 * @brief 車の後ろに出すエンジンの光(グロー)と、後ろへ伸びる光の線(ストリーク)を描くEngineFlareクラスの宣言
 */

#include <array>
#include "System/Effect.h"
#include "System/BillboardQuad.h"

namespace Effects
{
	/**
	 * @class EngineFlare
	 * @brief カメラの方を向く板(ビルボード)に丸いグラデーションを貼り、加算合成で描くエンジンの光
	 *
	 * 外側のぼんやりした光の輪(ハロ)と、中心の明るい芯(コア)の2枚を重ねて描く。
	 * 強さ(SetIntensity)に応じて大きさ・明るさが変わり、時間でゆらめく。
	 * それに加えて、排気口から車の後ろへ向かって、細長い光の線(ストリーク)を数本伸ばす。
	 * 線は先端(排気口側)が明るく太く、後ろへ向かって細く透明になる。
	 * 長さは強さに合わせて滑らかに変わるので、速いほど、ブースト中はさらに長く伸びる。色はSetColorの色を白へ寄せたものを使う。
	 * GetEffectManager().AddEffect<EngineFlare>(名前)で生成し、Player::SetEngineFlare()で追従させる。
	 */
	class EngineFlare : public System::Effect::Effect
	{
	private:
		static constexpr int STREAK_COUNT = 1;

	private:
		System::Effect::BillboardQuad m_quad;
		System::Effect::BillboardQuad m_streakQuad;

		float m_time = 0.0f;
		float m_intensity = 1.0f;
		float m_smoothIntensity = 1.0f;
		Color m_haloColor = Color(1.0f, 0.45f, 0.1f, 0.8f);
		Color m_coreColor = Color(1.0f, 0.9f, 0.7f, 1.0f);

		float m_haloSize = 15.0f;
		float m_coreSize = 5.5f;
		float m_flickerSpeed = 40.0f;
		float m_flickerAmount = 0.1f;

		std::array<float, STREAK_COUNT> m_streakOffsets = { 0.0f };			//	線の左右の位置(m_streakSpacingの倍数)。0が排気口の真ん中
		std::array<float, STREAK_COUNT> m_streakLengthScales = { 1.0f };	//	線ごとの長さの割合
		std::array<float, STREAK_COUNT> m_streakPhases = { 0.0f };			//	線ごとの長さのゆらぎをずらす値

		Color m_streakColor = Color(1.0f, 0.2f, 0.1f, 1.0f);		//	線の一番外側の色。SetColorの色とは別に、赤で固定する
		Color m_streakMidColor = Color(1.0f, 0.5f, 0.08f, 1.0f);	//	線の中間の層の色
		Color m_streakCoreColor = Color(1.0f, 0.95f, 0.85f, 1.0f);	//	線の一番内側の芯の色。白に近い

		float m_streakLength = 60.0f;			//	強さ1のときの線の長さ
		float m_streakSpacing = 1.6f;			//	線どうしの左右の間隔
		float m_streakWidth = 1.8f;				//	赤い棒の太さ
		float m_streakGlowWidth = 3.6f;			//	線のまわりのにじみの太さ
		float m_streakMidWidth = 1.3f;			//	中間の層の太さ
		float m_streakCoreWidth = 0.6f;			//	白い芯の太さ
		float m_streakMidLengthRate = 0.75f;	//	中間の層の長さ(棒に対する割合)
		float m_streakCoreLengthRate = 0.5f;	//	白い芯の長さ(棒に対する割合)。内側ほど短くして、先端側だけ熱く見せる
		float m_streakFan = 0.05f;				//	外側の線を外へ開く程度。0で全部が平行になる
		float m_streakFollowSpeed = 10.0f;		//	線の長さが強さの変化に追いつく速さ
		float m_streakFlickerAmount = 0.12f;	//	線の長さのゆらぎの大きさ

	private:
		void CreateGlowTexture();
		void CreateStreakTexture();
		void DrawStreaks(const Camera& _camera, float _power);

	public:
		EngineFlare();

		//	光の強さを設定する。0で消灯、1で通常、1を超えるとブースト時のように大きく明るくなる
		void SetIntensity(float _intensity);
		float GetIntensity() const;

		//	光の色を設定する。芯の色は、この色を白に寄せたものが自動で使われる
		void SetColor(const Color& _color);

		void Update(float _deltaSeconds) override;
		void Draw(const Camera& _camera) override;
	};
}
