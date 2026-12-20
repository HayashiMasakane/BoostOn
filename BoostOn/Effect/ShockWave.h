#pragma once

/**
 * @file ShockWave.h
 * @brief 車の先端から後ろへ円すい状に広がる衝撃波(ソニックブーム)を描くShockWaveクラスの宣言
 */

#include <string>
#include "System/Effect.h"
#include "System/BillboardQuad.h"

namespace Effects
{
	/**
	 * @class ShockWave
	 * @brief Play()すると、SRTの位置と向きを基準に、ソニックブーム風の衝撃波を出す(ドリフト解除のブーストの演出)
	 *
	 * 車の少し前を頂点にして、斜め後ろへ広がる円すいを描く。画面全体を覆わないよう、円すいは車のまわりに収まる大きさにする。
	 * 車に重ならないように、頂点の近くは描かず、車の幅より大きくなった所(ConeStart)から後ろだけを描く。
	 *   筋   : 円すいの面に貼り付いて、後ろへ伸びる光の線(円すいの形が分かる)
	 *   輪   : 後ろへ流れながら、円すいに合わせて大きくなる輪(進行方向に垂直)
	 * 向きはSRTの rot.y(左右の向き)と rot.x(前後の傾き)。ワールドに置く板なので、遠近が付き、地面や壁の裏は隠れる。
	 * 中心はSRTの位置(毎フレームSetSRTすれば、動く物に追従する)。加算合成(GetBlendType()の既定)で描く。
	 * GetEffectManager().AddEffect<ShockWave>(名前)で生成し、Player::SetShockWave()で渡すと、ドリフト解除のブーストで発動する。
	 *
	 * 形・色・時間などの値は、プレビューモードの「EffectManager」ウィンドウか、SETTINGS_PATH のCSV(Name,Value,Description)で変えられる。
	 * CSVが無いとき、項目が無いときは、Params の初期値を使う。範囲の外の値は、範囲内に直す。
	 */
	class ShockWave : public System::Effect::Effect
	{
	public:
		static constexpr const char* SETTINGS_PATH = "Data/Effect/ShockWave.csv";

		//	CSVで変えられる値(長さはワールド単位。車の長さが25ほど)。コメントの先頭が、CSVの項目名
		struct Params
		{
			float height = 4.0f;			//	Height : 足元から、円すいの軸(車体の中ほど)までの高さ
			Vector3 color = Vector3(0.55f, 0.75f, 1.0f);	//	ColorR, ColorG, ColorB : 色(0〜1)

			float apexForward = 28.0f;		//	ApexForward : 円すいの頂点の位置(車の中心から前へ)
			float coneStart = 22.0f;		//	ConeStart : 描き始める位置(頂点から後ろへ)。小さくすると車に重なる
			float coneLength = 33.0f;		//	ConeLength : 円すいの終わりの位置(頂点から後ろへ)。長くするとカメラに近づき、画面を覆いやすくなる
			float slope = 0.38f;			//	Slope : 後ろへ1進むごとに半径が広がる量(大きいほど開いた円すい)

			int ringCount = 3;				//	RingCount : 後ろへ流れる輪の数(0で輪なし)
			float ringInterval = 0.07f;		//	RingInterval : 輪を出す間隔(秒)
			float ringSpeed = 38.0f;		//	RingSpeed : 輪が後ろへ流れる速さ
			float ringOpacity = 0.4f;		//	RingOpacity : 輪の濃さ(0.1より薄い部分は描かれない)
			float ringThickness = 0.05f;	//	RingThickness : 輪の線の太さ(輪の半径に対する割合)
			float ringSpin = 5.0f;			//	RingSpin : 輪の回る速さ(ラジアン/秒)

			int lineCount = 12;				//	LineCount : 円すいの面に沿う筋の数(0で筋なし)
			float lineGrow = 0.12f;			//	LineGrow : 筋が後ろまで伸びきる時間(秒)
			float lineLife = 0.4f;			//	LineLife : 筋が消えるまでの時間(秒)
			float lineWidth = 0.8f;			//	LineWidth : 筋の太さ
			float lineOpacity = 0.35f;		//	LineOpacity : 筋の濃さ(0.1より薄い部分は描かれない)
			float lineSpin = 1.5f;			//	LineSpin : 筋全体の回る速さ(ラジアン/秒)
		};

	private:
		System::Effect::BillboardQuad m_ringQuad;	//	輪の絵を貼った板
		System::Effect::BillboardQuad m_lineQuad;	//	筋の絵を貼った板

		Params m_params;
		float m_age = 0.0f;				//	Play()からの経過時間(秒)
		bool m_isPlaying = false;
		float m_ringTextureThickness = -1.0f;	//	今の輪の画像を作ったときの太さ

	private:
		void CreateRingTexture();
		void CreateLineTexture();
		void DrawLines(const Vector3& _apex, const Matrix4x4& _rotation);
		void DrawRings(const Vector3& _apex, const Matrix4x4& _rotation);

	public:
		ShockWave();

		//	衝撃波を出す(再生中なら、最初からやり直す)。呼ぶ前に、SetSRTで位置と向きを合わせる
		void Play();

		bool IsPlaying() const { return m_isPlaying; }

		void Update(float _deltaSeconds) override;
		void Draw(const Camera& _camera) override;

		//	確認ウィンドウからの発動
		bool CanPreviewPlay() const override { return true; }
		void PreviewPlay() override { Play(); }

	protected:
		int OnSettingsChanged() override;
	};
}
