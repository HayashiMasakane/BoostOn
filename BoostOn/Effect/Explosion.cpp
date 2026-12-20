#include "Effect/Explosion.h"
#include "System/Camera.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace Effects
{
	/// <summary>
	/// 閃光・火の玉用のグローと、火花用の線のテクスチャを用意する。シェーダー・板ポリゴンはBillboardQuadが用意する
	/// </summary>
	Explosion::Explosion()
	{
		CreateGlowTexture();
		CreateStreakTexture();

		System::Effect::EffectSettings& settings = Settings();
		settings.AddColorRGB("FlashColor", m_flashColor);
		settings.Add("FlashLife", m_flashLife, 0.02f, 3.0f);
		settings.Add("FlashSize", m_flashSize, 0.0f, 300.0f);
		settings.AddColorRGB("FireHotColor", m_fireHotColor);
		settings.AddColorRGB("FireCoolColor", m_fireCoolColor);
		settings.Add("FireOpacity", m_fireOpacity, 0.0f, 1.0f);
		settings.Add("FireballCount", m_fireballCount, 0, MAX_PARTICLE);
		settings.Add("FireballLife", m_fireballLife, 0.02f, 5.0f);
		settings.Add("FireballSpeed", m_fireballSpeed, 0.0f, 500.0f);
		settings.Add("FireballStartSize", m_fireballStartSize, 0.0f, 200.0f);
		settings.Add("FireballEndSize", m_fireballEndSize, 0.0f, 200.0f);
		settings.Add("Drag", m_drag, 0.0f, 20.0f);
		settings.AddColorRGB("SparkStartColor", m_sparkStartColor);
		settings.AddColorRGB("SparkEndColor", m_sparkEndColor);
		settings.Add("SparkCount", m_sparkCount, 0, MAX_PARTICLE);
		settings.Add("SparkLife", m_sparkLife, 0.02f, 5.0f);
		settings.Add("SparkSpeed", m_sparkSpeed, 0.0f, 1000.0f);
		settings.Add("SparkLength", m_sparkLength, 0.0f, 0.5f);
		settings.Add("SparkWidth", m_sparkWidth, 0.0f, 20.0f);
		settings.Add("Gravity", m_gravity, -1000.0f, 1000.0f);
		InitSettings("Data/Effect/Explosion.csv");
	}

	/// <summary>
	/// 中心が明るく、端に向かって透明になる丸いグラデーションのテクスチャをコードで作る
	/// </summary>
	void Explosion::CreateGlowTexture()
	{
		constexpr int size = 64;

		std::vector<unsigned char> pixels(size * size * 4);
		for (int y = 0; y < size; ++y)
		{
			for (int x = 0; x < size; ++x)
			{
				float dx = (x + 0.5f) / size * 2.0f - 1.0f;
				float dy = (y + 0.5f) / size * 2.0f - 1.0f;
				float distance = std::sqrtf(dx * dx + dy * dy);

				//	中心が1、円の縁が0になる、なめらかな減衰
				float falloff = std::clamp(1.0f - distance, 0.0f, 1.0f);
				float alpha = falloff * falloff * (3.0f - 2.0f * falloff);

				unsigned char* pPixel = &pixels[(y * size + x) * 4];
				pPixel[0] = 255;
				pPixel[1] = 255;
				pPixel[2] = 255;
				pPixel[3] = static_cast<unsigned char>(alpha * 255.0f);
			}
		}

		m_glowQuad.SetTexturePixels(pixels, size);
	}

	/// <summary>
	/// 火花用の線のテクスチャをコードで作る
	/// 右端(先端)が最も明るく、左(尾)へ向かって細く透明になる
	/// </summary>
	void Explosion::CreateStreakTexture()
	{
		constexpr int size = 64;

		std::vector<unsigned char> pixels(size * size * 4);
		for (int y = 0; y < size; ++y)
		{
			for (int x = 0; x < size; ++x)
			{
				float u = (x + 0.5f) / size;
				float v = std::fabsf((y + 0.5f) / size * 2.0f - 1.0f);

				float along = std::powf(u, 0.8f);
				float tip = std::clamp((1.0f - u) * 10.0f, 0.0f, 1.0f);
				float halfWidth = 0.7f + 0.3f * u;
				float across = std::clamp((1.0f - v / halfWidth) * 2.5f, 0.0f, 1.0f);

				unsigned char* pPixel = &pixels[(y * size + x) * 4];
				pPixel[0] = 255;
				pPixel[1] = 255;
				pPixel[2] = 255;
				pPixel[3] = static_cast<unsigned char>(along * tip * across * 255.0f);
			}
		}

		m_streakQuad.SetTexturePixels(pixels, size);
	}

	/// <summary>
	/// 使われていない粒を1つ返す。全部使われていれば、nullptrを返す
	/// </summary>
	Explosion::Particle* Explosion::FindFreeParticle()
	{
		auto it = std::find_if(m_particles.begin(), m_particles.end(), [](const Particle& _particle) { return !_particle.alive; });
		return (it != m_particles.end()) ? &(*it) : nullptr;
	}

	/// <summary>
	/// Yの範囲を指定した、ランダムな単位ベクトルを返す(Yが決まると、水平方向の向きは円周上のランダムな角度になる)
	/// </summary>
	Vector3 Explosion::RandomDirection(float _minY, float _maxY)
	{
		float y = RandomRange(_minY, _maxY);
		float horizontal = std::sqrtf((std::max)(0.0f, 1.0f - y * y));
		float angle = RandomRange(0.0f, TWO_PI);

		return Vector3(horizontal * std::cosf(angle), y, horizontal * std::sinf(angle));
	}

	/// <summary>
	/// _posで爆発を起こす。閃光1つ・火の玉・火花を一度に出す
	/// </summary>
	/// <param name="_pos">爆発の中心</param>
	/// <param name="_scale">大きさの倍率</param>
	void Explosion::Play(const Vector3& _pos, float _scale)
	{
		m_scale = (std::max)(_scale, 0.01f);

		//	前の爆発の粒は消して、新しい爆発に置き換える
		for (Particle& particle : m_particles)
		{
			particle.alive = false;
		}

		//	爆発の位置をエフェクトのSRTにも入れておく(ほかの処理から位置を調べられるように)
		SRT srt = GetSRT();
		srt.pos = _pos;
		SetSRT(srt);

		//	閃光(一瞬だけ、中心に出る大きな光)
		if (Particle* pFlash = FindFreeParticle())
		{
			pFlash->type = ParticleType::Flash;
			pFlash->pos = _pos;
			pFlash->velocity = Vector3::Zero;
			pFlash->age = 0.0f;
			pFlash->life = m_flashLife;
			pFlash->startSize = m_flashSize * 0.4f * m_scale;
			pFlash->endSize = m_flashSize * m_scale;
			pFlash->roll = 0.0f;
			pFlash->alive = true;
		}

		//	火の玉(上寄りの球状に広がる)
		for (int i = 0; i < m_fireballCount; ++i)
		{
			Particle* pParticle = FindFreeParticle();
			if (pParticle == nullptr)
			{
				break;
			}

			pParticle->type = ParticleType::Fireball;
			pParticle->velocity = RandomDirection(-0.2f, 1.0f) * (m_fireballSpeed * RandomRange(0.3f, 1.0f) * m_scale);
			pParticle->pos = _pos + RandomDirection(-0.2f, 1.0f) * (RandomRange(0.0f, 6.0f) * m_scale);
			pParticle->age = 0.0f;
			pParticle->life = m_fireballLife * RandomRange(0.7f, 1.2f);
			pParticle->startSize = m_fireballStartSize * RandomRange(0.7f, 1.2f) * m_scale;
			pParticle->endSize = m_fireballEndSize * RandomRange(0.8f, 1.2f) * m_scale;
			pParticle->roll = RandomRange(0.0f, TWO_PI);
			pParticle->alive = true;
		}

		//	火花(速く、全方向へ飛び散る)
		for (int i = 0; i < m_sparkCount; ++i)
		{
			Particle* pParticle = FindFreeParticle();
			if (pParticle == nullptr)
			{
				break;
			}

			pParticle->type = ParticleType::Spark;
			pParticle->velocity = RandomDirection(-0.3f, 1.0f) * (m_sparkSpeed * RandomRange(0.4f, 1.0f) * m_scale);
			pParticle->pos = _pos;
			pParticle->age = 0.0f;
			pParticle->life = m_sparkLife * RandomRange(0.6f, 1.2f);
			pParticle->startSize = 0.0f;
			pParticle->endSize = 0.0f;
			pParticle->roll = 0.0f;
			pParticle->alive = true;
		}
	}

	/// <summary>
	/// 爆発が終わっているか(生きている粒が1つも無い)
	/// </summary>
	bool Explosion::IsFinished() const
	{
		return std::none_of(m_particles.begin(), m_particles.end(), [](const Particle& _particle) { return _particle.alive; });
	}

	/// <summary>
	/// 生きている粒を動かす。火の玉は空気抵抗で減速し、火花は重力で落ちる。寿命が来た粒は消す
	/// </summary>
	void Explosion::Update(float _deltaSeconds)
	{
		//	フレームが大きく飛んでも、粒が飛びすぎないよう上限をつける
		float deltaSeconds = (std::min)(_deltaSeconds, 0.05f);
		float dragRate = std::expf(-m_drag * deltaSeconds);

		for (Particle& particle : m_particles)
		{
			if (!particle.alive)
			{
				continue;
			}

			particle.age += deltaSeconds;
			if (particle.age >= particle.life)
			{
				particle.alive = false;
				continue;
			}

			switch (particle.type)
			{
			case ParticleType::Fireball:
				particle.velocity *= dragRate;
				break;
			case ParticleType::Spark:
				particle.velocity.y -= m_gravity * m_scale * deltaSeconds;
				break;
			default:
				break;
			}

			particle.pos += particle.velocity * deltaSeconds;
		}
	}

	/// <summary>
	/// 生きている粒を描く。加算合成なので並べ替えは要らない
	///   閃光 : 白に近い黄色で、すぐ消える
	///   火の玉: 黄橙から赤へ色が変わりながら、大きくなって薄れる
	///   火花  : 黄色い線。速度の向きに伸び、薄れて消える
	/// </summary>
	void Explosion::Draw(const Camera& _camera)
	{
		if (IsFinished())
		{
			return;
		}

		const Matrix4x4 billboard = System::Effect::BillboardQuad::CreateBillboardMatrix(_camera);

		//	閃光・火の玉(丸いグロー)
		m_glowQuad.Begin();
		for (const Particle& particle : m_particles)
		{
			if (!particle.alive || particle.type == ParticleType::Spark)
			{
				continue;
			}

			float t = particle.age / particle.life;
			float size = particle.startSize + (particle.endSize - particle.startSize) * t;

			Color color;
			if (particle.type == ParticleType::Flash)
			{
				color = Color(m_flashColor.x, m_flashColor.y, m_flashColor.z, (1.0f - t) * (1.0f - t));
			}
			else
			{
				//	出た直後の色(既定は黄橙)から、時間が経つほど冷めた色(既定は赤)になり、薄れる
				const Vector3 rgb = Vector3::Lerp(m_fireHotColor, m_fireCoolColor, (std::min)(t * 1.6f, 1.0f));
				float fadeIn = (std::min)(t / 0.08f, 1.0f);
				color = Color(rgb.x, rgb.y, rgb.z, m_fireOpacity * fadeIn * (1.0f - t) * (1.0f - t));
			}

			m_glowQuad.Draw(billboard, particle.pos, size, particle.roll, color);
		}

		//	火花(速度の向きに伸びる線)
		m_streakQuad.Begin();
		for (const Particle& particle : m_particles)
		{
			if (!particle.alive || particle.type != ParticleType::Spark)
			{
				continue;
			}

			float speed = particle.velocity.Length();
			if (speed < 0.001f)
			{
				continue;
			}

			float t = particle.age / particle.life;
			Vector3 direction = particle.velocity / speed;
			float length = (std::max)(speed * m_sparkLength, 2.0f);

			const Vector3 rgb = Vector3::Lerp(m_sparkStartColor, m_sparkEndColor, t);
			const Color color(rgb.x, rgb.y, rgb.z, 1.0f - t);

			m_streakQuad.DrawStretched(_camera, particle.pos, direction, length, m_sparkWidth * m_scale, color);
		}
	}
}
