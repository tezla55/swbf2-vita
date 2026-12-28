#include "Battlefront2/Source/SkyStars.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

#include <string.h>
#include <stdio.h>
#include <math.h>
#include <stdlib.h>
extern "C" void Stage2Log(const char* fmt, ...);
extern float g_r0StarCam[11];

extern "C" int g_r0StarOld;
static int R0StarQuadOld()
{
    if (g_r0StarOld) return 1;
    static int s_old = -1;
    if (s_old < 0)
    {
        FILE* f = fopen("ux0:data/swbf2/starquadold.txt", "rb");
        if (f) fclose(f);
        s_old = f ? 1 : 0;
        Stage2Log("R0STARQUAD stars drawn as small quads: %s", s_old ? "OFF (starquadold.txt)" : "on");
    }
    return s_old;
}
int R0StarQuadOn() { return !R0StarQuadOld(); }

void SkyStars::_PlatformInit()
{
    m_pShader = pcRedShader::Create(0xe8651328u  , 0x102, 0, 0, 0x40,
                                    RedColor::WHITE, RedColor::BLACK, 32.0f);
}

void SkyStars::_PlatformCleanup()
{
    if (m_pShader)
    {
        m_pShader->Release();
        m_pShader = 0;
    }
}

extern "C" int g_r0StarJoinOld;
struct R0Seen { SkyStars::Star* pStars; unsigned int uiNum, uiCap; };
static R0Seen s_aSeen[2];
void SkyStars::_PlatformEndFields(int iHalf, const PblMatrix& mMatrix) const
{
    R0Seen& seen = s_aSeen[iHalf];
    const unsigned int uiSeen = seen.uiNum;
    seen.uiNum = 0;
    if (!uiSeen) return;
    const float fSy = iHalf ? -1.0f : 1.0f, fHalf = 0.75f * 2.0f * g_r0StarCam[6] / 544.0f, fA = 1.5197f * fHalf, fB = 0.8774f * fHalf;
    const float* const cam = g_r0StarCam;
    const PblVector3 vX(cam[0], cam[1] * fSy, cam[2]), vY(cam[3], cam[4] * fSy, cam[5]);
    pcRedPrimitive* pTris = pcRedPrimitive::Create(D3DPT_TRIANGLELIST, 0x102, 16, uiSeen * 3, 0, false);
    if (!pTris) return;
    pTris->m_bbox = PblBox(-1.5f, -0.5f, -1.5f, 1.5f, 1.5f, 1.5f);
    Star* pOut = (Star*)pTris->BeginVertexData();
    if (!pOut) { pTris->Release(); return; }
    const PblVector3 o0 = vX * -fA - vY * fB, o1 = vX * fA - vY * fB, o2 = vY * (2.0f * fB);
    const Star* pStar = seen.pStars;
    for (unsigned int i = 0; i < uiSeen; ++i, ++pStar, pOut += 3)
    {
        pOut[0].vPos = pStar->vPos + o0; pOut[0].color = pStar->color;
        pOut[1].vPos = pStar->vPos + o1; pOut[1].color = pStar->color;
        pOut[2].vPos = pStar->vPos + o2; pOut[2].color = pStar->color;
    }
    pTris->EndVertexData();
    RedRenderer::pcRenderPrimitive(pTris, m_pShader, mMatrix, m_color, 0x20211u, 0, 0, 0);
    pTris->Release();
}

void SkyStars::_PlatformRenderField(const StarField& field, unsigned int,
                                    const PblMatrix** ppMatrices, int iNumMatrices) const
{
    const PblBox box(-1.5f, -0.5f, -1.5f, 1.5f, 1.5f, 1.5f);
    if (!R0StarQuadOld() && field.uiNumStars)
    {

        const float fHalf = 0.75f * 2.0f * g_r0StarCam[6] / 544.0f;
        const float* const cam = g_r0StarCam;
        const bool bTwinkle = m_fTwinkleFactor > 0.0f;
        const float fCycle = m_fTwinkleTimer * m_fTwinkleFrequency;
        const unsigned int uCycle = (unsigned int)fCycle;
        const float fFraction = fCycle - (float)uCycle;
        static unsigned s_uiLog = 0;
        for (int m = 0; m < iNumMatrices; ++m)
        {

            const bool bBottom = ppMatrices[m]->m[1][1] < 0.0f;
            const float fSy = bBottom ? -1.0f : 1.0f;
            R0Seen& seen = s_aSeen[bBottom ? 1 : 0];
            if (seen.uiNum && seen.uiNum + field.uiNumStars > 6000) _PlatformEndFields(bBottom ? 1 : 0, *ppMatrices[m]);
            if (seen.uiCap < seen.uiNum + field.uiNumStars)
            {
                const unsigned int uiCap = seen.uiNum + field.uiNumStars + 1000;
                Star* pNew = (Star*)realloc(seen.pStars, uiCap * sizeof(Star));
                if (!pNew) continue;
                seen.pStars = pNew; seen.uiCap = uiCap;
            }
            Star* pOut = seen.pStars + seen.uiNum;
            const float x0 = cam[0], x1 = cam[1] * fSy, x2 = cam[2], y0 = cam[3], y1 = cam[4] * fSy, y2 = cam[5], f0 = cam[7], f1 = cam[8] * fSy, f2 = cam[9];
            const float fW = cam[10] * 1.02f, fH = cam[6] * 1.02f;
            unsigned int uSeed1 = (uCycle + 1) ^ 0xc71c2830u, uSeed0 = uCycle ^ 0xc71c2830u;
            const Star* pStar = field.aStar;
            for (unsigned int i = 0; i < field.uiNumStars; ++i, ++pStar)
            {

                const unsigned int uS0 = uSeed0, uS1 = uSeed1;
                uSeed0 = uS0 * (1664525u * 1664525u) + (1013904223u * 1664525u + 1013904223u);
                uSeed1 = uS1 * (1664525u * 1664525u) + (1013904223u * 1664525u + 1013904223u);
                const float px = pStar->vPos.x, py = pStar->vPos.y, pz = pStar->vPos.z;
                const float d = px * f0 + py * f1 + pz * f2;
                if (d <= 0.0f) continue;
                if (fabsf(px * x0 + py * x1 + pz * x2) > d * fW + 0.005f || fabsf(px * y0 + py * y1 + pz * y2) > d * fH + 0.005f) continue;
                *pOut = *pStar;
                if (bTwinkle)
                {
                    const unsigned int uA0 = uS0 * 1664525u + 1013904223u, uA1 = uS1 * 1664525u + 1013904223u;
                    const unsigned int uRand0 = ((uA0 >> 16) | (uSeed0 & 0xffff01ffu)) >> 9 | 0x3f800000u;
                    const unsigned int uRand1 = ((uA1 >> 16) | (uSeed1 & 0xffff01ffu)) >> 9 | 0x3f800000u;
                    float fRand0, fRand1;
                    memcpy(&fRand0, &uRand0, sizeof(fRand0));
                    memcpy(&fRand1, &uRand1, sizeof(fRand1));
                    const float fRandom = (fRand0 - 1.0f) * (1.0f - fFraction) + (fRand1 - 1.0f) * fFraction;
                    const float fDim = fRandom * m_fTwinkleFactor * (1.0f - py * 0.5f);
                    pOut->color.a = (unsigned char)(int)((1.0f - fDim) * pOut->color.a);
                }
                if (pOut->color.a) ++pOut;
            }
            const unsigned int uiNow = (unsigned int)(pOut - seen.pStars);
            if (s_uiLog < 5) { ++s_uiLog; Stage2Log("R0STARQUAD field stars=%u in view=%u half=%.5f twinkle=%.2f", field.uiNumStars, uiNow - seen.uiNum, fHalf, m_fTwinkleFactor); }
            seen.uiNum = uiNow;
            if (g_r0StarJoinOld) _PlatformEndFields(bBottom ? 1 : 0, *ppMatrices[m]);
        }
        return;
    }
    pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(D3DPT_POINTLIST, 0x102, 16,
                                                         field.uiNumStars, 0, false);
    pPrimitive->m_bbox = box;
    Star* pVertices = (Star*)pPrimitive->BeginVertexData();
    if (!pVertices)
    {
        return;
    }

    memcpy(pVertices, field.aStar, field.uiNumStars * sizeof(Star));
    if (m_fTwinkleFactor > 0.0f)
    {
        float fCycle = m_fTwinkleTimer * m_fTwinkleFrequency;
        unsigned int uCycle = (unsigned int)fCycle;
        unsigned int uSeed1 = (uCycle + 1) ^ 0xc71c2830u;
        unsigned int uSeed0 = uCycle ^ 0xc71c2830u;
        float fFraction = fCycle - (float)uCycle;
        Star* pVertex = pVertices;
        for (unsigned int i = 0; i < field.uiNumStars; ++i, ++pVertex)
        {
            uSeed0 = uSeed0 * 1664525u + 1013904223u;
            unsigned int uRand0 = uSeed0 >> 16;
            uSeed0 = uSeed0 * 1664525u + 1013904223u;
            uRand0 = (uRand0 | (uSeed0 & 0xffff01ffu)) >> 9 | 0x3f800000u;
            float fRand0;
            memcpy(&fRand0, &uRand0, sizeof(fRand0));

            uSeed1 = uSeed1 * 1664525u + 1013904223u;
            unsigned int uRand1 = uSeed1 >> 16;
            uSeed1 = uSeed1 * 1664525u + 1013904223u;
            uRand1 = (uRand1 | (uSeed1 & 0xffff01ffu)) >> 9 | 0x3f800000u;
            float fRand1;
            memcpy(&fRand1, &uRand1, sizeof(fRand1));

            float fRandom = (fRand0 - 1.0f) * (1.0f - fFraction)
                          + (fRand1 - 1.0f) * fFraction;
            float fDim = fRandom * m_fTwinkleFactor * (1.0f - field.aStar[i].vPos.y * 0.5f);
            pVertex->color.a = (unsigned char)(int)((1.0f - fDim) * pVertex->color.a);
        }
    }

    pPrimitive->EndVertexData();
    for (int i = 0; i < iNumMatrices; ++i)
    {
        RedRenderer::pcRenderPrimitive(pPrimitive,
                                       m_pShader,
                                       *ppMatrices[i],
                                       m_color,
                                       0x20211u, 0, 0, 0);
    }
    pPrimitive->Release();
}
