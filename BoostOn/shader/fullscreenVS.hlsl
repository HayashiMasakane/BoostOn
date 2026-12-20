//	頂点バッファを使わずに、画面全体を覆う三角形を作る頂点シェーダ(空・影の合成で使う)
float4 main(uint id : SV_VertexID) : SV_Position
{
	float2 uv = float2((id << 1) & 2, id & 2);
	return float4(uv.x * 2.0f - 1.0f, 1.0f - uv.y * 2.0f, 0.0f, 1.0f);
}
