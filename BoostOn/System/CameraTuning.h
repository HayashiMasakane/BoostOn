#pragma once
#include<string>
#include"System/CommonTypes.h"

namespace System
{
	namespace Debug
	{
		//	追従カメラの位置・追従の速さをImGuiで調整するための値と、その保存・読み込み
		//	調整値はどのシーンからも読めるようにシングルトンにしている(UI側はシーンの型を知らなくてよい)
		class CameraTuning
		{
		public:
			//	ゲームに反映する値(初期値は調整機能を入れる前の挙動と同じ)
			struct Params
			{
				//	位置(ベジェ曲線で決まる距離・高さに足す)
				float backOffset = 0.0f;		//	後ろ距離に足す量
				float heightOffset = 0.0f;		//	高さに足す量
				float sideOffset = 0.0f;		//	カメラの右方向へずらす量

				//	注視点(プレイヤー位置からのずれ。x=右、y=上、z=前)
				float lookatRight = 0.0f;
				float lookatUp = 0.0f;
				float lookatForward = 0.0f;

				//	注視点のオフセット(カメラから見た向き。x=右、y=上、z=前)。Camera::SetOffset()へ渡す。カメラシェイクとは別に効く
				//	上の注視点(プレイヤーからのずれ)と違い、カメラの向きを基準にする。例: yを+にするとプレイヤーが画面の下へ寄る
				Vector3 offset = Vector3(0.0f, 0.0f, 0.0f);

				float fov = 45.0f;				//	視野角(度)。停止中の値
				float fovSpeedAdd = 15.0f;		//	最高速度のときにfovへ足す角度(度)。0なら速度で変えない
				float fovSmoothSpeed = 3.0f;	//	速度による視野角の追従(小さいほど遅れる)
				float fovKeepSize = 0.0f;		//	視野角に合わせて距離を変えるか(Camera::CalcPositionForFov。0=しない、1=する)。CSVに保存できるようfloatで持つ

				//	被写界深度(DepthOfField)。ON/OFFもCSVに保存できるようfloatで持つ(0=しない、1=する)
				float dofEnabled = 0.0f;			//	使うか
				float dofAutoFocus = 1.0f;			//	車にピントを合わせるか(0なら下のFocusDistance)
				float dofFocusDistance = 60.0f;		//	ピントの距離(カメラからの奥行き。自動ピントがOFFのとき)
				float dofFocusRange = 30.0f;		//	ピントの前後で、ぼけない幅
				float dofTransition = 150.0f;		//	ぼけ始めてから最大になるまでの幅
				float dofMaxBlur = 8.0f;			//	最大のぼけ半径(ピクセル)

				//	距離方式(車の周りだけくっきりさせる)。0=使わない / 1=カメラポイントで移動中・注視点が寄っている間だけ / 2=常に
				float dofAreaMode = 1.0f;
				float dofAreaRight = 0.0f;			//	くっきりする範囲の中心を、車からずらす量(車の向き基準の右)
				float dofAreaUp = 0.0f;				//	同じく上
				float dofAreaForward = 0.0f;		//	同じく前
				float dofAreaRadius = 25.0f;		//	くっきりする半径
				float dofAreaTransition = 80.0f;	//	ぼけ始めてから最大になるまでの距離

				//	追従の速さ
				float distanceSmoothSpeed = 3.0f;	//	距離・高さの追従(小さいほど遅れる)
				float rotFollowNear = 0.10f;		//	向きの追従率(角度差が小さいとき)
				float rotFollowFar = 0.25f;			//	向きの追従率(角度差が大きいとき)
				float rotThreshold = 0.3f;			//	NearとFarを切り替える角度差(ラジアン)
				float groupLookatEnabled = 1.0f;	//	グループ内で注視点をカメラポイント寄り(プレイヤーとの間)にするか(0=しない、1=する)。CSVに保存できるようfloatで持つ。しないときは常にプレイヤーを見る
				float groupLookatOffOnRail = 1.0f;	//	レール(つながったCameraPoint)の一部のポイントの球に入っている間、グループ内の注視点の寄せを止めるか(0=止めない、1=止める)。単体のポイントでは止めない。CSVに保存できるようfloatで持つ
				float groupLookatRatio = 0.5f;		//	グループ内で注視点をカメラポイントへ寄せる割合(0=プレイヤーのまま, 0.5=プレイヤーとポイントの中間, 1=ポイント)
				float groupLookatSpeed = 2.0f;		//	グループ内の注視点の寄せ・戻し、ポイント切り替えの速さ(小さいほどゆっくり)


				//	CSVに保存できるようfloatで持つ

				//	CSVに保存できるようfloatで持つ

				//	ロール
				float rollScale = 0.1f;				//	車体の傾きをカメラに反映する割合
				float rollSmoothSpeed = 6.0f;		//	ロールの追従(小さいほど遅れる)

				//	カウンターウェイト(上方向をワールドの水平へ戻す)の強さ。0=使わない、30=すぐ水平にする
				float counterWeightSpeed = 8.0f;

				//	プレイヤーを画面内に収める(カーブなどでプレイヤーが画面の端へ寄っても、カメラが向きを直して範囲内に収める)
				float keepInFrameEnabled = 1.0f;	//	使うか(0=使わない、1=使う)。CSVに保存できるようfloatで持つ
				float keepInFrameRatio = 0.7f;		//	プレイヤーが動いてよい範囲。画面の中央から端までを1とした割合(1=画面の端まで許す、0=許さない=常に画面の中央)

				//	プレイヤーとカメラの当たり判定(球)。2つの球が重ならないように、カメラを外へ押し出す
				float collisionEnabled = 1.0f;			//	使うか(0=使わない、1=使う)。CSVに保存できるようfloatで持つ
				float playerCollisionRadius = 10.0f;	//	プレイヤー側の球の半径
				float cameraCollisionRadius = 8.0f;		//	カメラ側の球の半径(2つの半径の合計が、カメラがプレイヤーへ近づける限界)

				//	酔い対策(カメラがプレイヤーの真上に来たときの、急な向きの変化への対策)の切り替え
				//	0=なし / 1=案1(向きの変化をゆっくりにする) / 2=案2(チルトの角度を制限する)。CSVに保存できるようfloatで持つ
				float countermeasureMode = 1.0f;

				//	案2:チルト(カメラの上下の向き)の制限。カメラが真上に来ても真下を向かないようにする
				float tiltMaxDown = 60.0f;			//	下向きに傾けてよい最大の角度(度。水平が0、真下が90)
				float tiltMaxUp = 60.0f;			//	上向きに傾けてよい最大の角度(度)

				//	案1:真上・真下を向くとき(カメラがプレイヤーの真上に来たときなど)
				float verticalTurnAngle = 35.0f;	//	視線が鉛直からこの角度(度)以内に入ると、向きの変化をゆっくりにし始める
				float verticalTurnSpeed = 1.5f;		//	鉛直に近いときの向きの追従(小さいほどゆっくり下を向く)

				//	案1:CameraPointの当たり判定の中にいるとき
				float pointTurnSpeed = 1.5f;		//	向きの追従(小さいほどゆっくり。大きくすると通常どおり)
				float pointTurnBlendSpeed = 4.0f;	//	出入りでゆっくり度合いを切り替える速さ
			};

			Params params;

			//	UI専用(ゲームの動きには影響しない)
			float previewSpeedRate = 0.0f;		//	プレビュー中の目印を、この速度割合(0〜1)のカメラ位置で描く
			bool showMarker = true;				//	プレビュー中に追従カメラの目印を描くか
			bool lookThroughFollow = false;		//	プレビュー中の画面を、追従カメラから見た映りにするか
			bool showDofFocus = false;			//	被写界深度のぼける範囲を色で表示するか

		private:
			char m_fileNameBuf[256] = "Data/Camera/CameraTuning.csv";	//	保存・読み込み先
			std::string m_message;										//	直近の保存・読み込みの結果

		private:
			CameraTuning() = default;

		public:
			static CameraTuning& GetInstance();

			//	すべての値を初期値に戻す
			void Reset();

			//	CSV(Name,Value)へ保存する。成功したらtrue
			bool Save(const std::string& _path) const;

			//	CSVから読み込む。ファイルが無い、または一部の項目が無い場合、その値は今のまま
			bool Load(const std::string& _path);

			//	ImGuiの調整欄を描画する(PreviewModeUIのタブ内で呼ぶ)
			void DebugDrawUI();

			//	保存先の既定のパス
			static const char* GetDefaultPath() { return "Data/Camera/CameraTuning.csv"; }
		};
	}
}
