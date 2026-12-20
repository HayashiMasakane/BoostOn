#include"System/PostProcess.h"
#include"System/Renderer.h"
#include"System/Dx11helper.h"
#include"Application.h"
#include"System/FPS.h"
#include"System/LoadFile.h"
#include"System/StringConverter.h"
#include<algorithm>
#include<iostream>


namespace
{
	//	ポストプロセスを使用する際に元々使用していたRTV/DSVを一時保存しておく変数
	//	（ポインタではなく実体。Begin()で退避してEnd()で元に戻す）
	System::DepthStencil g_depthStencil;
	System::RenderTarget g_renderTarget;

	//	各エフェクトが使うピクセルシェーダーのファイルパス
	//	System::PostProcess::PostEffect の並び順・要素数と対応させる
	const char* const g_effectShaderFiles[] =
	{
		"shader/unlitTexturePS.hlsl",			//	None
		"shader/blurPS.hlsl",					//	Blur
		"shader/vignettePS.hlsl",				//	Vignette
		"shader/colorGradingPS.hlsl",			//	ColorGrading
		"shader/chromaticAberrationPS.hlsl",	//	ChromaticAberration
		"shader/filmGrainPS.hlsl",				//	FilmGrain
		"shader/sharpenPS.hlsl",				//	Sharpen
		"shader/mosaicPS.hlsl",					//	Mosaic
		"shader/posterizationPS.hlsl",			//	Posterization
		"shader/sepiaPS.hlsl",					//	Sepia
		"shader/monochromePS.hlsl",				//	Monochrome
		"shader/motionBlurPS.hlsl",				//	MotionBlur
		"shader/wavePS.hlsl",					//	Wave
		"shader/bloomCompositePS.hlsl",			//	Bloom（実際には使われない。Bloomは専用の複数パス処理(DrawBloom)で描画するため、
												//	この配列のシェーダーは使わないが、要素数をPostEffectの数に合わせるためのダミー）
		"shader/depthOfFieldPS.hlsl",			//	DepthOfField
		"shader/celLookPS.hlsl",				//	CelLook
	};

	//	PostEffectを追加・削除したのにg_effectShaderFilesの更新を忘れる、ということを防ぐためのチェック
	static_assert(
		sizeof(g_effectShaderFiles) / sizeof(g_effectShaderFiles[0]) == static_cast<size_t>(System::PostProcess::PostEffect::Count),
		"g_effectShaderFiles の要素数が PostEffect の数と一致していません");
}




namespace System
{
	//	--------------------------------------------------
	//	描画先・シェーダー・定数バッファ(Rendererと同じ、全部staticのクラス。Init()でGPUリソースを作る)
	//	staticの初期化時にはGPUリソースを作らない(Renderer初期化の前に構築されるため)
	//	--------------------------------------------------
	System::DepthStencil PostProcess::m_depthStencil;
	System::RenderTarget PostProcess::m_renderTaget;
	System::RenderTarget PostProcess::m_effectRenderTaget;
	Sprite PostProcess::m_sprite;
	std::array<Shader, PostProcess::EffectCount> PostProcess::m_shaders;
	Microsoft::WRL::ComPtr<ID3D11Buffer> PostProcess::m_paramBuffer;
	System::RenderTarget PostProcess::m_bloomBrightRT;
	System::RenderTarget PostProcess::m_bloomBlurRT[2];
	Shader PostProcess::m_bloomExtractShader;
	Shader PostProcess::m_bloomBlurShader;
	Shader PostProcess::m_bloomCompositeShader;
	System::RenderTarget PostProcess::m_blendRT[2];
	Shader PostProcess::m_blendShader;
	Microsoft::WRL::ComPtr<ID3D11Buffer> PostProcess::m_waveColorBuffer;

	//	選択中のポストエフェクト（staticなので、SetPostEffect()はインスタンスなしで呼べる）
	PostProcess::PostEffect PostProcess::m_postEffect = PostProcess::PostEffect::None;

	//	SetPostEffect()のクロスフェード状態
	bool PostProcess::m_isBlending = false;
	PostProcess::PostEffect PostProcess::m_blendFrom = PostProcess::PostEffect::None;
	PostProcess::PostEffect PostProcess::m_blendTo = PostProcess::PostEffect::None;
	float PostProcess::m_blendTimer = 0.0f;
	float PostProcess::m_blendDuration = 0.0f;

	//	ウェーブの調整値と再生状態
	Vector4 PostProcess::m_waveShaderParam = Vector4(0.0f, 0.0f, 0.0f, 0.0f);
	Vector4 PostProcess::m_waveColor = Vector4(1.0f, 0.6f, 0.2f, 0.6f);			//	爆発のようなオレンジ
	Vector4 PostProcess::m_waveColorCurrent = Vector4(1.0f, 0.6f, 0.2f, 0.0f);
	float PostProcess::m_waveBlurHold = 0.15f;
	float PostProcess::m_waveBlendTime = 0.4f;
	float PostProcess::m_waveTimer = 0.0f;
	bool PostProcess::m_isWavePlaying = false;
	bool PostProcess::m_isWaveStarted = false;
	Vector3 PostProcess::m_waveOrigin = Vector3(0.0f, 0.0f, 0.0f);
	Vector2 PostProcess::m_waveCenter = Vector2(0.5f, 0.5f);

	//	アイリスフェードの状態(最初は全部見える)
	Shader PostProcess::m_irisShader;
	float PostProcess::m_irisOpen = 1.0f;
	float PostProcess::m_irisTarget = 1.0f;
	float PostProcess::m_irisSpeed = 1.0f;
	PostProcess::CelLookSettings PostProcess::celLook;


	//	被写界深度
	PostProcess::DepthOfFieldExtra PostProcess::m_dofExtra{};
	Microsoft::WRL::ComPtr<ID3D11Buffer> PostProcess::m_dofBuffer;

	//	各エフェクトの調整値（デフォルト値は元々シェーダー側に直書きしていた定数と同じ）
	//	並び順は PostEffect と対応する
	std::array<Vector4, PostProcess::EffectCount> PostProcess::m_effectParams =
	{ {
		Vector4(0.0f,   0.0f,   0.0f,  0.0f),	//	None : パラメータなし
		Vector4(4.0f,   0.0f,   0.0f,  0.0f),	//	Blur : ぼかしの強さ
		Vector4(0.75f,  0.5f,   0.0f,  0.0f),	//	Vignette : 半径, 境界のやわらかさ
		Vector4(0.05f,  1.15f,  1.2f,  0.0f),	//	ColorGrading : 明るさ, コントラスト, 彩度
		Vector4(0.006f, 0.0f,   0.0f,  0.0f),	//	ChromaticAberration : 色ずれの強さ
		Vector4(0.08f,  0.0f,   0.0f,  0.0f),	//	FilmGrain : ノイズの強さ
		Vector4(1.5f,   0.0f,   0.0f,  0.0f),	//	Sharpen : シャープの度合い
		Vector4(160.0f, 90.0f,  0.0f,  0.0f),	//	Mosaic : ブロック数(横, 縦)
		Vector4(12.0f,  4.0f,   4.0f,  0.0f),	//	Posterization : 階調数(R, G, B)
		Vector4(1.0f,   0.7f,   0.4f,  0.0f),	//	Sepia : 色合い(R, G, B)
		Vector4(0.299f, 0.587f, 0.114f, 0.0f),	//	Monochrome : 輝度の重み(R, G, B)
		Vector4(0.3f,  0.5f,   0.5f,  0.0f),	//	MotionBlur : ぼかしの強さ, 中心X, 中心Y
		Vector4(0.03f,  0.08f,  0.7f,  0.5f),	//	Wave : 押し出しの強さ, リングの太さ, 広がりきる時間(秒), 再生時間(秒)
		Vector4(1.0f,   1.0f,   0.2f,  0.0f),	//	Bloom : 明るさの閾値, 発光の強さ, 滲みの広さ
		Vector4(60.0f,  30.0f,  150.0f, 8.0f),	//	DepthOfField : ピントの距離, ぼけない幅, 変化の幅, 最大のぼけ半径
		Vector4(0.0f,   0.0f,   0.0f,   0.0f),	//	CelLook : 値は celLook から毎回作る
	} };

	/// <summary>
	/// レンダーターゲットと深度ステンシル出力をマージャーにバインドし、
	/// レンダーターゲットのサイズに合わせてビューポートを設定します。
	/// </summary>
	/// <param name="pViews">バインドするレンダーターゲットへのポインタ。通常はレンダーターゲットのビューを指します。</param>
	/// <param name="pView">バインドする深度ステンシルへのポインタ（DepthStencil のビューを使用）。</param>
	void PostProcess::SetRenderTarget(const RenderTarget* pViews, const DepthStencil* pView)
	{
		static ID3D11RenderTargetView* rtvs[1];

		rtvs[0] = pViews->GetView();
		Renderer::GetDeviceContext()->OMSetRenderTargets(1, rtvs, pView->GetDepthStencilView());

		// ビューポートの設定
		D3D11_VIEWPORT vp;
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = (float)pViews->GetWidth();
		vp.Height = (float)pViews->GetHeight();
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		Renderer::GetDeviceContext()->RSSetViewports(1, &vp);
	}

	/// <summary>
	/// 深度を使わない全画面パス用に、レンダーターゲットとビューポートだけを設定します。
	/// ブルームの輝度抽出・ブラーパスのように、深度テストが不要な中間パスで使用します。
	/// </summary>
	/// <param name="_pTarget">描画先にするレンダーターゲット。</param>
	void PostProcess::SetRenderTargetNoDepth(const RenderTarget* _pTarget)
	{
		ID3D11RenderTargetView* rtv = _pTarget->GetView();
		Renderer::GetDeviceContext()->OMSetRenderTargets(1, &rtv, nullptr);

		D3D11_VIEWPORT vp{};
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = (float)_pTarget->GetWidth();
		vp.Height = (float)_pTarget->GetHeight();
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		Renderer::GetDeviceContext()->RSSetViewports(1, &vp);
	}


	/// <summary>
	/// 初期化処理
	/// レンダーターゲットのsize指定
	/// </summary>
	void PostProcess::Init()
	{
		//	R16G16B16A16_FLOATにしているのは、Bloomの輝度抽出で1.0を超える明るさ（HDR的な値）を
		//	そのまま扱えるようにするため（通常のR8G8B8A8だと0〜1に丸められてしまい、
		//	どの光が本当に明るいのか区別できなくなる）。他のエフェクトも同じRTを共有するが、
		//	最終的にバックバッファ（UNORM）へ描画する際に自然に0〜1へクランプされるため影響はない
		{
			HRESULT hr = m_renderTaget.Create(DXGI_FORMAT_R16G16B16A16_FLOAT, Application::GetWidth(), Application::GetHeight());
			if (FAILED(hr))
			{
				std::cerr << "ポストプロセス初期化: m_renderTagetの作成に失敗しました。hr=0x" << std::hex << hr << std::dec << std::endl;
			}
		}
		{
			HRESULT hr = m_depthStencil.Create(Application::GetWidth(), Application::GetHeight(), true);
			if (FAILED(hr))
			{
				std::cerr << "ポストプロセス初期化: m_depthStencilの作成に失敗しました。hr=0x" << std::hex << hr << std::dec << std::endl;
			}
		}
		{
			//	エフェクトだけを描く層。メインシーンと同じ解像度・HDRフォーマットで作る
			HRESULT hr = m_effectRenderTaget.Create(DXGI_FORMAT_R16G16B16A16_FLOAT, Application::GetWidth(), Application::GetHeight());
			if (FAILED(hr))
			{
				std::cerr << "ポストプロセス初期化: m_effectRenderTagetの作成に失敗しました。hr=0x" << std::hex << hr << std::dec << std::endl;
			}
		}

		//	エフェクト用シェーダーを一括作成（頂点シェーダーは全エフェクト共通）
		for (size_t i = 0; i < EffectCount; i++)
		{
			m_shaders[i].Create("shader/unlitTextureVS.hlsl", g_effectShaderFiles[i]);
		}

		//	エフェクトの調整値を送るための定数バッファを作成
		//	(Init()はシーンに入るたびに呼ばれる。GetAddressOf()だと、前に作った定数バッファを解放せずに上書きしてしまうため、ReleaseAndGetAddressOf()で先に解放する)
		CreateConstantBuffer(Renderer::GetDevice(), sizeof(Vector4), m_paramBuffer.ReleaseAndGetAddressOf());

		//	ウェーブのリングの色を送るための定数バッファを作成
		CreateConstantBuffer(Renderer::GetDevice(), sizeof(Vector4) * 2, m_waveColorBuffer.ReleaseAndGetAddressOf());	//	色と原点

		//	被写界深度の追加の値を送るための定数バッファを作成
		CreateConstantBuffer(Renderer::GetDevice(), sizeof(DepthOfFieldExtra), m_dofBuffer.ReleaseAndGetAddressOf());

		//	画面全体を覆うスプライトとして初期化する
		//	（Sprite自体がGameObjectManager内の他の静的オブジェクトと違い、
		//	Renderer初期化後に構築される可能性があるためコンストラクタでGPUリソースを作らない設計。
		//	なのでここ（Rendererが初期化された後）で明示的にInit()する）
		m_sprite.Init(Application::GetWidth(), Application::GetHeight());

		//	--------------------------------------------------
		//	ブルーム専用のリソースを作成
		//	--------------------------------------------------
		UINT width = Application::GetWidth();
		UINT height = Application::GetHeight();
		UINT blurWidth = std::max<UINT>(1, width / 2);
		UINT blurHeight = std::max<UINT>(1, height / 2);

		//	輝度抽出結果は元の画面と同じ解像度で持つ（ブラーで縮小するのはこの後の2パス）
		m_bloomBrightRT.Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);

		//	ブラーは半解像度で行い、負荷を抑えつつ広めのぼかしを安く再現する
		m_bloomBlurRT[0].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, blurWidth, blurHeight);
		m_bloomBlurRT[1].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, blurWidth, blurHeight);

		m_bloomExtractShader.Create("shader/unlitTextureVS.hlsl", "shader/bloomExtractPS.hlsl");
		m_bloomBlurShader.Create("shader/unlitTextureVS.hlsl", "shader/bloomBlurPS.hlsl");
		m_bloomCompositeShader.Create("shader/unlitTextureVS.hlsl", "shader/bloomCompositePS.hlsl");

		//	エフェクト間ブレンド用。遷移元・遷移先の結果を画面と同じ解像度で持つ
		m_blendRT[0].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
		m_blendRT[1].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
		m_blendShader.Create("shader/unlitTextureVS.hlsl", "shader/blendPS.hlsl");

		//	アイリスフェード用
		m_irisShader.Create("shader/unlitTextureVS.hlsl", "shader/irisFadePS.hlsl");

		//	セルルック調の調整値(ファイルが無ければ初期値)
		celLook.Load();
	}

	/// <summary>
	/// 終了処理
	/// 画面サイズの描画先など、GPUリソースをすべて手放す(アプリの終了時に、Renderer::Uninit()の前に1回呼ぶ)
	/// (何度呼んでもよく、Init()していなくても何も起きない)
	/// </summary>
	void PostProcess::Uninit()
	{
		m_renderTaget = System::RenderTarget();
		m_effectRenderTaget = System::RenderTarget();
		m_depthStencil = System::DepthStencil();

		m_bloomBrightRT = System::RenderTarget();
		m_bloomBlurRT[0] = System::RenderTarget();
		m_bloomBlurRT[1] = System::RenderTarget();

		m_blendRT[0] = System::RenderTarget();
		m_blendRT[1] = System::RenderTarget();

		m_paramBuffer.Reset();
		m_waveColorBuffer.Reset();
		m_dofBuffer.Reset();
	}

	/// <summary>
	/// バックバッファ(スワップチェーン)への参照を手放す。
	/// Begin()で退避したRTV/DSVが残っているとResizeBuffersが失敗するため、リサイズ前に呼ぶ。
	/// </summary>
	void PostProcess::ReleaseBackBufferRefs()
	{
		g_renderTarget.SetRenderTargetView(nullptr);
		g_depthStencil.SetDepthStencilView(nullptr);
	}

	/// <summary>
	/// 画面サイズ変更に合わせて、画面サイズに依存するリソースを作り直す
	/// (オフスクリーンRT・深度・全画面スプライト・ブルーム用RT)
	/// </summary>
	void PostProcess::Resize()
	{
		auto* dc = Renderer::GetDeviceContext();

		//	作り直すテクスチャがRTV/SRVとして残らないように外しておく
		ID3D11ShaderResourceView* nullSrvs[2] = {};
		dc->PSSetShaderResources(0, 2, nullSrvs);

		const UINT width = Application::GetWidth();
		const UINT height = Application::GetHeight();
		const UINT blurWidth = std::max<UINT>(1, width / 2);
		const UINT blurHeight = std::max<UINT>(1, height / 2);

		m_renderTaget.Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
		m_depthStencil.Create(width, height, true);
		m_effectRenderTaget.Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
		m_sprite.Init(width, height);

		m_bloomBrightRT.Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
		m_bloomBlurRT[0].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, blurWidth, blurHeight);
		m_bloomBlurRT[1].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, blurWidth, blurHeight);

		m_blendRT[0].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
		m_blendRT[1].Create(DXGI_FORMAT_R16G16B16A16_FLOAT, width, height);
	}

	/// <summary>
	/// ポストプロセス処理の開始処理を実行する。
	/// 描画先をオフスクリーンのレンダーターゲットに変更
	/// </summary>
	void PostProcess::Begin()
	{
		//	ウェーブ・BlendToの進行はフレームの最初に1回だけ進める(以降End()までの判定を揃えるため)
		UpdateWave();
		UpdateBlend();

		//	セルルックがONなら、「なし」と被写界深度の代わりにかける
		if (!m_isBlending)
		{
			if (celLook.enabled && (m_postEffect == PostEffect::None || m_postEffect == PostEffect::DepthOfField))
			{
				m_postEffect = PostEffect::CelLook;
			}
			else if (!celLook.enabled && m_postEffect == PostEffect::CelLook)
			{
				m_postEffect = PostEffect::None;
			}
		}

		// エフェクトなしのときはオフスクリーンを経由せず、直接画面に描画
		// （毎フレームのレンダーターゲット切り替え・クリア・最後の全画面ポリゴン描画を省略できる）
		if (m_postEffect == PostEffect::None && !m_isBlending)
		{
			return;
		}

		// 現在の描画ターゲットを保存（PostProcess::End()で元に戻す）
		g_renderTarget.SetRenderTargetView(Renderer::GetRenderTargetView());
		g_renderTarget.SetWidth(Application::GetWidth());
		g_renderTarget.SetHeight(Application::GetHeight());

		g_depthStencil.SetDepthStencilView(Renderer::GetDepthStencilView());
		g_depthStencil.SetWidth(Application::GetWidth());
		g_depthStencil.SetHeight(Application::GetHeight());

		auto* dc = Renderer::GetDeviceContext();

		// m_renderTagetをレンダーターゲットとして使う前に、
		// 前フレームでピクセルシェーダーに割り当てたSRVを外しておく
		// （同じテクスチャがRTVとSRVの両方に同時に割り当たられることを避けるため）
		ID3D11ShaderResourceView* nullSrv = nullptr;
		dc->PSSetShaderResources(0, 1, &nullSrv);

		// ポストプロセス用RTV/DSVへ切り替え
		static ID3D11RenderTargetView* rtvs[1];
		rtvs[0] = m_renderTaget.GetView();

		dc->OMSetRenderTargets(1, rtvs, m_depthStencil.GetDepthStencilView());

		D3D11_VIEWPORT vp{};
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = (float)m_renderTaget.GetWidth();
		vp.Height = (float)m_renderTaget.GetHeight();
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		dc->RSSetViewports(1, &vp);

		// クリア
		// Renderer::Begin()が本物のバックバッファをクリアする色と合わせる(空を描く専用オブジェクトが無く、
		// クリア色がそのまま空として見えているため。ここが食い違うと、ブラー時に輪郭が黒→青の二重に混ざって見える)
		float clear[4] = { 0.10f, 0.18f, 0.55f, 1.0f };

		dc->ClearRenderTargetView(m_renderTaget.GetView(), clear);
		dc->ClearDepthStencilView(m_depthStencil.GetDepthStencilView(),
			D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL,
			1.0f, 0);
	}

	/// <summary>
	/// EffectManager::DrawAll()の直前に呼ぶ。以降の描画先を、メインシーンとは別のエフェクト専用層に切り替える。
	/// 深度はメインシーンのもの(m_depthStencil)をそのまま使う(読み取り専用でオクルージョン判定に使うため)。
	/// エフェクト層の周りは何も描かれていない透明のままにする(メインシーンの空の色に合わせる必要はない)。
	/// </summary>
	void PostProcess::BeginEffectLayer()
	{
		//	セルルックはぼかさないので層を分けない。エフェクトもシーンに直接描いて、同じ見た目にする
		if (m_postEffect == PostEffect::CelLook && !m_isBlending)
		{
			return;
		}

		// エフェクトなしのときは何もしない(今まで通りメインシーンにそのまま描かせる)
		if (m_postEffect == PostEffect::None && !m_isBlending)
		{
			return;
		}

		auto* dc = Renderer::GetDeviceContext();

		ID3D11ShaderResourceView* nullSrv = nullptr;
		dc->PSSetShaderResources(0, 1, &nullSrv);

		static ID3D11RenderTargetView* rtvs[1];
		rtvs[0] = m_effectRenderTaget.GetView();
		dc->OMSetRenderTargets(1, rtvs, m_depthStencil.GetDepthStencilView());

		D3D11_VIEWPORT vp{};
		vp.TopLeftX = 0.0f;
		vp.TopLeftY = 0.0f;
		vp.Width = (float)m_effectRenderTaget.GetWidth();
		vp.Height = (float)m_effectRenderTaget.GetHeight();
		vp.MinDepth = 0.0f;
		vp.MaxDepth = 1.0f;
		dc->RSSetViewports(1, &vp);

		//	透明(アルファ0)でクリアする。加算合成で画面全体に重ねるので、アルファを持たせると
		//	「エフェクトが無い領域」までこの色が画面全体に足し算されてしまう(全体が青白くなる原因だった)
		float clearColor[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		dc->ClearRenderTargetView(m_effectRenderTaget.GetView(), clearColor);
	}

	/// <summary>
	/// ポストプロセスの描画を行う
	/// 描画先を戻す
	/// </summary>
	void PostProcess::End()
	{
		// Begin()でオフスクリーンに切り替えていない（エフェクトなしの）場合は何もしない
		if (m_postEffect == PostEffect::None && !m_isBlending)
		{
			return;
		}

		// エフェクト間ブレンド中は、シーンとエフェクト層それぞれを2エフェクトぶんlerpして出力する
		if (m_isBlending)
		{
			DrawBlended(m_renderTaget.GetSRV(), false);
			DrawBlended(m_effectRenderTaget.GetSRV(), true);
			return;
		}

		// Bloomは輝度抽出→横ブラー→縦ブラー→合成の4パス構成なので、専用の処理に任せる
		if (m_postEffect == PostEffect::Bloom)
		{
			DrawBloom();
			return;
		}

		//	セルルックに、ドット調を混ぜるときは、専用の流れで描く
		if (m_postEffect == PostEffect::CelLook && celLook.dotMix > 0.0f)
		{
			DrawCelLookWithDots();
			return;
		}

		// ① 元の描画ターゲットに戻る
		SetRenderTarget(&g_renderTarget, &g_depthStencil);

		// ② ポストプロセス結果のテクスチャをスプライトに差し込む
		m_sprite.SetTextureSRV(m_renderTaget.GetSRV());

		// ③ 選択されているエフェクトのシェーダーと調整値を反映する
		size_t index = static_cast<size_t>(m_postEffect);
		m_sprite.SetShader(&m_shaders[index]);
		UpdateParamBuffer(m_postEffect);

		//	被写界深度とセルルックは、シーンの深度も読む(t1)。描画先を戻した後なので、深度は読める状態になっている
		auto* dc = Renderer::GetDeviceContext();
		const bool usesDepth = (m_postEffect == PostEffect::DepthOfField || m_postEffect == PostEffect::CelLook);
		if (usesDepth)
		{
			ID3D11ShaderResourceView* depthSRV = m_depthStencil.GetSRV();
			dc->PSSetShaderResources(1, 1, &depthSRV);
		}

		// ④ スプライト描画（ポストプロセス結果を画面に貼る）
		m_sprite.Draw(Matrix4x4::Identity);

		if (usesDepth)
		{
			//	次のフレームで深度を描けるように外す。エフェクト層は深度が合わないので、ぼかさずに重ねる
			ID3D11ShaderResourceView* nullSrv = nullptr;
			dc->PSSetShaderResources(1, 1, &nullSrv);
			m_sprite.SetShader(&m_shaders[static_cast<size_t>(PostEffect::None)]);
		}

		//	セルルックはエフェクト層を使わない(前のエフェクトの残りを重ねない)
		if (m_postEffect == PostEffect::CelLook)
		{
			Renderer::SetBlendState(BS_ALPHABLEND);
			return;
		}

		// ⑤ エフェクト層にも同じポストエフェクト(ブラー等)をかけて、加算で重ねる。
		//	エフェクト層の周りは透明(何も描かれていない)なので、メインシーンの空の色を巻き込まずにぼかせる
		Renderer::SetBlendState(BS_ADDITIVE);
		m_sprite.SetTextureSRV(m_effectRenderTaget.GetSRV());
		m_sprite.Draw(Matrix4x4::Identity);
		Renderer::SetBlendState(BS_ALPHABLEND);
	}

	/// <summary>
	/// ブルームの描画本体。
	/// 「① 明るい部分だけ抜き出す → ② 横方向にぼかす → ③ 縦方向にぼかす → ④ 元のシーンに加算合成する」
	/// という4パス構成で、光が滲んで見えるブルーム効果を作る。
	/// </summary>
	void PostProcess::DrawBloom()
	{
		auto* dc = Renderer::GetDeviceContext();
		const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };

		const Vector4 bloomParam = m_effectParams[static_cast<size_t>(PostEffect::Bloom)];
		const float threshold = bloomParam.x;
		const float intensity = bloomParam.y;
		const float blurStrength = bloomParam.z;

		// ① 輝度抽出：シーン(m_renderTaget)の明るい部分だけをm_bloomBrightRTへ抜き出す
		SetRenderTargetNoDepth(&m_bloomBrightRT);
		dc->ClearRenderTargetView(m_bloomBrightRT.GetView(), clear);

		m_sprite.SetTextureSRV(m_renderTaget.GetSRV());
		m_sprite.SetShader(&m_bloomExtractShader);
		{
			// x: 閾値　y: しきい値の滑らかさ（固定値。強く調整したい場合はParamに項目を増やす）
			Vector4 extractParam(threshold, 0.2f, 0.0f, 0.0f);
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &extractParam, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		m_sprite.Draw(Matrix4x4::Identity);

		// ② 横方向ブラー：m_bloomBrightRT → m_bloomBlurRT[0]
		SetRenderTargetNoDepth(&m_bloomBlurRT[0]);
		dc->ClearRenderTargetView(m_bloomBlurRT[0].GetView(), clear);

		m_sprite.SetTextureSRV(m_bloomBrightRT.GetSRV());
		m_sprite.SetShader(&m_bloomBlurShader);
		{
			Vector4 blurParamX(1.0f, 0.0f, blurStrength, 0.0f);	// dir=(1,0)
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &blurParamX, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		m_sprite.Draw(Matrix4x4::Identity);

		// ③ 縦方向ブラー：m_bloomBlurRT[0] → m_bloomBlurRT[1]
		SetRenderTargetNoDepth(&m_bloomBlurRT[1]);
		dc->ClearRenderTargetView(m_bloomBlurRT[1].GetView(), clear);

		m_sprite.SetTextureSRV(m_bloomBlurRT[0].GetSRV());
		{
			Vector4 blurParamY(0.0f, 1.0f, blurStrength, 0.0f);	// dir=(0,1)
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &blurParamY, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		m_sprite.Draw(Matrix4x4::Identity);

		// ④ 合成：元のシーン(m_renderTaget) + ぼかした発光(m_bloomBlurRT[1]) → 元の描画ターゲット
		SetRenderTarget(&g_renderTarget, &g_depthStencil);

		//	合成シェーダーは t0=元のシーン, t1=ぼかした発光 の2枚を使うため、
		//	Spriteが管理するt0とは別にt1だけ直接バインドする
		ID3D11ShaderResourceView* bloomSRV = m_bloomBlurRT[1].GetSRV();
		dc->PSSetShaderResources(1, 1, &bloomSRV);

		m_sprite.SetTextureSRV(m_renderTaget.GetSRV());
		m_sprite.SetShader(&m_bloomCompositeShader);
		{
			Vector4 compositeParam(intensity, 0.0f, 0.0f, 0.0f);
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &compositeParam, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		m_sprite.Draw(Matrix4x4::Identity);

		//	t1に残したSRVを外しておく（以降の描画に影響させないため）
		ID3D11ShaderResourceView* nullSrv = nullptr;
		dc->PSSetShaderResources(1, 1, &nullSrv);

		// ⑤ エフェクト層(WindSwirl等)を加算で重ねる。
		//	Bloomは「明るい部分だけ抜き出してぼかす」処理なので、ここではブラーをかけ直さず、
		//	素のシェーダー(None)でそのまま加算合成する(エフェクトの見た目はそのまま、下地のシーンにだけブルームをかける形)
		Renderer::SetBlendState(BS_ADDITIVE);
		m_sprite.SetShader(&m_shaders[static_cast<size_t>(PostEffect::None)]);
		m_sprite.SetTextureSRV(m_effectRenderTaget.GetSRV());
		m_sprite.Draw(Matrix4x4::Identity);
		Renderer::SetBlendState(BS_ALPHABLEND);
	}

	/// <summary>
	/// 現在選択されているエフェクトに応じた調整値をGPUへ送る
	/// </summary>
	void PostProcess::UpdateParamBuffer(PostEffect _effect)
	{
		//	ウェーブだけは、m_effectParamsが調整値(時間など)になっているので、シェーダー用に作った値を送る
		Vector4 param = (_effect == PostEffect::Wave)
			? m_waveShaderParam
			: m_effectParams[static_cast<size_t>(_effect)];

		//	ウェーブの演出の最初にかけるブラーも、中心を衝撃波の原点に合わせる
		if (_effect == PostEffect::MotionBlur && m_isWavePlaying)
		{
			param.y = m_waveCenter.x;
			param.z = m_waveCenter.y;
		}

		Renderer::GetDeviceContext()->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &param, 0, 0);
		Renderer::GetDeviceContext()->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());

		//	ウェーブはリングの色と原点も使うので、b8に送る(並びはwavePS.hlslのWaveColorParamと同じ)
		if (_effect == PostEffect::Wave)
		{
			const Vector4 waveExtra[2] =
			{
				m_waveColorCurrent,
				Vector4(m_waveCenter.x, m_waveCenter.y, 0.0f, 0.0f),
			};
			Renderer::GetDeviceContext()->UpdateSubresource(m_waveColorBuffer.Get(), 0, nullptr, waveExtra, 0, 0);
			Renderer::GetDeviceContext()->PSSetConstantBuffers(8, 1, m_waveColorBuffer.GetAddressOf());
		}

		//	セルルックは、調整値(b7)と、深度を奥行きに直す値(b8)を使う
		if (_effect == PostEffect::CelLook)
		{
			const Vector4 lines(celLook.levels, celLook.lineWidth, celLook.depthEdge, celLook.colorEdge);
			Renderer::GetDeviceContext()->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &lines, 0, 0);

			DepthOfFieldExtra extra = m_dofExtra;	//	b8の入れ物は被写界深度と共用(projのx,yは同じ値)
			extra.proj.z = celLook.saturation;
			extra.proj.w = celLook.lineStrength;
			Renderer::GetDeviceContext()->UpdateSubresource(m_dofBuffer.Get(), 0, nullptr, &extra, 0, 0);
			Renderer::GetDeviceContext()->PSSetConstantBuffers(8, 1, m_dofBuffer.GetAddressOf());
		}

		//	被写界深度は、射影行列の値や範囲も使うので、b8に送る
		if (_effect == PostEffect::DepthOfField)
		{
			Renderer::GetDeviceContext()->UpdateSubresource(m_dofBuffer.Get(), 0, nullptr, &m_dofExtra, 0, 0);
			Renderer::GetDeviceContext()->PSSetConstantBuffers(8, 1, m_dofBuffer.GetAddressOf());
		}
	}

	/// <summary>
	/// 指定したエフェクトの調整値を書き換える
	/// </summary>
	void PostProcess::SetEffectParam(PostEffect _effect, Vector4 _param)
	{
		m_effectParams[static_cast<size_t>(_effect)] = _param;
	}


	/// <summary>
	/// PostProcess のポストエフェクトを設定します。
	/// _time が 0 以下なら即座に切り替え、0 より大きければ現在のエフェクトから _time 秒かけてクロスフェードします。
	/// ブレンド中に呼ばれた場合は、向かっている遷移先を新しい遷移元として引き継ぎます。
	/// </summary>
	/// <param name="_effect">適用するポストエフェクトを指定します。</param>
	/// <param name="_time">切り替えにかける秒数。省略時は即座に切り替えます。</param>
	void PostProcess::SetPostEffect(PostEffect _effect, float _time)
	{
		//	ブレンド中なら、すでに向かっている先を新しい遷移元にする
		const PostEffect from = m_isBlending ? m_blendTo : m_postEffect;

		//	即切り替え(変化なし、時間0、Bloomは多パス構成でlerpできないため。DepthOfFieldは深度を使うのでlerpしない)
		if (from == _effect || _time <= 0.0f || from == PostEffect::Bloom || _effect == PostEffect::Bloom
			|| from == PostEffect::DepthOfField || _effect == PostEffect::DepthOfField
			|| from == PostEffect::CelLook || _effect == PostEffect::CelLook)
		{
			m_isBlending = false;
			m_postEffect = _effect;
			return;
		}

		m_blendFrom = from;
		m_blendTo = _effect;
		m_blendTimer = 0.0f;
		m_blendDuration = _time;
		m_isBlending = true;
	}

	/// <summary>
	/// ブラー → 波 の演出を再生開始する。
	/// まずブラーだけをかけ、m_waveBlurHold秒後からm_waveBlendTime秒かけて波へクロスフェードする。
	/// 以降はUpdateWave()が毎フレーム進める
	/// </summary>
	/// <param name="_origin">ブラーと波の中心になる、ワールド座標の位置</param>
	void PostProcess::PlayWave(const Vector3& _origin)
	{
		m_waveOrigin = _origin;
		m_waveTimer = 0.0f;
		m_isWavePlaying = true;
		m_isWaveStarted = false;
		const Vector4 wave = m_effectParams[static_cast<size_t>(PostEffect::Wave)];
		m_waveShaderParam = Vector4(wave.x, wave.y, 0.0f, 0.0f);
		m_waveColorCurrent = m_waveColor;
		SetPostEffect(PostEffect::MotionBlur, 0.0f);
	}

	/// <summary>
	/// 再生中の演出の中心を動かす(中心になる物が動くときに、毎フレーム呼ぶ)
	/// </summary>
	/// <param name="_origin">ワールド座標の位置</param>
	void PostProcess::SetWaveOrigin(const Vector3& _origin)
	{
		m_waveOrigin = _origin;
	}

	/// <summary>
	/// 演出の中心(ワールド座標)が、今のカメラで画面のどこに映るかを求める
	/// カメラが車からずれていても(カメラポイントに寄っている間など)、映っている位置が中心になる
	/// カメラより後ろにあって映らないときは、画面中央にする
	/// </summary>
	/// <param name="_view">描画に使うビュー行列</param>
	/// <param name="_proj">描画に使うプロジェクション行列</param>
	void PostProcess::UpdateWaveCenter(const Matrix4x4& _view, const Matrix4x4& _proj)
	{
		if (!m_isWavePlaying)
		{
			return;
		}

		const Vector4 clip = Vector4::Transform(Vector4(m_waveOrigin.x, m_waveOrigin.y, m_waveOrigin.z, 1.0f), _view * _proj);
		if (clip.w <= 0.0001f)
		{
			m_waveCenter = Vector2(0.5f, 0.5f);
			return;
		}

		//	画面の座標(-1〜1。上が+)を、UV(0〜1。下が+)にする。画面の外へ大きく離れた場合は、近くに留める
		const float u = clip.x / clip.w * 0.5f + 0.5f;
		const float v = -clip.y / clip.w * 0.5f + 0.5f;
		m_waveCenter = Vector2(std::clamp(u, -0.5f, 1.5f), std::clamp(v, -0.5f, 1.5f));
	}

	/// <summary>
	/// 演出の進行を進める。
	/// ① 0〜blurHold秒: ブラーのみ
	/// ② blurHold秒: 波へのクロスフェードを開始。波の時計もここから進める
	/// ③ 波は位相を進めて外へ広げ、振幅は残り時間の割合で0まで下げる
	/// ④ 波の再生時間が終わったらポストエフェクトを切る
	/// </summary>
	void PostProcess::UpdateWave()
	{
		if (!m_isWavePlaying)
		{
			return;
		}

		m_waveTimer += System::FPS::GetDeltaSeconds();

		//	ブラーだけをかけている間
		if (m_waveTimer < m_waveBlurHold)
		{
			return;
		}

		//	ブラーを終えた瞬間に、波へのクロスフェードを始める
		if (!m_isWaveStarted)
		{
			m_isWaveStarted = true;
			SetPostEffect(PostEffect::Wave, m_waveBlendTime);
		}

		//	波の時計はブラー終了から数える
		const Vector4 wave = m_effectParams[static_cast<size_t>(PostEffect::Wave)];
		const float amplitude = wave.x;
		const float width = wave.y;
		const float spreadTime = (std::max)(wave.z, 0.0001f);
		const float duration = (std::max)(wave.w, 0.0001f);

		const float waveTime = m_waveTimer - m_waveBlurHold;
		if (waveTime >= duration)
		{
			m_isWavePlaying = false;
			SetPostEffect(PostEffect::None, 0.0f);
			return;
		}

		const float rate = 1.0f - waveTime / duration;
		//	リングは中心から画面の最も遠い角(縦横比込み)を、太さの余白ぶん越えるところまで、
		//	spreadTime秒かけて一定の速さで広がる
		const float aspect = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());
		const float farX = (std::max)(m_waveCenter.x, 1.0f - m_waveCenter.x) * aspect;
		const float farY = (std::max)(m_waveCenter.y, 1.0f - m_waveCenter.y);
		const float farthest = std::sqrt(farX * farX + farY * farY);
		const float maxRadius = farthest + width * 2.0f;
		const float radius = waveTime / spreadTime * maxRadius;
		m_waveShaderParam = Vector4(amplitude * rate, width, radius, 0.0f);
		m_waveColorCurrent = Vector4(m_waveColor.x, m_waveColor.y, m_waveColor.z, m_waveColor.w * rate);
	}

	/// <summary>
	/// BlendToの進行を進め、完了したら遷移先を正式なエフェクトとして確定する
	/// </summary>
	void PostProcess::UpdateBlend()
	{
		if (!m_isBlending)
		{
			return;
		}

		m_blendTimer += System::FPS::GetDeltaSeconds();
		if (m_blendTimer >= m_blendDuration)
		{
			m_isBlending = false;
			m_postEffect = m_blendTo;
		}
	}

	/// <summary>
	/// セルルックの結果に、ドット調(モザイク)を重ねて、dotMix の割合で混ぜて出力する(案B: 順番にかけて、元の結果と混ぜる)
	/// ① シーンにセルルックをかける(深度を読む) → m_blendRT[0]
	/// ② ①の結果にモザイクをかける → m_blendRT[1]
	/// ③ blendPSでlerp(RT0, RT1, dotMix) → 元の描画ターゲット
	/// セルルックはエフェクト層を使わない(エフェクトもシーンに直接描いてある)ので、層の処理は要らない
	/// </summary>
	void PostProcess::DrawCelLookWithDots()
	{
		auto* dc = Renderer::GetDeviceContext();
		const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		ID3D11ShaderResourceView* nullSrvs[2] = {};

		//	中間RTには生の結果をそのまま書く(アルファブレンドで目減りさせない)
		Renderer::SetBlendState(BS_NONE);

		// ① セルルック
		dc->PSSetShaderResources(0, 2, nullSrvs);
		SetRenderTargetNoDepth(&m_blendRT[0]);
		dc->ClearRenderTargetView(m_blendRT[0].GetView(), clear);

		m_sprite.SetTextureSRV(m_renderTaget.GetSRV());
		m_sprite.SetShader(&m_shaders[static_cast<size_t>(PostEffect::CelLook)]);
		UpdateParamBuffer(PostEffect::CelLook);
		ID3D11ShaderResourceView* depthSRV = m_depthStencil.GetSRV();
		dc->PSSetShaderResources(1, 1, &depthSRV);
		m_sprite.Draw(Matrix4x4::Identity);

		// ② ドット調(モザイク)。縦のドット数は、画面の縦横比に合わせて、ドットが正方形になるようにする
		dc->PSSetShaderResources(0, 2, nullSrvs);
		SetRenderTargetNoDepth(&m_blendRT[1]);
		dc->ClearRenderTargetView(m_blendRT[1].GetView(), clear);

		m_sprite.SetTextureSRV(m_blendRT[0].GetSRV());
		m_sprite.SetShader(&m_shaders[static_cast<size_t>(PostEffect::Mosaic)]);
		{
			const float aspect = static_cast<float>(Application::GetHeight()) / static_cast<float>(Application::GetWidth());
			const Vector4 dots(celLook.dotBlockCountX, celLook.dotBlockCountX * aspect, 0.0f, 0.0f);
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &dots, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		m_sprite.Draw(Matrix4x4::Identity);

		// ③ 混ぜる：t0=セルルックのみ t1=セルルック+ドット調
		dc->PSSetShaderResources(0, 2, nullSrvs);
		SetRenderTarget(&g_renderTarget, &g_depthStencil);

		ID3D11ShaderResourceView* dotsSRV = m_blendRT[1].GetSRV();
		dc->PSSetShaderResources(1, 1, &dotsSRV);

		m_sprite.SetTextureSRV(m_blendRT[0].GetSRV());
		m_sprite.SetShader(&m_blendShader);
		{
			const Vector4 blendParam(std::clamp(celLook.dotMix, 0.0f, 1.0f), 0.0f, 0.0f, 0.0f);
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &blendParam, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		Renderer::SetBlendState(BS_ALPHABLEND);
		m_sprite.Draw(Matrix4x4::Identity);

		//	t1に残したSRVを外して、次のフレームで深度を描けるようにする
		dc->PSSetShaderResources(1, 1, nullSrvs);
		m_sprite.SetShader(&m_shaders[static_cast<size_t>(PostEffect::None)]);
		Renderer::SetBlendState(BS_ALPHABLEND);
	}

	/// <summary>
	/// ブレンド中の描画。
	/// ① _srcに遷移元エフェクトを適用 → m_blendRT[0]
	/// ② _srcに遷移先エフェクトを適用 → m_blendRT[1]
	/// ③ blendPSでlerp(RT0, RT1, t) → 元の描画ターゲット
	/// </summary>
	/// <param name="_src">エフェクトをかける元の画像(シーン、またはエフェクト層)</param>
	/// <param name="_additive">trueなら最後の出力を加算合成にする(エフェクト層用)</param>
	void PostProcess::DrawBlended(ID3D11ShaderResourceView* _src, bool _additive)
	{
		auto* dc = Renderer::GetDeviceContext();
		const float clear[4] = { 0.0f, 0.0f, 0.0f, 0.0f };
		ID3D11ShaderResourceView* nullSrvs[2] = {};

		const PostEffect effects[2] = { m_blendFrom, m_blendTo };

		//	中間RTには生の結果をそのまま書く(アルファブレンドで目減りさせない)
		Renderer::SetBlendState(BS_NONE);
		for (int i = 0; i < 2; i++)
		{
			//	RTVにするテクスチャが前のパスのSRVとして残らないように外す
			dc->PSSetShaderResources(0, 2, nullSrvs);

			SetRenderTargetNoDepth(&m_blendRT[i]);
			dc->ClearRenderTargetView(m_blendRT[i].GetView(), clear);

			m_sprite.SetTextureSRV(_src);
			m_sprite.SetShader(&m_shaders[static_cast<size_t>(effects[i])]);
			UpdateParamBuffer(effects[i]);
			m_sprite.Draw(Matrix4x4::Identity);
		}

		//	合成：t0=遷移元の結果(Spriteが管理) t1=遷移先の結果(直接バインド)
		dc->PSSetShaderResources(0, 2, nullSrvs);
		SetRenderTarget(&g_renderTarget, &g_depthStencil);

		ID3D11ShaderResourceView* toSRV = m_blendRT[1].GetSRV();
		dc->PSSetShaderResources(1, 1, &toSRV);

		m_sprite.SetTextureSRV(m_blendRT[0].GetSRV());
		m_sprite.SetShader(&m_blendShader);
		{
			const float t = std::clamp(m_blendTimer / m_blendDuration, 0.0f, 1.0f);
			Vector4 blendParam(t, 0.0f, 0.0f, 0.0f);
			dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &blendParam, 0, 0);
			dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());
		}
		Renderer::SetBlendState(_additive ? BS_ADDITIVE : BS_ALPHABLEND);
		m_sprite.Draw(Matrix4x4::Identity);

		dc->PSSetShaderResources(1, 1, nullSrvs);
		Renderer::SetBlendState(BS_ALPHABLEND);
	}

	/// <summary>
	/// フェードアウト。映る範囲を、外側から円状に小さくする
	/// 途中で呼んだ場合は、今の開き具合から続ける
	/// </summary>
	/// <param name="_time">全開から閉じきるまでの秒数。0以下なら即座に真っ黒にする</param>
	void PostProcess::IrisOut(float _time)
	{
		StartIris(0.0f, _time);
	}

	/// <summary>
	/// フェードイン。中央から、映る範囲を円状に広げる
	/// 途中で呼んだ場合は、今の開き具合から続ける
	/// </summary>
	/// <param name="_time">真っ黒から全開になるまでの秒数。0以下なら即座に全開にする</param>
	void PostProcess::IrisIn(float _time)
	{
		StartIris(1.0f, _time);
	}

	void PostProcess::StartIris(float _target, float _time)
	{
		m_irisTarget = _target;
		if (_time <= 0.0f)
		{
			m_irisOpen = _target;
			return;
		}
		m_irisSpeed = 1.0f / _time;
	}

	/// <summary>
	/// アイリスフェードを1フレーム進めて、画面全体に重ねる。全開のときは何も描かない
	/// 呼ぶ時点の描画先(バックバッファ)へそのまま描くので、UIを描いた後に呼ぶ
	/// </summary>
	void PostProcess::DrawIris()
	{
		if (m_irisOpen != m_irisTarget)
		{
			const float step = m_irisSpeed * (std::min)(System::FPS::GetDeltaSeconds(), IRIS_MAX_DELTA);
			m_irisOpen = (m_irisTarget > m_irisOpen)
				? (std::min)(m_irisOpen + step, m_irisTarget)
				: (std::max)(m_irisOpen - step, m_irisTarget);
		}

		if (m_irisOpen >= 1.0f)
		{
			return;
		}

		//	半径は、開き具合 0 で 0、1 で画面の一番遠い角の外まで。動き始めと終わりはゆっくりにする
		const float aspect = static_cast<float>(Application::GetWidth()) / static_cast<float>(Application::GetHeight());
		const float farthest = 0.5f * std::sqrt(aspect * aspect + 1.0f);
		const float eased = m_irisOpen * m_irisOpen * (3.0f - 2.0f * m_irisOpen);
		const Vector4 param(eased * (farthest + IRIS_EDGE_WIDTH), IRIS_EDGE_WIDTH, aspect, 0.0f);

		auto* dc = Renderer::GetDeviceContext();
		dc->UpdateSubresource(m_paramBuffer.Get(), 0, nullptr, &param, 0, 0);
		dc->PSSetConstantBuffers(7, 1, m_paramBuffer.GetAddressOf());

		Renderer::SetDepthEnable(false);
		Renderer::SetBlendState(BS_ALPHABLEND);
		m_sprite.SetShader(&m_irisShader);
		m_sprite.Draw(Matrix4x4::Identity);
		Renderer::SetDepthEnable(true);
	}

	//	各エフェクトの調整値を変更する（PostProcess::Param::SetXxx(...) の形で呼ぶ）

	void PostProcess::Param::SetBlurStrength(float _strength)
	{
		PostProcess::SetEffectParam(PostEffect::Blur, Vector4(_strength, 0.0f, 0.0f, 0.0f));
	}

	void PostProcess::Param::SetVignette(float _radius, float _softness)
	{
		PostProcess::SetEffectParam(PostEffect::Vignette, Vector4(_radius, _softness, 0.0f, 0.0f));
	}

	void PostProcess::Param::SetColorGrading(float _brightness, float _contrast, float _saturation)
	{
		PostProcess::SetEffectParam(PostEffect::ColorGrading, Vector4(_brightness, _contrast, _saturation, 0.0f));
	}

	void PostProcess::Param::SetChromaticAberrationStrength(float _strength)
	{
		PostProcess::SetEffectParam(PostEffect::ChromaticAberration, Vector4(_strength, 0.0f, 0.0f, 0.0f));
	}

	void PostProcess::Param::SetFilmGrainIntensity(float _intensity)
	{
		PostProcess::SetEffectParam(PostEffect::FilmGrain, Vector4(_intensity, 0.0f, 0.0f, 0.0f));
	}

	void PostProcess::Param::SetSharpenAmount(float _amount)
	{
		PostProcess::SetEffectParam(PostEffect::Sharpen, Vector4(_amount, 0.0f, 0.0f, 0.0f));
	}

	void PostProcess::Param::SetMosaicBlockCount(float _x, float _y)
	{
		PostProcess::SetEffectParam(PostEffect::Mosaic, Vector4(_x, _y, 0.0f, 0.0f));
	}

	void PostProcess::Param::SetPosterizationTone(float _r, float _g, float _b)
	{
		PostProcess::SetEffectParam(PostEffect::Posterization, Vector4(_r, _g, _b, 0.0f));
	}

	void PostProcess::Param::SetSepiaTint(float _r, float _g, float _b)
	{
		PostProcess::SetEffectParam(PostEffect::Sepia, Vector4(_r, _g, _b, 0.0f));
	}

	void PostProcess::Param::SetMonochromeWeight(float _r, float _g, float _b)
	{
		PostProcess::SetEffectParam(PostEffect::Monochrome, Vector4(_r, _g, _b, 0.0f));
	}

	void PostProcess::Param::SetMotionBlur(float _strength, float _centerX, float _centerY)
	{
		PostProcess::SetEffectParam(PostEffect::MotionBlur, Vector4(_strength, _centerX, _centerY, 0.0f));
	}

	void PostProcess::Param::SetWave(float _amplitude, float _width, float _spreadTime, float _duration)
	{
		PostProcess::SetEffectParam(PostEffect::Wave, Vector4(_amplitude, _width, _spreadTime, _duration));
	}

	void PostProcess::Param::SetWaveColor(float _r, float _g, float _b, float _intensity)
	{
		m_waveColor = Vector4(_r, _g, _b, _intensity);
	}

	void PostProcess::Param::SetWaveBlend(float _blurHold, float _blendTime)
	{
		m_waveBlurHold = (std::max)(_blurHold, 0.0f);
		m_waveBlendTime = (std::max)(_blendTime, 0.0f);
	}

	void PostProcess::Param::SetBloom(float _threshold, float _intensity, float _blurStrength)
	{
		PostProcess::SetEffectParam(PostEffect::Bloom, Vector4(_threshold, _intensity, _blurStrength, 0.0f));
	}

	void PostProcess::Param::SetDepthOfField(float _focusDistance, float _focusRange, float _transition, float _maxBlur)
	{
		PostProcess::SetEffectParam(PostEffect::DepthOfField, Vector4(_focusDistance, _focusRange, _transition, _maxBlur));
	}

	void PostProcess::Param::SetDepthOfFieldArea(float _blend, const Vector3& _center, float _radius, float _transition)
	{
		m_dofExtra.proj.w = _blend;
		m_dofExtra.area = Vector4(_center.x, _center.y, _center.z, _radius);
		m_dofExtra.lens.x = _transition;
	}

	void PostProcess::Param::SetDepthOfFieldProjection(const Matrix4x4& _projection)
	{
		m_dofExtra.proj.x = _projection._33;
		m_dofExtra.proj.y = _projection._43;
		m_dofExtra.lens.y = _projection._11;
		m_dofExtra.lens.z = _projection._22;
	}

	bool PostProcess::CelLookSettings::Load(const char* _path)
	{
		System::FileLoad::CSVReader csv;
		if (!csv.Load(_path))
		{
			return false;
		}

		const std::vector<std::string> names = csv.GetColumn(0);
		const std::vector<std::string> values = csv.GetColumn(1);
		for (size_t row = 1; row < names.size() && row < values.size(); row++)
		{
			const float value = System::Convert::String::ToFloat(values[row]);
			if (names[row] == "Enabled") { enabled = value != 0.0f; }
			else if (names[row] == "Levels") { levels = value; }
			else if (names[row] == "LineWidth") { lineWidth = value; }
			else if (names[row] == "LineStrength") { lineStrength = value; }
			else if (names[row] == "DepthEdge") { depthEdge = value; }
			else if (names[row] == "ColorEdge") { colorEdge = value; }
			else if (names[row] == "Saturation") { saturation = value; }
			else if (names[row] == "DotMix") { dotMix = value; }
			else if (names[row] == "DotBlockCountX") { dotBlockCountX = value; }
		}
		return true;
	}

	bool PostProcess::CelLookSettings::Save(const char* _path) const
	{
		System::FileLoad::CSVReader csv;
		csv.AddRow({ "Name", "Value" });
		csv.AddRow({ "Enabled", enabled ? "1" : "0" });
		csv.AddRow({ "Levels", std::to_string(levels) });
		csv.AddRow({ "LineWidth", std::to_string(lineWidth) });
		csv.AddRow({ "LineStrength", std::to_string(lineStrength) });
		csv.AddRow({ "DepthEdge", std::to_string(depthEdge) });
		csv.AddRow({ "ColorEdge", std::to_string(colorEdge) });
		csv.AddRow({ "Saturation", std::to_string(saturation) });
		csv.AddRow({ "DotMix", std::to_string(dotMix) });
		csv.AddRow({ "DotBlockCountX", std::to_string(dotBlockCountX) });
		return csv.Save(_path);
	}

	void PostProcess::Param::SetDepthOfFieldShowFocus(bool _show)
	{
		m_dofExtra.proj.z = _show ? 1.0f : 0.0f;
	}
}
