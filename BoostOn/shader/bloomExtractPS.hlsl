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
	float4 Param;	//	x: 閾値(threshold)  y: 明るさ値の滑らかさ(knee)
};

//	輝度抽出パス(ブルームの1パス目)
//	シーンの色から「閾値を超えた明るい部分」だけを滑らかに抜き出す
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	float luminance = dot(color.rgb, float3(0.2126f, 0.7152f, 0.0722f));

	float threshold = Param.x;
	float knee = max(Param.y, 1e-4f);

	//	閾値付近をsmoothstepで滑らかにし、抽出の境目が硬くならないようにする
	float soft = smoothstep(threshold - knee, threshold + knee, luminance);

	return float4(color.rgb * soft, 1.0f);
}
