#pragma once
#include"System/RenderTarget.h"
#include"System/DepthStencil.h"
#include<wrl/client.h>

namespace System
{
	/// <summary>
	/// オフスクリーン描画(画面に出さないテクスチャへ描く)の仕組み
	/// Begin()とEnd()の間に描いたものがテクスチャに残り、GetSRV()でほかのオブジェクトに貼れる
	/// </summary>
	class OffscreenSystem
	{
	private:
		RenderTarget m_renderTarget;	//	描いた色を受け取るテクスチャ
		DepthStencil m_depthStencil;	//	専用の深度(影の合成でも使う)
		bool m_isReady = false;			//	描画先を作れたか
		bool m_isDrawing = false;		//	Begin()からEnd()の間か

		//	Begin()の前の描画先(End()で戻す)
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView> m_savedRTV;
		Microsoft::WRL::ComPtr<ID3D11DepthStencilView> m_savedDSV;
		D3D11_VIEWPORT m_savedViewport{};

		static bool s_isCapturing;		//	どれかがオフスクリーンに描いている最中か

	public:
		//	指定した大きさの描画先を作る。失敗したらfalse
		bool Init(UINT _width, UINT _height);
		//	描画先と深度を手放す
		void Uninit();

		//	描画先をオフスクリーンに切り替えて、クリアする。falseのときは描かない(End()も呼ばない)
		bool Begin(const float* _clearColor);
		//	描画先を元に戻す
		void End();

		//	描いた結果のテクスチャ
		ID3D11ShaderResourceView* GetSRV() const { return m_renderTarget.GetSRV(); }

		//	撮影中か。撮った絵を貼る側は、撮影中は描かないこと(自分を撮らないため)
		static bool IsCapturing() { return s_isCapturing; }
	};
}
