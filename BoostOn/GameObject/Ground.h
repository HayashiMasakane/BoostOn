#pragma once
#include"System/CommonTypes.h"
#include"System/GameObject.h"
#include<string>
#include"System/Plane.h"
#include"System/Collision.h"
//	描画関係
#include"System/Shader.h"
#include"System/Material.h"
#include"System/Texture.h"
#include"System/PlaneMesh.h"
#include"System/MeshRenderer.h"
#include"System/RoadMask.h"


namespace GameObjects
{
	/// <summary>
	/// 地面ゲームオブジェクト
	/// </summary>
	class Ground :public System::GameObject::GameObject
	{
	private:


		// 描画の為の情報（見た目に関わる部分）
		Shader m_Shader;	// シェーダー
		Material m_Material;// マテリアル
		Material m_debugMaterial;	// collision display (red, unlit)
		Texture	m_Texture;	// テクスチャ

		// プレーンメッシュ
		// Road mask projected onto the ground (not owned). When set, the ground is drawn with groundRoadPS.hlsl
		// (grass texture + road parts of the mask drawn as asphalt). nullptr = plain grass.
		Shader m_roadShader;
		bool m_roadShaderReady = false;
		System::RoadMask* m_pRoadMask = nullptr;

		System::PlaneMesh m_planemesh;
		MeshRenderer m_planerenderer;

		// サイズ
		bool m_isDeletable = false;
		float m_sizex{ 1000 };
		float m_sizez{ 1000 };
		float m_tileSize = 0.0f;	// 模様1枚の大きさ。0なら1マスに1枚

		// 分割数
		int32_t m_divx = 100;
		int32_t m_divz = 100;

		// 平面の方程式情報
		std::vector<System::Primitive::Plane> m_planeeq;

	public:
		struct Face	//	三角形のインデックスデータ
		{
			int32_t		idx[3];
		};

	public:
		Ground() = default;
		~Ground() = default;

	

		void OnInit() override;
		void OnUninit() override;
		void OnUpdate(const uint64_t& delta) override;
		void OnDraw() override;
		void OnDebugDraw() override;

		std::string GetTypeName() const override;

		// false for the ground a scene owns (scenes keep a raw pointer to it); true for grounds made as pattern objects
		bool IsDeletable() const override { return m_isDeletable; }
		void SetDeletable(bool isDeletable) { m_isDeletable = isDeletable; }


		void SetScale(float sizex, float sizez) {
			m_sizex = sizex;
			m_sizez = sizez;
		}

		void SetDivide(int divx, int divz) {
			m_divx = divx;
			m_divz = divz;
		}

		void MakeUndulationWithPerlin(
			float min,					// 最小
			float max,					// 最大
			float scale,				// スケール
			float offsetx,				// オフセットX
			float offsetz);				// オフセットZ

		void MakeUndulationWithRandom(float min, float max);

		// Rebuild the drawn mesh and the collision planes with the current size.
		// Call after SetScale() (SetScale alone does not change the mesh built in OnInit()).
		void RebuildMesh();

		// 地面を一辺 size に広げて作り直す。模様は tileSize ごとに繰り返す(分割数を増やさないので軽い)
		// 画面の奥まで地面があるようにするために使う
		void Expand(float size, float tileSize);

		// Set the road mask to project onto the ground (nullptr to stop). The ground does not own it.
		void SetRoadMask(System::RoadMask* pRoadMask);

		// 地面の見た目(ピクセルシェーダと画像)を差し替える。タイトルの道路で使う
		void SetSurface(const char* pixelShaderPath, const char* texturePath);

		// Height at a WORLD position, taking the ground's SRT position into account.
		// GetHeight2() works in the ground's local space; use this one for a ground that is moved.
		// Returns false (outHeight untouched) when the position is outside this ground in X/Z.
		bool TryGetHeightWorld(const Vector3& worldPos, float& outHeight);

		void MakePlaneEquatation();


		float GetHeight(Vector3 pos);	// 現在位置の高さ情報を取得する（全面検索）	
		float GetHeight2(Vector3 pos);	// 現在位置の高さ情報を取得する（簡単な枝刈り付き）
		int GetSquareNo(Vector3 pos);	// 何番目の四角形かを見つける
		Vector3 GetScale();

		bool GetFace(Vector3 pos, std::array<Ground::Face, 2>& retdata);// 指定した位置矩形内の三角形情報を２個分取得する	
		void GetFaceVertex(int triangleindex, std::array<Vector3, 3>& vertices);// 指定した三角形インデックスの頂点データを取得する

		std::vector<Vector3> GetFieldPositionFromLine(System:: Collision::Line line);// 指定したマウス座標からフィールド座標を取得する

		std::array<Vector3, 4> GetCurrentCellVertices(const Vector3& pos);

	};
}