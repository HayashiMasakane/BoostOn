#pragma once

/**
 * @file PatternFile.h
 * @brief マップ自動生成の元になる「パターン」(オブジェクト配置のひとまとまり)のCSV保存・読み込み
 *
 * --- CSVの形式 ---
 *   0行目: Type,ObjectId,Lane,Row,PosY,RotY,ScaleX,ScaleY,ScaleZ (見出し)
 *
 *   1行目 Start   行(必ず1行): Lane,Row = スタートのマス。前のパターンのゴールにつなぐ側
 *   2行目 Goal    行(必ず1行): Lane,Row = ゴールのマス。次のパターンのスタートがつながる側
 *   3行目 Pattern 行(必ず1行): Lane=レーン数, Row=行数, ScaleX=マスの大きさ(作成時のGridの値)
 *   (読み込みは行の順番によらない。古いCSVの Entrance / Exit の行も、Start / Goal として読む)
 *   Start 行は複数書ける。最初の Start が代表のスタート、2つ目以降は追加のスタート
 *   (前のゴールにつなげられる入り口が複数あるパターン。どれか1つが合えばつなげられる)
 *   上記以外(Wall,Slope,StreetLight...): 1行が1オブジェクト
 *     Lane,Row = 置いたマスの番号(Gridのマス番号と同じ。原点を中心に、負の値もある)
 *                小数を書くと、一番近いマスの中央からその分だけずらして置く(例: Lane=0.25 はマス0の中央から右へ1/4マス)
 *     PosY     = 高さ(ワールド座標)
 *     RotY     = Y軸回転(度)
 *     ScaleX/Y/Z = スケール(ワールド単位)
 *     10列目以降 = 種類ごとの専用設定(省略できる)。順番は GameObject::GetExtraColumnNames() と同じ
 *       CameraPoint      : HitRadius,NextPointName,GroupName,OffsetRight,OffsetUp,OffsetBack,GroupLookat,LookRight,LookUp,LookBack,BlendTime,Priority
 *                          (OffsetRight/Up/Back は、このポイントの向き基準のカメラ位置。LookRight以降は省略できる)
 *       CameraPointGroup : PointTurnSpeed
 *       NextPointName・GroupName には、同じパターン内の ObjectId を書く
 *
 * 座標はマス番号で持つので、生成する側は Grid::GetCellCenter() でワールド座標に変換して置く。
 */

#include <string>
#include <vector>
#include "System/Transform.h"

namespace System
{
	namespace PatternFile
	{
		//	パターンを保存するフォルダ
		constexpr const char* PATTERN_DIRECTORY = "Data/Pattern";

		//	自動生成で使うパターンの一覧(PATTERN_DIRECTORY の中に置く。パターンではない)
		constexpr const char* PATTERN_LIST_FILE_NAME = "PatternList.csv";

		//	マス番号の組(Lane = X方向、Row = Z方向)
		struct CellPoint
		{
			int lane = 0;
			int row = 0;
		};

		//	パターン内の1オブジェクト
		struct Object
		{
			std::string id;				//	ObjectId(パターン内で重複しない名前)
			std::string type;			//	種類名(GameObject::GetTypeName()と同じ。Wall, Slope, StreetLight, Ground)
			CellPoint cell;				//	置いたマス
			float laneShift = 0.0f;		//	マスの中央からのずれ(X方向。マス1個分が1)。CSVの Lane が小数のときの、整数との差
			float rowShift = 0.0f;		//	同じく Z方向(CSVの Row)
			float posY = 0.0f;			//	高さ
			float rotYDegrees = 0.0f;	//	Y軸回転(度)
			Vector3 scale = { 1.0f, 1.0f, 1.0f };
			std::vector<std::string> extraValues;	//	種類ごとの専用設定(CSVの10列目以降)。無ければ空
		};

		//	オブジェクトの回転(ラジアン)。置くときの向き RotY に加えて、種類ごとの決まった向きがある
		//	・Tunnel: 長さの向きが局所Yなので、+Z方向へ伸びるように X軸まわりに90度倒す(RotY はその上でのY軸の向き)
		inline Vector3 GetObjectRotation(const Object& _object)
		{
			const float pitch = (_object.type == "Tunnel") ? 90.0f * DEG_TO_RAD : 0.0f;
			return Vector3(pitch, _object.rotYDegrees * DEG_TO_RAD, 0.0f);
		}

		//	パターン全体
		struct Pattern
		{
			int laneCount = 5;			//	レーン数(X方向のマスの数)
			int rowCount = 10;			//	行数(Z方向のマスの数)
			int cellSize = 60;			//	作成時のマスの大きさ
			CellPoint start;			//	スタートのマス
			CellPoint goal;				//	ゴールのマス
			std::vector<CellPoint> extraStarts;	//	2つ目以降のスタート(スタートを複数持つパターン用)。無ければ空
			std::vector<Object> objects;
			//	全てのスタート(代表のスタート + 2つ目以降)。前のゴールにつなげるとき、どれか1つが合えばよい
			std::vector<CellPoint> AllStarts() const
			{
				std::vector<CellPoint> result;
				result.push_back(start);
				result.insert(result.end(), extraStarts.begin(), extraStarts.end());
				return result;
			}
		};

		//	パターンをCSVへ書き出す(同名ファイルがあれば上書き)。フォルダが無ければ作る
		bool Save(const Pattern& _pattern, const std::string& _path);

		//	CSVからパターンを読み込む。失敗したら false(_outは変更しない)
		bool Load(const std::string& _path, Pattern& _out);

		//	PATTERN_DIRECTORY にある .csv のファイル名(フォルダ名なし)を、名前順で返す。一覧(PATTERN_LIST_FILE_NAME)は含めない
		std::vector<std::string> ListFiles();
	}
}
