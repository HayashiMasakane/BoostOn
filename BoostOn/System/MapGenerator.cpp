#include "System/MapGenerator.h"
#include <algorithm>
#include <cmath>
#include <iostream>
#include <set>
#include <DirectXMath.h>
#include "System/GameObject.h"
#include "GameObject/Wall.h"
#include "GameObject/OneWayWall.h"
#include "GameObject/Slope.h"
#include "GameObject/StreetLight.h"
#include "GameObject/MonitorObject.h"
#include "GameObject/Tunnel.h"
#include "GameObject/SpeedArea.h"
#include "GameObject/MidPoint.h"
#include "GameObject/CameraPoint.h"
#include "GameObject/CameraPointGroup.h"
#include "GameObject/Gool.h"
#include "GameObject/Checkpoint.h"
#include "System/Collision.h"
#include "System/LoadFile.h"
#include "System/StringConverter.h"

namespace System
{
	namespace
	{
		//	生成に使うパターンと、その重み(大きいほど選ばれやすい。確率 = 重み / 重みの合計)
		struct PatternWeight
		{
			std::string fileName;	//	Data/Pattern の中のファイル名
			float weight = 1.0f;
		};

		//	前後の空白・タブ・改行を取り除く
		std::string Trim(const std::string& _text)
		{
			const char* const SPACES = " \t\r\n";
			const size_t first = _text.find_first_not_of(SPACES);
			if (first == std::string::npos)
			{
				return std::string();
			}
			return _text.substr(first, _text.find_last_not_of(SPACES) - first + 1);
		}

		/// <summary>
		/// 使うパターンの一覧CSV(FileName,Weight の2列)を読み込む
		/// ・見出しの行(FileName)と空の行は飛ばす。拡張子 .csv は省略できる
		/// ・Weight を省略したときと、数ではないときは 1。0以下のパターンは使わない(一時的に外すときに使う)
		/// ・同じファイル名を2回書いた場合は、最初の行だけを使う
		/// </summary>
		std::vector<PatternWeight> LoadPatternList(const std::string& _path)
		{
			std::vector<PatternWeight> list;

			FileLoad::CSVReader csv;
			if (!csv.Load(_path))
			{
				std::cout << "MapGenerator: パターンの一覧CSVが無いため、パターンを使えません: " << _path << std::endl;
				return list;
			}

			for (int rowNum = 0; rowNum < csv.RowCount(); rowNum++)
			{
				const std::vector<std::string>& row = csv.GetRow(rowNum);

				PatternWeight item;
				item.fileName = row.empty() ? std::string() : Trim(row[0]);
				if (item.fileName.empty() || item.fileName == "FileName")
				{
					continue;
				}
				if (!item.fileName.ends_with(".csv"))
				{
					item.fileName += ".csv";
				}

				const std::string weightText = (row.size() >= 2) ? Trim(row[1]) : std::string();
				if (!weightText.empty())
				{
					try
					{
						item.weight = Convert::String::ToFloat(weightText);
					}
					catch (...)
					{
						std::cout << "MapGenerator: Weight の値が数ではないため、1にします: " << item.fileName << "," << weightText << std::endl;
					}
				}
				if (!std::isfinite(item.weight) || item.weight <= 0.0f)
				{
					std::cout << "MapGenerator: Weight が0以下のため使いません: " << item.fileName << std::endl;
					continue;
				}

				const bool isDuplicate = std::any_of(list.begin(), list.end(),
					[&item](const PatternWeight& _other) { return _other.fileName == item.fileName; });
				if (isDuplicate)
				{
					std::cout << "MapGenerator: 一覧に同じパターンがあるため、後の行は無視します: " << item.fileName << std::endl;
					continue;
				}

				list.push_back(item);
			}

			return list;
		}

		//	2つのベクトルの内積(向きの単位ベクトルと掛けて、その向きに沿った位置を求めるのに使う)
		float Dot(const Vector3& _a, const Vector3& _b)
		{
			return _a.x * _b.x + _a.y * _b.y + _a.z * _b.z;
		}
	}

	/// <summary>
	/// 方向の単位ベクトルを返す
	/// </summary>
	Vector3 MapGenerator::GetDirectionVector(GenerateDirection _direction)
	{
		switch (_direction)
		{
		case GenerateDirection::PlusX:  return Vector3(1.0f, 0.0f, 0.0f);
		case GenerateDirection::MinusX: return Vector3(-1.0f, 0.0f, 0.0f);
		case GenerateDirection::PlusY:  return Vector3(0.0f, 1.0f, 0.0f);
		case GenerateDirection::MinusY: return Vector3(0.0f, -1.0f, 0.0f);
		case GenerateDirection::PlusZ:  return Vector3(0.0f, 0.0f, 1.0f);
		case GenerateDirection::MinusZ: return Vector3(0.0f, 0.0f, -1.0f);
		}
		return Vector3(0.0f, 0.0f, 1.0f);
	}

	/// <summary>
	/// 方向の表示名を返す
	/// デフォルト値は、+Z
	/// </summary>
	const char* MapGenerator::GetDirectionName(GenerateDirection _direction)
	{
		switch (_direction)
		{
		case GenerateDirection::PlusX:  return "+X";
		case GenerateDirection::MinusX: return "-X";
		case GenerateDirection::PlusY:  return "+Y";
		case GenerateDirection::MinusY: return "-Y";
		case GenerateDirection::PlusZ:  return "+Z";
		case GenerateDirection::MinusZ: return "-Z";
		}
		return "+Z";
	}

	/// <summary>
	/// パターンCSVを読み込み、生成先を設定する
	/// </summary>
	void MapGenerator::Init(System::GameObject::GameObjectManager* _pManager)
	{
		Clear();
		m_pManager = _pManager;
		m_entries.clear();
		m_startEntry = -1;
		m_goalEntry = -1;

		//	使うパターンと重みは、一覧CSVに書かれたもの
		for (const PatternWeight& item : LoadPatternList(LIST_PATH))
		{
			if (item.fileName == START_PATTERN_FILE || item.fileName == GOAL_PATTERN_FILE)
			{
				std::cout << "MapGenerator: スタート・ゴールのパターンは一覧に書かなくてよいため、無視します: " << item.fileName << std::endl;
				continue;
			}
			LoadEntry(item.fileName, item.weight);
		}

		//	コースの最初と最後に置くパターン(読み込めなければ、置かずに作る)
		m_startEntry = LoadEntry(START_PATTERN_FILE, 1.0f);
		m_goalEntry = LoadEntry(GOAL_PATTERN_FILE, 1.0f);

		m_stats.assign(m_entries.size(), PatternStats());	//	読み込んだパターンの数に合わせて、記録を作り直す
		m_history.clear();
		std::cout << "MapGenerator: " << m_entries.size() << "個のパターンを読み込みました" << std::endl;
		LoadSettings();
	}

	/// <summary>
	/// パターンCSVを1つ読み込み、壁が占めるマスと道の経路を求めて、m_entries に追加する
	/// </summary>
	/// <returns>追加した m_entries の番号。読み込めなければ -1</returns>
	int MapGenerator::LoadEntry(const std::string& _fileName, float _weight)
	{
		PatternEntry entry;
		entry.fileName = _fileName;
		entry.weight = _weight;

		const std::string path = std::string(PatternFile::PATTERN_DIRECTORY) + "/" + entry.fileName;
		if (!PatternFile::Load(path, entry.pattern))
		{
			//	読み込めない(ファイルが無い・マス目の大きさが違うなど)パターンは使わない
			std::cout << "MapGenerator: パターンを読み込めないため使いません: " << path << std::endl;
			return -1;
		}
		if (entry.pattern.laneCount != MAP_LANE_COUNT || entry.pattern.rowCount != MAP_ROW_COUNT || entry.pattern.cellSize != MAP_CELL_SIZE)
		{
			std::cout << "MapGenerator: マス目の大きさが違うため使いません: " << path << std::endl;
			return -1;
		}
		entry.blocked = ComputeBlockedCells(entry.pattern);
		for (const PatternFile::CellPoint& startCell : entry.pattern.AllStarts())
		{
			entry.centerPaths.push_back(ComputeCenterPath(entry.blocked, startCell, entry.pattern.goal));
			entry.drawPaths.push_back(ComputeCenterPath(entry.blocked, startCell, entry.pattern.goal, true));
		}
		m_entries.push_back(std::move(entry));
		return static_cast<int>(m_entries.size()) - 1;
	}

	/// <summary>
	/// 参照を外し、列の状態と読み込んだパターンを捨てる
	/// 生成したオブジェクトは削除しない(実体はGameObjectManagerが破棄する)
	/// </summary>
	void MapGenerator::Uninit()
	{
		m_pMonitorSource = nullptr;
		m_pManager = nullptr;
		m_columns.clear();
		m_entries.clear();
		m_startEntry = -1;
		m_goalEntry = -1;
	}

	/// <summary>
	/// 生成したオブジェクトを全て消し、最初の状態に戻す
	/// </summary>
	void MapGenerator::Clear()
	{
		if (m_pManager != nullptr)
		{
			for (const Column& column : m_columns)
			{
				for (const PlacedPattern& placed : column.placed)
				{
					for (const std::string& id : placed.objectIds)
					{
						m_pManager->RemoveGameObject(id);
					}
				}
			}
		}
		ResetColumns();
	}

	/// <summary>
	/// 生成したパターンの数(全列の合計)。記録に残っている、消したパターンも含む
	/// </summary>
	int MapGenerator::GetPlacedCount() const
	{
		int count = 0;
		for (const Column& column : m_columns)
		{
			count += static_cast<int>(column.placed.size());
		}
		return count;
	}
	/// <summary>
	/// 消したパターンの数(全列の合計)
	/// </summary>
	int MapGenerator::GetRemovedCount() const
	{
		int count = 0;
		for (const Column& column : m_columns)
		{
			count += column.removedCount;
		}
		return count;
	}

	/// <summary>
	/// 列の数を設定する(MIN_COLUMN_COUNT 〜 MAX_COLUMN_COUNT に収める)
	/// 生成済みのものは消して、最初からやり直す
	/// </summary>
	void MapGenerator::SetColumnCount(int _count)
	{
		m_columnCount = (std::min)((std::max)(_count, MIN_COLUMN_COUNT), MAX_COLUMN_COUNT);
		Clear();
	}

	/// <summary>
	/// 列を並べる向き(生成方向と直角な軸)
	/// </summary>
	Vector3 MapGenerator::GetColumnAxis() const
	{
		if (m_direction == GenerateDirection::PlusX || m_direction == GenerateDirection::MinusX)
		{
			return Vector3(0.0f, 0.0f, 1.0f);
		}
		return Vector3(1.0f, 0.0f, 0.0f);
	}

	/// <summary>
	/// 列を作り直し、各列の最初のパターンのスタートを置く位置を求める
	/// 原点にあるマス目(パターンを作る場所)の、生成方向の端のマスのすぐ先。
	/// 列は、原点を中心にして、パターン1個の幅(レーン数 x マスの大きさ)ずつ横へずらして並べる
	/// </summary>
	void MapGenerator::ResetColumns()
	{
		const Vector3 dir = GetDirectionVector();
		float extent = static_cast<float>(MAP_CELL_SIZE);	//	生成方向のマス目の長さ(Y方向は1マス分とする)
		if (m_direction == GenerateDirection::PlusX || m_direction == GenerateDirection::MinusX)
		{
			extent = static_cast<float>(MAP_LANE_COUNT * MAP_CELL_SIZE);
		}
		else if (m_direction == GenerateDirection::PlusZ || m_direction == GenerateDirection::MinusZ)
		{
			extent = static_cast<float>(MAP_ROW_COUNT * MAP_CELL_SIZE);
		}

		const float distance = extent * 0.5f + MAP_CELL_SIZE * 0.5f;	//	原点から、マス目の端の次のマスの中心まで
		const Vector3 axis = GetColumnAxis();
		const float columnWidth = static_cast<float>(MAP_LANE_COUNT * MAP_CELL_SIZE);	//	列と列の間隔(パターンの幅)

		//	最初からやり直すので、どのパターンを出したかの記録も消す
		m_history.clear();
		m_stats.assign(m_entries.size(), PatternStats());

		//	通ったチェックポイントも忘れる(置く間隔は、そのまま使う)
		m_passedCheckpointForward = std::numeric_limits<float>::lowest();
		m_isCheckpointAdvanced = false;

		m_columns.assign(m_columnCount, Column());
		for (int c = 0; c < m_columnCount; ++c)
		{
			const float shift = (static_cast<float>(c) - (m_columnCount - 1) * 0.5f) * columnWidth;
			m_columns[c].center = Vector3(m_origin.x + axis.x * shift, m_origin.y + axis.y * shift, m_origin.z + axis.z * shift);
			m_columns[c].nextStartPos = Vector3(
				m_origin.x + dir.x * distance + axis.x * shift,
				m_origin.y + dir.y * distance + axis.y * shift,
				m_origin.z + dir.z * distance + axis.z * shift);
			m_columns[c].nextCheckpointNumber = (m_checkpointInterval > 0) ? m_checkpointInterval : -1;
		}
	}

	/// <summary>
	/// マス番号(レーン, 行)を、blocked などの配列の添字にする
	/// マス番号は原点を中心にした負の値を含む番号(例: 5マスなら -2〜2)
	/// </summary>
	/// <returns>添字。マス目の範囲外なら -1</returns>
	int MapGenerator::GetCellIndex(int _lane, int _row) const
	{
		const int halfLane = MAP_LANE_COUNT / 2;
		const int halfRow = MAP_ROW_COUNT / 2;
		if (_lane < -halfLane || _lane > halfLane || _row < -halfRow || _row > halfRow)
		{
			return -1;
		}
		return (_lane + halfLane) + (_row + halfRow) * MAP_LANE_COUNT;
	}

	/// <summary>
	/// パターンの中で、壁が占めるマスを調べる
	/// 壁(Wall)の範囲 = 壁の位置を中心に、scale の x・z の大きさ、Y軸に RotY だけ回した長方形。マスの中心がこの中に入っていれば、そのマスは壁
	/// 壁以外(坂・トンネル・スピードエリアなど)のマスは、走れる場所として道路にする
	/// </summary>
	std::vector<bool> MapGenerator::ComputeBlockedCells(const PatternFile::Pattern& _pattern) const
	{
		std::vector<bool> blocked(MAP_LANE_COUNT * MAP_ROW_COUNT, false);
		const float margin = 1.0f;	//	ちょうど縁にある中心を、範囲に入れるための余裕

		for (const PatternFile::Object& object : _pattern.objects)
		{
			if (object.type != "Wall")
			{
				continue;
			}

			const Vector3 wallCenter = GetLocalCenter(object.cell);
			const float cosR = std::cos(object.rotYDegrees * DEG_TO_RAD);
			const float sinR = std::sin(object.rotYDegrees * DEG_TO_RAD);

			for (int lane = -MAP_LANE_COUNT / 2; lane <= MAP_LANE_COUNT / 2; ++lane)
			{
				for (int row = -MAP_ROW_COUNT / 2; row <= MAP_ROW_COUNT / 2; ++row)
				{
					const Vector3 cellCenter = GetLocalCenter({ lane, row });
					const float dx = cellCenter.x - wallCenter.x;
					const float dz = cellCenter.z - wallCenter.z;

					//	壁の向きに合わせた座標へ(Y軸回転の逆回転)
					const float localX = dx * cosR - dz * sinR;
					const float localZ = dx * sinR + dz * cosR;

					if (std::fabs(localX) <= object.scale.x * 0.5f + margin && std::fabs(localZ) <= object.scale.z * 0.5f + margin)
					{
						blocked[GetCellIndex(lane, row)] = true;
					}
				}
			}
		}
		return blocked;
	}

	/// <summary>
	/// ワールド座標が道路か(今ある全てのパターンの中から、その座標を範囲に含むものを探し、そのマスが壁でなければ道路)
	/// パターンは回転せず、+Z 向きのまま平行移動して並べているので、座標からマス番号は、移動量を引いてマスの大きさで割るだけで求まる
	/// </summary>
	bool MapGenerator::IsRoadAt(const Vector3& _worldPos) const
	{
		const Vector3 origin = GetLocalCenter({ 0, 0 });	//	パターン内の、マス番号(0, 0)の中心
		const float cell = static_cast<float>(MAP_CELL_SIZE);

		//	プレイヤーが始まる(やり直しで戻る)原点のブロックは、どのパターンにも入らないが、走り出す場所なので道路にする
		//	大きさはパターン1枚分(レーン数 x 行数 のマス目)で、列ごとに中心が違う
		const float halfWidth = MAP_LANE_COUNT * cell * 0.5f;
		const float halfLength = MAP_ROW_COUNT * cell * 0.5f;
		for (const Column& column : m_columns)
		{
			if (column.hasStartBlock && std::fabs(_worldPos.x - column.center.x) <= halfWidth && std::fabs(_worldPos.z - column.center.z) <= halfLength)
			{
				return true;
			}
		}

		for (const Column& column : m_columns)
		{
			for (int i = column.removedCount; i < static_cast<int>(column.placed.size()); ++i)
			{
				const PlacedPattern& placed = column.placed[i];
				if (placed.entry < 0 || placed.entry >= static_cast<int>(m_entries.size()))
				{
					continue;
				}

				const int lane = static_cast<int>(std::floor((_worldPos.x - placed.offset.x - origin.x) / cell + 0.5f));
				const int row = static_cast<int>(std::floor((_worldPos.z - placed.offset.z - origin.z) / cell + 0.5f));
				const int index = GetCellIndex(lane, row);
				if (index < 0)
				{
					continue;	//	このパターンの範囲の外
				}

				const std::vector<bool>& blocked = m_entries[placed.entry].blocked;
				return index < static_cast<int>(blocked.size()) && !blocked[index];
			}
		}
		return false;
	}

	/// <summary>
	/// スタートからゴールまで、道の真ん中を通る経路を探す
	/// 1. 道のマスごとに、一番近い壁(と、道の左右の端)までの距離(マス単位)を「余裕」として求める
	/// 2. 余裕が小さい(壁に近い)マスほど通るコストを高くして、最小コストの経路を探す(ダイクストラ法。8方向、斜めは両隣が道のときだけ)
	/// 3. マスの中心を結んだ折れ線を、チャイキン法で2回丸める(両端は動かさない)
	/// </summary>
	std::vector<Vector3> MapGenerator::ComputeCenterPath(const std::vector<bool>& _blocked, const PatternFile::CellPoint& _start, const PatternFile::CellPoint& _goal, bool _rightAngle) const
	{
		const int halfLane = MAP_LANE_COUNT / 2;
		const int halfRow = MAP_ROW_COUNT / 2;
		const int nodeCount = MAP_LANE_COUNT * MAP_ROW_COUNT;

		auto isRoad = [&](int _lane, int _row)
		{
			const int index = GetCellIndex(_lane, _row);
			return index >= 0 && !_blocked[index];
		};
		auto straightLine = [&]()
		{
			return std::vector<Vector3>{ GetLocalCenter(_start), GetLocalCenter(_goal) };
		};

		if (!isRoad(_start.lane, _start.row) || !isRoad(_goal.lane, _goal.row))
		{
			return straightLine();
		}

		//	1. 余裕(壁・道の左右の端までの距離。マス単位)
		std::vector<float> clearance(nodeCount, 0.0f);
		for (int lane = -halfLane; lane <= halfLane; ++lane)
		{
			for (int row = -halfRow; row <= halfRow; ++row)
			{
				if (!isRoad(lane, row))
				{
					continue;
				}

				float best = static_cast<float>((std::min)(lane + halfLane + 1, halfLane + 1 - lane));	//	道の左右の端(パターンの外側のレーン)までの距離
				for (int otherLane = -halfLane; otherLane <= halfLane; ++otherLane)
				{
					for (int otherRow = -halfRow; otherRow <= halfRow; ++otherRow)
					{
						if (!isRoad(otherLane, otherRow))
						{
							const float dl = static_cast<float>(lane - otherLane);
							const float dr = static_cast<float>(row - otherRow);
							best = (std::min)(best, std::sqrt(dl * dl + dr * dr));
						}
					}
				}
				clearance[GetCellIndex(lane, row)] = best;
			}
		}

		//	2. 最小コストの経路
		const float INF = 1.0e9f;
		std::vector<float> cost(nodeCount, INF);
		std::vector<int> previous(nodeCount, -1);
		std::vector<bool> done(nodeCount, false);
		cost[GetCellIndex(_start.lane, _start.row)] = 0.0f;

		for (int iteration = 0; iteration < nodeCount; ++iteration)
		{
			int current = -1;
			for (int i = 0; i < nodeCount; ++i)
			{
				if (!done[i] && cost[i] < INF && (current < 0 || cost[i] < cost[current]))
				{
					current = i;
				}
			}
			if (current < 0)
			{
				break;
			}
			done[current] = true;

			const int lane = current % MAP_LANE_COUNT - halfLane;
			const int row = current / MAP_LANE_COUNT - halfRow;
			for (int dl = -1; dl <= 1; ++dl)
			{
				for (int dr = -1; dr <= 1; ++dr)
				{
					if ((dl == 0 && dr == 0) || !isRoad(lane + dl, row + dr))
					{
						continue;
					}
					if (_rightAngle && dl != 0 && dr != 0)
					{
						continue;	//	直角の経路は、縦横にしか進まない
					}
					if (dl != 0 && dr != 0 && (!isRoad(lane + dl, row) || !isRoad(lane, row + dr)))
					{
						continue;	//	角を切って壁のマスをかすめる斜めは通らない
					}

					const int next = GetCellIndex(lane + dl, row + dr);
					const float step = (dl != 0 && dr != 0) ? 1.41421356f : 1.0f;
					const float c = (std::max)(clearance[next], 0.5f);
					const float nextCost = cost[current] + step * (1.0f + CENTER_PATH_WALL_PENALTY / (c * c));	//	壁に近いほど高い
					if (nextCost < cost[next])
					{
						cost[next] = nextCost;
						previous[next] = current;
					}
				}
			}
		}

		const int goalIndex = GetCellIndex(_goal.lane, _goal.row);
		if (cost[goalIndex] >= INF)
		{
			return straightLine();	//	たどり着けない
		}

		std::vector<Vector3> path;
		for (int node = goalIndex; node >= 0; node = previous[node])
		{
			const int lane = node % MAP_LANE_COUNT - halfLane;
			const int row = node / MAP_LANE_COUNT - halfRow;
			path.push_back(GetLocalCenter({ lane, row }));
		}
		std::reverse(path.begin(), path.end());

		//	直角の経路は、丸めずに、一直線上に並ぶ点を省いて、曲がる点だけ残す
		if (_rightAngle)
		{
			std::vector<Vector3> corners;
			for (size_t i = 0; i < path.size(); ++i)
			{
				if (i > 0 && i + 1 < path.size())
				{
					const bool sameX = std::fabs(path[i - 1].x - path[i + 1].x) < 0.01f;
					const bool sameZ = std::fabs(path[i - 1].z - path[i + 1].z) < 0.01f;
					if (sameX || sameZ)
					{
						continue;	//	前後と縦(または横)に一直線
					}
				}
				corners.push_back(path[i]);
			}
			return corners;
		}

		//	3. 角を丸める(チャイキン法。両端は動かさない)
		for (int round = 0; round < 2 && path.size() > 2; ++round)
		{
			std::vector<Vector3> smooth;
			smooth.push_back(path.front());
			for (size_t i = 0; i + 1 < path.size(); ++i)
			{
				const Vector3& a = path[i];
				const Vector3& b = path[i + 1];
				smooth.push_back(Vector3(a.x * 0.75f + b.x * 0.25f, 0.0f, a.z * 0.75f + b.z * 0.25f));
				smooth.push_back(Vector3(a.x * 0.25f + b.x * 0.75f, 0.0f, a.z * 0.25f + b.z * 0.75f));
			}
			smooth.push_back(path.back());
			path = smooth;
		}
		return path;
	}

	/// <summary>
	/// 道の真ん中を通る線(列ごとに1本)
	/// 今ある(消していない)パターンについて、使ったスタートの経路を、ワールド座標にして順につなぐ
	/// パターンのゴールと次のパターンのスタートは、横の位置が合うようにつないであるので、つなぎ目は短い直線になる
	/// 最初のパターンが残っている列は、スタート地点のブロックの中心(プレイヤーが始まる所)から、最初のスタートの真下まで伸ばす
	/// </summary>
	std::vector<std::vector<Vector3>> MapGenerator::GetCenterPaths() const
	{
		std::vector<std::vector<Vector3>> result;
		for (const Column& column : m_columns)
		{
			std::vector<Vector3> line;
			for (int i = column.removedCount; i < static_cast<int>(column.placed.size()); ++i)
			{
				const PlacedPattern& placed = column.placed[i];
				if (placed.entry < 0 || placed.entry >= static_cast<int>(m_entries.size()))
				{
					continue;
				}
				const std::vector<std::vector<Vector3>>& paths = m_entries[placed.entry].centerPaths;
				if (placed.startIndex < 0 || placed.startIndex >= static_cast<int>(paths.size()))
				{
					continue;
				}

				if (line.empty() && i == 0 && column.hasStartBlock)
				{
					//	スタート地点のブロックの中心から、最初のスタートの真下へ(その先は、経路が続く)
					line.push_back(Vector3(placed.startPos.x, 0.0f, column.center.z));
				}
				for (const Vector3& p : paths[placed.startIndex])
				{
					line.push_back(Vector3(p.x + placed.offset.x, 0.0f, p.z + placed.offset.z));
				}
			}

			if (line.size() >= 2)
			{
				result.push_back(std::move(line));
			}
		}
		return result;
	}

	/// <summary>
	/// 地面に描く中央線(すべての道。直角に曲がる線)
	/// 最短ルート1本ではなく、今ある(消していない)パターンの「すべてのスタートからゴールまでの経路」を、列ごとにすべて返す
	/// 経路は縦横のみ(斜めなし)で、角は直角のまま(丸めない)。自動運転用の GetCenterPaths とは別物
	/// 前のパターンのゴールからは、次のパターンの実際につないだスタートへだけ直角の線をつなぐ(合流・分かれ道はパターン内の経路で描く)
	/// 最初のパターンが残っている列は、スタート地点のブロックの中心から最初のスタートまでもつなぐ
	/// </summary>
	std::vector<std::vector<Vector3>> MapGenerator::GetAllCenterPaths() const
	{
		//	a から b まで、縦横だけで結ぶ(横の位置が違えば、2点の真ん中のZで横へ曲がる)
		auto connect = [](const Vector3& _a, const Vector3& _b)
		{
			std::vector<Vector3> line;
			line.push_back(_a);
			if (std::fabs(_a.x - _b.x) > 1.0f)
			{
				const float midZ = (_a.z + _b.z) * 0.5f;
				line.push_back(Vector3(_a.x, 0.0f, midZ));
				line.push_back(Vector3(_b.x, 0.0f, midZ));
			}
			line.push_back(_b);
			return line;
		};

		std::vector<std::vector<Vector3>> result;
		for (const Column& column : m_columns)
		{
			bool hasPrevious = false;
			Vector3 previousGoal;
			for (int i = column.removedCount; i < static_cast<int>(column.placed.size()); ++i)
			{
				const PlacedPattern& placed = column.placed[i];
				if (placed.entry < 0 || placed.entry >= static_cast<int>(m_entries.size()))
				{
					continue;
				}
				const std::vector<std::vector<Vector3>>& paths = m_entries[placed.entry].drawPaths;
				Vector3 goalOfThis;
				bool hasGoal = false;
				for (size_t s = 0; s < paths.size(); ++s)
				{
					if (paths[s].size() < 2)
					{
						continue;
					}
					std::vector<Vector3> line;
					line.reserve(paths[s].size());
					for (const Vector3& p : paths[s])
					{
						line.push_back(Vector3(p.x + placed.offset.x, 0.0f, p.z + placed.offset.z));
					}

					//	前のゴール(最初のパターンは、スタート地点のブロックの中心)から、実際につないだスタートへだけ線を引く
					//	(全てのスタートへ引くと、横へ曲がる線が重なって、道を横切る横線になる)
					if (static_cast<int>(s) == placed.startIndex)
					{
						if (hasPrevious)
						{
							result.push_back(connect(previousGoal, line.front()));
						}
						else if (i == 0 && column.hasStartBlock)
						{
							result.push_back(connect(Vector3(placed.startPos.x, 0.0f, column.center.z), line.front()));
						}
					}

					goalOfThis = line.back();	//	ゴールはどのスタートの経路でも同じ
					hasGoal = true;
					result.push_back(std::move(line));
				}
				if (hasGoal)
				{
					previousGoal = goalOfThis;
				}
				hasPrevious = hasGoal;
			}
		}
		return result;
	}

	/// <summary>
	/// マス番号を、そのマスの中心のパターン内の座標(XZ。Yは0)にする
	/// </summary>
	Vector3 MapGenerator::GetLocalCenter(const PatternFile::CellPoint& _cell) const
	{
		const Vector3 center = m_cellGrid.GetCellCenter({ _cell.lane, _cell.row });
		return Vector3(center.x, 0.0f, center.z);
	}

	/// <summary>
	/// パターン _entry が最後に出てから、何回生成したか
	/// 一度も出ていなければ、これまでの生成数 + 1
	/// </summary>
	int MapGenerator::GetAbsence(int _entry) const
	{
		const int total = static_cast<int>(m_history.size());
		return total - m_stats[_entry].lastGeneration;	//	lastGeneration が -1 のとき total + 1 になる
	}

	/// <summary>
	/// パターン _entry の、今の実効の重み
	/// 元の重み x (出ていない期間の補正: 長く出ていないほど大きく) x (出た回数の補正: 多く出ているほど小さく)
	/// </summary>
	float MapGenerator::GetEffectiveWeight(int _entry) const
	{
		const float base = (std::max)(m_entries[_entry].weight, 0.0f);
		if (!m_isDynamicWeight || m_stats.size() != m_entries.size())
		{
			return base;
		}

		//	出ていない期間の補正
		const int absence = (std::min)(GetAbsence(_entry), DYNAMIC_ABSENCE_CAP);
		const float absenceFactor = 1.0f + DYNAMIC_ABSENCE_BOOST * static_cast<float>(absence);

		//	出た回数の補正(平均より多く出ていれば小さく、少なければ大きく)。平均は、ランダムに選ぶパターンだけで求める
		float meanCount = 0.0f;
		int randomCount = 0;
		for (int i = 0; i < static_cast<int>(m_stats.size()); ++i)
		{
			if (!IsSpecialEntry(i))
			{
				meanCount += static_cast<float>(m_stats[i].count);
				++randomCount;
			}
		}
		meanCount /= static_cast<float>((std::max)(randomCount, 1));
		const float countFactor = (meanCount + 1.0f) / (static_cast<float>(m_stats[_entry].count) + 1.0f);

		return base * absenceFactor * countFactor;
	}

	/// <summary>
	/// 生成の記録を追加し、パターンごとの集計を更新する
	/// </summary>
	void MapGenerator::RecordGeneration(int _column, int _number, int _entry, float _probability, int _absence)
	{
		GenerationRecord record;
		record.column = _column;
		record.number = _number;
		record.entry = _entry;
		record.probability = _probability;
		record.absence = _absence;

		//	通し番号 = 記録を追加する前の件数(GetAbsence は、この番号との差を使う)
		m_stats[_entry].lastGeneration = static_cast<int>(m_history.size());
		m_stats[_entry].count++;
		m_columns[_column].lastEntry = _entry;
		m_history.push_back(record);
	}

	/// <summary>
	/// 候補の中から、重みに従って1つ選ぶ
	/// 同じ列の直前と同じパターンは、他に候補があれば外す(同じパターンが続けて出ないように)
	/// 重みは、どのパターンを出したかの記録を使って補正する(GetEffectiveWeight)
	/// </summary>
	/// <returns>選んだ候補の _candidates の番号。候補が無ければ -1</returns>
	int MapGenerator::ChooseEntry(const std::vector<Candidate>& _candidates, int _column, float& _outProbability, int& _outAbsence)
	{
		_outProbability = 0.0f;
		_outAbsence = 0;
		if (_candidates.empty())
		{
			return -1;
		}

		//	直前と同じパターン以外の候補があるときだけ、同じものを外す(外すと何も無くなるなら、そのまま使う)
		const int lastEntry = m_columns[_column].lastEntry;
		bool excludeLast = false;
		if (m_isAvoidRepeat && lastEntry >= 0)
		{
			for (const Candidate& candidate : _candidates)
			{
				if (candidate.entry != lastEntry)
				{
					excludeLast = true;
					break;
				}
			}
		}

		std::vector<float> weights;
		float total = 0.0f;
		for (const Candidate& candidate : _candidates)
		{
			float w = GetEffectiveWeight(candidate.entry);
			if (excludeLast && candidate.entry == lastEntry)
			{
				w = 0.0f;
			}
			weights.push_back(w);
			total += w;
		}

		//	重みが全て0以下のときは、std::discrete_distribution が使えないので、先頭(外していない最初のもの)を返す
		if (total <= 0.0f)
		{
			for (int i = 0; i < static_cast<int>(_candidates.size()); ++i)
			{
				if (!(excludeLast && _candidates[i].entry == lastEntry))
				{
					_outProbability = 1.0f;
					_outAbsence = GetAbsence(_candidates[i].entry);
					return i;
				}
			}
			return 0;
		}

		std::discrete_distribution<int> distribution(weights.begin(), weights.end());
		const int chosen = distribution(m_random);
		_outProbability = weights[chosen] / total;
		_outAbsence = GetAbsence(_candidates[chosen].entry);
		return chosen;
	}

	/// <summary>
	/// 列の次のパターンとして、前のパターンのゴールにつなげられるものを探す(スタート・ゴールのパターンは含めない)
	/// つなげられるかどうかは FindConnectableStart で調べる
	/// </summary>
	std::vector<MapGenerator::Candidate> MapGenerator::FindConnectableEntries(const Column& _column) const
	{
		std::vector<Candidate> result;
		for (int i = 0; i < static_cast<int>(m_entries.size()); ++i)
		{
			if (IsSpecialEntry(i))
			{
				continue;
			}
			const int startIndex = FindConnectableStart(_column, i);
			if (startIndex >= 0)
			{
				result.push_back({ i, startIndex });
			}
		}

		//	真ん中から始まるパターンが1つも無ければ、最初は全てを候補にする
		if (_column.placed.empty() && result.empty())
		{
			for (int i = 0; i < static_cast<int>(m_entries.size()); ++i)
			{
				if (!IsSpecialEntry(i))
				{
					result.push_back({ i, 0 });
				}
			}
		}
		return result;
	}

	/// <summary>
	/// 列に、パターン _entry をつなげられるスタートを探す
	/// つなげられる = その列の中心にパターンを置いたとき、スタートの横(列を並べる向き)の位置が、
	/// 前のゴールの横の位置と合う。合わないと、道が横へずれて、隣の列のパターンと重なるため
	/// スタートを複数持つパターンは、合うスタートが1つあればつなげられる(合う最初のスタートでつなぐ)
	/// 最初のパターンは前のゴールが無いので、スタートが列の真ん中にあるものだけをつなげられるとする
	/// (道の幅が1マスなので、スタート地点から真っすぐ入れるように。列の中心にパターンを置くので、横の位置は列の中心と合う)
	/// </summary>
	/// <returns>AllStarts() の何番目か。つなげられなければ -1</returns>
	int MapGenerator::FindConnectableStart(const Column& _column, int _entry) const
	{
		const std::vector<PatternFile::CellPoint> starts = m_entries[_entry].pattern.AllStarts();
		if (_column.placed.empty())
		{
			for (int s = 0; s < static_cast<int>(starts.size()); ++s)
			{
				if (starts[s].lane == 0)
				{
					return s;
				}
			}
			return -1;
		}

		const Vector3 axis = GetColumnAxis();
		const float centerLateral = Dot(axis, _column.center);
		const float goalLateral = Dot(axis, _column.nextStartPos);	//	前のゴールの1マス先でも、横の位置は前のゴールと同じ

		for (int s = 0; s < static_cast<int>(starts.size()); ++s)
		{
			const float startLateral = centerLateral + Dot(axis, GetLocalCenter(starts[s]));
			if (std::fabs(startLateral - goalLateral) < MAP_CELL_SIZE * 0.5f)
			{
				return s;
			}
		}
		return -1;
	}
	/// <summary>
	/// パターン _entry のオブジェクトを、_offset だけ平行移動した位置に全て生成する(生成した名前は _placed に追加する)
	/// 名前は「接頭辞 + 列 + 番号 + パターン内の名前」で、列と番号が違えば重ならない
	/// </summary>
	void MapGenerator::SpawnPatternObjects(int _column, int _number, const PatternEntry& _entry, const Vector3& _offset, PlacedPattern& _placed)
	{
		const std::string prefix = std::string(System::GameObject::GameObjectManager::AutoPrefix) + std::to_string(_column) + "_" + std::to_string(_number) + "_";
		for (const PatternFile::Object& object : _entry.pattern.objects)
		{
			const std::string id = prefix + object.id;

			if (object.type == "Wall")
			{
				m_pManager->AddGameObject<GameObjects::Wall>(id);
			}
			else if (object.type == "Slope")
			{
				m_pManager->AddGameObject<GameObjects::Slope>(id);
			}
			else if (object.type == "OneWayWall")
			{
				m_pManager->AddGameObject<GameObjects::OneWayWall>(id);
			}
			else if (object.type == "StreetLight")
			{
				m_pManager->AddGameObject<GameObjects::StreetLight>(id);
			}
			else if (object.type == "MonitorObject")
			{
				if (auto* pMonitor = m_pManager->AddGameObject<GameObjects::MonitorObject>(id))
				{
					pMonitor->SetSource(m_pMonitorSource);
				}
			}
			else if (object.type == "Tunnel")
			{
				m_pManager->AddGameObject<GameObjects::Tunnel>(id);
			}
			else if (object.type == "SpeedArea")
			{
				m_pManager->AddGameObject<GameObjects::SpeedArea>(id);
			}
			else if (object.type == "MidPoint")
			{
				m_pManager->AddGameObject<GameObjects::MidPoint>(id);
			}
			else if (object.type == "CameraPoint")
			{
				m_pManager->AddGameObject<GameObjects::CameraPoint>(id);
			}
			else if (object.type == "CameraPointGroup")
			{
				m_pManager->AddGameObject<GameObjects::CameraPointGroup>(id);
			}
			else if (object.type == "Gool")
			{
				m_pManager->AddGameObject<GameObjects::Gool>(id);
			}
			else
			{
				continue;
			}

			System::GameObject::GameObject* pObject = m_pManager->GetGameObjectBase(id);
			if (pObject == nullptr)
			{
				continue;
			}

			const Vector3 center = GetLocalCenter(object.cell);
			//	CSVの Lane・Row が小数のときは、マスの中央からその分ずらす
			const Vector3 diagonal = GetLocalCenter({ object.cell.lane + 1, object.cell.row + 1 });
			SRT srt;
			srt.pos = Vector3(center.x + (diagonal.x - center.x) * object.laneShift + _offset.x, object.posY + _offset.y,
				center.z + (diagonal.z - center.z) * object.rowShift + _offset.z);
			srt.rot = PatternFile::GetObjectRotation(object);
			srt.scale = object.scale;
			pObject->SetSRT(srt);

			//	種類ごとの専用設定。ほかのオブジェクトを指す名前は、同じパターンで生成した名前に付け替える
			if (!object.extraValues.empty())
			{
				std::vector<std::string> values = object.extraValues;
				if (object.type == "CameraPoint")
				{
					for (const size_t i : { GameObjects::CameraPoint::EXTRA_NEXT_POINT_NAME, GameObjects::CameraPoint::EXTRA_GROUP_NAME })
					{
						if (i < values.size() && !values[i].empty())
						{
							values[i] = prefix + values[i];
						}
					}
				}
				pObject->SetExtraValues(values);
			}

			//	カメラポイントは、生成のたびに高さをランダムに決める(ときどき地面の近くにする)
			auto* pPoint = (object.type == "CameraPoint") ? m_pManager->GetGameObject<GameObjects::CameraPoint>(id) : nullptr;
			if (pPoint != nullptr && !pPoint->HasSubCamera() && m_cameraHeightMax > 0.0f)	//	サブカメラ用は、決めた高さのままにする
			{
				const bool isLow = std::bernoulli_distribution(std::clamp(m_cameraLowRate, 0.0f, 1.0f))(m_random);
				const float minHeight = isLow ? m_cameraLowHeightMin : m_cameraHeightMin;
				const float maxHeight = (std::max)(isLow ? m_cameraLowHeightMax : m_cameraHeightMax, minHeight + 0.01f);
				const float height = std::uniform_real_distribution<float>(minHeight, maxHeight)(m_random);	//	カメラの高さ

				SRT moved = pPoint->GetSRT();
				const float baseY = moved.pos.y;
				moved.pos.y = height * 0.5f;
				pPoint->SetSRT(moved);

				Vector3 cameraOffset = pPoint->GetCameraOffset();
				cameraOffset.y = height - moved.pos.y;
				pPoint->SetCameraOffset(cameraOffset);

				//	当たり判定の球も一緒に上下するので、地面の高さで当たる広さが変わらないように半径を合わせる
				const float radius = pPoint->GetHitRadius();
				pPoint->SetHitRadius(std::sqrt((std::max)(radius * radius + moved.pos.y * moved.pos.y - baseY * baseY, 1.0f)));
			}

			_placed.objectIds.push_back(id);
			if (object.type == "MidPoint")
			{
				_placed.midPointIds.push_back(id);
			}
		}
	}

	/// <summary>
	/// 読み込んだ全てのパターンを、1つずつ、格子状に並べて置く(確認用。つなげず、ランダムにも選ばない)
	/// 1つの列に1つのパターンを入れる。パターンの中心を、_center を中心とした格子の位置に合わせ、使うスタートは代表のスタート(0番目)
	/// 外周の壁と、スタート地点のブロックは作らない(パターンの形だけを見るため)
	/// 以前の生成結果は消す。Init を先に呼ぶこと
	/// </summary>
	void MapGenerator::PlaceAllEntries(const Vector3& _center, int _perRow, float _pitch)
	{
		if (m_pManager == nullptr || m_entries.empty() || _perRow <= 0)
		{
			return;
		}
		Clear();

		const int count = static_cast<int>(m_entries.size());
		const int rows = (count + _perRow - 1) / _perRow;
		const Vector3 origin = GetLocalCenter({ 0, 0 });	//	パターン内の、マス番号(0, 0)の中心

		m_columns.assign(count, Column());
		for (int i = 0; i < count; ++i)
		{
			const PatternEntry& entry = m_entries[i];
			const int gridX = i % _perRow;
			const int gridZ = i / _perRow;

			Column& column = m_columns[i];
			column.hasStartBlock = false;
			column.center = Vector3(
				_center.x + (static_cast<float>(gridX) - (_perRow - 1) * 0.5f) * _pitch,
				_center.y,
				_center.z + (static_cast<float>(gridZ) - (rows - 1) * 0.5f) * _pitch);

			PlacedPattern placed;
			placed.offset = Vector3(column.center.x - origin.x, column.center.y - origin.y, column.center.z - origin.z);
			placed.entry = i;
			placed.startIndex = 0;
			const Vector3 localStart = GetLocalCenter(entry.pattern.start);
			const Vector3 localGoal = GetLocalCenter(entry.pattern.goal);
			placed.startPos = Vector3(localStart.x + placed.offset.x, localStart.y + placed.offset.y, localStart.z + placed.offset.z);
			placed.goalPos = Vector3(localGoal.x + placed.offset.x, localGoal.y + placed.offset.y, localGoal.z + placed.offset.z);

			SpawnPatternObjects(i, 0, entry, placed.offset, placed);
			column.placed.push_back(std::move(placed));
			column.generatedCount = 1;
		}
		std::cout << "MapGenerator: " << count << "個のパターンを並べて置きました" << std::endl;
	}

	/// <summary>
	/// 次のパターンを1つ生成する
	/// 前のゴールにつなげられるスタートのパターンを選び、そのスタートが nextStartPos に来るように平行移動して置き、
	/// 次のスタートの位置を、このパターンのゴールの1マス先に進める
	/// 列の最初はスタートパターン(起点に重ねて置く)、間のパターンを m_courseLength 個並べたらゴールパターン。その後は何も作らない
	/// </summary>
	void MapGenerator::GenerateNext(int _column)
	{
		if (m_pManager == nullptr)
		{
			return;
		}
		Column& column = m_columns[_column];
		const Vector3 dir = GetDirectionVector();

		//	今回置くのが、スタート・ゴール・間のパターンのどれかを決める
		const bool hasStart = m_isCourseEnabled && m_startEntry >= 0;
		const bool hasGoal = m_isCourseEnabled && m_goalEntry >= 0 && m_courseLength >= 0;
		const int goalNumber = (hasStart ? 1 : 0) + m_courseLength;	//	ゴールは、列の何番目か
		if (hasGoal && column.generatedCount > goalNumber)
		{
			return;	//	ゴールまで作り終えた
		}
		const bool isStartPattern = hasStart && column.placed.empty();

		//	前のパターンのゴールにつなげられるスタートを持つパターンを探し、あれば、その中から1つ選ぶ
		//	(スタートとゴールは、決まったパターンだけを候補にする)
		std::vector<Candidate> candidates;
		if (isStartPattern)
		{
			candidates.push_back({ m_startEntry, 0 });
		}
		else if (hasGoal && column.generatedCount == goalNumber)
		{
			const int startIndex = FindConnectableStart(column, m_goalEntry);
			if (startIndex >= 0)
			{
				candidates.push_back({ m_goalEntry, startIndex });
			}
		}
		else
		{
			candidates = FindConnectableEntries(column);
		}
		float probability = 0.0f;
		int absence = 0;
		const int chosen = ChooseEntry(candidates, _column, probability, absence);
		if (chosen < 0)
		{
			//	見つからなければ作らない。同じ状態で毎フレーム知らせないよう、1回だけ表示する
			if (column.blockedCount != static_cast<int>(column.placed.size()))
			{
				column.blockedCount = static_cast<int>(column.placed.size());
				std::cout << "MapGenerator: 列" << _column << " のゴールにつなげられるスタートのパターンがありません" << std::endl;
			}
			return;
		}
		const PatternEntry& entry = m_entries[candidates[chosen].entry];
		const PatternFile::CellPoint startCell = entry.pattern.AllStarts()[candidates[chosen].startIndex];	//	つなげるスタート

		const Vector3 localStart = GetLocalCenter(startCell);
		const Vector3 localGoal = GetLocalCenter(entry.pattern.goal);
		Vector3 offset = Vector3(column.nextStartPos.x - localStart.x, column.nextStartPos.y - localStart.y, column.nextStartPos.z - localStart.z);

		//	スタートパターンは、プレイヤーが始まる起点のマス目に重ねて置く(起点のブロックの代わりになる)
		if (isStartPattern)
		{
			const Vector3 localCenter = GetLocalCenter({ 0, 0 });
			offset = Vector3(column.center.x - localCenter.x, column.center.y - localCenter.y, column.center.z - localCenter.z);
			column.hasStartBlock = false;	//	道路かどうかは、スタートパターンの壁で決める
		}
		//	最初のパターンは、パターンの中心を列の中心に合わせる(スタートのレーンがずれていても、列からはみ出さない)
		else if (column.placed.empty())
		{
			const Vector3 axis = GetColumnAxis();
			const float startLateral = Dot(axis, localStart);
			offset = Vector3(offset.x + axis.x * startLateral, offset.y + axis.y * startLateral, offset.z + axis.z * startLateral);
		}
		PlacedPattern placed;
		placed.offset = offset;
		placed.entry = candidates[chosen].entry;
		placed.startIndex = candidates[chosen].startIndex;
		placed.startPos = Vector3(localStart.x + offset.x, localStart.y + offset.y, localStart.z + offset.z);	//	実際にスタートのマスが来る位置(最初のパターンは、列の中心に合わせるので nextStartPos とは横がずれる)
		placed.goalPos = Vector3(localGoal.x + offset.x, localGoal.y + offset.y, localGoal.z + offset.z);

		const int number = column.generatedCount;
		SpawnPatternObjects(_column, number, entry, offset, placed);

		//	外周の壁(一番外側の列だけ)
		if (m_isOuterWallEnabled)
		{
			SpawnOuterWalls(_column, number, offset, placed);
		}

		//	次のパターンのスタートは、このパターンのゴールの、生成方向へ1マス先
		const float cell = static_cast<float>(MAP_CELL_SIZE);
		column.nextStartPos = Vector3(placed.goalPos.x + dir.x * cell, placed.goalPos.y + dir.y * cell, placed.goalPos.z + dir.z * cell);

		//	決めた数のパターンを生成した後なら、このパターンの先頭にチェックポイントを置く
		if (column.nextCheckpointNumber >= 0 && number >= column.nextCheckpointNumber)
		{
			SpawnCheckpoint(_column, number, placed);
			column.nextCheckpointNumber = number + m_checkpointInterval;
		}

		//	どのパターンを出したかを記録する(確率・出ていなかった期間つき)
		RecordGeneration(_column, number, candidates[chosen].entry, probability, absence);

		std::cout << "MapGenerator: 列" << _column << " パターン" << number << " = " << entry.fileName << " を生成しました"
			<< " (確率 " << static_cast<int>(probability * 100.0f + 0.5f) << "%, 出現 " << m_stats[candidates[chosen].entry].count << "回目)" << std::endl;
		column.placed.push_back(std::move(placed));
		++column.generatedCount;
	}

	/// <summary>
	/// プレイヤーがいるパターンの番号を、生成方向への位置から求める
	/// </summary>
	int MapGenerator::FindCurrentIndex(int _column, const Vector3& _playerPos) const
	{
		const std::vector<PlacedPattern>& placed = m_columns[_column].placed;
		const Vector3 dir = GetDirectionVector();
		const float halfCell = MAP_CELL_SIZE * 0.5f;
		const float p = Dot(_playerPos, dir);

		for (int i = 0; i < static_cast<int>(placed.size()); ++i)
		{
			const float goalBoundary = Dot(placed[i].goalPos, dir) + halfCell;
			if (p < goalBoundary)
			{
				const float startBoundary = Dot(placed[i].startPos, dir) - halfCell;
				return (p < startBoundary) ? i - 1 : i;
			}
		}
		return static_cast<int>(placed.size()) - 1;
	}

	/// <summary>
	/// プレイヤーがいるパターンのスタートのマスの中心を返す(復帰地点などに使う)
	/// 列は、中心の位置が、横方向でプレイヤーに一番近いもの
	/// </summary>
	/// <returns>見つかったら true。最初のパターンより手前、またはそのパターンが消えている場合は false</returns>
	bool MapGenerator::TryGetCurrentStart(const Vector3& _playerPos, Vector3& _outStart) const
	{
		const Vector3 axis = GetColumnAxis();
		const float lateral = Dot(_playerPos, axis);

		int nearest = -1;
		float nearestDistance = 0.0f;
		for (int c = 0; c < static_cast<int>(m_columns.size()); ++c)
		{
			const float distance = std::fabs(Dot(m_columns[c].center, axis) - lateral);
			if (nearest < 0 || distance < nearestDistance)
			{
				nearest = c;
				nearestDistance = distance;
			}
		}
		if (nearest < 0)
		{
			return false;
		}

		const Column& column = m_columns[nearest];
		const int current = FindCurrentIndex(nearest, _playerPos);
		if (current < column.removedCount || current >= static_cast<int>(column.placed.size()))
		{
			return false;
		}

		_outStart = column.placed[current].startPos;
		return true;
	}

	/// <summary>
	/// 生成したパターンのオブジェクトを全て消し、名前の一覧も空にする
	/// 列の記録(placed)には残す(番号がずれないように)
	/// </summary>
	void MapGenerator::RemovePlacedObjects(PlacedPattern& _placed)
	{
		for (const std::string& id : _placed.objectIds)
		{
			m_pManager->RemoveGameObject(id);
		}
		_placed.objectIds.clear();
		_placed.midPointIds.clear();
	}

	/// <summary>
	/// 外周の壁を置く(プレイヤーが、生成した道の外へ出ないようにする)
	/// 一番外側の列の、外側の縁に、パターンの長さいっぱいの壁を1枚置く。列が1本だけなら、両側に置く
	/// パターンの横幅の端(レーン数 x マスの大きさ の半分)の外側に、壁の厚みの分だけ外へずらして置くので、パターン内の壁とは重ならない
	/// </summary>
	void MapGenerator::SpawnOuterWalls(int _column, int _number, const Vector3& _offset, PlacedPattern& _placed)
	{
		const Vector3 axis = GetColumnAxis();
		const bool isAlongX = std::fabs(GetDirectionVector().x) > 0.5f;
		const float width = static_cast<float>(MAP_LANE_COUNT * MAP_CELL_SIZE);	//	パターンの横幅
		const float length = static_cast<float>(MAP_ROW_COUNT * MAP_CELL_SIZE);	//	パターンの生成方向の長さ
		const int lastColumn = static_cast<int>(m_columns.size()) - 1;

		for (int side = -1; side <= 1; side += 2)
		{
			//	-1 = 列を並べる向きと反対の縁(最初の列だけ)、+1 = 並べる向きの縁(最後の列だけ)
			if ((side < 0 && _column != 0) || (side > 0 && _column != lastColumn))
			{
				continue;
			}

			const std::string id = std::string(System::GameObject::GameObjectManager::AutoPrefix) + std::to_string(_column) + "_" + std::to_string(_number) + "_OuterWall_" + (side < 0 ? "L" : "R");
			m_pManager->AddGameObject<GameObjects::Wall>(id);
			System::GameObject::GameObject* pWall = m_pManager->GetGameObjectBase(id);
			if (pWall == nullptr)
			{
				continue;
			}

			const float shift = side * (width * 0.5f + OUTER_WALL_THICKNESS * 0.5f);
			SRT srt;
			srt.pos = Vector3(_offset.x + axis.x * shift, _offset.y + OUTER_WALL_HEIGHT * 0.5f, _offset.z + axis.z * shift);
			srt.rot = Vector3(0.0f, 0.0f, 0.0f);
			srt.scale = isAlongX ? Vector3(length, OUTER_WALL_HEIGHT, OUTER_WALL_THICKNESS) : Vector3(OUTER_WALL_THICKNESS, OUTER_WALL_HEIGHT, length);
			pWall->SetSRT(srt);
			_placed.objectIds.push_back(id);
		}
	}

	/// <summary>
	/// 次のチェックポイントを、ここから _patternCount 個のパターンを生成した後に置くようにする(以後も同じ数ごと)
	/// </summary>
	void MapGenerator::SetNextCheckpointAfter(int _patternCount)
	{
		m_checkpointInterval = (std::max)(_patternCount, 0);
		for (Column& column : m_columns)
		{
			column.nextCheckpointNumber = (m_checkpointInterval > 0) ? column.generatedCount + m_checkpointInterval : -1;
		}
	}

	/// <summary>
	/// チェックポイントを通ったことを覚える(一番先のものだけを覚える。戻って手前のものに触れても変わらない)
	/// ここではオブジェクトを消さない(呼び出し側が、壁の一覧などを使っている途中のことがあるため)。次の Update で消す
	/// </summary>
	void MapGenerator::PassCheckpoint(const Vector3& _checkpointPos)
	{
		const float forward = Dot(_checkpointPos, GetDirectionVector());
		if (forward > m_passedCheckpointForward)
		{
			m_passedCheckpointForward = forward;
			m_isCheckpointAdvanced = true;
		}
	}

	/// <summary>
	/// 列の _index 番目のパターンを消してよいか
	/// </summary>
	bool MapGenerator::CanRemovePattern(const Column& _column, int _index) const
	{
		if (m_checkpointInterval <= 0)
		{
			return true;
		}

		//	1つ後ろ(進んだ側)のパターンも、通ったチェックポイントより手前で終わっていれば、_index は2つ以上手前なので消してよい
		const int next = _index + 1;
		if (next >= static_cast<int>(_column.placed.size()))
		{
			return false;
		}
		return Dot(_column.placed[next].goalPos, GetDirectionVector()) + MAP_CELL_SIZE * 0.5f < m_passedCheckpointForward;
	}

	/// <summary>
	/// パターンの先頭に、列の幅いっぱいのチェックポイントを置く
	/// 箱の中心は列の中心に合わせ(列のどこを通っても触れる)、戻る位置はスタートのマス(必ず道)にする
	/// </summary>
	void MapGenerator::SpawnCheckpoint(int _column, int _number, PlacedPattern& _placed)
	{
		const std::string id = std::string(System::GameObject::GameObjectManager::AutoPrefix) + std::to_string(_column) + "_" + std::to_string(_number) + "_Checkpoint";
		m_pManager->AddGameObject<GameObjects::Checkpoint>(id);
		GameObjects::Checkpoint* pCheckpoint = m_pManager->GetGameObject<GameObjects::Checkpoint>(id);
		if (pCheckpoint == nullptr)
		{
			return;
		}

		const Vector3 axis = GetColumnAxis();
		const bool isAlongX = std::fabs(GetDirectionVector().x) > 0.5f;
		const float width = static_cast<float>(MAP_LANE_COUNT * MAP_CELL_SIZE);	//	列の幅
		const float toCenter = Dot(axis, m_columns[_column].center) - Dot(axis, _placed.startPos);	//	スタートのマスから列の中心までの横のずれ

		SRT srt = pCheckpoint->GetSRT();
		srt.pos = Vector3(_placed.startPos.x + axis.x * toCenter, _placed.startPos.y, _placed.startPos.z + axis.z * toCenter);
		srt.rot = Vector3(0.0f, 0.0f, 0.0f);	//	戻った後は+Z方向を向く(パターンは+Z向き)
		srt.scale = isAlongX ? Vector3(CHECKPOINT_DEPTH, CHECKPOINT_HEIGHT, width) : Vector3(width, CHECKPOINT_HEIGHT, CHECKPOINT_DEPTH);
		pCheckpoint->SetSRT(srt);
		pCheckpoint->SetRespawnPosition(_placed.startPos);

		_placed.objectIds.push_back(id);
		std::cout << "MapGenerator: 列" << _column << " パターン" << _number << " の先頭にチェックポイントを置きました" << std::endl;
	}

	/// <summary>
	/// 古いパターンを消す個数を設定する
	/// 0以下なら消さない。1以上で MIN_REMOVE_OLDEST_COUNT より小さいときは、プレイヤーの足元のパターンが消えないよう、その値に直す
	/// </summary>
	void MapGenerator::SetRemoveOldestCount(int _count, bool _isEnabled)
	{
		if (_count > 0 && _count < MIN_REMOVE_OLDEST_COUNT)
		{
			std::cout << "MapGenerator: RemoveOldestCount は " << MIN_REMOVE_OLDEST_COUNT << " 以上にします(指定: " << _count << ")" << std::endl;
			_count = MIN_REMOVE_OLDEST_COUNT;
		}
		m_removeOldestCount = _count;
		m_isRemoveOldestEnabled = _isEnabled;
	}

	/// <summary>
	/// 生成の設定CSV(Key,Value の2列。0行目は見出し)を読み込む
	///   RemoveOldestCount : 1列の残りのパターンがこの個数以上になったら、一番古いものを消す(0以下なら消さない)
	///   RemoveOldestEnabled : 1 で個数による削除を有効、0 で無効(個数は無視する。省略時は有効)
	///   OuterWall : 1 で外周の壁を置く、0 で置かない
	///   CourseLength : スタートとゴールの間に並べるパターンの数(負の値ならゴールを置かず、作り続ける)
	/// ファイルが無いときは、既定値のままにする
	/// </summary>
	void MapGenerator::LoadSettings()
	{
		m_removeOldestCount = DEFAULT_REMOVE_OLDEST_COUNT;
		m_isRemoveOldestEnabled = true;
		m_isOuterWallEnabled = true;
		m_courseLength = DEFAULT_COURSE_LENGTH;
		m_isAvoidRepeat = true;
		m_cameraHeightMin = 40.0f;
		m_cameraHeightMax = 110.0f;
		m_cameraLowHeightMin = 10.0f;
		m_cameraLowHeightMax = 20.0f;
		m_cameraLowRate = 0.35f;

		FileLoad::CSVReader csv;
		if (!csv.Load(SETTINGS_PATH))
		{
			std::cout << "MapGenerator: 設定CSVが無いため既定値を使います: " << SETTINGS_PATH << std::endl;
			return;
		}

		for (int rowNum = 1; rowNum < csv.RowCount(); rowNum++)
		{
			const std::vector<std::string>& row = csv.GetRow(rowNum);
			if (row.size() < 2)
			{
				continue;
			}

			if (row[0] == "RemoveOldestCount")
			{
				try
				{
					SetRemoveOldestCount(Convert::String::ToInt(row[1]), m_isRemoveOldestEnabled);	//	行の順番によらず、RemoveOldestEnabled の値を保つ
				}
				catch (...)
				{
					std::cout << "MapGenerator: RemoveOldestCount の値が数ではありません: " << row[1] << std::endl;
				}
			}

			if (row[0] == "RemoveOldestEnabled")
			{
				try
				{
					m_isRemoveOldestEnabled = Convert::String::ToInt(row[1]) != 0;
				}
				catch (...)
				{
					std::cout << "MapGenerator: RemoveOldestEnabled の値が数ではありません: " << row[1] << std::endl;
				}
			}

			//	カメラの高さの設定
			const std::pair<const char*, float*> cameraValues[] =
			{
				{ "CameraHeightMin", &m_cameraHeightMin }, { "CameraHeightMax", &m_cameraHeightMax },
				{ "CameraLowHeightMin", &m_cameraLowHeightMin }, { "CameraLowHeightMax", &m_cameraLowHeightMax },
				{ "CameraLowRate", &m_cameraLowRate },
			};
			for (const auto& [key, pValue] : cameraValues)
			{
				if (row[0] != key)
				{
					continue;
				}
				try
				{
					*pValue = (std::max)(Convert::String::ToFloat(row[1]), 0.0f);
				}
				catch (...)
				{
					std::cout << "MapGenerator: " << key << " の値が数ではありません: " << row[1] << std::endl;
				}
			}

			//	0 にすると、同じパターンが続けて出るようになる(直線を続けたいときに使う)
			if (row[0] == "AvoidRepeat")
			{
				try
				{
					m_isAvoidRepeat = Convert::String::ToInt(row[1]) != 0;
				}
				catch (...)
				{
					std::cout << "MapGenerator: AvoidRepeat の値が数ではありません: " << row[1] << std::endl;
				}
			}

			if (row[0] == "OuterWall")
			{
				try
				{
					m_isOuterWallEnabled = Convert::String::ToInt(row[1]) != 0;
				}
				catch (...)
				{
					std::cout << "MapGenerator: OuterWall の値が数ではありません: " << row[1] << std::endl;
				}
			}

			if (row[0] == "CourseLength")
			{
				try
				{
					m_courseLength = Convert::String::ToInt(row[1]);
				}
				catch (...)
				{
					std::cout << "MapGenerator: CourseLength の値が数ではありません: " << row[1] << std::endl;
				}
			}
		}
		std::cout << "MapGenerator: RemoveOldestCount = " << m_removeOldestCount << " (" << (IsRemoveOldestEnabled() ? "有効" : "無効") << "), OuterWall = " << (m_isOuterWallEnabled ? 1 : 0)
			<< ", CourseLength = " << m_courseLength << std::endl;
	}

	/// <summary>
	/// 列 _column の残りのパターンの数が、設定の個数(m_removeOldestCount)以上なら、その個数より少なくなるまで、一番古いパターンから順に消す
	/// </summary>
	/// <returns>1つでも消したら true</returns>
	bool MapGenerator::RemoveOldestPatterns(int _column)
	{
		Column& column = m_columns[_column];

		bool isRemoved = false;
		while (IsRemoveOldestEnabled() && static_cast<int>(column.placed.size()) - column.removedCount >= (std::max)(m_removeOldestCount, 1 + 1 + m_generateAheadCount + 1)
			&& CanRemovePattern(column, column.removedCount))	//	チェックポイントを通るまで保つ分は、個数を超えても残す
		{
			RemovePlacedObjects(column.placed[column.removedCount]);
			++column.removedCount;
			isRemoved = true;
		}
		return isRemoved;
	}

	/// <summary>
	/// 生成方向の位置 _forwardPos より前にあるパターンを、全ての列で消す
	/// 「前にある」= パターンのゴールのマスの先端が、_forwardPos に届かない。中間ポイントを含むパターン自身は、ゴールがその先にあるので消えない
	/// 列の中のパターンは、生成方向に順番に並んでいるので、古いものから順に調べて、届いたところで止める
	/// </summary>
	/// <returns>1つでも消したら true</returns>
	bool MapGenerator::RemovePatternsBefore(float _forwardPos)
	{
		const Vector3 dir = GetDirectionVector();
		const float halfCell = MAP_CELL_SIZE * 0.5f;

		bool isRemoved = false;
		for (Column& column : m_columns)
		{
			while (column.removedCount < static_cast<int>(column.placed.size())
				&& Dot(dir, column.placed[column.removedCount].goalPos) + halfCell < _forwardPos
				&& CanRemovePattern(column, column.removedCount))	//	中間ポイントでも、チェックポイントを通るまで保つ分は消さない
			{
				RemovePlacedObjects(column.placed[column.removedCount]);
				++column.removedCount;
				isRemoved = true;
			}
		}
		return isRemoved;
	}

	/// <summary>
	/// プレイヤーが、生成した中間ポイントに触れたかを調べる
	/// 触れていたら、その中間ポイントがあるパターンより前のパターンを、全ての列で消す
	/// </summary>
	/// <returns>消したら true</returns>
	bool MapGenerator::CheckMidPoints(const Vector3& _playerPos)
	{
		System::Collision::BoundingSphere playerCollision;
		playerCollision.center = _playerPos;
		playerCollision.radius = MIDPOINT_PLAYER_RADIUS;

		const Vector3 dir = GetDirectionVector();
		for (const Column& column : m_columns)
		{
			for (int i = column.removedCount; i < static_cast<int>(column.placed.size()); ++i)
			{
				for (const std::string& id : column.placed[i].midPointIds)
				{
					System::GameObject::GameObject* pMidPoint = m_pManager->GetGameObjectBase(id);
					if (pMidPoint == nullptr)
					{
						continue;
					}

					const SRT srt = pMidPoint->GetSRT();
					const System::Collision::BoundingBoxOBB midPointCollision =
						System::Collision::SetOBB(srt.rot, srt.pos, srt.scale.x, srt.scale.y, srt.scale.z);
					if (!System::Collision::CollisionSphereOBB(playerCollision, midPointCollision))
					{
						continue;
					}

					//	触れた。ここで消すと m_columns を書き換えるので、すぐに戻る
					return RemovePatternsBefore(Dot(dir, srt.pos));
				}
			}
		}
		return false;
	}

	/// <summary>
	/// プレイヤーがいるパターンの、m_generateAheadCount 個先までを生成する(0なら何も生成しない)
	/// 最初のパターンより手前(パターンを作る原点のマス目)にいるときは、番号 -1 として数える
	/// </summary>
	bool MapGenerator::Update(const Vector3& _playerPos)
	{
		//	先読みの数が0のシーン(パターン作成など)では、自動生成をしない
		if (m_pManager == nullptr || m_entries.empty() || m_generateAheadCount <= 0)
		{
			return false;
		}

		//	まだ何も生成していないときは、列を作り直す(Init後に SetOrigin された起点を反映するため)
		if (GetPlacedCount() == 0)
		{
			ResetColumns();
		}

		//	列ごとに独立して、プレイヤーがいるパターンの2つ先まで生成する
		//	中間ポイントに触れていたら、そのパターンより前を、全ての列で消す
		bool isChanged = CheckMidPoints(_playerPos);	//	生成または削除をしたか

		//	新しいチェックポイントを通ったら、保っていた古いパターンを消す
		if (m_isCheckpointAdvanced)
		{
			m_isCheckpointAdvanced = false;
			for (int c = 0; c < static_cast<int>(m_columns.size()); ++c)
			{
				isChanged = RemoveOldestPatterns(c) || isChanged;
			}
		}

		for (int c = 0; c < static_cast<int>(m_columns.size()); ++c)
		{
			const int current = FindCurrentIndex(c, _playerPos);
			const int needCount = current + 1 + m_generateAheadCount;
			while (static_cast<int>(m_columns[c].placed.size()) < needCount)
			{
				const int before = static_cast<int>(m_columns[c].placed.size());
				GenerateNext(c);
				if (static_cast<int>(m_columns[c].placed.size()) == before)
				{
					break;	//	生成できなかった(無限ループ防止)
				}
				isChanged = true;

				//	生成のたびに、一番古いパターンを消す(オブジェクトが増え続けて重くならないように)
				if (IsRemoveOldestEnabled())
				{
					RemoveOldestPatterns(c);
				}
			}
		}
		return isChanged;
	}
}
