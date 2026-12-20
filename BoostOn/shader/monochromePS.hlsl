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
	float4 Param;	//	x: 赤の重み  y: 緑の重み  z: 青の重み
};

//	モノクロ: 輝度に変換してグレースケールにする
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	float gray = dot(color.rgb, Param.xyz);

	float4 outDiffuse;
	outDiffuse.rgb = gray;
	outDiffuse.a = color.a;

	return outDiffuse;
}
