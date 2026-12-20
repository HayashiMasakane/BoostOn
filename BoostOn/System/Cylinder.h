#pragma once
#include"System/Shape3D.h"


namespace System
{
	namespace Primitive
	{
		/// <summary>
		/// ‰~’Œ‚ğ•`‰æ‚·‚éƒNƒ‰ƒX
		/// </summary>
		class Cylinder : public Shape3D
		{
		private:
			float m_radius;	//	”¼Œa
			float m_height;	//	‚‚³
		public:
			Cylinder() = default;
			Cylinder(float _r, float _h);

			void Draw(SRT srt, Color col) override;
			void Draw(Matrix4x4 mtx, Color col) override;

			void SetScale(float radius, float height, float depth = 0) override;
			float GetRadius() const;
			float GetHeight() const;
		};

	}
}
