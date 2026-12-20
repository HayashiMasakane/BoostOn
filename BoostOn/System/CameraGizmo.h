#pragma once
#include"System/CommonTypes.h"

namespace System
{
	namespace Debug
	{
		//	カメラの形をした目印(本体の四角 + 前へ広がる三角錐の枠)
		//	Cameraのメンバ変数として持たせて使う部品。位置・向き・画角を持ち、Draw()でその姿勢のカメラの形を描く
		//	使えるプリミティブが直方体だけなので、枠は細い直方体を線の代わりに並べて作っている
		class CameraGizmo
		{
		private:
			Vector3 m_eye = Vector3(0.0f, 0.0f, 0.0f);		//	カメラ位置(レンズの位置。本体はこの後ろ側に描く)
			Vector3 m_lookat = Vector3(0.0f, 0.0f, 1.0f);	//	注視点(向きを決めるのに使う)
			Vector3 m_up = Vector3(0.0f, 1.0f, 0.0f);		//	上方向
			float m_fovDeg = 45.0f;							//	縦の視野角(度)。三角錐の開き具合に使う
			float m_aspect = 16.0f / 9.0f;					//	アスペクト比(幅/高さ)
			Color m_color = Color(0.0f, 1.0f, 0.0f, 1.0f);	//	色

		public:
			//	描くカメラの姿勢を設定する
			void SetPose(const Vector3& _eye, const Vector3& _lookat, const Vector3& _up, float _fovDeg, float _aspect)
			{
				m_eye = _eye;
				m_lookat = _lookat;
				m_up = _up;
				m_fovDeg = _fovDeg;
				m_aspect = _aspect;
			}

			void SetColor(const Color& _color) { m_color = _color; }

			//	設定した姿勢のカメラの形を描く
			void Draw() const;
		};
	}
}
