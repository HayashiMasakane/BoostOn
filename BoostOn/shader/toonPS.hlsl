#include "common.hlsl"

Texture2D g_Texture : register(t0);
SamplerState g_SamplerState : register(s0);

//	トゥーンシェーダのピクセルシェーダ
//	明るさ(0〜1)を数段階に区切り、段ごとに色をはっきり変える
#define TOON_STEPS      3.0f    //	明るさの段数
#define TOON_EDGE       0.02f   //	段の境目のなめらかさ(小さいほどくっきり)
#define TOON_SHADE_MIN  0.45f   //	一番暗い段で、ベースの色に残す割合
#define TOON_SHADE_TINT float3(0.75f, 0.8f, 1.0f)   //	影の色味(少し青く)

//	明るさを段階に区切る(段の境目だけ少しなめらかにしてギザギザを防ぐ)
float ToonStep(float _light)
{
	float scaled = saturate(_light) * TOON_STEPS;
	float band = floor(scaled);
	float frac_ = scaled - band;
	float edge = smoothstep(0.5f - TOON_EDGE * TOON_STEPS, 0.5f + TOON_EDGE * TOON_STEPS, frac_);
	return saturate((band + edge) / TOON_STEPS);
}

//	ベースの色(テクスチャの色)を返す。_outGlow には、ライティングの後に足す発光の色が入る(通常は無し)
//	CUSTOM_BASE_TEXTURE を定義してから取り込むと(groundRoadPS.hlsl)、地面用の groundRoadBase.hlsli のものに差し替わる
#ifdef CUSTOM_BASE_TEXTURE
#ifdef TITLE_ROAD
#include "titleRoadBase.hlsli"
#else
#include "groundRoadBase.hlsli"
#endif
#else
float4 BaseTexColor(in PS_LIGHTING_IN In, out float3 _outGlow)
{
	_outGlow = float3(0.0f, 0.0f, 0.0f);

	float4 texColor = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if (Material.TextureEnable)
	{
		texColor = g_Texture.Sample(g_SamplerState, In.TexCoord);
	}
	return texColor;
}
#endif

float4 main(in PS_LIGHTING_IN In) : SV_Target
{
	float3 glow;
	float4 texColor = BaseTexColor(In, glow);

	float4 baseColor = texColor * In.Diffuse;
	float3 normal = normalize(In.Normal);

	//	平行光(太陽・月など)の明るさ
	//	明るさは光の色の一番強い成分で決める(色を付けても暗くならないように)。色は下で別に掛ける
	float directional = 0.0f;
	float3 sunLight = float3(0.0f, 0.0f, 0.0f);	//	この面に当たる平行光の色
	float3 ambient = float3(0.0f, 0.0f, 0.0f);
	for (int i = 0; i < MAX_LIGHT; i++)
	{
		if (!Lights[i].Enable) continue;

		float d = saturate(-dot(Lights[i].Direction.xyz, normal));
		float3 diffuse = Lights[i].Diffuse.rgb;
		directional += d * max(diffuse.r, max(diffuse.g, diffuse.b));
		sunLight += d * diffuse;
		ambient += Lights[i].Ambient.rgb;
	}

	//	光の色味(一番強い成分を1にする。白や灰色の光なら白)
	float sunMax = max(sunLight.r, max(sunLight.g, sunLight.b));
	float3 sunTint = (sunMax > 1e-5f) ? sunLight / sunMax : float3(1.0f, 1.0f, 1.0f);

	//	全体の明るさを段階に区切り、暗い段ほど青みがかった影の色にする
	float lit = ToonStep(directional);
	float3 shade = lerp(TOON_SHADE_TINT * TOON_SHADE_MIN, float3(1.0f, 1.0f, 1.0f), lit);
	float3 color = baseColor.rgb * shade * lerp(float3(1.0f, 1.0f, 1.0f), sunTint, lit);	//	日が当たる所ほど光の色になる
	color +=baseColor.rgb * Material.Ambient.rgb * ambient;
	color += Material.Emission.rgb;

	//	以下のライトは、点灯中のものだけが配列の0番から詰めてあるので、その数だけ回す(LightManager)
	//	ループの中で点灯の確認(Enable)をすると、回数が実行時に決まるループでは、命令が約7倍に膨れて遅くなるので書かない

	//	スポットライト(車のヘッドライトなど)
	float3 localSum = float3(0.0f, 0.0f, 0.0f);

	for (int s = 0; s < SpotLightCount; s++)
	{
		float3 toLightVec = SpotLights[s].Position.xyz - In.WorldPos;
		float toLightLen = length(toLightVec);
		float3 toLightDir = toLightVec / max(toLightLen, 1e-5f);

		float attenuation = saturate(1.0f - toLightLen / SpotLights[s].Range);
		attenuation = attenuation * attenuation;

		float3 spotDir = normalize(-SpotLights[s].Direction.xyz);
		float angle = acos(saturate(dot(toLightDir, spotDir)));
		float diffAngle = (SpotLights[s].Angle * 0.7f) * 0.31f;
		float spotAngle = (SpotLights[s].Angle * 0.7f) + diffAngle;
		float spotRate = pow(saturate((spotAngle - angle) / max(diffAngle, 1e-5f)), 2.0f);

		float strength = ToonStep(saturate(dot(normal, toLightDir)) * attenuation * spotRate);
		localSum += SpotLights[s].Diffuse.rgb * strength;
	}

	//	ポイントライト(電球など)
	for (int p = 0; p < PointLightCount; p++)
	{
		float3 toLightVec = PointLights[p].Position.xyz - In.WorldPos;
		float toLightLen = length(toLightVec);
		float3 toLightDir = toLightVec / max(toLightLen, 1e-5f);

		float attenuation = saturate(1.0f - toLightLen / PointLights[p].Range);
		attenuation = attenuation * attenuation;

		float strength = ToonStep(saturate(dot(normal, toLightDir)) * attenuation);
		localSum += PointLights[p].Diffuse.rgb * strength;
	}

	//	エリアライト(面発光)
	for (int a = 0; a < AreaLightCount; a++)
	{
		float3 toPixel = In.WorldPos - AreaLights[a].Position.xyz;
		float u = clamp(dot(toPixel, AreaLights[a].Right.xyz), -AreaLights[a].Width * 0.5f, AreaLights[a].Width * 0.5f);
		float v = clamp(dot(toPixel, AreaLights[a].Up.xyz), -AreaLights[a].Height * 0.5f, AreaLights[a].Height * 0.5f);
		float3 closestPoint = AreaLights[a].Position.xyz + AreaLights[a].Right.xyz * u + AreaLights[a].Up.xyz * v;

		float3 toLightVec = closestPoint - In.WorldPos;
		float toLightLen = length(toLightVec);
		float3 toLightDir = toLightVec / max(toLightLen, 1e-5f);

		float dotFace = saturate(dot(AreaLights[a].Normal.xyz, -toLightDir));
		float attenuation = saturate(1.0f - toLightLen / AreaLights[a].Range);
		attenuation = attenuation * attenuation;

		float strength = ToonStep(saturate(dot(normal, toLightDir)) * dotFace * attenuation);
		localSum += AreaLights[a].Diffuse.rgb * strength;
	}

	color += baseColor.rgb * localSum;
	color += glow;	//	発光(道路の白線など)

	return float4(color, baseColor.a);
}
