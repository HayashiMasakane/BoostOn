#include "Effect/ShockWave.h"
#include "System/Camera.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <vector>

namespace Effects
{
	namespace
	{
		//	_sizeピクセル四方の、白い画像を作る。濃さは _alphaAt(x, y) で決める(x, y は中心が0、端が±1)
		template<typename Function>
		std::vector<unsigned char> MakeAlphaImage(int _size, Function _alphaAt)
		{
			std::vector<unsigned char> pixels(_size * _size * 4);
			for (int y = 0; y < _size; ++y)
			{
				for (int x = 0; x < _size; ++x)
				{
					const float alpha = _alphaAt((x + 0.5f) / _size * 2.0f - 1.0f, (y + 0.5f) / _size * 2.0f - 1.0f);

					unsigned char* pPixel = &pixels[(y * _size + x) * 4];
					pPixel[0] = 255;
					pPixel[1] = 255;
					pPixel[2] = 255;
					pPixel[3] = static_cast<unsigned char>(std::clamp(alpha, 0.0f, 1.0f) * 255.0f);
				}
			}
			return pixels;
		}
	}

	/// <summary>
	/// 調整値を登録してCSVから読み込み、輪と筋のテクスチャをコードで作る。シェーダー・板ポリゴンはBillboardQuadが用意する
	/// </summary>
	ShockWave::ShockWave()
	{
		System::Effect::EffectSettings& settings = Settings();
		settings.Add("Height", m_params.height, -20.0f, 50.0f);
		settings.AddColorRGB("Color", m_params.color);
		settings.Add("ApexForward", m_params.apexForward, -100.0f, 200.0f);
		settings.Add("ConeStart", m_params.coneStart, 0.0f, 200.0f);
		settings.Add("ConeLength", m_params.coneLength, 1.0f, 300.0f);
		settings.Add("Slope", m_params.slope, 0.0f, 3.0f);
		settings.Add("RingCount", m_params.ringCount, 0, 32);
		settings.Add("RingInterval", m_params.ringInterval, 0.0f, 1.0f);
		settings.Add("RingSpeed", m_params.ringSpeed, 1.0f, 1000.0f);
		settings.Add("RingOpacity", m_params.ringOpacity, 0.0f, 1.0f);
		settings.Add("RingThickness", m_params.ringThickness, 0.005f, 0.5f);
		settings.Add("RingSpin", m_params.ringSpin, -50.0f, 50.0f);
		settings.Add("LineCount", m_params.lineCount, 0, 128);
		settings.Add("LineGrow", m_params.lineGrow, 0.01f, 5.0f);
		settings.Add("LineLife", m_params.lineLife, 0.02f, 5.0f);
		settings.Add("LineWidth", m_params.lineWidth, 0.0f, 20.0f);
		settings.Add("LineOpacity", m_params.lineOpacity, 0.0f, 1.0f);
		settings.Add("LineSpin", m_params.lineSpin, -50.0f, 50.0f);
		InitSettings(SETTINGS_PATH);	//	輪のテクスチャは、OnSettingsChanged()で読み込んだ太さに合わせて作られる

		CreateLineTexture();
	}

	/// <summary>
	/// 組み合わせで計算できなくなる値を直し(長さや時間の差が0以下だと、割り算ができない)、太さが変わっていれば輪の画像を作り直す
	/// </summary>
	/// <returns>直した値の数</returns>
	int ShockWave::OnSettingsChanged()
	{
		int fixedCount = 0;

		if (m_params.coneLength < m_params.coneStart + 1.0f)
		{
			std::cout << "ShockWave: ConeLength は ConeStart より1以上大きくします" << std::endl;
			m_params.coneLength = m_params.coneStart + 1.0f;
			++fixedCount;
		}
		if (m_params.lineLife < m_params.lineGrow + 0.01f)
		{
			std::cout << "ShockWave: LineLife は LineGrow より長くします" << std::endl;
			m_params.lineLife = m_params.lineGrow + 0.01f;
			++fixedCount;
		}

		//	輪の太さは、テクスチャに描き込んでいる
		if (m_params.ringThickness != m_ringTextureThickness)
		{
			CreateRingTexture();
			m_ringTextureThickness = m_params.ringThickness;
		}

		return fixedCount;
	}

	/// <summary>
	/// 細い輪の画像を作る。内側は透明にして、重なっても車や景色が隠れないようにする。角度でむらを付けて、水蒸気のように見せる
	/// </summary>
	void ShockWave::CreateRingTexture()
	{
		constexpr int size = 128;
		constexpr float ringRadius = 0.84f;		//	輪の山の位置
		const float ringWidth = m_params.ringThickness;	//	輪の太さ

		m_ringQuad.SetTexturePixels(MakeAlphaImage(size, [=](float _x, float _y)
			{
				const float distance = std::sqrtf(_x * _x + _y * _y);
				if (distance >= 1.0f)
				{
					return 0.0f;
				}
				const float offset = (distance - ringRadius) / ringWidth;
				//	角度の倍数を整数にして、一周のつなぎ目が出ないようにする
				const float angle = std::atan2f(_y, _x);
				const float unevenness = 0.75f + 0.15f * std::sinf(angle * 9.0f + 0.5f) + 0.15f * std::sinf(angle * 23.0f + 2.1f);
				return std::expf(-offset * offset) * unevenness;
			}), size);
	}

	/// <summary>
	/// 筋の画像を作る。右端(頂点側)が明るく、左(後ろ側)へ向かって薄くなる。太さ方向はやわらかく消える
	/// </summary>
	void ShockWave::CreateLineTexture()
	{
		constexpr int size = 64;

		m_lineQuad.SetTexturePixels(MakeAlphaImage(size, [](float _x, float _y)
			{
				const float along = (_x + 1.0f) * 0.5f;		//	左端が0、右端が1
				const float across = 1.0f - std::fabsf(_y);
				const float tip = std::clamp((1.0f - along) * 8.0f, 0.0f, 1.0f);	//	右端はとがらせる
				return across * across * (0.25f + 0.75f * along) * tip * std::clamp(along * 4.0f, 0.0f, 1.0f);
			}), size);
	}

	void ShockWave::Play()
	{
		m_age = 0.0f;
		m_isPlaying = true;
	}

	void ShockWave::Update(float _deltaSeconds)
	{
		if (!m_isPlaying)
		{
			return;
		}

		//	フレームが大きく飛んでも、一気に終わらないよう上限をつける
		m_age += (std::min)(_deltaSeconds, 0.05f);

		//	筋も、最後の輪も消えたら終わり
		const float ringEnd = (std::max)(m_params.ringCount - 1, 0) * m_params.ringInterval
			+ (m_params.coneLength - m_params.coneStart) / m_params.ringSpeed;
		if (m_age >= (std::max)(m_params.lineLife, ringEnd))
		{
			m_isPlaying = false;
		}
	}

	void ShockWave::Draw(const Camera& _camera)
	{
		if (!m_isPlaying)
		{
			return;
		}

		const SRT srt = GetSRT();
		const Matrix4x4 rotation = Matrix4x4::CreateRotationX(srt.rot.x) * Matrix4x4::CreateRotationY(srt.rot.y);
		const Vector3 forward = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), rotation);

		//	円すいの頂点(車の少し前)
		Vector3 apex = srt.pos + forward * m_params.apexForward;
		apex.y += m_params.height;

		DrawLines(apex, rotation);
		DrawRings(apex, rotation);
	}

	/// <summary>
	/// 円すいの面に貼り付いた筋。描き始めの位置から後ろへ一気に伸びて、薄れて消える
	/// 板を面に沿わせて置くので、車より奥にある筋は車に隠れる
	/// </summary>
	void ShockWave::DrawLines(const Vector3& _apex, const Matrix4x4& _rotation)
	{
		if (m_age >= m_params.lineLife)
		{
			return;
		}

		const float grow = std::clamp(m_age / m_params.lineGrow, 0.0f, 1.0f);
		const float end = m_params.coneStart + (m_params.coneLength - m_params.coneStart) * grow;	//	筋の後ろの端(頂点からの距離)
		if (end - m_params.coneStart < 0.5f)
		{
			return;
		}

		const Vector3 forward = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), _rotation);
		const Vector3 right = Vector3::Transform(Vector3(1.0f, 0.0f, 0.0f), _rotation);
		const Vector3 up = Vector3::Transform(Vector3(0.0f, 1.0f, 0.0f), _rotation);

		//	伸びきった後に、だんだん薄くする
		const float fade = 1.0f - std::clamp((m_age - m_params.lineGrow) / (m_params.lineLife - m_params.lineGrow), 0.0f, 1.0f);

		m_lineQuad.Begin();
		const int lineCount = m_params.lineCount;
		for (int i = 0; i < lineCount; ++i)
		{
			//	軸のまわりに等間隔に並べ、ゆっくり回す
			const float angle = TWO_PI * i / lineCount + m_age * m_params.lineSpin;
			const Vector3 outward = right * std::cosf(angle) + up * std::sinf(angle);
			const Vector3 head = _apex - forward * m_params.coneStart + outward * (m_params.coneStart * m_params.slope);	//	頂点側の端
			const Vector3 tail = _apex - forward * end + outward * (end * m_params.slope);									//	後ろの端

			//	板の横(X)を筋の向き(右端が頂点側)、縦(Y)を円すいの周の向きにして、面に貼り付ける
			Vector3 along = head - tail;
			const float lineLength = along.Length();
			along /= lineLength;
			const Vector3 side = up * std::cosf(angle) - right * std::sinf(angle);
			const Vector3 normal = along.Cross(side);

			const Matrix4x4 surface(
				along.x * lineLength, along.y * lineLength, along.z * lineLength, 0.0f,
				side.x * m_params.lineWidth, side.y * m_params.lineWidth, side.z * m_params.lineWidth, 0.0f,
				normal.x, normal.y, normal.z, 0.0f,
				0.0f, 0.0f, 0.0f, 1.0f);

			const float alpha = m_params.lineOpacity * ((i % 2 == 0) ? 1.0f : 0.65f) * fade;	//	1本おきに濃さを変えて、むらを出す
			const Color color(m_params.color.x, m_params.color.y, m_params.color.z, alpha);

			//	大きさと向きは行列に含めたので、Drawの大きさは1、回転は0
			m_lineQuad.Draw(surface, (head + tail) * 0.5f, 1.0f, 0.0f, color);
		}
	}

	/// <summary>
	/// 後ろへ流れる輪。描き始めの位置で現れて、後ろへ行くほど大きく、薄くなる
	/// </summary>
	void ShockWave::DrawRings(const Vector3& _apex, const Matrix4x4& _rotation)
	{
		const Vector3 forward = Vector3::Transform(Vector3(0.0f, 0.0f, 1.0f), _rotation);

		m_ringQuad.Begin();
		const int ringCount = m_params.ringCount;
		for (int i = 0; i < ringCount; ++i)
		{
			const float age = m_age - i * m_params.ringInterval;
			const float distance = m_params.coneStart + age * m_params.ringSpeed;	//	頂点から後ろへの距離
			if (age < 0.0f || distance >= m_params.coneLength)
			{
				continue;
			}

			const float t = (distance - m_params.coneStart) / (m_params.coneLength - m_params.coneStart);
			const float radius = distance * m_params.slope;

			const float alpha = m_params.ringOpacity * (1.0f - t * t) * std::clamp(t * 6.0f, 0.0f, 1.0f);
			const Color color(m_params.color.x, m_params.color.y, m_params.color.z, alpha);

			//	板の輪は、画像の端より内側にあるので、その分だけ大きくして、円すいの面に合わせる
			const float size = radius * 2.0f / 0.84f;

			//	板(正面が進行方向の逆を向く)を車の向きに合わせて回すと、進行方向に垂直な輪になる
			m_ringQuad.Draw(_rotation, _apex - forward * distance, size, i * 1.7f + m_age * m_params.ringSpin, color);
		}
	}
}
