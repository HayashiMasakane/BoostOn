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
	float4 Param;	//	x: 明るさ(brightness)  y: コントラスト(contrast)  z: 彩度(saturation)
};

//	色調補正: 明るさ・コントラスト・彩度を調整する
float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);

	float brightness = Param.x;
	float contrast = Param.y;
	float saturation = Param.z;

	//	明るさ
	float3 col = color.rgb + brightness;

	//	コントラスト(0.5を軸に伸縮)
	col = (col - 0.5f) * contrast + 0.5f;

	//	彩度(輝度とのブレンドで調整)
	float gray = dot(col, float3(0.299f, 0.587f, 0.114f));
	col = lerp(float3(gray, gray, gray), col, saturation);

	float4 outDiffuse;
	outDiffuse.rgb = saturate(col);
	outDiffuse.a = color.a;

	return outDiffuse;
}
