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
	float4 Param;	//	x: ずらす強さ(strength)
};

//	クロマティックアベレーション(色収差): 画面中心からの距離に応じてRGBをずらす
float4 main(PS_IN pin) : SV_TARGET
{
	float4 outDiffuse;

	const float2 center = float2(0.5f, 0.5f);
	float strength = Param.x;

	float2 dir = pin.uv - center;
	float2 offset = dir * strength;

	outDiffuse.r = g_Texture.Sample(g_SamplerState, pin.uv + offset).r;
	outDiffuse.g = g_Texture.Sample(g_SamplerState, pin.uv).g;
	outDiffuse.b = g_Texture.Sample(g_SamplerState, pin.uv - offset).b;
	outDiffuse.a = g_Texture.Sample(g_SamplerState, pin.uv).a;

	return outDiffuse;
}
