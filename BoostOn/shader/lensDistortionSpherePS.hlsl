Texture2D		g_SceneTexture : register(t0);
SamplerState	g_SamplerState : register(s0);

cbuffer DistortionParam : register(b0)
{
	float2 ScreenSize;	//	画面の幅・高さ(ピクセル)
	float Strength;		//	UVをずらす最大量
	float BlurStrength;	//	ぼかしの強さ。0でぼかし無し
};

struct PS_IN
{
	float4 Position		: SV_POSITION;
	float3 ViewNormal	: TEXCOORD0;
};

//	3x3(9タップ)のボックスブラー。blurPS.hlslと同じ並び
static const float2 g_BlurOffsets[9] =
{
	float2(-1.0f, -1.0f), float2(0.0f, -1.0f), float2(1.0f, -1.0f),
	float2(-1.0f,  0.0f), float2(0.0f,  0.0f), float2(1.0f,  0.0f),
	float2(-1.0f,  1.0f), float2(0.0f,  1.0f), float2(1.0f,  1.0f),
};

//	球体のレンズ越しに、奥の景色を歪ませ・ぼかして見せる
float4 main(in PS_IN In) : SV_Target
{
	float2 screenUV = In.Position.xy / ScreenSize;

	float3 normal = normalize(In.ViewNormal);

	//	ビュー空間のY+は画面の上向きだが、UVのY+は下向きなので符号を反転する
	float2 offset = float2(normal.x, -normal.y) * Strength;

	float2 sampleUV = saturate(screenUV + offset);

	float2 blurTexel = (1.0f / ScreenSize) * BlurStrength;

	float4 outDiffuse = float4(0.0f, 0.0f, 0.0f, 0.0f);
	[unroll]
	for (int i = 0; i < 9; i++)
	{
		outDiffuse += g_SceneTexture.Sample(g_SamplerState, saturate(sampleUV + g_BlurOffsets[i] * blurTexel));
	}
	outDiffuse /= 9.0f;
	outDiffuse.a = 1.0f;

	return outDiffuse;
}
