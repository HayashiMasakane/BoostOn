//	空のピクセルシェーダ。画素が向いている方向の高さで色を変え、太陽の方向に丸い太陽を描く(ビル群は、この後に skyCityPS.hlsl で重ねる)

//	System/SkyDome.h の ConstantData と並びを揃える
cbuffer SkyBuffer : register(b12)
{
	matrix InvViewProjection;
	float4 CameraPosition;	//	xyz = カメラの位置, w = 太陽を描くなら1
	float4 ToSun;			//	xyz = 太陽の方向
	float4 Viewport;		//	x,y = 描画先の左上, z,w = 描画先の大きさ
	float4 HorizonColor;	//	rgb = 地平線の色
	float4 ZenithColor;		//	rgb = 真上の色
	float4 SunColor;		//	rgb = 太陽の色, a = 太陽の半径の角度のコサイン
};

#define SUN_EDGE		0.0001f		//	太陽の縁のなめらかさ

float4 main(float4 position : SV_Position) : SV_Target
{
	float2 uv = (position.xy - Viewport.xy) / Viewport.zw;
	float4 farPoint = mul(float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 1.0f, 1.0f), InvViewProjection);
	float3 direction = normalize(farPoint.xyz / farPoint.w - CameraPosition.xyz);

	//	地平線の近くほど色が急に変わる
	float height = sqrt(saturate(direction.y));
	float3 color = lerp(HorizonColor.rgb, ZenithColor.rgb, height);

	float sun = smoothstep(SunColor.a - SUN_EDGE, SunColor.a + SUN_EDGE, dot(direction, ToSun.xyz));
	color = lerp(color, SunColor.rgb, sun * CameraPosition.w);

	return float4(color, 1.0f);
}
