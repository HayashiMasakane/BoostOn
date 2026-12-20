#include "GameObject/StreetLight.h"
#include "System/MeshManager.h"
#include "System/Shader.h"

namespace GameObjects
{
	void StreetLight::OnInit()
	{
		//	モデルの読み込み(Playerクラスの読み込み方を参考)
		m_model3D.SetId("FBX_Streetlight");
		m_model3D.SetDirectoryFile("Asset/model/FBX_Streetlight.fbx", "Asset/model/");
		m_model3D.Init("FBX_Streetlight", "Asset/model/FBX_Streetlight.fbx", "Asset/model/");
	}

	void StreetLight::OnUninit()
	{

	}

	void StreetLight::OnUpdate(const std::uint64_t& _deltaTime)
	{

	}

	void StreetLight::OnDraw()
	{
		//	モデルを描画
		//	3D用シェーダーを毎回セットする(他のオブジェクトが別のシェーダーを残していても、街灯が正しく描かれるように)
		if (Shader* pShader = ShaderManager::Get<Shader>("Shader3D"))
		{
			pShader->SetGPU();
		}
		m_model3D.Draw(GetSRT().GetMatrix());
	}

	std::string StreetLight::GetTypeName() const
	{
		return "StreetLight";
	}

}
