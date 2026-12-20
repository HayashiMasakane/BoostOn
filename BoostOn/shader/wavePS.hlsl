//	衝撃波(ショックウェーブ)によるポストエフェクト。common.hlslは使わない
//	原点(C++側が渡す画面上の位置。プレイヤーの位置)から外へ広がるリング1本が、画面を外側へ押し出すようにUVをゆがめる

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

Texture2D		g_Texture : register(t0);
SamplerState	g_SamplerState : register(s0);

cbuffer PostProcessParam : register(b7)
{
	float4 Param;	//	x: 押し出しの強さ(UV単位)  y: リングの太さ(UV単位)  z: リングの現在の半径(UV単位)  w: 未使用
};

cbuffer WaveColorParam : register(b8)
{
	float4 Tint;	//	xyz: リングに加える色(RGB)  w: 色の強さ(再生中は0へ下がっていく)
	float4 Origin;	//	xy: 衝撃波の原点(UV)  zw: 未使用
};

float4 main(PS_IN pin) : SV_TARGET
{
	float amplitude = Param.x;
	float width = max(Param.y, 0.0001f);
	float radius = Param.z;

	//	縦横比を考慮して、リングが楕円にならないようにする
	float2 size;
	g_Texture.GetDimensions(size.x, size.y);
	float aspect = size.x / size.y;

	float2 toPixel = pin.uv - Origin.xy;
	toPixel.x *= aspect;
	float distance = length(toPixel);

	//	中心から外へ向かう単位ベクトル(UV空間に戻す)。中心ちょうどでは0割りを避ける
	float2 dir = (distance > 0.0001f) ? toPixel / distance : float2(0.0f, 0.0f);
	dir.x /= aspect;

	//	リングの山。radiusの位置で最大、離れるほど滑らかに0へ落ちる
	float x = (distance - radius) / width;
	float ring = exp(-x * x);

	//	リング上のピクセルは、中心寄りの色を拾う。結果として画面が外側へ押し出されて見える
	float2 uv = pin.uv - dir * (amplitude * ring);

	float4 color = g_Texture.Sample(g_SamplerState, saturate(uv));

	//	リングの部分にだけ色を加算する(リングの中心ほど濃く、離れるほど薄い)
	color.rgb += Tint.rgb * (Tint.w * ring);

	return color;
}
