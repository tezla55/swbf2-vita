
#ifndef R0_MIXFAST_H
#define R0_MIXFAST_H
#include <string.h>
typedef short R0V4h __attribute__((vector_size(8)));
typedef int R0V4i __attribute__((vector_size(16)));

static inline void R0MixMonoRef(const short* pData, int* pMix, unsigned int uiFrames, int* pGain, int iTarget0, int iTarget1, unsigned int uiRate)
{
    int iGain0 = pGain[0] >> 16, iGain1 = pGain[1] >> 16;
    pGain[0] += (iTarget0 - pGain[0]) >> uiRate;
    pGain[1] += (iTarget1 - pGain[1]) >> uiRate;
    while (uiFrames--)
    {
        pMix[0] += (*pData * iGain0) >> 15;
        iGain0 = pGain[0] >> 16;
        pGain[0] += (iTarget0 - pGain[0]) >> uiRate;
        pMix[1] += (*pData * iGain1) >> 15;
        iGain1 = pGain[1] >> 16;
        pGain[1] += (iTarget1 - pGain[1]) >> uiRate;
        pMix += 2;
        ++pData;
    }
}

static inline void R0MixMono(const short* __restrict pData, int* __restrict pMix, unsigned int uiFrames, int* __restrict pGain, int iTarget0, int iTarget1, unsigned int uiRate)
{
    int iG0 = pGain[0], iG1 = pGain[1];
    while (uiFrames)
    {
        const int iStep0 = (iTarget0 - iG0) >> uiRate, iStep1 = (iTarget1 - iG1) >> uiRate;
        if ((iStep0 | iStep1) == 0)
        {
            break;
        }
        const int iData = *pData++;
        pMix[0] += (iData * (iG0 >> 16)) >> 15;
        pMix[1] += (iData * (iG1 >> 16)) >> 15;
        pMix += 2;
        iG0 += iStep0;
        iG1 += iStep1;
        --uiFrames;
    }
    const int iGain0 = iG0 >> 16, iGain1 = iG1 >> 16;
    if (uiFrames && (iGain0 | iGain1) == 0)
    {
        uiFrames = 0;
    }
    for (; uiFrames >= 4; uiFrames -= 4, pData += 4, pMix += 8)
    {
        R0V4h vIn;
        R0V4i vA, vB;
        memcpy(&vIn, pData, sizeof(vIn));
        memcpy(&vA, pMix, sizeof(vA));
        memcpy(&vB, pMix + 4, sizeof(vB));
        const R0V4i vData = __builtin_convertvector(vIn, R0V4i);
        const R0V4i vL = (vData * iGain0) >> 15, vR = (vData * iGain1) >> 15;
        const R0V4i vLo = { 0, 4, 1, 5 }, vHi = { 2, 6, 3, 7 };
        vA += __builtin_shuffle(vL, vR, vLo);
        vB += __builtin_shuffle(vL, vR, vHi);
        memcpy(pMix, &vA, sizeof(vA));
        memcpy(pMix + 4, &vB, sizeof(vB));
    }
    for (; uiFrames; --uiFrames, ++pData, pMix += 2)
    {
        pMix[0] += (*pData * iGain0) >> 15;
        pMix[1] += (*pData * iGain1) >> 15;
    }
    pGain[0] = iG0 + ((iTarget0 - iG0) >> uiRate);
    pGain[1] = iG1 + ((iTarget1 - iG1) >> uiRate);
}

static inline void R0MixOut(int* __restrict pSum, short* __restrict pOut, unsigned int uiSamples)
{
    for (; uiSamples >= 4; uiSamples -= 4, pSum += 4, pOut += 4)
    {
        const R0V4i vMax = { 0x7FFF, 0x7FFF, 0x7FFF, 0x7FFF }, vMin = { -0x8000, -0x8000, -0x8000, -0x8000 }, vZero = { 0, 0, 0, 0 };
        R0V4i v, vM;
        memcpy(&v, pSum, sizeof(v));
        vM = v > vMax; v = (v & ~vM) | (vMax & vM);
        vM = v < vMin; v = (v & ~vM) | (vMin & vM);
        const R0V4h vOut = __builtin_convertvector(v, R0V4h);
        memcpy(pOut, &vOut, sizeof(vOut));
        memcpy(pSum, &vZero, sizeof(vZero));
    }
    for (; uiSamples; --uiSamples)
    {
        const int i = *pSum;
        *pOut++ = (short)(i > 0x7FFF ? 0x7FFF : i < -0x8000 ? -0x8000 : i);
        *pSum++ = 0;
    }
}
#endif
