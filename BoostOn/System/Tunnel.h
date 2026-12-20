#pragma once
#include"System/Shape3D.h"


namespace System
{
	namespace Primitive
	{
		/// <summary>
		/// トンネル（内側から見る、上下のフタが無い円柱）を描画するクラス。
		/// 車がこの中を通り抜けることを想定している。
		/// </summary>
		class Tunnel : public Shape3D
		{
		private:
			float m_radius = 1.0f;	//	半径
			float m_height = 1.0f;	//	長さ（奥行き）

		public:
			Tunnel() = default;
			Tunnel(float _radius, float _height);

			void Draw(SRT srt, Color col) override;
			void Draw(Matrix4x4 mtx, Color col) override;

			void SetScale(float radius, float height, float depth = 0) override;
			float GetRadius() const;
			float GetHeight() const;
		};

	}
}
