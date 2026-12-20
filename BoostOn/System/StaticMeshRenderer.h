#pragma once

#include	"StaticMesh.h"
#include	"MeshRenderer.h"
#include	"Texture.h"
#include    "Material.h"

class StaticMeshRenderer : public MeshRenderer
{
	std::vector<SUBSET> m_Subsets;
	std::vector<std::unique_ptr<Texture>> m_DiffuseTextures;
	std::vector<std::unique_ptr<Material>> m_Materiales;

public:
	void Init(StaticMesh& mesh);
	void Draw();
};
