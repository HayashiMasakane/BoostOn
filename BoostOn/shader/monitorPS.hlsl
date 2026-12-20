//	モニターの画面用。オフスクリーンの映像をそのまま出す(アルファは使わず、常に不透明)

//	頂点シェーダー(unlitTextureVS)から受け取る値
struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

//	t0: モニターに映す絵　s0: テクスチャの読み方
Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

float4 main(PS_IN pin) : SV_TARGET
{
	return float4(g_Texture.Sample(g_SamplerState, pin.uv).rgb, 1.0f);
}
