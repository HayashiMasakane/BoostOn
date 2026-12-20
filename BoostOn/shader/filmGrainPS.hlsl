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
	float4 Param;	//	x: ノイズの強さ(intensity)
};

//	UV座標から疑似乱数を生成する
float Rand(float2 co)
{
	return frac(sin(dot(co, float2(12.9898f, 78.233f))) * 43758.5453f);
}

//	フィルムグレイン: ランダムなノイズを加算してざらついた質感をつける
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	float intensity = Param.x;
	float noise = (Rand(pin.uv) - 0.5f) * intensity;

	float4 outDiffuse;
	outDiffuse.rgb = saturate(color.rgb + noise);
	outDiffuse.a = color.a;

	return outDiffuse;
}
