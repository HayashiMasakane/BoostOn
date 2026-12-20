#include"System/SoundManager.h"
#include<iostream>

/// <summary>
///	XAudio2の初期化をする
/// </summary>
HRESULT SoundManager::Init()
{
	HRESULT hr;


	//	COMの開始と終了は、ここでは行わない(GameInit / GameUninit で、ゲーム全体で1回だけ行う)
	//	この関数は、シーンを読み込む別スレッドから呼ばれるため

	/**** Create XAudio2 ****/
	hr = XAudio2Create(&m_pXAudio2, 0);		// 第二引数は､動作フラグ デバッグモードの指定(現在は未使用なので0にする)
	if (FAILED(hr))
	{
		return -1;
	}

	/**** Create Mastering Voice ****/
	hr = m_pXAudio2->CreateMasteringVoice(&m_pMasteringVoice);			// 今回はＰＣのデフォルト設定に任せている
	if (FAILED(hr))
	{
		if (m_pXAudio2)	m_pXAudio2->Release();
		m_pXAudio2 = nullptr;	//	終了処理で、もう一度手放さないようにする
		return -1;
	}

	return hr;
}


/// <summary>
/// 終了処理
/// 所持している音声とXAudio2を開放
/// </summary>
void SoundManager::Uninit()
{
	std::cout << "SoundManagerの終了処理" << std::endl;

	//	音声(ソースボイス)は、XAudio2より先に解放する
	m_soundMap.clear();

	if (m_pMasteringVoice)
	{
		m_pMasteringVoice->DestroyVoice();
		m_pMasteringVoice = nullptr;
	}

	if (m_pXAudio2)
	{
		m_pXAudio2->Release();
		m_pXAudio2 = nullptr;
	}
}

void SoundManager::RemoveSound(const std::string& _soundName)
{
	m_soundMap.erase(_soundName);
}
