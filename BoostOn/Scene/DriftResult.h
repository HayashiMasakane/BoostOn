#pragma once
#include <array>

namespace Scenes
{
	/// <summary>
	/// 1回の走行の「ドリフトを解除したときの、壁との距離」の記録
	/// GameStage01 が書き込み、ResultPanel(ゲーム画面に重ねる表示)が読んで表示する
	///
	/// 距離は、車の当たり判定の球の表面から、一番近い壁の表面までの水平方向の長さ(触れていれば0)
	/// </summary>
	class DriftResult
	{
	public:
		//	壁との距離の範囲
		enum class Range
		{
			Near,		//	近い: NEAR_LIMIT 未満
			Middle,		//	中間: NEAR_LIMIT 以上、FAR_LIMIT 未満
			Far,		//	遠い: FAR_LIMIT 以上(近くに壁が無いときも含む)
		};
		static constexpr int RANGE_COUNT = 3;

		//	範囲の境目(調整するときは、ここを書き換える。リザルトの表示にも反映される)
		static constexpr float NEAR_LIMIT = 10.0f;
		static constexpr float FAR_LIMIT = 25.0f;

	private:
		std::array<int, RANGE_COUNT> m_counts{};		//	範囲ごとの解除回数
		std::array<float, RANGE_COUNT> m_speedSums{};	//	範囲ごとの、解除する直前の速さの合計(平均を出すため)

	public:
		static DriftResult& GetLast()
		{
			static DriftResult instance;
			return instance;
		}

		static Range ToRange(float _distance)
		{
			if (_distance < NEAR_LIMIT)
			{
				return Range::Near;
			}
			return (_distance < FAR_LIMIT) ? Range::Middle : Range::Far;
		}

		void Reset()
		{
			m_counts.fill(0);
			m_speedSums.fill(0.0f);
		}

		//	解除1回分を記録する
		void Add(float _distance, float _speed)
		{
			const int index = static_cast<int>(ToRange(_distance));
			m_counts[index]++;
			m_speedSums[index] += _speed;
		}

		int GetCount(Range _range) const { return m_counts[static_cast<int>(_range)]; }

		int GetTotalCount() const { return m_counts[0] + m_counts[1] + m_counts[2]; }

		//	その範囲で解除したときの速さの平均(記録が無ければ0)
		float GetAverageSpeed(Range _range) const
		{
			const int index = static_cast<int>(_range);
			return (m_counts[index] > 0) ? m_speedSums[index] / static_cast<float>(m_counts[index]) : 0.0f;
		}
	};
}
