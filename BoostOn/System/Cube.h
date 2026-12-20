#pragma once
#include"System/Shape3D.h"


namespace System
{
	namespace Primitive
	{
		class Cube :public Shape3D
		{
		private:
			float m_width = 1.0f;
			float m_height = 1.0f;
			float m_depth = 1.0f;
		public:
			Cube() = default;
			Cube(float w, float h, float d) : m_width(w), m_height(h), m_depth(d) {}

			void Draw(SRT srt, Color col) override;

			void Draw(Matrix4x4 mtx, Color col);

			void SetScale(float width, float height, float depth) override {
				m_width = width;
				m_height = height;
				m_depth = depth;
			}

		};
	}
}



