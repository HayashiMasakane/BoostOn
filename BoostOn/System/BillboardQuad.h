#pragma once

/**
 * @file BillboardQuad.h
 * @brief カメラの方を向く板ポリゴン1枚を、色・大きさ・回転を変えて何度も描くBillboardQuadクラスの宣言
 */

#include <vector>
#include "CommonTypes.h"
#include "System/Shader.h"
#include "System/Material.h"
#include "System/Texture.h"
#include "System/VertexBuffer.h"
#include "System/IndexBuffer.h"

class Camera;

namespace System
{
	namespace Effect
	{
		/**
		 * @class BillboardQuad
		 * @brief 中心が原点の1x1の板ポリゴン・シェーダー・マテリアル・テクスチャをまとめて持ち、板を1枚ずつ描くクラス
		 *
		 * EngineFlareやGroundDustのように、同じ板をたくさん描くエフェクトが共通で使う。
		 * 使い方は、SetTexturePixels()でテクスチャを作り、描く前にBegin()を1回呼び、Draw()を必要な回数呼ぶ。
		 * 丸い板ではなく光の線のように細長く描きたいときは、Draw()の代わりにDrawStretched()を使う。
		 * 合成方法(加算合成/アルファブレンド)や深度の設定は、EffectManagerが描画前に行う。
		 */
		class BillboardQuad
		{
		private:
			Shader m_shader;
			Material m_material;
			Texture m_texture;
			VertexBuffer<VERTEX_3D> m_vertexBuffer;
			IndexBuffer m_indexBuffer;

		private:
			void SetDiffuse(const Color& _color);

		public:
			BillboardQuad();

			//	ビュー行列の回転部分の逆(転置)を返す。板の回転にこれを掛けると、板が常にカメラの方を向く
			static Matrix4x4 CreateBillboardMatrix(const Camera& _camera);

			//	RGBA(各8bit)の正方形の画像からテクスチャを作る。_sizeは一辺のピクセル数
			void SetTexturePixels(const std::vector<unsigned char>& _rgba, int _size);

			//	画像ファイル(png/jpg等)を読み込んでテクスチャにする。失敗したらfalseを返す
			bool LoadTexture(const std::string& _path);

			//	板・シェーダー・テクスチャをGPUへセットする。Draw()の前に1回呼ぶ
			void Begin();

			//	板を1枚描く。_rollはカメラの向きを軸にした回転(ラジアン)、_colorのアルファは濃さ
			void Draw(const Matrix4x4& _billboard, const Vector3& _pos, float _size, float _roll, const Color& _color);

			//	板を線のように引き伸ばして1枚描く。テクスチャの右端(u=1)が_headの位置、左端が_directionの逆向きに_length離れた位置に来る
			//	_directionはワールドの単位ベクトル(先端が進む向き)。遠近も考えて画面上の向きと長さを求めるので、カメラの奥や手前へ伸びる線も線として見える
			void DrawStretched(const Camera& _camera, const Vector3& _head, const Vector3& _direction, float _length, float _width, const Color& _color);
		};
	}
}
