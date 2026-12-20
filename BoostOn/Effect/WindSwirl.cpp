#include "Effect/WindSwirl.h"
#include "System/Camera.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace Effects
{
	/// <summary>
	/// 線用のテクスチャを用意する。シェーダー・板ポリゴンはBillboardQuadが用意する
	/// </summary>
	WindSwirl::WindSwirl()
	{
		m_streakQuad.LoadTexture("Asset/Texture/Effect/WindSwirl.png");
	//	CreateStreakTexture();

		System::Effect::EffectSettings& settings = Settings();
		settings.AddColor("Color", m_color);
		settings.Add("SpawnRate", m_spawnRate, 0.0f, 80.0f);
		settings.Add("ParticleLife", m_particleLife, 0.05f, 5.0f);
		settings.Add("SwirlSpeed", m_swirlSpeed, -30.0f, 30.0f);
		settings.Add("StreakLength", m_streakLength, 0.0f, 50.0f);
		settings.Add("StreakWidth", m_streakWidth, 0.0f, 20.0f);
		settings.Add("HeightRatioRange", m_heightRatioRange, 0.0f, 1.0f);
		settings.Add("ActiveDuration", m_activeDuration, 0.0f, 10.0f);
		settings.AddVector("Axis", m_swirlAxisDirection, -1.0f, 1.0f);
		InitSettings("Data/Effect/WindSwirl.csv");
	}

	/// <summary>
	/// 進行方向側(先端)が明るく、後ろ(尾)へ向かって透明になる線のテクスチャをコードで作る
	/// 素材ファイルは使わない
	/// </summary>
	void WindSwirl::CreateStreakTexture()
	{
		constexpr int size = 64;

		std::vector<unsigned char> pixels(size * size * 4);
		for (int y = 0; y < size; ++y)
		{
			for (int x = 0; x < size; ++x)
			{
				//	uは尾(0)から先端(1)、vは線の中心(0)から縁(1)
				float u = (x + 0.5f) / size;
				float v = std::fabsf((y + 0.5f) / size * 2.0f - 1.0f);

				float along = std::powf(u, 0.6f);
				float across = std::clamp(1.0f - v, 0.0f, 1.0f);
				across = across * across;

				float alpha = along * across;

				unsigned char* pPixel = &pixels[(y * size + x) * 4];
				pPixel[0] = 255;
				pPixel[1] = 255;
				pPixel[2] = 255;
				pPixel[3] = static_cast<unsigned char>(alpha * 255.0f);
			}
		}

		m_streakQuad.SetTexturePixels(pixels, size);
	}

	/// <summary>
	/// 風の線の色を設定する
	/// </summary>
	void WindSwirl::SetColor(const Color& _color)
	{
		m_color = _color;
	}

	/// <summary>
	/// 周回する速さ(ラジアン/秒)を設定する
	/// </summary>
	void WindSwirl::SetSwirlSpeed(float _swirlSpeed)
	{
		m_swirlSpeed = _swirlSpeed;
	}

	/// <summary>
	/// 周回する軸の向きを設定する。(0,1,0)で今まで通りの真上(Y軸)
	/// </summary>
	void WindSwirl::SetSwirlAxisDirection(const Vector3& _direction)
	{
		m_swirlAxisDirection = _direction;
	}

	/// <summary>
	/// 一定時間、新しい線を出し始める
	/// </summary>
	void WindSwirl::Trigger()
	{
		m_active = true;
		m_activeTimer = m_activeDuration;
	}

	/// <summary>
	/// 生きている線の年齢・周回角度を進める。m_activeがtrueの間だけ新しい線を出す
	/// </summary>
	void WindSwirl::Update(float _deltaSeconds)
	{
		//	フレームが大きく飛んだときに線を出しすぎないよう、上限をつける
		float deltaSeconds = (std::min)(_deltaSeconds, 0.05f);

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

			particle.angle += particle.swirlSpeed * deltaSeconds;
		}

		//	Trigger()から一定時間だけ新しい線を出す。出ている線自体は上でそのまま寿命まで動き続ける
		if (m_active)
		{
			m_activeTimer -= deltaSeconds;
			if (m_activeTimer <= 0.0f)
			{
				m_active = false;
			}
		}

		if (!m_active)
		{
			return;
		}

		m_spawnAccumulator += m_spawnRate * deltaSeconds;

		while (m_spawnAccumulator >= 1.0f)
		{
			m_spawnAccumulator -= 1.0f;

			auto it = std::find_if(m_particles.begin(), m_particles.end(), [](const Particle& _particle) { return !_particle.alive; });
			if (it == m_particles.end())
			{
				m_spawnAccumulator = 0.0f;
				break;
			}

			Particle& particle = *it;
			particle.angle = RandomRange(0.0f, TWO_PI);
			particle.heightRatio = RandomRange(-m_heightRatioRange, m_heightRatioRange);
			particle.swirlSpeed = m_swirlSpeed * RandomRange(0.8f, 1.2f);
			particle.age = 0.0f;
			particle.life = m_particleLife * RandomRange(0.8f, 1.2f);
			particle.sizeScale = RandomRange(0.8f, 1.2f);
			particle.alive = true;
		}
	}

	/// <summary>
	/// 生きている線を、球面上の位置(中心+半径をangle・heightRatioで割り当てた座標)に描く
	/// 進む向き(周回の接線方向)へ先端が向くように描き、出た直後と消える直前でフェードする
	/// </summary>
	void WindSwirl::Draw(const Camera& _camera)
	{
		Vector3 center = GetSRT().pos;
		float radius = GetSRT().scale.x;

		if (radius <= 0.0f)
		{
			return;
		}

		//	周回する軸(今まで通りの真上=Y軸)を、m_swirlAxisDirectionの向きへ傾ける行列。(0,1,0)なら今まで通りの見た目のまま
		Vector3 up(0.0f, 1.0f, 0.0f);
		Vector3 axisDirection = m_swirlAxisDirection;
		if (axisDirection.LengthSquared() < 0.0001f)
		{
			axisDirection = up;
		}
		axisDirection.Normalize();

		float dot = up.Dot(axisDirection);

		Matrix4x4 axisRotation = Matrix4x4::Identity;
		if (dot < -0.9999f)
		{
			//	真上と真逆の向き。回転軸が定まらないので、X軸まわりに180度回す
			axisRotation = Matrix4x4::CreateRotationX(PI);
		}
		else if (dot < 0.9999f)
		{
			Vector3 rotationAxis = up.Cross(axisDirection);
			rotationAxis.Normalize();
			float angle = std::acosf(dot);
			axisRotation = Matrix4x4::CreateFromQuaternion(Quaternion::CreateFromAxisAngle(rotationAxis, angle));
		}

		m_streakQuad.Begin();

		for (const Particle& particle : m_particles)
		{
			if (!particle.alive)
			{
				continue;
			}

			float height = particle.heightRatio * radius;
			float orbitRadiusSq = radius * radius - height * height;
			if (orbitRadiusSq <= 0.0f)
			{
				continue;
			}
			float orbitRadius = std::sqrtf(orbitRadiusSq);

			//	軸が真上(Y軸)のままの周回座標・接線方向を求めてから、傾けた軸へまとめて回す
			Vector3 localPos(std::cosf(particle.angle) * orbitRadius, height, std::sinf(particle.angle) * orbitRadius);
			Vector3 localDirection(-std::sinf(particle.angle), 0.0f, std::cosf(particle.angle));

			Vector3 pos = center + Vector3::Transform(localPos, axisRotation);

			//	周回円の接線方向(進む向き)。半径の大きさによらず単位ベクトルになる
			Vector3 direction = Vector3::Transform(localDirection, axisRotation);

			float t = particle.age / particle.life;
			float fadeIn = (std::min)(t / 0.15f, 1.0f);
			float fadeOut = 1.0f - t;

			Color color = m_color;
			color.w = m_color.w * fadeIn * fadeOut;

			float length = m_streakLength * particle.sizeScale;

			m_streakQuad.DrawStretched(_camera, pos, direction, length, m_streakWidth, color);
		}
	}
}
