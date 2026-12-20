#include "Effect/EngineFlare.h"
#include "System/Camera.h"
#include <algorithm>
#include <cmath>
#include <vector>

namespace Effects
{
	/// <summary>
	/// グロー用と線用のテクスチャを用意する。シェーダー・板ポリゴンはBillboardQuadが用意する
	/// </summary>
	EngineFlare::EngineFlare()
	{
		CreateGlowTexture();
		CreateStreakTexture();

		//	強さ(m_intensity)はプレイヤーが毎フレーム決めるので、登録しない
		//	線は1本で左右のずれが無いため、間隔と開き(m_streakSpacing, m_streakFan)も登録しない
		System::Effect::EffectSettings& settings = Settings();
		settings.AddColor("HaloColor", m_haloColor);
		settings.AddColor("CoreColor", m_coreColor);
		settings.Add("HaloSize", m_haloSize, 0.0f, 100.0f);
		settings.Add("CoreSize", m_coreSize, 0.0f, 100.0f);
		settings.Add("FlickerSpeed", m_flickerSpeed, 0.0f, 200.0f);
		settings.Add("FlickerAmount", m_flickerAmount, 0.0f, 1.0f);
		settings.AddColor("StreakColor", m_streakColor);
		settings.AddColor("StreakMidColor", m_streakMidColor);
		settings.AddColor("StreakCoreColor", m_streakCoreColor);
		settings.Add("StreakLength", m_streakLength, 0.0f, 300.0f);
		settings.Add("StreakWidth", m_streakWidth, 0.0f, 30.0f);
		settings.Add("StreakGlowWidth", m_streakGlowWidth, 0.0f, 30.0f);
		settings.Add("StreakMidWidth", m_streakMidWidth, 0.0f, 30.0f);
		settings.Add("StreakCoreWidth", m_streakCoreWidth, 0.0f, 30.0f);
		settings.Add("StreakMidLengthRate", m_streakMidLengthRate, 0.0f, 1.0f);
		settings.Add("StreakCoreLengthRate", m_streakCoreLengthRate, 0.0f, 1.0f);
		settings.Add("StreakFollowSpeed", m_streakFollowSpeed, 0.0f, 100.0f);
		settings.Add("StreakFlickerAmount", m_streakFlickerAmount, 0.0f, 1.0f);
		InitSettings("Data/Effect/EngineFlare.csv");
	}

	/// <summary>
	/// 中心が明るく、端に向かって透明になる丸いグラデーションのテクスチャをコードで作る
	/// 素材ファイルは使わない
	/// </summary>
	void EngineFlare::CreateGlowTexture()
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

				//	中心が1、円の縁が0になる二乗の減衰
				float falloff = std::clamp(1.0f - distance, 0.0f, 1.0f);
				float alpha = falloff * falloff;

				unsigned char* pPixel = &pixels[(y * size + x) * 4];
				pPixel[0] = 255;
				pPixel[1] = 255;
				pPixel[2] = 255;
				pPixel[3] = static_cast<unsigned char>(alpha * 255.0f);
			}
		}

		m_quad.SetTexturePixels(pixels, size);
	}

	/// <summary>
	/// 線用のテクスチャをコードで作る
	/// 右端(先端)が最も明るく太く、左(尾)へ向かって細く透明になる。先端は少しだけ丸めて、板の切れ目が見えないようにする
	/// </summary>
	void EngineFlare::CreateStreakTexture()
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

				float along = std::powf(u, 0.8f);
				float tip = std::clamp((1.0f - u) * 10.0f, 0.0f, 1.0f);

				//	線の半分の太さは尾で少し細く、先端で太くなる。太い棒に見えるよう、中心は縁の手前まで一定の明るさにする
				float halfWidth = 0.7f + 0.3f * u;
				float across = std::clamp((1.0f - v / halfWidth) * 2.5f, 0.0f, 1.0f);

				float alpha = along * tip * across;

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
	/// 光の強さを設定する
	/// </summary>
	/// <param name="_intensity">0で消灯、1で通常、1を超えるとブースト時のように大きく明るくなる</param>
	void EngineFlare::SetIntensity(float _intensity)
	{
		m_intensity = (std::max)(_intensity, 0.0f);
	}

	float EngineFlare::GetIntensity() const
	{
		return m_intensity;
	}

	/// <summary>
	/// 光の色を設定する。芯の色は、この色を白へ寄せて作る
	/// </summary>
	/// <param name="_color">外側の光の輪(ハロ)の色</param>
	void EngineFlare::SetColor(const Color& _color)
	{
		m_haloColor = _color;
		m_coreColor = Color::Lerp(_color, Color(1.0f, 1.0f, 1.0f, 1.0f), 0.7f);
	}

	/// <summary>
	/// ゆらめき用の時間を進め、線の長さに使う強さを、設定された強さへ滑らかに近づける
	/// </summary>
	void EngineFlare::Update(float _deltaSeconds)
	{
		m_time += _deltaSeconds;

		float follow = (std::min)(m_streakFollowSpeed * _deltaSeconds, 1.0f);
		m_smoothIntensity += (m_intensity - m_smoothIntensity) * follow;
	}

	/// <summary>
	/// 線・ハロ・コアを、カメラの方を向けて描く
	/// </summary>
	void EngineFlare::Draw(const Camera& _camera)
	{
		if (m_intensity <= 0.0f)
		{
			return;
		}

		Matrix4x4 billboard = System::Effect::BillboardQuad::CreateBillboardMatrix(_camera);

		Vector3 pos = GetSRT().pos;

		//	速さの違う2つのサイン波を混ぜて、規則的に見えないゆらめきを作る
		float flicker = 1.0f + m_flickerAmount * (0.6f * std::sinf(m_time * m_flickerSpeed) + 0.4f * std::sinf(m_time * m_flickerSpeed * 2.3f + 1.3f));
		float power = m_intensity * flicker;

		DrawStreaks(_camera, power);

		m_quad.Begin();

		//	強さに応じて大きさと明るさを変える(明るさは1.5を上限にして、色が飽和しすぎないようにする)
		float alpha = (std::min)(power, 1.5f);

		Color haloColor = m_haloColor;
		haloColor.w *= alpha;
		m_quad.Draw(billboard, pos, m_haloSize * power, 0.0f, haloColor);

		Color coreColor = m_coreColor;
		coreColor.w *= alpha;
		m_quad.Draw(billboard, pos, m_coreSize * power, 0.0f, coreColor);
	}

	/// <summary>
	/// 排気口から車の後ろへ伸びる光の線を、1本ずつ描く
	/// 1本につき、にじみ・赤い棒・オレンジの層・白い芯の4枚を、内側ほど細く短くして重ねる
	/// 長さは滑らかにした強さに比例し、線ごとの割合と時間のゆらぎで少しずつ変わる
	/// </summary>
	/// <param name="_camera">描画に使うカメラ</param>
	/// <param name="_power">ゆらめきを含めた光の強さ</param>
	void EngineFlare::DrawStreaks(const Camera& _camera, float _power)
	{
		//	坂・空中での前後の傾きや左右の傾きも含めた車体の向きで、後ろと右を求める(Player::GetBodyPointと同じ回転)
		const Vector3& rot = GetSRT().rot;
		Matrix4x4 rotation = Matrix4x4::CreateFromYawPitchRoll(rot.y, rot.x, rot.z);
		Vector3 back = Vector3::TransformNormal(Vector3(0.0f, 0.0f, -1.0f), rotation);
		Vector3 right = Vector3::TransformNormal(Vector3(1.0f, 0.0f, 0.0f), rotation);

		float alpha = (std::min)(_power, 1.5f);

		Color glowColor = m_streakColor;
		glowColor.w *= alpha * 0.6f;

		Color bodyColor = m_streakColor;
		bodyColor.w *= alpha;

		Color midColor = m_streakMidColor;
		midColor.w *= alpha;

		Color coreColor = m_streakCoreColor;
		coreColor.w *= alpha;

		m_streakQuad.Begin();

		for (int i = 0; i < STREAK_COUNT; ++i)
		{
			float side = m_streakOffsets[i];

			Vector3 head = GetSRT().pos + right * (side * m_streakSpacing);

			//	外側の線ほど、後ろへ行くにつれて少しだけ外へ開く
			Vector3 direction = back + right * (side * m_streakFan);
			direction.Normalize();

			float flicker = 1.0f + m_streakFlickerAmount * (0.6f * std::sinf(m_time * 30.0f + m_streakPhases[i]) + 0.4f * std::sinf(m_time * 71.0f + m_streakPhases[i] * 1.7f));
			float length = m_streakLength * m_smoothIntensity * m_streakLengthScales[i] * flicker;

			//	線は先端が排気口側にあり、後ろへ伸びる。DrawStretched()は先端が進む向きを受け取るので、後ろとは逆の向きを渡す
			//	外側から順に、にじみ・赤い棒・オレンジの層・白い芯を重ねる。内側ほど細く短い
			m_streakQuad.DrawStretched(_camera, head, -direction, length, m_streakGlowWidth, glowColor);
			m_streakQuad.DrawStretched(_camera, head, -direction, length, m_streakWidth, bodyColor);
			m_streakQuad.DrawStretched(_camera, head, -direction, length * m_streakMidLengthRate, m_streakMidWidth, midColor);
			m_streakQuad.DrawStretched(_camera, head, -direction, length * m_streakCoreLengthRate, m_streakCoreWidth, coreColor);
		}
	}
}
