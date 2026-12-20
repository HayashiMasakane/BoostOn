//	空を貼るドーム(カメラを中心にした球)の頂点シェーダ(空とビル群で使う)
//	頂点バッファを使わずに、頂点番号から球の内側の面を作る(TRIANGLELIST、SLICES x STACKS x 6 頂点)
//	色と画像は、ピクセルシェーダが画素の向きから決めて、ドームの内側に貼ったように描く

//	System/SkyDome.h の ConstantData と並びを揃える
cbuffer SkyBuffer : register(b12)
{
	matrix InvViewProjection;
	float4 CameraPosition;	//	xyz = カメラの位置
	float4 ToSun;
	float4 Viewport;
	float4 HorizonColor;
	float4 ZenithColor;
	float4 SunColor;
	float4 City;
	matrix ViewProjection;	//	ワールド座標 → クリップ座標
};

#define SLICES	32		//	横の分割数(SkyDome.cpp の DOME_SLICES と揃える)
#define STACKS	16		//	縦の分割数(SkyDome.cpp の DOME_STACKS と揃える)
#define RADIUS	100.0f	//	ニアクリップとファークリップの間ならよい(深度は使わない)
#define PI		3.1415927f

float4 main(uint id : SV_VertexID) : SV_Position
{
	//	1マス = 三角形2枚 = 6頂点
	static const uint2 CORNERS[6] = { uint2(0, 0), uint2(1, 0), uint2(0, 1), uint2(0, 1), uint2(1, 0), uint2(1, 1) };
	uint cell = id / 6;
	uint2 corner = CORNERS[id % 6];

	float yaw = 2.0f * PI * (float)(cell % SLICES + corner.x) / SLICES;
	float pitch = PI * (float)(cell / SLICES + corner.y) / STACKS;	//	0 = 真上, PI = 真下
	float3 direction = float3(sin(pitch) * sin(yaw), cos(pitch), sin(pitch) * cos(yaw));

	return mul(float4(CameraPosition.xyz + direction * RADIUS, 1.0f), ViewProjection);
}
