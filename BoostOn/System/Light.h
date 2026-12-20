#pragma once

/**
 * @file Light.h
 * @brief ワールドに配置して使う各種ライトの共通処理をまとめた基底クラスの宣言
 */

#include "CommonTypes.h"
#include "Transform.h"
#include "Renderer.h"

namespace System
{
	namespace Light
	{
		/**
		 * @class Light
		 * @brief SRT（位置・回転）・色・有効フラグ・Renderer側の配列番号を持つ、各種ライトの基底クラス
		 *
		 * GameObjectを継承しなくても、他のオブジェクトと同じ感覚でSRTを使ってワールドに配置できるようにするための基底クラス。
		 * DirectionalLight/PointLight/SpotLight/AreaLightはこのクラスを継承する。
		 * 派生クラスはApply()の中で、SRTから求めた向きや位置をRenderer側の対応するライト配列へ反映する。
		 */
		class Light
		{
		private:
			SRT m_srt;
			Color m_diffuse{ 1.0f, 1.0f, 1.0f, 1.0f };
			bool m_enable = true;
			int m_index = 0;

		public:
			Light();
			virtual ~Light();

			//	SRT(位置・回転・スケール)を設定する
			void SetSRT(SRT _srt);
			//	設定されているSRTを取得する
			SRT GetSRT() const;

			//	光の色(明るさ)を設定する
			void SetDiffuse(Color _diffuse);
			//	設定されている光の色を取得する
			Color GetDiffuse() const;

			//	ライトの有効/無効を設定する
			void SetEnable(bool _enable);
			//	ライトが有効かどうかを取得する
			bool GetEnable() const;

			//	Renderer側のライト配列内での格納位置(インデックス)を設定する
			void SetIndex(int _index);
			//	Renderer側のライト配列内での格納位置(インデックス)を取得する
			int GetIndex() const;

			//	SRTなどの情報をRenderer側のライト配列（m_indexの位置）へ反映する（派生クラスで実装）
			virtual void Apply() = 0;

		protected:
			//	SRTの回転から求めた回転行列
			Matrix4x4 GetRotationMatrix() const;
			//	SRTの回転から、ワールド空間での向き（+Z基準）を求める
			Vector3 GetDirectionFromRot() const;
		};
	}
}