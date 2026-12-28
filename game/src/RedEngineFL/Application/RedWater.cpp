#include "RedWater.h"

#include <math.h>
#include <string.h>
#include <d3dx9math.h>

#include "Renderable.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblRandom.h"

void RedWater::UpdateEventCache()
{
    int i = 0;
    while (i < m_numWaterEvents)
    {
        WaterEvent& event = m_eventCache[i];
        if (!event.in_range || m_waterTimeStamp.GetElapsed() > event.expireTime)
        {
            event = m_eventCache[m_numWaterEvents - 1];
            --m_numWaterEvents;
        }
        else
        {
            event.in_range = false;
            ++i;
        }
    }
}

class WaterRenderable : public Renderable
{
public:
    WaterRenderable() : Renderable(5) {}
    virtual ~WaterRenderable() {}

    virtual void Render(int value);
    virtual bool IsReflected();
    virtual bool HasReflection();
};

class UnderWaterRenderable : public Renderable
{
public:
    UnderWaterRenderable() : Renderable(9) {}
    virtual ~UnderWaterRenderable() {}

    virtual void Render(int value);
    virtual bool IsReflected();
};

static const float WATER_GRAVITY = 9.81f;
static const float INV_SQRT_2 = 0.70710677f;

static const float WATER_HEIGHT_FREQUENCY = 0.3f;
static const float WATER_HEIGHT_AMPLITUDE = 0.06f;

bool RedWater::mRenderLowResFlag = true;

PblList<RedWater::WaterCustomPatch> RedWater::m_CustomPatches;

PblComplex* RedWater::m_initialOceanPatchFreq;

PblComplex* RedWater::m_oceanPatchFreq;

unsigned char* RedWater::m_foamIntensity;

float* RedWater::m_oceanDispersion;

float RedWater::m_windDirectionX;

float RedWater::m_windDirectionZ;

float RedWater::m_windSpeed;

float RedWater::m_phillipsConstant;

int RedWater::m_numWaterEvents;

float RedWater::m_fWaterHeightOffset;

RedWater::WaterPatch* RedWater::m_patchCache;

int RedWater::m_patchCacheSize;

unsigned char* RedWater::m_waterMap;

unsigned int RedWater::m_waterMapSize;

float RedWater::m_metersPerPatch;

float RedWater::m_patchesPerMeter;

unsigned int RedWater::m_patchesPerCell;

float RedWater::m_cellsPerPatch;

int RedWater::m_reductionFactor;

float RedWater::m_worldCenterX;

float RedWater::m_worldCenterZ;

RedWater::WaterModeT RedWater::m_waterMode;

float RedWater::m_waterHeight;

float RedWater::m_velocityU;

float RedWater::m_velocityV;

float RedWater::m_tilesU;

float RedWater::m_tilesV;

int RedWater::m_pointsPerPatchX;

int RedWater::m_pointsPerPatchZ;

int RedWater::m_divisionsPerPatchX;

int RedWater::m_divisionsPerPatchZ;

float RedWater::m_minPatchHeight;

float RedWater::m_maxPatchHeight;

int RedWater::m_highResLowResRatio;

unsigned int RedWater::m_uiTextureHash;

unsigned int RedWater::m_uiFoamTextureHash;

float RedWater::m_foamTilesU;

float RedWater::m_foamTilesV;

bool RedWater::m_oscillationEnable;

bool RedWater::m_specularEnable;

bool RedWater::m_bSetSpecularDirection;

unsigned int s_numReads;

PblVector3 RedWater::m_worldMin;

PblVector3 RedWater::m_worldMax;

UnderWaterRenderable RedWater::_UnderWaterRenderable;

PblVector3 RedWater::m_vSpecularDirection;

PblTimeBase::Stamp RedWater::m_waterTimeStamp;

RedWater::WaterEvent RedWater::m_eventCache[100];

WaterRenderable RedWater::_WaterRenderable;

RedWater::WaterEvent::WaterEvent()
{
}

void RedWater::AddWaterRing(const PblVector3& vPos, float fLifetime, float fRadius)
{
    if (m_waterMode != WATER_MODE_NORMAL)
    {
        return;
    }
    if (m_numWaterEvents >= 100)
    {
        return;
    }

    float fX = (vPos.x + m_worldCenterX) * m_patchesPerMeter;
    float fMax = (float)(m_waterMapSize - 1);
    if (fX < 0.0f)
    {
        fX = 0.0f;
    }
    else if (fX > fMax)
    {
        fX = fMax;
    }
    int iX = (int)fX;
    float fZ = Clamp((m_worldCenterZ + vPos.z) * m_patchesPerMeter, 0.0f, fMax);
    if (!WaterExists(iX, (int)fZ))
    {
        return;
    }

    WaterEvent& event = m_eventCache[m_numWaterEvents];
    event.type = WATEREVENT_RING;
    event.startTime = m_waterTimeStamp.GetElapsed();
    event.expireTime = m_waterTimeStamp.GetElapsed() + fLifetime;
    event.radius = fRadius;
    event.worldVelocity = PblVector3(0.0f, 0.0f, 0.0f);
    event.worldPos = PblVector3(vPos.x, m_waterHeight, vPos.z);
    event.in_range = 1;
    ++m_numWaterEvents;
}

void RedWater::AddWaterWake(const PblVector3& vPos, const PblVector3& vVelocity, float fLifetime,
                            float fRadius)
{
    if (m_waterMode != WATER_MODE_NORMAL)
    {
        return;
    }
    if (m_numWaterEvents >= 100)
    {
        return;
    }

    float fX = (vPos.x + m_worldCenterX) * m_patchesPerMeter;
    float fMax = (float)(m_waterMapSize - 1);
    if (fX < 0.0f)
    {
        fX = 0.0f;
    }
    else if (fX > fMax)
    {
        fX = fMax;
    }
    int iX = (int)fX;
    float fZ = Clamp((m_worldCenterZ + vPos.z) * m_patchesPerMeter, 0.0f, fMax);
    if (!WaterExists(iX, (int)fZ))
    {
        return;
    }
    if (0.0f >= vVelocity.x * vVelocity.x + vVelocity.y * vVelocity.y + vVelocity.z * vVelocity.z)
    {
        return;
    }

    WaterEvent& event = m_eventCache[m_numWaterEvents];
    event.type = WATEREVENT_WAKE;
    event.startTime = m_waterTimeStamp.GetElapsed();
    event.expireTime = m_waterTimeStamp.GetElapsed() + fLifetime;
    event.radius = fRadius;
    event.worldVelocity = vVelocity;
    event.worldPos = PblVector3(vVelocity.x * 0.03f + vPos.x, m_waterHeight, vVelocity.z * 0.03f + vPos.z);
    event.in_range = 1;
    ++m_numWaterEvents;
}

void RedWater::BuildPatchCache(const RedCamera* pCamera, bool bFarScene, VISIBILITYTEST_MODE mode)
{
    int iMinX, iMinZ, iMaxX, iMaxZ;
    GetVisibleExtents(pCamera, iMinX, iMinZ, iMaxX, iMaxZ);
    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);

    unsigned int uiFar = 0;
    PblList<WaterCustomPatch>::Itor itCustom(m_CustomPatches);
    VisibilityCacheEntryT* pCache = m_aVisibilityCache;
    unsigned int uiNear = m_uiVisibilityCacheSize_FarScene;
    m_patchCacheSize = 0;
    PblVector3 vExtents(m_metersPerPatch * 0.5f, (m_maxPatchHeight - m_minPatchHeight) * 0.5f,
                        m_metersPerPatch * 0.5f);

    for (int z = iMinZ; z < iMaxZ; ++z)
    {
        for (int x = iMinX; x < iMaxX; ++x)
        {
            if (!WaterExists(x, z))
            {
                continue;
            }

            PblVector3 vMin((float)x * m_metersPerPatch - m_worldCenterX,
                            m_waterHeight + m_fWaterHeightOffset + m_minPatchHeight,
                            (float)z * m_metersPerPatch - m_worldCenterZ);
            PblVector3 vCenter = PblVector3(m_metersPerPatch * 0.5f,
                                           (m_maxPatchHeight - m_minPatchHeight) * 0.5f,
                                           m_metersPerPatch * 0.5f) + vMin;
            if (pCamera->ClassifyXZBox(vCenter, vExtents) == RedCamera::VISIBILITY_NONE)
            {
                continue;
            }
            if (m_patchCacheSize >= 1024)
            {
                return;
            }

            const PblMatrix& mCamera = pCamera->GetMatrix();
            float fDistanceSq = SquaredLength(vCenter - mCamera[3]);

            int iKey = x + z * m_waterMapSize;
            void* pCustomMesh = 0;
            for (; (WaterCustomPatch*)itCustom; ++itCustom)
            {
                int iCustomKey = itCustom->x + itCustom->z * m_waterMapSize;
                if (iCustomKey > iKey)
                {
                    break;
                }
                if (iCustomKey == iKey)
                {
                    pCustomMesh = itCustom->pCustomMesh;
                    break;
                }
            }

            unsigned short uiVisibilityID = 0;
            unsigned short uiVisibilityFarID = 0;
            if (mode == VISIBILITYTEST_ASSIGNID)
            {
                VisibilityCacheEntryT& entry = pCache[m_uiVisibilityCacheSize++];
                entry.x = (short)x;
                entry.z = (short)z;
                entry.uiVisibilityID = (unsigned short)m_uiVisibilityCacheSize;
                uiVisibilityID = (unsigned short)m_uiVisibilityCacheSize;
            }
            else if (mode == VISIBILITYTEST_GETIDS)
            {
                for (; uiNear < m_uiVisibilityCacheSize; ++uiNear)
                {
                    const VisibilityCacheEntryT& entry = pCache[uiNear];
                    int iEntryKey = entry.x + entry.z * m_waterMapSize;
                    if (iEntryKey > iKey)
                    {
                        break;
                    }
                    if (iEntryKey == iKey)
                    {
                        uiVisibilityID = entry.uiVisibilityID;
                        break;
                    }
                }
                for (; uiFar < m_uiVisibilityCacheSize_FarScene; ++uiFar)
                {
                    const VisibilityCacheEntryT& entry = pCache[uiFar];
                    int iEntryKey = entry.x + entry.z * m_waterMapSize;
                    if (iEntryKey > iKey)
                    {
                        break;
                    }
                    if (iEntryKey == iKey)
                    {
                        uiVisibilityFarID = entry.uiVisibilityID;
                        break;
                    }
                }
            }

            WaterPatch& patch = m_patchCache[m_patchCacheSize++];
            patch.pCustomMesh = pCustomMesh;
            patch.fDistanceSq = fDistanceSq;
            patch.bClipsNearPlane = false;
            patch.bClipped = false;
            patch.bbox.Set(vMin, PblVector3(vMin.x + m_metersPerPatch,
                                           (m_maxPatchHeight - m_minPatchHeight) + vMin.y,
                                           vMin.z + m_metersPerPatch));
            patch.uiVisibilityID = uiVisibilityID;
            patch.uiVisibilityFarID = uiVisibilityFarID;
        }
    }
}

void RedWater::Cleanup()
{
    OceanCleanup();
    PlatformCleanup();
    _WaterRenderable.Deactivate();
    _UnderWaterRenderable.Deactivate();
    if (m_waterMap)
    {
        delete[] m_waterMap;
        m_waterMap = 0;
    }
    if (m_patchCache)
    {
        delete[] m_patchCache;
        m_patchCache = 0;
    }
    m_CustomPatches.Clear();
}

template void PblList<RedWater::WaterCustomPatch>::Clear();

void RedWater::GetVisibleExtents(const RedCamera* pCamera, int& iMinX, int& iMinZ, int& iMaxX,
                                 int& iMaxZ)
{
    PblBox box = pCamera->GetCameraBox();

    float f = Clamp((m_worldCenterX + box._vMin.x) * m_patchesPerMeter, 0.0f, (float)m_waterMapSize);
    iMinX = (int)floorf(f);

    f = Clamp((m_worldCenterZ + box._vMin.z) * m_patchesPerMeter, 0.0f, (float)m_waterMapSize);
    iMinZ = (int)floorf(f);

    f = Clamp((m_worldCenterX + box._vMax.x) * m_patchesPerMeter, 0.0f, (float)m_waterMapSize);
    iMaxX = (int)ceilf(f);

    f = Clamp((m_worldCenterZ + box._vMax.z) * m_patchesPerMeter, 0.0f, (float)m_waterMapSize);
    iMaxZ = (int)ceilf(f);
}

bool RedWater::GetWaterHeight(const PblVector3& vPos, float& fHeight)
{
    if (m_waterMap)
    {
        float fX = (vPos.x + m_worldCenterX) * m_patchesPerMeter;
        float fMax = (float)m_waterMapSize - 1.0f;
        if (fX < 0.0f)
        {
            fX = 0.0f;
        }
        else if (fX > fMax)
        {
            fX = fMax;
        }
        int iX = (int)fX;
        float fZ = Clamp((vPos.z + m_worldCenterZ) * m_patchesPerMeter, 0.0f, fMax);
        if (WaterExists(iX, (int)fZ))
        {
            fHeight = m_waterHeight + m_fWaterHeightOffset;
            return true;
        }
    }
    return false;
}

bool RedWater::GetWaterHeightAndVelocity(const PblVector3& vPos, float& fHeight, PblVector3& vVelocity)
{
    if (m_waterMap)
    {
        float fX = (vPos.x + m_worldCenterX) * m_patchesPerMeter;
        float fMax = (float)m_waterMapSize - 1.0f;
        if (fX < 0.0f)
        {
            fX = 0.0f;
        }
        else if (fX > fMax)
        {
            fX = fMax;
        }
        int iX = (int)fX;
        float fZ = Clamp((vPos.z + m_worldCenterZ) * m_patchesPerMeter, 0.0f, fMax);
        if (WaterExists(iX, (int)fZ))
        {
            fHeight = m_waterHeight + m_fWaterHeightOffset;
            D3DXVECTOR3 vFlow(m_velocityU, 0.0f, m_velocityV);
            D3DXVECTOR3 vDir;
            D3DXVec3Normalize(&vDir, &vFlow);
            vVelocity = *(PblVector3*)&vDir;
            return true;
        }
    }
    return false;
}

bool WaterRenderable::HasReflection()
{
    return true;
}

void RedWater::Init()
{
    m_waterMap = 0;
    m_patchCache = 0;
    m_waterTimeStamp.Mark(RedRenderer::GetTimeBase());
    m_numWaterEvents = 0;
    m_fWaterHeightOffset = 0.0f;
    memset(m_eventCache, 0, sizeof(m_eventCache));
    m_divisionsPerPatchX = 16;
    m_divisionsPerPatchZ = 16;
    m_pointsPerPatchX = 17;
    m_pointsPerPatchZ = 17;
    m_waterMode = WATER_MODE_NORMAL;
    RedWater::m_highResLowResRatio = 2;
    RedWater::m_uiFoamTextureHash = 0;
    RedWater::m_foamTilesV = 1.0f;
    RedWater::m_foamTilesU = 1.0f;
    s_numReads = 0;
    mRenderLowResFlag = true;
    RedWater::m_bSetSpecularDirection = false;
    RedWater::m_oscillationEnable = true;
    RedWater::m_specularEnable = false;
    m_CustomPatches.Clear();
    PlatformPreReadInit();
}

bool UnderWaterRenderable::IsReflected()
{
    return false;
}

bool WaterRenderable::IsReflected()
{
    return false;
}

void RedWater::OceanCleanup()
{
    if (m_waterMode == WATER_MODE_OCEAN)
    {
        delete[] m_initialOceanPatchFreq;
        delete[] m_oceanDispersion;
        delete[] m_foamIntensity;
        delete[] m_oceanPatchFreq;
    }
}

void RedWater::OceanCreatePatch(PblComplex* pFreq)
{
    int iNumPoints = m_pointsPerPatchX * m_pointsPerPatchZ;
    int iNumDivisions = m_divisionsPerPatchX * m_divisionsPerPatchZ;
    PblVector3* pPositions = new PblVector3[iNumPoints];
    PblVector3* pNormals = new PblVector3[iNumPoints];

    m_fWaterHeightOffset = 0.0f;
    m_minPatchHeight = 100000.0f;
    m_maxPatchHeight = -100000.0f;
    for (int i = 0; i < iNumDivisions; ++i)
    {
        if (pFreq[i].real < m_minPatchHeight)
        {
            m_minPatchHeight = pFreq[i].real;
        }
        if (pFreq[i].real > m_maxPatchHeight)
        {
            m_maxPatchHeight = pFreq[i].real;
        }
    }
    float fRange = m_maxPatchHeight - m_minPatchHeight;

    for (int x = 0; x < m_pointsPerPatchX; ++x)
    {
        int ix = x;
        if (ix >= m_divisionsPerPatchX)
        {
            ix -= m_divisionsPerPatchX;
        }
        for (int z = 0; z < m_pointsPerPatchZ; ++z)
        {
            int iFreq = ix * m_divisionsPerPatchZ + z;
            if (z >= m_divisionsPerPatchZ)
            {
                iFreq -= m_divisionsPerPatchZ;
            }
            PblVector3& vPos = pPositions[x * m_pointsPerPatchZ + z];
            vPos.x = (float)x / ((float)m_pointsPerPatchX - 1.0f);
            vPos.y = (pFreq[iFreq].real - m_minPatchHeight) / fRange;
            vPos.z = (float)z / ((float)m_pointsPerPatchZ - 1.0f);
        }
    }

    for (int x = 0; x < m_pointsPerPatchX; ++x)
    {
        for (int z = 0; z < m_pointsPerPatchZ; ++z)
        {
            int i = x * m_pointsPerPatchZ + z;
            int iRow = m_divisionsPerPatchZ * ((m_divisionsPerPatchX + x) % m_divisionsPerPatchX);
            int iCol = (m_divisionsPerPatchZ + z) % m_divisionsPerPatchZ;
            PblVector3 vCenter(0.0f, pFreq[iRow + iCol].real, 0.0f);
            int iColPrev = (m_divisionsPerPatchZ + z - 1) % m_divisionsPerPatchZ;
            float fDX = m_metersPerPatch / (float)m_divisionsPerPatchX;
            float fDZ = m_metersPerPatch / (float)m_divisionsPerPatchZ;
            PblVector3 vA = PblVector3(0.0f, pFreq[iRow + iColPrev].real, -fDZ) - vCenter;
            int iRowNext = m_divisionsPerPatchZ * ((m_divisionsPerPatchX + x + 1) % m_divisionsPerPatchX);
            PblVector3 vB = PblVector3(fDX, pFreq[iRowNext + iColPrev].real, -fDZ) - vCenter;
            int iRowPrev = m_divisionsPerPatchZ * ((m_divisionsPerPatchX + x - 1) % m_divisionsPerPatchX);
            PblVector3 vD = PblVector3(-fDX, pFreq[iRowPrev + iCol].real, 0.0f) - vCenter;
            PblVector3 vC = PblVector3(fDX, pFreq[iRowNext + iCol].real, 0.0f) - vCenter;
            int iColNext = (m_divisionsPerPatchZ + z + 1) % m_divisionsPerPatchZ;
            PblVector3 vF = PblVector3(-fDX, pFreq[iRowPrev + iColNext].real, fDZ) - vCenter;
            PblVector3 vE = PblVector3(0.0f, pFreq[iRow + iColNext].real, fDZ) - vCenter;

            PblVector3 vAD = CrossProduct(vA, vD);
            PblVector3 vDF = CrossProduct(vD, vF);
            PblVector3 vFE = CrossProduct(vF, vE);
            PblVector3 vEC = CrossProduct(vE, vC);
            PblVector3 vCB = CrossProduct(vC, vB);
            PblVector3 vBA = CrossProduct(vB, vA);
            PblVector3 vNormal = vAD + vDF + vFE + vEC + vCB + vBA;
            pNormals[i] = Normalize(vNormal);
        }
    }

    for (int x = 0; x < m_pointsPerPatchX; ++x)
    {
        for (int z = 0; z < m_pointsPerPatchZ; ++z)
        {
            int iRow = m_divisionsPerPatchZ * ((m_divisionsPerPatchX + x) % m_divisionsPerPatchX);
            int iCol = (m_divisionsPerPatchZ + z) % m_divisionsPerPatchZ;
            float fHeight = pFreq[iRow + iCol].real;
            int i = x * m_pointsPerPatchZ + z;
            if ((fHeight - pFreq[iRow + (m_divisionsPerPatchZ + z - 1) % m_divisionsPerPatchZ].real) -
                        (pFreq[iRow + (m_divisionsPerPatchZ + z + 1) % m_divisionsPerPatchZ].real - fHeight) >
                    3.0f ||
                (fHeight - pFreq[m_divisionsPerPatchZ * ((m_divisionsPerPatchX + x - 1) % m_divisionsPerPatchX) + iCol].real) -
                        (pFreq[m_divisionsPerPatchZ * ((m_divisionsPerPatchX + x + 1) % m_divisionsPerPatchX) + iCol].real - fHeight) >
                    3.0f)
            {
                if (m_foamIntensity[i] > 249)
                {
                    m_foamIntensity[i] = 255;
                }
                else
                {
                    m_foamIntensity[i] += 6;
                }
            }
            else
            {
                if (m_foamIntensity[i] < 4)
                {
                    m_foamIntensity[i] = 0;
                }
                else
                {
                    m_foamIntensity[i] -= 4;
                }
            }
        }
    }

    PlatformUpdatePatchGeometry(pPositions, pNormals);
    delete[] pPositions;
    delete[] pNormals;
}

float RedWater::OceanDispersion(float kx, float kz)
{
    return sqrtf(sqrtf(kx * kx + kz * kz) * 9.81f);
}

void RedWater::OceanInit()
{
    PblRandom rng;

    if (m_waterMode == WATER_MODE_OCEAN)
    {
        m_initialOceanPatchFreq = new PblComplex[m_divisionsPerPatchX * m_divisionsPerPatchZ];
        m_foamIntensity = new unsigned char[m_pointsPerPatchX * m_pointsPerPatchZ];
        m_oceanDispersion = new float[m_divisionsPerPatchX * m_divisionsPerPatchZ];
        m_oceanPatchFreq = new PblComplex[m_divisionsPerPatchX * m_divisionsPerPatchZ];
        m_foamIntensity[0] = 0;

        for (int x = 0; x < m_divisionsPerPatchX; ++x)
        {
            for (int z = 0; z < m_divisionsPerPatchZ; ++z)
            {
                float kx = (float)((m_divisionsPerPatchX / 2 + x) % m_divisionsPerPatchX -
                                   m_divisionsPerPatchX / 2) *
                           PblMath::fTwoPi / m_metersPerPatch;
                float kz = (float)((m_divisionsPerPatchZ / 2 + z) % m_divisionsPerPatchZ -
                                   m_divisionsPerPatchZ / 2) *
                           PblMath::fTwoPi / m_metersPerPatch;
                float fAmplitude = (float)sqrt(OceanPhillipsSpectrum(kx, kz)) * INV_SQRT_2;
                m_initialOceanPatchFreq[x * m_divisionsPerPatchZ + z].real =
                    rng.GetNormal(0.0f, 1.0f) * fAmplitude;
                m_initialOceanPatchFreq[x * m_divisionsPerPatchZ + z].imag =
                    rng.GetNormal(0.0f, 1.0f) * fAmplitude;
                m_oceanDispersion[x * m_divisionsPerPatchZ + z] = OceanDispersion(kx, kz);
            }
        }
    }
}

float RedWater::OceanPhillipsSpectrum(float kx, float kz)
{
    float fL = m_windSpeed * m_windSpeed / WATER_GRAVITY;
    float fK2 = kx * kx + kz * kz;
    if (fK2 == 0.0f)
    {
        return 0.0f;
    }
    float fK = sqrtf(fK2);
    float fKDotW = fabsf(kx / fK * m_windDirectionX + kz / fK * m_windDirectionZ);
    float fl = fL / 75.0f;
    float fP = (float)exp(-1.0f / (fL * fL * fK2)) * m_phillipsConstant * fKDotW * fKDotW / (fK2 * fK2);
    return fP * expf(-(fl * fK2 * fl));
}

void RedWater::OceanUpdate(float fTime)
{
    for (int x = 0; x < m_divisionsPerPatchX; ++x)
    {
        for (int z = 0; z < m_divisionsPerPatchZ; ++z)
        {
            int mx = m_divisionsPerPatchX - x;
            int mz = m_divisionsPerPatchZ - z;
            if (mx >= m_divisionsPerPatchX)
            {
                mx -= m_divisionsPerPatchX;
            }
            if (mz >= m_divisionsPerPatchZ)
            {
                mz -= m_divisionsPerPatchZ;
            }
            int i = x * m_divisionsPerPatchZ + z;
            int j = mx * m_divisionsPerPatchZ + mz;

            const PblComplex* pInitial = m_initialOceanPatchFreq;
            float fConjReal = pInitial[j].real;
            float fConjImag = -pInitial[j].imag;
            float fSin, fCos;
            PblMath::SinCos(&fSin, &fCos, m_oceanDispersion[i] * fTime);
            m_oceanPatchFreq[i].real = fCos * pInitial[i].real - pInitial[i].imag * fSin;
            m_oceanPatchFreq[i].imag = pInitial[i].imag * fCos + fSin * pInitial[i].real;
            m_oceanPatchFreq[i].real += fSin * fConjImag + fCos * fConjReal;
            m_oceanPatchFreq[i].imag += fCos * fConjImag - fSin * fConjReal;
        }
    }
    PblFourier::InvFFT2D(m_oceanPatchFreq, m_divisionsPerPatchX, m_divisionsPerPatchZ, false);
}

float RedWater::RayHit(const PblVector3& vStart, const PblVector3& vDir, float fLength,
                       PblVector3* pNormal)
{
    if (m_waterMap)
    {
        float fHit = fLength + 100.0f;
        float fDY = m_waterHeight + m_fWaterHeightOffset - vStart.y;
        if (!(fDY > 0.0f))
        {
            float t = fDY / vDir.y;
            if (!(t < 0.0f))
            {
                float fX = vDir.x * t + vStart.x;
                float fZ = vDir.z * t + vStart.z;
                float fPatchX = (fX + m_worldCenterX) * m_patchesPerMeter;
                float fMax = (float)m_waterMapSize - 1.0f;
                if (fPatchX < 0.0f)
                {
                    fPatchX = 0.0f;
                }
                else if (fPatchX > fMax)
                {
                    fPatchX = fMax;
                }
                int iX = (int)fPatchX;
                float fPatchZ = Clamp((m_worldCenterZ + fZ) * m_patchesPerMeter, 0.0f, fMax);
                if (WaterExists(iX, (int)fPatchZ))
                {
                    if (!(t > fLength))
                    {
                        if (t < fHit)
                        {
                            fHit = t;
                        }
                        if (fLength >= fHit)
                        {
                            if (pNormal)
                            {
                                pNormal->x = 0.0f;
                                pNormal->y = 1.0f;
                                pNormal->z = 0.0f;
                            }
                            return fHit / fLength;
                        }
                    }
                }
            }
        }
    }
    return 2.0f;
}

void RedWater::Read(PblFileChunk& chunk)
{
    bool bReadLayer = false;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch (child._iId)
        {
        case CHUNK_ID('I', 'N', 'F', 'O'):
            m_waterMapSize = child._pFile->Read32();
            m_patchesPerCell = child._pFile->Read32();
            m_metersPerPatch = child._pFile->ReadFloat();
            m_worldCenterX = child._pFile->ReadFloat();
            m_worldCenterZ = child._pFile->ReadFloat();
            m_reductionFactor = child._pFile->Read32();
            m_patchesPerMeter = 1.0f / m_metersPerPatch;
            m_cellsPerPatch = 1.0f / (float)m_patchesPerCell;
            break;

        case CHUNK_ID('W', 'M', 'A', 'P'):
            m_waterMap = new unsigned char[m_waterMapSize * m_waterMapSize / m_patchesPerCell];
            child._pFile->ReadData(m_waterMap, m_waterMapSize * m_waterMapSize / m_patchesPerCell);
            break;

        case CHUNK_ID('L', 'A', 'Y', 'R'):
            if (!bReadLayer)
            {
                char acName[256];
                child.ReadString(acName, sizeof(acName));
                child._pFile->Read32();
                m_waterHeight = child._pFile->ReadFloat();
                child._pFile->ReadFloat();
                child._pFile->ReadFloat();
                child._pFile->ReadFloat();
                child._pFile->ReadFloat();
                child._pFile->Read8();
                child._pFile->Read8();
                child._pFile->Read8();
                child._pFile->Read8();
                bReadLayer = true;
            }
            break;

        case CHUNK_ID('C', 'P', 'A', 'T'):
            for (unsigned int z = 0; z < m_waterMapSize; ++z)
            {
                for (unsigned int x = 0; x < m_waterMapSize; ++x)
                {
                    unsigned char uiCell =
                        m_waterMap[z * (m_waterMapSize / m_patchesPerCell) + x / m_patchesPerCell];
                    if ((uiCell >> ((x & 1) ? 0 : 4)) & 8)
                    {
                        void* pMesh = PlatformReadCustomPatch(&child);
                        if (pMesh)
                        {
                            WaterCustomPatch* pPatch = new WaterCustomPatch;
                            pPatch->x = x;
                            pPatch->z = z;
                            pPatch->pCustomMesh = pMesh;
                            m_CustomPatches.AddLast(&pPatch->Node, pPatch);
                        }
                    }
                }
            }
            break;
        }
    }

    m_worldMin = PblVector3(-m_worldCenterX, m_waterHeight - 1.0f, -m_worldCenterZ);
    m_worldMax = PblVector3(m_worldCenterX, m_waterHeight + 20.0f, m_worldCenterZ);
    m_patchCache = new WaterPatch[1024];

    if (++s_numReads == 2)
    {
        if (m_waterMap && m_waterMode == WATER_MODE_NORMAL)
        {
            _WaterRenderable.Activate(100001);
            _UnderWaterRenderable.Activate(0);
        }
        int iReduction = m_reductionFactor;
        if (RedWater::m_highResLowResRatio > m_divisionsPerPatchX)
        {
            RedWater::m_highResLowResRatio = m_divisionsPerPatchX;
        }
        m_divisionsPerPatchX *= iReduction;
        m_tilesU *= iReduction;
        m_divisionsPerPatchZ *= iReduction;
        m_pointsPerPatchX = m_divisionsPerPatchX + 1;
        m_pointsPerPatchZ = m_divisionsPerPatchZ + 1;
        m_tilesV *= iReduction;
        m_velocityU /= iReduction;
        m_velocityV /= iReduction;
        OceanInit();
        PlatformPostReadInit();
        Update(0.0f);
    }
}

void RedWater::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x13901A72:
            m_windSpeed = data.GetFloatArg(0);
            break;
        case 0x12E39AF3:
            RedWater::m_oscillationEnable = data.GetUint32Arg(0) != 0;
            break;
        case 0x009036EB:
            m_divisionsPerPatchX = data.GetUint32Arg(0);
            m_divisionsPerPatchZ = data.GetUint32Arg(1);
            break;
        case 0x32741C32:
            m_velocityU = data.GetFloatArg(0);
            m_velocityV = data.GetFloatArg(1);
            break;
        case 0x35A83D43:
            m_uiTextureHash = PblHash(data.GetStringArg(0));
            break;
        case 0x415E2B30:
        {
            float fX = data.GetFloatArg(0);
            float fZ = data.GetFloatArg(1);
            float fLength = (float)sqrt(fZ * fZ + fX * fX);
            m_windDirectionX = data.GetFloatArg(0) / fLength;
            m_windDirectionZ = data.GetFloatArg(1) / fLength;
            break;
        }
        case 0x56E7ACB7:
            RedWater::m_uiFoamTextureHash = PblHash(data.GetStringArg(0));
            break;
        case 0x713A7CC9:
            m_tilesU = data.GetFloatArg(0);
            m_tilesV = data.GetFloatArg(1);
            break;
        case 0x807B1583:
            RedWater::m_highResLowResRatio = data.GetUint32Arg(0);
            break;
        case 0xA015E2FF:
            m_waterMode = data.GetUint32Arg(0) ? WATER_MODE_ICE : WATER_MODE_NORMAL;
            break;
        case 0xA01D9243:
            mRenderLowResFlag = false;
            break;
        case 0xA69C431A:
            m_waterMode = data.GetUint32Arg(0) ? WATER_MODE_OCEAN : WATER_MODE_NORMAL;
            break;
        case 0xD25EF90A:
            m_phillipsConstant = data.GetFloatArg(0);
            break;
        case 0xD4DDEC5F:
            RedWater::m_specularEnable = data.GetUint32Arg(0) != 0;
            break;
        case 0xDCB91B88:
            RedWater::m_foamTilesU = data.GetFloatArg(0);
            RedWater::m_foamTilesV = data.GetFloatArg(1);
            break;
        default:
            PlatformReadConfigData(data);
            break;
        }
    }

    if (++s_numReads == 2)
    {
        if (m_waterMap && m_waterMode == WATER_MODE_NORMAL)
        {
            _WaterRenderable.Activate(100001);
            _UnderWaterRenderable.Activate(0);
        }
        int iReduction = m_reductionFactor;
        if (RedWater::m_highResLowResRatio > m_divisionsPerPatchX)
        {
            RedWater::m_highResLowResRatio = m_divisionsPerPatchX;
        }
        m_divisionsPerPatchX *= iReduction;
        m_divisionsPerPatchZ *= iReduction;
        m_tilesU *= iReduction;
        m_tilesV *= iReduction;
        m_pointsPerPatchX = m_divisionsPerPatchX + 1;
        m_pointsPerPatchZ = m_divisionsPerPatchZ + 1;
        m_velocityU /= iReduction;
        m_velocityV /= iReduction;
        OceanInit();
        PlatformPostReadInit();
        Update(0.0f);
    }
}

void RedWater::Render(unsigned int uiView)
{
    if (m_waterMode == WATER_MODE_OCEAN)
    {
        OceanCreatePatch(m_oceanPatchFreq);
    }
    PlatformRender(uiView);
}

void UnderWaterRenderable::Render(int value)
{
    RedWater::RenderUnderWaterView(value);
}

void WaterRenderable::Render(int value)
{
    RedWater::Render(value);
}

void RedWater::RenderUnderWaterView(unsigned int uiView)
{
    if (!m_waterMap || (uiView & 0x20000) || m_waterMode != WATER_MODE_NORMAL)
    {
        return;
    }

    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);

    float fWaterHeight = m_waterHeight + m_fWaterHeightOffset;
    float fAbove = pCamera->GetMatrix().m[3][1] - fWaterHeight;
    if (fAbove > 0.0f &&
        fAbove * fAbove > (fWidth * fWidth + fHeight * fHeight) * 0.25f + fNear * fNear)
    {
        return;
    }

    float fHalfWidth = fWidth * 0.5f;
    float fHalfHeight = fHeight * 0.5f;
    float fUnzoomedNear = fNear;
    PblMatrix mCamera = pCamera->GetMatrix();
    float fZoom = pCamera->GetZoom();
    if (fZoom != 1.0f)
    {
        fNear *= fZoom;
        fFar *= fZoom;
        fHalfWidth *= fZoom;
        fHalfHeight *= fZoom;
        mCamera = pCamera->GetMatrix();
        float fPush = fNear - fUnzoomedNear;
        mCamera[3] = mCamera[3] + mCamera[2] * fPush;
        mCamera.m[3][3] = 1.0f;
    }

    static const PblVector3 s_screenCorners[4] = {
        PblVector3(-1.0f, -1.0f, 0.0f), PblVector3(-1.0f, 1.0f, 0.0f),
        PblVector3(1.0f, 1.0f, 0.0f), PblVector3(1.0f, -1.0f, 0.0f)};

    PblVector3 vWorldCorners[4] = {
        mCamera.ApplyTransform(PblVector3(-fHalfWidth, -fHalfHeight, -fNear)),
        mCamera.ApplyTransform(PblVector3(-fHalfWidth, fHalfHeight, -fNear)),
        mCamera.ApplyTransform(PblVector3(fHalfWidth, fHalfHeight, -fNear)),
        mCamera.ApplyTransform(PblVector3(fHalfWidth, -fHalfHeight, -fNear))};

    PblVector3 vVerts[5];
    int iNumVerts = 0;
    bool bOverWater = false;
    int iPrev = 3;
    float fPrev = vWorldCorners[3].y - fWaterHeight;
    for (int i = 0; i < 4; ++i)
    {
        float fCur = vWorldCorners[i].y - fWaterHeight;
        if ((fCur > 0.0f) != (fPrev > 0.0f))
        {
            float fInv = 1.0f / (fCur - fPrev);
            float fB = fInv * fPrev;
            float fA = fInv * fCur;
            vVerts[iNumVerts++] = s_screenCorners[iPrev] * fA - s_screenCorners[i] * fB;
        }
        if (fCur <= 0.0f)
        {
            vVerts[iNumVerts++] = s_screenCorners[i];
        }

        float fSurface;
        if (GetWaterHeight(vWorldCorners[i], fSurface))
        {
            bOverWater = true;
        }
        iPrev = i;
        fPrev = fCur;
    }

    if (bOverWater && iNumVerts)
    {
        PlatformRenderUnderWaterView(vVerts, iNumVerts);
    }
}

bool RedWater::Update(float fElapsed)
{
    if (m_waterMode == WATER_MODE_OCEAN)
    {
        m_fWaterHeightOffset = 0.0f;
        OceanUpdate(fElapsed);
        return true;
    }

    if (m_waterMode != WATER_MODE_ICE && RedWater::m_oscillationEnable)
    {
        float fTime = m_waterTimeStamp.GetElapsed();
        m_fWaterHeightOffset = PblMath::Sin(PblMath::fTwoPi * fTime * WATER_HEIGHT_FREQUENCY) * WATER_HEIGHT_AMPLITUDE;
    }
    else
    {
        m_fWaterHeightOffset = 0.0f;
    }

    m_maxPatchHeight = 1.0f;
    m_minPatchHeight = 0.0f;
    return true;
}

bool RedWater::WaterExists(int x, int z)
{
    if (x & 1)
    {
        return (m_waterMap[z * (m_waterMapSize / m_patchesPerCell) + x / m_patchesPerCell] & 0x0f) != 0;
    }
    return (m_waterMap[z * (m_waterMapSize / m_patchesPerCell) + x / m_patchesPerCell] & 0xf0) != 0;
}
