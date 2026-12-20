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
	float4 Param;	//	xy: ぼかし方向(横なら(1,0)、縦なら(0,1))  z: ぼかしの強さ(strength)
};

//	1方向ぼかしパス(ブラーは2・3パス目)
//	横方向と縦方向を別々に行う「ガウス風ブラー」。2回に分けることで
//	9x9のような広い範囲のぼかしを、少ないサンプル数で再現できる
float4 main(PS_IN pin) : SV_TARGET
{
	float width, height;
	g_Texture.GetDimensions(width, height);
	float2 texel = float2(1.0f / width, 1.0f / height);

	float2 dir = Param.xy;
	float strength = Param.z;

	//	中心 + 前後4方向(計9タップ)のガウス風の重み
	static const float weights[5] =
	{
		0.227027f, 0.1945946f, 0.1216216f, 0.054054f, 0.016216f,
	};

	float4 centerColor = g_Texture.Sample(g_SamplerState, pin.uv);

	//	アルファは重み付き平均せず、中心(元の)値をそのまま保つ。ぼかすのはRGBだけ
	float3 rgb = centerColor.rgb * weights[0];

	[unroll]
	for (int i = 1; i < 5; i++)
	{
		float2 offset = dir * texel * strength * (float)i;
		rgb += g_Texture.Sample(g_SamplerState, pin.uv + offset).rgb * weights[i];
		rgb += g_Texture.Sample(g_SamplerState, pin.uv - offset).rgb * weights[i];
	}

	return float4(rgb, centerColor.a);
}
