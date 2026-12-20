#include "common.hlsl"

//	トゥーンシェーダ用の頂点シェーダ
//	頂点ごとのライティングはせず、ベースの色・ワールド座標・ワールド法線だけをピクセルシェーダへ渡す
//	(陰影の段階分けはtoonPS.hlslがピクセルごとに行う)
PS_LIGHTING_IN main(in VS_IN In)
{
	PS_LIGHTING_IN Out;

	matrix wvp = mul(World, View);
	wvp = mul(wvp, Projection);

	//	法線変換行列(拡縮を取り除く)
	float3x3 normalMatrix = Inverse3x3(float3x3(World._11, World._12, World._13,
	                                            World._21, World._22, World._23,
	                                            World._31, World._32, World._33));
	normalMatrix = transpose(normalMatrix);

	float3 worldNormal = normalize(mul(In.Normal.xyz, normalMatrix));

	Out.Position = mul(In.Position, wvp);
	Out.Diffuse = float4(In.Diffuse.rgb * Material.Diffuse.rgb, In.Diffuse.a * Material.Diffuse.a);
	Out.TexCoord = In.TexCoord;
	Out.WorldPos = mul(In.Position, World).xyz;
	Out.Normal = worldNormal;

	return Out;
}
