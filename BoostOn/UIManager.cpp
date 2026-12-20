#include "UIManager.h"
#include "System/Renderer.h"
#include <iostream>

namespace System::UI
{
	/// <summary>
	/// インスタンスを取得
	/// </summary>
	UIManager& UIManager::GetInstance()
	{
		static UIManager instance;
		return instance;
	}

	/// <summary>
	/// デストラクタ
	/// 通常は先に Uninit() が呼ばれている。呼ばれていなかったときのために、持っているUIがあれば、ここでも Uninit() を呼ぶ
	/// </summary>
	UIManager::~UIManager()
	{
		if (!m_uiMap.empty())
		{
			std::cout << "UIManager: Uninit()されないまま壊れるので、残っているUIを後始末します(" << m_uiMap.size() << "個)" << std::endl;
			Uninit();
		}
	}

	void UIManager::Init()
	{

	}

	void UIManager::Uninit()
	{
		//	持っているUIの数を、前後で数える(終了後に0でなければ、消し残している)
		std::cout << "UIManager終了処理開始(持っているUI: " << m_uiMap.size() << "個)" << std::endl;

		for (auto& ui : m_uiMap)
		{
			ui.second->Uninit();
		}
		m_uiMap.clear();

		std::cout << "UIManager終了処理完了(残っているUI: " << m_uiMap.size() << "個)" << std::endl;
	}

	void UIManager::Update(const std::uint64_t _deltaTime)
	{
		for (auto& ui : m_uiMap)
		{
			ui.second->Update(_deltaTime);
		}
	}

	void UIManager::Draw()
	{
		if (m_uiMap.empty())
		{
			return;
		}

		//	UIは深度を使わず、描いた順に重ねる
		Renderer::SetDepthEnable(false);
		Renderer::SetBlendState(BS_ALPHABLEND);
		Renderer::SetWorldViewProjection2D();

		for (auto& ui : m_uiMap)
		{
			ui.second->Draw();
		}

		//	3D用の状態に戻す
		Renderer::SetBlendState(BS_ALPHABLEND);
		Renderer::SetDepthEnable(true);
	}

	/// <summary>
	/// 指定した名前のUIを終了処理してから削除する(存在しなければ何もしない)
	/// </summary>
	/// <param name="_uiName">削除したいUI名</param>
	void UIManager::RemoveUI(const std::string& _uiName)
	{
		//	もし引数のUIがないならはじく
		auto it = m_uiMap.find(_uiName);
		if (it == m_uiMap.end())
		{
			return;
		}

		//	UIの削除処理
		it->second->Uninit();
		m_uiMap.erase(it);
	}
}
