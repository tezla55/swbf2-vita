#include "PblCatmullRom.h"

void PblCatmullRom::CalculatePoint(float t, PblVector3& vResult) const
{
    CalculatePoint(t, PblVector3(mPoints[0]), PblVector3(mPoints[1]),
                   PblVector3(mPoints[2]), PblVector3(mPoints[3]), vResult);
}

PblCatmullRom::PblCatmullRom()
{
    for (int i = 0; i < 4; ++i)
    {
        PblVector3& p = mPoints[i];
        p.x = p.y = p.z = 0.0f;
    }
}

PblVector3* PblCatmullRom::GetControlPoints()
{
    return mPoints;
}

const PblVector3* PblCatmullRom::GetControlPoints() const
{
    return mPoints;
}

void PblCatmullRom::AddPoint(const PblVector3& vPoint)
{
    mPoints[0] = mPoints[1];
    mPoints[1] = mPoints[2];
    mPoints[2] = mPoints[3];
    mPoints[3] = vPoint;
}

void PblCatmullRom::CalculateFirstDerivative(float t, PblVector3& vResult) const
{
    CalculateFirstDerivative(t, mPoints[0], mPoints[1], mPoints[2], mPoints[3], vResult);
}

void PblCatmullRom::CalculateFirstDerivative(float t, const PblVector3& p0, const PblVector3& p1,
                                             const PblVector3& p2, const PblVector3& p3,
                                             PblVector3& vResult)
{
    PblVector3 c2 = -0.5f * p0 + 0.5f * p2;
    PblVector3 c3 = 1.0f * p0 + -2.5f * p1 + 2.0f * p2 + -0.5f * p3;
    PblVector3 c4 = -0.5f * p0 + 1.5f * p1 + -1.5f * p2 + 0.5f * p3;
    vResult = ((3.0f * c4) * t + 2.0f * c3) * t + c2;
}

void PblCatmullRom::CalculatePoint(float t, const PblVector3& p0, const PblVector3& p1,
                                   const PblVector3& p2, const PblVector3& p3,
                                   PblVector3& vResult)
{
    PblVector3 c1 = 1.0f * p1;
    PblVector3 c2 = -0.5f * p0 + 0.5f * p2;
    PblVector3 c3 = 1.0f * p0 + -2.5f * p1 + 2.0f * p2 + -0.5f * p3;
    PblVector3 c4 = -0.5f * p0 + 1.5f * p1 + -1.5f * p2 + 0.5f * p3;
    vResult = ((c4 * t + c3) * t + c2) * t + c1;
}

void PblCatmullRom::Init(const PblVector3& p0, const PblVector3& p1, const PblVector3& p2, const PblVector3& p3)
{
    mPoints[0] = p0;
    mPoints[1] = p1;
    mPoints[2] = p2;
    mPoints[3] = p3;
}
