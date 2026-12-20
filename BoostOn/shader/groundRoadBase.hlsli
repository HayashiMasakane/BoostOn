//	地面用のベース色。草のテクスチャの上に、道路マスクの道路のマスをアスファルトとして重ね、道の輪郭を白い実線で引く
//	toonPS.hlsl から、CUSTOM_BASE_TEXTURE が定義されているときだけ取り込まれる(groundRoadPS.hlsl 用)
//
//	道路マスク(R8テクスチャ)は、1マス = 1画素で、ワールドXZ平面の正方形の範囲を表す(道路 = 255、草 = 0)
//	画素は補間せず Load で1つずつ読む。ピクセルが「どのマスの、どの位置か」を求め、
//	道路のマスの縁のうち、隣のマスが道路ではない側に、一定の太さの白線を引く(隣も道路の側には引かない = つながった道に線は入らない)
//	範囲の外は草のまま

cbuffer RoadMaskBuffer : register(b11)
{
	float4 RoadMask;	//	x,y = マスクの範囲の最小のワールドXZ座標(マスの左下の角)、z = 1 / マスの大きさ、w = 1 なら道路マスクを使う(2 なら道路以外もアスファルトの色)
};

Texture2D g_RoadMask : register(t1);
Texture2D g_RoadLine : register(t2);	//	中央線(道の真ん中を通る経路)。画素は線のかかり具合(0〜1)。マスクと同じ範囲を、細かい画素で表す

#define ROAD_COLOR              float3(0.20f, 0.20f, 0.22f)	//	アスファルトの基本色(暗い灰色)
#define ROAD_GRAIN_BASE         0.75f						//	粒による明るさの変化: 下限と幅
#define ROAD_GRAIN_RANGE        0.5f
#define ROAD_LINE_COLOR         float3(0.92f, 0.92f, 0.88f)	//	道の輪郭の白線の色
#define ROAD_LINE_WIDTH         3.0f						//	白線の太さ(ワールド単位。道の縁から内側へ、この幅)
#define ROAD_LINE_SOFT          0.5f						//	白線の縁のなめらかさ(ワールド単位)
#define ROAD_CENTER_LINE_COLOR  float3(0.92f, 0.92f, 0.88f)	//	道の真ん中の線の色(太さは、C++側の RoadMask::LINE_HALF_WIDTH で決まる)

//	白線の発光(光の当たり方に関係なく足す明るさ)。0にすると発光しない
#define ROAD_GLOW_COLOR         float3(1.00f, 1.00f, 0.96f)	//	発光の色
#define ROAD_GLOW_LINE          0.20f						//	白線そのものの発光の強さ
#define ROAD_GLOW_HALO          0.12f						//	白線のまわりに、ぼんやり広がる光の強さ
#define ROAD_GLOW_HALO_WIDTH    4.0f						//	ぼんやり広がる幅(ワールド単位)

//	2次元の座標から 0〜1 の乱数を作る
float RoadHash(float2 p)
{
	p = frac(p * float2(123.34f, 456.21f));
	p += dot(p, p + 45.32f);
	return frac(p.x * p.y);
}

//	なめらかに変化する乱数(バリューノイズ)
float RoadNoise(float2 p)
{
	float2 i = floor(p);
	float2 f = frac(p);
	f = f * f * (3.0f - 2.0f * f);
	float a = RoadHash(i);
	float b = RoadHash(i + float2(1.0f, 0.0f));
	float c = RoadHash(i + float2(0.0f, 1.0f));
	float d = RoadHash(i + float2(1.0f, 1.0f));
	return lerp(lerp(a, b, f.x), lerp(c, d, f.x), f.y);
}

//	マス _cell が道路か(範囲の外は道路ではない)
bool IsRoadCell(int2 _cell, int2 _size)
{
	if (any(_cell < 0) || any(_cell >= _size))
	{
		return false;
	}
	return g_RoadMask.Load(int3(_cell, 0)).r > 0.5f;
}

//	縁からの距離 _d が白線の太さの内側なら 1(縁のなめらかさ付き)
float LineCoverage(float _d)
{
	return 1.0f - smoothstep(ROAD_LINE_WIDTH - ROAD_LINE_SOFT, ROAD_LINE_WIDTH, _d);
}

//	白線の内側の端から離れるほど弱くなる光(白線の上は 1、広がる幅の外は 0)
float LineHalo(float _d)
{
	float rate = saturate(1.0f - (_d - ROAD_LINE_WIDTH) / ROAD_GLOW_HALO_WIDTH);
	return rate * rate;
}

//	道の真ん中の線のまわりの光。まわりの8点で線のかかり具合を調べて平均する
//	_uv は中央線テクスチャの位置、_uvPerWorld はワールドの長さ1あたりのUV
float CenterLineHalo(float2 _uv, float2 _uvPerWorld)
{
	static const float2 OFFSETS[8] =
	{
		float2( 1.0f,  0.0f), float2(-1.0f,  0.0f), float2( 0.0f,  1.0f), float2( 0.0f, -1.0f),
		float2( 0.7f,  0.7f), float2(-0.7f,  0.7f), float2( 0.7f, -0.7f), float2(-0.7f, -0.7f),
	};

	float sum = 0.0f;
	for (int i = 0; i < 8; i++)
	{
		float2 offset = OFFSETS[i] * ROAD_GLOW_HALO_WIDTH * 0.5f * _uvPerWorld;
		sum += g_RoadLine.SampleLevel(g_SamplerState, _uv + offset, 0).r;
	}
	return saturate(sum / 8.0f * 2.0f);
}

//	アスファルトの色: 大きい粒と細かい粒のノイズで、明るさに細かいムラを付ける
float3 AsphaltColor(float2 _worldXZ)
{
	float grain = 0.6f * RoadNoise(_worldXZ * 0.8f) + 0.4f * RoadNoise(_worldXZ * 4.0f);
	return ROAD_COLOR * (ROAD_GRAIN_BASE + ROAD_GRAIN_RANGE * grain);
}

//	_outGlow には、ライティングの後に足す発光の色が入る(道路の白線とそのまわりだけ)
float4 BaseTexColor(in PS_LIGHTING_IN In, out float3 _outGlow)
{
	_outGlow = float3(0.0f, 0.0f, 0.0f);

	float4 grass = float4(1.0f, 1.0f, 1.0f, 1.0f);
	if (Material.TextureEnable)
	{
		grass = g_Texture.Sample(g_SamplerState, In.TexCoord);
	}

	if (RoadMask.w < 0.5f)
	{
		return grass;
	}

	//	ピクセルが、どのマス(cell)の、どの位置(0〜1)か
	uint maskWidth, maskHeight;
	g_RoadMask.GetDimensions(maskWidth, maskHeight);
	int2 size = int2(maskWidth, maskHeight);

	float2 cellPos = (In.WorldPos.xz - RoadMask.xy) * RoadMask.z;
	int2 cell = int2(floor(cellPos));
	if (!IsRoadCell(cell, size))
	{
		//	道路ではないマス・範囲の外は草のまま(w が 2 なら、アスファルトの色にする)
		return (RoadMask.w > 1.5f) ? float4(AsphaltColor(In.WorldPos.xz), grass.a) : grass;
	}

	float cellSize = 1.0f / RoadMask.z;
	float2 inCell = cellPos - float2(cell);					//	マスの中の位置(0〜1)
	float2 toMin = inCell * cellSize;						//	マスの左・下の縁までの距離
	float2 toMax = (1.0f - inCell) * cellSize;				//	マスの右・上の縁までの距離

	//	隣のマスが道路か(左・右・下・上、斜め4つ)
	bool left  = IsRoadCell(cell + int2(-1, 0), size);
	bool right = IsRoadCell(cell + int2( 1, 0), size);
	bool down  = IsRoadCell(cell + int2( 0,-1), size);
	bool up    = IsRoadCell(cell + int2( 0, 1), size);

	//	道路ではない隣の側の縁から、白線の太さまで
	float line_ = 0.0f;
	if (!left)  line_ = max(line_, LineCoverage(toMin.x));
	if (!right) line_ = max(line_, LineCoverage(toMax.x));
	if (!down)  line_ = max(line_, LineCoverage(toMin.y));
	if (!up)    line_ = max(line_, LineCoverage(toMax.y));

	//	内側の角(縦も横も道路だが、斜めのマスだけ道路ではない)は、角の点からの距離で丸く塗る(線がつながって見えるように)
	if (left  && down  && !IsRoadCell(cell + int2(-1,-1), size)) line_ = max(line_, LineCoverage(length(float2(toMin.x, toMin.y))));
	if (right && down  && !IsRoadCell(cell + int2( 1,-1), size)) line_ = max(line_, LineCoverage(length(float2(toMax.x, toMin.y))));
	if (left  && up    && !IsRoadCell(cell + int2(-1, 1), size)) line_ = max(line_, LineCoverage(length(float2(toMin.x, toMax.y))));
	if (right && up    && !IsRoadCell(cell + int2( 1, 1), size)) line_ = max(line_, LineCoverage(length(float2(toMax.x, toMax.y))));

	//	白線のまわりの光(白線を引いた縁と角から、道の内側へ弱くなっていく)
	float halo = 0.0f;
	if (!left)  halo = max(halo, LineHalo(toMin.x));
	if (!right) halo = max(halo, LineHalo(toMax.x));
	if (!down)  halo = max(halo, LineHalo(toMin.y));
	if (!up)    halo = max(halo, LineHalo(toMax.y));
	if (left  && down  && !IsRoadCell(cell + int2(-1,-1), size)) halo = max(halo, LineHalo(length(float2(toMin.x, toMin.y))));
	if (right && down  && !IsRoadCell(cell + int2( 1,-1), size)) halo = max(halo, LineHalo(length(float2(toMax.x, toMin.y))));
	if (left  && up    && !IsRoadCell(cell + int2(-1, 1), size)) halo = max(halo, LineHalo(length(float2(toMin.x, toMax.y))));
	if (right && up    && !IsRoadCell(cell + int2( 1, 1), size)) halo = max(halo, LineHalo(length(float2(toMax.x, toMax.y))));

	float3 asphalt = AsphaltColor(In.WorldPos.xz);

	asphalt = lerp(asphalt, ROAD_LINE_COLOR, saturate(line_));

	//	道の真ん中の線: 中央線テクスチャを、補間して読む(マスクと同じ範囲。画素の中心が画素の座標の 0.5 の位置)
	float2 lineUV = cellPos / float2(size);
	float centerLine = g_RoadLine.SampleLevel(g_SamplerState, lineUV, 0).r;
	asphalt = lerp(asphalt, ROAD_CENTER_LINE_COLOR, saturate(centerLine));

	//	発光: 白線の上は強め、まわりは弱め
	float whiteLine = saturate(max(line_, centerLine));
	halo = max(halo, CenterLineHalo(lineUV, 1.0f / (cellSize * float2(size))));
	_outGlow = ROAD_GLOW_COLOR * lerp(ROAD_GLOW_HALO * halo, ROAD_GLOW_LINE, whiteLine);

	return float4(asphalt, grass.a);
}
