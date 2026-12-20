#pragma once
#include<Windows.h>
#include<xaudio2.h>
#include<string>
#include<vector>

/// <summary>
/// 音声1つ分の基底クラス。音声ファイルの読み込み、再生用の部品(ソースボイス)の所有と解放を担当する
/// 鳴らし方(Start)は派生クラス(BGM / SE)が決める
/// SoundManagerのAddSound()で作ることで使える
/// </summary>
class SoundData
{
private:
	friend class SoundManager;

	IXAudio2* m_pXAudio2 = nullptr;	//	サウンドマネージャーのXAudio2を参照する(所有はしない)
	WAVEFORMATEXTENSIBLE m_wfx{};	//	波形の形式
	std::vector<BYTE> m_data;		//	音声の波形データ

protected:
	std::vector<IXAudio2SourceVoice*> m_voices;	//	このクラスが作ったソースボイス

	//	ソースボイスを1つ作ってm_voicesの最後に加える。読み込み前や失敗したときはnullptr
	IXAudio2SourceVoice* CreateVoice();

	//	_voiceで、音声の最初から再生する。_loopCountはXAudio2のくり返し回数(0なら1回だけ)
	void PlayVoice(IXAudio2SourceVoice* _voice, UINT32 _loopCount);

	//	全部のソースボイスを止めて削除する
	void DestroyVoices();

public:
	SoundData() = default;
	virtual ~SoundData();

	SoundData(const SoundData&) = delete;
	SoundData& operator=(const SoundData&) = delete;

	//	音声ファイル(WAV、mp3など)を読み込む。失敗したらfalse
	bool Load(const std::string& _soundPath);

	//	再生を止めて、読み込んだ音声を手放す
	void Uninit();

	bool IsLoaded() const { return !m_data.empty(); }

	virtual void Start() = 0;	//	音声の最初から鳴らす
	void Stop();				//	一時停止
	void Resume();				//	一時停止した所から再開
};
