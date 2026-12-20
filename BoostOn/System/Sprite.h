#pragma once
#include <array>
#include "CommonTypes.h"
#include "Texture.h"
#include "Material.h"
#include "Shader.h"
#include "VertexBuffer.h"
#include "IndexBuffer.h"

/**
 * @brief 2Dスプライトを描画するクラス
 *
 * テクスチャ、マテリアル、頂点・インデックスバッファを利用して、
 * スプライト（矩形ポリゴン）を描画する機能を提供します。
 */
class Sprite
{
	/// @brief スプライトで使用する共通シェーダ（全インスタンスで共有、既定のシェーダ）
	static Shader m_Shader;

	/// @brief 差し替え用シェーダへのポインタ。nullptrなら既定のm_Shaderを使う
	Shader* m_pOverrideShader = nullptr;

	/// @brief スプライトに使用されるテクスチャ
	Texture m_Texture{};

	/// @brief スプライトに適用されるマテリアル
	Material m_Material{};

	/// @brief スプライトの横幅（ピクセル）
	int m_Width = 0;

	/// @brief スプライトの縦幅（ピクセル）
	int m_Height = 0;

	/// @brief インデックスバッファ
	IndexBuffer m_IndexBuffer;

	/// @brief 頂点バッファ（4頂点）
	VertexBuffer<VERTEX_3D> m_VertexBuffer;

	/// @brief 頂点情報（位置・UV・カラーなど）
	std::vector<VERTEX_3D> m_Vertices{};

	/// @brief マテリアルの生成（内部用）
	void CreateMtrl();

	/// @brief シェーダの生成（内部用）
	void CreateShader();

	/**
	 * @brief テクスチャの読み込みと初期化（内部用）
	 * @param texfilename テクスチャファイル名
	 */
	void CreateTexture(const std::string& texfilename);

public:
	/**
	 * @brief デフォルトコンストラクタ
	 *
	 * @details
	 * GPUリソースの確保は一切行いません（Rendererより先に構築される
	 * 静的なオブジェクト、たとえばPostProcessのメンバーとして
	 * 安全に使えるようにするためです）。実際に使う前には Init() を
	 * 呼び出してください。
	 */
	Sprite() = default;

	/**
	 * @brief スプライトのコンストラクタ
	 *
	 * @param width スプライトの幅
	 * @param height スプライトの高さ
	 * @param texfilename 使用するテクスチャファイルの名前
	 * @param uv UV座標（左上、右上、左下、右下）の配列。省略時は全体（0,0から1,1）。
	 */
	Sprite(int width, int height, std::string texfilename,
		std::array<Vector2, 4> uv = { Vector2(0,0), Vector2(1,0), Vector2(0,1), Vector2(1,1) });

	/// @brief デストラクタ
	virtual ~Sprite() {}

	/**
	 * @brief 画面全体を覆う矩形として初期化する
	 *
	 * @details
	 * テクスチャファイルは読み込まず、画面左上(0,0)から右下(width,height)を
	 * 覆う頂点だけを作成します。ポストプロセスのように、
	 * 描画済みのレンダーターゲットを SetTextureSRV() で後から
	 * 差し込んで使う用途を想定しています。
	 *
	 * @param width 画面の幅
	 * @param height 画面の高さ
	 */
	void Init(int width, int height);

	/**
	 * @brief スプライトを描画
	 *
	 * @param scale スケール（X, Y, Z）
	 * @param rotation 回転（ラジアン、X, Y, Z）
	 * @param pos ワールド座標位置
	 */
	void Draw(Vector3 scale, Vector3 rotation, Vector3 pos);
	/**
	 * @brief スプライトを描画
	 *
	 * @param Matrix4x4 行列
	 */
	void Draw(Matrix4x4 mtx);


	/// @brief リソースの解放(明示的に呼び出すことを推奨)
	void Dispose();

	/**
	 * @brief UV座標を変更
	 *
	 * @param uv 新しいUV座標(配列長4、左上・右上・左下・右下の順)
	 */
	void ModifyUV(const Vector2* uv);

	/**
	 * @brief MATERIALを変更
	 *
	 * @param mtrl 新しいマテリアル
	 */
	void ModifyMtrl(MATERIAL mtrl);

	int GetWidth() { return m_Width; }

	int GetHeight() { return m_Height; }

	/**
	 * @brief 表示するテクスチャをSRVで直接差し込む
	 *
	 * @details
	 * ファイルからロードしたテクスチャではなく、レンダーターゲットの
	 * SRVなど、外部で生成済みのSRVをそのまま貼り付けたい場合に使う。
	 *
	 * @param _pSrv 差し込むシェーダーリソースビュー
	 */
	void SetTextureSRV(ID3D11ShaderResourceView* _pSrv);

	/**
	 * @brief 描画に使うシェーダを外部から差し替える
	 *
	 * @details
	 * ポストプロセスなど、同じスプライトでもエフェクトによって
	 * 使うピクセルシェーダを切り替えたい場合に使う。
	 *
	 * @param _pShader 使用するシェーダへのポインタ。nullptrを渡すと既定のシェーダに戻る
	 */
	void SetShader(Shader* _pShader);
};
