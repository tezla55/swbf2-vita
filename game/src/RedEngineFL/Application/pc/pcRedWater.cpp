#include <d3d9.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

#include "RedEngineFL/Application/RedWater.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedMaterial.h"
#include "RedEngineFL/Graphics/PC/pcRedIndexBuffer.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexBuffer.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcClearShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcNormalMapAdderShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcOceanShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcPreReflectionShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcWaterShader.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblRandom.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "pcFLRender.h"

void __cdecl RedWater::pcBeginVisibilityTest(unsigned int uiID)
{
    IDirect3DQuery9*& query = RedWater::m_aVisibilityCache[uiID - 1].pVisibilityQuery;
    if (!query)
    {
        RedRenderer::pcGetDevice()->CreateQuery(D3DQUERYTYPE_OCCLUSION, &query);
    }
    query->Issue(D3DISSUE_BEGIN);
}

bool RedWater::pcDeviceSupportsVisibilityTesting()
{
    return RedRenderer::pcGetDevice()->CreateQuery(D3DQUERYTYPE_OCCLUSION, 0) == D3D_OK;
}

unsigned int __cdecl RedWater::pcGetVisibilityTestResult(unsigned int uiID)
{
    unsigned int visible = 0;
    IDirect3DQuery9* query = RedWater::m_aVisibilityCache[uiID - 1].pVisibilityQuery;
    if (!query || query->GetData(&visible, sizeof(visible), 0) != D3D_OK)
    {
        return 100;
    }
    return visible;
}

void __cdecl RedWater::pcEndVisibilityTest(unsigned int uiID)
{
    RedWater::m_aVisibilityCache[uiID - 1].pVisibilityQuery->Issue(D3DISSUE_END);
}

float RedWater::m_fresnelMin;

float RedWater::m_fresnelMax;

unsigned int RedWater::m_uiSpecularMaskTextures[50];

unsigned int RedWater::m_uiNumSpecularMaskTextures;

float RedWater::m_fSpecularMaskTexturesFrameRate;

unsigned int RedWater::m_uiBumpMapTextures[50];

unsigned int RedWater::m_uiNumBumpMapTextures;

float RedWater::m_fBumpMapTexturesFrameRate;

unsigned int RedWater::m_uiNormalMapTextures[50];

unsigned int RedWater::m_uiNumNormalMapTextures;

float RedWater::m_fNormalMapTexturesFrameRate;

float RedWater::m_fSpecularMaskTileU;

float RedWater::m_fSpecularMaskTileV;

float RedWater::m_fSpecularMaskScrollU;

float RedWater::m_fSpecularMaskScrollV;

float RedWater::m_farSceneRange;

char RedWater::m_reflectionID;

bool RedWater::m_bEnableVisibilityTest;

pcRedPrimitive* RedWater::m_pLowResPrim;

pcRedPrimitive* RedWater::m_pHighResPrim;

RedWater::VisibilityCacheEntryT* RedWater::m_aVisibilityCache;

unsigned int RedWater::m_uiVisibilityCacheSize;

unsigned int RedWater::m_uiVisibilityCacheSize_FarScene;

RedColor RedWater::m_refractionColor;

RedColor RedWater::m_reflectionColor;

RedColor RedWater::m_underwaterColor;

static bool bEnable = true;

static const float WATEREVENT_MAX_VISIBLE_DISTANCE = 120.0f;

static float WATEREVENT_MAX_VISIBLE_DISTANCESQR =
    WATEREVENT_MAX_VISIBLE_DISTANCE * WATEREVENT_MAX_VISIBLE_DISTANCE;

static float WATERSPLASH_OUTER_ANGLE = 0.78539819f;

static float WATERSPLASH_INNER_ANGLE = 1.4835298f;

static const float WATERRING_SPEED = 1.5f;
static const float WATERRING_MAX_ALPHA = 0.75f;
static const float WATERRING_MAX_ALPHA_AT_TIME = 0.15f;
static const float WATERRING_MAX_ALPHA_AT_LIFETIME = 3.0f;
static const float WATERRING_HEIGHT_BIAS = 0.01f;

static const float WATERRING_INNERWIDTH = 0.35f;
static const float WATERRING_OUTERWIDTH = 0.35f;
static const float WATERDISTORTIONRING_INNERWIDTH = 1.0f;
static const float WATERDISTORTIONRING_OUTERWIDTH = 0.5f;
static const float WATERSPLASH_MAX_SEGMENTS_RADIUS = 2.0f;

static float WATERRING_TEX_STEP = 0.25f;

static float WATERRING_SPEEDINV = 1.0f / WATERRING_SPEED;

static float WATERRING_MAX_ALPHASCALE_BEFORE_TIME = 1.0f / WATERRING_MAX_ALPHA_AT_TIME;

static float WATERRING_MAX_ALPHASCALE_AFTER_TIME = 1.0f / (1.0f - WATERRING_MAX_ALPHA_AT_TIME);

static float WATERSPLASH_MAX_SEGMENTS_RADIUSINV = 1.0f / WATERSPLASH_MAX_SEGMENTS_RADIUS;

static RedColor WATERSPLASH_COLOR = RedColor::LTGREY;

bool s_bWaterShaderSetupPending = true;

static pcWaterShader* s_pNormalWaterShader;

static pcOceanShader* s_pOceanWaterShader;

static pcRedShader* s_pWaterSplashShader;

static pcRedShader* s_pWaterRingShader;

static pcPreReflectionShader* s_pPreReflectionShader;

static pcNormalMapAdderShader* s_pNormalMapAdderShader;

static pcNormalMapAdderShader* s_pWaterDistortionRingShader;

static pcClearShader* s_pUnderWaterShader;

unsigned int kuiNormalMapAdderShader = PblHash("NormalMapAdder");

unsigned int kuiOceanShader = PblHash("Ocean");

unsigned int kuiPreReflectionShader = PblHash("PreReflection");

unsigned int kuiUnderWaterShader = PblHash("Clear");

unsigned int kuiWaterDistortionRingTextureHash = PblHash("fx_ringbump");

unsigned int kuiWaterRingShader = PblHash("Particle");

unsigned int kuiWaterRingTextureHash = PblHash("FXrippl1");

unsigned int kuiWaterShader = PblHash("Water");

unsigned int kuiWaterSplashShader = PblHash("Particle");

unsigned int kuiWaterSplashTextureHash = PblHash("fx_splash");

static const float kInv255 = 1.0f / 255.0f;

struct CompressedOceanVertex
{
    CompressedPos pos;
    CompressedNormal normal;
    RedColor color;
    CompressedTexCoord uv;
};

struct OceanVertex
{
    PosXYZ pos;
    NormalXYZ normal;
    RedColor color;
    TexCoord uv;
};
struct CompressedWaterVertex
{
    CompressedPos pos;
    CompressedNormal normal;
    CompressedTexCoord uv;
};
struct WaterVertex
{
    PosXYZ pos;
    NormalXYZ normal;
    TexCoord uv;
};
struct CompressedWaterRingVertex
{
    CompressedPos pos;
    RedColor color;
    CompressedTexCoord uv;
};
struct WaterRingVertex
{
    PosXYZ pos;
    RedColor color;
    TexCoord uv;
};

template <class T, unsigned int FORMAT>
pcRedPrimitive* RedWater::pcCreateDynamicPatchPrimitive(
    PblVector3* pPositions, PblVector3* pNormals, unsigned int uiPointsX,
    unsigned int uiPointsZ, unsigned int uiStep)
{
    unsigned int uiNumX = (uiPointsX - 1) / uiStep + 1;
    unsigned int uiNumZ = (uiPointsZ - 1) / uiStep + 1;
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, FORMAT, sizeof(T),
                                                   uiNumX * uiNumZ,
                                                   2 * ((uiNumX - 1) * uiNumZ + uiNumX) - 4,
                                                   false);
    T* pVert = (T*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return pPrim;
    }

    PblBox box;
    box._vMin.x = 0.0f;
    box._vMin.y = m_fWaterHeightOffset + m_waterHeight + m_minPatchHeight;
    box._vMin.z = 0.0f;
    PblVector3 vSize(m_metersPerPatch + 0.001f, m_maxPatchHeight - m_minPatchHeight,
                     m_metersPerPatch + 0.001f);
    box._vMax = PblVector3(box._vMin.x + vSize.x, box._vMin.y + vSize.y,
                           box._vMin.z + vSize.z);
    pPrim->m_bbox = box;
    CompressedPos::SetBoundingBox(box);
    float fHeightScale = box._vMax.y - box._vMin.y;
    float fHeightBase = box._vMin.y;
    for (unsigned int x = 0; x < uiPointsX; x += uiStep)
    {
        for (unsigned int z = 0; z < uiPointsZ; z += uiStep)
        {
            unsigned int i = z + x * m_pointsPerPatchZ;
            const PblVector3& pos = pPositions[i];
            const PblVector3& normal = pNormals[i];
            pVert->pos.SetPos(pos.x * m_metersPerPatch, fHeightScale * pos.y + fHeightBase,
                              pos.z * m_metersPerPatch);
            pVert->normal.SetNormal(normal);
            pVert->uv.SetUV(pos.x, pos.z);
            pVert->color = RedColor(RedColor::WHITE, m_foamIntensity[i]);
            ++pVert;
        }
    }
    pPrim->EndVertexData();

    unsigned short* pIndex = pPrim->BeginIndexData();
    unsigned int n = 0;
    for (unsigned int x = 0; x < uiNumX - 1; ++x)
    {
        unsigned int z;
        for (z = 0; z < uiNumZ; ++z)
        {
            pIndex[n++] = (unsigned short)(z + x * uiNumZ);
            pIndex[n++] = (unsigned short)(z + (x + 1) * uiNumZ);
        }
        if (x != uiNumX - 2)
        {
            pIndex[n++] = (unsigned short)(z + (x + 1) * uiNumZ - 1);
            pIndex[n++] = (unsigned short)((x + 1) * uiNumZ);
        }
    }
    pPrim->EndIndexData();
    return pPrim;
}

template <class T, unsigned int FORMAT>
pcRedPrimitive* RedWater::pcCreateStaticPatchPrimitive(
    unsigned int uiPointsX, unsigned int uiPointsZ)
{
    float fStepX = m_metersPerPatch / (float)(uiPointsX - 1);
    float fStepZ = m_metersPerPatch / (float)(uiPointsZ - 1);
    float fX = 0.0f;
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(
        D3DPT_TRIANGLESTRIP, FORMAT, sizeof(T),
        uiPointsX * uiPointsZ,
        2 * ((uiPointsX - 1) * uiPointsZ + uiPointsX) - 4, true);
    T* pVert = (T*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return pPrim;
    }
    PblBox box(0.0f, 0.0f, 0.0f, m_metersPerPatch + 0.01f, 1.0f, m_metersPerPatch + 0.01f);
    pPrim->m_bbox = box;
    CompressedPos::SetBoundingBox(box);
    for (unsigned int x = 0; x < uiPointsX; ++x, fX += fStepX)
    {
        float fZ = 0.0f;
        for (unsigned int z = 0; z < uiPointsZ; ++z, fZ += fStepZ)
        {
            pVert->pos.SetPos(fX, 0.0f, fZ);
            pVert->normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
            pVert->uv.SetUV((float)x / (float)(uiPointsX - 1),
                             (float)z / (float)(uiPointsZ - 1));
            ++pVert;
        }
    }
    pPrim->EndVertexData();
    unsigned short* pIndex = pPrim->BeginIndexData();
    unsigned int n = 0;
    for (unsigned int x = 0; x < uiPointsX - 1; ++x)
    {
        unsigned int z;
        for (z = 0; z < uiPointsZ; ++z)
        {
            pIndex[n++] = (unsigned short)(z + x * uiPointsZ);
            pIndex[n++] = (unsigned short)(z + (x + 1) * uiPointsZ);
        }
        if (x != uiPointsX - 2)
        {
            pIndex[n++] = (unsigned short)(z + (x + 1) * uiPointsZ - 1);
            pIndex[n++] = (unsigned short)((x + 1) * uiPointsZ);
        }
    }
    pPrim->EndIndexData();
    return pPrim;
}

struct CompressedWaterDistortionRingVertex
{
    CompressedPos pos;
    CompressedNormal normal;
    CompressedNormal binormal_s;
    CompressedNormal binormal_t;
    RedColor color;
    CompressedTexCoord uv;
};
struct WaterDistortionRingVertex
{
    PosXYZ pos;
    NormalXYZ normal;
    NormalXYZ binormal_s;
    NormalXYZ binormal_t;
    RedColor color;
    TexCoord uv;
};
struct ScreenVertex
{
    PosXYZW pos;
};
struct CompressedWaterSplashVertex
{
    CompressedPos pos;
    RedColor color;
    CompressedTexCoord uv;
};
struct WaterSplashVertex
{
    PosXYZ pos;
    RedColor color;
    TexCoord uv;
};

static void pcSetRingBoundingBox(pcRedPrimitive* pPrim, const PblVector3& vWorldMin,
                                 const PblVector3& vWorldMax)
{
    pPrim->m_bbox._vMin = vWorldMin;
    pPrim->m_bbox._vMax = vWorldMax;
    PblVector3 vBoxMin = {vWorldMin.x, vWorldMin.y, vWorldMin.z};
    PblVector3 vExtent = {vWorldMax.x - vWorldMin.x, vWorldMax.y - vWorldMin.y,
                               vWorldMax.z - vWorldMin.z};
    PblVector3 vScale = vExtent * (1.0f / 65535.0f);
    PblVector3 vScaleInv = {1.0f / vScale.x, 1.0f / vScale.y,
                                 1.0f / vScale.z};
    CompressedPos::s_vMin = vBoxMin;
    CompressedPos::s_vScale = vScale;
    CompressedPos::s_vScaleInv = vScaleInv;
}

template <class T, unsigned int FORMAT>
void RedWater::pcRenderDistortionRing(pcRedShader* pShader, const PblVector3& vWorldMin,
                                      const PblVector3& vWorldMax, const PblVector3& vPos,
                                      float fRadius, float fLifetime, float fAge)
{
    float fAlphaScale = fAge / fLifetime;
    if (fAlphaScale < WATERRING_MAX_ALPHA_AT_TIME)
    {
        fAlphaScale = WATERRING_MAX_ALPHASCALE_BEFORE_TIME * fAlphaScale;
    }
    else
    {
        fAlphaScale = (1.0f - fAlphaScale) * WATERRING_MAX_ALPHASCALE_AFTER_TIME;
    }
    float fU = 0.0f;
    if (fAlphaScale < 0.0f)
    {
        return;
    }
    float fAlpha = fLifetime * WATERRING_MAX_ALPHA / WATERRING_MAX_ALPHA_AT_LIFETIME * fAlphaScale;
    if (fAlpha > WATERRING_MAX_ALPHA)
    {
        fAlpha = WATERRING_MAX_ALPHA;
    }

    PblBox box;
    box._vMin = vWorldMin;
    box._vMax = vWorldMax;
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, FORMAT, sizeof(T),
                                                   82, 0, false);
    pPrim->m_bbox = box;
    CompressedPos::SetBoundingBox(box);
    T* pVert = (T*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return;
    }

    float fInner = fRadius - WATERDISTORTIONRING_INNERWIDTH;
    float fOuter = fRadius + WATERDISTORTIONRING_OUTERWIDTH;
    float fInnerV = 0.0f;
    if (fInner < 0.0f)
    {
        fInnerV = fInner / -(WATERDISTORTIONRING_INNERWIDTH + WATERDISTORTIONRING_OUTERWIDTH);
        fInner = 0.0f;
    }
    RedColor color(255, 255, 255, (unsigned char)(fAlpha * 255.0f));
    for (int i = 0; i <= 40; ++i)
    {
        float fSin, fCos;
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 40.0f);
        pVert->pos.SetPos(vPos.x + fCos * fInner, vPos.y + WATERRING_HEIGHT_BIAS,
                          vPos.z + fSin * fInner);
        pVert->normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
        pVert->binormal_s.SetNormal(PblVector3(-fSin, 0.0f, fCos));
        pVert->binormal_t.SetNormal(PblVector3(-fCos, 0.0f, -fSin));
        pVert->uv.SetUV(fU, 1.0f - fInnerV);
        pVert->color = color;
        ++pVert;
        pVert->pos.SetPos(vPos.x + fCos * fOuter, vPos.y + WATERRING_HEIGHT_BIAS,
                          vPos.z + fSin * fOuter);
        pVert->normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
        pVert->binormal_s.SetNormal(PblVector3(-fSin, 0.0f, fCos));
        pVert->binormal_t.SetNormal(PblVector3(-fCos, 0.0f, -fSin));
        pVert->uv.SetUV(fU, 0.0f);
        pVert->color = color;
        ++pVert;
        fU += WATERRING_TEX_STEP;
    }
    pPrim->EndVertexData();
    RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                   gMatrixIdentity,
                                   RedColor::WHITE, 0x200, 0, 0, 0);
    pPrim->Release();
}

template <class T, unsigned int FORMAT>
void RedWater::pcRenderDistortionWakeRing(pcRedShader* pShader, const PblVector3& vWorldMin,
                                          const PblVector3& vWorldMax, const PblVector3& vPos,
                                          float fRadius, const PblVector3& vVelocity,
                                          float fLifetime, float fAge)
{
    float fAlphaScale = fAge / fLifetime;
    if (fAlphaScale < WATERRING_MAX_ALPHA_AT_TIME)
    {
        fAlphaScale = WATERRING_MAX_ALPHASCALE_BEFORE_TIME * fAlphaScale;
    }
    else
    {
        fAlphaScale = (1.0f - fAlphaScale) * WATERRING_MAX_ALPHASCALE_AFTER_TIME;
    }
    if (fAlphaScale < 0.0f)
    {
        return;
    }
    float fAlpha = fLifetime * WATERRING_MAX_ALPHA / WATERRING_MAX_ALPHA_AT_LIFETIME * fAlphaScale;
    if (fAlpha > WATERRING_MAX_ALPHA)
    {
        fAlpha = WATERRING_MAX_ALPHA;
    }

    float fSpeed = Length(vVelocity);
    if (fSpeed < WATERRING_SPEED)
    {
        if (fSpeed <= 0.0f)
        {
            return;
        }
        fAlpha = WATERRING_SPEEDINV * fSpeed * fAlpha;
    }

    float fGroundSpeed = LengthXZ(vVelocity);
    float fStretch = WATERRING_SPEEDINV * fGroundSpeed;
    PblVector3 vDir = vVelocity;
    float fFalloff = 150.0f;
    if (fGroundSpeed > 0.01f)
    {
        float fInv = 1.0f / fGroundSpeed;
        vDir *= fInv;
        fFalloff = fInv * WATERRING_SPEED;
    }
    else
    {
        vDir = PblVector3(1.0f, 0.0f, 0.0f);
    }

    float fK = (fStretch - 1.0f) * (fStretch - 1.0f) * 4.0f + 0.4f;
    float fWakeAlpha = fK / (fK + 1.0f) * fAlpha;
    if (fWakeAlpha <= kInv255)
    {
        return;
    }

    float afAlpha[40];
    float afSin[40];
    float afCos[40];
    int iStart = -1;
    bool bStartFound = false;
    for (int i = 0; i < 40; ++i)
    {
        float fSin, fCos;
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 40.0f);
        float fDot = vDir.z * fSin + vDir.x * fCos;
        float fShape;
        if (fStretch > 1.0f)
        {
            float fBehind = 1.0f - fDot * fStretch;
            fShape = 1.0f - fBehind * fFalloff * fBehind;
        }
        else
        {
            float fBehind = (1.0f - fDot) * fStretch;
            fShape = (1.0f - fBehind * fBehind) * (2.0f - fStretch);
        }
        float fSegAlpha = fShape * fWakeAlpha;
        if (fSegAlpha > kInv255)
        {
            if (iStart != -1)
            {
                bStartFound = true;
            }
        }
        else
        {
            fSegAlpha = 0.0f;
            if (!bStartFound)
            {
                iStart = i;
            }
        }
        afSin[i] = fSin;
        afCos[i] = fCos;
        afAlpha[i] = fSegAlpha;
    }
    if (!bStartFound)
    {
        iStart = 39;
    }

    unsigned int uiNumVertices = 0;
    bool bLastVisible = true;
    for (int i = 0; i <= 40; ++i)
    {
        if (i == 0 || afAlpha[(i + iStart) % 40] != 0.0f)
        {
            if (!bLastVisible)
            {
                uiNumVertices += 4;
            }
            uiNumVertices += 2;
            bLastVisible = true;
        }
        else
        {
            if (bLastVisible)
            {
                uiNumVertices += 2;
            }
            bLastVisible = false;
        }
    }

    PblBox box;
    box._vMin = vWorldMin;
    box._vMax = vWorldMax;
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, FORMAT, sizeof(T),
                                                   uiNumVertices, 0, false);
    pPrim->m_bbox = box;
    CompressedPos::SetBoundingBox(box);
    T* pVert = (T*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return;
    }

    float fInner = fRadius - WATERDISTORTIONRING_INNERWIDTH;
    float fOuter = fRadius + WATERDISTORTIONRING_OUTERWIDTH;
    float fInnerV = 0.0f;
    if (fInner < 0.0f)
    {
        fInnerV = fInner / -(WATERDISTORTIONRING_INNERWIDTH + WATERDISTORTIONRING_OUTERWIDTH);
        fInner = 0.0f;
    }

    float fU = (float)(iStart - 20) * WATERRING_TEX_STEP;
    float fLastU = 0.0f;
    int iLast = 0;
    int iPrev = 0;
    bLastVisible = true;
    for (int i = 0; i <= 40; ++i)
    {
        int iSeg = (i + iStart) % 40;
        bool bVisible = i == 0 || afAlpha[iSeg] != 0.0f;
        if (bVisible || bLastVisible)
        {
            if (!bLastVisible)
            {
                RedColor lastColor(255, 255, 255, (unsigned char)(afAlpha[iLast] * 255.0f));
                RedColor prevColor(255, 255, 255, (unsigned char)(afAlpha[iPrev] * 255.0f));
                pVert[0].pos.SetPos(vPos + PblVector3(afCos[iLast] * fOuter,
                                                   WATERRING_HEIGHT_BIAS, afSin[iLast] * fOuter));
                pVert[0].normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
                pVert[0].binormal_s.SetNormal(PblVector3(-afSin[iLast], 0.0f, afCos[iLast]));
                pVert[0].binormal_t.SetNormal(PblVector3(-afCos[iLast], 0.0f, -afSin[iLast]));
                pVert[0].uv.SetUV(fLastU, 0.0f);
                pVert[0].color = lastColor;
                pVert[1].pos.SetPos(vPos + PblVector3(afCos[iPrev] * fInner,
                                                   WATERRING_HEIGHT_BIAS, afSin[iPrev] * fInner));
                pVert[1].normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
                pVert[1].binormal_s.SetNormal(PblVector3(-afSin[iPrev], 0.0f, afCos[iPrev]));
                pVert[1].binormal_t.SetNormal(PblVector3(-afCos[iPrev], 0.0f, -afSin[iPrev]));
                pVert[1].uv.SetUV(fU - WATERRING_TEX_STEP, 1.0f - fInnerV);
                pVert[1].color = prevColor;
                pVert[2].pos.SetPos(vPos + PblVector3(afCos[iPrev] * fInner,
                                                   WATERRING_HEIGHT_BIAS, afSin[iPrev] * fInner));
                pVert[2].normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
                pVert[2].binormal_s.SetNormal(PblVector3(-afSin[iPrev], 0.0f, afCos[iPrev]));
                pVert[2].binormal_t.SetNormal(PblVector3(-afCos[iPrev], 0.0f, -afSin[iPrev]));
                pVert[2].uv.SetUV(fU - WATERRING_TEX_STEP, 1.0f - fInnerV);
                pVert[2].color = prevColor;
                pVert[3].pos.SetPos(vPos + PblVector3(afCos[iPrev] * fOuter,
                                                   WATERRING_HEIGHT_BIAS, afSin[iPrev] * fOuter));
                pVert[3].normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
                pVert[3].binormal_s.SetNormal(PblVector3(-afSin[iPrev], 0.0f, afCos[iPrev]));
                pVert[3].binormal_t.SetNormal(PblVector3(-afCos[iPrev], 0.0f, -afSin[iPrev]));
                pVert[3].uv.SetUV(fU - WATERRING_TEX_STEP, 0.0f);
                pVert[3].color = prevColor;
                pVert += 4;
            }

            RedColor color(255, 255, 255, (unsigned char)(afAlpha[iSeg] * 255.0f));
            float fSin = afSin[iSeg];
            float fCos = afCos[iSeg];
            pVert[0].pos.SetPos(vPos + PblVector3(fCos * fInner,
                                               WATERRING_HEIGHT_BIAS, fSin * fInner));
            pVert[0].normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
            pVert[0].binormal_s.SetNormal(PblVector3(-fSin, 0.0f, fCos));
            pVert[0].binormal_t.SetNormal(PblVector3(-fCos, 0.0f, -fSin));
            pVert[0].uv.SetUV(fU, 1.0f - fInnerV);
            pVert[0].color = color;
            pVert[1].pos.SetPos(vPos + PblVector3(fCos * fOuter,
                                               WATERRING_HEIGHT_BIAS, fSin * fOuter));
            pVert[1].normal.SetNormal(PblVector3(0.0f, 1.0f, 0.0f));
            pVert[1].binormal_s.SetNormal(PblVector3(-fSin, 0.0f, fCos));
            pVert[1].binormal_t.SetNormal(PblVector3(-fCos, 0.0f, -fSin));
            pVert[1].uv.SetUV(fU, 0.0f);
            pVert[1].color = color;
            pVert += 2;
            iLast = iSeg;
            fLastU = fU;
            fU += WATERRING_TEX_STEP;
        }
        iPrev = iSeg;
        bLastVisible = bVisible;
    }
    pPrim->EndVertexData();
    RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                   gMatrixIdentity,
                                   RedColor::WHITE, 0x200, 0, 0, 0);
    pPrim->Release();
}

template <class T, unsigned int FORMAT>
void RedWater::pcRenderWakeRing(pcRedShader* pShader, const PblVector3& vWorldMin,
                                const PblVector3& vWorldMax, const PblVector3& vPos,
                                float fRadius, const PblVector3& vVelocity, float fLifetime,
                                float fAge)
{
    float fAlphaScale = fAge / fLifetime;
    if (fAlphaScale < WATERRING_MAX_ALPHA_AT_TIME)
    {
        fAlphaScale = WATERRING_MAX_ALPHASCALE_BEFORE_TIME * fAlphaScale;
    }
    else
    {
        fAlphaScale = (1.0f - fAlphaScale) * WATERRING_MAX_ALPHASCALE_AFTER_TIME;
    }
    if (fAlphaScale < 0.0f)
    {
        return;
    }
    float fAlpha = fLifetime * WATERRING_MAX_ALPHA / WATERRING_MAX_ALPHA_AT_LIFETIME * fAlphaScale;
    if (fAlpha > WATERRING_MAX_ALPHA)
    {
        fAlpha = WATERRING_MAX_ALPHA;
    }

    float fSpeed = Length(vVelocity);
    if (fSpeed < WATERRING_SPEED)
    {
        if (fSpeed <= 0.0f)
        {
            return;
        }
        fAlpha = WATERRING_SPEEDINV * fSpeed * fAlpha;
    }

    float fGroundSpeed = LengthXZ(vVelocity);
    float fStretch = WATERRING_SPEEDINV * fGroundSpeed;
    PblVector3 vDir = vVelocity;
    float fFalloff = 150.0f;
    if (fGroundSpeed > 0.01f)
    {
        float fInv = 1.0f / fGroundSpeed;
        vDir *= fInv;
        fFalloff = fInv * WATERRING_SPEED;
    }
    else
    {
        vDir = PblVector3(1.0f, 0.0f, 0.0f);
    }

    float fK = (fStretch - 1.0f) * (fStretch - 1.0f) * 4.0f + 0.4f;
    float fWakeAlpha = fK / (fK + 1.0f) * fAlpha;
    if (fWakeAlpha <= kInv255)
    {
        return;
    }

    float afAlpha[40];
    float afSin[40];
    float afCos[40];
    int iStart = -1;
    bool bStartFound = false;
    for (int i = 0; i < 40; ++i)
    {
        float fSin, fCos;
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 40.0f);
        float fDot = vDir.z * fSin + vDir.x * fCos;
        float fShape;
        if (fStretch > 1.0f)
        {
            float fBehind = 1.0f - fDot * fStretch;
            fShape = 1.0f - fBehind * fFalloff * fBehind;
        }
        else
        {
            float fBehind = (1.0f - fDot) * fStretch;
            fShape = (1.0f - fBehind * fBehind) * (2.0f - fStretch);
        }
        float fSegAlpha = fShape * fWakeAlpha;
        if (fSegAlpha > kInv255)
        {
            if (iStart != -1)
            {
                bStartFound = true;
            }
        }
        else
        {
            fSegAlpha = 0.0f;
            if (!bStartFound)
            {
                iStart = i;
            }
        }
        afSin[i] = fSin;
        afCos[i] = fCos;
        afAlpha[i] = fSegAlpha;
    }
    if (!bStartFound)
    {
        iStart = 39;
    }

    unsigned int uiNumVertices = 0;
    bool bLastVisible = true;
    for (int i = 0; i <= 40; ++i)
    {
        if (i == 0 || afAlpha[(i + iStart) % 40] != 0.0f)
        {
            if (!bLastVisible)
            {
                uiNumVertices += 4;
            }
            uiNumVertices += 2;
            bLastVisible = true;
        }
        else
        {
            if (bLastVisible)
            {
                uiNumVertices += 2;
            }
            bLastVisible = false;
        }
    }

    PblBox box;
    box._vMin = vWorldMin;
    box._vMax = vWorldMax;
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, FORMAT, sizeof(T),
                                                   uiNumVertices, 0, false);
    pPrim->m_bbox = box;
    CompressedPos::SetBoundingBox(box);
    T* pVert = (T*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return;
    }

    float fInner = fRadius - WATERRING_INNERWIDTH;
    float fOuter = fRadius + WATERRING_OUTERWIDTH;
    float fInnerV = 0.0f;
    if (fInner < 0.0f)
    {
        fInnerV = fInner / -(WATERRING_INNERWIDTH + WATERRING_OUTERWIDTH);
        fInner = 0.0f;
    }

    float fU = (float)(iStart - 20) * WATERRING_TEX_STEP;
    float fLastU = 0.0f;
    int iLast = 0;
    int iPrev = 0;
    bLastVisible = true;
    for (int i = 0; i <= 40; ++i)
    {
        int iSeg = (i + iStart) % 40;
        bool bVisible = i == 0 || afAlpha[iSeg] != 0.0f;
        if (bVisible || bLastVisible)
        {
            if (!bLastVisible)
            {
                RedColor lastColor(255, 255, 255, (unsigned char)(afAlpha[iLast] * 255.0f));
                RedColor prevColor(255, 255, 255, (unsigned char)(afAlpha[iPrev] * 255.0f));
                pVert[0].pos.SetPos(vPos + PblVector3(afCos[iLast] * fOuter,
                                                      WATERRING_HEIGHT_BIAS,
                                                      afSin[iLast] * fOuter));
                pVert[0].uv.SetUV(fLastU, 0.0f);
                pVert[0].color = lastColor;
                pVert[1].pos.SetPos(vPos + PblVector3(afCos[iPrev] * fInner,
                                                      WATERRING_HEIGHT_BIAS,
                                                      afSin[iPrev] * fInner));
                pVert[1].uv.SetUV(fU - WATERRING_TEX_STEP, 1.0f - fInnerV);
                pVert[1].color = prevColor;
                pVert[2].pos.SetPos(vPos + PblVector3(afCos[iPrev] * fInner,
                                                      WATERRING_HEIGHT_BIAS,
                                                      afSin[iPrev] * fInner));
                pVert[2].uv.SetUV(fU - WATERRING_TEX_STEP, 1.0f - fInnerV);
                pVert[2].color = prevColor;
                pVert[3].pos.SetPos(vPos + PblVector3(afCos[iPrev] * fOuter,
                                                      WATERRING_HEIGHT_BIAS,
                                                      afSin[iPrev] * fOuter));
                pVert[3].uv.SetUV(fU - WATERRING_TEX_STEP, 0.0f);
                pVert[3].color = prevColor;
                pVert += 4;
            }

            RedColor color(255, 255, 255, (unsigned char)(afAlpha[iSeg] * 255.0f));
            float fSin = afSin[iSeg];
            float fCos = afCos[iSeg];
            pVert[0].pos.SetPos(vPos + PblVector3(fCos * fInner,
                                               WATERRING_HEIGHT_BIAS, fSin * fInner));
            pVert[0].uv.SetUV(fU, 1.0f - fInnerV);
            pVert[0].color = color;
            pVert[1].pos.SetPos(vPos + PblVector3(fCos * fOuter,
                                               WATERRING_HEIGHT_BIAS, fSin * fOuter));
            pVert[1].uv.SetUV(fU, 0.0f);
            pVert[1].color = color;
            pVert += 2;
            iLast = iSeg;
            fLastU = fU;
            fU += WATERRING_TEX_STEP;
        }
        iPrev = iSeg;
        bLastVisible = bVisible;
    }
    pPrim->EndVertexData();
    RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                   gMatrixIdentity,
                                   RedColor::WHITE, 0x200, 0, 0, 0);
    pPrim->Release();
}

template <>
void RedWater::pcRenderSplash<CompressedWaterSplashVertex, 37506>(
    pcRedShader* pShader, const PblVector3& vWorldMin, const PblVector3& vWorldMax,
    const PblVector3& vPos, float fRadius, float fAngle, float fHeight,
    const PblVector3& vVelocity, unsigned int uiSeed, float fAge)
{
    PblRandom rand(uiSeed ^ 0xC71C2830u);

    PblVector3 vDir(vVelocity.x, 0.0f, vVelocity.z);
    float fSpeed = (float)sqrt(vDir.x * vDir.x + vDir.y * vDir.y + vDir.z * vDir.z);
    if (fSpeed > 2.0f)
    {
        float fInv = 1.0f / fSpeed;
        vDir.x = fInv * vVelocity.x;
        vDir.z = vDir.z * fInv;
        fSpeed -= 2.0f;
    }
    else
    {
        fSpeed = 0.0f;
        vDir = PblVector3(0.0f, 0.0f, 0.0f);
    }
    float fSpeedScale = fSpeed / (fSpeed + 5.0f);
    int iNumSegments = 6 - (int)(WATERSPLASH_MAX_SEGMENTS_RADIUSINV * fRadius * -14.0f);
    if (iNumSegments > 20)
    {
        iNumSegments = 20;
    }

    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    float fRise = (fAge + 0.05f) * fHeight;
    float fReach = fRadius * 4.0f + 1.0f;
    float fTexStart = rand.GetFloat();
    if (fAngle > 1.0471976f)
    {
        fReach = fRadius * 4.0f * 4.0f + 1.0f;
    }
    float fFade = (fReach - fRise) / fReach;
    if (fFade <= 0.0f)
    {
        return;
    }

    PblBox box(vWorldMin, vWorldMax);
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 37506,
                                                   sizeof(CompressedWaterSplashVertex),
                                                   2 * iNumSegments + 2, 0, false);
    pPrim->m_bbox = box;
    CompressedPos::s_vMin = box._vMin;
    CompressedPos::s_vScale = PblVector3((box._vMax.x - box._vMin.x) * (1.0f / 65535.0f),
                                         (box._vMax.y - box._vMin.y) * (1.0f / 65535.0f),
                                         (box._vMax.z - box._vMin.z) * (1.0f / 65535.0f));
    CompressedPos::s_vScaleInv = PblVector3(1.0f / CompressedPos::s_vScale.x,
                                            1.0f / CompressedPos::s_vScale.y,
                                            1.0f / CompressedPos::s_vScale.z);
    CompressedWaterSplashVertex* pVert =
        (CompressedWaterSplashVertex*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return;
    }

    float fBaseAlpha = fFade - 0.5f;
    if (fBaseAlpha > 0.6f)
    {
        fBaseAlpha = 0.6f;
    }
    else if (fBaseAlpha < 0.0f)
    {
        fBaseAlpha = 0.0f;
    }
    float fTopAlpha = fFade;
    if (fTopAlpha > 0.6f)
    {
        fTopAlpha = 0.6f;
    }
    RedColor baseColor(WATERSPLASH_COLOR, (unsigned char)(fBaseAlpha * 255.0f));
    RedColor topColor(WATERSPLASH_COLOR, (unsigned char)(fTopAlpha * 255.0f));

    float fU = fTexStart;
    float fDrop = m_fWaterHeightOffset - fAge * 5.0f * fAge;
    for (int i = 0; i <= iNumSegments; ++i)
    {
        float fSegSin, fSegCos;
        PblMath::SinCos(&fSegSin, &fSegCos, (float)i * PblMath::fTwoPi / (float)iNumSegments);
        float fLength = ((vDir.z * fSegSin + vDir.x * fSegCos) * (fSpeedScale * 2.0f) +
                         (1.0f - fSpeedScale)) *
                        (rand.GetFloat() * fRise);
        if (fLength < 0.0f)
        {
            fLength = 0.0f;
        }
        float fBase = fRise * 0.4f * fCos + fRadius;
        float fTop = fLength * fCos + fRadius;
        float fTopY = fLength * fSin + fDrop;
        if (fTopY < 0.0f)
        {
            fTopY = 0.0f;
        }

        pVert[0].pos.SetPos(PblVector3(vPos.x + fSegCos * fBase, vPos.y + 0.0f,
                                      vPos.z + fSegSin * fBase));
        pVert[0].uv.SetUV(fU, 0.98f - fRise * 0.3f / fReach);
        pVert[0].color = baseColor;
        pVert[1].pos.SetPos(PblVector3(vPos.x + fSegCos * fTop, vPos.y + fTopY,
                                      vPos.z + fSegSin * fTop));
        pVert[1].uv.SetUV(fU, 0.02f);
        pVert[1].color = topColor;
        pVert += 2;
        if (fLength == 0.0f)
        {
            fU = fTexStart - (float)(iNumSegments - i) * 0.1f;
        }
        fU += 0.1f;
    }
    pPrim->EndVertexData();
    RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                   gMatrixIdentity,
                                   RedColor::WHITE, 0, 0, 0, 0);
    pPrim->Release();
}

template <>
void RedWater::pcRenderSplash<WaterSplashVertex, 642>(
    pcRedShader* pShader, const PblVector3& vWorldMin, const PblVector3& vWorldMax,
    const PblVector3& vPos, float fRadius, float fAngle, float fHeight,
    const PblVector3& vVelocity, unsigned int uiSeed, float fAge)
{
    PblRandom rand(uiSeed ^ 0xC71C2830u);

    PblVector3 vDir(vVelocity.x, 0.0f, vVelocity.z);
    float fSpeed = (float)sqrt(vDir.x * vDir.x + vDir.y * vDir.y + vDir.z * vDir.z);
    if (fSpeed > 2.0f)
    {
        float fInv = 1.0f / fSpeed;
        vDir.x = fInv * vVelocity.x;
        vDir.z = vDir.z * fInv;
        fSpeed -= 2.0f;
    }
    else
    {
        fSpeed = 0.0f;
        vDir = PblVector3(0.0f, 0.0f, 0.0f);
    }
    float fSpeedScale = fSpeed / (fSpeed + 5.0f);
    int iNumSegments = 6 - (int)(WATERSPLASH_MAX_SEGMENTS_RADIUSINV * fRadius * -14.0f);
    if (iNumSegments > 20)
    {
        iNumSegments = 20;
    }

    float fSin, fCos;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    float fRise = (fAge + 0.05f) * fHeight;
    float fReach = fRadius * 4.0f + 1.0f;
    float fTexStart = rand.GetFloat();
    if (fAngle > 1.0471976f)
    {
        fReach = fRadius * 4.0f * 4.0f + 1.0f;
    }
    float fFade = (fReach - fRise) / fReach;
    if (fFade <= 0.0f)
    {
        return;
    }

    PblBox box(vWorldMin, vWorldMax);
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, 642,
                                                   sizeof(WaterSplashVertex),
                                                   2 * iNumSegments + 2, 0, false);
    pPrim->m_bbox = box;
    CompressedPos::s_vMin = box._vMin;
    CompressedPos::s_vScale = PblVector3((box._vMax.x - box._vMin.x) * (1.0f / 65535.0f),
                                         (box._vMax.y - box._vMin.y) * (1.0f / 65535.0f),
                                         (box._vMax.z - box._vMin.z) * (1.0f / 65535.0f));
    CompressedPos::s_vScaleInv = PblVector3(1.0f / CompressedPos::s_vScale.x,
                                            1.0f / CompressedPos::s_vScale.y,
                                            1.0f / CompressedPos::s_vScale.z);
    WaterSplashVertex* pVert = (WaterSplashVertex*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return;
    }

    float fBaseAlpha = fFade - 0.5f;
    if (fBaseAlpha > 0.6f)
    {
        fBaseAlpha = 0.6f;
    }
    else if (fBaseAlpha < 0.0f)
    {
        fBaseAlpha = 0.0f;
    }
    float fTopAlpha = fFade;
    if (fTopAlpha > 0.6f)
    {
        fTopAlpha = 0.6f;
    }
    RedColor baseColor(WATERSPLASH_COLOR, (unsigned char)(fBaseAlpha * 255.0f));
    RedColor topColor(WATERSPLASH_COLOR, (unsigned char)(fTopAlpha * 255.0f));

    float fU = fTexStart;
    float fDrop = m_fWaterHeightOffset - fAge * 5.0f * fAge;
    for (int i = 0; i <= iNumSegments; ++i)
    {
        float fSegSin, fSegCos;
        PblMath::SinCos(&fSegSin, &fSegCos, (float)i * PblMath::fTwoPi / (float)iNumSegments);
        float fLength = ((vDir.z * fSegSin + vDir.x * fSegCos) * (fSpeedScale * 2.0f) +
                         (1.0f - fSpeedScale)) *
                        (rand.GetFloat() * fRise);
        if (fLength < 0.0f)
        {
            fLength = 0.0f;
        }
        float fBase = fRise * 0.4f * fCos + fRadius;
        float fTop = fLength * fCos + fRadius;
        float fTopY = fLength * fSin + fDrop;
        if (fTopY < 0.0f)
        {
            fTopY = 0.0f;
        }

        pVert[0].pos.SetPos(PblVector3(vPos.x + fSegCos * fBase, vPos.y + 0.0f,
                                      vPos.z + fSegSin * fBase));
        pVert[0].uv.SetUV(fU, 0.98f - fRise * 0.3f / fReach);
        pVert[0].color = baseColor;
        pVert[1].pos.SetPos(PblVector3(vPos.x + fSegCos * fTop, vPos.y + fTopY,
                                      vPos.z + fSegSin * fTop));
        pVert[1].uv.SetUV(fU, 0.02f);
        pVert[1].color = topColor;
        pVert += 2;
        if (fLength == 0.0f)
        {
            fU = fTexStart - (float)(iNumSegments - i) * 0.1f;
        }
        fU += 0.1f;
    }
    pPrim->EndVertexData();
    RedRenderer::pcRenderPrimitive(pPrim, pShader,
                                   gMatrixIdentity,
                                   RedColor::WHITE, 0, 0, 0, 0);
    pPrim->Release();
}

void RedWater::pcRegisterReflection()
{
    if (!bEnable)
    {
        return;
    }

    const RedCamera* pCamera = RedRenderer::GetCamera();
    RedCamera camera(*pCamera);
    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    fFar = (m_farSceneRange == 0.0f) ? FLRenderer::GetFarSceneRange() : m_farSceneRange;
    if (fFar > FLRenderer::GetNearSceneFadeStart())
    {
        camera.SetNearFarPlane(fNear, fFar);
    }
    BuildPatchCache(&camera, false, m_bEnableVisibilityTest ? VISIBILITYTEST_GETIDS : VISIBILITYTEST_NONE);

    if (m_patchCacheSize <= 0)
    {
        return;
    }
    if (RedRenderer::pcGetRenderOptions().waterQuality != QUALITY_LOW)
    {
        PblMatrix mPatch = gMatrixIdentity;
        PblMatrix mMesh = gMatrixIdentity;
        mMesh.m[3][1] = m_fWaterHeightOffset;

        PblVector3 vNormal(0.0f, 1.0f, 0.0f);
        PblVector3 vPoint(0.0f, m_waterHeight + m_fWaterHeightOffset, 0.0f);
        PblPlane plane(vNormal.x, vNormal.y, vNormal.z, -DotProduct(vPoint, vNormal));

        m_reflectionID = FLRenderer::RegisterReflection(
            reinterpret_cast<Renderable*>(&_WaterRenderable), plane,
            RedRenderer::pcGetRenderOptions().waterQuality == QUALITY_MEDIUM ? 0x400000 : 0);
        s_pPreReflectionShader->SetReflectionID(m_reflectionID);

        for (int i = 0; i < m_patchCacheSize; ++i)
        {
            if (m_bEnableVisibilityTest)
            {
                bool bVisible = false;
                if (m_patchCache[i].uiVisibilityFarID)
                {
                    bVisible = RedWater::pcGetVisibilityTestResult(m_patchCache[i].uiVisibilityFarID) != 0;
                }
                if (!bVisible && m_patchCache[i].uiVisibilityID)
                {
                    RedWater::pcGetVisibilityTestResult(m_patchCache[i].uiVisibilityID);
                }
            }
            FLRenderer::AddReflectionObject(m_reflectionID, m_patchCache[i].bbox, true);
            if (m_patchCache[i].pCustomMesh)
            {
                RedRenderer::pcRenderPrimitive((pcRedPrimitive*)m_patchCache[i].pCustomMesh,
                                               s_pPreReflectionShader,
                                               mMesh,
                                               RedColor::WHITE, 0, 0, 0, 0);
            }
            else
            {
                mPatch.SetTranslation(m_patchCache[i].bbox._vMin);
                RedRenderer::pcRenderPrimitive(m_pLowResPrim,
                                               s_pPreReflectionShader,
                                               mPatch,
                                               RedColor::WHITE, 0, 0, 0, 0);
            }
        }
    }
    m_uiVisibilityCacheSize = 0;
    m_uiVisibilityCacheSize_FarScene = 0;
}

void RedWater::PlatformCleanup()
{
    RedRenderer::pcUnregisterResetFunction(pcReset);
    if (m_aVisibilityCache)
    {
        for (int i = 0; i < 1024; ++i)
        {
            if (m_aVisibilityCache[i].pVisibilityQuery)
            {
                m_aVisibilityCache[i].pVisibilityQuery->Release();
            }
        }
        delete[] m_aVisibilityCache;
        m_aVisibilityCache = 0;
    }
    if (m_pHighResPrim)
    {
        m_pHighResPrim->Release();
        m_pHighResPrim = 0;
    }
    if (m_pLowResPrim)
    {
        m_pLowResPrim->Release();
        m_pLowResPrim = 0;
    }
    if (s_pPreReflectionShader)
    {
        s_pPreReflectionShader->Release();
        s_pPreReflectionShader = 0;
    }
    if (s_pNormalWaterShader)
    {
        s_pNormalWaterShader->Release();
        s_pNormalWaterShader = 0;
    }
    if (s_pOceanWaterShader)
    {
        s_pOceanWaterShader->Release();
        s_pOceanWaterShader = 0;
    }
    if (s_pNormalMapAdderShader)
    {
        s_pNormalMapAdderShader->Release();
        s_pNormalMapAdderShader = 0;
    }
    if (s_pWaterSplashShader)
    {
        s_pWaterSplashShader->Release();
        s_pWaterSplashShader = 0;
    }
    if (s_pWaterRingShader)
    {
        s_pWaterRingShader->Release();
        s_pWaterRingShader = 0;
    }
    if (s_pWaterDistortionRingShader)
    {
        s_pWaterDistortionRingShader->Release();
        s_pWaterDistortionRingShader = 0;
    }
    if (s_pUnderWaterShader)
    {
        s_pUnderWaterShader->Release();
        s_pUnderWaterShader = 0;
    }
}

inline void pcWaterShader::SetReflectionColor(RedColor color)
{
    s_reflectionColor.r = color.r * kInv255;
    s_reflectionColor.g = color.g * kInv255;
    s_reflectionColor.b = color.b * kInv255;
    s_reflectionColor.a = color.a * kInv255;
}

inline void pcWaterShader::SetRefractionColor(RedColor color)
{
    s_refractionColor.r = color.r * kInv255;
    s_refractionColor.g = color.g * kInv255;
    s_refractionColor.b = color.b * kInv255;
    s_refractionColor.a = color.a * kInv255;
}

inline void pcWaterShader::SetSpecularEnable(bool bEnable)
{
    s_specularEnable = bEnable;
}

void pcWaterShader::SetFresnelMinMax(float fMin, float fMax)
{
    if (fMax < 0.0f)
    {
        fMax = 0.0f;
    }
    else if (fMax > 1.0f)
    {
        fMax = 1.0f;
    }
    float fClampedMin = fMin < 0.0f ? 0.0f : (fMin > 1.0f ? 1.0f : fMin);
    s_fresnelMinMax.r = 0.0f;
    s_fresnelMinMax.g = 0.0f;
    s_fresnelMinMax.b = fClampedMin;
    s_fresnelMinMax.a = fMax;
}

void RedWater::PlatformPostReadInit()
{
    if (!m_waterMap)
    {
        return;
    }

    GeometryModeT geometry = RedRenderer::pcGetGeometryMode();
    m_aVisibilityCache = 0;
    m_uiVisibilityCacheSize = 0;
    m_uiVisibilityCacheSize_FarScene = 0;
    m_bEnableVisibilityTest = false;
    RedRenderer::pcRegisterResetFunction(pcReset);

    if (m_waterMode == WATER_MODE_NORMAL)
    {
        unsigned int uiRingFormat;
        unsigned int uiPatchFormat;
        unsigned int uiDistortionRingFormat;
        if (geometry == GEOMETRYMODE_COMPRESSED)
        {
            uiRingFormat = 0x9282;
            uiPatchFormat = 0xD222;
            uiDistortionRingFormat = 0xD2E2;
            m_pHighResPrim = pcCreateStaticPatchPrimitive<CompressedWaterVertex, 53794>(
                m_pointsPerPatchX, m_pointsPerPatchZ);
            m_pLowResPrim = pcCreateStaticPatchPrimitive<CompressedWaterVertex, 53794>(
                m_divisionsPerPatchX / RedWater::m_highResLowResRatio + 1, m_divisionsPerPatchZ / RedWater::m_highResLowResRatio + 1);
        }
        else
        {
            uiRingFormat = 0x282;
            uiPatchFormat = 0x222;
            uiDistortionRingFormat = 0x2E2;
            m_pHighResPrim = pcCreateStaticPatchPrimitive<WaterVertex, 546>(
                m_pointsPerPatchX, m_pointsPerPatchZ);
            m_pLowResPrim = pcCreateStaticPatchPrimitive<WaterVertex, 546>(
                m_divisionsPerPatchX / RedWater::m_highResLowResRatio + 1, m_divisionsPerPatchZ / RedWater::m_highResLowResRatio + 1);
        }

        s_pUnderWaterShader = (pcClearShader*)pcRedShader::Create(
            kuiUnderWaterShader, 3, 0, 0, 4, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pPreReflectionShader = (pcPreReflectionShader*)pcRedShader::Create(
            kuiPreReflectionShader, uiPatchFormat, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pNormalMapAdderShader = (pcNormalMapAdderShader*)pcRedShader::Create(
            kuiNormalMapAdderShader, uiPatchFormat, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pWaterSplashShader = pcRedShader::Create(kuiWaterSplashShader, uiRingFormat,
                                                   &kuiWaterSplashTextureHash, 1, 0x50004,
                                                   RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pWaterRingShader = pcRedShader::Create(kuiWaterSplashShader, uiRingFormat,
                                                 &kuiWaterRingTextureHash, 1, 0x10004,
                                                 RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pWaterDistortionRingShader = (pcNormalMapAdderShader*)pcRedShader::Create(
            kuiNormalMapAdderShader, uiDistortionRingFormat, 0, 0, 0, RedColor::WHITE,
            RedColor::BLACK, 32.0f);
        s_pOceanWaterShader = 0;
        s_pWaterDistortionRingShader->m_iShaderState = 1;
        s_pNormalWaterShader = (pcWaterShader*)pcRedShader::Create(
            kuiWaterShader, uiPatchFormat, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);

        pcWaterShader::SetRefractionColor(m_refractionColor);
        pcWaterShader::SetReflectionColor(m_reflectionColor);
        pcWaterShader::SetFresnelMinMax(m_fresnelMin, m_fresnelMax);

        if (RedRenderer::pcGetRenderCaps().pipeline != PIPELINE_FIXED &&
            pcDeviceSupportsVisibilityTesting())
        {
            m_aVisibilityCache = new VisibilityCacheEntryT[1024];
            memset(m_aVisibilityCache, 0, 1024 * sizeof(VisibilityCacheEntryT));
            m_bEnableVisibilityTest = true;
        }
    }
    else
    {
        s_pOceanWaterShader = (pcOceanShader*)pcRedShader::Create(
            kuiOceanShader, geometry == GEOMETRYMODE_COMPRESSED ? 0xD2A2 : 0x2A2,
            &m_uiTextureHash, 1, 0x10000, RedColor::WHITE, RedColor::BLACK, 32.0f);
        s_pPreReflectionShader = 0;
        s_pNormalMapAdderShader = 0;
        s_pWaterSplashShader = 0;
        s_pWaterDistortionRingShader = 0;
        s_pWaterRingShader = 0;
    }

    float fScale = (float)m_reductionFactor;
    m_fSpecularMaskTileU = fScale * m_fSpecularMaskTileU;
    m_fSpecularMaskTileV = fScale * m_fSpecularMaskTileV;
    m_fSpecularMaskScrollU = m_fSpecularMaskScrollU / fScale;
    m_fSpecularMaskScrollV = m_fSpecularMaskScrollV / fScale;
}

void RedWater::PlatformPreReadInit()
{
    m_reflectionColor = RedColor(255, 255, 255, 255);
    m_refractionColor = RedColor(255, 255, 255, 255);
    RedColor white = RedColor(255, 255, 255, 255);
    m_pHighResPrim = 0;
    m_pLowResPrim = 0;
    m_underwaterColor = white;
    m_fresnelMin = 0.2f;
    m_fresnelMax = 0.9f;
    m_uiNumBumpMapTextures = 0;
    m_uiNumSpecularMaskTextures = 0;
    m_uiNumNormalMapTextures = 0;
    m_fSpecularMaskTileU = 1.0f;
    m_fSpecularMaskTileV = 1.0f;
    m_fSpecularMaskScrollU = 0.0f;
    m_fSpecularMaskScrollV = 0.0f;
    m_farSceneRange = 0.0f;
}

static RedColor ReadColor(PblConfig::Data& data)
{
    RedColor color;
    float f = data.GetFloatArg(0);
    if (f < 0.0f)
    {
        f = 0.0f;
    }
    else if (f > 255.0f)
    {
        f = 255.0f;
    }
    color.r = (unsigned char)(int)f;
    f = data.GetFloatArg(1);
    if (f < 0.0f)
    {
        f = 0.0f;
    }
    else if (f > 255.0f)
    {
        f = 255.0f;
    }
    color.g = (unsigned char)(int)f;
    f = data.GetFloatArg(2);
    if (f < 0.0f)
    {
        f = 0.0f;
    }
    else if (f > 255.0f)
    {
        f = 255.0f;
    }
    color.b = (unsigned char)(int)f;
    unsigned char alpha;
    if (data.GetNumArgs() > 3)
    {
        float fAlpha = data.GetFloatArg(3);
        float fClamped;
        if (fAlpha < 0.0f)
        {
            fClamped = 0.0f;
        }
        else if (fAlpha > 255.0f)
        {
            fClamped = 255.0f;
        }
        else
        {
            fClamped = fAlpha;
        }
        alpha = (unsigned char)(int)fClamped;
    }
    else
    {
        alpha = 255;
    }
    color.a = alpha;
    return color;
}

static void ReadTextureList(PblConfig::Data& data, unsigned int* puiTextures,
                            unsigned int& ruiNumTextures, float& rfFrameRate)
{
    char buffer[256];
    ruiNumTextures = (int)data.GetFloatArg(1);
    for (unsigned int i = 0; i < ruiNumTextures; ++i)
    {
        sprintf(buffer, "%s%d", data.GetStringArg(0), i);
        puiTextures[i] = PblHash(buffer);
    }
    rfFrameRate = data.GetFloatArg(2);
}

void RedWater::PlatformReadConfigData(PblConfig::Data& data)
{
    char buffer[256];
    switch (data.GetId())
    {
    case 0x8A81DE8B:
        m_reflectionColor = ReadColor(data);
        break;
    case 0x5AA5A3BD:
    case 0x72E43B50:
        m_refractionColor = ReadColor(data);
        break;
    case 0x362C5FFF:
        m_underwaterColor = ReadColor(data);
        break;
    case 0x8F7CFA82:
        m_fresnelMin = data.GetFloatArg(0);
        m_fresnelMax = data.GetFloatArg(1);
        break;
    case 0x01192B7B:
        m_farSceneRange = data.GetFloatArg(0);
        break;
    case 0xE938342C:
        m_fSpecularMaskTileU = data.GetFloatArg(0);
        m_fSpecularMaskTileV = data.GetFloatArg(1);
        break;
    case 0xDD976C44:
        m_fSpecularMaskScrollU = data.GetFloatArg(0);
        m_fSpecularMaskScrollV = data.GetFloatArg(1);
        break;
    case 0xC0311180:
        m_uiNumSpecularMaskTextures = (int)data.GetFloatArg(1);
        for (unsigned int i = 0; i < m_uiNumSpecularMaskTextures; ++i)
        {
            sprintf(buffer, "%s%d", data.GetStringArg(0), i);
            m_uiSpecularMaskTextures[i] = PblHash(buffer);
        }
        m_fSpecularMaskTexturesFrameRate = data.GetFloatArg(2);
        break;
    case 0x11D65039:
        m_uiNumBumpMapTextures = (int)data.GetFloatArg(1);
        for (unsigned int i = 0; i < m_uiNumBumpMapTextures; ++i)
        {
            sprintf(buffer, "%s%d", data.GetStringArg(0), i);
            m_uiBumpMapTextures[i] = PblHash(buffer);
        }
        m_fBumpMapTexturesFrameRate = data.GetFloatArg(2);
        break;
    case 0xEAC587AC:
        m_uiNumNormalMapTextures = (int)data.GetFloatArg(1);
        for (unsigned int i = 0; i < m_uiNumNormalMapTextures; ++i)
        {
            sprintf(buffer, "%s%d", data.GetStringArg(0), i);
            m_uiNormalMapTextures[i] = PblHash(buffer);
        }
        m_fNormalMapTexturesFrameRate = data.GetFloatArg(2);
        break;
    }
}

void* RedWater::PlatformReadCustomPatch(PblFileChunk* pChunk)
{
    if (pChunk->IsDone())
    {
        return 0;
    }

    PblFileChunk patch = pChunk->ReadNextChild();
    if (patch._iId == CHUNK_ID('L', 'P', 'T', 'C'))
    {
        PblBox bbox(0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f);
        pcRedVertexBuffer* pVertexBuffer = 0;
        pcRedIndexBuffer* pIndexBuffer = 0;
        unsigned int uiVertexFormat = 0;
        unsigned int uiNumVertices = 0;
        unsigned int uiStartVertex = 0;
        unsigned int uiStartIndex = 0;
        unsigned int uiNumIndices = 0;

        while (!patch.IsDone())
        {
            PblFileChunk child = patch.ReadNextChild();
            switch (child._iId)
            {
            case CHUNK_ID('I', 'B', 'U', 'F'):
                uiNumIndices = child._pFile->Read32();
                if (uiNumIndices)
                {
                    pIndexBuffer = pcRedIndexBuffer::Create(uiNumIndices, true, true);
                    unsigned short* pIndices = pIndexBuffer->Lock(uiNumIndices, uiStartIndex);
                    child._pFile->ReadData(pIndices, uiNumIndices * 2);
                    pIndexBuffer->Unlock();
                }
                break;
            case CHUNK_ID('V', 'B', 'U', 'F'):
            {
                unsigned int uiCount = child._pFile->Read32();
                unsigned int uiStride = child._pFile->Read32();
                unsigned int uiFormat = child._pFile->Read32();
                if (!pVertexBuffer &&
                    (RedRenderer::pcGetGeometryMode() != GEOMETRYMODE_UNCOMPRESSED ||
                     !(uiFormat & 0xF000)))
                {
                    uiNumVertices = uiCount;
                    uiVertexFormat = uiFormat;
                    if (uiCount)
                    {
                        pVertexBuffer = pcRedVertexBuffer::Create(uiCount, uiStride, true, true);
                        void* pVertices = pVertexBuffer->Lock(uiCount, uiStartVertex);
                        child._pFile->ReadData(pVertices, uiStride * uiCount);
                        pVertexBuffer->Unlock();
                    }
                }
                break;
            }
            case CHUNK_ID('I', 'N', 'F', 'O'):
            {
                float fMinX = child._pFile->ReadFloat();
                float fMaxX = child._pFile->ReadFloat();
                float fMinY = child._pFile->ReadFloat();
                float fMaxY = child._pFile->ReadFloat();
                PblBox info;
                info._vMin.x = fMinX;
                info._vMin.y = fMinY;
                info._vMin.z = child._pFile->ReadFloat();
                info._vMax.x = fMaxX;
                info._vMax.y = fMaxY;
                info._vMax.z = child._pFile->ReadFloat();
                bbox = info;
                break;
            }
            }
        }

        if (pVertexBuffer && pIndexBuffer && (uiVertexFormat & 0xFFFF0FFF) == 0x222)
        {
            pcRedPrimitive* pPrimitive = pcRedPrimitive::Create(
                D3DPT_TRIANGLESTRIP, uiNumIndices - 2, uiVertexFormat, uiNumVertices,
                uiStartVertex, pVertexBuffer, uiStartIndex, pIndexBuffer);
            pPrimitive->m_bbox = bbox;
            pIndexBuffer->Release();
            pVertexBuffer->Release();
            return pPrimitive;
        }
    }
    return 0;
}

static int s_r0WaterPreDone = 0;
extern "C" int R0WaterPreOn(void);
void RedWater::R0PreAccumulate()
{
    s_r0WaterPreDone = 0;
    if (!R0WaterPreOn() || !bEnable || !m_waterMap || m_waterMode != WATER_MODE_NORMAL) return;
    if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED) return;
    if (RedRenderer::pcGetRenderOptions().waterQuality == QUALITY_LOW) return;
    BuildPatchCache(RedRenderer::GetCamera(), false, VISIBILITYTEST_NONE);
    if (m_patchCacheSize <= 0) return;
    UpdateEventCache();
    pcAccumulateNormalMap();
    s_r0WaterPreDone = 1;
}
extern "C" void R0WaterPreAccumulate(void) { RedWater::R0PreAccumulate(); }

void RedWater::PlatformRender(unsigned int uiFlags)
{
    if (!bEnable || !m_waterMap)
    {
        return;
    }

    if (m_waterMode == WATER_MODE_NORMAL)
    {
        if (RedRenderer::pcGetRenderOptions().waterQuality == QUALITY_HIGH &&
            RedRenderer::GetCamera()->_Matrix.m[3][1] -
                    (m_waterHeight + m_fWaterHeightOffset) <= 0.0f)
        {
            pcWaterShader::SetFresnelMinMax(1.0f, 1.0f);
        }
        else
        {
            pcWaterShader::SetFresnelMinMax(m_fresnelMin, m_fresnelMax);
        }
        pcWaterShader::SetSpecularEnable(RedWater::m_specularEnable);

        if (uiFlags & 0x20000)
        {
            if (!(uiFlags & 0x100000))
            {
                pcRenderFarWaterPatches();
            }
            return;
        }
        if (uiFlags & 0x100000)
        {
            pcRegisterReflection();
            return;
        }

        const RedCamera* pCamera = RedRenderer::GetCamera();
        BuildPatchCache(pCamera, false,
                        m_bEnableVisibilityTest ? VISIBILITYTEST_ASSIGNID : VISIBILITYTEST_NONE);
        const int bR0Pre = s_r0WaterPreDone;
        s_r0WaterPreDone = 0;
        if (m_patchCacheSize <= 0)
        {
            return;
        }
        if (!bR0Pre) UpdateEventCache();
        if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
        {
            pcRenderWaterPatches();
            if (RedRenderer::pcGetRenderOptions().waterQuality != QUALITY_LOW)
            {
                pcRenderWaterRings();
                pcRenderWaterSplashes();
            }
        }
        else
        {
            if (RedRenderer::pcGetRenderOptions().waterQuality != QUALITY_LOW && !bR0Pre)
            {
                pcAccumulateNormalMap();
            }
            pcRenderWaterPatches();
            pcRenderWaterRings();
            pcRenderWaterSplashes();
        }
    }
    else
    {
        if (uiFlags & 0x20000)
        {
            pcRenderFarOceanWaterPatches();
        }
        else
        {
            pcRenderOceanWaterPatches();
        }
    }
}

void RedWater::PlatformRenderUnderWaterView(PblVector3* pVerts, int iNumVerts)
{
    if (!bEnable)
    {
        return;
    }

    pcRedPrimitive* pPrimitive =
        pcRedPrimitive::Create(D3DPT_TRIANGLEFAN, 3, sizeof(ScreenVertex), iNumVerts, 0, false);
    ScreenVertex* pOut = (ScreenVertex*)pPrimitive->BeginVertexData();
    if (!pOut)
    {
        return;
    }

    float fMinX, fMinY, fMaxX, fMaxY;
    RedRenderer::pcGetViewportExtents(fMinX, fMinY, fMaxX, fMaxY);
    for (int i = 0; i < iNumVerts; ++i)
    {
        float fX = pVerts[i].x;
        float fY = pVerts[i].y;
        pOut->pos.SetPos((fX * 0.5f + 0.5f) * (fMaxX - fMinX),
                         (0.5f - fY * 0.5f) * (fMaxY - fMinY), 0.0f, 1.0f);
        ++pOut;
    }
    pPrimitive->EndVertexData();

    RedColor color = RedColorValue(m_underwaterColor) * RedRenderer::GetLightingScale();
    RedRenderer::pcRenderPrimitive(pPrimitive, s_pUnderWaterShader, gMatrixIdentity,
                                   RedColor(color, m_underwaterColor.a), 0x200, 0, 0, 0);
    pPrimitive->Release();
}

void RedWater::PlatformUpdatePatchGeometry(PblVector3* pMin, PblVector3* pMax)
{
    if (!bEnable)
    {
        return;
    }

    if (m_pHighResPrim)
    {
        m_pHighResPrim->Release();
        m_pHighResPrim = 0;
    }
    if (m_pLowResPrim)
    {
        m_pLowResPrim->Release();
        m_pLowResPrim = 0;
    }
    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED)
    {
        m_pHighResPrim = pcCreateDynamicPatchPrimitive<CompressedOceanVertex, 53922>(
            pMin, pMax, m_pointsPerPatchX, m_pointsPerPatchZ, 1);
        m_pLowResPrim = pcCreateDynamicPatchPrimitive<CompressedOceanVertex, 53922>(
            pMin, pMax, m_pointsPerPatchX, m_pointsPerPatchZ, RedWater::m_highResLowResRatio);
    }
    else
    {
        m_pHighResPrim = pcCreateDynamicPatchPrimitive<OceanVertex, 674>(
            pMin, pMax, m_pointsPerPatchX, m_pointsPerPatchZ, 1);
        m_pLowResPrim = pcCreateDynamicPatchPrimitive<OceanVertex, 674>(
            pMin, pMax, m_pointsPerPatchX, m_pointsPerPatchZ, RedWater::m_highResLowResRatio);
    }
}

namespace FLRenderer
{

RedTexture* pcGetReflectionTexture(char id);
}

inline void pcWaterShader::SetSpecularDirection(const PblVector3& vDirection)
{
    s_vSpecularDirection = vDirection;
}

inline void pcWaterShader::SetReflectionMap(RedTexture* pTexture)
{
    m_reflectionMap = pTexture;
}

inline void pcWaterShader::SetProjectedNormalMap(RedTexture* pTexture)
{
    m_projectedNormalMap = pTexture;
}

inline void pcNormalMapAdderShader::SetNormalMap(RedTexture* pTex1, RedTexture* pTex2, float fBlend)
{
    m_normalMap1 = pTex1;
    m_normalMap2 = pTex2;
    m_blend = fBlend;
}

inline void pcNormalMapAdderShader::SetTextureTransform(RedTextureTransform* pTransform1,
                                                 RedTextureTransform* pTransform2)
{
    if (pTransform1)
    {
        m_textureTransform1.m_bTransform = pTransform1->m_bTransform;
        if (m_textureTransform1.m_bTransform)
        {
            memcpy(m_textureTransform1.m_Transform, pTransform1->m_Transform,
                   sizeof(m_textureTransform1.m_Transform));
        }
    }
    else
    {
        m_textureTransform1.m_bTransform = 0;
    }
    if (pTransform2)
    {
        m_textureTransform2.m_bTransform = pTransform2->m_bTransform;
        if (m_textureTransform2.m_bTransform)
        {
            memcpy(m_textureTransform2.m_Transform, pTransform2->m_Transform,
                   sizeof(m_textureTransform2.m_Transform));
        }
    }
    else
    {
        m_textureTransform2.m_bTransform = 0;
    }
}

void RedWater::pcAccumulateNormalMap()
{
    PblMatrix mPatch = gMatrixIdentity;
    PblMatrix mCustomPatch = mPatch;
    mCustomPatch.m[3][1] = m_fWaterHeightOffset;
    float fTime = m_waterTimeStamp.GetElapsed();

    RedTexture* pOldTarget = RedRenderer::pcGetRenderTarget();
    IDirect3DSurface9* pOldDepth = RedRenderer::pcGetDepthTarget();
    RedViewport viewport;
    RedRenderer::pcGetViewport(viewport);
    RedRenderer::pcSetRenderTarget(RedRenderer::pcGetBuffer(PC_BUFFER_TEMP), 0);
    RedRenderer::pcSetViewport(viewport);
    RedRenderer::pcClear(D3DCLEAR_TARGET, RedColor::BLACK, 1.0f, 0);

    RedTextureTransform transform;
    transform.m_bTransform = 1;
    transform.m_Transform[0][0] = m_tilesU;
    transform.m_Transform[1][0] = 0.0f;
    transform.m_Transform[0][1] = 0.0f;
    transform.m_Transform[1][1] = m_tilesV;
    transform.m_Transform[2][0] = m_tilesU * 0.0f;
    transform.m_Transform[2][1] = m_tilesV * 0.0f;
    float fFrame = m_fNormalMapTexturesFrameRate * fTime;
    int iFrame = (int)fFrame;
    unsigned int uiCurrent = iFrame % m_uiNumNormalMapTextures;
    unsigned int uiNext = (iFrame + 1) % m_uiNumNormalMapTextures;
    s_pNormalMapAdderShader->SetNormalMap(
        RedTexture::Find(m_uiNormalMapTextures[uiCurrent]),
        RedTexture::Find(m_uiNormalMapTextures[uiNext]),
        fFrame - (float)iFrame);
    s_pNormalMapAdderShader->SetTextureTransform(&transform, &transform);

    for (int i = 0; i < m_patchCacheSize; ++i)
    {
        WaterPatch& patch = m_patchCache[i];
        if (patch.pCustomMesh)
        {
            RedRenderer::pcRenderPrimitive((pcRedPrimitive*)patch.pCustomMesh, s_pNormalMapAdderShader,
                                           mCustomPatch, RedColor::WHITE, 0x200, 0, 0, 0);
        }
        else
        {
            mPatch.SetTranslation(patch.bbox._vMin);
            RedRenderer::pcRenderPrimitive(m_pLowResPrim, s_pNormalMapAdderShader, mPatch,
                                           RedColor::WHITE, 0x200, 0, 0, 0);
        }
    }

    GeometryModeT geometry = RedRenderer::pcGetRenderCaps().geometry;
    const RedCamera* pCamera = RedRenderer::GetCamera();
    s_pWaterDistortionRingShader->SetNormalMap(RedTexture::Find(kuiWaterDistortionRingTextureHash),
                                               0, 0.5f);
    for (int i = 0; i < m_numWaterEvents; ++i)
    {
        WaterEvent& event = m_eventCache[i];
        if (event.type == WATEREVENT_SPLASH)
        {
            continue;
        }

        float fAge = m_waterTimeStamp.GetElapsed() - event.startTime;
        float fRadius = fAge * 1.5f + event.radius;
        float fDZ = pCamera->_Matrix.m[3][2] - event.worldPos.z;
        float fDY = pCamera->_Matrix.m[3][1] - event.worldPos.y;
        float fDX = pCamera->_Matrix.m[3][0] - event.worldPos.x;
        if (fDY * fDY + fDX * fDX + fDZ * fDZ < WATEREVENT_MAX_VISIBLE_DISTANCESQR)
        {
            ++event.in_range;
        }
        if (pCamera->ClassifySphere(event.worldPos, fRadius, -1.0f) == RedCamera::VISIBILITY_NONE)
        {
            continue;
        }

        PblVector3 vPos = event.worldPos;
        vPos.y = m_waterHeight + m_fWaterHeightOffset;
        float fLifetime = event.expireTime - event.startTime;
        if (geometry == GEOMETRYMODE_COMPRESSED)
        {
            if (event.type == WATEREVENT_RING)
            {
                pcRenderDistortionRing<CompressedWaterDistortionRingVertex, 53986>(
                    s_pWaterDistortionRingShader, m_worldMin, m_worldMax, vPos, fRadius,
                    fLifetime, fAge);
            }
            else
            {
                pcRenderDistortionWakeRing<CompressedWaterDistortionRingVertex, 53986>(
                    s_pWaterDistortionRingShader, m_worldMin, m_worldMax, vPos, fRadius,
                    event.worldVelocity, fLifetime, fAge);
            }
        }
        else
        {
            if (event.type == WATEREVENT_RING)
            {
                pcRenderDistortionRing<WaterDistortionRingVertex, 738>(
                    s_pWaterDistortionRingShader, m_worldMin, m_worldMax, vPos, fRadius,
                    fLifetime, fAge);
            }
            else
            {
                pcRenderDistortionWakeRing<WaterDistortionRingVertex, 738>(
                    s_pWaterDistortionRingShader, m_worldMin, m_worldMax, vPos, fRadius,
                    event.worldVelocity, fLifetime, fAge);
            }
        }
    }

    RedRenderer::pcSetRenderTarget(pOldTarget, pOldDepth);
    RedRenderer::pcSetViewport(viewport);
}

inline void pcOceanShader::SetBaseMap(RedTexture* pTexture, RedTextureTransform* pTransform)
{
    m_baseMap = pTexture;
    if (pTransform)
    {
        m_textureTransform = *pTransform;
    }
    else
    {
        m_textureTransform.m_bTransform = 0;
    }
}

inline void pcOceanShader::SetFoamMap(RedTexture* pTexture, RedTextureTransform* pTransform)
{
    m_foamMap = pTexture;
    if (pTransform)
    {
        m_foamMapTransform = *pTransform;
    }
    else
    {
        m_foamMapTransform.m_bTransform = 0;
    }
}

void RedWater::pcRenderFarOceanWaterPatches()
{
    if (!bEnable)
    {
        return;
    }

    PblMatrix mPatch = gMatrixIdentity;
    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fTime = m_waterTimeStamp.GetElapsed();
    float fScrollU = m_velocityU * fTime;
    fScrollU -= (float)(int)fScrollU;
    float fScrollV = m_velocityV * fTime;
    fScrollV -= (float)(int)fScrollV;

    RedTextureTransform baseTransform;
    baseTransform.m_bTransform = 1;
    baseTransform.m_Transform[0][0] = m_tilesU;
    baseTransform.m_Transform[1][0] = 0.0f;
    baseTransform.m_Transform[0][1] = 0.0f;
    baseTransform.m_Transform[1][1] = m_tilesV;
    baseTransform.m_Transform[2][0] = m_tilesU * fScrollU;
    baseTransform.m_Transform[2][1] = m_tilesV * fScrollV;
    RedTextureTransform foamTransform;
    foamTransform.m_bTransform = 1;
    foamTransform.m_Transform[0][0] = RedWater::m_foamTilesU;
    foamTransform.m_Transform[1][0] = 0.0f;
    foamTransform.m_Transform[0][1] = 0.0f;
    foamTransform.m_Transform[1][1] = RedWater::m_foamTilesV;
    foamTransform.m_Transform[2][0] = RedWater::m_foamTilesU * fScrollU;
    foamTransform.m_Transform[2][1] = RedWater::m_foamTilesV * fScrollV;
    s_pOceanWaterShader->SetBaseMap(RedTexture::Find(m_uiTextureHash), &baseTransform);
    s_pOceanWaterShader->SetFoamMap(RedTexture::Find(RedWater::m_uiFoamTextureHash), &foamTransform);

    float fNear = FLRenderer::GetNearSceneFadeStart();
    float fFar = m_farSceneRange;
    if (fFar == 0.0f)
    {
        fFar = FLRenderer::GetFarSceneRange();
    }
    RedCamera camera(*pCamera);
    if (fFar > FLRenderer::GetNearSceneFadeStart())
    {
        camera.SetNearFarPlane(fNear, fFar);
    }
    BuildPatchCache(&camera, true, VISIBILITYTEST_NONE);

    if (m_patchCacheSize > 0)
    {
        float fHeight = m_minPatchHeight + (m_maxPatchHeight - m_minPatchHeight) * 0.5f;
        for (int i = 0; i < m_patchCacheSize; ++i)
        {
            float fZ = m_patchCache[i].bbox._vMin.z;
            float fX = m_patchCache[i].bbox._vMin.x;
            mPatch.m[3][0] = fX;
            mPatch.m[3][1] = fHeight;
            mPatch.m[3][2] = fZ;
            mPatch.m[3][3] = 1.0f;
            RedRenderer::pcRenderPrimitive(m_pLowResPrim,
                                           s_pOceanWaterShader,
                                           mPatch,
                                           RedColor::WHITE, 0, 0, 0,
                                           0);
        }
    }
}

void RedWater::pcRenderWaterSplashes()
{
    if (m_numWaterEvents <= 0)
    {
        return;
    }

    const RedCamera* pCamera = RedRenderer::GetCamera();
    GeometryModeT geometry = RedRenderer::pcGetGeometryMode();
    for (int i = 0; i < m_numWaterEvents; ++i)
    {
        if (m_eventCache[i].type != WATEREVENT_SPLASH)
        {
            continue;
        }

        float fAge = m_waterTimeStamp.GetElapsed() - m_eventCache[i].startTime;
        float fRadius = m_eventCache[i].radius * 4.0f + 1.0f;
        if (SquaredLength(pCamera->GetMatrix().GetTranslation() - m_eventCache[i].worldPos) < WATEREVENT_MAX_VISIBLE_DISTANCESQR)
        {
            ++m_eventCache[i].in_range;
        }
        if (pCamera->ClassifySphere(m_eventCache[i].worldPos, fRadius, -1.0f) == RedCamera::VISIBILITY_NONE)
        {
            continue;
        }

        PblVector3 vPos = m_eventCache[i].worldPos;
        unsigned int uiSeed = (unsigned int)(m_eventCache[i].startTime * 4096.0f);
        vPos.y = m_waterHeight + m_fWaterHeightOffset;
        if (geometry == GEOMETRYMODE_COMPRESSED)
        {
            pcRenderSplash<CompressedWaterSplashVertex, 37506>(
                s_pWaterSplashShader, m_worldMin, m_worldMax, vPos, m_eventCache[i].radius,
                WATERSPLASH_OUTER_ANGLE, m_eventCache[i].radius * 2.0f + 5.0f, m_eventCache[i].worldVelocity, uiSeed,
                fAge);
            if (m_eventCache[i].radius >= 1.0f)
            {
                pcRenderSplash<CompressedWaterSplashVertex, 37506>(
                    s_pWaterSplashShader, m_worldMin, m_worldMax, vPos, m_eventCache[i].radius * 0.3f,
                    WATERSPLASH_INNER_ANGLE, m_eventCache[i].radius * 3.0f + 5.0f, m_eventCache[i].worldVelocity,
                    uiSeed + 0x81234567, fAge);
            }
        }
        else
        {
            pcRenderSplash<WaterSplashVertex, 642>(
                s_pWaterSplashShader, m_worldMin, m_worldMax, vPos, m_eventCache[i].radius,
                WATERSPLASH_OUTER_ANGLE, m_eventCache[i].radius * 2.0f + 5.0f, m_eventCache[i].worldVelocity, uiSeed,
                fAge);
            if (m_eventCache[i].radius >= 1.0f)
            {
                pcRenderSplash<WaterSplashVertex, 642>(
                    s_pWaterSplashShader, m_worldMin, m_worldMax, vPos, m_eventCache[i].radius * 0.3f,
                    WATERSPLASH_INNER_ANGLE, m_eventCache[i].radius * 3.0f + 5.0f, m_eventCache[i].worldVelocity,
                    uiSeed + 0x81234567, fAge);
            }
        }
    }
}

void RedWater::pcReset(ResetFlagsT eFlags)
{
    if (!(eFlags & RESETFLAGS_FREE_RESOURCES))
    {
        return;
    }
    if (!m_aVisibilityCache)
    {
        return;
    }
    for (int i = 0; i < 1024; ++i)
    {
        if (m_aVisibilityCache[i].pVisibilityQuery)
        {
            m_aVisibilityCache[i].pVisibilityQuery->Release();
            m_aVisibilityCache[i].pVisibilityQuery = 0;
        }
    }
}

void RedWater::pcSetupShaders()
{
    RedTextureTransform transform1;
    RedTextureTransform transform2;
    pcWaterShader::SetSpecularDirection(m_vSpecularDirection);
    float fTime = m_waterTimeStamp.GetElapsed();

    float fScrollU = m_velocityU * fTime;
    float fScrollV = m_velocityV * fTime;
    s_bWaterShaderSetupPending = false;
    transform1.SetOriginScale(fScrollU - (float)(int)fScrollU,
                              fScrollV - (float)(int)fScrollV, m_tilesU, m_tilesV);
    transform2.SetOriginScale(-fScrollU - (float)(int)-fScrollU,
                              -fScrollV - (float)(int)-fScrollV, m_tilesU, m_tilesV);

    if (!s_pNormalWaterShader)
    {
        return;
    }

    s_pNormalWaterShader->SetDiffuseMap(RedTexture::Find(m_uiTextureHash), &transform1,
                                        RedTexture::Find(m_uiTextureHash), &transform2, 0.5f);

    float fMaskU = m_fSpecularMaskScrollU * fTime;
    float fMaskV = m_fSpecularMaskScrollV * fTime;
    transform1.SetOriginScale(fMaskU - (float)(int)fMaskU,
                              fMaskV - (float)(int)fMaskV,
                              m_fSpecularMaskTileU, m_fSpecularMaskTileV);
    if (m_uiNumSpecularMaskTextures)
    {
        float fFrame = m_fSpecularMaskTexturesFrameRate * fTime;
        int iFrame = (int)fFrame;
        unsigned int uiCurrent = iFrame % m_uiNumSpecularMaskTextures;
        unsigned int uiNext = (iFrame + 1) % m_uiNumSpecularMaskTextures;
        s_pNormalWaterShader->SetSpecularMask(
            RedTexture::Find(m_uiSpecularMaskTextures[uiCurrent]),
            &transform1,
            RedTexture::Find(m_uiSpecularMaskTextures[uiNext]),
            &transform1, fFrame - (float)iFrame);
    }

    transform1.SetOriginScale(0.0f, 0.0f, m_tilesU, m_tilesV);
    if (m_uiNumBumpMapTextures)
    {
        float fFrame = m_fBumpMapTexturesFrameRate * fTime;
        int iFrame = (int)fFrame;
        unsigned int uiCurrent = iFrame % m_uiNumBumpMapTextures;
        unsigned int uiNext = (iFrame + 1) % m_uiNumBumpMapTextures;
        s_pNormalWaterShader->SetBumpMap(
            RedTexture::Find(m_uiBumpMapTextures[uiCurrent]), &transform1,
            RedTexture::Find(m_uiBumpMapTextures[uiNext]),
            &transform1, fFrame - (float)iFrame);
    }
    if (m_uiNumNormalMapTextures)
    {
        float fFrame = m_fNormalMapTexturesFrameRate * fTime;
        int iFrame = (int)fFrame;
        unsigned int uiCurrent = iFrame % m_uiNumNormalMapTextures;
        unsigned int uiNext = (iFrame + 1) % m_uiNumNormalMapTextures;
        s_pNormalWaterShader->SetNormalMap(
            RedTexture::Find(m_uiNormalMapTextures[uiCurrent]),
            &transform1,
            RedTexture::Find(m_uiNormalMapTextures[uiNext]),
            &transform1, fFrame - (float)iFrame);
    }

    s_pNormalWaterShader->SetReflectionMap(FLRenderer::pcGetReflectionTexture(m_reflectionID));
    s_pNormalWaterShader->SetProjectedNormalMap(RedRenderer::pcGetBuffer(PC_BUFFER_TEMP));
}

void RedWater::pcRenderWaterPatches()
{
    if (!bEnable)
    {
        return;
    }
    PblMatrix mPatch = gMatrixIdentity;
    PblMatrix mWorld = gMatrixIdentity;
    mWorld.m[3][1] = m_fWaterHeightOffset;
    pcSetupShaders();
    unsigned short uiLastVisibilityID = 0;
    for (int i = 0; i < m_patchCacheSize; ++i)
    {
        if (m_bEnableVisibilityTest && uiLastVisibilityID != m_patchCache[i].uiVisibilityID)
        {
            if (uiLastVisibilityID)
            {
                RedWater::pcEndVisibilityTest(uiLastVisibilityID);
            }
            uiLastVisibilityID = m_patchCache[i].uiVisibilityID;
            if (uiLastVisibilityID)
            {
                RedWater::pcBeginVisibilityTest(uiLastVisibilityID);
            }
        }
        if (m_patchCache[i].pCustomMesh)
        {
            RedRenderer::pcRenderPrimitive((pcRedPrimitive*)m_patchCache[i].pCustomMesh,
                                           s_pNormalWaterShader,
                                           mWorld,
                                           RedColor::WHITE,
                                           0x200, 0, 0, 0);
        }
        else
        {
            mPatch.SetTranslation(m_patchCache[i].bbox._vMin);
            RedRenderer::pcRenderPrimitive(m_pHighResPrim,
                                           s_pNormalWaterShader,
                                           mPatch,
                                           RedColor::WHITE,
                                           0x200, 0, 0, 0);
        }
    }
    if (uiLastVisibilityID)
    {
        RedWater::pcEndVisibilityTest(uiLastVisibilityID);
    }
}

void RedWater::pcRenderWaterRings()
{
    const RedCamera* pCamera = RedRenderer::GetCamera();
    GeometryModeT geometry = RedRenderer::pcGetRenderCaps().geometry;
    for (int i = 0; i < m_numWaterEvents; ++i)
    {
        WaterEvent& event = m_eventCache[i];
        if (event.type == WATEREVENT_SPLASH)
        {
            continue;
        }
        float fAge = m_waterTimeStamp.GetElapsed() - event.startTime;
        float fRadius = fAge * 1.5f + event.radius;
        float fDX = pCamera->_Matrix.m[3][0] - event.worldPos.x;
        float fDZ = pCamera->_Matrix.m[3][2] - event.worldPos.z;
        float fDY = pCamera->_Matrix.m[3][1] - event.worldPos.y;
        if (fDX * fDX + fDY * fDY + fDZ * fDZ < WATEREVENT_MAX_VISIBLE_DISTANCESQR)
        {
            ++event.in_range;
        }
        if (pCamera->ClassifySphere(event.worldPos, fRadius, -1.0f) == RedCamera::VISIBILITY_NONE)
        {
            continue;
        }
        PblVector3 vPos = event.worldPos;
        vPos.y = m_waterHeight + m_fWaterHeightOffset;
        float fLifetime = event.expireTime - event.startTime;
        if (geometry == GEOMETRYMODE_COMPRESSED)
        {
            if (event.type == WATEREVENT_RING)
            {
                pcRenderRing<CompressedWaterRingVertex, 37506>(s_pWaterRingShader, m_worldMin, m_worldMax, vPos,
                            fRadius, fLifetime, fAge);
            }
            else
            {
                pcRenderWakeRing<CompressedWaterRingVertex, 37506>(
                    s_pWaterRingShader, m_worldMin, m_worldMax, vPos, fRadius,
                    event.worldVelocity, fLifetime, fAge);
            }
        }
        else
        {
            if (event.type == WATEREVENT_RING)
            {
                pcRenderRing<WaterRingVertex, 642>(s_pWaterRingShader, m_worldMin, m_worldMax, vPos,
                            fRadius, fLifetime, fAge);
            }
            else
            {
                pcRenderWakeRing<WaterRingVertex, 642>(
                    s_pWaterRingShader, m_worldMin, m_worldMax, vPos, fRadius,
                    event.worldVelocity, fLifetime, fAge);
            }
        }
    }
}

template <class T, unsigned int FORMAT>
void RedWater::pcRenderRing(pcRedShader* pShader, const PblVector3& vWorldMin,
                            const PblVector3& vWorldMax, const PblVector3& vPos,
                            float fRadius, float fLifetime, float fAge)
{
    float fProgress = fAge / fLifetime;
    float fFade;
    if (fProgress < WATERRING_MAX_ALPHA_AT_TIME)
    {
        fFade = WATERRING_MAX_ALPHASCALE_BEFORE_TIME * fProgress;
    }
    else
    {
        fFade = (1.0f - fProgress) * WATERRING_MAX_ALPHASCALE_AFTER_TIME;
    }
    float fU = 0.0f;
    if (fFade < 0.0f)
    {
        return;
    }
    float fAlpha = (fLifetime * WATERRING_MAX_ALPHA / WATERRING_MAX_ALPHA_AT_LIFETIME) * fFade;
    if (fAlpha > WATERRING_MAX_ALPHA)
    {
        fAlpha = WATERRING_MAX_ALPHA;
    }

    PblBox box;
    box._vMin = vWorldMin;
    box._vMax = vWorldMax;
    pcRedPrimitive* pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, FORMAT, sizeof(T),
                                                   82, 0, false);
    pPrim->m_bbox = box;
    CompressedPos::SetBoundingBox(box);
    T* pVert = (T*)pPrim->BeginVertexData();
    if (!pVert)
    {
        return;
    }
    float fInner = fRadius - WATERRING_INNERWIDTH;
    float fOuter = fRadius + WATERRING_OUTERWIDTH;
    float fInnerV = 0.0f;
    if (fInner < 0.0f)
    {
        fInnerV = fInner / -(WATERRING_INNERWIDTH + WATERRING_OUTERWIDTH);
        fInner = 0.0f;
    }
    RedColor color(255, 255, 255, (unsigned char)(fAlpha * 255.0f));
    for (int i = 0; i <= 40; ++i)
    {
        float fSin, fCos;
        PblMath::SinCos(&fSin, &fCos, (float)i * PblMath::fTwoPi / 40.0f);
        pVert->pos.SetPos(vPos.x + fCos * fInner, vPos.y + WATERRING_HEIGHT_BIAS,
                          vPos.z + fSin * fInner);
        pVert->uv.SetUV(fU, 1.0f - fInnerV);
        pVert->color = color;
        ++pVert;
        pVert->pos.SetPos(vPos.x + fCos * fOuter, vPos.y + WATERRING_HEIGHT_BIAS,
                          vPos.z + fSin * fOuter);
        pVert->uv.SetUV(fU, 0.0f);
        pVert->color = color;
        ++pVert;
        fU += WATERRING_TEX_STEP;
    }
    pPrim->EndVertexData();
    RedRenderer::pcRenderPrimitive(pPrim, pShader, gMatrixIdentity,
                                   RedColor::WHITE, 0x200, 0, 0, 0);
    pPrim->Release();
}

void RedWater::pcRenderFarWaterPatches()
{
    if (!bEnable)
    {
        return;
    }

    PblMatrix mPatch = gMatrixIdentity;
    PblMatrix mWorld = gMatrixIdentity;
    mWorld.m[3][1] = m_fWaterHeightOffset;
    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fNear = FLRenderer::GetNearSceneFadeStart();
    float fFar = m_farSceneRange;
    if (fFar == 0.0f)
    {
        fFar = FLRenderer::GetFarSceneRange();
    }
    RedCamera camera(*pCamera);
    camera.SetNearFarPlane(fNear, fFar);
    m_uiVisibilityCacheSize_FarScene = 0;
    m_uiVisibilityCacheSize = 0;
    BuildPatchCache(&camera, false,
                    m_bEnableVisibilityTest ? VISIBILITYTEST_ASSIGNID : VISIBILITYTEST_NONE);
    m_uiVisibilityCacheSize_FarScene = m_uiVisibilityCacheSize;

    if (m_patchCacheSize > 0)
    {
        pcSetupShaders();
        unsigned short uiLastVisibilityID = 0;
        for (int i = 0; i < m_patchCacheSize; ++i)
        {
            if (m_bEnableVisibilityTest && uiLastVisibilityID != m_patchCache[i].uiVisibilityID)
            {
                if (uiLastVisibilityID)
                {
                    RedWater::pcEndVisibilityTest(uiLastVisibilityID);
                }
                uiLastVisibilityID = m_patchCache[i].uiVisibilityID;
                if (uiLastVisibilityID)
                {
                    RedWater::pcBeginVisibilityTest(uiLastVisibilityID);
                }
            }
            if (m_patchCache[i].pCustomMesh)
            {
                RedRenderer::pcRenderPrimitive((pcRedPrimitive*)m_patchCache[i].pCustomMesh,
                                               s_pNormalWaterShader,
                                               mWorld,
                                               RedColor::WHITE,
                                               0x200, 0, 0, 0);
            }
            else
            {
                mPatch.SetTranslation(m_patchCache[i].bbox._vMin);
                RedRenderer::pcRenderPrimitive(m_pLowResPrim,
                                               s_pNormalWaterShader,
                                               mPatch,
                                               RedColor::WHITE,
                                               0x200, 0, 0, 0);
            }
        }
        if (uiLastVisibilityID)
        {
            RedWater::pcEndVisibilityTest(uiLastVisibilityID);
        }
    }
}

void RedWater::pcRenderOceanWaterPatches()
{
    if (!bEnable)
    {
        return;
    }

    PblMatrix mPatch = gMatrixIdentity;
    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fTime = m_waterTimeStamp.GetElapsed();
    float fScrollU = m_velocityU * fTime;
    fScrollU -= (float)(int)fScrollU;
    float fScrollV = m_velocityV * fTime;
    fScrollV -= (float)(int)fScrollV;

    RedTextureTransform baseTransform;
    baseTransform.m_bTransform = 1;
    baseTransform.m_Transform[1][1] = m_tilesV;
    baseTransform.m_Transform[0][0] = m_tilesU;
    baseTransform.m_Transform[1][0] = 0.0f;
    baseTransform.m_Transform[0][1] = 0.0f;
    baseTransform.m_Transform[2][0] = m_tilesU * fScrollU;
    baseTransform.m_Transform[2][1] = m_tilesV * fScrollV;
    RedTextureTransform foamTransform;
    foamTransform.m_bTransform = 1;
    foamTransform.m_Transform[1][1] = RedWater::m_foamTilesV;
    foamTransform.m_Transform[0][0] = RedWater::m_foamTilesU;
    foamTransform.m_Transform[1][0] = 0.0f;
    foamTransform.m_Transform[0][1] = 0.0f;
    foamTransform.m_Transform[2][0] = RedWater::m_foamTilesU * fScrollU;
    foamTransform.m_Transform[2][1] = RedWater::m_foamTilesV * fScrollV;
    s_pOceanWaterShader->SetBaseMap(RedTexture::Find(m_uiTextureHash), &baseTransform);
    s_pOceanWaterShader->SetFoamMap(RedTexture::Find(RedWater::m_uiFoamTextureHash), &foamTransform);
    BuildPatchCache(pCamera, true, VISIBILITYTEST_NONE);

    if (m_patchCacheSize > 0)
    {
        float fHeight = m_minPatchHeight + (m_maxPatchHeight - m_minPatchHeight) * 0.5f;
        for (int i = 0; i < m_patchCacheSize; ++i)
        {
            float fZ = m_patchCache[i].bbox._vMin.z;
            float fX = m_patchCache[i].bbox._vMin.x;
            mPatch.m[3][0] = fX;
            mPatch.m[3][1] = fHeight;
            mPatch.m[3][2] = fZ;
            mPatch.m[3][3] = 1.0f;
            RedRenderer::pcRenderPrimitive(m_pHighResPrim,
                                           s_pOceanWaterShader,
                                           mPatch,
                                           RedColor::WHITE,
                                           0x200, 0, 0, 0);
        }
    }
}
