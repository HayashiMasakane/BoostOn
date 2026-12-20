//	ビル群のピクセルシェーダ。描き終えた空の上に半透明合成で重ねる
//	横は向いている方角、縦は地平線からの角度で画像の位置を決める(スカイドームの内側に貼るのと同じ見え方)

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
	float4 City;			//	x = ビル群の画像を貼る高さ(ラジアン)
};

Texture2D CityTexture : register(t0);	//	横が360度ぶんのビル群の画像
SamplerState CitySampler : register(s0);

#define TWO_PI			6.2831853f

float4 main(float4 position : SV_Position) : SV_Target
{
	float2 uv = (position.xy - Viewport.xy) / Viewport.zw;
	float4 farPoint = mul(float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 1.0f, 1.0f), InvViewProjection);
	float3 direction = normalize(farPoint.xyz / farPoint.w - CameraPosition.xyz);

	//	画像(8:1)は高さ45度で一周ぶん。低く貼るときは横に何回か繰り返して、縦横比を保つ(継ぎ目が出ないように整数回)
	float repeat = max(1.0f, round(radians(45.0f) / City.x));
	float u = atan2(direction.x, direction.z) / TWO_PI * repeat;
	float v = 1.0f - asin(clamp(direction.y, -1.0f, 1.0f)) / City.x;
	//	画像より上は何も描かない。地平線より下は画像の一番下の色を続ける(下は clamp)
	clip(v);
	//	方角が一周する所でミップが乱れないように、ミップ0を指定して読む(SampleLevel)
	return CityTexture.SampleLevel(CitySampler, float2(u, min(v, 0.999f)), 0.0f);
}
