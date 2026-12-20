//	GY31方式の実験用。common.hlslは使わず、Materialの分岐も頂点色の乗算もしない

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

Texture2D		g_SceneTexture : register(t0);	//	ぼかす前の元のシーン
Texture2D		g_BloomTexture : register(t1);	//	ぼかし済みの発光テクスチャ
SamplerState	g_SamplerState : register(s0);

cbuffer PostProcessParam : register(b7)
{
	float4 Param;	//	x: ブルームの強さ(intensity)
};

//	合成パス(ブルームの最終パス)
//	元のシーンに、ぼかした発光成分を強さをかけて加算し、光の滲みを表現する
float4 main(PS_IN pin) : SV_TARGET
{
	float4 sceneColor = g_SceneTexture.Sample(g_SamplerState, pin.uv);
	float4 bloomColor = g_BloomTexture.Sample(g_SamplerState, pin.uv);

	float intensity = Param.x;

	return float4(sceneColor.rgb + bloomColor.rgb * intensity, sceneColor.a);
}
