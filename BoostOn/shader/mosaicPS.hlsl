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
	float4 Param;	//	x: 横方向のブロック数  y: 縦方向のブロック数
};

//	モザイク: UV座標を格子状に量子化して解像度を落として見せる
float4 main(PS_IN pin) : SV_TARGET
{
	float2 blockCount = Param.xy;

	float2 uv = pin.uv * blockCount;
	uv = floor(uv);
	uv /= blockCount;

	return g_Texture.Sample(g_SamplerState, uv);
}
