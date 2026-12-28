#include "stage4_prof.h"
extern "C" int R0FarTerrOn(void);
extern "C" int R0FarLowRes(void);
extern "C" int R0SkyPartOn(void);
extern "C" void Stage2Log(const char* fmt, ...);
#include "pcRedTerrain.h"

#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedIndexBuffer.h"
#include "RedEngineFL/Graphics/PC/pcRedVertexBuffer.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblFile.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcTerrainShader.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcTerrainShader2.h"
#include "RedEngineFL/Memory/engineAlloc.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedLight.h"
#include "RedEngineFL/Util/RedCommandConsole.h"
#include "RedEngineFL/Application/RedTerrain.h"
#include "pcFLRender.h"

#include <math.h>

void RedTerrain::SetBumpDetailTexture(unsigned int uiHash, float fScale, float fStrength)
{
    _TerrainRenderable.SetBumpDetailTexture(uiHash, fScale, fStrength);
}

void RedTerrain::SetBumpSpecularTexture(unsigned int, float)
{
}

void TerrainRenderable::_RenderLowRes(unsigned int uiFlags) const
{
    if (m_fFarTerrainMaxDistance <= 0.0f)
    {
        return;
    }

    const RedCamera* pCurrent = RedRenderer::GetCamera();
    RedCamera camera(*pCurrent);
    float fZoom = pCurrent->GetZoom();
    float fNear, fFar, fWidth, fHeight;
    pCurrent->GetFrustum(fNear, fFar, fWidth, fHeight);
    camera.SetZoom(fZoom);
    float fFarPlane = m_fFarTerrainMaxDistance;
    camera.SetNearFarPlane(fZoom * (uiFlags & 0x200000 ? FLRenderer::GetNearPlane()
                                                       : FLRenderer::GetNearSceneFadeStart()),
                           fFarPlane);

    int xStart = 0;
    int xEnd = m_iLowResPatchesPerDimension;
    int xStep = 1;
    if (-pCurrent->GetMatrix().m[2][0] < 0.0f)
    {
        xStart = m_iLowResPatchesPerDimension - 1;
        xEnd = -1;
        xStep = -1;
    }
    int zStart = 0;
    int zEnd = m_iLowResPatchesPerDimension;
    int zStep = 1;
    if (-pCurrent->GetMatrix().m[2][2] < 0.0f)
    {
        zStart = m_iLowResPatchesPerDimension - 1;
        zEnd = -1;
        zStep = -1;
    }
    for (int z = zStart; z != zEnd; z += zStep)
    {
        for (int x = xStart; x != xEnd; x += xStep)
        {
            const LowResPatch& patch = m_aLowResPatches[x + z * m_iLowResPatchesPerDimension];
            if (!patch.pPrim)
            {
                continue;
            }
            const PblVector3& vMin = patch.bbox._vMin;
            const PblVector3& vMax = patch.bbox._vMax;
            PblVector3 vExtent = (vMax - vMin) * 0.5f;
            PblVector3 vCenter = (vMax + vMin) * 0.5f;
            if (camera.ClassifyAABox(vCenter, vExtent) == RedCamera::VISIBILITY_NONE)
            {
                continue;
            }
            if (pcTerrainShader2::IsEnabled())
            {
                RedRenderer::pcRenderPrimitive(patch.pPrim,
                                               m_pFarShader2,
                                               gMatrixIdentity,
                                               RedColor::WHITE,
                                               uiFlags | 0x1000000, 0, 0, 0);
            }
            else
            {
                RedRenderer::pcRenderPrimitive(patch.pPrim,
                                               m_pFarShader,
                                               gMatrixIdentity,
                                               RedColor::WHITE,
                                               uiFlags | 0x1000000, 0, 0, 0);
            }
        }
    }
}

bool bTerrainEnable = true;

extern "C" { int g_r0NoTerrMerge = 0; }
struct R0FarPart
{
    pcRedPrimitive* pPrim;
    pcTerrainShader2* pShader;
    PblBox tight;
    unsigned int uiStamp;
};
struct R0TerrMerge
{
    int iGroup;
    unsigned int uiStamp;
    int iParts, iMaxParts;
    R0FarPart* aParts;
    short* aiPart;
    unsigned char* aShift;
    short* aBase;
    unsigned int* aLayers;
    pcRedVertexBuffer** apVB;
    unsigned int* aStart;
    unsigned short* aIdx;
    unsigned int uiNumIdx;
};
static R0TerrMerge s_merge;

static void R0MergeFreeLoad()
{
    delete[] s_merge.aBase; s_merge.aBase = 0;
    delete[] s_merge.aLayers; s_merge.aLayers = 0;
    delete[] s_merge.aStart; s_merge.aStart = 0;
    delete[] s_merge.aIdx; s_merge.aIdx = 0;
    if (s_merge.apVB)
    {
        const int n = (RedTerrain::_iPatchesPerDimension / s_merge.iGroup) * (RedTerrain::_iPatchesPerDimension / s_merge.iGroup);
        for (int i = 0; i < n; ++i)
            if (s_merge.apVB[i]) s_merge.apVB[i]->Release();
        delete[] s_merge.apVB; s_merge.apVB = 0;
    }
}
static void R0MergeFree()
{
    if (s_merge.iGroup) R0MergeFreeLoad();
    for (int i = 0; i < s_merge.iParts; ++i)
        if (s_merge.aParts[i].pPrim) s_merge.aParts[i].pPrim->Release();
    delete[] s_merge.aParts; s_merge.aParts = 0;
    delete[] s_merge.aiPart; s_merge.aiPart = 0;
    delete[] s_merge.aShift; s_merge.aShift = 0;
    s_merge.iGroup = 0; s_merge.iParts = 0; s_merge.iMaxParts = 0; s_merge.uiNumIdx = 0;
}
static void R0MergeBegin()
{
    R0MergeFree();
    const int D = RedTerrain::_iPatchesPerDimension;
    if (g_r0NoTerrMerge || RedTerrain::_iPatchPointsPerDimension != 8 || D < 8 || D > 256 || (D & 7) ||
        RedTerrain::_iNumPatches != D * D || !pcTerrainShader2::IsEnabled() ||
        RedRenderer::pcGetGeometryMode() != GEOMETRYMODE_COMPRESSED ||
        RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
        return;
    s_merge.iGroup = D <= 32 ? 4 : 8;
    const int n = D * D, g = (D / s_merge.iGroup) * (D / s_merge.iGroup);
    s_merge.aiPart = new short[n];
    s_merge.aShift = new unsigned char[n];
    s_merge.aBase = new short[n];
    s_merge.aLayers = new unsigned int[n];
    s_merge.apVB = new pcRedVertexBuffer*[g];
    s_merge.aStart = new unsigned int[g];
    for (int i = 0; i < n; ++i) { s_merge.aiPart[i] = -1; s_merge.aShift[i] = 0; s_merge.aBase[i] = -1; s_merge.aLayers[i] = 0; }
    for (int i = 0; i < g; ++i) { s_merge.apVB[i] = 0; s_merge.aStart[i] = 0; }
}
static inline int R0MergeGroupOf(int iPatch)
{
    const int D = RedTerrain::_iPatchesPerDimension, G = s_merge.iGroup;
    return ((iPatch / D) / G) * (D / G) + (iPatch % D) / G;
}

static PblBox R0MergeGroupBox(int iPatch)
{
    const int D = RedTerrain::_iPatchesPerDimension, G = s_merge.iGroup;
    const float fSize = (float)(RedTerrain::_iPatchPointsPerDimension * G) * RedTerrain::_fMetersPerPoint;
    const float fX = (float)((iPatch % D) / G) * fSize - RedTerrain::_fTerrainCenterX;
    const float fZ = (float)((iPatch / D) / G) * fSize - RedTerrain::_fTerrainCenterZ;
    const float fY = 32767.0f * RedTerrain::_fHeightScale;
    return PblBox(fX, -fY, fZ, fX + fSize, fY, fZ + fSize);
}
static PblBox R0PatchBox(int iPatch, const TerrainRenderable::Patch& patch)
{
    if (!s_merge.aShift) return patch.apPrim[0]->m_bbox;
    const int D = RedTerrain::_iPatchesPerDimension;
    const float fSize = (float)RedTerrain::_iPatchPointsPerDimension * RedTerrain::_fMetersPerPoint;
    const float fX = (float)(iPatch % D) * fSize - RedTerrain::_fTerrainCenterX;
    const float fZ = (float)(iPatch / D) * fSize - RedTerrain::_fTerrainCenterZ;
    const float fMin = (float)patch.iHeightMin;
    return PblBox(fX, fMin * RedTerrain::_fHeightScale, fZ, fX + fSize,
                  (65535.0f / (float)(1 << s_merge.aShift[iPatch]) + fMin) * RedTerrain::_fHeightScale, fZ + fSize);
}

static pcRedVertexBuffer* R0MergeVertices(int iPatch, const TerrainRenderable::Patch& patch, int iShift,
                                          unsigned char* pData, unsigned int& ruiStart)
{
    const int D = RedTerrain::_iPatchesPerDimension, G = s_merge.iGroup;
    const int iSlotX = (iPatch % D) % G, iSlotZ = (iPatch / D) % G;
    for (int v = 0; v < 81; ++v)
    {
        short* p = (short*)(pData + v * 16);
        if (iShift < 0 || iShift > 15 || (((int)p[1] + 32768) & ((1 << iShift) - 1))) return 0;
        const int h = (int)patch.iHeightMin + (((int)p[1] + 32768) >> iShift);
        if (h > 32767) return 0;
    }
    for (int v = 0; v < 81; ++v)
    {
        short* p = (short*)(pData + v * 16);
        p[1] = (short)((int)patch.iHeightMin + (((int)p[1] + 32768) >> iShift));
        for (int a = 0; a < 3; a += 2)
        {
            float f = ((float)p[a] + 32767.0f) * (8.0f / 65534.0f);
            const float fNear = (float)floor(f + 0.5f);
            if ((float)fabs(f - fNear) < 0.01f) f = fNear;
            const float s = (((float)(a ? iSlotZ : iSlotX) * 8.0f + f) / (8.0f * (float)G) - 0.5f) * 65534.0f;
            p[a] = (short)(int)floor(s + 0.5f);
        }
    }
    const int iG = R0MergeGroupOf(iPatch);
    if (!s_merge.apVB[iG])
    {

        unsigned int uiCount = (unsigned int)(G * G * 81);
        if (uiCount < 0x8000 / 16) uiCount = 0x8000 / 16;
        s_merge.apVB[iG] = pcRedVertexBuffer::Create(uiCount, 16, true, true);
        s_merge.aStart[iG] = 0xffffffffu;
    }
    pcRedVertexBuffer* pVB = s_merge.apVB[iG];
    void* pOut = pVB->Lock(81, ruiStart);
    if (!pOut) { pVB->Unlock(); return 0; }
    memcpy(pOut, pData, 81 * 16);
    pVB->Unlock();
    if (s_merge.aStart[iG] == 0xffffffffu) s_merge.aStart[iG] = ruiStart;
    s_merge.aBase[iPatch] = (short)(ruiStart - s_merge.aStart[iG]);
    s_merge.aShift[iPatch] = (unsigned char)iShift;
    pVB->AddRef();
    return pVB;
}
static unsigned int R0MergeIndices(const short* aBase, int n, unsigned short* pOut)
{

    unsigned int o = 0;
    for (int i = 0; i < n; ++i)
    {
        if (o)
        {
            const unsigned short uiLast = pOut[o - 1];
            pOut[o++] = uiLast;
            if (!(o & 1)) pOut[o++] = uiLast;
            pOut[o++] = (unsigned short)(aBase[i] + s_merge.aIdx[0]);
        }
        for (unsigned int k = 0; k < s_merge.uiNumIdx; ++k) pOut[o++] = (unsigned short)(aBase[i] + s_merge.aIdx[k]);
    }
    return o;
}
static void R0MergeEnd(TerrainRenderable::Patch* aPatches, unsigned int uiFormat)
{
    if (!s_merge.iGroup) return;
    const int D = RedTerrain::_iPatchesPerDimension, G = s_merge.iGroup, GD = D / G;
    int nPart = 0, nMerged = 0, nLone = 0;
    if (s_merge.aIdx && s_merge.uiNumIdx)
    {
        s_merge.iMaxParts = 0;
        pcRedIndexBuffer* pUniform = 0;
        unsigned int uiUniformStart = 0, uiUniformNum = 0;
        unsigned short* pTmp = new unsigned short[G * G * (s_merge.uiNumIdx + 4)];
        for (int iPass = 0; iPass < 2; ++iPass)
        {
            if (iPass) { s_merge.iMaxParts = nPart; s_merge.aParts = new R0FarPart[nPart ? nPart : 1]; nPart = 0; }
            for (int iG = 0; iG < GD * GD; ++iG)
            {
                bool abDone[64];
                for (int i = 0; i < G * G; ++i) abDone[i] = false;
                for (int i = 0; i < G * G; ++i)
                {
                    const int iP = ((iG / GD) * G + i / G) * D + (iG % GD) * G + i % G;
                    if (abDone[i] || s_merge.aBase[iP] < 0 || !aPatches[iP].apPrim[0] || !aPatches[iP].apShader2[0]) continue;
                    short aBase[64]; int aiP[64]; int n = 0; bool bUniform = true;
                    for (int j = i; j < G * G; ++j)
                    {
                        const int jP = ((iG / GD) * G + j / G) * D + (iG % GD) * G + j % G;
                        if (abDone[j] || s_merge.aBase[jP] < 0 || !aPatches[jP].apPrim[0] || s_merge.aLayers[jP] != s_merge.aLayers[iP]) continue;
                        abDone[j] = true;
                        if (s_merge.aBase[jP] != n * 81) bUniform = false;
                        aBase[n] = s_merge.aBase[jP]; aiP[n++] = jP;
                    }
                    if (n < 2) { if (iPass) ++nLone; continue; }
                    if (!iPass) { ++nPart; continue; }
                    bUniform = bUniform && n == G * G;
                    pcRedIndexBuffer* pIB; unsigned int uiStart, uiNum;
                    if (bUniform && pUniform) { pIB = pUniform; uiStart = uiUniformStart; uiNum = uiUniformNum; pIB->AddRef(); }
                    else
                    {
                        uiNum = R0MergeIndices(aBase, n, pTmp);
                        pIB = pcRedIndexBuffer::Create(uiNum, true, true);
                        void* pOut = pIB->Lock(uiNum, uiStart);
                        if (pOut) memcpy(pOut, pTmp, uiNum * sizeof(unsigned short));
                        pIB->Unlock();
                        if (!pOut) { pIB->Release(); continue; }
                        if (bUniform) { pUniform = pIB; uiUniformStart = uiStart; uiUniformNum = uiNum; pIB->AddRef(); }
                    }
                    R0FarPart& part = s_merge.aParts[nPart];
                    part.pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, uiNum - 2, uiFormat, (unsigned int)(G * G * 81),
                                                        s_merge.aStart[iG], s_merge.apVB[iG], uiStart, pIB);
                    pIB->Release();
                    part.pPrim->SetBoundingBox(R0MergeGroupBox(iP));
                    part.pShader = aPatches[iP].apShader2[0];
                    part.uiStamp = 0;
                    part.tight = R0PatchBox(iP, aPatches[iP]);
                    for (int k = 0; k < n; ++k)
                    {
                        const PblBox b = R0PatchBox(aiP[k], aPatches[aiP[k]]);
                        if (b._vMin.x < part.tight._vMin.x) part.tight._vMin.x = b._vMin.x;
                        if (b._vMin.y < part.tight._vMin.y) part.tight._vMin.y = b._vMin.y;
                        if (b._vMin.z < part.tight._vMin.z) part.tight._vMin.z = b._vMin.z;
                        if (b._vMax.x > part.tight._vMax.x) part.tight._vMax.x = b._vMax.x;
                        if (b._vMax.y > part.tight._vMax.y) part.tight._vMax.y = b._vMax.y;
                        if (b._vMax.z > part.tight._vMax.z) part.tight._vMax.z = b._vMax.z;
                        s_merge.aiPart[aiP[k]] = (short)nPart;
                    }
                    nMerged += n;
                    ++nPart;
                }
            }
        }
        s_merge.iParts = nPart;
        if (pUniform) pUniform->Release();
        delete[] pTmp;
    }
    Stage2Log("R0TERRMERGE %dx%d patches, group %d: %d merged into %d parts, %d alone", D, D, G, nMerged, nPart, D * D - nMerged);
    (void)nLone;
    R0MergeFreeLoad();
}

bool bForceFullDetail = true;

static RedCommandConsole cvForceFullDetail("terrain.ForceFullDetail", MultiVar(&bForceFullDetail));

TerrainRenderable _TerrainRenderable;

TerrainRenderable::TerrainRenderable()
{
    Init();
}

TerrainRenderable::~TerrainRenderable()
{
    Deinit();
}

void RedTerrain::Activate()
{
    if (RedTerrain::_bEnable)
    {
        _TerrainRenderable.Activate();
    }
}

void TerrainRenderable::Activate()
{
    QualityT eQuality = RedRenderer::pcGetRenderOptions().terrainQuality;
    bool bBumpMapping = RedRenderer::pcGetRenderOptions().bumpMapping;
    if (m_eQuality != eQuality || m_bEnableBumpMapping != bBumpMapping)
    {
        m_eQuality = eQuality;
        m_bEnableBumpMapping = bBumpMapping;
        RedTerrain::RenderDetail = eQuality > QUALITY_LOW;
        _InitPixelLighting(RedRenderer::pcGetRenderCaps().pipeline != PIPELINE_FIXED &&
                           m_eQuality == QUALITY_HIGH);
    }
}

void TerrainRenderable::_SetQuality()
{
    QualityT eQuality = RedRenderer::pcGetRenderOptions().terrainQuality;
    bool bBumpMapping = RedRenderer::pcGetRenderOptions().bumpMapping;
    if (m_eQuality != eQuality || m_bEnableBumpMapping != bBumpMapping)
    {
        m_eQuality = eQuality;
        m_bEnableBumpMapping = bBumpMapping;
        RedTerrain::RenderDetail = eQuality > QUALITY_LOW;
        _InitPixelLighting(RedRenderer::pcGetRenderCaps().pipeline != PIPELINE_FIXED &&
                           m_eQuality == QUALITY_HIGH);
    }
}

void RedTerrain::Deactivate()
{
    _TerrainRenderable.Deinit();
    _TerrainRenderable.Init();
}

void TerrainRenderable::Deactivate()
{
}

void TerrainRenderable::Deinit()
{
    R0MergeFree();
    if (m_aPatches)
    {
        for (int i = 0; i < RedTerrain::_iNumPatches; ++i)
        {
            for (unsigned int j = 0; j < m_aPatches[i].uiNumPasses; ++j)
            {
                if (m_aPatches[i].apPrim[j])
                {
                    m_aPatches[i].apPrim[j]->Release();
                }
                if (m_aPatches[i].apShader[j])
                {
                    m_aPatches[i].apShader[j]->Release();
                }
                if (m_aPatches[i].apShader2[j])
                {
                    m_aPatches[i].apShader2[j]->Release();
                }
            }
            delete[] m_aPatches[i].apPrim;
            delete[] m_aPatches[i].apShader;
            delete[] m_aPatches[i].apShader2;
        }
        delete[] m_aPatches;
        m_aPatches = 0;
    }
    if (m_aLowResPatches)
    {
        int iNum = m_iLowResPatchesPerDimension * m_iLowResPatchesPerDimension;
        for (int i = 0; i < iNum; ++i)
        {
            if (m_aLowResPatches[i].pPrim)
            {
                m_aLowResPatches[i].pPrim->Release();
            }
        }
        delete[] m_aLowResPatches;
        m_aLowResPatches = 0;
    }
    if (m_pIBDefault)
    {
        m_pIBDefault->Release();
        m_pIBDefault = 0;
    }
    if (m_pFarShader)
    {
        m_pFarShader->Release();
        m_pFarShader = 0;
    }
    if (m_pFarShader2)
    {
        m_pFarShader2->Release();
        m_pFarShader2 = 0;
    }
    if (m_pPrePixelLightingShader)
    {
        m_pPrePixelLightingShader->Release();
        m_pPrePixelLightingShader = 0;
    }
    if (m_pPrePixelLightingShader2)
    {
        m_pPrePixelLightingShader2->Release();
        m_pPrePixelLightingShader2 = 0;
    }
}

void TerrainRenderable::Init()
{
    m_aPatches = 0;
    m_aLowResPatches = 0;
    m_pIBDefault = 0;
    m_pFarShader = 0;
    m_pPrePixelLightingShader = 0;
    m_pPrePixelLightingShader2 = 0;
    m_fDetailMaxDistance = 32.0f;
    m_fLowResMapSize = 0.0f;
    m_iLowResPatchSize = 0;
    m_iLowResPatchesPerDimension = 0;
    m_fLowResPointsPerMeter = 0.0f;
    m_bEnablePixelLighting = false;
    m_bBumpTextureAvailable = false;
    m_bEnableFarDetail = false;
    m_fFarTerrainMaxDistance = 0.0f;
    m_uiBumpLuminosityTextureHash = 0;
    m_fBumpLuminosityScale = 1.0f;
    m_fStaticBumpFactor = 0.5f;
    m_eQuality = (QualityT)-1;
}

void RedTerrain::Render(unsigned int uiFlags)
{
    S4P_RSCOPE(s4pTerr, PF_R_TERR);
    if (bTerrainEnable)
    {
        _TerrainRenderable.Render((int)uiFlags);
    }
}

void TerrainRenderable::Render(int value)
{
    unsigned int uiFlags = (unsigned int)value;
    if (!bTerrainEnable || !RedTerrain::_bEnable || !m_aPatches)
    {
        return;
    }

    Stage2Log("R0STEP terrain _SetQuality enter");
    _SetQuality();
    Stage2Log("R0STEP terrain _SetQuality done");
    const RedCamera* pCamera = RedRenderer::GetCamera();
    if (!RedRenderer::pcIsNearScene() || (uiFlags & 0x20000))
    {
        if ((!bForceFullDetail && !pcTerrainShader2::IsEnabled()) || ((uiFlags & 0x20000) && R0FarLowRes()))
        {
            _RenderLowRes(uiFlags);
            return;
        }
        RedCamera farCamera(*pCamera);
        float fZoom = pCamera->GetZoom();
        float fFarDistance = m_fFarTerrainMaxDistance;
        farCamera.SetNearFarPlane(((uiFlags & 0x200000) ? FLRenderer::GetNearPlane() : FLRenderer::GetNearSceneFadeStart()) * fZoom,
                                  fFarDistance);
    }

    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    const PblMatrix& mCamera = pCamera->GetMatrix();
    const PblVector3& vRight = mCamera.GetXAxis();
    const PblVector3& vUp = mCamera.GetYAxis();
    const PblVector3& vAt = mCamera.GetZAxis();
    PblVector3 vPos = mCamera.GetTranslation();

    float fHalfWidth = fFar * 0.5f * fWidth / fNear;
    float fHalfHeight = fFar * 0.5f * fHeight / fNear;

    PblVector3 vCorner(vPos.x - vAt.x * fFar + vRight.x * fHalfWidth + vUp.x * fHalfHeight,
                       vPos.y - vAt.y * fFar + vRight.y * fHalfWidth + vUp.y * fHalfHeight,
                       vPos.z - vAt.z * fFar + vRight.z * fHalfWidth + vUp.z * fHalfHeight);

    PblVector3 avNormal[5];
    float afDist[5];
    avNormal[0] = PblVector3(-vAt.x, -vAt.y, -vAt.z);
    avNormal[1] = PblVector3(vAt.x * fHalfWidth + vRight.x * fFar, vAt.y * fHalfWidth + vRight.y * fFar,
                             vAt.z * fHalfWidth + vRight.z * fFar);
    avNormal[2] = PblVector3(vAt.x * fHalfWidth - vRight.x * fFar, vAt.y * fHalfWidth - vRight.y * fFar,
                             vAt.z * fHalfWidth - vRight.z * fFar);
    avNormal[3] = PblVector3(vAt.x * fHalfHeight + vUp.x * fFar, vAt.y * fHalfHeight + vUp.y * fFar,
                             vAt.z * fHalfHeight + vUp.z * fFar);
    avNormal[4] = PblVector3(vAt.x * fHalfHeight - vUp.x * fFar, vAt.y * fHalfHeight - vUp.y * fFar,
                             vAt.z * fHalfHeight - vUp.z * fFar);
    afDist[0] = avNormal[0].x * vCorner.x + avNormal[0].y * vCorner.y + avNormal[0].z * vCorner.z;
    for (int i = 1; i < 5; ++i)
    {
        afDist[i] = avNormal[i].x * vPos.x + avNormal[i].y * vPos.y + avNormal[i].z * vPos.z;
    }

    const PblBox& box = pCamera->GetCameraBox();
    int iMinX = _CalcPatchX(box._vMin.x);
    int iMaxX = _CalcPatchX(box._vMax.x);
    int iMinZ = _CalcPatchZ(box._vMin.z);
    int iMaxZ = _CalcPatchZ(box._vMax.z);
    if (iMaxX < 0 || iMinX >= RedTerrain::_iPatchesPerDimension || iMaxZ < 0 ||
        iMinZ >= RedTerrain::_iPatchesPerDimension)
    {
        return;
    }
    if (iMinX < 0)
    {
        iMinX = 0;
    }
    if (iMaxX >= RedTerrain::_iPatchesPerDimension)
    {
        iMaxX = RedTerrain::_iPatchesPerDimension - 1;
    }
    if (iMinZ < 0)
    {
        iMinZ = 0;
    }
    if (iMaxZ >= RedTerrain::_iPatchesPerDimension)
    {
        iMaxZ = RedTerrain::_iPatchesPerDimension - 1;
    }

    int iStepX = 1;
    int iStepZ = 1;
    if (-pCamera->GetMatrix().GetZAxis().x < 0.0f)
    {
        int iTemp = iMinX;
        iMinX = iMaxX;
        iMaxX = iTemp;
        iStepX = -1;
    }
    iMaxX += iStepX;
    if (-pCamera->GetMatrix().GetZAxis().z < 0.0f)
    {
        int iTemp = iMinZ;
        iMinZ = iMaxZ;
        iMaxZ = iTemp;
        iStepZ = -1;
    }
    iMaxZ += iStepZ;

    if (RedShadowMap::IsShadowMapEnabled() && !(uiFlags & 0x10))
    {
        if (!pcTerrainShader2::IsEnabled())
        {
            pcTerrainShader::s_uiOptions |= 0x10000;
        }
        pcTerrainShader2::_InitShadowMap(RedShadowMap::GetShadowMapTexture(),
                                         RedShadowMap::GetShadowMapWrapMode(),
                                         RedShadowMap::_vShadowMapTransformU,
                                         RedShadowMap::_vShadowMapTransformV,
                                         RedShadowMap::_vShadowMapTransformW);
    }
    else if (!pcTerrainShader2::IsEnabled())
    {
        pcTerrainShader::s_uiOptions &= ~0x10000;
    }

    if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
    {
        uiFlags |= 0x800;
    }
    if (!m_bEnablePixelLighting)
    {
        Stage2Log("R0STEP terrain lighting enter pixel=%d", (int)m_bEnablePixelLighting);
        RedRenderer::SetLightingState(*RedLight::GetLightingState(true));
        Stage2Log("R0STEP terrain lighting done");
    }

    const bool bR0Far = (uiFlags & 0x20000) && s_merge.aiPart && s_merge.iParts && !g_r0NoTerrMerge &&
                        RedRenderer::pcGetRenderCaps().pipeline != PIPELINE_FIXED && pcTerrainShader2::IsEnabled();
    ++s_merge.uiStamp;
    float fHalfPatch = (float)RedTerrain::_iPatchPointsPerDimension * RedTerrain::_fMetersPerPoint * 0.5f;
    Stage2Log("R0STEP terrain loop z=%d..%d step=%d x=%d..%d step=%d", iMinZ, iMaxZ, iStepZ, iMinX, iMaxX, iStepX);

    for (int iZ = iMinZ; iZ != iMaxZ; iZ += iStepZ)
    {
        float fZ = (float)((RedTerrain::_iPatchPointsPerDimension >> 1) +
                           (iZ << RedTerrain::_iPatchPointsPerDimensionLog2)) * RedTerrain::_fMetersPerPoint -
                   RedTerrain::_fTerrainCenterZ;
        float afRowDist[5];
        for (int i = 0; i < 5; ++i)
        {
            afRowDist[i] = afDist[i] - (avNormal[i].z * fZ - (float)fabs(avNormal[i].z * fHalfPatch) -
                                        (float)fabs(avNormal[i].x * fHalfPatch));
        }

        int iLastPlane = 0;
        for (int iX = iMinX; iX != iMaxX; iX += iStepX)
        {
            Patch& patch = m_aPatches[iZ * RedTerrain::_iPatchesPerDimension + iX];
            static int s_bc = 0;
            if (s_bc < 60) Stage2Log("R0STEP patch z=%d x=%d prim=%d", iZ, iX, patch.apPrim[0] ? 1 : 0);
            float fX = (float)((RedTerrain::_iPatchPointsPerDimension >> 1) +
                               (iX << RedTerrain::_iPatchPointsPerDimensionLog2)) * RedTerrain::_fMetersPerPoint -
                       RedTerrain::_fTerrainCenterX;
            if (!patch.apPrim[0])
            {
                continue;
            }

            float fCenterY = (float)(patch.iHeightMin + patch.iHeightMax) * 0.5f * RedTerrain::_fHeightScale;
            float fExtentY = (float)(patch.iHeightMax - patch.iHeightMin) * 0.5f * RedTerrain::_fHeightScale;

            const PblVector3& vLast = avNormal[iLastPlane];
            if (vLast.x * fX + vLast.y * fCenterY - (float)fabs(vLast.y) * fExtentY > afRowDist[iLastPlane])
            {
                continue;
            }
            int iPlane;
            for (iPlane = 0; iPlane < 5; ++iPlane)
            {
                const PblVector3& vNormal = avNormal[iPlane];
                if (iPlane != iLastPlane &&
                    vNormal.x * fX + fCenterY * vNormal.y - (float)fabs(vNormal.y) * fExtentY > afRowDist[iPlane])
                {
                    break;
                }
            }
            if (iPlane < 5)
            {
                iLastPlane = iPlane;
                continue;
            }

            if (bR0Far && s_merge.aiPart[iZ * RedTerrain::_iPatchesPerDimension + iX] >= 0)
            {
                R0FarPart& part = s_merge.aParts[s_merge.aiPart[iZ * RedTerrain::_iPatchesPerDimension + iX]];
                if (part.uiStamp == s_merge.uiStamp) continue;
                part.uiStamp = s_merge.uiStamp;
                if (m_bEnablePixelLighting)
                    RedRenderer::SetLightingState(*RedLight::GetLightingState(part.tight, 4, true, true, false));
                RedRenderer::pcRenderPrimitive(part.pPrim, part.pShader, gMatrixIdentity, RedColor::WHITE,
                                               uiFlags | 0x1000000, 0, 0, 0);
                continue;
            }

            if (m_bEnablePixelLighting)
            {
                if (s_bc < 60) Stage2Log("R0STEP patch lighting z=%d x=%d", iZ, iX);
                RedRenderer::SetLightingState(
                    *RedLight::GetLightingState(R0PatchBox(iZ * RedTerrain::_iPatchesPerDimension + iX, patch), 4, true, true, false));
                if (s_bc < 60) Stage2Log("R0STEP patch lighting done");
            }
            patch.apShader[0]->m_uiOptions |= 1;

            if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED)
            {
                PblMatrix mWorld = gMatrixIdentity;
                const PblBox& bbox = patch.apPrim[0]->m_bbox;
                mWorld.SetTranslation(PblVector3(bbox._vMin.x, 0.0f, bbox._vMin.z));
                for (unsigned int uiPass = 0; uiPass < patch.uiNumPasses; ++uiPass)
                {
                    RedRenderer::pcRenderPrimitive(patch.apPrim[uiPass],
                                                   patch.apShader[uiPass],
                                                   mWorld,
                                                   RedColor::WHITE, uiFlags, 0,
                                                   0, 0);
                }
            }
            else if (!pcTerrainShader2::IsEnabled())
            {
                if (m_bEnablePixelLighting)
                {
                    RedRenderer::pcRenderPrimitive(patch.apPrim[0],
                                                   m_pPrePixelLightingShader,
                                                   gMatrixIdentity,
                                                   RedColor::WHITE,
                                                   uiFlags | 0x1000000, 0, 0, 0);
                }
                RedRenderer::pcRenderPrimitive(patch.apPrim[0],
                                               patch.apShader[0],
                                               gMatrixIdentity,
                                               RedColor::WHITE,
                                               uiFlags | 0x1000000, 0, 0, 0);
            }
            else
            {
                if (s_bc < 60) Stage2Log("R0STEP patch queue z=%d x=%d shader2", iZ, iX);
                RedRenderer::pcRenderPrimitive(patch.apPrim[0],
                                               patch.apShader2[0],
                                               gMatrixIdentity,
                                               RedColor::WHITE,
                                               uiFlags | 0x1000000, 0, 0, 0);
                if (s_bc < 60) { Stage2Log("R0STEP patch queued"); ++s_bc; }
            }
        }
    }
}

void RedTerrain::SetFarTerrainMaxDistance(float fDist)
{
    _TerrainRenderable.SetFarTerrainMaxDistance(fDist);
}

void RedTerrain::SetFarTerrainTexture(unsigned int uiHash, float fA, unsigned int uiB, float fC)
{
    _TerrainRenderable.SetFarTerrainTexture(uiHash, fA, uiB, fC);
}

void TerrainRenderable::SetFarTerrainTexture(unsigned int uiHash, float fA, unsigned int uiB, float fC)
{
    float fScale = fA / ((float)RedTerrain::_iPointsPerDimension * RedTerrain::_fMetersPerPoint);
    float fMinX = RedTerrain::_fMetersPerPoint * 0.5f * fScale - 0.5f;
    float fMinY = -0.5f - RedTerrain::_fMetersPerPoint * 0.5f * fScale;
    if (!pcTerrainShader2::IsEnabled())
    {
        pcTerrainShader::_InitFarRendering(uiHash, fScale, fScale, fMinX, fMinY);
    }
    float fDetailScale = RedTerrain::_fPointsPerMeter * fC;
    if (!pcTerrainShader2::IsEnabled())
    {
        pcTerrainShader::_InitFarDetail(uiB, fDetailScale, fDetailScale, 0.0f, 0.0f);
    }
    bool bEnableDetail = uiB != 0;
    m_bEnableFarDetail = bEnableDetail;
    pcTerrainShader* pFarShader = m_pFarShader;
    if (pFarShader)
    {
        pFarShader->m_uiOptions |= 8;
        unsigned char uiOptions = pFarShader->m_uiOptions;
        if (bEnableDetail)
        {
            uiOptions |= 1;
        }
        else
        {
            uiOptions &= ~1;
        }
        pFarShader->m_uiOptions = uiOptions;
    }
}

int TerrainRenderable::_CalcPatchX(float fX)
{
    return (int)((RedTerrain::_fTerrainCenterX + fX) * RedTerrain::_fPointsPerMeter) >>
           RedTerrain::_iPatchPointsPerDimensionLog2;
}

int TerrainRenderable::_CalcPatchZ(float fZ)
{
    return (int)((RedTerrain::_fTerrainCenterZ + fZ) * RedTerrain::_fPointsPerMeter) >>
           RedTerrain::_iPatchPointsPerDimensionLog2;
}

void TerrainRenderable::_InitPixelLighting(bool bEnable)
{
    m_bEnablePixelLighting = bEnable;
    if (m_bBumpTextureAvailable && m_bEnableBumpMapping)
    {
        float fScale = m_fBumpLuminosityScale * RedTerrain::_fPointsPerMeter;
        PblVector4 vScale1 = { 0.0f, 0.0f, fScale, 0.0f };
        PblVector4 vScale0 = { fScale, 0.0f, 0.0f, 0.0f };
        pcTerrainShader2::_InitBumpLuminosityPixelLighting(0x785887DA  , m_uiBumpLuminosityTextureHash,
                                                           vScale0, vScale1, m_fStaticBumpFactor);
    }
    else
    {
        pcTerrainShader2::_InitPixelLighting(0x785887DA  , 0x63DD533C  );
    }

    if (!pcTerrainShader2::IsEnabled())
    {
        if (bEnable)
        {
            pcTerrainShader::s_uiOptions |= 0x20000;
        }
        else
        {
            pcTerrainShader::s_uiOptions &= ~0x20000;
        }
    }

    if (!m_pPrePixelLightingShader)
    {
        unsigned int uiFlags = RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED ? 0x5122 : 0x122;
        m_pPrePixelLightingShader2 = (pcTerrainShader2*)pcRedShader::Create(
            PblHash("Terrain2"), uiFlags, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
        m_pPrePixelLightingShader = (pcTerrainShader*)pcRedShader::Create(
            0x74DBC80E  , uiFlags, 0, 0, 0, RedColor::WHITE, RedColor::BLACK, 32.0f);
    }
    m_pPrePixelLightingShader->m_uiOptions |= 4;
    m_pPrePixelLightingShader->m_uiOptions |= 1;
}

void RedTerrain::_ReadPatchInfo(PblFileChunk& chunk)
{
    _TerrainRenderable.Read(chunk);
}

void TerrainRenderable::_Reset()
{
    Deinit();
    m_fDetailMaxDistance = 32.0f;
    m_fLowResMapSize = 0.0f;
    m_iLowResPatchSize = 0;
    m_iLowResPatchesPerDimension = 0;
    m_fLowResPointsPerMeter = 0.0f;
    m_bEnablePixelLighting = false;
    m_bEnableFarDetail = false;
    m_eQuality = (QualityT)-1;
}

namespace
{

inline pcRedIndexBuffer* ReadIndexBuffer(PblFileChunk& chunk, unsigned int uiNumIndices, unsigned int& ruiStartIndex)
{
    pcRedIndexBuffer* pIB = pcRedIndexBuffer::Create(uiNumIndices, true, true);
    chunk._pFile->ReadData(pIB->Lock(uiNumIndices, ruiStartIndex), uiNumIndices * sizeof(unsigned short));
    pIB->Unlock();
    return pIB;
}
}

void TerrainRenderable::Read(PblFileChunk& chunk)
{
    _Reset();
    pcTerrainShader2::_InitMaps((float)RedTerrain::_iPointsPerDimension * RedTerrain::_fMetersPerPoint);

    m_aPatches = new Patch[RedTerrain::_iNumPatches];
    R0MergeBegin();
    unsigned int uiR0Format = 0;
    RedTerrain::mTerrainBytesUsed += RedTerrain::_iNumPatches * sizeof(Patch);

    for (int i = 0; i < RedTerrain::_iNumLayers; ++i)
    {
        float s = 1.0f / RedTerrain::_fLayerMetersPerTexture[i];
        switch (RedTerrain::_uiLayerTextureOrientation[i])
        {
        case 1:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(s, 0.0f, 0.0f, 0.0f),
                                         PblVector4(0.0f, s, 0.0f, 0.0f));
            break;
        case 2:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, s, 0.0f, 0.0f),
                                         PblVector4(0.0f, 0.0f, s, 0.0f));
            break;
        case 3:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, 0.0f, s, 0.0f),
                                         PblVector4(s, 0.0f, 0.0f, 0.0f));
            break;
        case 4:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, s, 0.0f, 0.0f),
                                         PblVector4(s, 0.0f, 0.0f, 0.0f));
            break;
        case 5:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, 0.0f, s, 0.0f),
                                         PblVector4(0.0f, s, 0.0f, 0.0f));
            break;
        case 6:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(-s, 0.0f, 0.0f, 0.0f),
                                         PblVector4(0.0f, 0.0f, s, 0.0f));
            break;
        case 7:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(-s, 0.0f, 0.0f, 0.0f),
                                         PblVector4(0.0f, s, 0.0f, 0.0f));
            break;
        case 8:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, -s, 0.0f, 0.0f),
                                         PblVector4(0.0f, 0.0f, s, 0.0f));
            break;
        case 9:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, 0.0f, -s, 0.0f),
                                         PblVector4(s, 0.0f, 0.0f, 0.0f));
            break;
        case 10:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, -s, 0.0f, 0.0f),
                                         PblVector4(s, 0.0f, 0.0f, 0.0f));
            break;
        case 11:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(0.0f, 0.0f, -s, 0.0f),
                                         PblVector4(0.0f, s, 0.0f, 0.0f));
            break;
        default:
            pcTerrainShader2::_InitLayer(i, RedTerrain::_uiLayerTextureHash[i], PblVector4(s, 0.0f, 0.0f, 0.0f),
                                         PblVector4(0.0f, 0.0f, s, 0.0f));
            break;
        }
    }

    m_fDetailMaxDistance = (float)RedTerrain::_iPatchPointsPerDimension * RedTerrain::_fMetersPerPoint;
    if (m_fDetailMaxDistance > 48.0f)
    {
        m_fDetailMaxDistance = 48.0f;
    }
    else if (m_fDetailMaxDistance < 16.0f)
    {
        m_fDetailMaxDistance = 16.0f;
    }
    pcTerrainShader2::_InitDetail(RedTerrain::_uiDetailTextureHash,
                                  PblVector4(RedTerrain::_fPointsPerMeter, 0.0f, 0.0f, 0.0f),
                                  PblVector4(0.0f, 0.0f, RedTerrain::_fPointsPerMeter, 0.0f), m_fDetailMaxDistance);

    int iPatch = 0;
    unsigned int uiDefaultStartIndex = 0;
    unsigned int uiDefaultNumIndices = 0;
    PblBox lowResBox;

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();

        switch (child._iId)
        {
        case CHUNK_ID('P', 'T', 'C', 'H'):
        {
            unsigned int auiLayer[4] = { 0, 0, 0, 0 };
            unsigned int auiFormat[3] = { 0, 0, 0 };
            unsigned int auiNumVertices[3] = { 0, 0, 0 };
            unsigned int auiStartVertex[3] = { 0, 0, 0 };
            pcRedVertexBuffer* apVB[3] = { 0, 0, 0 };
            unsigned int auiNumIndices[3] = { 0, 0, 0 };
            pcRedIndexBuffer* apIB[3] = { 0, 0, 0 };
            unsigned int auiStartIndex[3] = { 0, 0, 0 };
            unsigned int uiNumLayers = 0;
            unsigned int uiNumPasses = 0;
            int iNumVB = 0;
            int iNumUncompressedVB = 0;
            int iHeightShift = 0;
            bool bR0Merged = false;
            Patch& patch = m_aPatches[iPatch];

            while (!child.IsDone())
            {
                PblFileChunk leaf = child.ReadNextChild();
                switch (leaf._iId)
                {
                case CHUNK_ID('I', 'N', 'F', 'O'):
                {
                    uiNumLayers = leaf._pFile->Read8();
                    for (unsigned char j = 0; j < uiNumLayers; ++j)
                    {
                        unsigned char uiLayer = leaf._pFile->Read8();
                        if (uiLayer < 16)
                        {
                            auiLayer[j] = uiLayer;
                        }
                    }
                    if (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED && uiNumLayers > 2)
                    {
                        uiNumPasses = uiNumLayers - 1;
                    }
                    else
                    {
                        uiNumPasses = 1;
                    }
                    patch.uiNumPasses = uiNumPasses;
                    patch.apPrim = new pcRedPrimitive*[uiNumPasses];
                    RedTerrain::mTerrainBytesUsed += uiNumPasses * sizeof(pcRedPrimitive);
                    patch.apShader = new pcTerrainShader*[uiNumPasses];
                    patch.apShader2 = new pcTerrainShader2*[uiNumPasses];
                    RedTerrain::mTerrainBytesUsed += uiNumPasses * sizeof(pcTerrainShader);
                    patch.iHeightMin = leaf._pFile->Read16();
                    patch.iHeightMax = leaf._pFile->Read16();
                    iHeightShift = leaf._pFile->Read16();
                    break;
                }
                case CHUNK_ID('V', 'B', 'U', 'F'):
                {
                    unsigned int uiNumVertices = leaf._pFile->Read32();
                    unsigned int uiVertexSize = leaf._pFile->Read32();
                    unsigned int uiFormat = leaf._pFile->Read32();
                    bool bUncompressed = (uiFormat & 0xF000) == 0;
                    if (bUncompressed)
                    {
                        ++iNumUncompressedVB;
                    }
                    if ((RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED) == bUncompressed)
                    {
                        auiNumVertices[iNumVB] = uiNumVertices;
                        auiFormat[iNumVB] = uiFormat;
                        if (uiNumVertices && s_merge.iGroup && iNumVB == 0 && uiNumPasses == 1 && uiNumVertices == 81 &&
                            uiVertexSize == 16 && uiFormat == 0x5122)
                        {
                            unsigned int auiData[81 * 4];
                            leaf._pFile->ReadData(auiData, sizeof(auiData));
                            apVB[0] = R0MergeVertices(iPatch, patch, iHeightShift, (unsigned char*)auiData, auiStartVertex[0]);
                            bR0Merged = apVB[0] != 0;
                            if (bR0Merged) uiR0Format = uiFormat;
                            else
                            {
                                pcRedVertexBuffer* pVB = pcRedVertexBuffer::Create(uiNumVertices, uiVertexSize, true, true);
                                apVB[0] = pVB;
                                memcpy(pVB->Lock(uiNumVertices, auiStartVertex[0]), auiData, sizeof(auiData));
                                pVB->Unlock();
                            }
                        }
                        else if (uiNumVertices)
                        {
                            pcRedVertexBuffer* pVB = pcRedVertexBuffer::Create(uiNumVertices, uiVertexSize, true, true);
                            apVB[iNumVB] = pVB;
                            leaf._pFile->ReadData(pVB->Lock(uiNumVertices, auiStartVertex[iNumVB]),
                                                  uiNumVertices * uiVertexSize);
                            pVB->Unlock();
                        }
                        ++iNumVB;
                    }
                    break;
                }
                case CHUNK_ID('I', 'B', 'U', 'F'):
                {
                    if (iNumVB == iNumUncompressedVB)
                    {
                        unsigned int uiNumIndices = leaf._pFile->Read32();
                        auiNumIndices[iNumVB - 1] = uiNumIndices;
                        if (uiNumIndices)
                        {
                            apIB[iNumVB - 1] = ReadIndexBuffer(leaf, uiNumIndices, auiStartIndex[iNumVB - 1]);
                        }
                    }
                    break;
                }
                }
            }

            float fSize = (float)RedTerrain::_iPatchPointsPerDimension * RedTerrain::_fMetersPerPoint;
            float fX = (float)((iPatch & RedTerrain::_iPatchesPerDimensionMask) * RedTerrain::_iPatchPointsPerDimension) *
                           RedTerrain::_fMetersPerPoint -
                       RedTerrain::_fTerrainCenterX;
            float fZ = (float)((iPatch >> RedTerrain::_iPatchesPerDimensionLog2) * RedTerrain::_iPatchPointsPerDimension) *
                           RedTerrain::_fMetersPerPoint -
                       RedTerrain::_fTerrainCenterZ;
            float fHeightMin = (float)patch.iHeightMin;
            PblBox box(fX, fHeightMin * RedTerrain::_fHeightScale, fZ, fX + fSize,
                       (65535.0f / (float)(1 << iHeightShift) + fHeightMin) * RedTerrain::_fHeightScale, fZ + fSize);

            if (s_merge.iGroup)
            {
                s_merge.aShift[iPatch] = (unsigned char)iHeightShift;
                s_merge.aLayers[iPatch] = uiNumLayers | (auiLayer[0] << 8) | (auiLayer[1] << 14) | (auiLayer[2] << 20) | (auiLayer[3] << 26);
                if (bR0Merged) box = R0MergeGroupBox(iPatch);
                if (apIB[0]) s_merge.aBase[iPatch] = -1;
            }
            for (unsigned int uiPass = 0; uiPass < uiNumPasses; ++uiPass)
            {
                RedRenderer::pcGetRenderCaps();
                if (!apVB[uiPass])
                {
                    patch.apPrim[uiPass] = 0;
                    patch.apShader[uiPass] = 0;
                    patch.apShader2[uiPass] = 0;
                    continue;
                }

                if (apIB[uiPass])
                {
                    patch.apPrim[uiPass] = pcRedPrimitive::Create(
                        D3DPT_TRIANGLESTRIP, auiNumIndices[uiPass] - 2, auiFormat[uiPass], auiNumVertices[uiPass],
                        auiStartVertex[uiPass], apVB[uiPass], auiStartIndex[uiPass], apIB[uiPass]);
                    apVB[uiPass]->Release();
                    apIB[uiPass]->Release();
                }
                else
                {
                    patch.apPrim[uiPass] = pcRedPrimitive::Create(
                        D3DPT_TRIANGLESTRIP, uiDefaultNumIndices - 2, auiFormat[uiPass], auiNumVertices[uiPass],
                        auiStartVertex[uiPass], apVB[uiPass], uiDefaultStartIndex, m_pIBDefault);
                    apVB[uiPass]->Release();
                }
                patch.apPrim[uiPass]->SetBoundingBox(box);

                if (uiPass)
                {
                    patch.apShader2[uiPass] = (pcTerrainShader2*)pcRedShader::Create(
                        PblHash("Terrain2"), auiFormat[uiPass], &auiLayer[uiPass + 1], 1, 0, RedColor::WHITE,
                        RedColor::BLACK, 32.0f);
                    patch.apShader[uiPass] = (pcTerrainShader*)pcRedShader::Create(
                        0x74DBC80E  , auiFormat[uiPass], &auiLayer[uiPass + 1], 1, 0, RedColor::WHITE,
                        RedColor::BLACK, 32.0f);
                    pcTerrainShader* pShader = patch.apShader[uiPass];
                    pShader->m_uiOptions = (unsigned char)((pShader->m_uiOptions & 0xCF) | (uiPass == 1 ? 0x10 : 0x20));
                }
                else
                {
                    unsigned int uiNumParams =
                        (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED && uiNumLayers >= 2) ? 2 : uiNumLayers;
                    patch.apShader2[0] = (pcTerrainShader2*)pcRedShader::Create(
                        PblHash("Terrain2"), auiFormat[0], auiLayer, uiNumParams, 0, RedColor::WHITE,
                        RedColor::BLACK, 32.0f);
                }
                unsigned int uiNumParams =
                    (RedRenderer::pcGetRenderCaps().pipeline == PIPELINE_FIXED && uiNumLayers >= 2) ? 2 : uiNumLayers;
                patch.apShader[0] = (pcTerrainShader*)pcRedShader::Create(
                    0x74DBC80E  , auiFormat[0], auiLayer, uiNumParams, 0, RedColor::WHITE, RedColor::BLACK,
                    32.0f);
            }
            ++iPatch;
            break;
        }
        case CHUNK_ID('C', 'O', 'M', 'N'):
        {
            while (!child.IsDone())
            {
                PblFileChunk leaf = child.ReadNextChild();
                if (leaf._iId == CHUNK_ID('I', 'B', 'U', 'F'))
                {
                    uiDefaultNumIndices = leaf._pFile->Read32();
                    if (s_merge.iGroup && !s_merge.aIdx && uiDefaultNumIndices > 2 && uiDefaultNumIndices < 1024)
                    {
                        s_merge.uiNumIdx = uiDefaultNumIndices;
                        s_merge.aIdx = new unsigned short[uiDefaultNumIndices];
                        leaf._pFile->ReadData(s_merge.aIdx, uiDefaultNumIndices * sizeof(unsigned short));
                        m_pIBDefault = pcRedIndexBuffer::Create(uiDefaultNumIndices, true, true);
                        memcpy(m_pIBDefault->Lock(uiDefaultNumIndices, uiDefaultStartIndex), s_merge.aIdx,
                               uiDefaultNumIndices * sizeof(unsigned short));
                        m_pIBDefault->Unlock();
                    }
                    else
                    m_pIBDefault = ReadIndexBuffer(leaf, uiDefaultNumIndices, uiDefaultStartIndex);
                }
            }
            break;
        }
        case CHUNK_ID('L', 'O', 'W', 'R'):
        {
            while (!child.IsDone())
            {
                PblFileChunk sub = child.ReadNextChild();
                if (sub._iId == CHUNK_ID('I', 'N', 'F', 'O'))
                {
                    m_iLowResPatchesPerDimension = sub._pFile->Read32();
                    m_iLowResPatchSize = sub._pFile->Read32();
                    m_fLowResMapSize = sub._pFile->ReadFloat();
                    m_fLowResPointsPerMeter =
                        (float)(m_iLowResPatchSize * m_iLowResPatchesPerDimension) / m_fLowResMapSize;
                    float fMinY = sub._pFile->ReadFloat();
                    float fMaxY = sub._pFile->ReadFloat();
                    lowResBox = PblBox(-RedTerrain::_fTerrainCenterX, fMinY, -RedTerrain::_fTerrainCenterZ,
                                       m_fLowResMapSize - RedTerrain::_fTerrainCenterX, fMaxY,
                                       m_fLowResMapSize - RedTerrain::_fTerrainCenterZ);
                    m_aLowResPatches = new LowResPatch[m_iLowResPatchesPerDimension * m_iLowResPatchesPerDimension];
                    RedTerrain::mTerrainBytesUsed +=
                        m_iLowResPatchesPerDimension * m_iLowResPatchesPerDimension * sizeof(LowResPatch);
                }
                else if (sub._iId == CHUNK_ID('P', 'C', 'H', 'S'))
                {
                    pcRedIndexBuffer* pSharedIB = 0;
                    unsigned int uiSharedStartIndex = 0;
                    unsigned int uiSharedNumIndices = 0;
                    LowResPatch* pLowRes = m_aLowResPatches;
                    while (!sub.IsDone())
                    {
                        PblFileChunk lp = sub.ReadNextChild();
                        if (lp._iId == CHUNK_ID('L', 'P', 'T', 'C'))
                        {
                            unsigned int uiFormat = 0;
                            pcRedIndexBuffer* pIB = 0;
                            unsigned int uiStartVertex = 0;
                            unsigned int uiNumVertices = 0;
                            unsigned int uiStartIndex = 0;
                            pcRedVertexBuffer* pVB = 0;
                            unsigned int uiNumIndices = 0;
                            while (!lp.IsDone())
                            {
                                PblFileChunk leaf = lp.ReadNextChild();
                                switch (leaf._iId)
                                {
                                case CHUNK_ID('I', 'B', 'U', 'F'):
                                {
                                    uiNumIndices = leaf._pFile->Read32();
                                    if (uiNumIndices)
                                    {
                                        pIB = ReadIndexBuffer(leaf, uiNumIndices, uiStartIndex);
                                    }
                                    break;
                                }
                                case CHUNK_ID('V', 'B', 'U', 'F'):
                                {
                                    unsigned int uiCount = leaf._pFile->Read32();
                                    unsigned int uiVertexSize = leaf._pFile->Read32();
                                    unsigned int uiVBFormat = leaf._pFile->Read32();
                                    if (pVB)
                                    {
                                        continue;
                                    }
                                    if (RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_UNCOMPRESSED &&
                                        (uiVBFormat & 0xF000))
                                    {
                                        continue;
                                    }
                                    uiNumVertices = uiCount;
                                    uiFormat = uiVBFormat;
                                    if (uiCount)
                                    {
                                        pVB = pcRedVertexBuffer::Create(uiCount, uiVertexSize, true, true);
                                        leaf._pFile->ReadData(pVB->Lock(uiCount, uiStartVertex), uiCount * uiVertexSize);
                                        pVB->Unlock();
                                    }
                                    break;
                                }
                                case CHUNK_ID('I', 'N', 'F', 'O'):
                                {
                                    PblBox& bbox = pLowRes->bbox;
                                    bbox._vMin.x = leaf._pFile->ReadFloat();
                                    bbox._vMax.x = leaf._pFile->ReadFloat();
                                    bbox._vMin.y = leaf._pFile->ReadFloat();
                                    bbox._vMax.y = leaf._pFile->ReadFloat();
                                    bbox._vMin.z = leaf._pFile->ReadFloat();
                                    bbox._vMax.z = leaf._pFile->ReadFloat();
                                    break;
                                }
                                }
                            }

                            if (pIB)
                            {
                                pLowRes->pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, uiNumIndices - 2, uiFormat,
                                                                        uiNumVertices, uiStartVertex, pVB, uiStartIndex,
                                                                        pIB);
                                pIB->Release();
                            }
                            else
                            {
                                pLowRes->pPrim = pcRedPrimitive::Create(D3DPT_TRIANGLESTRIP, uiSharedNumIndices - 2,
                                                                        uiFormat, uiNumVertices, uiStartVertex, pVB,
                                                                        uiSharedStartIndex, pSharedIB);
                            }
                            pVB->Release();
                            if (pLowRes->pPrim)
                            {
                                pLowRes->pPrim->SetBoundingBox(lowResBox);
                            }
                            ++pLowRes;
                        }
                        else if (lp._iId == CHUNK_ID('C', 'O', 'M', 'N'))
                        {
                            while (!lp.IsDone())
                            {
                                PblFileChunk leaf = lp.ReadNextChild();
                                if (leaf._iId == CHUNK_ID('I', 'B', 'U', 'F'))
                                {
                                    uiSharedNumIndices = leaf._pFile->Read32();
                                    pSharedIB = ReadIndexBuffer(leaf, uiSharedNumIndices, uiSharedStartIndex);
                                }
                            }
                        }
                    }
                }
            }
            break;
        }
        }
    }

    R0MergeEnd(m_aPatches, uiR0Format);
    unsigned int uiFarFlags2 = RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED ? 0x5122 : 0x122;
    m_pFarShader2 = (pcTerrainShader2*)pcRedShader::Create(PblHash("Terrain2"), uiFarFlags2, 0, 0, 0,
                                                           RedColor::WHITE, RedColor::BLACK, 32.0f);
    unsigned int uiFarFlags = RedRenderer::pcGetGeometryMode() == GEOMETRYMODE_COMPRESSED ? 0x1002 : 0x2;
    m_pFarShader = (pcTerrainShader*)pcRedShader::Create(0x74DBC80E  , uiFarFlags, 0, 0, 0, RedColor::WHITE,
                                                         RedColor::BLACK, 32.0f);
    if (m_pFarShader)
    {
        m_pFarShader->m_uiOptions |= 8;
        if (m_bEnableFarDetail)
        {
            m_pFarShader->m_uiOptions |= 1;
        }
        else
        {
            m_pFarShader->m_uiOptions &= ~1;
        }
    }
}
