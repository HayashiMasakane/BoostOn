#pragma once

/**
 * @file Renderer.h
 * @brief DirectXレンダリングで使用する各種構造体とRendererクラスの宣言
 */

#include "CommonTypes.h"
#include <d3d11.h>
#include <io.h>
#include <string>
#include <vector>
#include <wrl/client.h>

 // リンクすべき外部ライブラリ
#pragma comment(lib,"directxtk.lib")
#pragma comment(lib,"d3d11.lib")

/**
 * @struct WEIGHT
 * @brief ボーンの影響情報を保持する構造体
 * @date 20231225 追加
 */
struct WEIGHT {
    std::string bonename;   ///< ボーン名
    std::string meshname;   ///< メッシュ名
    float weight;           ///< ウェイト値
    int vertexindex;        ///< 頂点インデックス
};

/**
 * @struct BONE
 * @brief ボーン構造体（DX対応版）
 * @date 20231231 修正（DX化）
 */
struct BONE
{
    std::string bonename;          ///< ボーン名
    std::string meshname;          ///< メッシュ名
    std::string armaturename;      ///< アーマチュア名
    Matrix4x4 Matrix{};            ///< 親子関係を考慮した行列
    Matrix4x4 AnimationMatrix{};   ///< 自分の変形のみを考慮した行列
    Matrix4x4 OffsetMatrix{};      ///< ボーンオフセット行列
    int idx=0;                     ///< 配列中のインデックス
    std::vector<WEIGHT> weights;   ///< このボーンが影響を与える頂点とウェイト値のリスト
};

/**
 * @struct VERTEX_3D
 * @brief ３次元頂点データを格納する構造体
 */
struct VERTEX_3D
{
    Vector3 Position;            ///< 頂点の座標
    Vector3 Normal;              ///< 法線ベクトル
    Color Diffuse;               ///< 拡散反射色
    Vector2 TexCoord;            ///< テクスチャ座標
    int BoneIndex[4];            ///< ボーンインデックス（最大4つ） 20231225
    float BoneWeight[4];         ///< 各ボーンのウェイト値 20231225
    std::string BoneName[4];     ///< 各ボーンの名前 20231226
    int bonecnt = 0;             ///< 影響を与えるボーン数 20231226
};

/**
 * @struct MATERIAL
 * @brief マテリアル情報を保持する構造体
 */
struct MATERIAL
{
    Color Ambient;         ///< アンビエント色
    Color Diffuse;         ///< 拡散反射色
    Color Specular;        ///< 鏡面反射色
    Color Emission;        ///< 自己発光色
    float Shiness=0.0f;    ///< 光沢度
    BOOL TextureEnable=FALSE;    ///< テクスチャ使用フラグ
    float Dummy[2]{};      ///< 予備領域
};

/**
 * @struct LIGHT
 * @brief 平行光源の情報を保持する構造体
 */
struct LIGHT
{
    BOOL Enable;           ///< ライトの有効/無効フラグ
    BOOL Dummy[3];         ///< パディング用（ダミー）
    Vector4 Direction;     ///< 光の方向
    Color Diffuse;         ///< 拡散光の色
    Color Ambient;         ///< 環境光の色
};

/// 同時に使用できるライトの最大数
constexpr int MAX_LIGHT = 4;

/**
 * @struct SPOTLIGHT
 * @brief スポットライト（円錐状に照らす光源）の情報を保持する構造体
 */
struct SPOTLIGHT
{
    BOOL Enable;           ///< スポットライトの有効/無効フラグ
    BOOL Dummy[3];         ///< パディング用（ダミー）
    Vector4 Position;      ///< ワールド座標での位置
    Vector4 Direction;     ///< 照射方向
    Color Diffuse;         ///< 光の色
    float Range;           ///< 光が届く距離
    float Angle;           ///< 照射角度（ラジアン）
    float Dummy2[2];       ///< パディング用（ダミー）
};

/// 同時に使用できるスポットライトの最大数
constexpr int MAX_SPOTLIGHT = 64;

/**
 * @struct POINTLIGHT
 * @brief ポイントライト（全方向に照らす光源）の情報を保持する構造体
 */
struct POINTLIGHT
{
    BOOL Enable;           ///< ポイントライトの有効/無効フラグ
    BOOL Dummy[3];         ///< パディング用（ダミー）
    Vector4 Position;      ///< ワールド座標での位置
    Color Diffuse;         ///< 光の色
    float Range;           ///< 光が届く距離
    float Dummy2[3];       ///< パディング用（ダミー）
};

/// 同時に使用できるポイントライトの最大数
constexpr int MAX_POINTLIGHT = 32;

/**
 * @struct AREALIGHT
 * @brief エリアライト（矩形の発光面を持つ光源）の情報を保持する構造体
 */
struct AREALIGHT
{
    BOOL Enable;           ///< エリアライトの有効/無効フラグ
    BOOL Dummy[3];         ///< パディング用（ダミー）
    Vector4 Position;      ///< 発光面の中心位置
    Vector4 Normal;        ///< 発光面の法線（表向きの方向）
    Vector4 Right;         ///< 発光面の右方向単位ベクトル
    Vector4 Up;            ///< 発光面の上方向単位ベクトル
    Color Diffuse;         ///< 光の色
    float Width;           ///< 発光面の幅
    float Height;          ///< 発光面の高さ
    float Range;           ///< 光が届く距離
    float Dummy2;          ///< パディング用（ダミー）
};

/// 同時に使用できるエリアライトの最大数
constexpr int MAX_AREALIGHT = 16;

/**
 * @struct LIGHTCOUNT
 * @brief 今フレーム使うライトの数（シェーダーのライトのループは、この数だけ回る）
 */
struct LIGHTCOUNT
{
    int Spot;              ///< スポットライトの数
    int Point;             ///< ポイントライトの数
    int Area;              ///< エリアライトの数
    int Padding;           ///< パディング用（ダミー）
};

/**
 * @struct SUBSET
 * @brief メッシュのサブセット（マテリアル毎）情報を保持する構造体
 */
struct SUBSET {
    std::string MtrlName;      ///< マテリアル名
    unsigned int IndexNum = 0; ///< インデックス数
    unsigned int VertexNum = 0;///< 頂点数
    unsigned int IndexBase = 0;///< 開始インデックス
    unsigned int VertexBase = 0;///< 頂点ベース
    unsigned int MaterialIdx = 0;///< マテリアルインデックス
};

/**
 * @enum EBlendState
 * @brief ブレンドステートの種類
 */
enum EBlendState {
    BS_NONE = 0,      // 半透明合成無し
    BS_ALPHABLEND,    // 半透明合成
    BS_ADDITIVE,      // 加算合成
    BS_SUBTRACTION,   // 減算合成
    MAX_BLENDSTATE    // ブレンドステートの最大値
};

/**
 * @struct CBBoneCombMatrix
 * @brief ボーンコンビネーション行列を保持する構造体
 * @date 20240713
 */
constexpr int MAX_BONE = 400;
struct CBBoneCombMatrix {
    DirectX::XMFLOAT4X4 BoneCombMtx[MAX_BONE];  ///< ボーンコンビネーション行列の配列
};

/**
 * @class Renderer
 * @brief DirectXレンダリング処理を管理するレンダラクラス
 *
 * このクラスは、Direct3Dデバイス、コンテキスト、スワップチェーンなどの管理と、
 * レンダリング処理の初期化、開始、終了などの機能を提供します。
 */
class Renderer
{
private:
    Renderer() = default;
    ~Renderer() = default;
    Renderer(const Renderer&) = delete;
    Renderer& operator= (const Renderer&) = delete;


    static D3D_FEATURE_LEVEL m_FeatureLevel;

    static ComPtr<ID3D11Device> m_Device;
    static ComPtr<ID3D11DeviceContext> m_DeviceContext;
    static ComPtr<IDXGISwapChain> m_SwapChain;
    static ComPtr<ID3D11RenderTargetView> m_RenderTargetView;
    static ComPtr<ID3D11DepthStencilView> m_DepthStencilView;

    static ComPtr<ID3D11Buffer> m_WorldBuffer;
    static ComPtr<ID3D11Buffer> m_ViewBuffer;
    static ComPtr<ID3D11Buffer> m_ProjectionBuffer;

    //	GY31方式(unlitTextureVS/PS実験)用。World・View・Projectionを1本にまとめたバッファ(VS b10)
    //	既存のb0/b1/b2固定バインドとは衝突させたくないので、あえて別レジスタに置く
    static ComPtr<ID3D11Buffer> m_WVPBuffer;
    static Matrix4x4 m_currentViewMatrix;			//	m_WVPBufferの合成に使う。SetViewMatrix()で更新
    static Matrix4x4 m_currentProjectionMatrix;	//	m_WVPBufferの合成に使う。SetProjectionMatrix()で更新

    static ComPtr<ID3D11Buffer> m_MaterialBuffer;
    static ComPtr<ID3D11Buffer> m_LightBuffer;
    static ComPtr<ID3D11Buffer> m_SpotLightBuffer;
    static ComPtr<ID3D11Buffer> m_PointLightBuffer;
    static ComPtr<ID3D11Buffer> m_AreaLightBuffer;
    static ComPtr<ID3D11Buffer> m_LightCountBuffer;	//	ライトの数(PS b13)

    static ComPtr<ID3D11DepthStencilState> m_DepthStateEnable;
    static ComPtr<ID3D11DepthStencilState> m_DepthStateDisable;

    static ComPtr<ID3D11BlendState> m_BlendState[MAX_BLENDSTATE];
    static ComPtr<ID3D11BlendState> m_BlendStateATC;

    static LIGHT m_Lights[MAX_LIGHT];
    static SPOTLIGHT m_SpotLights[MAX_SPOTLIGHT];
    static POINTLIGHT m_PointLights[MAX_POINTLIGHT];
    static AREALIGHT m_AreaLights[MAX_AREALIGHT];

    //	DisableCullingとSetFillModeが互いに相手の設定を初期値へ戻してしまわないよう、
    //	現在の設定を覚えておく（ラスタライザステートはCullMode/FillModeを両方まとめて
    //	作り直す必要があるため）
    static D3D11_FILL_MODE m_currentFillMode;
    static D3D11_CULL_MODE m_currentCullMode;
public:
    static void Init();
    static void Uninit();
    static void Begin();
    static void End();
    static void Resize(UINT _width, UINT _height);
    static void SetDepthEnable(bool Enable);

    //  描画の命令役(DeviceContext)を、複数のスレッドから使うときの鍵
    //  Lock してから Unlock するまでの間、ほかのスレッドの描画命令は待たされる(必ず対で呼ぶ)
    static void LockContext();
    static void UnlockContext();
    static void SetDepthAllwaysWrite();
    static void SetATCEnable(bool Enable);
    static void SetWorldViewProjection2D();
    static void SetWorldMatrix(Matrix4x4* WorldMatrix);
    static void SetViewMatrix(Matrix4x4* ViewMatrix);
    static void SetProjectionMatrix(Matrix4x4* ProjectionMatrix);
    static void SetMaterial(MATERIAL Material);
    static void SetLight(int index, LIGHT Light);
    static void SetSpotLight(int index, SPOTLIGHT SpotLight);
    static void SetPointLight(int index, POINTLIGHT PointLight);
    static void SetAreaLight(int index, AREALIGHT AreaLight);
    static void SetLightCount(int spotCount, int pointCount, int areaCount);
    static ID3D11Device* GetDevice(void) { return m_Device.Get(); }
    static ID3D11DeviceContext* GetDeviceContext(void) { return m_DeviceContext.Get(); }
    static void SetBlendState(int nBlendState);
    static IDXGISwapChain* GetSwapChain() { return m_SwapChain.Get(); }
    static void ClearDepthBuffer() {
        m_DeviceContext->ClearDepthStencilView(m_DepthStencilView.Get(), D3D11_CLEAR_DEPTH, 1.0f, 0);
    }
    static void DisableCulling(bool cullflag = false);
    static void SetFillMode(D3D11_FILL_MODE FillMode);

    static LIGHT GetLight(int index);
    static SPOTLIGHT GetSpotLight(int index);
    static POINTLIGHT GetPointLight(int index);
    static AREALIGHT GetAreaLight(int index);


    static ID3D11RenderTargetView* GetRenderTargetView();
    static ID3D11DepthStencilView* GetDepthStencilView();

};