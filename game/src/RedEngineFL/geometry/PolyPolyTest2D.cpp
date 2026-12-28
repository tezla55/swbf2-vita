#include <d3dx9math.h>
#include "Primitives.h"
#include "basics.h"
#include "polygons.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"

int __cdecl geo::PolyPoly2D::LineSegPolyC(const geo::Vector2<float>& rA0, const geo::Vector2<float>& rA1, const geo::BasePoly2D& rPoly)
{
    int iCount = 0;
    for (int i = 0; i < rPoly.numPoints_; ++i)
    {
        const int iNext = (i + 1) % rPoly.numPoints_;
        if (geo::Overlap2D::LineSegLineSeg(rA0, rA1, rPoly.points_[i], rPoly.points_[iNext]))
        {
            ++iCount;
        }
    }
    return iCount;
}

namespace geo
{

bool PolyPoly2D::PointInPolyCN(const Vector2<float>& rPoint, const BasePoly2D& rPoly)
{
    Vector2<float> farPoint;
    farPoint.x = rPoint.x + 1000000000.0f;
    farPoint.y = rPoint.y + 2000000000.0f;
    return (geo::PolyPoly2D::LineSegPolyC(rPoint, farPoint, rPoly) % 2) ? true : false;
}

template <class T>
inline const Vector3<T> operator*(const PblMatrix& rMat, const Vector3<T>& rVec)
{
    PblVector3 vIn(rVec.x, rVec.y, rVec.z);
    PblVector3 vOut;
    D3DXVec3TransformCoord(reinterpret_cast<D3DXVECTOR3*>(&vOut), reinterpret_cast<const D3DXVECTOR3*>(&vIn), reinterpret_cast<const D3DXMATRIX*>(&rMat));
    return Vector3<T>(vOut.x, vOut.y, vOut.z);
}

void ProjClip::Op(const BasePoly3D& rIn, BasePoly3D& rOut)
{

    static const float kMinW = 1e-7f;
    for (int i = 0; i < rIn.numPoints_; ++i)
    {
        Vector3<float> v = rIn.points_[i];
        float fNegZ = -v.z;
        float fW = Max_(fNegZ, kMinW);
        float fInv = 1.0f / fW;
        rOut.points_[i] = Vector3<float>(v.x * fInv, v.y * fInv, fInv * fW);
    }
}

void Transform::Op(const BasePoly3D& rIn, BasePoly3D& rOut, const PblMatrix& rTrans)
{
    for (int i = 0; i < rIn.numPoints_; ++i)
    {
        rOut.points_[i] = rTrans * rIn.points_[i];
    }
}

}

void __cdecl geo::Transform::Op(const geo::BasePoly3D& rIn, geo::BasePoly2D& rOut, const geo::Vector3<float>& rX,
                        const geo::Vector3<float>& rY)
{
    for (int i = 0; i < rIn.numPoints_; ++i)
    {
        Vector2<float> vProj;
        vProj.x = geo::dot(rX, rIn.points_[i]);
        vProj.y = geo::dot(rY, rIn.points_[i]);
        rOut.points_[i] = vProj;
    }
}

void geo::PolyPoly2D::UnitTest()
{
}

void geo::UnitTest()
{
    PolyPoly2D::UnitTest();
}
