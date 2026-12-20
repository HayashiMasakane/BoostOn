#include "System/GameObject.h"
#include "System/imgui/imgui.h"
#include <algorithm>

namespace System::GameObject
{
	/// <summary>
	/// �I�u�W�F�N�g�̏������h���I�u�W�F�N�g�̏����������
	/// </summary>
	void GameObject::Init()
	{
		OnInit();
	}
	/// <summary>
	/// �I�u�W�F�N�g�̏I�������h���I�u�W�F�N�g�̏I�����������
	/// </summary>
	void GameObject::Uninit()
	{
		OnUninit();
	}

	/// <summary>
	/// �I�u�W�F�N�g�̍X�V�B�h���I�u�W�F�N�g�̍X�V�����
	/// </summary>
	void GameObject::Update(const std::uint64_t& _deltaTime)
	{
		OnUpdate(_deltaTime);
	}

	/// <summary>
	/// �I�u�W�F�N�g�̕`��B�h���I�u�W�F�N�g�̕`������
	/// </summary>
	void GameObject::Draw()
	{
		OnDraw();
	}



		void GameObject::SetDebugUI(const std::string& _name, std::function<void()> _draw)
		{
			auto it = std::find_if(m_debugUIs.begin(), m_debugUIs.end(),
				[&_name](const auto& entry) { return entry.first == _name; });

			if (!_draw)
			{
				if (it != m_debugUIs.end())
				{
					m_debugUIs.erase(it);
				}
				return;
			}

			if (it != m_debugUIs.end())
			{
				it->second = std::move(_draw);
			}
			else
			{
				m_debugUIs.emplace_back(_name, std::move(_draw));
			}
		}

		void GameObject::DebugDrawRegisteredUI()
		{
			//	毎回登録し直すので、持ち物が変わったり外れたりしても、今の状態が出る
			m_debugUIs.clear();
			GetDebugUIs();

			for (auto& entry : m_debugUIs)
			{
				//	ボタンやスライダーの名前が同じでも混ざらないよう、項目ごとにIDを分ける
				ImGui::PushID(entry.first.c_str());
				if (ImGui::CollapsingHeader(entry.first.c_str()))
				{
					entry.second();
				}
				ImGui::PopID();
			}
		}

	/// <summary>
	/// 当たり判定を追加する。オブジェクトが壊れるときに一緒に解除される
	/// </summary>
	Collision::Collider* GameObject::AddCollider(Collision::ColliderShape _shape, bool _isMovable)
	{
		m_colliders.push_back(std::make_unique<Collision::Collider>(m_srt, _shape, _isMovable));
		m_colliders.back()->SetEnabled(!m_isNoCollision);
		return m_colliders.back().get();
	}

	/// <summary>
	/// 持っている当たり判定の、戻す量の合計
	/// </summary>
	Vector3 GameObject::GetPushBack() const
	{
		Vector3 push(0.0f, 0.0f, 0.0f);
		for (const auto& collider : m_colliders)
		{
			push += collider->GetPush();
		}
		return push;
	}

	/// <summary>
	/// 自身は当たり判定を持たないかを設定する。持っている当たり判定にも反映する
	/// </summary>
	void GameObject::SetNoCollision(bool _isNoCollision)
	{
		m_isNoCollision = _isNoCollision;
		for (auto& collider : m_colliders)
		{
			collider->SetEnabled(!_isNoCollision);
		}
	}

	void GameObject::SetSRT(SRT _srt)
	{
		m_srt = _srt;
	}

	SRT GameObject::GetSRT()
	{
		return m_srt;
	}


}