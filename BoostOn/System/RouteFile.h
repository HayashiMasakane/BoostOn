#pragma once

/**
 * @file RouteFile.h
 * @brief ルートエディタで作る「ルート」(車が通る道の線)のCSV保存・読み込み
 *
 * ルート = 順番に並んだ通過点(Point)の列。点と点を結ぶ線が「道」になる。
 *   Point は、位置(X,Z)・その点でのスピード・車の向き を持つ。
 *   向き: UseYaw が false なら「次の点へ向かう方向」を自動で使う(最後の点は直前の区間と同じ)。
 *         UseYaw が true なら YawDeg(Y軸回転・度。0度が +Z 方向)を使う。
 *   先頭の点の向きが、車のスタート時の向きになる。
 *
 * --- CSVの形式 ---
 *   0行目: Type,Index,PosX,PosZ,Speed,YawDeg,UseYaw,Drift (見出し。Drift列は古いCSVに無くてもよい)
 *   Loop 行(任意): PosX が 1 ならルートは周回(最後の点から最初の点へ戻る)
 *   Point 行: 1行が1通過点(上から順番どおり)
 */

#include <string>
#include <vector>

namespace System
{
	namespace RouteFile
	{
		//	ルートを保存するフォルダ
		constexpr const char* ROUTE_DIRECTORY = "Data/Route";

		//	スピードの範囲(ワールド単位/秒)
		constexpr float MIN_SPEED = 0.0f;
		constexpr float MAX_SPEED = 400.0f;
		constexpr float DEFAULT_SPEED = 100.0f;

		//	通過点
		struct Point
		{
			float x = 0.0f;
			float z = 0.0f;
			float speed = DEFAULT_SPEED;
			bool useYaw = false;		//	true: yawDegrees を使う / false: 次の点への方向を使う
			float yawDegrees = 0.0f;	//	Y軸回転(度)。0度が +Z 方向
			bool drift = false;			//	true: この点のカーブをドリフトで曲がる(プレイヤーが走るとき、手前からドリフトに入る)
		};

		struct Route
		{
			bool isLoop = false;
			std::vector<Point> points;
		};

		//	_index 番目の点での車の向き(Y軸回転・度)。範囲外や点が1つだけで向きを決められないときは 0
		float ResolveYawDegrees(const Route& _route, int _index);

		//	CSVへ書き出す(同名ファイルは上書き。フォルダが無ければ作る)
		bool Save(const Route& _route, const std::string& _path);

		//	CSVから読み込む。失敗したら false(_outは変更しない)
		bool Load(const std::string& _path, Route& _out);

		//	ROUTE_DIRECTORY にある .csv のファイル名(フォルダ名なし)を名前順で返す
		std::vector<std::string> ListFiles();
	}
}
