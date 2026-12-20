#include "System/Shape3D.h"
//  Œ©‚½–ÚŠÖŒW
#include"System/BoxDrawer.h"
#include"System/CylinderDrawer.h"
#include"System/ConeDrawer.h"
#include"System/TunnelDrawer.h"


bool Shape3D::m_first = true;


Shape3D::Shape3D()
{
    if (m_first)
    {
        BoxDrawerInit();
        CylinderDrawerInit();
        ConeDrawerInit();
        TunnelDrawerInit();
        m_first = false;
    }
}

Shape3D::~Shape3D()
{

}
