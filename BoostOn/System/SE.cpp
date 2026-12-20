#include"System/SE.h"
#include<algorithm>

void SE::Start()
{
	//	m_voicesは、鳴らした順に並べる(先頭が一番古い)

	//	鳴り終わったソースボイスがあれば、使い回す
	for (auto it = m_voices.begin(); it != m_voices.end(); ++it)
	{
		XAUDIO2_VOICE_STATE state{};
		(*it)->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if (state.BuffersQueued == 0)
		{
			IXAudio2SourceVoice* pVoice = *it;
			std::rotate(it, it + 1, m_voices.end());	//	一番新しい扱いにする
			PlayVoice(pVoice, 0);
			return;
		}
	}

	//	上限まで鳴っていたら、一番古いものを削除して空ける
	if (m_voices.size() >= MAX_VOICES)
	{
		m_voices.front()->DestroyVoice();
		m_voices.erase(m_voices.begin());
	}

	if (IXAudio2SourceVoice* pVoice = CreateVoice())
	{
		PlayVoice(pVoice, 0);
	}
}
