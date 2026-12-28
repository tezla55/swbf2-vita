#include <math.h>
#include "PblMath.h"
#include "PblQuaternion.h"
#include "PblVector.h"

#define TABLE_SIZE 2048
#define TABLE_MASK (TABLE_SIZE - 1)

class SinCosTable
{
public:
    SinCosTable();

    struct SinCos
    {
        float fSin;
        float fCos;
    };

    SinCos _Data[TABLE_SIZE];
};

SinCosTable::SinCosTable()
{
    int i;
    for (i = 0; i < TABLE_SIZE; ++i)
    {
        const double fAngle = (float)i * (3.141592654f * 2.0f / (float)TABLE_SIZE);
        _Data[i].fSin = ::sin(fAngle);
        _Data[i].fCos = ::cos(fAngle);
    }
}

SinCosTable _TheSinCosTable;

float PblMath::Atan2(float y, float x)
{
    return atan2f(y, x);
}

float PblMath::Sin(float fAngle)
{
    const float fIndex = fAngle * ((float)TABLE_SIZE / PblMath::fTwoPi);
    const int i = (int)fIndex;
    const float fFrac = fIndex - (float)i;
    const int i0 = i & TABLE_MASK;
    const int i1 = (i0 + 1) & TABLE_MASK;

    return _TheSinCosTable._Data[i0].fSin * (1.0f - fFrac)
         + _TheSinCosTable._Data[i1].fSin * fFrac;
}

float PblMath::Cos(float fAngle)
{
    const float fIndex = fAngle * ((float)TABLE_SIZE / PblMath::fTwoPi);
    const int i = (int)fIndex;
    const float fFrac = fIndex - (float)i;
    const int i0 = i & TABLE_MASK;
    const int i1 = (i0 + 1) & TABLE_MASK;

    return _TheSinCosTable._Data[i0].fCos * (1.0f - fFrac)
         + _TheSinCosTable._Data[i1].fCos * fFrac;
}

void PblMath::SinCos(float* pSin, float* pCos, float fAngle)
{
    const float fIndex = fAngle * ((float)TABLE_SIZE / PblMath::fTwoPi);
    const int i = (int)fIndex;
    const float fFrac = fIndex - (float)i;
    const int i0 = i & TABLE_MASK;
    const int i1 = (i0 + 1) & TABLE_MASK;

    *pSin = _TheSinCosTable._Data[i0].fSin * (1.0f - fFrac)
          + _TheSinCosTable._Data[i1].fSin * fFrac;
    *pCos = _TheSinCosTable._Data[i0].fCos * (1.0f - fFrac)
          + _TheSinCosTable._Data[i1].fCos * fFrac;
}

PblQuaternion sNegativeXRotation80 = PblQuaternion(PblVector3(-1.0f, 0.0f, 0.0f), 1.3962634f);
