#include	<cstdint>
#include	<vector>
#include	<cassert>
#include	<cmath>
#include	"GameObject/Ground.h"	
#include	"System/CommonTypes.h"
#include	"System/Renderer.h"
#include	"System/stb_perlin.h"
#include	"System/RandomEngine.h"
#include <algorithm>

namespace GameObjects
{


	void Ground::OnInit()
	{
		//	初期位置にセット
		SRT srt;
		srt.pos = Vector3(0, 0, 0);
		srt.scale = Vector3(1.0f, 1.0f, 1.0f);
		srt.rot = Vector3(0, 0, 0);
		GameObject::SetSRT(srt);

		// シェーダオブジェクト生成
		m_Shader.Create("shader/toonVS.hlsl", "shader/toonPS.hlsl");

		// マテリアル生成
		MATERIAL	mtrl;
		mtrl.Ambient = Color(0, 0, 0, 0);
		mtrl.Diffuse = Color(1, 1, 1, 1);
		mtrl.Emission = Color(0, 0, 0, 0);
		mtrl.Specular = Color(0, 0, 0, 0);
		mtrl.Shiness = 0;
		mtrl.TextureEnable = true;

		m_Material.Create(mtrl);

		// collision display material: black diffuse, red emission (unlit)
		MATERIAL debugMtrl;
		debugMtrl.Ambient = Color(0, 0, 0, 0);
		debugMtrl.Diffuse = Color(0, 0, 0, 1);
		debugMtrl.Emission = Color(1, 0, 0, 1);
		debugMtrl.Specular = Color(0, 0, 0, 0);
		debugMtrl.Shiness = 0;
		debugMtrl.TextureEnable = false;
		m_debugMaterial.Create(debugMtrl);

		// テクスチャロード
		bool sts = m_Texture.Load("Asset/Texture/Grass01.jpg");
		assert(sts == true);

		m_planemesh.Init(m_divx, m_divz,
			m_sizex, m_sizez,
			Color(1, 1, 1, 1),
			Vector3(0, 1, 0),
			true);

		MakePlaneEquatation();
		m_planerenderer.Init(m_planemesh);
	}

	// Rebuild the plane mesh with the current size (m_sizex, m_sizez).
	// SetScale() only changes the stored size, and the mesh is built once in OnInit(),
	// so call this after SetScale() when the drawn ground must match the size.
	// The division count is not changed here, so the vertex count stays the same and
	// the existing vertex buffer is updated in place.
	void Ground::RebuildMesh()
	{
		m_planemesh.Init(m_divx, m_divz,
			m_sizex, m_sizez,
			Color(1, 1, 1, 1),
			Vector3(0, 1, 0),
			true);

		// 模様1枚の大きさが指定されていれば、1マスの中で繰り返す
		if (m_tileSize > 0.0f)
		{
			std::vector<VERTEX_3D> vertices = m_planemesh.GetVertices();
			const float repeat = (m_sizex / m_divx) / m_tileSize;
			for (VERTEX_3D& vertex : vertices)
			{
				vertex.TexCoord.x *= repeat;
				vertex.TexCoord.y *= repeat;
			}
			m_planemesh.SetVertices(vertices);
		}

		m_planerenderer.Modify(m_planemesh.GetVertices());

		MakePlaneEquatation();
	}

	// 地面の見た目(ピクセルシェーダと画像)を差し替える
	void Ground::SetSurface(const char* pixelShaderPath, const char* texturePath)
	{
		m_Shader.Create("shader/toonVS.hlsl", pixelShaderPath);
		bool sts = m_Texture.Load(texturePath);
		assert(sts == true);
	}

	// 地面を一辺 size に広げて、見た目と当たり判定を作り直す
	void Ground::Expand(float size, float tileSize)
	{
		SetScale(size, size);
		m_tileSize = tileSize;
		RebuildMesh();
	}

	// Set the road mask. The road shader is created the first time a mask is set.
	void Ground::SetRoadMask(System::RoadMask* pRoadMask)
	{
		m_pRoadMask = pRoadMask;
		if (m_pRoadMask != nullptr && !m_roadShaderReady) {
			m_roadShader.Create("shader/toonVS.hlsl", "shader/groundRoadPS.hlsl");
			m_roadShaderReady = true;
		}
	}

	// Height at a world position (local position = world position - SRT position).
	bool Ground::TryGetHeightWorld(const Vector3& worldPos, float& outHeight)
	{
		const SRT srt = GetSRT();
		const Vector3 local(worldPos.x - srt.pos.x, 0.0f, worldPos.z - srt.pos.z);

		if (GetSquareNo(local) == -1) {
			return false;
		}

		outHeight = GetHeight2(local) + srt.pos.y;
		return true;
	}

	void Ground::OnUninit() {

	}
	void Ground::OnUpdate(const uint64_t& delta)
	{

	}

	void Ground::OnDraw()
	{

		Matrix4x4 mtx = GetSRT().GetMatrix();
		mtx._42 -= 0.2f;
		Renderer::SetWorldMatrix(&mtx);

		if (m_pRoadMask != nullptr && m_pRoadMask->IsReady()) {
			m_roadShader.SetGPU();
			m_pRoadMask->Bind();
		}
		else {
			m_Shader.SetGPU();
		}
		m_Material.SetGPU();
		m_Texture.SetGPU();

		m_planerenderer.Draw();
	}

	void Ground::OnDebugDraw()
	{
		// collision shape: the ground mesh itself, red wireframe
		Matrix4x4 mtx = GetSRT().GetMatrix();
		Renderer::SetWorldMatrix(&mtx);

		m_Shader.SetGPU();
		m_debugMaterial.SetGPU();

		Renderer::DisableCulling(false);
		Renderer::SetFillMode(D3D11_FILL_WIREFRAME);
		m_planerenderer.Draw();
		Renderer::SetFillMode(D3D11_FILL_SOLID);
		Renderer::DisableCulling(true);
	}

	std::string Ground::GetTypeName() const
	{
		return "Ground";
	}

	void Ground::MakeUndulationWithPerlin(
		float min,
		float max,
		float scale,
		float offsetx,
		float offsetz)
	{
		std::vector<VERTEX_3D> vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		const int width = m_divx + 1;
		const int height = m_divz + 1;

		for (int i = 0; i < static_cast<int>(vertices.size()); ++i)
		{
			// 1D -> 2D
			int x = i % width;     // ← 幅で割る
			int z = i / width;      // ← こちらも幅で割る（何行目かを求める）

			// 浮動小数にしてスケール＆オフセット
			float fx = x * scale + offsetx;
			float fz = z * scale + offsetz;

			// 2Dノイズ（y=0に固定）
			float n = stb_perlin_noise3(fx, 0.0f, fz, 0, 0, 0); // [-1,1]

			// [-1,1] -> [0,1] -> [hMin, hMax]
			float h01 = (n + 1.0f) * 0.5f;
			float h = min + (max - min) * h01;

			vertices[i].Position.y = h;
		}

		for (int trianglenum = 0; trianglenum < indices.size() / 3; trianglenum++) {

			int idx0 = indices[trianglenum * 3 + 0];
			int idx1 = indices[trianglenum * 3 + 1];
			int idx2 = indices[trianglenum * 3 + 2];

			Vector3 normal;
			Vector3 edge01 = vertices[idx1].Position - vertices[idx0].Position;
			Vector3 edge02 = vertices[idx2].Position - vertices[idx0].Position;

			normal = edge01.Cross(edge02);
			normal.Normalize();

			vertices[idx0].Normal = normal;
			vertices[idx1].Normal = normal;
			vertices[idx2].Normal = normal;
		}

		m_planemesh.SetVertices(vertices);	// 当たり判定用にメッシュ本体へ書き戻す
		m_planerenderer.Modify(vertices); // 頂点バッファ更新

		// 平面の方程式を生成（全面）
		MakePlaneEquatation();

	}



	void Ground::MakeUndulationWithRandom(float min, float max)
	{
		std::vector<VERTEX_3D> vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		System::RandomEngine rnd;
		rnd.tls();

		for (auto& v : vertices) {
			v.Position.y = static_cast<float>(rnd.uniformReal(static_cast<double>(min), static_cast<double>(max)));
		}

		for (int trianglenum = 0; trianglenum < indices.size() / 3; trianglenum++) {

			int idx0 = indices[trianglenum * 3 + 0];
			int idx1 = indices[trianglenum * 3 + 1];
			int idx2 = indices[trianglenum * 3 + 2];

			Vector3 normal;
			Vector3 edge01 = vertices[idx1].Position - vertices[idx0].Position;
			Vector3 edge02 = vertices[idx2].Position - vertices[idx0].Position;

			normal = edge01.Cross(edge02);
			normal.Normalize();

			vertices[idx0].Normal = normal;
			vertices[idx1].Normal = normal;
			vertices[idx2].Normal = normal;
		}

		m_planemesh.SetVertices(vertices);	// 当たり判定用にメッシュ本体へ書き戻す
		m_planerenderer.Modify(vertices); // 頂点バッファ更新

		// 平面の方程式を生成（全面）
		MakePlaneEquatation();
	}

	void Ground::MakePlaneEquatation() {

		m_planeeq.clear();

		const std::vector<VERTEX_3D>& vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		// 三角形数分ループ
		for (int trianglenum = 0; trianglenum < indices.size() / 3; trianglenum++) {

			int idx0 = indices[trianglenum * 3 + 0];
			int idx1 = indices[trianglenum * 3 + 1];
			int idx2 = indices[trianglenum * 3 + 2];

			System::Primitive::Plane p;
			p.MakeEquatation(
				vertices[idx0].Position,
				vertices[idx1].Position,
				vertices[idx2].Position);

			m_planeeq.emplace_back(p);

		}
	}

	// 現在位置の高さ情報を取得する（全面検索）
	float Ground::GetHeight(Vector3 pos)
	{
		const std::vector<VERTEX_3D>& vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		// ３角形数分ループ
		for (int trianglenum = 0; trianglenum < indices.size() / 3; trianglenum++) {
			Vector3 up = { 0,1,0 };							// 上向きベクトル
			Vector3 startpoint = { pos.x,0,pos.z };			// 直線上の点
			Vector3 ans;									// 交点（平面と直線の交点）
			float t = 0.0f;									// 媒介変数

			PLANEINFO pinfo = m_planeeq[trianglenum].GetPlaneInfo();				// あらかじめ作成していた平面のデータを取得

			// 交点を求める
			bool sts = System::Collision::LinetoPlaneCross(pinfo.plane, startpoint, up, t, ans);
			// 交点が存在していた場合
			if (sts) {
				// 内外判定
				bool sts = System::Collision::CheckInTriangle(
					pinfo.p0,
					pinfo.p1,
					pinfo.p2,
					ans);
				// 内側だった場合
				if (sts) {
					return ans.y;							// 高さを戻す
				}
			}
		}

		// 見つからなかった場合は高さ０
		return 0;
	}

	// 現在位置の高さ情報を取得する（簡単な枝刈り付き）
	float Ground::GetHeight2(Vector3 pos)
	{
		std::array<Vector3, 3> vertices1;				// 矩形を構成する三角形１構成頂点３個
		std::array<Vector3, 3> vertices2;				// 矩形を構成する三角形２構成頂点３個

		int sqno = GetSquareNo(pos);					// 現在位置から矩形インデックスを取得する

		// 範囲外だった場合は高さ０
		if (sqno == -1) {
			return 0;
		}

		GetFaceVertex(sqno * 2, vertices1);				// 矩形を構成する三角形１の頂点情報取得
		GetFaceVertex(sqno * 2 + 1, vertices2);			// 矩形を構成する三角形２の頂点情報取得

		Vector3 up = { 0, 1, 0 };						// 上向きベクトル
		Vector3 startpoint = { pos.x, 0, pos.z };		// 直線上の点

		// 三角形１と判定（先に交点を求めてから交点で内外判定する）
		{
			System::Primitive::Plane pl;

			pl.MakeEquatation(
				vertices1[0],
				vertices1[1],
				vertices1[2]);

			float t = 0.0f;
			Vector3 ans;

			// 交点を求める
			bool sts = System::Collision::LinetoPlaneCross(
				pl.GetPlaneInfo().plane,
				startpoint, up, t, ans);

			// 交点が三角形１の内側だった場合
			if (sts && System::Collision::CheckInTriangle(
				vertices1[0],
				vertices1[1],
				vertices1[2],
				ans)) {
				return ans.y;							// 高さを返す
			}
		}

		// 三角形２と判定（矩形内で三角形１の外なら三角形２側）
		{
			System::Primitive::Plane pl;
			pl.MakeEquatation(
				vertices2[0],
				vertices2[1],
				vertices2[2]);

			float t = 0.0f;
			Vector3 ans;

			// 交点を求める
			bool sts = System::Collision::LinetoPlaneCross(
				pl.GetPlaneInfo().plane,
				startpoint, up, t, ans);

			if (sts) {
				return ans.y;							// 高さを返す
			}
		}

		return 0;		// 見つからなかった場合
	}


	// 何番目の四角形かを見つける
	int Ground::GetSquareNo(Vector3 pos)
	{
		// 範囲チェック
		if (pos.x < -m_sizex / 2.0f) {
			return -1;
		}
		// 範囲チェック
		if (pos.x > m_sizex / 2.0f) {
			return -1;
		}
		// 範囲チェック
		if (pos.z > m_sizez / 2.0f) {
			return -1;
		}
		// 範囲チェック
		if (pos.z < -m_sizez / 2.0f) {
			return -1;
		}

		// 床メッシュはXZ平面をベースで作成している
		double x = pos.x;
		double z = pos.z;

		// 平面の幅
		double planewidth = m_sizex;

		// 平面の奥行
		double planedepth = m_sizez;

		// マップチップサイズ（絶対値で計算）
		double mapchipwidth = fabs(planewidth / m_divx);
		double mapchipheight = fabs(planedepth / m_divz);

		// 左下原点の相対座標に変換
		double relativex = x + (planewidth / 2.0);
		double relativez = z + (planedepth / 2.0);

		// 左から何番目か？
		unsigned int mapchipx = static_cast<unsigned int>(relativex / mapchipwidth);

		// 下から何番目か？
		unsigned int mapchipz = static_cast<unsigned int>(relativez / mapchipheight);

		// 左下を０番目とした場合の順番を計算
		int squareno;
		squareno = mapchipz * m_divx + mapchipx;

		if (squareno < 0) {
			squareno = 0;
		}
		else {
			if (squareno > static_cast<int>(m_divx) * static_cast<int>(m_divz) - 1) {
				squareno = m_divx * m_divz - 1;
			}
		}

		return squareno;
	}

	/// <summary>
	///	マップの最大値を取得(Y座標は取得できない)
	/// </summary>
	/// <returns></returns>
	Vector3 Ground::GetScale()
	{
		Vector3 scale = Vector3(m_sizex, 0.0f, m_sizez);
		return scale;
	}

	// 指定した位置矩形内の三角形情報を２個分取得する
	bool Ground::GetFace(Vector3 pos, std::array<Ground::Face, 2>& retdata) {

		const std::vector<VERTEX_3D>& vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		// 現在位置の四角形を取得
		int sqno = GetSquareNo(pos);
		if (sqno == -1) {
			return false;
		}

		int triangleindex1 = sqno * 2;
		int triangleindex2 = sqno * 2 + 1;

		retdata[0].idx[0] = indices[triangleindex1 * 3 + 0];
		retdata[0].idx[1] = indices[triangleindex1 * 3 + 1];
		retdata[0].idx[2] = indices[triangleindex1 * 3 + 2];

		retdata[1].idx[0] = indices[triangleindex2 * 3 + 0];
		retdata[1].idx[1] = indices[triangleindex2 * 3 + 1];
		retdata[1].idx[2] = indices[triangleindex2 * 3 + 2];

		return true;
	}

	// 指定した三角形インデックスの頂点データを取得する
	void Ground::GetFaceVertex(int triangleindex, std::array<Vector3, 3>& trianglevertices) {

		const std::vector<VERTEX_3D>& vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		int idx[3]{};

		idx[0] = indices[triangleindex * 3 + 0];
		idx[1] = indices[triangleindex * 3 + 1];
		idx[2] = indices[triangleindex * 3 + 2];

		trianglevertices[0] = vertices[idx[0]].Position;
		trianglevertices[1] = vertices[idx[1]].Position;
		trianglevertices[2] = vertices[idx[2]].Position;
	}

	// 指定したマウス座標からフィールド座標を取得する 
	std::vector<Vector3>  Ground::GetFieldPositionFromLine(System::Collision::Line line)
	{
		std::vector<Vector3> intersectionpoins{};

		const std::vector<VERTEX_3D>& vertices = m_planemesh.GetVertices();
		const std::vector<uint32_t>& indices = m_planemesh.GetIndices();

		// ３角形数分ループ
		for (int trianglenum = 0; trianglenum < indices.size() / 3; trianglenum++) {
			Vector3 ans;									// 交点（平面と直線の交点）
			float t = 0.0f;									// 媒介変数

			PLANEINFO pinfo = m_planeeq[trianglenum].GetPlaneInfo();				// あらかじめ作成していた平面のデータを取得

			// 交点を求める
			bool sts = System::Collision::LinetoPlaneCross(pinfo.plane, line.point, line.direction, t, ans);
			// 交点が存在していた場合
			if (sts) {
				// 内外判定
				bool sts = System::Collision::CheckInTriangle(
					pinfo.p0,
					pinfo.p1,
					pinfo.p2,
					ans);
				// 内側だった場合
				if (sts) {
					intersectionpoins.push_back(ans);
				}
			}
		}

		return intersectionpoins;
	}

	std::array<Vector3, 4> Ground::GetCurrentCellVertices(const Vector3& pos) {
		std::array<Vector3, 4> verts{};

		// ※ m_fieldXSize, m_fieldZSize, m_divX, m_divZ はフィールド生成時のパラメータ
		float cellWidth = m_sizex / m_divx;
		float cellDepth = m_sizez / m_divx;

		// フィールドの左上(最小X, 最小Z)の起点
		float startX = -m_sizex * 0.5f;
		float startZ = -m_sizez * 0.5f;

		// 現在の座標がどのグリッド（インデックス）にあるか計算
		int gridX = static_cast<int>((pos.x - startX) / cellWidth);
		int gridZ = static_cast<int>((pos.z - startZ) / cellDepth);

		// 範囲外のクリッピング（安全対策）
		gridX = std::max(0, std::min(gridX, m_divx - 1));
		gridZ = std::max(0, std::min(gridZ, m_divz - 1));

		// 4頂点の X, Z 座標を計算
		float x0 = startX + gridX * cellWidth;
		float z0 = startZ + gridZ * cellDepth;
		float x1 = x0 + cellWidth;
		float z1 = z0 + cellDepth;

		// 各頂点の高さを取得 (GetHeight2 等の既存メソッドを利用)
		verts[0] = Vector3(x0, GetHeight2(Vector3(x0, 0, z0)), z0); // 左上
		verts[1] = Vector3(x1, GetHeight2(Vector3(x1, 0, z0)), z0); // 右上
		verts[2] = Vector3(x1, GetHeight2(Vector3(x1, 0, z1)), z1); // 右下
		verts[3] = Vector3(x0, GetHeight2(Vector3(x0, 0, z1)), z1); // 左下

		return verts;
	}

}