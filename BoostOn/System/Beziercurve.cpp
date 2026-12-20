#include"System/Beziercurve.h"
#include <algorithm>

namespace System::Math
{
	/// <summary>
	/// 四つのVector3をセットするコンストラクタ
	/// </summary>
	/// <param name="_points">四つのVector3をarrayでまとめたもの</param>
	BezierCurve3::BezierCurve3(const std::array<Vector3, 4>& _points) :m_points(_points)
	{
	}

	/// <summary>
	/// 四つのVector3をセットする。
	/// </summary>
	/// <param name="_points">四つのVector3をarrayでまとめたもの</param>
	void BezierCurve3::SetPoints(const std::array<Vector3, 4>& _points)
	{
		m_points = _points;
	}

	/// <summary>
	/// 引数が、ベジェ曲線上のどこにいるかを返す
	/// 引数は0.0f~1.0fです。（中で強制的にクランプするぞ）
	/// </summary>
	/// <param name="_t">曲線上の位置を表すパラメータ。通常は 0.0（始点）から 1.0（終点）までの範囲で指定します。</param>
	/// <returns>指定したパラメータに対応する位置ベクトル（Vector3）を返します。</returns>
	Vector3 BezierCurve3::Evaluate(float _t) const
	{
		//	引数をクランプする
		float t = std::clamp(_t, 0.0f, 1.0f);

		float u = 1.0f - t;
		float u2 = u * u;
		float u3 = u2 * u;
		float t2 = t * t;
		float t3 = t2 * t;

		return
			m_points[0] * u3 +
			m_points[1] * (3.0f * u2 * t) +
			m_points[2] * (3.0f * u * t2) +
			m_points[3] * t3;
	}

}
