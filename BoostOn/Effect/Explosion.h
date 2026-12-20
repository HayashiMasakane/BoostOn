#pragma once

/**
 * @file Explosion.h
 * @brief 車が壁に衝突して死亡したときの爆発を描くExplosionクラスの宣言
 */

#include <array>
#include "System/Effect.h"
#include "System/BillboardQuad.h"

namespace Effects
{
	/**
	 * @class Explosion
	 * @brief Play()した位置で、閃光・火の玉・火花が一度だけ広がって消える爆発
	 *
	 * 3種類の粒を、加算合成(GetBlendType()の既定)でまとめて描く。
	 *   閃光 : 爆発の瞬間だけ出る、白く大きな光(すぐ消える)
	 *   火の玉: 橙から赤へ色が変わりながら、大きくなって薄れる丸い光(球状に広がる)
	 *   火花  : 速く飛び散り、重力で落ちる細長い光の線
	 * Play()が呼ばれるまでは何も描かない。何度でもPlay()できる(前の爆発が残っていれば、その粒は新しい爆発に置き換わる)。
	 * GetEffectManager().AddEffect<Explosion>(名前)で生成し、Player::SetExplosion()で渡すとDie()で発動する。
	 */
	class Explosion : public System::Effect::Effect
	{
	private:
		enum class ParticleType
		{
			Flash,
			Fireball,
			Spark,
		};

		struct Particle
		{
			ParticleType type = ParticleType::Fireball;
			Vector3 pos = Vector3::Zero;
			Vector3 velocity = Vector3::Zero;
			float age = 0.0f;
			float life = 0.0f;
			float startSize = 0.0f;
			float endSize = 0.0f;
			float roll = 0.0f;
			bool alive = false;
		};

		static constexpr int MAX_PARTICLE = 160;

	private:
		System::Effect::BillboardQuad m_glowQuad;		//	閃光・火の玉用の丸いグロー
		System::Effect::BillboardQuad m_streakQuad;		//	火花用の線

		std::array<Particle, MAX_PARTICLE> m_particles;

		//	調整値(ワールド単位。車の長さが25ほどなので、それに合わせた大きさ)
		float m_scale = 1.0f;				//	爆発全体の大きさの倍率(広がる速さ・粒の大きさ・火花の長さにかかる)
		int m_fireballCount = 28;			//	火の玉の数
		int m_sparkCount = 40;				//	火花の数
		float m_flashLife = 0.25f;			//	閃光の寿命(秒)
		float m_flashSize = 90.0f;			//	閃光の最大の大きさ
		float m_fireballLife = 0.9f;		//	火の玉の寿命(秒)
		float m_fireballSpeed = 70.0f;		//	火の玉が広がる速さ
		float m_fireballStartSize = 14.0f;	//	火の玉の出た直後の大きさ
		float m_fireballEndSize = 40.0f;	//	火の玉の消える直前の大きさ
		float m_sparkLife = 0.8f;			//	火花の寿命(秒)
		float m_sparkSpeed = 260.0f;		//	火花が飛ぶ速さ
		float m_sparkLength = 0.06f;		//	火花の長さ(速さ1あたりのワールド単位。速いほど長く見える)
		float m_sparkWidth = 1.6f;			//	火花の太さ
		float m_gravity = 220.0f;			//	火花が落ちる加速度
		float m_drag = 2.0f;				//	火の玉の空気抵抗。大きいほど速く減速する

		Vector3 m_flashColor = Vector3(1.0f, 0.95f, 0.75f);		//	閃光の色
		Vector3 m_fireHotColor = Vector3(1.0f, 0.75f, 0.25f);	//	火の玉の出た直後の色
		Vector3 m_fireCoolColor = Vector3(0.9f, 0.15f, 0.03f);	//	火の玉が冷めた後の色
		float m_fireOpacity = 0.8f;								//	火の玉の濃さ
		Vector3 m_sparkStartColor = Vector3(1.0f, 0.9f, 0.5f);	//	火花の出た直後の色
		Vector3 m_sparkEndColor = Vector3(1.0f, 0.4f, 0.1f);		//	火花の消える直前の色

	private:
		void CreateGlowTexture();
		void CreateStreakTexture();
		Particle* FindFreeParticle();
		Vector3 RandomDirection(float _minY, float _maxY);	//	Yの範囲を指定した、ランダムな単位ベクトル

	public:
		Explosion();

		//	_posで爆発を起こす。_scaleは大きさの倍率
		void Play(const Vector3& _pos, float _scale = 1.0f);

		//	爆発が終わっているか(生きている粒が1つも無い)
		bool IsFinished() const;

		//	確認ウィンドウからの発動(今のSRTの位置で爆発する)
		bool CanPreviewPlay() const override { return true; }
		void PreviewPlay() override { Play(GetSRT().pos); }

		void Update(float _deltaSeconds) override;
		void Draw(const Camera& _camera) override;
	};
}
