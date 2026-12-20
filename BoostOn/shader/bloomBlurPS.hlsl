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
	float4 Param;	//	x: ぼかしの強さ(strength)
};

//	簡単なボックスブラー(3x3)
float4 main(PS_IN pin) : SV_TARGET
{
	float width, height;
	g_Texture.GetDimensions(width, height);

	float2 texel = float2(1.0f / width, 1.0f / height);

	float strength = Param.x;
	float2 blurTexel = texel * strength;

	static const float2 offsets[9] =
	{
		float2(-1.0f, -1.0f), float2(0.0f, -1.0f), float2(1.0f, -1.0f),
		float2(-1.0f,  0.0f), float2(0.0f,  0.0f), float2(1.0f,  0.0f),
		float2(-1.0f,  1.0f), float2(0.0f,  1.0f), float2(1.0f,  1.0f),
	};

	float4 outDiffuse = float4(0.0f, 0.0f, 0.0f, 0.0f);

	[unroll]
	for (int i = 0; i < 9; i++)
	{
		outDiffuse += g_Texture.Sample(g_SamplerState, pin.uv + offsets[i] * blurTexel);
	}
	outDiffuse /= 9.0f;

	return outDiffuse;
}
