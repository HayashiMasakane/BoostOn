#pragma once
#include"System/CommonTypes.h"
#include"System/Transform.h"


void CylinderDrawerInit();
void CylinderDrawerDraw(
	float radius, float height,
	Color col, float posx, float posy, float posz);
void CylinderDrawerDraw(SRT rts, Color col);
void CylinderDrawerDraw(Matrix4x4 mtx, Color col);
