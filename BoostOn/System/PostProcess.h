#pragma once
#include"System/RenderTarget.h"
#include"System/DepthStencil.h"
#include"System/Sprite.h"
#include"System/Shader.h"
#include<wrl/client.h>
#include<array>

class Camera;

namespace System
{
	/// <summary>
	/// ポストプロセス
	/// </summary>
	class PostProcess
	{
	public:
		enum class PostEffect
		{
			None,					//	エフェクトなし（素通し）
			Blur,					//	ブラー（ぼかし）
			Vignette,				//	ビネット（画面端を暗く）
			ColorGrading,			//	色調補正（明るさ・コントラスト・彩度）
			ChromaticAberration,	//	クロマティックアベレーション（色収差）
			FilmGrain,				//	フィルムグレイン（ノイズ）
			Sharpen,				//	シャープ化
			Mosaic,					//	モザイク
			Posterization,			//	ポスタリゼーション
			Sepia,					//	セピア
			Monochrome,				//	モノクロ
			MotionBlur,			//	MotionBlur (radial)
			Wave,					//	ウェーブ（画面中心から広がる波紋でゆがめる）
			Bloom,					//	ブルーム（明るい部分の発光・滲み。他とは違い複数パスで処理する）
			DepthOfField,			//	被写界深度（深度を使い、ピントから離れた所をぼかす。切り替えはクロスフェードしない）
			CelLook,				//	セルルック調(明るさを段に分けて、輪郭線を引く。深度を使うので、クロスフェードしない)

			Count,					//	エフェクトの数（末尾に置いておくことで自動的に数える）
		};

		/// <summary>
		/// セルルック調の調整値。CSVに保存でき、Init()で読み込む(Releaseでも反映される)
		/// ON の間は、エフェクトが「なし」や被写界深度のときに、代わりにセルルックをかける
		/// (ブーストの波紋など、ほかのエフェクトの再生中はそちらが優先)
		/// </summary>
		struct CelLookSettings
		{
			static constexpr const char* DEFAULT_PATH = "Data/Effect/CelLook.csv";

			bool enabled = true;			//	使うか。CSVの項目名: Enabled
			float levels = 5.0f;			//	明るさの段の数。CSVの項目名: Levels
			float lineWidth = 1.5f;			//	輪郭線の太さ(画面の高さ720のときのピクセル数)。CSVの項目名: LineWidth
			float lineStrength = 0.9f;		//	輪郭線の濃さ(0で線なし)。CSVの項目名: LineStrength
			float depthEdge = 0.08f;		//	形の境目とみなす奥行きの変化(小さいほど線が増える)。CSVの項目名: DepthEdge
			float colorEdge = 0.35f;		//	色の境目とみなす明るさの差(小さいほど線が増える)。CSVの項目名: ColorEdge
			float saturation = 1.25f;		//	彩度の倍率。CSVの項目名: Saturation
			float dotMix = 0.0f;			//	ドット調(モザイク)を、セルルックの結果にどれだけ混ぜるか(0で混ぜない、1でドット調のみ)。CSVの項目名: DotMix
			float dotBlockCountX = 160.0f;	//	ドット調の横のドット数(縦は画面の縦横比から決める)。CSVの項目名: DotBlockCountX

			bool Load(const char* _path = DEFAULT_PATH);
			bool Save(const char* _path = DEFAULT_PATH) const;
		};
		static CelLookSettings celLook;

		/// <summary>
		/// 各エフェクトの調整値をまとめたスコープ。
		/// </summary>
		struct Param
		{
			static void SetBlurStrength(float _strength);
			static void SetVignette(float _radius, float _softness);
			static void SetColorGrading(float _brightness, float _contrast, float _saturation);
			static void SetChromaticAberrationStrength(float _strength);
			static void SetFilmGrainIntensity(float _intensity);
			static void SetSharpenAmount(float _amount);
			static void SetMosaicBlockCount(float _x, float _y);
			static void SetPosterizationTone(float _r, float _g, float _b);
			static void SetSepiaTint(float _r, float _g, float _b);
			static void SetMonochromeWeight(float _r, float _g, float _b);

			//	strength: 0.0-1.0 (about 0.03), center UV
			static void SetMotionBlur(float _strength, float _centerX = 0.5f, float _centerY = 0.5f);

			//	衝撃波の調整値。PlayWave()で再生される波に使われる
			//	amplitude: 画面を外へ押し出す強さ(UV単位、0.03程度。マイナスにすると内側へ引き込む)
			//	width: リングの太さ(UV単位、0.08程度)
			//	spreadTime: リングが中心から広がり、画面の端を抜けきるまでの時間(秒、0.5程度)
			//	duration: 衝撃波が消えるまでの時間(秒)。強さはこの時間で0まで下がる
			static void SetWave(float _amplitude, float _width, float _spreadTime, float _duration);

			//	衝撃波のリングに加える色。intensity: 色の強さ(1.0で元の色にそのまま足す)
			//	再生中は強さも押し出しと同じように0まで下がる
			static void SetWaveColor(float _r, float _g, float _b, float _intensity);

			//	PlayWave()の「ブラー → 波」の流れの調整値
			//	blurHold: 最初にブラーだけをかけておく時間(秒)
			//	blendTime: ブラーから波へクロスフェードで移る時間(秒。durationより短くする)
			//	ブラー自体の強さはSetMotionBlurで決める
			static void SetWaveBlend(float _blurHold, float _blendTime);

			//	threshold: この明るさを超えた部分だけ光らせる（HDRレンダーターゲットなので1.0を超える値も指定できる）
			//	intensity: 発光の強さ　blurStrength: 光の滲みの広さ
			static void SetBloom(float _threshold, float _intensity, float _blurStrength);

			//	--- 被写界深度 ---
			//	focusDistance: ピントの距離(カメラからの奥行き)　focusRange: ピントの前後で、ぼけない幅
			//	transition: ぼけ始めてから最大になるまでの幅　maxBlur: 最大のぼけ半径(画面の高さ720のときのピクセル数)
			static void SetDepthOfField(float _focusDistance, float _focusRange, float _transition, float _maxBlur);

			//	距離方式(範囲の中心から、3D空間で離れるほどぼかす)
			//	blend: 距離方式の割合(0=奥行き方式、1=距離方式)　center: 範囲の中心(カメラから見た座標)
			//	radius: くっきりする半径　transition: ぼけ始めてから最大になるまでの距離
			static void SetDepthOfFieldArea(float _blend, const Vector3& _center, float _radius, float _transition);

			//	深度を奥行きに直すのに使う、画面を描いたカメラのプロジェクション行列
			static void SetDepthOfFieldProjection(const Matrix4x4& _projection);

			//	trueなら、ぼける範囲を色で表示する(確認用)
			static void SetDepthOfFieldShowFocus(bool _show);
		};



	private:
		//	PostEffectの値をそのままインデックスに使うため、要素数はCountに合わせる
		static constexpr size_t EffectCount = static_cast<size_t>(PostEffect::Count);

		static System::DepthStencil m_depthStencil;		//	深度テクスチャ
		static System::RenderTarget m_renderTaget;		//	レンダーターゲット
		static System::RenderTarget m_effectRenderTaget;	//	エフェクト(EngineFlare/GroundDust/WindSwirl等)を描く層。
												//	メインシーンとは別にぼかして加算合成することで、
												//	隠れていない物(車)の色がエフェクトのぼかしに回り込まないようにする
		static Sprite m_sprite;							//	画面全体を覆うスプライト

		//	エフェクトごとのシェーダー。添字はPostEffectの値と対応する
		static std::array<Shader, EffectCount> m_shaders;

		//	エフェクトごとの調整値。添字はPostEffectの値と対応する
		//	static にして、シーン側からインスタンスなしで変更できるようにする
		static std::array<Vector4, EffectCount> m_effectParams;

		//	エフェクトの調整値をシェーダーに渡すための定数バッファ（register(b7)にバインドする）
		static Microsoft::WRL::ComPtr<ID3D11Buffer> m_paramBuffer;

		//	static にして、インスタンスを持たないシーン側からも
		//	PostProcess::SetPostEffect(...) の形で直接呼べるようにする
		static PostEffect m_postEffect;

		//	--------------------------------------------------
		//	ブルーム専用のリソース
		//	他のエフェクトと違い「輝度抽出→横ブラー→縦ブラー→合成」の4パス構成になるため、
		//	専用のレンダーターゲットとシェーダーを別で持つ
		//	--------------------------------------------------
		static System::RenderTarget m_bloomBrightRT;		//	輝度抽出結果（明るい部分だけ）を書き込む先。元の画面と同じ解像度
		static System::RenderTarget m_bloomBlurRT[2];		//	ブラーのピンポン用。軽くするため半分の解像度で作る

		static Shader m_bloomExtractShader;				//	輝度抽出パス用シェーダー
		static Shader m_bloomBlurShader;					//	横/縦ブラーパス用シェーダー（方向はパラメータで切り替える）
		static Shader m_bloomCompositeShader;				//	合成パス用シェーダー

		//	--------------------------------------------------
		//	エフェクト間ブレンド(BlendTo)用
		//	遷移元・遷移先それぞれのエフェクトを別RTに適用し、blendPSでlerpして出力する
		//	--------------------------------------------------
		static System::RenderTarget m_blendRT[2];			//	[0]=遷移元の結果 [1]=遷移先の結果
		static Shader m_blendShader;						//	lerp合成用シェーダー

		static bool m_isBlending;					//	ブレンド中か
		static PostEffect m_blendFrom;				//	遷移元エフェクト
		static PostEffect m_blendTo;				//	遷移先エフェクト
		static float m_blendTimer;					//	経過時間(秒)
		static float m_blendDuration;				//	ブレンドにかける時間(秒)

		//	--------------------------------------------------
		//	ウェーブ(PlayWaveで再生する一発の波紋演出)
		//	--------------------------------------------------
		//	調整値はm_effectParams[Wave]に持つ(x:押し出しの強さ y:リングの太さ z:広がりきる時間 w:再生時間)。
		//	再生中にシェーダーへ送る値(x:強さ y:太さ z:リング半径)は別に持ち、毎フレームUpdateWaveが作る
		static Vector4 m_waveShaderParam;
		static Vector4 m_waveColor;					//	リングに加える色(xyz: RGB, w: 最大の強さ)
		static Vector4 m_waveColorCurrent;			//	今フレームのリングの色(wは残り時間の割合で下げた強さ)。シェーダーへ送る値
		static Microsoft::WRL::ComPtr<ID3D11Buffer> m_waveColorBuffer;	//	リングの色を渡す定数バッファ（register(b8)）
		static float m_waveBlurHold;				//	最初にブラーだけをかけておく時間(秒)
		static float m_waveBlendTime;				//	ブラーから波へクロスフェードする時間(秒)
		static float m_waveTimer;					//	再生開始からの経過時間(秒)
		static bool m_isWavePlaying;				//	再生中か
		static bool m_isWaveStarted;				//	ブラーが終わり、波へのブレンドを始めたか
		static Vector3 m_waveOrigin;				//	演出の中心になる、ワールド座標の位置
		static Vector2 m_waveCenter;				//	演出の中心が映る画面上の位置(UV)。UpdateWaveCenterが毎フレーム求める

		//	--------------------------------------------------
		//	アイリスフェード(画面の中央の円の内側だけを見せるフェード)
		//	--------------------------------------------------
		static constexpr float IRIS_EDGE_WIDTH = 0.005f;		//	円の縁のぼかし幅(画面の高さを1とした長さ)
		static constexpr float IRIS_MAX_DELTA = 1.0f / 30.0f;	//	1フレームで進める時間の上限(秒)。読み込み直後の長いフレームで、一気に進まないようにする
		static Shader m_irisShader;
		static float m_irisOpen;		//	今の開き具合(1: 全部見える 0: 真っ黒)
		static float m_irisTarget;		//	向かっている開き具合
		static float m_irisSpeed;		//	開き具合が1秒で変わる量

		//	--------------------------------------------------
		//	被写界深度
		//	ピントの値は m_effectParams[DepthOfField] に持ち(b7)、残りは下の値を b8 で送る
		//	--------------------------------------------------
		//	並びは depthOfFieldPS.hlsl の DepthOfFieldExtra と同じ
		struct DepthOfFieldExtra
		{
			Vector4 proj;	//	x: 射影の_33  y: 射影の_43  z: 範囲を色で表示  w: 距離方式の割合
			Vector4 area;	//	xyz: 範囲の中心  w: くっきりする半径
			Vector4 lens;	//	x: 距離方式の変化の距離  y: 射影の_11  z: 射影の_22
		};
		static DepthOfFieldExtra m_dofExtra;
		static Microsoft::WRL::ComPtr<ID3D11Buffer> m_dofBuffer;


	private:
		static void SetRenderTarget(const RenderTarget* _pViews, const DepthStencil* _pView);

		//	深度を使わないポストプロセス用パス（ブルームの中間パス）向けに、
		//	レンダーターゲットとビューポートだけを設定する
		static void SetRenderTargetNoDepth(const RenderTarget* _pTarget);

		//	現在選択されているエフェクトに応じたパラメータをGPUへ送る
		static void UpdateParamBuffer(PostEffect _effect);

		//	BlendToの進行を1フレーム分進める(Begin()で呼ぶ)
		static void UpdateBlend();

		//	ウェーブの進行を1フレーム分進める(Begin()で呼ぶ)。終わったらエフェクトを切る
		static void UpdateWave();

		//	ブレンド中の描画。_srcにblendFrom/blendToを別々に適用してlerpし、現在の描画先へ出力する
		static void DrawBlended(ID3D11ShaderResourceView* _src, bool _additive);

		//	指定したエフェクトの調整値を書き換える（各SetXxx関数の共通処理）
		static void SetEffectParam(PostEffect _effect, Vector4 _param);

		//	ブルームの描画本体（輝度抽出→横ブラー→縦ブラー→合成）
		static void DrawBloom();

		//	セルルックの結果に、ドット調(モザイク)を重ねて、dotMix の割合で混ぜて出力する(深度を使うので、セルルックだけは直接レンダーターゲットへ描く)
		static void DrawCelLookWithDots();

		//	アイリスフェードの向かう先と、かける時間を設定する(IrisIn / IrisOut の共通処理)
		static void StartIris(float _target, float _time);


	public:
		//	Rendererと同じ、全部staticのクラス。アプリで1組だけ持ち、シーンからは持たない
		//	(シーンごとに持つと、シーンに入るたびに描画先を作り直すことになり、往復するたびに使用メモリが増えていた)
		//	Init()はGameInit()でRenderer::Init()のあとに、Uninit()はGameUninit()でRenderer::Uninit()の前に呼ぶ
		PostProcess() = delete;

		//	描画先・シェーダー・定数バッファを作る(アプリの起動時に1回)
		static void Init();
		//	すべて手放す(アプリの終了時に1回。何度呼んでもよい)
		static void Uninit();
		//	画面サイズに合わせて、描画先を作り直す(GameResize()から呼ぶ)
		static void Resize();
		static void ReleaseBackBufferRefs();

		static void Begin();
		static void End();

		//	EffectManager::DrawAll()の直前に呼ぶ。以降の描画先を、メインシーンとは別のエフェクト専用層に切り替える
		//	(PostEffect::None・Bloomのときは何もしない。メインシーンにそのまま描かせる)
		static void BeginEffectLayer();

		//	エフェクトを_effectに変更する。_time<=0なら即座に切り替え、
		//	0より大きければ現在のエフェクトから_time秒かけてクロスフェードする。
		//	Bloomが関わる場合(多パスでブレンドできない)や_time<=0のときは即座に切り替える
		static void SetPostEffect(PostEffect _effect, float _time = 0.0f);
		//	今選ばれているエフェクト
		static PostEffect GetPostEffect() { return m_postEffect; }

		//	ブラーをかけ、そこから _origin(ワールド座標)が映る位置を中心に広がる波紋へ徐々にブレンドする演出を一発再生する。
		//	調整値はParam::SetWave / SetWaveBlend / SetMotionBlurで決める(中心は _origin を使うので、SetMotionBlurの中心は使わない)。
		//	再生が終わると自動でPostEffect::Noneに戻る
		static void PlayWave(const Vector3& _origin);
		//	再生中の演出の中心を動かす(中心になる物が動くとき)
		static void SetWaveOrigin(const Vector3& _origin);
		//	演出の中心が画面のどこに映るかを、今のカメラの行列で求め直す(Scene::Draw()が、Begin()の前に毎フレーム呼ぶ)
		static void UpdateWaveCenter(const Matrix4x4& _view, const Matrix4x4& _proj);
		static bool IsWavePlaying() { return m_isWavePlaying; }

		//	--- アイリスフェード ---
		//	SetPostEffect() のエフェクトとは別の仕組みなので、同時に使える。UIも含めた画面全体を覆い、シーンを切り替えても状態は続く
		//	例: IrisOut() を呼ぶ → IsIrisClosed() が true になったらシーンを切り替える → 次のシーンで IrisIn() を呼ぶ

		static constexpr float DEFAULT_IRIS_TIME = 1.0f;	//	フェードにかける時間の既定値(秒)

		//	フェードアウト: 映る範囲を、外側から円状に小さくして、真っ黒にする。_time は全開から閉じきるまでの秒数(0以下なら即座)
		static void IrisOut(float _time = DEFAULT_IRIS_TIME);
		//	フェードイン: 中央から、映る範囲を円状に広げる。_time は真っ黒から全開になるまでの秒数(0以下なら即座)
		static void IrisIn(float _time = DEFAULT_IRIS_TIME);
		//	フェードの途中か
		static bool IsIrisMoving() { return m_irisOpen != m_irisTarget; }
		//	閉じきって、真っ黒か
		static bool IsIrisClosed() { return m_irisOpen <= 0.0f; }
		//	フェードを1フレーム進めて、画面に重ねる(GameDraw()が、UIを描いた後に毎フレーム1回呼ぶ)
		static void DrawIris();

	};




}
