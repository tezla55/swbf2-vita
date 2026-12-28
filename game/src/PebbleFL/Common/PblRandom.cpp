#include "PblRandom.h"

#include <math.h>

PblRandom PblRandom::_Global(0x94153A94u);

PblRandom PblRandom::_Sim;

float PblRandom::GetGlobalFloat()
{
    return _Global.GetFloat();
}

int sHasCachedNormal;

float sCachedNormal;

float PblRandom::GetNormal()
{
    if (!sHasCachedNormal)
    {
        float fV1, fV2, fRsq;
        do
        {
            fV1 = GetFloat() * 2.0f - 1.0f;
            fV2 = GetFloat() * 2.0f - 1.0f;
            fRsq = fV2 * fV2 + fV1 * fV1;
        } while (fRsq >= 1.0f || fRsq == 0.0f);

        float fFac = (float)sqrt((double)((float)log((double)fRsq) * -2.0f / fRsq));
        sHasCachedNormal = 1;
        sCachedNormal = fFac * fV1;
        return fFac * fV2;
    }

    sHasCachedNormal = 0;
    return sCachedNormal;
}
