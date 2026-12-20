cbuffer WorldBuffer : register(b0)
{
	matrix World;
}
cbuffer ViewBuffer : register(b1)
{
	matrix View;
}
cbuffer ProjectionBuffer : register(b2)
{
	matrix Projection;
}

struct VS_IN
{
	float4 Position	: POSITION0;
	float4 Normal	: NORMAL0;
	float4 Diffuse	: COLOR0;
	float2 TexCoord	: TEXCOORD0;
};

struct PS_IN
{
	float4 Position		: SV_POSITION;
	float3 ViewNormal	: TEXCOORD0;
};

PS_IN main(in VS_IN In)
{
	PS_IN Out;

	matrix wvp;
	wvp = mul(World, View);
	wvp = mul(wvp, Projection);

	Out.Position = mul(In.Position, wvp);

	//	法線を回転成分だけワールド→ビュー空間へ運ぶ。ビュー空間のXYは、そのまま画面上でどちら向きにずらすかになる
	float3 worldNormal = normalize(mul((float3x3)World, In.Normal.xyz));
	Out.ViewNormal = normalize(mul((float3x3)View, worldNormal));

	return Out;
}
