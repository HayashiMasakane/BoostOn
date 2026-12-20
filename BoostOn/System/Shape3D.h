#pragma once
#include"System/CommonTypes.h"
#include"System/Transform.h"


class Shape3D
{
protected:
	static bool m_first;	//	‰Šú‰»ƒtƒ‰ƒO
public:
	Shape3D();
	virtual ~Shape3D();

	virtual void Draw(SRT srt, Color col) = 0;
	virtual void Draw(Matrix4x4 mtx, Color col) = 0;
	virtual void SetScale(float radius, float height, float depth) = 0;

};