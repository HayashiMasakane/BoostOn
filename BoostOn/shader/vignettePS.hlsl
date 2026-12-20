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
	float4 Param;	//	x: 暗くなり始める半径(radius)  y: 暗くなる範囲の広さ(softness)
};

//	ビネット: 画面中心からの距離に応じて周辺を暗くする
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	const float2 center = float2(0.5f, 0.5f);
	float radius = Param.x;
	float softness = Param.y;

	float dist = length(pin.uv - center);
	float vignette = 1.0f - smoothstep(radius, radius + softness, dist);

	float4 outDiffuse;
	outDiffuse.rgb = color.rgb * vignette;
	outDiffuse.a = color.a;

	return outDiffuse;
}
