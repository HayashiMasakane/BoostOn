//	エフェクト間ブレンド用。2つのエフェクト結果(t0=遷移元, t1=遷移先)をtでlerpする

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

Texture2D		g_FromTexture : register(t0);	//	遷移元エフェクトを適用した結果
Texture2D		g_ToTexture : register(t1);		//	遷移先エフェクトを適用した結果
SamplerState	g_SamplerState : register(s0);

cbuffer PostProcessParam : register(b7)
{
	float4 Param;	//	x: ブレンド率(0=遷移元 〜 1=遷移先)
};

float4 main(PS_IN pin) : SV_TARGET
{
	float4 fromColor = g_FromTexture.Sample(g_SamplerState, pin.uv);
	float4 toColor = g_ToTexture.Sample(g_SamplerState, pin.uv);

	return lerp(fromColor, toColor, saturate(Param.x));
}
