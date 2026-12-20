#include"System/SoundData.h"
#include<algorithm>
#include<cstdint>
#include<cstring>
#include<filesystem>
#include<fstream>
#include<iostream>
#include<mfapi.h>
#include<mfidl.h>
#include<mfreadwrite.h>
#include<wrl/client.h>

//	mp3などの圧縮音声の展開に使う、Windowsの機能(Media Foundation)
#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")

namespace
{
	using Microsoft::WRL::ComPtr;

	/// <summary>
	/// 音声ファイルの最初の音声を、非圧縮(PCM)に展開しながら全部読む
	/// </summary>
	bool ReadAsPcm(const std::wstring& _path, WAVEFORMATEXTENSIBLE& _format, std::vector<BYTE>& _data)
	{
		ComPtr<IMFSourceReader> reader;
		if (FAILED(MFCreateSourceReaderFromURL(_path.c_str(), nullptr, &reader)))
		{
			return false;
		}

		//	最初の音声だけを読む
		const DWORD stream = static_cast<DWORD>(MF_SOURCE_READER_FIRST_AUDIO_STREAM);
		reader->SetStreamSelection(static_cast<DWORD>(MF_SOURCE_READER_ALL_STREAMS), FALSE);
		if (FAILED(reader->SetStreamSelection(stream, TRUE)))
		{
			return false;
		}

		//	「PCMで受け取りたい」と指定すると、展開(デコード)はMedia Foundationがしてくれる
		ComPtr<IMFMediaType> request;
		if (FAILED(MFCreateMediaType(&request)) ||
			FAILED(request->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio)) ||
			FAILED(request->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM)) ||
			FAILED(reader->SetCurrentMediaType(stream, nullptr, request.Get())))
		{
			return false;
		}

		//	実際に受け取る形式(周波数やチャンネル数)を調べる
		ComPtr<IMFMediaType> actual;
		WAVEFORMATEX* pFormat = nullptr;
		UINT32 formatSize = 0;
		if (FAILED(reader->GetCurrentMediaType(stream, &actual)) ||
			FAILED(MFCreateWaveFormatExFromMFMediaType(actual.Get(), &pFormat, &formatSize)))
		{
			return false;
		}
		std::memcpy(&_format, pFormat, (std::min)(static_cast<size_t>(formatSize), sizeof(_format)));
		CoTaskMemFree(pFormat);

		//	少しずつ届く波形を、終わりまでつなげる
		while (true)
		{
			DWORD flags = 0;
			ComPtr<IMFSample> sample;
			if (FAILED(reader->ReadSample(stream, 0, nullptr, &flags, nullptr, &sample)) ||
				(flags & (MF_SOURCE_READERF_ERROR | MF_SOURCE_READERF_CURRENTMEDIATYPECHANGED)))
			{
				return false;
			}
			if (flags & MF_SOURCE_READERF_ENDOFSTREAM)
			{
				break;
			}
			if (!sample)
			{
				continue;
			}

			ComPtr<IMFMediaBuffer> buffer;
			BYTE* pBytes = nullptr;
			DWORD length = 0;
			if (FAILED(sample->ConvertToContiguousBuffer(&buffer)) ||
				FAILED(buffer->Lock(&pBytes, nullptr, &length)))
			{
				return false;
			}
			_data.insert(_data.end(), pBytes, pBytes + length);
			buffer->Unlock();

			if (_data.size() > XAUDIO2_MAX_BUFFER_BYTES)
			{
				return false;	//	XAudio2が1回で扱える大きさを超える
			}
		}

		return !_data.empty();
	}

	/// <summary>
	/// mp3などをMedia Foundationで読む。使う間だけ開始して、終わったら終了する
	/// (COMは、ゲーム全体で1回だけ GameInit で開始している)
	/// </summary>
	bool LoadCompressed(const std::string& _path, WAVEFORMATEXTENSIBLE& _format, std::vector<BYTE>& _data)
	{
		if (FAILED(MFStartup(MF_VERSION, MFSTARTUP_LITE)))
		{
			return false;
		}

		//	ReadAsPcm()の中で作った部品は、この呼び出しが終わった時点で全部手放されている
		const bool result = ReadAsPcm(std::filesystem::absolute(_path).wstring(), _format, _data);

		MFShutdown();
		return result;
	}

	/// <summary>
	/// WAVファイル(RIFF形式)を読む。「fmt 」(形式)と「data」(波形)の2つのまとまりを探す
	/// </summary>
	bool ReadWave(std::ifstream& _file, std::uint32_t _riffSize, WAVEFORMATEXTENSIBLE& _format, std::vector<BYTE>& _data)
	{
		bool hasFormat = false;

		char chunkId[4]{};
		std::uint32_t chunkSize = 0;
		while (_file.read(chunkId, 4) && _file.read(reinterpret_cast<char*>(&chunkSize), 4))
		{
			if (chunkSize > _riffSize)
			{
				break;	//	大きさがファイル全体より大きいのは、壊れたファイル
			}

			//	次のまとまりの位置(大きさが奇数のときは、1バイトの詰め物がある)
			const std::streampos next = _file.tellg() + static_cast<std::streamoff>(chunkSize + (chunkSize & 1));

			if (std::memcmp(chunkId, "fmt ", 4) == 0)
			{
				_file.read(reinterpret_cast<char*>(&_format), (std::min)(static_cast<size_t>(chunkSize), sizeof(_format)));
				hasFormat = _file.good();
			}
			else if (std::memcmp(chunkId, "data", 4) == 0)
			{
				_data.resize(chunkSize);
				if (!_file.read(reinterpret_cast<char*>(_data.data()), chunkSize))
				{
					_data.clear();
				}
			}

			if (hasFormat && !_data.empty())
			{
				return true;
			}

			_file.seekg(next);
		}

		return false;
	}
}

SoundData::~SoundData()
{
	Uninit();
}

/// <summary>
/// 音声ファイルを読み込む。WAVは自分で読み、それ以外(mp3など)はWindowsの機能で展開して読む
/// 全部をメモリに展開するので、長い曲ほど読み込みに時間とメモリがかかる
/// </summary>
/// <param name="_soundPath">音声のファイルパス</param>
/// <returns>読み込めたらtrue</returns>
bool SoundData::Load(const std::string& _soundPath)
{
	//	読み込み直しのときは、前の音声を先に手放す
	Uninit();

	std::ifstream file(_soundPath, std::ios::binary);
	if (!file)
	{
		std::cout << "音声ファイルを開けません: " << _soundPath << std::endl;
		return false;
	}

	//	先頭の目印で、WAVかどうかを見分ける
	char riffId[4]{};
	char waveId[4]{};
	std::uint32_t riffSize = 0;
	file.read(riffId, 4);
	file.read(reinterpret_cast<char*>(&riffSize), 4);
	file.read(waveId, 4);
	const bool isWave = file && std::memcmp(riffId, "RIFF", 4) == 0 && std::memcmp(waveId, "WAVE", 4) == 0;

	WAVEFORMATEXTENSIBLE format{};
	std::vector<BYTE> data;
	const bool loaded = isWave
		? ReadWave(file, riffSize, format, data)
		: LoadCompressed(_soundPath, format, data);

	if (!loaded)
	{
		std::cout << "音声ファイルを読み込めません: " << _soundPath << std::endl;
		return false;
	}

	m_wfx = format;
	m_data = std::move(data);
	return true;
}

/// <summary>
/// 終了処理
/// </summary>
void SoundData::Uninit()
{
	//	ソースボイスは波形データを参照しているので、先に削除する
	DestroyVoices();
	m_data.clear();
	m_wfx = {};
}

IXAudio2SourceVoice* SoundData::CreateVoice()
{
	if (m_pXAudio2 == nullptr || !IsLoaded())
	{
		return nullptr;
	}

	IXAudio2SourceVoice* pVoice = nullptr;
	if (FAILED(m_pXAudio2->CreateSourceVoice(&pVoice, &m_wfx.Format)))
	{
		return nullptr;
	}

	m_voices.push_back(pVoice);
	return pVoice;
}

void SoundData::PlayVoice(IXAudio2SourceVoice* _voice, UINT32 _loopCount)
{
	XAUDIO2_BUFFER buffer{};
	buffer.AudioBytes = static_cast<UINT32>(m_data.size());
	buffer.pAudioData = m_data.data();
	buffer.Flags = XAUDIO2_END_OF_STREAM;
	buffer.LoopCount = _loopCount;

	if (SUCCEEDED(_voice->SubmitSourceBuffer(&buffer)))	//	ボイスキューに音声を追加
	{
		_voice->Start(0);
	}
}

void SoundData::DestroyVoices()
{
	for (IXAudio2SourceVoice* pVoice : m_voices)
	{
		pVoice->DestroyVoice();	//	オーディオグラフからソースボイスを削除(再生中でも止まる)
	}
	m_voices.clear();
}

/// <summary>
/// 音声の一時停止処理
/// </summary>
void SoundData::Stop()
{
	for (IXAudio2SourceVoice* pVoice : m_voices)
	{
		pVoice->Stop(0);
	}
}

/// <summary>
/// 音声を再開する
/// </summary>
void SoundData::Resume()
{
	for (IXAudio2SourceVoice* pVoice : m_voices)
	{
		pVoice->Start(0);
	}
}
