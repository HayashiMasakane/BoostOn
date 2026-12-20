#include "GameObject/Wall.h"

namespace GameObjects
{
    void Wall::OnInit()
    {
        m_cube = std::make_unique<System::Primitive::Cube>();
        AddCollider(System::Collision::ColliderShape::Box, false);
   

    }

    void Wall::OnUninit()
    {

    }

    void Wall::OnUpdate(const std::uint64_t& _deltaTime)
    {



    }


    void Wall::OnDraw()
    {
        m_cube->Draw(GetSRT().GetMatrix(), Color(1.0f, 1.0f, 1.0f, 1.0f));
    }

    std::string Wall::GetTypeName() const
    {
        return "Wall";
    }

}
