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
	float4 Param;	//	x: 強調する強さ(amount)
};

//	シャープ化: 周囲のピクセルとの差を強調して輪郭をくっきりさせる(アンシャープマスク)
float4 main(PS_IN pin) : SV_TARGET
{
	float width, height;
	g_Texture.GetDimensions(width, height);
	float2 texel = float2(1.0f / width, 1.0f / height);

	float amount = Param.x;

	float4 center = g_Texture.Sample(g_SamplerState, pin.uv);
	float4 up    = g_Texture.Sample(g_SamplerState, pin.uv + float2(0.0f, -texel.y));
	float4 down  = g_Texture.Sample(g_SamplerState, pin.uv + float2(0.0f,  texel.y));
	float4 left  = g_Texture.Sample(g_SamplerState, pin.uv + float2(-texel.x, 0.0f));
	float4 right = g_Texture.Sample(g_SamplerState, pin.uv + float2( texel.x, 0.0f));

	float4 blurred = (up + down + left + right) * 0.25f;

	float4 outDiffuse;
	outDiffuse.rgb = saturate(center.rgb + (center.rgb - blurred.rgb) * amount);
	outDiffuse.a = center.a;

	return outDiffuse;
}
