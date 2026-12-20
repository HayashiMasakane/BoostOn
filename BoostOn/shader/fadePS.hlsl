// Pixel shader for screen fade: outputs Material.Diffuse as is (no discard, no texture)

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

// same layout as MATERIAL in common.hlsl (register b3)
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
	return Diffuse;
}
