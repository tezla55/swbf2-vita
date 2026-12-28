#include "PebbleFL/Common/PblMath.h"
#include <math.h>

#include "Restrictor.h"

void Restrictor::RestrictMovement(PblVector3& vMovement)
{
    if (mNumRestrictions > 0)
    {
        for (int i = 0; i < mNumRestrictions; ++i)
        {
            const PblVector3& vNormal = mRestrictions[i];
            float fDot = DotProduct(vNormal, vMovement);
            if (fDot < 0.0f)
            {
                vMovement -= vNormal * fDot;
            }
        }
    }
}

PblVector3 Restrictor::GetRestrictedMovement(const PblVector3& vDir, float fDist)
{
    return PblVector3(vDir.x * fDist, vDir.y * fDist, vDir.z * fDist);
}

PblVector3 Restrictor::RestrictMovement(const PblVector3& vDir, float& fDist)
{
    if (mNumRestrictions == 0 || fDist > 5.0f)
    {
        return vDir;
    }

    PblVector3 vResult = vDir;
    for (int i = 0; i < mNumRestrictions; ++i)
    {
        const PblVector3& vNormal = mRestrictions[i];
        float fDot = vNormal.x * vResult.x + vNormal.y * vResult.y + vNormal.z * vResult.z;
        if (fDot < 0.0f)
        {
            vResult.x = vResult.x - vNormal.x * fDot;
            vResult.y = vResult.y - vNormal.y * fDot;
            vResult.z = vResult.z - vNormal.z * fDot;
            float fLength = PblMath::Sqrt(vResult.x * vResult.x + vResult.y * vResult.y + vResult.z * vResult.z);
            if (fLength > 0.0f)
            {
                float fInv = 1.0f / fLength;
                vResult.x = fInv * vResult.x;
                vResult.y = fInv * vResult.y;
                vResult.z = fInv * vResult.z;
                fDist = fDist / fLength;
            }
        }
    }
    return vResult;
}
