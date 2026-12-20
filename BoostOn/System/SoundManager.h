#pragma once
#include<xaudio2.h>
#include<memory>
#include<string>
#include<type_traits>
#include<unordered_map>
#include"System/SoundData.h"
#include"System/BGM.h"
#include"System/SE.h"

/// <summary>
/// 他のマネージャー(EffectManagerなど)と同じ形で、SoundDataを継承する音声(BGM / SE)をまとめて管理するマネージャー
/// 音声の生成・所有・削除を担当し、全ての音声の所有権を持つ
/// </summary>
class SoundManager
{
private:
	IXAudio2* m_pXAudio2 = nullptr;
	IXAudio2MasteringVoice* m_pMasteringVoice = nullptr;

	//	名前で管理する音声(AddSoundで追加)
	std::unordered_map<std::string, std::unique_ptr<SoundData>> m_soundMap;

public:
	HRESULT Init();
	void Uninit();

	//	音声を追加する。同じ名前が既にあれば追加せず、既存のものを_Tで取得して返す
	template<typename _T>
	_T* AddSound(const std::string& _soundName);

	//	保持している音声を_Tでキャストして取得する
	template<typename _T>
	_T* GetSound(const std::string& _soundName);

	//	指定した名前の音声を止めて削除する(存在しなければ何もしない)
	void RemoveSound(const std::string& _soundName);
};

/// <summary>
/// 音声を追加する。追加した後に Load() でファイルを読み込む
/// </summary>
/// <typeparam name="_T">追加する派生クラス(BGM / SE)</typeparam>
/// <param name="_soundName">_Tに付ける名前</param>
/// <returns>追加した音声。同じ名前が別の型で使われている場合はnullptr</returns>
template<typename _T>
inline _T* SoundManager::AddSound(const std::string& _soundName)
{
	static_assert(std::is_base_of_v<SoundData, _T>, "AddSound()に指定できるのは、SoundDataを継承した型だけです");

	if (m_soundMap.contains(_soundName))
	{
		return GetSound<_T>(_soundName);
	}

	auto sound = std::make_unique<_T>();
	static_cast<SoundData*>(sound.get())->m_pXAudio2 = m_pXAudio2;
	m_soundMap[_soundName] = std::move(sound);

	return GetSound<_T>(_soundName);
}

/// <summary>
/// 保持している音声を_Tでキャストして取得する
/// </summary>
/// <typeparam name="_T">取得したい派生クラス</typeparam>
/// <param name="_soundName">取得したい音声の名前</param>
/// <returns>見つからない、または_Tでキャストできない場合はnullptr</returns>
template<typename _T>
inline _T* SoundManager::GetSound(const std::string& _soundName)
{
	if (!m_soundMap.contains(_soundName))
	{
		return nullptr;
	}

	return dynamic_cast<_T*>(m_soundMap[_soundName].get());
}
