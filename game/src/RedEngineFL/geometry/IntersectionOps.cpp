#include <math.h>

#include "Primitives.h"
#include "basics.h"
#include "polygons.h"

namespace geo
{
bool __cdecl Overlap_(const geo::Frustum& rFrustum, const geo::Ray<geo::Vector3<float> >* pEdges, int iNumEdges);
}

bool geo::Overlap3D::Op(const geo::Frustum& rFrustum, const geo::Sphere& rSphere)
{
    const geo::Plane* pPlanes = rFrustum.GetPlanes();
    const float fRadius = rSphere.radius_;
    for (int i = 0; i < 6; ++i)
    {
        const geo::Plane& rPlane = pPlanes[i];
        const float fDist = geo::dot(rPlane.dir_, rSphere.center_) + fRadius;
        if (!(fDist > -rPlane.dist_))
        {
            return false;
        }
    }
    return true;
}

namespace geo
{

bool __cdecl Overlap_(const geo::Frustum& rFrustum, const geo::Ray<geo::Vector3<float> >* pEdges, int iNumEdges)
{
    const geo::Plane* pPlanes = rFrustum.GetPlanes();
    for (int i = 0; i < iNumEdges; ++i)
    {
        for (int j = 0; j < 6; ++j)
        {
            geo::Vector3<float> hit;
            if (geo::Intersect3D::Op(pPlanes[j], pEdges[i], hit))
            {
                const geo::Sphere sphere(hit, 0.0001f);
                if (geo::Overlap3D::Op(rFrustum, sphere))
                {
                    return true;
                }
            }
        }
    }
    return false;
}
}

bool geo::Overlap2D::LineSegLineSeg(const geo::Vector2<float>& rA0, const geo::Vector2<float>& rA1,
                                    const geo::Vector2<float>& rB0, const geo::Vector2<float>& rB1)
{
    geo::Vector2<float> dirB;
    dirB.x = rB1.x - rB0.x;
    dirB.y = rB1.y - rB0.y;
    geo::Ray<geo::Vector2<float> > rayB(rB0, dirB);
    geo::Vector2<float> dirA;
    dirA.x = rA1.x - rA0.x;
    dirA.y = rA1.y - rA0.y;
    geo::Ray<geo::Vector2<float> > rayA(rA0, dirA);
    return Op(rayA, rayB);
}

bool geo::Overlap2D::Op(const geo::Ray<geo::Vector2<float> >& rA, const geo::Ray<geo::Vector2<float> >& rB)
{
    Vector2<float> d = rA.orig_ - rB.orig_;
    float fDenom = cross(rA.dir_, rB.dir_);
    float fTA = cross(rB.dir_, d) / fDenom;
    float fTB = cross(rA.dir_, d) / fDenom;
    return fTA >= 0.0f && fTA < 1.0f && fTB >= 0.0f && fTB < 1.0f;
}

bool __cdecl geo::Overlap3D::Op(const geo::Sphere& rSphere, const geo::Ray<geo::Vector3<float> >& rRay)
{
    Vector3<float> d = rRay.orig_ - rSphere.center_;
    float fR2 = rSphere.radius_ * rSphere.radius_;
    float fC = dot(d, d) - fR2;
    if (fC < 0.0f)
    {
        return true;
    }

    Vector3<float> e = rRay.dir_ + rRay.orig_ - rSphere.center_;
    if (dot(e, e) - fR2 < 0.0f)
    {
        return true;
    }

    float fA = dot(rRay.dir_, rRay.dir_);
    float fB = rRay.dir_.y * d.y * 2.0f + rRay.dir_.x * d.x * 2.0f + rRay.dir_.z * d.z * 2.0f;
    float fDisc = fB * fB - fA * 4.0f * fC;
    if (fDisc < 0.0f)
    {
        return false;
    }

    float fRoot = sqrtf(fDisc);
    float fInv = 0.5f / fA;
    float fT1 = (fRoot - fB) * fInv;
    float fT2 = (-fB - fRoot) * fInv;
    if (fT1 > 0.0f && fT1 < 1.0f)
    {
        return true;
    }
    if (fT2 > 0.0f && fT2 < 1.0f)
    {
        return true;
    }
    return false;
}

bool geo::Overlap2D::Op(const geo::Circle& rCircle, const geo::Ray<geo::Vector2<float> >& rRay)
{
    geo::Ray<geo::Vector3<float> > ray(geo::Vector3<float>(rRay.orig_.x, rRay.orig_.y, 0.0f),
                                       geo::Vector3<float>(rRay.dir_.x, rRay.dir_.y, 0.0f));
    geo::Sphere sphere(geo::Vector3<float>(rCircle.center_.x, rCircle.center_.y, 0.0f), rCircle.radius_);
    return geo::Overlap3D::Op(sphere, ray);
}

namespace geo
{

void BasePoly3D::GetEdges(Ray<Vector3<float> >* pEdges) const
{
    for (int i = 0; i < numPoints_; ++i)
    {
        pEdges[i].orig_ = points_[i];
        pEdges[i].dir_ = points_[(i + 1) % numPoints_] - points_[i];
    }
}

void Frustum::GetBaseEdges(Ray<Vector3<float> >* pEdges) const
{
    Vector3<float> right = normalize(cross(up_, fwd_));
    pEdges[0].dir_ = fwd_ * far_ + up_ * height_ + right * width_;
    pEdges[1].dir_ = fwd_ * far_ - up_ * height_ + right * width_;
    pEdges[2].dir_ = fwd_ * far_ - up_ * height_ - right * width_;
    pEdges[3].dir_ = fwd_ * far_ + up_ * height_ - right * width_;
    pEdges[0].orig_ = center_;
    pEdges[1].orig_ = center_;
    pEdges[2].orig_ = center_;
    pEdges[3].orig_ = center_;
}

bool Overlap3D::Op(const ExtrudedPoly3D& rPoly, const Vector3<float>& rPoint)
{
    float fH = dot(rPoly.zaxis_, rPoint);
    if (fH < rPoly.min_ || fH > rPoly.max_)
    {
        return false;
    }

    if (rPoly.points_._numElements < 1)
    {
        return false;
    }
    BasePoly2D poly(rPoly);

    Vector2<float> pt;
    pt.x = dot(rPoint, rPoly.xaxis_);
    pt.y = dot(rPoint, rPoly.yaxis_);
    return PolyPoly2D::PointInPolyCN(pt, poly);
}

void BasePoly2D::GetEdges(Ray<Vector2<float> >* pEdges) const
{
    for (int i = 0; i < numPoints_; ++i)
    {
        pEdges[i].orig_ = points_[i];
        const Vector2<float>& rCur = points_[i];
        const Vector2<float>& rNext = points_[(i + 1) % numPoints_];
        Vector2<float> dir;
        dir.x = rNext.x - rCur.x;
        dir.y = rNext.y - rCur.y;
        pEdges[i].dir_ = dir;
    }
}

bool Overlap3D::Op(const ExtrudedPoly3D& rPoly, const Sphere& rSphere)
{
    const Vector3<float>& c = rSphere.center_;
    float fH = dot(c, rPoly.zaxis_);
    if (rPoly.min_ > fH + rSphere.radius_ || fH - rSphere.radius_ > rPoly.max_)
    {
        return false;
    }

    if (rPoly.points_._numElements < 1)
    {
        return false;
    }
    BasePoly2D poly(rPoly);

    if (Op(rPoly, c) == true)
    {
        return true;
    }

    Ray<Vector2<float> > edges[128];
    poly.GetEdges(edges);

    Vector2<float> center;
    center.x = dot(rPoly.xaxis_, c);
    center.y = dot(rPoly.yaxis_, c);
    Circle circle(center, rSphere.radius_);

    for (int i = 0; i < poly.numPoints_; ++i)
    {
        if (Overlap2D::Op(circle, edges[i]) == true)
        {
            return true;
        }
    }
    return false;
}

float Box::Volume()
{
    Vector3<float> size = max_ - min_;
    float fArea = Max_(size.x, 0.0f) * Max_(size.y, 0.0f);
    return fArea * Max_(size.z, 0.0f);
}

bool Intersect3D::Op(const Box& rA, const Box& rB, Box& rOut)
{
    rOut.min_ = Vector3<float>(Max_(rA.min_.x, rB.min_.x), Max_(rA.min_.y, rB.min_.y), Max_(rA.min_.z, rB.min_.z));
    rOut.max_ = Vector3<float>(Min_(rA.max_.x, rB.max_.x), Min_(rA.max_.y, rB.max_.y), Min_(rA.max_.z, rB.max_.z));
    return rOut.Volume() > 0.0f;
}

float SepDistance::Op(const Sphere& rA, const Sphere& rB)
{
    return length(rA.center_ - rB.center_) - rA.radius_ - rB.radius_;
}

void Frustum::GetLeftPlane(Plane& rPlane) const
{
    Vector3<float> side = normalize(cross(up_, fwd_)) * width_;
    Vector3<float> edge = normalize(fwd_ * far_ - side);
    rPlane.dir_ = normalize(cross(up_, edge));
    const float fDot = dot(rPlane.dir_, center_);
    rPlane.dist_ = fDot * -1.0f;
}

void Frustum::GetRightPlane(Plane& rPlane) const
{
    Vector3<float> side = normalize(cross(up_, fwd_));
    Vector3<float> edge = normalize(fwd_ * far_ + side * width_);
    rPlane.dir_ = normalize(cross(edge, up_));
    const float fDot = dot(rPlane.dir_, center_);
    rPlane.dist_ = fDot * -1.0f;
}

void Frustum::GetBottomPlane(Plane& rPlane) const
{
    Vector3<float> side = normalize(cross(up_, fwd_));
    Vector3<float> edge = normalize(fwd_ * far_ - up_ * height_);
    rPlane.dir_ = normalize(cross(edge, side));
    const float fDot = dot(rPlane.dir_, center_);
    rPlane.dist_ = fDot * -1.0f;
}

void Frustum::GetTopPlane(Plane& rPlane) const
{
    Vector3<float> side = normalize(cross(up_, fwd_));
    Vector3<float> edge = normalize(fwd_ * far_ + up_ * height_);
    rPlane.dir_ = normalize(cross(side, edge));
    const float fDot = dot(rPlane.dir_, center_);
    rPlane.dist_ = fDot * -1.0f;
}

void Frustum::GetPlanes_(Plane* pPlanes) const
{
    pPlanes[0].dir_ = fwd_;
    pPlanes[0].dist_ = (dot(pPlanes[0].dir_, center_) + near_) * -1.0f;
    Plane& rBack = pPlanes[1];
    rBack.dir_ = fwd_ * -1.0f;
    rBack.dist_ = (dot(rBack.dir_, center_) - far_) * -1.0f;
    GetLeftPlane(pPlanes[2]);
    GetRightPlane(pPlanes[3]);
    GetBottomPlane(pPlanes[4]);
    GetTopPlane(pPlanes[5]);
}

}

unsigned int geo::Classify3D::Op(const geo::Frustum& rFrustum, const geo::Sphere& rSphere)
{
    const geo::Plane* pPlanes = rFrustum.GetPlanes();
    unsigned int uResult = 1;
    for (int i = 0; i < 6; ++i)
    {
        float fD = geo::dot(pPlanes[i].dir_, rSphere.center_);
        float fNeg = -pPlanes[i].dist_;
        unsigned int uSide = (fD - rSphere.radius_ > fNeg ? 1 : 0) | (fNeg > rSphere.radius_ + fD ? 2 : 0);
        if (uSide == 2)
        {
            return 2;
        }
        if (uSide == 0)
        {
            uResult = 0;
        }
    }
    return uResult;
}

namespace geo
{

bool __cdecl Overlap_(const geo::Plane* pPlanes, const geo::Vector3<float>& rPoint)
{
    for (int i = 0; i < 6; ++i)
    {
        const float fDist = geo::dot(pPlanes[i].dir_, rPoint);
        if (!(fDist > -pPlanes[i].dist_))
        {
            return false;
        }
    }
    return true;
}
}

bool __cdecl geo::Intersect3D::Op(const geo::Plane& rPlane, const geo::Ray<geo::Vector3<float> >& rRay, geo::Vector3<float>& rHit)
{
    float fDenom = geo::dot(rPlane.dir_, rRay.dir_);
    if (!((float)fabs(fDenom - 0.0f)
          <= geo::Max_(geo::Max_((float)fabs(fDenom), (float)fabs(0.0f)), 1.0f) * 1.52587890625e-05f))
    {
        float fT = (-rPlane.dist_ - geo::dot(rPlane.dir_, rRay.orig_)) / fDenom;
        if (fT >= 0.0f - geo::Max_(geo::Max_((float)fabs(fT), (float)fabs(0.0f)), 1.0f) * 6.103515625e-05f)
        {
            if (geo::Max_(geo::Max_((float)fabs(fT), (float)fabs(1.0f)), 1.0f) * 6.103515625e-05f + 1.0f >= fT)
            {
                rHit = rRay.orig_ + rRay.dir_ * fT;
                return true;
            }
        }
    }
    return false;
}

bool __cdecl geo::Overlap3D::Op(const geo::Frustum& rFrustum, const geo::BasePoly3D& rPoly)
{
    const geo::Plane* pPlanes = rFrustum.GetPlanes();
    int iNumPoints = rPoly.numPoints_;
    for (int i = 0; i < iNumPoints; ++i)
    {
        if (geo::Overlap_(pPlanes, rPoly.points_[i]))
        {
            return true;
        }
    }

    geo::Ray<geo::Vector3<float> > edges[128];
    rPoly.GetEdges(edges);
    if (geo::Overlap_(rFrustum, edges, rPoly.numPoints_))
    {
        return true;
    }

    rFrustum.GetBaseEdges(edges);
    for (int i = 0; i < 4; ++i)
    {
        if (geo::Overlap3D::Op(rPoly, edges[i]))
        {
            return true;
        }
    }
    return false;
}

bool geo::Overlap3D::Op(const geo::Frustum& rFrustum, const geo::SphereBoundedPoly3D& rPoly)
{
    unsigned int uClass = geo::Classify3D::Op(rFrustum, rPoly.sphere_);
    if (uClass == 1)
    {
        return true;
    }
    if (uClass == 2)
    {
        return false;
    }
    return geo::Overlap3D::Op(rFrustum, (const geo::BasePoly3D&)rPoly);
}

namespace geo
{

bool Overlap3D::Op(const BasePoly3D& rPoly, const Ray<Vector3<float> >& rRay)
{
    if (rPoly.numPoints_ < 3)
    {
        return false;
    }

    Plane plane(rPoly);
    Vector3<float> hit;
    if (!geo::Intersect3D::Op(plane, rRay, hit))
    {
        return false;
    }

    Vector3<float> skew(0.353234f, 1.2242f, 0.98245f);
    Vector3<float> axis1 = normalize(cross(plane.dir_, normalize(skew)));
    Vector3<float> yaxis = normalize(cross(plane.dir_, axis1));
    Vector3<float> xaxis;
    xaxis = normalize(cross(plane.dir_, yaxis));

    Vector2<float> points[256];
    BasePoly2D poly2(points, rPoly.numPoints_);
    geo::Transform::Op(rPoly, poly2, xaxis, yaxis);

    Vector2<float> pt;
    pt.x = dot(xaxis, hit);
    pt.y = dot(yaxis, hit);
    return PolyPoly2D::PointInPolyCN(pt, poly2);
}

}
