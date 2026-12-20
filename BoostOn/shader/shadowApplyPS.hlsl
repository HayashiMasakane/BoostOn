//	影の合成用ピクセルシェーダ。画素のワールド座標を深度から求め、太陽から見えなければ下の色を暗くする
//	出力は下の色に掛ける色(影でなければ白)

//	System/ShadowMap.h の ConstantData と並びを揃える
cbuffer ShadowBuffer : register(b12)
{
	matrix InvViewProjection;
	matrix LightViewProjection;
	float4 ToLight;			//	xyz = 太陽の方向, w = 深度の余裕
	float4 CameraPosition;	//	xyz = カメラの位置, w = 1 / シャドウマップの画素数
	float4 Viewport;		//	x,y = 描画先の左上, z,w = 描画先の大きさ
	float4 ShadowColor;		//	rgb = 影の色(下の色に掛ける), a = 影の縁のなめらかさ(小さいほどくっきり)
};

Texture2D<float> SceneDepth : register(t0);	//	カメラから見た深度
Texture2D<float> ShadowDepth : register(t1);	//	太陽から見た深度
SamplerComparisonState CompareSampler : register(s1);

#define FACE_MIN		0.05f	//	太陽に背を向けた面はトゥーンで暗くなっているので、重ねて暗くしない

float4 main(float4 position : SV_Position) : SV_Target
{
	float depth = SceneDepth.Load(int3(position.xy, 0));

	float2 uv = (position.xy - Viewport.xy) / Viewport.zw;
	float4 clip = float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, depth, 1.0f);
	float4 world = mul(clip, InvViewProjection);
	world.xyz /= world.w;

	//	隣の画素との差から面の向きを求める(カメラ側を向くようにそろえる)
	float3 normal = cross(ddx(world.xyz), ddy(world.xyz));
	normal = normalize(normal);
	if (dot(normal, CameraPosition.xyz - world.xyz) < 0.0f)
	{
		normal = -normal;
	}

	//	空(何も描かれていない画素)と、太陽に背を向けた面はそのまま
	if (depth >= 1.0f || dot(normal, ToLight.xyz) < FACE_MIN)
	{
		return float4(1.0f, 1.0f, 1.0f, 1.0f);
	}

	float4 light = mul(float4(world.xyz, 1.0f), LightViewProjection);
	float2 shadowUV = float2(light.x * 0.5f + 0.5f, 0.5f - light.y * 0.5f);

	//	影を作る範囲の外は日なた
	if (any(shadowUV < 0.0f) || any(shadowUV > 1.0f) || light.z < 0.0f || light.z > 1.0f)
	{
		return float4(1.0f, 1.0f, 1.0f, 1.0f);
	}

	//	周りの4点を調べて、太陽が見える割合を出す
	float texel = CameraPosition.w;
	float compare = light.z - ToLight.w;
	float visible = 0.0f;
	visible += ShadowDepth.SampleCmpLevelZero(CompareSampler, shadowUV + float2(-0.5f, -0.5f) * texel, compare);
	visible += ShadowDepth.SampleCmpLevelZero(CompareSampler, shadowUV + float2( 0.5f, -0.5f) * texel, compare);
	visible += ShadowDepth.SampleCmpLevelZero(CompareSampler, shadowUV + float2(-0.5f,  0.5f) * texel, compare);
	visible += ShadowDepth.SampleCmpLevelZero(CompareSampler, shadowUV + float2( 0.5f,  0.5f) * texel, compare);
	visible *= 0.25f;

	//	トゥーンに合わせて、影か日なたかをはっきり分ける
	float lit = smoothstep(0.5f - ShadowColor.a, 0.5f + ShadowColor.a, visible);

	return float4(lerp(ShadowColor.rgb, float3(1.0f, 1.0f, 1.0f), lit), 1.0f);
}
