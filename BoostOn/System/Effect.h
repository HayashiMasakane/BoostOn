#pragma once

/**
 * @file Effect.h
 * @brief ワールドに配置して使う各種エフェクトの共通処理をまとめた基底クラスの宣言
 */

#include "CommonTypes.h"
#include "Transform.h"
#include "EffectSettings.h"
#include <random>
#include <string>

class Camera;

namespace System
{
	namespace Effect
	{
		/**
		 * @class Effect
		 * @brief SRT(位置・回転)・有効フラグを持つ、各種エフェクトの基底クラス
		 *
		 * GameObjectを継承しなくても、他のオブジェクトと同じ書き方でSRTを使ってワールドに配置できるようにするための基底クラス。
		 * EngineFlareなどはこのクラスを継承し、Update()で動き、Draw()で描画を実装する。
		 * 調整値は、コンストラクタで Settings() に登録して InitSettings() を呼ぶと、
		 * プレビューモードの「EffectManager」ウィンドウで編集でき、CSVに保存・読み込みできる。
		 */
		class Effect
		{
		public:
			//	描画時の合成方法。EffectManagerは、アルファブレンドのエフェクトを先に、加算合成のエフェクトを後に描く
			enum class BlendType
			{
				Additive,
				Alpha,
			};

		private:
			SRT m_srt;
			bool m_enable = true;
			std::mt19937 m_random{ std::random_device{}() };

			EffectSettings m_settings;			//	編集・保存できる調整値の一覧
			std::string m_settingsPath;			//	調整値のCSV
			std::string m_settingsMessage;		//	最後の読み込み・保存の結果(確認ウィンドウに出す)

		protected:
			//	_min以上_max以下のランダムな値を返す。粒の位置や速さのばらつきに使う
			float RandomRange(float _min, float _max);

			//	調整値の登録先
			EffectSettings& Settings() { return m_settings; }

			//	値を全部登録した後に、コンストラクタの最後で呼ぶ。_pathのCSVがあれば読み込む
			void InitSettings(const std::string& _path);

			//	読み込みや編集で値が変わった後に呼ばれる。値の組み合わせの直しや、テクスチャの作り直しをする
			//	戻り値は、直した値の数
			virtual int OnSettingsChanged() { return 0; }

		public:
			virtual ~Effect() = default;

			void SetSRT(SRT _srt);
			SRT GetSRT() const;

			void SetEnable(bool _enable);
			bool GetEnable() const;

			//	毎フレーム呼ばれる。_deltaSecondsは前フレームからの経過秒数
			virtual void Update(float _deltaSeconds) = 0;

			//	描画する。GetBlendType()の合成方法・深度書き込みなしの状態でEffectManagerから呼ばれる
			virtual void Draw(const Camera& _camera) = 0;

			//	描画時の合成方法。既定は加算合成(光・炎向き)。煙や砂埃のように光らない物はAlphaを返す
			virtual BlendType GetBlendType() const { return BlendType::Additive; }

			//	ここから下は、プレビューモードの「EffectManager」ウィンドウ用。必要なエフェクトだけが上書きする

			//	PreviewPlay()で発動できる種類か。有効な間ずっと出続ける種類はfalse
			virtual bool CanPreviewPlay() const { return false; }

			//	今のSRTの位置・向きで、一度発動する
			virtual void PreviewPlay() {}

			//	調整値の保存・読み込みのボタンと、編集欄(ImGui)を描く
			void DebugDrawTuningUI();

			//	調整値をCSVから読み直す / CSVに保存する。戻り値は結果を表す短い文
			std::string LoadSettings();
			std::string SaveSettings();
		};
	}
}
