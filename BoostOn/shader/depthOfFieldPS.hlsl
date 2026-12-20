//	被写界深度(ピントの合う距離から離れた画素ほどぼかす)
//	深度から画素ごとのぼけ半径を求め、らせん状に周りを集めて混ぜる(1パス)

Texture2D<float4>	g_Color : register(t0);
Texture2D<float>	g_Depth : register(t1);
SamplerState		g_Sampler : register(s0);

//	PostProcess::PostEffect::DepthOfField が使う。t0=シーンの色  t1=シーンの深度

cbuffer PostProcessParam : register(b7)
{
	float4 Focus;	//	x: ピントの距離  y: ぼけない幅(前後)  z: 最大のぼけになるまでの幅  w: 最大のぼけ半径(画面の高さ720のときのピクセル数)
};

cbuffer DepthOfFieldExtra : register(b8)
{
	float4 Proj;	//	x: 射影行列の_33  y: 射影行列の_43  z: 1ならピントの範囲を色で表示  w: 距離方式の割合(0=奥行き方式、1=距離方式)
	float4 Area;	//	xyz: くっきりさせる範囲の中心(カメラから見た座標)  w: くっきりする半径
	float4 Lens;	//	x: ぼけ始めてから最大になるまでの距離(距離方式)  y: 射影行列の_11  z: 射影行列の_22
};

//	深度バッファの値を、カメラからの奥行きに直す
float LinearDepth(float2 _uv, float2 _size)
{
	float depth = g_Depth.Load(int3(clamp(_uv * _size, 0.0f, _size - 1.0f), 0));
	return Proj.y / min(depth - Proj.x, -0.000001f);
}

//	画素のぼけ半径(ピクセル)
//	奥行き方式: ピントの距離から、奥行きが離れるほどぼかす
//	距離方式: 範囲の中心(車の周り)から、3D空間で離れるほどぼかす
//	2つを Proj.w の割合で混ぜる
float BlurRadius(float2 _uv, float _z)
{
	float byDepth = saturate((abs(_z - Focus.x) - Focus.y) / max(Focus.z, 1.0f));

	//	画面の位置と奥行きから、カメラから見た座標を求める
	float2 ndc = float2(_uv.x * 2.0f - 1.0f, 1.0f - _uv.y * 2.0f);
	float3 viewPos = float3(ndc.x * _z / Lens.y, ndc.y * _z / Lens.z, _z);
	float byArea = saturate((distance(viewPos, Area.xyz) - Area.w) / max(Lens.x, 1.0f));

	return lerp(byDepth, byArea, Proj.w);
}

float4 main(float4 pos : SV_Position) : SV_TARGET
{
	float2 size;
	g_Color.GetDimensions(size.x, size.y);
	float2 texel = 1.0f / size;
	float2 uv = pos.xy * texel;

	float4 center = g_Color.SampleLevel(g_Sampler, uv, 0);
	float centerZ = LinearDepth(uv, size);
	//	画面の大きさが変わっても、見た目のぼけ量を揃える
	float maxRadius = Focus.w * size.y / 720.0f;
	float centerRadius = BlurRadius(uv, centerZ) * maxRadius;

	//	確認表示: 手前のぼけは赤、奥のぼけは青
	if (Proj.z > 0.5f)
	{
		float rate = (maxRadius > 0.0f) ? centerRadius / maxRadius : 0.0f;
		float3 tint = (centerZ < Focus.x) ? float3(1.0f, 0.2f, 0.2f) : float3(0.2f, 0.4f, 1.0f);
		return float4(lerp(center.rgb, tint, rate * 0.8f), center.a);
	}

	static const float GOLDEN_ANGLE = 2.39996323f;
	float3 color = center.rgb;
	float total = 1.0f;
	float angle = 0.0f;

	[loop]
	for (float radius = 1.0f; radius < maxRadius; radius += 1.0f / radius)
	{
		//	画面の外は、反対側の色を拾わないように端で止める
		float2 sampleUv = clamp(uv + float2(cos(angle), sin(angle)) * texel * radius, texel * 0.5f, 1.0f - texel * 0.5f);
		float3 sampleColor = g_Color.SampleLevel(g_Sampler, sampleUv, 0).rgb;
		float sampleZ = LinearDepth(sampleUv, size);
		float sampleRadius = BlurRadius(sampleUv, sampleZ) * maxRadius;

		//	奥の画素が、ピントの合った手前の物の上ににじまないようにする
		if (sampleZ > centerZ)
		{
			sampleRadius = min(sampleRadius, centerRadius * 2.0f);
		}

		float weight = smoothstep(radius - 0.5f, radius + 0.5f, sampleRadius);
		color += lerp(color / total, sampleColor, weight);
		total += 1.0f;
		angle += GOLDEN_ANGLE;
	}

	return float4(color / total, center.a);
}
