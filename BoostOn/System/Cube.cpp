#include "System/Cube.h"
#include "System/BoxDrawer.h"

namespace System::Primitive
{

	void Cube::Draw(SRT srt, Color col)
	{
		srt.scale = Vector3(m_width, m_height, m_depth);
		BoxDrawerDraw(srt, col);
	}

	void Cube::Draw(Matrix4x4 mtx, Color col)
	{
		Matrix4x4 scale = Matrix4x4::CreateScale(m_width, m_height, m_depth);
		mtx = scale * mtx;
		BoxDrawerDraw(mtx, col);
	}

}