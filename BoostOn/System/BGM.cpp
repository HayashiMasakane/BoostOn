#include"System/BGM.h"

void BGM::Start()
{
	DestroyVoices();

	if (IXAudio2SourceVoice* pVoice = CreateVoice())
	{
		PlayVoice(pVoice, m_loop ? XAUDIO2_LOOP_INFINITE : 0);
	}
}
