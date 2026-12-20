#pragma once
#include"System/SoundData.h"

/// <summary>
/// 効果音(SE)。1回だけ鳴らす。鳴っている途中でStart()すると、重ねて鳴る
/// GetSoundManager().AddSound<SE>(名前) で作り、Load() してから Start() する
/// </summary>
class SE : public SoundData
{
public:
	static constexpr size_t MAX_VOICES = 8;	//	同じ効果音を同時に重ねられる数

	//	最初から鳴らす。MAX_VOICES個がすべて鳴っているときは、一番前に鳴らしたものを止めて使う
	void Start() override;
};
