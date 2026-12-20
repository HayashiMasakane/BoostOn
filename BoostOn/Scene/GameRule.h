#pragma once
#include <string>

namespace Scenes
{
	/// <summary>
	/// ゲームルールの設定値(遊んでいる間は変えない)
	/// CSV(Key,Value の2列。0行目は見出し)から読み込む。ファイルや項目が無いときは、ここの初期値になる
	/// 条件を満たしたかの判定は GameReferee が行う
	///
	/// ルールを増やすときは、①ここに変数を足す ②Load で読む ③GameReferee::Update に条件を足す
	/// </summary>
	struct GameRule
	{
		static constexpr const char* DEFAULT_PATH = "Data/Rule/GameRule.csv";

		int maxCrashCount = 1;				//	この回数死亡したら終了(0以下なら、死亡では終了しない)。CSVの項目名: MaxCrashCount
		float timeLimit = 0.0f;				//	制限時間(秒。0以下なら、制限なし)。CSVの項目名: TimeLimit
		bool isEndOnGoal = true;			//	ゴールに触れたら終了するか(CSVでは 1 か 0)。CSVの項目名: EndOnGoal
		float crashResultDelay = 1.5f;		//	最後の死亡から、リザルトに移動するまでの時間(秒)。CSVの項目名: CrashResultDelay
		float goalResultDelay = 3.0f;		//	ゴールに触れてから、リザルトに移動するまでの時間(秒)。CSVの項目名: GoalResultDelay
		float deathHitSpeed = 200.0f;		//	この速さ以上で壁に当たると死亡する(車が進む速さ。0なら触れただけで死亡)。CSVの項目名: DeathHitSpeed
		float driftEndStopDuration = 0.15f;	//	ドリフトを解除した直後に、車の移動を止める時間(秒。0なら止めない)。CSVの項目名: DriftEndStopDuration
		bool isWallDeathFrontOnly = true;	//	true: 壁に当たって死亡するのは、車の正面で当たったときだけ(横・斜めなら生き残る)。false: 当たり方に関係なく死亡する(CSVでは 1 か 0)。CSVの項目名: WallDeathFrontOnly
		bool isFrontBlockedDeath = true;	//	前が壁に塞がれて進めない状態が続いたら、正面に当たったのと同じ扱いで死亡するか(CSVでは 1 か 0)。CSVの項目名: FrontBlockedDeath
		float frontBlockedDistance = 10.0f;	//	前の壁の確認用センサーを、車の中心から前へ置く距離。CSVの項目名: FrontBlockedDistance
		float frontBlockedRadius = 1.0f;	//	センサーの球の半径。CSVの項目名: FrontBlockedRadius
		float frontBlockedTime = 0.3f;		//	塞がれた状態がこの時間(秒)続いたら死亡する。CSVの項目名: FrontBlockedTime
		float frontBlockedMaxSpeed = 50.0f;	//	前へ進む速さがこれ未満のときだけ「進めない」とみなす。CSVの項目名: FrontBlockedMaxSpeed
		float wallHeadOnAngle = 30.0f;		//	車の正面と壁の垂直な向きのなす角が、この角度(度)以内なら「正面で当たった」。大きいほど、斜めでも死亡しやすい。CSVの項目名: WallHeadOnAngle

		//	初期値に戻してから、CSVの値を読み込む。ファイルが開けなければ false(初期値のまま)
		bool Load(const std::string& _path);

		//	今の値をCSVに書き出す
		bool Save(const std::string& _path) const;
	};
}
