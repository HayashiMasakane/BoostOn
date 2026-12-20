#pragma once

/**
 * @file MapGenerator.h
 * @brief マップ自動生成システム(パターンをつなげてコースを作り続ける仕組み)のクラス
 *
 * --- 仕組み ---
 *   1. Init で、使うパターンCSV(Data/Pattern)を読み込む。どのパターンをどの重みで使うかは、一覧CSV(Data/Pattern/PatternList.csv)で決める
 *   2. Update にプレイヤーの位置を渡すと、プレイヤーがいるパターンの「2つ先」までを生成する
 *      生成方向と直角に、列を何本か並べられる(SetColumnCount。既定3列)。列ごとに独立してパターンを選ぶ
 *   3. 前のパターンのゴールにつなげられる(スタートの横の位置が合う)パターンを探し、見つかったものから重み付きランダムで1つ選んで、ゴールのすぐ先にスタートが来るように置く。見つからなければ作らない
 *   4. パターンを1つ生成するたびに、その列の残っているパターンの数が、設定(GeneratorSettings.csv の RemoveOldestCount)の個数以上になったら、一番古いパターンを消す(0以下なら消さない。Clear で全て消すこともできる)
 *   5. SetNextCheckpointAfter で数を決めると、その数のパターンを生成するたびに、次のパターンの先頭にチェックポイントを置く。
 *      この間は、最後に通ったチェックポイントの1個手前より後ろのパターンは、通るまで消さない(戻ったときに道が残っているように)
 *
 *   6. コースには最初と最後がある。各列の最初はスタートパターン(START_PATTERN_FILE)で、生成の起点(プレイヤーが始まる場所)に重ねて置く。
 *      その後ランダムなパターンを CourseLength 個(GeneratorSettings.csv)並べ、最後にゴールパターン(GOAL_PATTERN_FILE)を置いて生成を終える。
 *      CourseLength が負の値なら、ゴールを置かずに作り続ける。SetCourseEnabled(false) で、この仕組み全体を切れる(編集用のシーン向け)
 *
 * 生成方向は m_direction。パターンCSVは +Z へ進む向きで作ってあるため、今は回転はせず、
 * 方向に沿って平行移動して並べるだけ(+Z 以外の向きでは、パターンの向きは合わない)。
 */

#include <limits>
#include <random>
#include <string>
#include <vector>
#include "System/Transform.h"
#include "System/Grid.h"
#include "System/PatternFile.h"
#include "System/GameObjectManager.h"
#include "System/OffscreenSystem.h"

namespace System
{
	/// <summary>
	/// 生成していく方向(ワールドの軸と向き)
	/// </summary>
	enum class GenerateDirection
	{
		PlusX,
		MinusX,
		PlusY,
		MinusY,
		PlusZ,
		MinusZ,
	};

	class MapGenerator
	{
	public:
		//	GenerateDirection の種類の数(UIのコンボ用)
		static constexpr int DIRECTION_COUNT = 6;

		//	--- マップのサイズ(固定値) ---
		//	パターンのマス目(Grid)の大きさと数。マップ作成シーンも、今後の生成処理も、ここの値を使う
		//	UIなどから変えられないようにしてあるので、変えるときはここを書き換える
		//	(違う値で作ったパターンCSVは、つなぎ位置がずれるため、読み込めない)
		static constexpr int MAP_CELL_SIZE = 100;	//	1マスの大きさ(プレートの幅)
		static constexpr int MAP_LANE_COUNT = 7;	//	レーン数(X方向のマスの数)
		static constexpr int MAP_ROW_COUNT = 7;		//	行数(Z方向のマスの数)

		//	道の真ん中を通る経路で、壁に近いマスを避けさせる強さ(コスト = 1 + この値 / 余裕^2。大きいほど、壁から離れた真ん中を通る)
		static constexpr float CENTER_PATH_WALL_PENALTY = 4.0f;

		//	プレイヤーがいるパターンから、何個先のパターンまで生成しておくか
		static constexpr int GENERATE_AHEAD_COUNT = 2;

		//	1列で残すパターンの数(これを超えたら、生成のたびに一番古いものから消す)
		//	= 後ろ1個 + プレイヤーがいる1個 + 先 GENERATE_AHEAD_COUNT 個。これより小さくすると、プレイヤーの足元のパターンが消える
		static constexpr int DEFAULT_REMOVE_OLDEST_COUNT = 5;	//	設定CSVが無いときの個数(= 後ろ1 + プレイヤーがいる1 + 先 GENERATE_AHEAD_COUNT 個 + 1)
		static constexpr int MIN_REMOVE_OLDEST_COUNT = 1 + 1 + GENERATE_AHEAD_COUNT + 1;	//	指定できる最小の個数(これより小さいと、プレイヤーの足元のパターンが消えるため、この値に直す)
		static constexpr const char* SETTINGS_PATH = "Data/Pattern/GeneratorSettings.csv";	//	生成の設定CSV(Key,Value の2列)
		static constexpr const char* LIST_PATH = "Data/Pattern/PatternList.csv";	//	使うパターンの一覧CSV(FileName,Weight の2列)

		//	コースの最初と最後に置くパターン(Data/Pattern の中のファイル名)。ランダムには選ばないので、一覧CSVには書かない
		static constexpr const char* START_PATTERN_FILE = "PatternStart.csv";
		static constexpr const char* GOAL_PATTERN_FILE = "PatternGoal.csv";
		static constexpr int DEFAULT_COURSE_LENGTH = 10;	//	スタートとゴールの間に並べるパターンの数(設定CSVの CourseLength で変える。負ならゴール無し)

		//	中間ポイントに触れたかを調べるときの、プレイヤーの球の半径(壁との当たり判定と同じ大きさ)
		static constexpr float MIDPOINT_PLAYER_RADIUS = 5.0f;

		//	外周の壁(プレイヤーが外へ出ないようにする壁)。一番外側の列の、外側の縁に、パターンの長さいっぱいに置く
		static constexpr float OUTER_WALL_THICKNESS = MAP_CELL_SIZE * 0.5f;	//	壁の厚み
		static constexpr float OUTER_WALL_HEIGHT = 30.0f;	//	壁の高さ(パターンの壁と同じ)

		//	--- 自動で置くチェックポイント(SetNextCheckpointAfter) ---
		//	列ごとに、パターンのスタートのマスの位置へ、列の幅いっぱいの箱を置く
		static constexpr float CHECKPOINT_DEPTH = static_cast<float>(MAP_CELL_SIZE);	//	生成方向の厚み(速く走っても通り抜けないように1マス分)
		static constexpr float CHECKPOINT_HEIGHT = 200.0f;	//	高さ(跳んでいても触れるように高くする)

		//	--- 動的な確率(どのパターンを出したかの記録を使って、選ばれやすさを変える) ---
		//	実効の重み = 元の重み x (出ていない期間の補正) x (出た回数の補正)
		//	・出ていない期間の補正 = 1 + DYNAMIC_ABSENCE_BOOST x min(そのパターンが最後に出てからの生成数, DYNAMIC_ABSENCE_CAP)
		//	・出た回数の補正 = (全パターンの平均の出現回数 + 1) / (そのパターンの出現回数 + 1)
		static constexpr float DYNAMIC_ABSENCE_BOOST = 0.2f;
		static constexpr int DYNAMIC_ABSENCE_CAP = 10;

		//	生成の記録1件(どの列で、何番目に、どのパターンを、どの確率で選んだか)
		struct GenerationRecord
		{
			int column = 0;				//	生成した列
			int number = 0;				//	その列の何番目か(0から)
			int entry = 0;				//	選んだパターンの番号(GetEntryName で名前が分かる)
			float probability = 0.0f;	//	選んだときの、そのパターンの確率(0〜1)。連続回避・動的な確率の補正後
			int absence = 0;			//	選ぶ直前の、そのパターンが出ていなかった生成数(一度も出ていなければ、それまでの生成数 + 1)
		};

		//	パターンごとの出現の集計
		struct PatternStats
		{
			int count = 0;				//	出た回数
			int lastGeneration = -1;	//	最後に出たときの、全体の生成の通し番号(出ていなければ -1)
		};

		//	列の数の既定値と範囲(列ごとに、独立してパターンを選ぶ。列の数は SetColumnCount で変えられる)
		static constexpr int DEFAULT_COLUMN_COUNT = 3;
		static constexpr int MIN_COLUMN_COUNT = 1;
		static constexpr int MAX_COLUMN_COUNT = 7;

	private:
		//	使うパターン1種類(ファイルから読み込んだ内容と、選ばれやすさ)
		struct PatternEntry
		{
			std::string fileName;
			float weight = 1.0f;
			PatternFile::Pattern pattern;
			std::vector<bool> blocked;	//	壁が占めるマス(道路ではないマス)。番号は GetCellIndex。ComputeBlockedCells で Init のときに作る
			//	道の真ん中を通る経路(パターン内の座標のXZ。折れ線)。スタートごとに1本(AllStarts() と同じ順)。ComputeCenterPath で Init のときに作る
			std::vector<std::vector<Vector3>> centerPaths;
			//	地面に描く中央線用の経路。centerPaths と同じ並びだが、縦横のみで直角に曲がる(丸めない)。Init のときに作る
			std::vector<std::vector<Vector3>> drawPaths;
		};

		//	前のゴールにつなげられるパターンの候補(どのパターンの、何番目のスタートでつなげるか)
		struct Candidate
		{
			int entry = 0;			//	m_entries の番号
			int startIndex = 0;		//	AllStarts() の何番目のスタートでつなげるか
		};

		//	生成済みのパターン1個
		struct PlacedPattern
		{
			Vector3 startPos;					//	スタートのマスの中心(ワールド座標)
			Vector3 goalPos;						//	ゴールのマスの中心(ワールド座標)
			Vector3 offset;						//	パターン内の座標を、ワールド座標にするための平行移動
			int entry = -1;						//	使ったパターンの番号(m_entries の番号)
			int startIndex = 0;					//	前のゴールにつないだスタートの番号(AllStarts() の何番目か。経路の選択に使う)
			std::vector<std::string> objectIds;		//	このパターンで作ったオブジェクトの名前
			std::vector<std::string> midPointIds;	//	このパターンの中にある中間ポイントの名前(オブジェクトの名前の一覧の一部)
		};

		//	1列分の生成状態(列ごとに、独立してパターンを選んで並べていく)
		struct Column
		{
			std::vector<PlacedPattern> placed;		//	生成済みのパターン(生成した順)
			Vector3 nextStartPos;				//	次のパターンのスタートを置く位置(ワールド座標)
			Vector3 center;				//	列の中心の位置(ワールド座標)。パターンの中心を、この列の中心に合わせて置く
			int blockedCount = -1;			//	「つなげられるパターンが無い」と知らせたときの、生成済みの数(同じ状態で毎フレーム知らせないため)
			int generatedCount = 0;					//	この列で生成したパターンの数(オブジェクト名の連番用)
			int removedCount = 0;					//	この列で、先頭から何個のパターンを消したか(placed の先頭から数える)
			bool hasStartBlock = true;				//	列の中心に、プレイヤーが始まるスタート地点のブロックがあるか(PlaceAllEntries で並べた列には無い)
			int lastEntry = -1;						//	この列で最後に生成したパターンの番号(同じパターンを続けて出さないため。無ければ -1)
			int nextCheckpointNumber = -1;			//	この番号のパターン(その列の何番目か)の先頭に、次のチェックポイントを置く(-1 なら置かない)
		};

	private:
		GenerateDirection m_direction = GenerateDirection::PlusZ;	//	生成していく方向。プレイヤーは Yaw=0 で +Z へ進むため、既定は +Z
		Vector3 m_origin = Vector3(0.0f, 0.0f, 0.0f);	//	生成の起点(最初のマス目の中心)。最初のパターンは、この起点のマス目のすぐ先に置く

		System::GameObject::GameObjectManager* m_pManager = nullptr;	//	オブジェクトの生成先(実体はシーンが持つ)
		const System::OffscreenSystem* m_pMonitorSource = nullptr;	//	生成したモニターに映す絵(持ち主はシーン)
		Grid m_cellGrid{ MAP_CELL_SIZE, MAP_LANE_COUNT, MAP_ROW_COUNT };	//	パターンのマス番号を、パターン内の座標に直すためのマス目

		std::vector<PatternEntry> m_entries;		//	読み込めたパターン
		int m_columnCount = DEFAULT_COLUMN_COUNT;	//	列の数(生成方向と直角に並べる数)
		std::vector<Column> m_columns;				//	列ごとの生成状態(列の数だけ)
		std::mt19937 m_random{ std::random_device{}() };

		//	--- 生成の記録 ---
		std::vector<GenerationRecord> m_history;	//	生成した順の記録(全列まとめて)
		std::vector<PatternStats> m_stats;			//	パターンごとの集計(m_entries と同じ順)
		bool m_isAvoidRepeat = true;				//	同じ列で、同じパターンを続けて出さない
		bool m_isDynamicWeight = true;				//	記録を使って、確率を動的に変える
		int m_removeOldestCount = DEFAULT_REMOVE_OLDEST_COUNT;	//	1列の残りのパターンがこの個数以上になったら、一番古いものを消す。0以下なら消さない
		bool m_isRemoveOldestEnabled = true;	//	個数による古いパターンの削除を有効にするか。false なら、個数(m_removeOldestCount)は無視する(個数の値は残る)
		int m_generateAheadCount = GENERATE_AHEAD_COUNT;	//	先読みして生成するパターンの数(SetGenerateAheadCount)。0なら自動生成しない
		bool m_isOuterWallEnabled = true;	//	外周の壁を置くか(設定CSVの OuterWall で変える)
		//	カメラの高さ(地面から)。カメラポイントごとに乱数で決め、ポイントの座標と上方向のオフセットに半分ずつ分ける
		//	(レールもこの高さを通る)。設定CSVの CameraHeight～ / CameraLowRate で変える。CameraHeightMax が0以下なら変えない
		float m_cameraHeightMin = 40.0f;		//	通常の高さの下限
		float m_cameraHeightMax = 110.0f;		//	通常の高さの上限
		float m_cameraLowHeightMin = 10.0f;		//	地面に近いポイントの高さの下限
		float m_cameraLowHeightMax = 20.0f;		//	地面に近いポイントの高さの上限
		float m_cameraLowRate = 0.35f;			//	地面に近いポイントになる割合(0～1)

		//	--- コースの最初と最後 ---
		int m_startEntry = -1;						//	スタートパターンの m_entries の番号(読み込めなければ -1)
		int m_goalEntry = -1;						//	ゴールパターンの m_entries の番号(読み込めなければ -1)
		int m_courseLength = DEFAULT_COURSE_LENGTH;	//	間に並べるパターンの数(負ならゴール無し)
		bool m_isCourseEnabled = true;				//	スタート・ゴールのパターンを置くか(Init では変わらない)

		//	--- チェックポイント ---
		int m_checkpointInterval = 0;		//	何個生成するごとにチェックポイントを置くか(0 なら置かず、パターンも保たない)
		float m_passedCheckpointForward = std::numeric_limits<float>::lowest();	//	通ったチェックポイントのうち、一番先の位置(生成方向)。まだ通っていなければ最小値
		bool m_isCheckpointAdvanced = false;	//	上の位置が先へ進んだので、次の Update で古いパターンを消す

	private:
		//	パターンCSVを1つ読み込んで m_entries に追加する。追加した番号を返す(読み込めない・マス目が違うときは -1)
		int LoadEntry(const std::string& _fileName, float _weight);

		//	スタート・ゴールのパターンか(ランダムな候補と、出現回数の平均から外す)
		bool IsSpecialEntry(int _entry) const { return _entry == m_startEntry || _entry == m_goalEntry; }

		//	列 _column に、パターン _entry をつなげられるスタートの番号(AllStarts() の何番目か)。つなげられなければ -1
		int FindConnectableStart(const Column& _column, int _entry) const;

		//	列の _index 番目のパターンを消してよいか。チェックポイントを使っていないときは常に true
		//	使っているときは、1つ後ろのパターンも、通ったチェックポイントより手前で終わっている場合だけ true(チェックポイントの手前1個は残る)
		bool CanRemovePattern(const Column& _column, int _index) const;

		//	パターン _placed の先頭(スタートのマスの位置)に、列の幅いっぱいのチェックポイントを置く。名前は _placed に追加する(パターンと一緒に消える)
		void SpawnCheckpoint(int _column, int _number, PlacedPattern& _placed);

		//	マス番号(レーン, 行)を、blocked の添字にする(範囲外は -1)。マス番号は原点を中心にした負の値を含む番号(例: 5マスなら -2〜2)
		int GetCellIndex(int _lane, int _row) const;

		//	パターンの中で、壁が占めるマスを調べる(マスの中心が、どれかの壁の範囲に入っていれば、そのマスは壁 = 道路ではない)
		std::vector<bool> ComputeBlockedCells(const PatternFile::Pattern& _pattern) const;

		//	パターン _entry のオブジェクトを、_offset だけ平行移動した位置に全て生成する(生成した名前は _placed に追加する)
		void SpawnPatternObjects(int _column, int _number, const PatternEntry& _entry, const Vector3& _offset, PlacedPattern& _placed);

		//	スタートのマス _start からゴールのマス _goal まで、道(壁ではないマス)の真ん中を通る経路を、パターン内の座標(XZ)の折れ線で返す
		//	壁から離れているマスほど通りやすい重みで最短経路を探し(斜めは、角を切らないときだけ)、角をなめらかに丸める
		//	つなげない(スタートかゴールが壁・たどり着けない)ときは、2点を結ぶ直線を返す
		std::vector<Vector3> ComputeCenterPath(const std::vector<bool>& _blocked, const PatternFile::CellPoint& _start, const PatternFile::CellPoint& _goal, bool _rightAngle = false) const;

		//	パターン内の座標(原点 = マス目の中心)
		Vector3 GetLocalCenter(const PatternFile::CellPoint& _cell) const;

		//	列を並べる向きの単位ベクトル(生成方向と直角。+Z・-Z・±Y のときは +X、±X のときは +Z)
		Vector3 GetColumnAxis() const;

		//	_candidates の中から、重みに従って1つ選ぶ(戻り値は _candidates の番号。候補が無ければ -1)
		//	_column の直前と同じパターンは、他に候補があれば外す。重みは、記録を使って動的に補正する
		//	_outProbability に、選んだものの確率(0〜1)、_outAbsence に、選んだものの出ていなかった生成数を返す
		int ChooseEntry(const std::vector<Candidate>& _candidates, int _column, float& _outProbability, int& _outAbsence);

		//	パターン _entry が最後に出てから、何回生成したか(一度も出ていなければ、これまでの生成数 + 1)
		int GetAbsence(int _entry) const;

		//	パターン _entry の、今の実効の重み(動的な確率がOFFなら元の重み)
		float GetEffectiveWeight(int _entry) const;

		//	生成の記録を追加し、集計を更新する
		void RecordGeneration(int _column, int _number, int _entry, float _probability, int _absence);

		//	列 _column の次のパターンとして、前のパターンのゴールにつなげられるものの一覧
		//	つなげられる = その列の中心にパターンを置いたとき、どれかのスタートの横の位置が、前のゴールの横の位置と合う
		//	(最初のパターンは前のゴールが無いので、スタートが列の真ん中にあるものを候補にする。1つも無ければ全て)
		std::vector<Candidate> FindConnectableEntries(const Column& _column) const;

		//	列 _column の次のパターンを1つ生成する
		void GenerateNext(int _column);

		//	列 _column で、プレイヤーがいるパターンの番号(最初のパターンより手前なら -1、生成済みの最後を越えていれば最後の番号)
		int FindCurrentIndex(int _column, const Vector3& _playerPos) const;

		//	列 _column の残りのパターンの数が、m_removeOldestCount 以上なら、その個数より少なくなるまで、一番古いパターンから順に消す。1つでも消したら true
		bool RemoveOldestPatterns(int _column);

		//	生成の設定CSV(SETTINGS_PATH)を読み込む。無ければ既定値のまま
		void LoadSettings();

		//	一番外側の列(最初の列は外側の縁、最後の列は反対側の縁)に、外周の壁を置く。置いた壁の名前は _placed に追加する(パターンと一緒に消える)
		void SpawnOuterWalls(int _column, int _number, const Vector3& _offset, PlacedPattern& _placed);

		//	生成したパターンのオブジェクトを全て消す(名前の一覧も空にする。列の記録には残す)
		void RemovePlacedObjects(PlacedPattern& _placed);

		//	プレイヤーが、生成した中間ポイントに触れたかを調べ、触れていたら、そのパターンより前のパターンを全ての列で消す。消したら true
		bool CheckMidPoints(const Vector3& _playerPos);

		//	生成方向の位置 _forwardPos より前にあるパターン(ゴールの先端が _forwardPos に届かないもの)を、全ての列で消す。消したら true
		bool RemovePatternsBefore(float _forwardPos);

		//	列の数に合わせて m_columns を作り直し、各列の最初のパターンのスタートを置く位置を求める
		//	(原点のマス目の、生成方向側の次のマス。列は原点を中心に、パターンの幅ずつ横へずらす)
		void ResetColumns();

	public:
		//	パターンCSVを読み込み、生成先を設定する。以前の生成結果は消す
		void Init(System::GameObject::GameObjectManager* _pManager);

		//	参照を外す(オブジェクトの実体はGameObjectManagerが破棄する)
		void Uninit();

		//	スタート・ゴールのパターンを置くかを設定する(false なら、ランダムなパターンを作り続ける)。最初の Update より前に呼ぶ
		void SetCourseEnabled(bool _isEnabled) { m_isCourseEnabled = _isEnabled; }

		//	プレイヤーの位置に合わせて、必要な分のパターンを生成する(毎フレーム呼んでよい)。新しく生成するか、古いパターンを消したら true(呼び出し側は、壁などのオブジェクトの一覧を取り直す)
		bool Update(const Vector3& _playerPos);

		//	ワールド座標(XZ)が「道路」か。今ある(消していない)パターンの範囲の中で、壁が占めていないマスなら true
		//	プレイヤーが始まる原点のブロック(各列の中心の、パターン1枚分)も道路にする。それ以外(まだ生成していない・消した)は false(草)
		//	地面に道路を投影するときに使う
		bool IsRoadAt(const Vector3& _worldPos) const;

		//	プレイヤーがいるパターンの、スタートのマスの中心(ワールド座標)を返す。列は、中心がプレイヤーに一番近いものを使う
		//	最初のパターンより手前・そのパターンが消えている場合は false(_outStart は変えない)
		bool TryGetCurrentStart(const Vector3& _playerPos, Vector3& _outStart) const;

		//	道の真ん中を通る線(ワールド座標のXZの折れ線)。列ごとに1本で、今ある(消していない)パターンのスタートからゴールまでの経路を、順につないだもの
		//	最初のパターンが残っている列は、スタート地点のブロックの中心から始まる
		std::vector<std::vector<Vector3>> GetCenterPaths() const;
		//	地面に描く中央線用。今あるパターンの、すべてのスタートからゴールまでの経路と、ゴールから次の実際につないだスタートへのつなぎ。縦横のみで直角に曲がる
		//	自動運転(HumanDriver)には使わない(あちらは GetCenterPaths)
		std::vector<std::vector<Vector3>> GetAllCenterPaths() const;
		//	--- チェックポイント ---
		//	次のチェックポイントは、ここから _patternCount 個のパターンを生成した後(その次のパターンの先頭)に置く。以後も同じ数ごとに置く
		//	いつでも呼び直せる(置き済みのものはそのままで、呼んだ時点から数え直す)。0以下なら、これ以上置かず、パターンを保つこともしない
		//	覚えておく(消さない)パターンは、数が大きいほど増える
		void SetNextCheckpointAfter(int _patternCount);
		//	今の、チェックポイントを置く間隔(パターンの数)。0なら置かない
		int GetCheckpointInterval() const { return m_checkpointInterval; }
		//	プレイヤーがチェックポイントを通ったことを知らせる(同じものを何度知らせてもよい)。それより手前の古いパターンは、次の Update で消せるようになる
		void PassCheckpoint(const Vector3& _checkpointPos);

		//	生成の起点を設定する(次に生成するパターンから反映。生成済みがある場合は Clear 後に有効)
		void SetOrigin(const Vector3& _origin) { m_origin = _origin; }

		//	生成するモニターに映す絵を指定する(これから生成する分に反映。nullptrなら真っ黒)
		void SetMonitorSource(const System::OffscreenSystem* _pSource) { m_pMonitorSource = _pSource; }

		//	生成したオブジェクトを全て消し、最初の状態に戻す
		void Clear();

		//	読み込んだ全てのパターンを、1つずつ、_center を中心にした格子状(1行 _perRow 個、間隔 _pitch)に並べて置く(確認用)
		//	つなげず、ランダムにも選ばない。外周の壁とスタート地点のブロックは作らない。以前の生成結果は消す。Init の後に呼ぶ
		void PlaceAllEntries(const Vector3& _center, int _perRow, float _pitch);

		//	並べて置いた(または生成した)列の情報(確認用の表示に使う)。列の番号は 0 〜 GetPlacedColumnCount() - 1
		int GetPlacedColumnCount() const { return static_cast<int>(m_columns.size()); }
		//	その列の中心の位置(ワールド座標)。_column は範囲内の番号を渡すこと
		Vector3 GetPlacedColumnCenter(int _column) const { return m_columns[_column].center; }
		//	その列の最初のパターンのファイル名(無ければ空)
		std::string GetPlacedEntryName(int _column) const
		{
			if (_column < 0 || _column >= static_cast<int>(m_columns.size()) || m_columns[_column].placed.empty())
			{
				return std::string();
			}
			const int entry = m_columns[_column].placed.front().entry;
			return (entry >= 0 && entry < static_cast<int>(m_entries.size())) ? m_entries[entry].fileName : std::string();
		}

		//	生成済みのパターンの数(全列の合計)
		int GetPlacedCount() const;

		//	消したパターンの数(全列の合計)
		int GetRemovedCount() const;

		//	生成のたびに一番古いパターンを消すかどうか(既定は有効で DEFAULT_REMOVE_OLDEST_COUNT 個。中間ポイントでも消すが、これは残す数の上限として使える)
		//	古いパターンを消す個数を設定する。_isEnabled が false なら、個数による削除を無効にする(個数の値は覚えておく)
		//	_count が0以下でも消さない。1以上で MIN_REMOVE_OLDEST_COUNT 未満なら、その値に直す
		void SetRemoveOldestCount(int _count, bool _isEnabled = true);
		void SetRemoveOldestEnabled(bool _isEnabled) { m_isRemoveOldestEnabled = _isEnabled; }	//	個数はそのままで、有効/無効だけを切り替える
		bool IsRemoveOldestEnabled() const { return m_isRemoveOldestEnabled && m_removeOldestCount > 0; }	//	実際に削除が働く状態か(有効で、個数が1以上)
		//	設定されている、古いパターンを消す個数
		int GetRemoveOldestCount() const { return m_removeOldestCount; }
		//	外周の壁を置くかどうかを設定する(次に生成するパターンから反映。Init で設定CSVの値に戻る)
		void SetOuterWallEnabled(bool _enable) { m_isOuterWallEnabled = _enable; }
		//	外周の壁を置く設定か
		bool IsOuterWallEnabled() const { return m_isOuterWallEnabled; }

		//	--- 生成の記録の取得・設定 ---
		//	生成の記録を取得する(生成した順。全列まとめて)
		const std::vector<GenerationRecord>& GetHistory() const { return m_history; }
		//	読み込めたパターンの種類の数
		int GetEntryCount() const { return static_cast<int>(m_entries.size()); }
		//	パターン _entry のファイル名。_entry は 0 〜 GetEntryCount() - 1 を渡すこと
		const std::string& GetEntryName(int _entry) const { return m_entries[_entry].fileName; }
		int GetEntryGenerateCount(int _entry) const { return m_stats[_entry].count; }	//	そのパターンが出た回数
		float GetEntryCurrentWeight(int _entry) const { return GetEffectiveWeight(_entry); }	//	今の実効の重み
		//	同じ列で、同じパターンを続けて出さないようにするかを設定する
		void SetAvoidRepeat(bool _enable) { m_isAvoidRepeat = _enable; }
		//	同じパターンを続けて出さない設定か
		bool IsAvoidRepeat() const { return m_isAvoidRepeat; }
		//	生成の記録を使って確率を動的に変えるかを設定する(false なら一覧CSVの重みをそのまま使う)
		void SetDynamicWeight(bool _enable) { m_isDynamicWeight = _enable; }
		//	確率を動的に変える設定か
		bool IsDynamicWeight() const { return m_isDynamicWeight; }

		//	列の数を設定・取得する(範囲外は収める)。変えると、生成済みのものは消して最初からやり直す
		void SetColumnCount(int _count);
		//	現在の列の数
		int GetColumnCount() const { return m_columnCount; }

		//	プレイヤーがいるパターンから、何個先のパターンまで自動生成するか(既定は GENERATE_AHEAD_COUNT = 2)。0なら、Update() は何も生成しない。負の値は0にする
		void SetGenerateAheadCount(int _count) { m_generateAheadCount = _count > 0 ? _count : 0; }
		int GetGenerateAheadCount() const { return m_generateAheadCount; }

		//	生成方向を設定・取得する
		void SetDirection(GenerateDirection _direction) { m_direction = _direction; }
		//	現在の生成方向
		GenerateDirection GetDirection() const { return m_direction; }

		//	生成方向の単位ベクトル(例: PlusZ → (0, 0, 1))
		Vector3 GetDirectionVector() const { return GetDirectionVector(m_direction); }

		//	方向 _direction の単位ベクトル
		static Vector3 GetDirectionVector(GenerateDirection _direction);

		//	方向の表示名("+X" など)
		static const char* GetDirectionName(GenerateDirection _direction);
	};
}
