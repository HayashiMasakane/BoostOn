#include "Effect/GroundDust.h"
#include "System/Camera.h"
#include "System/stb_perlin.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace Effects
{
	/// <summary>
	/// 砂埃用のテクスチャを用意する。シェーダー・板ポリゴンはBillboardQuadが用意する
	/// </summary>
	GroundDust::GroundDust()
	{
		CreateCloudTexture();

		System::Effect::EffectSettings& settings = Settings();
		settings.AddColor("Color", m_color);
		settings.Add("SpawnRate", m_spawnRate, 0.0f, 250.0f);
		settings.Add("ParticleLife", m_particleLife, 0.05f, 5.0f);
		settings.Add("RingRadius", m_ringRadius, 0.0f, 50.0f);
		settings.Add("OutwardSpeed", m_outwardSpeed, 0.0f, 200.0f);
		settings.Add("SwirlSpeed", m_swirlSpeed, -100.0f, 100.0f);
		settings.Add("RiseSpeed", m_riseSpeed, -100.0f, 100.0f);
		settings.Add("Drag", m_drag, 0.0f, 20.0f);
		settings.Add("InheritVelocity", m_inheritVelocity, 0.0f, 1.0f);
		settings.Add("StartSize", m_startSize, 0.0f, 100.0f);
		settings.Add("EndSize", m_endSize, 0.0f, 100.0f);
		settings.Add("MaxSpin", m_maxSpin, 0.0f, 20.0f);
		InitSettings("Data/Effect/GroundDust.csv");
	}

	/// <summary>
	/// 縁がぼやけ、中にムラのある「もこもこした雲」のテクスチャをコードで作る
	/// 丸いグラデーションにパーリンノイズを掛けて濃淡をつける。素材ファイルは使わない
	/// </summary>
	void GroundDust::CreateCloudTexture()
	{
		constexpr int size = 64;
		constexpr float noiseScale = 4.0f;

		std::vector<unsigned char> pixels(size * size * 4);
		for (int y = 0; y < size; ++y)
		{
			for (int x = 0; x < size; ++x)
			{
				float dx = (x + 0.5f) / size * 2.0f - 1.0f;
				float dy = (y + 0.5f) / size * 2.0f - 1.0f;
				float distance = std::sqrtf(dx * dx + dy * dy);

				//	中心が1、円の縁が0の滑らかな減衰
				float falloff = std::clamp(1.0f - distance, 0.0f, 1.0f);
				falloff = falloff * falloff * (3.0f - 2.0f * falloff);

				//	-1〜1程度のノイズで濃淡をつける
				float noise = stb_perlin_fbm_noise3(x / static_cast<float>(size) * noiseScale, y / static_cast<float>(size) * noiseScale, 0.5f, 2.0f, 0.5f, 4);
				float density = std::clamp(0.6f + noise, 0.0f, 1.0f);

				unsigned char* pPixel = &pixels[(y * size + x) * 4];
				pPixel[0] = 255;
				pPixel[1] = 255;
				pPixel[2] = 255;
				pPixel[3] = static_cast<unsigned char>(falloff * density * 255.0f);
			}
		}

		m_quad.SetTexturePixels(pixels, size);
	}

	/// <summary>
	/// 砂埃の色を設定する
	/// </summary>
	/// <param name="_color">砂埃の色。アルファは最も濃いときの濃さ</param>
	void GroundDust::SetColor(const Color& _color)
	{
		m_color = _color;
	}

	/// <summary>
	/// 粒を更新して、新しい粒を出す
	/// </summary>
	void GroundDust::Update(float _deltaSeconds)
	{
		//	フレームが大きく飛んだときに粒を出しすぎないよう、粒に使う時間には上限をつける
		float deltaSeconds = (std::min)(_deltaSeconds, 0.05f);

		Vector3 pos = GetSRT().pos;

		//	前回の位置との差から車の速度を求める。壁での押し戻しなど瞬間移動のときは、速度を引き継がない
		Vector3 carVelocity = Vector3::Zero;
		if (!m_hasPrevPos)
		{
			m_prevPos = pos;
		}
		else if (_deltaSeconds > 0.0f)
		{
			carVelocity = (pos - m_prevPos) / _deltaSeconds;
			if (carVelocity.Length() > 5000.0f)
			{
				carVelocity = Vector3::Zero;
				m_prevPos = pos;
			}
		}

		//	砂埃は地面に沿って動くので、上下方向の速度は引き継がない
		carVelocity.y = 0.0f;

		UpdateParticles(deltaSeconds);
		SpawnParticles(deltaSeconds, m_prevPos, pos, carVelocity);

		m_prevPos = pos;
		m_hasPrevPos = true;
	}

	/// <summary>
	/// 生きている粒を、奥から手前の順に、カメラの方を向けて描く
	/// 出た直後に素早く濃くなり、あとは大きくなりながら薄くなる
	/// </summary>
	void GroundDust::Draw(const Camera& _camera)
	{
		std::vector<const Particle*> particles;
		particles.reserve(MAX_PARTICLE);
		for (const Particle& particle : m_particles)
		{
			if (particle.alive)
			{
				particles.push_back(&particle);
			}
		}

		if (particles.empty())
		{
			return;
		}

		//	アルファブレンドは奥から描かないと重なりが崩れるので、カメラから遠い順に並べ替える
		Vector3 cameraPos = _camera.GetPosition();
		std::sort(particles.begin(), particles.end(), [&cameraPos](const Particle* _a, const Particle* _b)
		{
			return Vector3::DistanceSquared(_a->pos, cameraPos) > Vector3::DistanceSquared(_b->pos, cameraPos);
		});

		Matrix4x4 billboard = System::Effect::BillboardQuad::CreateBillboardMatrix(_camera);

		m_quad.Begin();

		for (const Particle* pParticle : particles)
		{
			float t = pParticle->age / pParticle->life;
			float fadeIn = (std::min)(t / 0.1f, 1.0f);

			float size = (m_startSize + (m_endSize - m_startSize) * t) * pParticle->sizeScale;

			Color color = m_color;
			color.w = m_color.w * fadeIn * (1.0f - t);

			m_quad.Draw(billboard, pParticle->pos, size, pParticle->roll, color);
		}
	}

	/// <summary>
	/// 砂埃は「そこにある物」として見せるので、アルファブレンドで描く
	/// </summary>
	GroundDust::BlendType GroundDust::GetBlendType() const
	{
		return BlendType::Alpha;
	}

	/// <summary>
	/// 生きている粒の年齢を進め、空気抵抗で減速させながら動かし、寿命が来た粒をプールへ戻す
	/// </summary>
	void GroundDust::UpdateParticles(float _deltaSeconds)
	{
		float dragRate = std::expf(-m_drag * _deltaSeconds);

		for (Particle& particle : m_particles)
		{
			if (!particle.alive)
			{
				continue;
			}

			particle.age += _deltaSeconds;
			if (particle.age >= particle.life)
			{
				particle.alive = false;
				continue;
			}

			particle.velocity *= dragRate;
			particle.pos += particle.velocity * _deltaSeconds;
			particle.roll += particle.spin * _deltaSeconds;
		}
	}

	/// <summary>
	/// 車の足元の地面のまわりに粒を出す
	/// 粒は車の中心を囲む輪の上から、外側と渦の向きへ広がるように出る
	/// 高速で動く車の跡に粒が固まって点々と並ばないよう、今フレームの移動区間のどこかから出し、その分だけ動かしておく
	/// </summary>
	/// <param name="_deltaSeconds">前フレームからの経過秒数</param>
	/// <param name="_startPos">前フレームの足元の位置</param>
	/// <param name="_endPos">今フレームの足元の位置</param>
	/// <param name="_carVelocity">車の水平方向の速度</param>
	void GroundDust::SpawnParticles(float _deltaSeconds, const Vector3& _startPos, const Vector3& _endPos, const Vector3& _carVelocity)
	{
		m_spawnAccumulator += m_spawnRate * _deltaSeconds;

		while (m_spawnAccumulator >= 1.0f)
		{
			m_spawnAccumulator -= 1.0f;

			auto it = std::find_if(m_particles.begin(), m_particles.end(), [](const Particle& _particle) { return !_particle.alive; });
			if (it == m_particles.end())
			{
				m_spawnAccumulator = 0.0f;
				break;
			}

			float t = RandomRange(0.0f, 1.0f);
			float angle = RandomRange(0.0f, TWO_PI);
			Vector3 radial(std::cosf(angle), 0.0f, std::sinf(angle));
			Vector3 tangent(-std::sinf(angle), 0.0f, std::cosf(angle));

			Particle& particle = *it;
			particle.pos = Vector3::Lerp(_startPos, _endPos, t) + radial * (m_ringRadius * RandomRange(0.7f, 1.2f));
			particle.velocity = radial * (m_outwardSpeed * RandomRange(0.6f, 1.2f))
				+ tangent * (m_swirlSpeed * RandomRange(0.5f, 1.0f))
				+ Vector3(0.0f, m_riseSpeed * RandomRange(0.5f, 1.5f), 0.0f)
				+ _carVelocity * m_inheritVelocity;
			particle.age = (1.0f - t) * _deltaSeconds;
			particle.life = m_particleLife * RandomRange(0.8f, 1.2f);
			particle.sizeScale = RandomRange(0.8f, 1.3f);
			particle.roll = RandomRange(0.0f, TWO_PI);
			particle.spin = RandomRange(-m_maxSpin, m_maxSpin);
			particle.pos += particle.velocity * particle.age;
			particle.alive = true;
		}
	}
}
