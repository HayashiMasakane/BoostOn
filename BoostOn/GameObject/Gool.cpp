#include "Gool.h"
#include "System/BoxDrawer.h"
#include"System/SceneManager.h"

namespace GameObjects
{

	void Gool::OnInit()
	{
		SRT srt;
		srt.pos.z += 400.0f;

		srt.scale = Vector3(100.0f, 100.0f, 100.0f);
		SetSRT(srt);
	}

	void Gool::OnUninit()
	{

	}
	void Gool::OnUpdate(const std::uint64_t& _deltaTime)
	{



	}
	void Gool::OnDraw()
	{
		//	Yellow, so a flat goal line is visible on the dark road
		m_cube.Draw(GetSRT().GetMatrix(), Color(1.0f, 0.85f, 0.2f, 1.0f));

	}

	void Gool::OnDebugDraw()
	{
		//	Collision shape (red wireframe)
		BoxDrawerDrawCollision(GetSRT().GetMatrix());
	}

	std::string Gool::GetTypeName() const
	{
		return "Gool";
	}


}




