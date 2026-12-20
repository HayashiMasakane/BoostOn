//	放射状ブラー(ラジアルブラー)によるモーションブラー。common.hlslは使わない

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

Texture2D		g_Texture : register(t0);
SamplerState	g_SamplerState : register(s0);

cbuffer PostProcessParam : register(b7)
{
	float4 Param;	//	x: ぼかしの強さ(strength)  yz: ブラーの中心UV(画面中央なら(0.5,0.5))
};

//	中心から外へ流れるようなブラー。中心に近いほど弱く、画面端ほど強くなる(スピード感の表現)
float4 main(PS_IN pin) : SV_TARGET
{
	static const int SAMPLE_COUNT = 12;

	float strength = Param.x;
	float2 center = Param.yz;

	float4 centerColor = g_Texture.Sample(g_SamplerState, pin.uv);

	//	中心へ向かうベクトル。距離に比例するので、端ほどサンプル間隔が広がる
	float2 toCenter = center - pin.uv;

	float3 rgb = centerColor.rgb;

	[unroll]
	for (int i = 1; i < SAMPLE_COUNT; i++)
	{
		float t = (float)i / (float)(SAMPLE_COUNT - 1);
		rgb += g_Texture.Sample(g_SamplerState, pin.uv + toCenter * strength * t).rgb;
	}
	rgb /= (float)SAMPLE_COUNT;

	//	アルファは元の値を保つ(ぼかすのはRGBだけ)
	return float4(rgb, centerColor.a);
}
