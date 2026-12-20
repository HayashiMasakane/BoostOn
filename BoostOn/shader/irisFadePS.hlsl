//	アイリスフェード: 画面の中央の円の内側だけを見せ、外側を黒で覆う
//	画面の色は読まず、黒の不透明度だけを出力して、アルファブレンドで重ねる

struct PS_IN
{
	float4 pos : SV_POSITION0;
	float2 uv : TEXCOORD0;
};

cbuffer PostProcessParam : register(b7)
{
	float4 Param;	//	x: 見える円の半径(画面の高さを1とした長さ)  y: 縁のぼかし幅  z: 画面の横幅 / 高さ
};

float4 main(PS_IN pin) : SV_TARGET
{
	float2 offset = pin.uv - float2(0.5f, 0.5f);
	offset.x *= Param.z;	//	横長の画面でも、円がつぶれないようにする

	//	半径より外は黒。縁は、ぼかし幅の分だけなめらかにつなぐ
	float alpha = smoothstep(Param.x - Param.y, Param.x, length(offset));

	return float4(0.0f, 0.0f, 0.0f, alpha);
}
