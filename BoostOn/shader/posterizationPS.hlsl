//	GY31方式の実験用。common.hlslは使わず、Materialの分岐も頂点色の乗算もしない

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

Texture2D		g_Texture : register(t0);
SamplerState	g_SamplerState : register(s0);

cbuffer PostProcessParam : register(b7)
{
	float4 Param;	//	x: 色相の段階数  y: 彩度の段階数  z: 明度の段階数
};

float3 RGBToHSV(float3 rgb);
float3 HSVToRGB(float3 hsv);

//	ポスタリゼーション: 色の階調(HSV)を段階的に間引いてイラスト風にする
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	float3 hsv = RGBToHSV(color.rgb);

	float3 tone = Param.xyz;
	hsv *= tone;
	hsv += 0.5f;
	hsv = floor(hsv);
	hsv /= tone;

	float4 outDiffuse;
	outDiffuse.rgb = HSVToRGB(hsv);
	outDiffuse.a = color.a;

	return outDiffuse;
}

float3 RGBToHSV(float3 rgb)
{
	float maxC = max(rgb.r, max(rgb.g, rgb.b));
	float minC = min(rgb.r, min(rgb.g, rgb.b));

	float h = maxC - minC;
	if (h > 0.0f)
	{
		if (maxC == rgb.r)
		{
			h = (rgb.g - rgb.b) / h;
			if (h < 0.0f)
			{
				h += 6.0f;
			}
		}
		else if (maxC == rgb.g)
		{
			h = 2.0f + (rgb.b - rgb.r) / h;
		}
		else
		{
			h = 4.0f + (rgb.r - rgb.g) / h;
		}
	}

	h /= 6.0f;

	float s = (maxC - minC);
	if (maxC != 0.0f)
	{
		s /= maxC;
	}

	float v = maxC;

	return float3(h, s, v);
}

float3 HSVToRGB(float3 hsv)
{
	float h = hsv.x;
	float s = hsv.y;
	float v = hsv.z;

	float r = v;
	float g = v;
	float b = v;

	if (s > 0.0f)
	{
		h *= 6.0f;
		int i = (int)h;
		float f = h - (float)i;

		switch (i)
		{
		default:
		case 0:
			g *= 1.0f - s * (1.0f - f);
			b *= 1.0f - s;
			break;

		case 1:
			r *= 1.0f - s * f;
			b *= 1.0f - s;
			break;

		case 2:
			r *= 1.0f - s;
			b *= 1.0f - s * (1.0f - f);
			break;

		case 3:
			r *= 1.0f - s;
			g *= 1.0f - s;
			break;

		case 4:
			r *= 1.0f - s * (1.0f - f);
			g *= 1.0f - s;
			break;

		case 5:
			g *= 1.0f - s;
			b *= 1.0f - s * f;
			break;
		}
	}

	return float3(r, g, b);
}
