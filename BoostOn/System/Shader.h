#pragma once
#include	<wrl/client.h>
#include	<string>
#include	<memory>

#include	<d3d11.h>

using Microsoft::WRL::ComPtr;

class Shader 
{


public:
	Shader() = default;
	~Shader() = default;

	Shader(const Shader&) = delete;
	Shader& operator= (const Shader&) = delete;

	void Create(std::string vs, std::string ps, std::string gs = "");

	//	同じ組み合わせのシェーダがあればそれを返し、無ければ読み込んで返す(コンパイルは最初の1回だけ)
	//	返したポインタを持っている人がいる間は残り、最後の1人が手放したときに解放される
	static std::shared_ptr<Shader> Load(const std::string& vs, const std::string& ps, const std::string& gs = "");
	void SetGPU();
private:
	ComPtr<ID3D11VertexShader> m_pVertexShader;		// 頂点シェーダー
	ComPtr<ID3D11PixelShader>  m_pPixelShader;		// ピクセルシェーダー
	ComPtr<ID3D11InputLayout>  m_pVertexLayout;		// 頂点レイアウト
	ComPtr<ID3D11GeometryShader> m_pGeometryShader;	// ジオメトリシェーダー
};