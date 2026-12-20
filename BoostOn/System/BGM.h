#pragma once
#include"System/SoundData.h"

/// <summary>
/// 曲(BGM)。同時に鳴るのは1つで、既定ではくり返し再生する
/// GetSoundManager().AddSound<BGM>(名前) で作り、Load() してから Start() する
/// </summary>
class BGM : public SoundData
{
private:
	bool m_loop = true;

public:
	//	くり返すかどうか。次のStart()から反映される
	void SetLoop(bool _loop) { m_loop = _loop; }
	bool GetLoop() const { return m_loop; }

	//	曲の最初から鳴らす(鳴っている途中なら、最初に戻る)
	void Start() override;
};
