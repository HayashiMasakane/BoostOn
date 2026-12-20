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
	float4 Param;	//	x: 赤の掛け率  y: 緑の掛け率  z: 青の掛け率
};

//	セピア: グレースケール化してから指定した色味に補正する
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	float gray = color.r * 0.3f + color.g * 0.6f + color.b * 0.1f;

	float4 outDiffuse;
	outDiffuse.r = gray * Param.x;
	outDiffuse.g = gray * Param.y;
	outDiffuse.b = gray * Param.z;
	outDiffuse.a = color.a;

	return outDiffuse;
}
