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

struct MATERIAL
{
	float4 Ambient;
	float4 Diffuse;
	float4 Specular;
	float4 Emission;
	float Shininess;
	bool TextureEnable;
	float2 Dummy;
};

cbuffer MaterialBuffer : register(b3)
{
	MATERIAL Material;
}

struct LIGHT
{
	bool Enable;					// 使用するか否か
	bool3 Dummy;					// PADDING
	float4 Direction;				// 方向
	float4 Diffuse;					// 拡散反射用の光の強さ
	float4 Ambient;					// 環境光用の光の強さ
};

#define MAX_LIGHT 4
cbuffer LightBuffer : register(b4)
{
    LIGHT Lights[MAX_LIGHT];
};

struct SPOTLIGHT
{
	bool Enable;					// 使用するか否か
	bool3 Dummy;					// PADDING
	float4 Position;				// ワールド座標での位置
	float4 Direction;				// 照射方向
	float4 Diffuse;					// 光の色
	float Range;					// 光が届く距離
	float Angle;					// 照射角度（ラジアン）
	float2 Dummy2;					// PADDING
};

#define MAX_SPOTLIGHT 64
cbuffer SpotLightBuffer : register(b7)
{
    SPOTLIGHT SpotLights[MAX_SPOTLIGHT];
};

struct POINTLIGHT
{
	bool Enable;					// 使用するか否か
	bool3 Dummy;					// PADDING
	float4 Position;				// ワールド座標での位置
	float4 Diffuse;					// 光の色
	float Range;					// 光が届く距離
	float3 Dummy2;					// PADDING
};

#define MAX_POINTLIGHT 32
cbuffer PointLightBuffer : register(b8)
{
    POINTLIGHT PointLights[MAX_POINTLIGHT];
};

struct AREALIGHT
{
	bool Enable;					// 使用するか否か
	bool3 Dummy;					// PADDING
	float4 Position;				// 発光面の中心位置
	float4 Normal;					// 発光面の法線（表向きの方向）
	float4 Right;					// 発光面の右方向単位ベクトル
	float4 Up;						// 発光面の上方向単位ベクトル
	float4 Diffuse;					// 光の色
	float Width;					// 発光面の幅
	float Height;					// 発光面の高さ
	float Range;					// 光が届く距離
	float Dummy2;					// PADDING
};

#define MAX_AREALIGHT 16
cbuffer AreaLightBuffer : register(b9)
{
    AREALIGHT AreaLights[MAX_AREALIGHT];
};

//	各種類の、今フレーム使うライトの数(配列の0番から詰めてある)。ライトのループはこの数だけ回す
cbuffer LightCountBuffer : register(b13)
{
    int SpotLightCount;
    int PointLightCount;
    int AreaLightCount;
    int LightCountPadding;
};

#define MAX_BONE 400
cbuffer BoneMatrixBuffer : register(b5)
{
    matrix BoneMatrix[MAX_BONE];
}

cbuffer LINEWIDTH : register(b6)
{
    float LineWidth;
    float3 PADDING;
};


struct VS_IN
{
	float4 Position		: POSITION0;
	float4 Normal		: NORMAL0;
	float4 Diffuse		: COLOR0;
	float2 TexCoord		: TEXCOORD0;
};

struct VSONESKIN_IN
{
    float4 Position		: POSITION0;
    float4 Normal		: NORMAL0;
    float4 Diffuse		: COLOR0;
    float2 TexCoord		: TEXCOORD0;
    int4   BoneIndex	: BONEINDEX;
    float4 BoneWeight	: BONEWEIGHT;
};

struct PS_IN
{
	float4 Position		: SV_POSITION;
	float4 Diffuse		: COLOR0;
	float2 TexCoord		: TEXCOORD0;
};

// スポットライト計算のためにワールド座標と法線もピクセルシェーダーへ渡す、頂点ライティング専用の入力
struct PS_LIGHTING_IN
{
	float4 Position		: SV_POSITION;
	float4 Diffuse		: COLOR0;
	float2 TexCoord		: TEXCOORD0;
	float3 WorldPos		: POSITION0;
	float3 Normal		: NORMAL0;
};

// 3x3 逆行列を計算する関数
float3x3 Inverse3x3(float3x3 m)
{
    float a = m[0].x, b = m[0].y, c = m[0].z;
    float d = m[1].x, e = m[1].y, f = m[1].z;
    float g = m[2].x, h = m[2].y, i = m[2].z;

    float A = e * i - f * h;
    float B = f * g - d * i;
    float C = d * h - e * g;

    float det = a * A + b * B + c * C;
    if (abs(det) < 1e-6)
    {
        float3x3 zeroMatrix = float3x3(0.0f, 0.0f, 0.0f,
                              0.0f, 0.0f, 0.0f,
                              0.0f, 0.0f, 0.0f);
        return zeroMatrix; // 非正則ならゼロ行列       
    }

    float invDet = 1.0 / det;

    return float3x3(
         A, c * h - b * i, b * f - c * e,
         B, a * i - c * g, c * d - a * f,
         C, b * g - a * h, a * e - b * d
    ) * invDet;
}