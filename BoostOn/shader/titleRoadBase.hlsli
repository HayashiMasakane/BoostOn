//	道路の画像を、地面の中の位置に合わせて貼る(toonPS.hlsl から、TITLE_ROAD が定義されているときだけ取り込まれる)
//	地面のテクスチャ座標は「模様何枚目か」なので、そこから地面の中心を原点にした位置を求める。道は地面の +Z 方向に伸びる

#define GROUND_TILE_SIZE	10.0f	//	テクスチャ座標1あたりの長さ(TitleScene の Expand と合わせる)
#define GROUND_HALF_SIZE	10000.0f	//	地面の一辺の半分
#define ROAD_TEX_WIDTH		80.0f	//	画像の横幅が表す長さ
#define ROAD_TEX_LENGTH		160.0f	//	画像の縦が表す長さ(この長さで繰り返す)

float4 BaseTexColor(in PS_LIGHTING_IN In, out float3 _outGlow)
{
	_outGlow = float3(0.0f, 0.0f, 0.0f);

	float2 local = In.TexCoord * GROUND_TILE_SIZE - GROUND_HALF_SIZE;
	//	画像より外側は、端の歩道の色を続ける(横方向は clamp)
	float2 uv = float2(clamp(local.x / ROAD_TEX_WIDTH + 0.5f, 0.002f, 0.998f), local.y / ROAD_TEX_LENGTH);
	return g_Texture.Sample(g_SamplerState, uv);
}
