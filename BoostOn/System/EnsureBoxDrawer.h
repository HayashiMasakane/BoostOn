#pragma once

/**
 * @file EnsureBoxDrawer.h
 * @brief BoxDrawerDraw / BoxDrawerDrawUnlit を使う前に、箱の描画の初期化を済ませるための関数
 *
 * BoxDrawerInit() は、Shape3D(Cube・Cylinder・Tunnelなど)が最初に作られたときにだけ呼ばれる。
 * そのため、Shape3Dを1つも持たないシーンでBoxDrawerDraw系を呼ぶと、未初期化のまま描画してクラッシュする。
 * 該当するシーンは、描く前に1回 EnsureBoxDrawerInitialized() を呼ぶ(何度呼んでもよい)。
 */

#include "System/Shape3D.h"

namespace System
{
	namespace Detail
	{
		//	Shape3Dの最初の生成で行われる初期化(BoxDrawerInit など)を起こすためだけの、何も描かない図形
		struct BoxDrawerInitializer : public Shape3D
		{
			void Draw(SRT, Color) override {}
			void Draw(Matrix4x4, Color) override {}
			void SetScale(float, float, float) override {}
		};
	}

	inline void EnsureBoxDrawerInitialized()
	{
		static Detail::BoxDrawerInitializer s_initializer;
		(void)s_initializer;
	}
}
