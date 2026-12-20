//	GY31方式の実験用。common.hlslは使わない(分岐(TextureEnable)は復活させない)
//	ただし色付け(EngineFlareの発光色・GroundDust/WindSwirlのフェード等)を使えるよう、
//	Material.Diffuseの掛け算だけを無条件で戻す

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

//	common.hlslのMATERIAL構造体と同じバイトレイアウト(80バイト)。C++側のMaterial::SetGPU()/SetMaterial()が
//	この並びでb3へ送ってくるので、Diffuseを正しいオフセットで読むためにTextureEnable・Dummyまで含めて宣言する
cbuffer MaterialBuffer : register(b3)
{
	float4 Ambient;
	float4 Diffuse;
	float4 Specular;
	float4 Emission;
	float Shininess;
	bool TextureEnable;
	float2 Dummy;
};

float4 main(PS_IN pin) : SV_TARGET
{
	float4 color = g_Texture.Sample(g_SamplerState, pin.uv);
	color *= Diffuse;

	//	透明処理をこっちで
	if (color.a < 0.1f)
	{
		discard;
	}

	return color;
}
