#pragma once

/**
 * @file GroundDust.h
 * @brief 車の足元で舞い上がる砂埃を描くGroundDustクラスの宣言
 */

#include <array>
#include "System/Effect.h"
#include "System/BillboardQuad.h"

namespace Effects
{
	/**
	 * @class GroundDust
	 * @brief ヘリコプターが地面の近くを飛ぶときのように、足元の地面から外側へ広がって舞う砂埃
	 *
	 * 車の真下の地面のまわりに粒を出し、渦を巻きながら外側へ広がり、ゆっくり上昇して、大きくなりながら薄れて消える。
	 * 煙や霧と同じく「そこにある物」として見せるため、加算合成ではなくアルファブレンドで描く(GetBlendType())。
	 * アルファブレンドは奥から手前の順に描く必要があるので、描く前に粒をカメラからの距離で並べ替える。
	 * GetEffectManager().AddEffect<GroundDust>(名前)で生成し、Player::SetGroundDust()で追従させる。
	 */
	class GroundDust : public System::Effect::Effect
	{
	private:
		struct Particle
		{
			Vector3 pos = Vector3::Zero;
			Vector3 velocity = Vector3::Zero;
			float age = 0.0f;
			float life = 0.0f;
			float sizeScale = 1.0f;
			float roll = 0.0f;
			float spin = 0.0f;
			bool alive = false;
		};

		static constexpr int MAX_PARTICLE = 256;

	private:
		System::Effect::BillboardQuad m_quad;

		std::array<Particle, MAX_PARTICLE> m_particles;
		Vector3 m_prevPos = Vector3::Zero;
		bool m_hasPrevPos = false;
		float m_spawnAccumulator = 0.0f;

		Color m_color = Color(0.55f, 0.55f, 0.55f, 0.3f);	//	砂埃の色(アルファは最も濃いときの濃さ)。テスト用に灰色

		float m_spawnRate = 50.0f;			//	1秒あたりに出す粒の数
		float m_particleLife = 1.0f;		//	粒の寿命(秒)
		float m_ringRadius = 4.0f;			//	車の中心から、粒を出す位置までの距離
		float m_outwardSpeed = 20.0f;		//	車の中心から外側へ広がる速さ
		float m_swirlSpeed = 10.0f;			//	渦を巻く向きの速さ
		float m_riseSpeed = 8.0f;			//	上へ昇る速さ
		float m_drag = 2.5f;				//	空気抵抗。大きいほど速く減速する
		float m_inheritVelocity = 0.1f;		//	車の速度を粒へ引き継ぐ割合。小さいほど地面に取り残される
		float m_startSize = 6.0f;			//	出た直後の粒の大きさ
		float m_endSize = 16.0f;			//	消える直前の粒の大きさ
		float m_maxSpin = 1.0f;				//	粒の回転の最大の速さ(ラジアン/秒)

	private:
		void CreateCloudTexture();
		void UpdateParticles(float _deltaSeconds);
		void SpawnParticles(float _deltaSeconds, const Vector3& _startPos, const Vector3& _endPos, const Vector3& _carVelocity);

	public:
		GroundDust();

		//	砂埃の色を設定する。アルファは最も濃いときの濃さ
		void SetColor(const Color& _color);
		//	1秒あたりに出す粒の数を変える(0で出すのを止める。出ている粒は寿命まで残る)
		void SetSpawnRate(float _spawnRate) { m_spawnRate = _spawnRate; }

		void Update(float _deltaSeconds) override;
		void Draw(const Camera& _camera) override;
		BlendType GetBlendType() const override;
	};
}
