//	セルルック調のポストプロセス
//	① 明るさを段に分けて、面を平らに塗ったようにする(色合いは保つ)
//	② 形の境目(深度)と色の境目に、輪郭線を引く

Texture2D<float4>	g_Color : register(t0);
Texture2D<float>	g_Depth : register(t1);
SamplerState		g_Sampler : register(s0);

//	PostProcess::PostEffect::CelLook が使う

cbuffer PostProcessParam : register(b7)
{
	float4 Lines;	//	x: 明るさの段数  y: 線の太さ(画面の高さ720のときのピクセル数)  z: 形の境目のしきい値  w: 色の境目のしきい値
};

cbuffer CelLookExtra : register(b8)
{
	float4 Proj;	//	x: 射影行列の_33  y: 射影行列の_43  z: 彩度の倍率  w: 線の濃さ
};

static const float3 LUMA = float3(0.299f, 0.587f, 0.114f);

//	深度バッファの値を「1/奥行き」に直す。平らな面の上では、画面上で直線的に変わるので、
//	隣との差の差(2階差分)がほぼ0になり、斜めに見た地面に線が出ない
float InverseDepth(float2 _pixel, float2 _size)
{
	float depth = g_Depth.Load(int3(clamp(_pixel, 0.0f, _size - 1.0f), 0));
	return (depth - Proj.x) / Proj.y;
}

float Luma(float2 _uv)
{
	return dot(saturate(g_Color.SampleLevel(g_Sampler, _uv, 0).rgb), LUMA);
}

float4 main(float4 pos : SV_Position) : SV_TARGET
{
	float2 size;
	g_Color.GetDimensions(size.x, size.y);
	float2 texel = 1.0f / size;
	float2 uv = pos.xy * texel;

	float4 base = g_Color.SampleLevel(g_Sampler, uv, 0);

	//	① 彩度を上げてから、一番明るい色の成分を段に分ける
	float3 color = max(lerp(dot(base.rgb, LUMA).xxx, base.rgb, Proj.z), 0.0f);
	float value = max(color.r, max(color.g, color.b));
	if (value > 0.001f && value < 1.0f)
	{
		float levels = max(Lines.x, 2.0f);
		float scaled = value * levels;
		float stepped = (floor(scaled) + smoothstep(0.45f, 0.55f, frac(scaled))) / levels;
		//	一番暗い段が真っ黒につぶれないようにする
		color *= max(stepped, value * 0.6f) / value;
	}

	//	② 輪郭線
	float width = max(Lines.y * size.y / 720.0f, 1.0f);
	float2 dx = float2(width, 0.0f);
	float2 dy = float2(0.0f, width);

	float center = InverseDepth(pos.xy, size);
	float bendX = InverseDepth(pos.xy - dx, size) + InverseDepth(pos.xy + dx, size) - center * 2.0f;
	float bendY = InverseDepth(pos.xy - dy, size) + InverseDepth(pos.xy + dy, size) - center * 2.0f;
	//	線は、奥の側(隣のほうが手前の画素)にだけ引く。細い物そのものは塗りつぶさない
	float shape = (max(bendX, 0.0f) + max(bendY, 0.0f)) / max(abs(center), 0.000001f);
	float depthLine = smoothstep(Lines.z, Lines.z * 2.0f, shape);

	float2 ux = float2(texel.x * width, 0.0f);
	float2 uy = float2(0.0f, texel.y * width);
	float right = Luma(uv + ux);
	float left = Luma(uv - ux);
	float down = Luma(uv + uy);
	float up = Luma(uv - uy);
	float gx = right - left;
	float gy = down - up;
	float colorLine = smoothstep(Lines.w, Lines.w * 1.5f, sqrt(gx * gx + gy * gy));
	//	境目の暗い側にだけ引く(窓の明かりなど、小さく明るい所を消さない)
	colorLine *= step(dot(saturate(base.rgb), LUMA), (right + left + down + up) * 0.25f);

	float lineRate = saturate(max(depthLine, colorLine)) * Proj.w;
	color = lerp(color, float3(0.03f, 0.03f, 0.06f), lineRate);

	return float4(color, 1.0f);	//	不透明で出す(煙などで描画先のアルファが下がると、下の画面の青が透ける)
}
