#include "RedShadowBlob.h"
#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblMath.h"

RedShadowBlob* RedShadowBlob::sInstance;

PblRandom shadowBlobRandom;

bool RedShadowBlob::Create()
{
    return false;
}

float gShadowBlurNeighborWeight = 0.1f;

int gShadowBlurPassCount = 3;

void RedShadowBlob::Update()
{
    for (int row = 0; row < 15; ++row)
    {
        for (int col = 0; col < 20; ++col)
        {
            mData[col][row].blurValue = mData[col][row].intensity = mData[col][row].setValue;
        }
    }

    const int iNumPasses = gShadowBlurPassCount;
    const float fWeight = gShadowBlurNeighborWeight;
    for (int pass = 0; pass < iNumPasses; ++pass)
    {
        for (int row = 1; row < 14; ++row)
        {
            for (int col = 1; col < 19; ++col)
            {
                float intensity = mData[col + 1][row].blurValue * fWeight;
                intensity += mData[col][row].intensity;
                intensity += mData[col][row + 1].blurValue * fWeight;
                intensity += mData[col - 1][row].blurValue * fWeight;
                intensity += mData[col][row - 1].blurValue * fWeight;
                intensity = Min(intensity, 1.0f);
                mData[col][row].intensity = intensity;
            }
        }
        for (int row = 1; row < 14; ++row)
        {
            for (int col = 1; col < 19; ++col)
            {
                mData[col][row].blurValue = mData[col][row].intensity;
            }
        }
    }

    for (int row = 0; row < 15; ++row)
    {
        for (int col = 0; col < 20; ++col)
        {
            float& value = mData[col][row].setValue;
            value += (0.0f - value) * 0.02f;
        }
    }
    SetZOrder(0xfe);
}

bool RedShadowBlob::Destroy()
{
    if (!RedShadowBlob::sInstance)
    {
        return false;
    }
    delete RedShadowBlob::sInstance;
    RedShadowBlob::sInstance = 0;
    return true;
}
