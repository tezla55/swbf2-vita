#include <math.h>

#include "PblVector.h"
#include "PblMatrix.h"

const PblBox PblBox::GetTransformedBox(const PblMatrix& m) const
{
    PblVector3 vMin = m.GetTranslation();
    PblVector3 vMax = vMin;
    for (int i = 0; i < 3; ++i)
    {
        const float _vMax_i = _vMax[i];
        const float _vMin_i = _vMin[i];
        for (int j = 0; j < 3; ++j)
        {
            if (m(i, j) >= 0.0f)
            {
                vMax[j] += m(i, j) * _vMax_i;
                vMin[j] += m(i, j) * _vMin_i;
            }
            else
            {
                vMax[j] += m(i, j) * _vMin_i;
                vMin[j] += m(i, j) * _vMax_i;
            }
        }
    }
    return PblBox(vMin, vMax);
}

PblVector3 gVectorUnitX(1.0f, 0.0f, 0.0f);

PblVector3 gVectorUnitY(0.0f, 1.0f, 0.0f);

PblVector3 gVectorUnitZ(0.0f, 0.0f, 1.0f);

float PblVector3::GetX() const
{
    return x;
}

float PblVector3::GetY() const
{
    return y;
}

float PblVector3::GetZ() const
{
    return z;
}
