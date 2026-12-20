#pragma once

/**
 * @file WindSwirl.h
 * @brief LensDistortionSphereの球の表面に沿って渦を巻きながら周回する、風の線を描くWindSwirlクラスの宣言
 */

#include <array>
#include "System/Effect.h"
#include "System/BillboardQuad.h"

namespace Effects
{
	/**
	 * @class WindSwirl
	 * @brief 球の中心・半径(自分のSRT)を基準に、表面すれすれを渦を巻いて周回する細い線を何本も描くエフェクト
	 *
	 * 各線(粒)は球面上の高さ(heightRatio、半径に対する割合)と周回角度(angle)だけを持ち、
	 * 半径から毎フレーム球面上の座標を計算し直すので、LensDistortionSphereの半径が変わっても表面に沿い続ける。
	 * GetEffectManager().AddEffect<WindSwirl>(名前)で生成し、LensDistortionSphereと同じ位置・半径を追従させて使う。
	 */
	class WindSwirl : public System::Effect::Effect
	{
	private:
		struct Particle
		{
			float angle = 0.0f;			//	球の中心を通るY軸まわりの周回角度(ラジアン)
			float heightRatio = 0.0f;		//	半径に対する高さの割合(-1〜1)。緯度に相当
			float swirlSpeed = 0.0f;		//	angleが進む速さ(粒ごとにばらつかせる)
			float age = 0.0f;
			float life = 0.0f;
			float sizeScale = 1.0f;
			bool alive = false;
		};

		static constexpr int MAX_PARTICLE = 64;

	private:
		System::Effect::BillboardQuad m_streakQuad;

		std::array<Particle, MAX_PARTICLE> m_particles;
		float m_spawnAccumulator = 0.0f;

		Color m_color = Color(1.0f, 0.85f, 0.2f, 0.6f);	//	風の線の色(黄色)

		float m_spawnRate = 12.0f;			//	1秒あたりに出す線の本数
		float m_particleLife = 0.8f;			//	線1本の寿命(秒)
		float m_swirlSpeed = 3.5f;			//	周回する速さ(ラジアン/秒)。SetSwirlSpeed()で変更できる
		float m_streakLength = 5.0f;			//	線の長さ
		float m_streakWidth = 1.5f;			//	線の太さ
		float m_heightRatioRange = 0.85f;	//	線が出る高さの範囲(半径に対する割合)。1に近いほど極(真上・真下)にも出る

		//	周回する軸の向き。(0,1,0)が真上(Y軸)、(1,0,0)が横(X軸)。長さは問わない(内部で正規化する)。SetSwirlAxisDirection()で変更できる
		Vector3 m_swirlAxisDirection = Vector3(1.0f, 0.0f, 0.0f);

		bool m_active = false;			//	trueの間だけ新しい線を出す。Trigger()でtrueになる
		float m_activeTimer = 0.0f;		//	m_activeがtrueでいる残り時間(秒)
		float m_activeDuration = 1.0f;	//	Trigger()してから、新しい線を出し続ける時間(秒)

	private:
		void CreateStreakTexture();

	public:
		WindSwirl();

		//	風の線の色を設定する
		void SetColor(const Color& _color);

		//	周回する速さ(ラジアン/秒)を設定する
		void SetSwirlSpeed(float _swirlSpeed);

		//	周回する軸の向きを設定する。長さは問わない(内部で正規化する)。(0,1,0)で今まで通りの真上
		void SetSwirlAxisDirection(const Vector3& _direction);

		//	一定時間、新しい線を出し始める(出ている線は寿命が来るまで自然に消える)
		void Trigger();

		//	確認ウィンドウからの発動
		bool CanPreviewPlay() const override { return true; }
		void PreviewPlay() override { Trigger(); }

		void Update(float _deltaSeconds) override;
		void Draw(const Camera& _camera) override;
	};
}
