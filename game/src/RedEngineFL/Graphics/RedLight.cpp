#include <d3dx9math.h>
#include <float.h>
#include <math.h>
#include <stddef.h>
#include <string.h>

#include "RedLight.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblQuaternion.h"
#include "RedAmbientLight.h"
#include "RedCamera.h"
#include "RedDirectionalLight.h"
#include "RedOmniLight.h"
#include "RedShadowRegion.h"
#include "RedSpotLight.h"
#include "RedEngineFL/Util/RedRegion.h"
#include "PC/pcRedRenderer.h"
#include "PC/pcRedTexture.h"
extern "C" int g_r0NoOmni;
extern "C" void Stage2Log(const char* fmt, ...);
extern "C" int g_r0ShadReg; void R0ShadowRegionTable();

namespace FLRenderer
{
unsigned int GetViewportCount();
}

float RedShadowMap::_fShadowMapScale = 1.0f;

unsigned int RedShadowMap::_uiShadowMapWrapMode = 1;

bool bProjectionEnable = true;

float RedLight::m_sGlobalDirectionalFactor[kMaxDirectionalLights] = { 1.0f, 1.0f };

PblList<RedLight> RedLight::s_GlobalList;

PblList<RedLight> RedLight::s_VisibleOmniLightList;

PblList<RedLight> RedLight::s_VisibleSpotLightList;

PblList<RedLight> RedLight::s_VisibleDirectionalLightList;

PblVector4 RedShadowMap::_vShadowMapTransformU = { 1.0f, 0.0f, 0.0f, 0.0f };

PblVector4 RedShadowMap::_vShadowMapTransformV = { 0.0f, 0.0f, 1.0f, 0.0f };

PblVector4 RedShadowMap::_vShadowMapTransformW = { 0.0f, 0.0f, 0.0f, 1.0f };

static const float LIGHT_MAX_PREFERED_CAMERA_DISTANCE = 60.0f;

float LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR =
    1.0f / (LIGHT_MAX_PREFERED_CAMERA_DISTANCE * LIGHT_MAX_PREFERED_CAMERA_DISTANCE);

unsigned int RedShadowMap::_uiShadowMapHash;

unsigned int RedShadowMap::_fShadowMapOffsetX;

unsigned int RedShadowMap::_fShadowMapOffsetZ;

bool RedShadowMap::_bShadowMapEnable;

RedShadowRegionFactory* RedLight::s_pShadowRegionFactory;

RedDirectionalLight* RedLight::m_sGlobalDirectionals[kMaxDirectionalLights];

RedAmbientLight* RedLight::m_sGlobalAmbient;

unsigned int RedLight::m_sGlobalEnvMapHash;

template void PblList<RedLight>::Clear();

RedLight::~RedLight()
{
    Deactivate();
}

void RedLight::Activate()
{
    if (m_uiFlags & LIGHT_FLAG_ACTIVE)
    {
        return;
    }

    s_GlobalList.Add(&m_GlobalNode, this);
    m_uiFlags |= LIGHT_FLAG_ACTIVE;
}

void RedLight::Deactivate()
{
    if (!(m_uiFlags & LIGHT_FLAG_ACTIVE))
    {
        return;
    }

    s_GlobalList.Remove(&m_GlobalNode);
    if (m_VisibleNode._pList)
    {
        m_VisibleNode._pList->Remove(&m_VisibleNode);
    }

    m_uiFlags &= ~LIGHT_FLAG_ACTIVE;
}

void RedLight::DeinitSys()
{
    s_GlobalList.Clear();
    s_VisibleOmniLightList.Clear();
    s_VisibleSpotLightList.Clear();
    s_VisibleDirectionalLightList.Clear();

    RedShadowRegion::Cleanup();

    delete s_pShadowRegionFactory;
    s_pShadowRegionFactory = 0;
    delete m_sGlobalDirectionals[0];
    m_sGlobalDirectionals[0] = 0;
    delete m_sGlobalDirectionals[1];
    m_sGlobalDirectionals[1] = 0;
    delete m_sGlobalAmbient;
    m_sGlobalAmbient = 0;
}

const RedLight* RedLight::Find(unsigned int uiName)
{
    if (!uiName)
    {
        return 0;
    }

    for (PblList<RedLight>::Itor it = s_GlobalList.Begin(); it != s_GlobalList.End(); ++it)
    {
        if (it->m_uiName == uiName)
        {
            return it;
        }
    }

    if (m_sGlobalDirectionals[0]->m_uiName == uiName)
    {
        return m_sGlobalDirectionals[0];
    }
    if (m_sGlobalDirectionals[1]->m_uiName == uiName)
    {
        return m_sGlobalDirectionals[1];
    }
    return 0;
}

void RedLight::GetGlobalDirectionalAmbientColors(RedColorValue& topColor,
                                                 RedColorValue& bottomColor)
{
    topColor = m_sGlobalAmbient->m_topColor;
    bottomColor = m_sGlobalAmbient->m_bottomColor;
}

const RedLightingState* RedLight::GetLightingState(const PblBox& box, int iMaxOmniLights,
                                                   bool bNoShadowRegions, bool bStatic,
                                                   bool bNoProjectedLights)
{
    if (!RedRenderer::GetLightingEnable())
    {
        return &RedRenderer::GetDefaultLightingState();
    }

    int iMaxSpotLights = 1;
    const bool bLowestTier = RedRenderer::pcGetRenderOptions().mGraphicsTier == 0;
    if (bLowestTier)
    {
        iMaxOmniLights = 0;
        iMaxSpotLights = 0;
    }

    PblVector3 vCenter = (box._vMax + box._vMin) * 0.5f;
    PblVector3 vSize = box._vMax - box._vMin;
    float fRadius = (float)sqrt((double)(vSize.x * vSize.x + vSize.y * vSize.y + vSize.z * vSize.z)) * 0.5f;

    float afDirectionalPriority[2] = { 0 };
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    bool bDefault = true;

    RedLightingState state;
    memset(&state, 0, sizeof(state));
    state.ambientLight = *m_sGlobalAmbient;
    if (m_sGlobalEnvMapHash)
    {
        state.pEnvMap = RedTexture::Find(m_sGlobalEnvMapHash);
    }
    state.envMapFactor = 1.0f;
    state.bStaticLighting = bStatic != 0;

    if (!bStatic && !bNoShadowRegions)
    {
        RedAmbientLight ambient;
        float afDirectional[2];
        unsigned int uiEnvMapHash;
        float fEnvMapFactor;
        if (RedShadowRegion::GetShadowValues(vCenter, fRadius, afDirectional, ambient, uiEnvMapHash,
                                             fEnvMapFactor))
        {
            bDefault = false;
            afDirectional[0] *= m_sGlobalDirectionalFactor[0];
            afDirectional[1] *= m_sGlobalDirectionalFactor[1];
            for (int i = 0; i < kMaxDirectionalLights; ++i)
            {
                if (m_sGlobalDirectionals[i] && afDirectional[i] > 0.0f)
                {
                    state.pDirectionalLights[state.numDirectionalLights] = m_sGlobalDirectionals[i];
                    state.pDirectionalFactor[state.numDirectionalLights] = afDirectional[i];
                    ++state.numDirectionalLights;
                }
            }
            state.ambientLight = ambient;
            state.pEnvMap = RedTexture::Find(uiEnvMapHash);
            state.envMapFactor = fEnvMapFactor;
        }
        else
        {
            for (int i = 0; i < kMaxDirectionalLights; ++i)
            {
                if (m_sGlobalDirectionals[i])
                {
                    float fFactor = m_sGlobalDirectionalFactor[i];
                    if (fFactor < 1.0f)
                    {
                        bDefault = false;
                    }
                    if (fFactor > 0.0f)
                    {
                        afDirectionalPriority[state.numDirectionalLights] = FLT_MAX;
                        state.pDirectionalLights[state.numDirectionalLights] = m_sGlobalDirectionals[i];
                        state.pDirectionalFactor[state.numDirectionalLights] = fFactor;
                        ++state.numDirectionalLights;
                    }
                }
            }
        }
    }
    else
    {
        for (int i = 0; i < kMaxDirectionalLights; ++i)
        {
            if (m_sGlobalDirectionals[i])
            {
                float fFactor = m_sGlobalDirectionalFactor[i];
                if (fFactor < 1.0f)
                {
                    bDefault = false;
                }
                if (fFactor > 0.0f)
                {
                    afDirectionalPriority[state.numDirectionalLights] = FLT_MAX;
                    state.pDirectionalLights[state.numDirectionalLights] = m_sGlobalDirectionals[i];
                    state.pDirectionalFactor[state.numDirectionalLights] = fFactor;
                    ++state.numDirectionalLights;
                }
            }
        }
    }

    for (PblList<RedLight>::Itor it = s_VisibleDirectionalLightList.Begin();
         it != s_VisibleDirectionalLightList.End(); ++it)
    {
        RedDirectionalLight* pLight = (RedDirectionalLight*)(RedLight*)it;
        if (bStatic && pLight->IsStatic() && !pLight->IsSpecularCaster())
        {
            break;
        }
        if (bNoProjectedLights && pLight->m_uiProjTexHash)
        {
            continue;
        }

        float fPriority = FLT_MAX;
        float fFactor = 1.0f;
        const RedRegion* pRegion = pLight->m_boundingRegion;
        if (pRegion)
        {
            fFactor = pRegion->GetIntersectionFactor(vCenter, fRadius);
            if (fFactor <= 0.0f)
            {
                continue;
            }
            float fIntensity = pLight->GetIntensity();
            float fDX = pRegion->mMatrix.m[3][0] - mCamera.m[3][0];
            float fDY = pRegion->mMatrix.m[3][1] - mCamera.m[3][1];
            float fDZ = pRegion->mMatrix.m[3][2] - mCamera.m[3][2];
            float fCamera = (fDX * fDX + fDY * fDY + fDZ * fDZ) *
                            LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR;
            float fDivisor = 1.0f;
            if (fCamera > 1.0f)
            {
                fDivisor = fCamera;
            }
            fPriority = fIntensity / fDivisor;
        }

        int i = 0;
        for (; i < state.numDirectionalLights; ++i)
        {
            if (fPriority > afDirectionalPriority[i])
            {
                break;
            }
        }
        if (i >= 2)
        {
            continue;
        }
        if (state.numDirectionalLights < 2)
        {
            ++state.numDirectionalLights;
        }
        for (int j = state.numDirectionalLights - 1; j > i; --j)
        {
            state.pDirectionalLights[j] = state.pDirectionalLights[j - 1];
            state.pDirectionalFactor[j] = state.pDirectionalFactor[j - 1];
            afDirectionalPriority[j] = afDirectionalPriority[j - 1];
        }
        state.pDirectionalLights[i] = pLight;
        state.pDirectionalFactor[i] = fFactor;
        afDirectionalPriority[i] = fPriority;
    }
    if (state.numDirectionalLights)
    {
        bDefault = false;
        for (int i = 0; i < state.numDirectionalLights; ++i)
        {
            if (state.pDirectionalLights[i]->m_uiProjTexHash)
            {
                state.pProjectedLight = state.pDirectionalLights[i];
                state.pDirectionalLights[i] = state.pDirectionalLights[0];
                state.pDirectionalLights[0] = (RedDirectionalLight*)state.pProjectedLight;
                float fFactor = state.pDirectionalFactor[i];
                state.pDirectionalFactor[i] = state.pDirectionalFactor[0];
                state.pDirectionalFactor[0] = fFactor;
                break;
            }
        }
        for (int i = 0; i < state.numDirectionalLights; ++i)
        {
            if (state.pDirectionalLights[i]->IsSpecularCaster())
            {
                ++state.numSpecularLights;
            }
        }
    }

    if (iMaxOmniLights > 0 && !g_r0NoOmni)
    {
        float afOmniPriority[4] = { 0 };
        if (iMaxOmniLights > 4)
        {
            iMaxOmniLights = 4;
        }
        for (PblList<RedLight>::Itor it = s_VisibleOmniLightList.Begin();
             it != s_VisibleOmniLightList.End(); ++it)
        {
            RedOmniLight* pLight = (RedOmniLight*)(RedLight*)it;
            if (bStatic && pLight->IsStatic())
            {
                break;
            }
            if (bNoProjectedLights && pLight->m_uiProjTexHash)
            {
                continue;
            }

            const PblVector3& vPos = pLight->m_pos;
            float fDistSq = 0.0f;
            float fD;
            if (box._vMin.x > vPos.x)
            {
                fD = vPos.x - box._vMin.x;
                fDistSq = fD * fD;
            }
            else if (vPos.x > box._vMax.x)
            {
                fD = vPos.x - box._vMax.x;
                fDistSq = fD * fD;
            }
            if (box._vMin.y > vPos.y)
            {
                fD = vPos.y - box._vMin.y;
                fDistSq += fD * fD;
            }
            else if (vPos.y > box._vMax.y)
            {
                fD = vPos.y - box._vMax.y;
                fDistSq += fD * fD;
            }
            if (box._vMin.z > vPos.z)
            {
                fD = vPos.z - box._vMin.z;
                fDistSq += fD * fD;
            }
            else if (vPos.z > box._vMax.z)
            {
                fD = vPos.z - box._vMax.z;
                fDistSq += fD * fD;
            }
            float fRadiusSq = pLight->m_radius * pLight->m_radius;
            if (fDistSq > fRadiusSq)
            {
                continue;
            }

            float fIntensity = pLight->GetIntensity();
            float fDivisor = 1.0f;
            float fDist4 = fDistSq * 4.0f;
            if (fDist4 > fRadiusSq)
            {
                fIntensity *= fRadiusSq;
                fDivisor = fDist4;
            }
            float fDX = vPos.x - mCamera.m[3][0];
            float fDY = vPos.y - mCamera.m[3][1];
            float fDZ = vPos.z - mCamera.m[3][2];
            float fCamera = (fDX * fDX + fDY * fDY + fDZ * fDZ) *
                            LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR;
            if (fCamera > 1.0f)
            {
                fDivisor *= fCamera;
            }
            float fPriority = fIntensity / fDivisor;

            int i = 0;
            for (; i < state.numOmniLights; ++i)
            {
                if (fPriority > afOmniPriority[i])
                {
                    break;
                }
            }
            if (i >= iMaxOmniLights)
            {
                continue;
            }
            if (state.numOmniLights < iMaxOmniLights)
            {
                ++state.numOmniLights;
            }
            for (int j = state.numOmniLights - 1; j > i; --j)
            {
                state.pOmniLights[j] = state.pOmniLights[j - 1];
                afOmniPriority[j] = afOmniPriority[j - 1];
            }
            state.pOmniLights[i] = pLight;
            afOmniPriority[i] = fPriority;
        }
        if (state.numOmniLights)
        {
            bDefault = false;
            for (int i = 0; i < state.numOmniLights; ++i)
            {
                if (state.pOmniLights[i]->m_uiProjTexHash)
                {
                    state.pProjectedLight = state.pOmniLights[i];
                    state.pOmniLights[i] = state.pOmniLights[0];
                    state.pOmniLights[0] = (RedOmniLight*)state.pProjectedLight;
                    break;
                }
            }
            for (int i = 0; i < state.numOmniLights; ++i)
            {
                if (state.pOmniLights[i]->IsSpecularCaster())
                {
                    ++state.numSpecularLights;
                }
            }
        }
    }

    if (iMaxSpotLights > 0)
    {
        float afSpotPriority[1] = { 0.0f };
        if (iMaxSpotLights > 1)
        {
            iMaxSpotLights = 1;
        }
        for (PblList<RedLight>::Itor it = s_VisibleSpotLightList.Begin();
             it != s_VisibleSpotLightList.End(); ++it)
        {
            RedSpotLight* pLight = (RedSpotLight*)(RedLight*)it;
            if (bStatic && pLight->IsStatic())
            {
                break;
            }
            if (bNoProjectedLights && pLight->m_uiProjTexHash)
            {
                continue;
            }

            const PblVector3& vPos = pLight->m_vPos;
            float fDistSq = 0.0f;
            float fD;
            if (box._vMin.x > vPos.x)
            {
                fD = vPos.x - box._vMin.x;
                fDistSq = fD * fD;
            }
            else if (vPos.x > box._vMax.x)
            {
                fD = vPos.x - box._vMax.x;
                fDistSq = fD * fD;
            }
            if (box._vMin.y > vPos.y)
            {
                fD = vPos.y - box._vMin.y;
                fDistSq += fD * fD;
            }
            else if (vPos.y > box._vMax.y)
            {
                fD = vPos.y - box._vMax.y;
                fDistSq += fD * fD;
            }
            if (box._vMin.z > vPos.z)
            {
                fD = vPos.z - box._vMin.z;
                fDistSq += fD * fD;
            }
            else if (vPos.z > box._vMax.z)
            {
                fD = vPos.z - box._vMax.z;
                fDistSq += fD * fD;
            }
            float fRadiusSq = pLight->m_fRadius * pLight->m_fRadius;
            if (fDistSq > fRadiusSq)
            {
                continue;
            }
            if (!pLight->SphereIntersect(vCenter, fRadius))
            {
                continue;
            }

            float fIntensity = pLight->GetIntensity();
            float fDivisor = 1.0f;
            float fDist4 = fDistSq * 4.0f;
            if (fDist4 > fRadiusSq)
            {
                fIntensity *= fRadiusSq;
                fDivisor = fDist4;
            }
            float fDX = vPos.x - mCamera.m[3][0];
            float fDY = vPos.y - mCamera.m[3][1];
            float fDZ = vPos.z - mCamera.m[3][2];
            float fCamera = (fDX * fDX + fDY * fDY + fDZ * fDZ) *
                            LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR;
            if (fCamera > 1.0f)
            {
                fDivisor *= fCamera;
            }
            float fPriority = fIntensity / fDivisor;

            int i = 0;
            for (; i < state.numSpotLights; ++i)
            {
                if (fPriority > afSpotPriority[i])
                {
                    break;
                }
            }
            if (i >= iMaxSpotLights)
            {
                continue;
            }
            if (state.numSpotLights < iMaxSpotLights)
            {
                ++state.numSpotLights;
            }
            for (int j = state.numSpotLights - 1; j > i; --j)
            {
                state.pSpotLights[j] = state.pSpotLights[j - 1];
                afSpotPriority[j] = afSpotPriority[j - 1];
            }
            state.pSpotLights[i] = pLight;
            afSpotPriority[i] = fPriority;
        }
        if (state.numSpotLights)
        {
            for (int i = 0; i < state.numSpotLights; ++i)
            {
                if (state.pSpotLights[i]->m_uiProjTexHash)
                {
                    state.pProjectedLight = state.pSpotLights[i];
                    state.pSpotLights[i] = state.pSpotLights[0];
                    state.pSpotLights[0] = (RedSpotLight*)state.pProjectedLight;
                    break;
                }
            }
            for (int i = 0; i < state.numSpotLights; ++i)
            {
                if (state.pSpotLights[i]->IsSpecularCaster())
                {
                    ++state.numSpecularLights;
                }
            }
        }
    }

    RedLightingState* pState;
    if (bDefault)
    {
        pState = const_cast<RedLightingState*>(&RedRenderer::GetDefaultLightingState());
    }
    else
    {
        pState = RedRenderer::AllocLightingStateInCache();
        *pState = state;
    }
    if (FLRenderer::GetViewportCount() > 1 || !bProjectionEnable)
    {
        pState->pProjectedLight = 0;
    }
    return pState;
}

extern "C" { int g_r0LightReuse = 0; int g_r0ScenePld = 0;   extern int g_r0Pld; unsigned g_r0LightReuseN = 0; unsigned g_r0LightNewN = 0; }
static unsigned int s_auiR0Reuse[4]; static unsigned int s_uiR0ReuseAt = 0; static int s_iR0ReuseFrame = -1;
static RedLightingState* R0ReuseLights(const RedLightingState& state)
{
    const unsigned int uiCur = RedRenderer::m_uiCurLightingStatePoolOffset;
    if (s_iR0ReuseFrame == RedRenderer::m_frameNumber && uiCur < 1024)
    {
        for (unsigned int k = 0; k < 4; ++k)
        {
            const unsigned int i = s_auiR0Reuse[(s_uiR0ReuseAt - k) & 3];
            if (i < uiCur && memcmp(&RedRenderer::m_aLightingStatePool[i], &state, sizeof(state)) == 0)
            {
                ++g_r0LightReuseN;
                return &RedRenderer::m_aLightingStatePool[i];
            }
        }
    }
    if (s_iR0ReuseFrame != RedRenderer::m_frameNumber)
    {
        s_iR0ReuseFrame = RedRenderer::m_frameNumber;
        for (unsigned int k = 0; k < 4; ++k) s_auiR0Reuse[k] = 0xffffffffu;
    }
    RedLightingState* pState = RedRenderer::AllocLightingStateInCache();
    *pState = state;
    s_uiR0ReuseAt = (s_uiR0ReuseAt + 1) & 3;
    s_auiR0Reuse[s_uiR0ReuseAt] = (unsigned int)(pState - RedRenderer::m_aLightingStatePool);
    ++g_r0LightNewN;
    return pState;
}

const RedLightingState* RedLight::GetLightingState(const PblSphere& sphere, int iMaxOmniLights,
                                                   bool bNoShadowRegions, bool bStatic,
                                                   bool bNoProjectedLights)
{
    if (!RedRenderer::GetLightingEnable())
    {
        return &RedRenderer::GetDefaultLightingState();
    }

    int iMaxSpotLights = 1;
    const bool bLowestTier = RedRenderer::pcGetRenderOptions().mGraphicsTier == 0;
    if (bLowestTier)
    {
        iMaxOmniLights = 0;
        iMaxSpotLights = 0;
    }

    float afDirectionalPriority[2];
    memset(afDirectionalPriority, 0, sizeof(afDirectionalPriority));
    const PblMatrix& mCamera = RedRenderer::GetCamera()->GetMatrix();
    bool bDefault = true;

    RedLightingState state;
    memset(&state, 0, sizeof(state));
    state.ambientLight = *m_sGlobalAmbient;
    if (m_sGlobalEnvMapHash)
    {
        static unsigned int s_uiHash = 0, s_uiGen = 0; static int s_iFrame = -1; static RedTexture* s_pMap = 0;
        if (!g_r0ShadReg || s_uiHash != m_sGlobalEnvMapHash || s_uiGen != RedTexture::GetGeneration() || s_iFrame != RedRenderer::m_frameNumber)
        {
            s_pMap = RedTexture::Find(m_sGlobalEnvMapHash);
            s_uiHash = m_sGlobalEnvMapHash; s_uiGen = RedTexture::GetGeneration(); s_iFrame = RedRenderer::m_frameNumber;
        }
        state.pEnvMap = s_pMap;
    }
    state.envMapFactor = 1.0f;
    state.bStaticLighting = bStatic != 0;

    if (!bStatic && !bNoShadowRegions)
    {
        RedAmbientLight ambient;
        float afDirectional[2];
        unsigned int uiEnvMapHash;
        float fEnvMapFactor;
        if (RedShadowRegion::GetShadowValues(sphere.GetCenter(), sphere.GetRadius(), afDirectional,
                                             ambient, uiEnvMapHash, fEnvMapFactor))
        {
            bDefault = false;
            afDirectional[0] *= m_sGlobalDirectionalFactor[0];
            afDirectional[1] *= m_sGlobalDirectionalFactor[1];
            for (int i = 0; i < kMaxDirectionalLights; ++i)
            {
                if (m_sGlobalDirectionals[i] && afDirectional[i] > 0.0f)
                {
                    state.pDirectionalLights[state.numDirectionalLights] = m_sGlobalDirectionals[i];
                    state.pDirectionalFactor[state.numDirectionalLights] = afDirectional[i];
                    ++state.numDirectionalLights;
                }
            }
            state.ambientLight = ambient;
            state.pEnvMap = RedTexture::Find(uiEnvMapHash);
            state.envMapFactor = fEnvMapFactor;
        }
        else
        {
            for (int i = 0; i < kMaxDirectionalLights; ++i)
            {
                if (m_sGlobalDirectionals[i])
                {
                    float fFactor = m_sGlobalDirectionalFactor[i];
                    if (fFactor < 1.0f)
                    {
                        bDefault = false;
                    }
                    if (fFactor > 0.0f)
                    {
                        afDirectionalPriority[state.numDirectionalLights] = FLT_MAX;
                        state.pDirectionalLights[state.numDirectionalLights] = m_sGlobalDirectionals[i];
                        state.pDirectionalFactor[state.numDirectionalLights] = fFactor;
                        ++state.numDirectionalLights;
                    }
                }
            }
        }
    }
    else
    {
        for (int i = 0; i < kMaxDirectionalLights; ++i)
        {
            if (m_sGlobalDirectionals[i])
            {
                float fFactor = m_sGlobalDirectionalFactor[i];
                if (fFactor < 1.0f)
                {
                    bDefault = false;
                }
                if (fFactor > 0.0f)
                {
                    afDirectionalPriority[state.numDirectionalLights] = FLT_MAX;
                    state.pDirectionalLights[state.numDirectionalLights] = m_sGlobalDirectionals[i];
                    state.pDirectionalFactor[state.numDirectionalLights] = fFactor;
                    ++state.numDirectionalLights;
                }
            }
        }
    }

    for (PblList<RedLight>::Itor it = s_VisibleDirectionalLightList.Begin();
         it != s_VisibleDirectionalLightList.End(); ++it)
    {
        RedDirectionalLight* pLight = (RedDirectionalLight*)(RedLight*)it;
        if (bStatic && pLight->IsStatic() && !pLight->IsSpecularCaster())
        {
            break;
        }
        if (bNoProjectedLights && pLight->m_uiProjTexHash)
        {
            continue;
        }

        float fPriority = FLT_MAX;
        float fFactor = 1.0f;
        const RedRegion* pRegion = pLight->m_boundingRegion;
        if (pRegion)
        {
            fFactor = pRegion->GetIntersectionFactor(sphere.GetCenter(), sphere.GetRadius());
            if (fFactor <= 0.0f)
            {
                continue;
            }
            float fIntensity = pLight->GetIntensity();
            float fCamera = SquaredLength(pRegion->mMatrix.GetTranslation() - mCamera.GetTranslation()) *
                            LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR;
            float fDivisor = 1.0f;
            if (fCamera > 1.0f)
            {
                fDivisor = fCamera;
            }
            fPriority = fIntensity / fDivisor;
        }

        int i = 0;
        for (; i < state.numDirectionalLights; ++i)
        {
            if (fPriority > afDirectionalPriority[i])
            {
                break;
            }
        }
        if (i >= 2)
        {
            continue;
        }
        if (state.numDirectionalLights < 2)
        {
            ++state.numDirectionalLights;
        }
        for (int j = state.numDirectionalLights - 1; j > i; --j)
        {
            state.pDirectionalLights[j] = state.pDirectionalLights[j - 1];
            state.pDirectionalFactor[j] = state.pDirectionalFactor[j - 1];
            afDirectionalPriority[j] = afDirectionalPriority[j - 1];
        }
        state.pDirectionalLights[i] = pLight;
        state.pDirectionalFactor[i] = fFactor;
        afDirectionalPriority[i] = fPriority;
    }
    if (state.numDirectionalLights)
    {
        bDefault = false;
        for (int i = 0; i < state.numDirectionalLights; ++i)
        {
            if (state.pDirectionalLights[i]->m_uiProjTexHash)
            {
                state.pProjectedLight = state.pDirectionalLights[i];
                state.pDirectionalLights[i] = state.pDirectionalLights[0];
                state.pDirectionalLights[0] = (RedDirectionalLight*)state.pProjectedLight;
                float fFactor = state.pDirectionalFactor[i];
                state.pDirectionalFactor[i] = state.pDirectionalFactor[0];
                state.pDirectionalFactor[0] = fFactor;
                break;
            }
        }
        for (int i = 0; i < state.numDirectionalLights; ++i)
        {
            if (state.pDirectionalLights[i]->IsSpecularCaster())
            {
                ++state.numSpecularLights;
            }
        }
    }

    if (iMaxOmniLights > 0 && !g_r0NoOmni)
    {
        float afOmniPriority[4];
        memset(afOmniPriority, 0, sizeof(afOmniPriority));
        if (iMaxOmniLights > 4)
        {
            iMaxOmniLights = 4;
        }
        for (PblList<RedLight>::Itor it = s_VisibleOmniLightList.Begin();
             it != s_VisibleOmniLightList.End(); ++it)
        {
            RedOmniLight* pLight = (RedOmniLight*)(RedLight*)it;
            if (g_r0ScenePld)
            {
                const char* const pcNext = (const char*)it._pNode->_pNext;
                __builtin_prefetch(pcNext - 64); __builtin_prefetch(pcNext - 32); __builtin_prefetch(pcNext); __builtin_prefetch(pcNext + 32); __builtin_prefetch(pcNext + 64);
            }
            if (bStatic && pLight->IsStatic())
            {
                break;
            }
            if (bNoProjectedLights && pLight->m_uiProjTexHash)
            {
                continue;
            }

            float fDistSq = SquaredLength(pLight->m_pos - sphere.GetCenter());
            float fReach = sphere.GetRadius() + pLight->m_radius;
            if (fDistSq >= fReach * fReach)
            {
                continue;
            }

            float fIntensity = pLight->GetIntensity();
            float fRadiusSq = pLight->m_radius * pLight->m_radius;
            float fDivisor = 1.0f;
            float fDist4 = fDistSq * 4.0f;
            if (fDist4 > fRadiusSq)
            {
                fIntensity *= fRadiusSq;
                fDivisor = fDist4;
            }
            float fCamera = SquaredLength(pLight->m_pos - mCamera.GetTranslation()) *
                            LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR;
            if (fCamera > 1.0f)
            {
                fDivisor *= fCamera;
            }
            float fPriority = fIntensity / fDivisor;

            int i = 0;
            for (; i < state.numOmniLights; ++i)
            {
                if (fPriority > afOmniPriority[i])
                {
                    break;
                }
            }
            if (i >= iMaxOmniLights)
            {
                continue;
            }
            if (state.numOmniLights < iMaxOmniLights)
            {
                ++state.numOmniLights;
            }
            for (int j = state.numOmniLights - 1; j > i; --j)
            {
                state.pOmniLights[j] = state.pOmniLights[j - 1];
                afOmniPriority[j] = afOmniPriority[j - 1];
            }
            state.pOmniLights[i] = pLight;
            afOmniPriority[i] = fPriority;
        }
        if (state.numOmniLights)
        {
            bDefault = false;
            for (int i = 0; i < state.numOmniLights; ++i)
            {
                if (state.pOmniLights[i]->m_uiProjTexHash)
                {
                    state.pProjectedLight = state.pOmniLights[i];
                    state.pOmniLights[i] = state.pOmniLights[0];
                    state.pOmniLights[0] = (RedOmniLight*)state.pProjectedLight;
                    break;
                }
            }
            for (int i = 0; i < state.numOmniLights; ++i)
            {
                if (state.pOmniLights[i]->IsSpecularCaster())
                {
                    ++state.numSpecularLights;
                }
            }
        }
    }

    if (iMaxSpotLights > 0)
    {
        float afSpotPriority[1] = { 0.0f };
        if (iMaxSpotLights > 1)
        {
            iMaxSpotLights = 1;
        }
        for (PblList<RedLight>::Itor it = s_VisibleSpotLightList.Begin();
             it != s_VisibleSpotLightList.End(); ++it)
        {
            RedSpotLight* pLight = (RedSpotLight*)(RedLight*)it;
            if (bStatic && pLight->IsStatic())
            {
                break;
            }
            if (bNoProjectedLights && pLight->m_uiProjTexHash)
            {
                continue;
            }

            float fDX = pLight->m_vPos.x - sphere.x;
            float fDY = pLight->m_vPos.y - sphere.y;
            float fDZ = pLight->m_vPos.z - sphere.z;
            float fRadius = sphere.GetRadius();
            float fReach = fRadius + pLight->m_fRadius;
            float fDistSq = fDX * fDX + fDY * fDY + fDZ * fDZ;
            if (fDistSq >= fReach * fReach)
            {
                continue;
            }
            if (!pLight->SphereIntersect(sphere.GetCenter(), fRadius))
            {
                continue;
            }

            float fIntensity = pLight->GetIntensity();
            float fRadiusSq = pLight->m_fRadius * pLight->m_fRadius;
            float fDivisor = 1.0f;
            float fDist4 = fDistSq * 4.0f;
            if (fDist4 > fRadiusSq)
            {
                fIntensity *= fRadiusSq;
                fDivisor = fDist4;
            }
            fDX = pLight->m_vPos.x - mCamera.m[3][0];
            fDY = pLight->m_vPos.y - mCamera.m[3][1];
            fDZ = pLight->m_vPos.z - mCamera.m[3][2];
            float fCamera = (fDX * fDX + fDY * fDY + fDZ * fDZ) *
                            LIGHT_MAX_PREFERED_CAMERA_DISTANCE_INVSQR;
            if (fCamera > 1.0f)
            {
                fDivisor *= fCamera;
            }
            float fPriority = fIntensity / fDivisor;

            int i = 0;
            for (; i < state.numSpotLights; ++i)
            {
                if (fPriority > afSpotPriority[i])
                {
                    break;
                }
            }
            if (i >= iMaxSpotLights)
            {
                continue;
            }
            if (state.numSpotLights < iMaxSpotLights)
            {
                ++state.numSpotLights;
            }
            for (int j = state.numSpotLights - 1; j > i; --j)
            {
                state.pSpotLights[j] = state.pSpotLights[j - 1];
                afSpotPriority[j] = afSpotPriority[j - 1];
            }
            state.pSpotLights[i] = pLight;
            afSpotPriority[i] = fPriority;
        }
        if (state.numSpotLights)
        {
            for (int i = 0; i < state.numSpotLights; ++i)
            {
                if (state.pSpotLights[i]->m_uiProjTexHash)
                {
                    state.pProjectedLight = state.pSpotLights[i];
                    state.pSpotLights[i] = state.pSpotLights[0];
                    state.pSpotLights[0] = (RedSpotLight*)state.pProjectedLight;
                    break;
                }
            }
            for (int i = 0; i < state.numSpotLights; ++i)
            {
                if (state.pSpotLights[i]->IsSpecularCaster())
                {
                    ++state.numSpecularLights;
                }
            }
        }
    }

    RedLightingState* pState;
    if (bDefault)
    {
        pState = const_cast<RedLightingState*>(&RedRenderer::GetDefaultLightingState());
    }
    else
    {
        if (g_r0LightReuse && !bStatic)
        {
            if (FLRenderer::GetViewportCount() > 1 || !bProjectionEnable)
            {
                state.pProjectedLight = 0;
            }
            return R0ReuseLights(state);
        }
        pState = RedRenderer::AllocLightingStateInCache();
        *pState = state;
    }
    if (FLRenderer::GetViewportCount() > 1 || !bProjectionEnable)
    {
        pState->pProjectedLight = 0;
    }
    return pState;
}

const RedLightingState* RedLight::GetLightingState(bool bStatic)
{
    return &RedRenderer::GetDefaultLightingState();
}

void RedLight::InitSys()
{
    s_GlobalList.Clear();
    s_VisibleOmniLightList.Clear();
    s_VisibleSpotLightList.Clear();
    s_VisibleDirectionalLightList.Clear();

    m_sGlobalDirectionals[0] = new RedDirectionalLight();
    m_sGlobalDirectionals[1] = new RedDirectionalLight();
    m_sGlobalAmbient = new RedAmbientLight(RedColorValue::WHITE, RedColorValue::WHITE,
                                           RedColorValue::WHITE);
    m_sGlobalEnvMapHash = 0;

    RedShadowRegion::Init();
    s_pShadowRegionFactory = new RedShadowRegionFactory();

    RedShadowMap::InitSys();
}

void RedLight::PostLoad()
{
    for (PblList<RedLight>::Itor it = s_GlobalList.Begin(); it != s_GlobalList.End(); ++it)
    {
        if (it->m_eType == TYPE_DIRECTIONAL)
        {
            RedDirectionalLight* pLight = (RedDirectionalLight*)(RedLight*)it;
            pLight->m_boundingRegion = RedRegion::Find(pLight->m_uiRegionName);
        }
    }
}

void RedShadowMap::InitSys()
{
    _vShadowMapTransformU.x = 1.0f;
    _vShadowMapTransformU.y = 0.0f;
    _vShadowMapTransformU.z = 0.0f;
    _vShadowMapTransformU.w = 0.0f;
    RedShadowMap::_uiShadowMapHash = 0;
    _vShadowMapTransformV.x = 0.0f;
    _vShadowMapTransformV.y = 0.0f;
    _vShadowMapTransformV.z = 1.0f;
    _vShadowMapTransformV.w = 0.0f;
    _fShadowMapScale = 1.0f;
    RedShadowMap::_fShadowMapOffsetX = 0;
    RedShadowMap::_fShadowMapOffsetZ = 0;
    _vShadowMapTransformW.x = 0.0f;
    _vShadowMapTransformW.y = 0.0f;
    _vShadowMapTransformW.z = 0.0f;
    _vShadowMapTransformW.w = 1.0f;
    _bShadowMapEnable = false;
    _uiShadowMapWrapMode = 1;
}

bool RedShadowMap::IsShadowMapEnabled()
{
    return _bShadowMapEnable && RedRenderer::pcGetRenderOptions().shadowQuality == QUALITY2_HIGH;
}

void RedShadowMap::SetScreenSpaceShadowMap(RedTexture* pTexture, const PblMatrix& matrix)
{
    _pShadowMapTexture = pTexture;
    RedShadowMap::_uiShadowMapHash = pTexture ? pTexture->GetName() : 0;

    _vShadowMapTransformU = PblVector4(matrix.m[0][0], matrix.m[1][0], matrix.m[2][0], matrix.m[3][0]);
    _vShadowMapTransformV = PblVector4(matrix.m[0][1], matrix.m[1][1], matrix.m[2][1], matrix.m[3][1]);
    _vShadowMapTransformW = PblVector4(matrix.m[0][3], matrix.m[1][3], matrix.m[2][3], matrix.m[3][3]);
    RedRenderer::pcSetShadowMapTransform(_vShadowMapTransformU,
                                         _vShadowMapTransformV,
                                         _vShadowMapTransformW);
}

static const float kf1by255 = 1.0f / 255.0f;

void RedLight::ReadGlobals(PblConfig& config)
{
    unsigned int uiEnvMap = 0;
    unsigned int uiLight1 = 0;
    unsigned int uiLight2 = 0;

    RedColorValue topColor(RedColor::CYAN);
    RedColorValue bottomColor(RedColor::YELLOW);

    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0xa710dc3c:
            topColor = RedColor(data.GetUint8Arg(0), data.GetUint8Arg(1), data.GetUint8Arg(2), 0xff);
            break;
        case 0x4ea76b2a:
            bottomColor = RedColor(data.GetUint8Arg(0), data.GetUint8Arg(1), data.GetUint8Arg(2), 0xff);
            break;
        case 0xbb6dd0da:
            uiEnvMap = PblHash(data.GetStringArg(0));
            break;
        case 0xdb56693a:
            uiLight1 = PblHash(data.GetStringArg(0));
            break;
        case 0xda5667a7:
            uiLight2 = PblHash(data.GetStringArg(0));
            break;
        }
    }

    RedLight::m_sGlobalAmbient->SetTopColor(topColor);
    RedLight::m_sGlobalAmbient->SetBottomColor(bottomColor);
    RedLight::m_sGlobalAmbient->SetColor((topColor + bottomColor) * 0.5f);

    RedLight::m_sGlobalEnvMapHash = uiEnvMap;
    RedLight::m_sGlobalDirectionalFactor[0] = 0.0f;
    RedLight::m_sGlobalDirectionalFactor[1] = 0.0f;

    for (PblList<RedLight>::Itor it = RedLight::s_GlobalList.Begin(); it != RedLight::s_GlobalList.End(); ++it)
    {
        RedLight* pLight = it;
        if (uiLight1 && pLight->m_uiName == uiLight1)
        {
            if (pLight->m_eType == RedLight::TYPE_DIRECTIONAL)
            {
                RedLight::m_sGlobalDirectionals[0] = (RedDirectionalLight*)pLight;
                RedLight::m_sGlobalDirectionalFactor[0] = 1.0f;
                pLight->Deactivate();
            }
        }
        else if (uiLight2 && pLight->m_uiName == uiLight2 && pLight->m_eType == RedLight::TYPE_DIRECTIONAL)
        {
            RedLight::m_sGlobalDirectionals[1] = (RedDirectionalLight*)pLight;
            RedLight::m_sGlobalDirectionalFactor[1] = 1.0f;
            pLight->Deactivate();
        }
    }
}

void RedLight::Read(PblFileChunk& chunk)
{
    PblConfig config(chunk);
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();

        switch (data.GetId())
        {
        case 0xe29d1e2f:
        {
            PblConfig scope(config.ReadNextScope(), true);
            ReadLight(scope, PblHash(data.GetStringArg(0)));
            break;
        }
        case 0xf7548f33:
        {
            PblConfig scope(config.ReadNextScope(), true);
            ReadGlobals(scope);
            break;
        }
        default:
        {
            PblConfig skipped(config.ReadNextScope(), true);
            break;
        }
        }
    }
}

void RedLight::ReadLight(PblConfig& config, unsigned int uiName)
{
    PblQuaternion qRotation(1.0f, 0.0f, 0.0f, 0.0f);
    PblVector3 vPosition;
    unsigned int uiType = 0;
    unsigned int uiRegion = 0;
    unsigned int uiTexture = 0;
    unsigned int uiWrapMode = 3;
    float fRange = 0.0f;
    float fInnerCone = 0.0f;
    float fOuterCone = 0.0f;
    float fFalloff = 1.0f;
    float fTileU = 1.0f;
    float fTileV = 1.0f;
    float fOffsetU = 0.0f;
    float fOffsetV = 0.0f;
    bool bBidirectional = false;
    bool bStatic = false;
    bool bCastSpecular = false;
    bool bCastShadow = false;
    bool bOverbright = false;
    RedColorValue color(RedColor::BLACK);

    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x21ac415f:
            qRotation._fX = -data.GetFloatArg(3);
            qRotation._fY = data.GetFloatArg(0);
            qRotation._fZ = -data.GetFloatArg(1);
            qRotation._fS = data.GetFloatArg(2);
            break;
        case 0x044c2100:
            bBidirectional = data.GetUint32Arg(0) == 1;
            break;
        case 0x031afe7d:
            uiRegion = PblHash(data.GetStringArg(0));
            break;
        case 0x3c6468f4:
            uiTexture = PblHash(data.GetStringArg(0));
            uiWrapMode = data.GetInt32Arg(1) ? 3 : 1;
            break;
        case 0x5127f14d:
            uiType = data.GetUint32Arg(0);
            break;
        case 0x489162bb:
            bCastSpecular = data.GetNumArgs() > 0 && data.GetInt32Arg(0) != 0;
            break;
        case 0x3d7e6258:
            color.r = data.GetFloatArg(0);
            color.g = data.GetFloatArg(1);
            color.b = data.GetFloatArg(2);
            color.a = 1.0f;
            break;
        case 0x55b86d2c:
            bOverbright = true;
            break;
        case 0x6ac627c1:
            fOffsetU = data.GetFloatArg(0);
            fOffsetV = data.GetFloatArg(1);
            break;
        case 0x934f4e0a:
            vPosition.x = data.GetFloatArg(0);
            vPosition.y = data.GetFloatArg(1);
            vPosition.z = -data.GetFloatArg(2);
            break;
        case 0xbfe60da6:
            fTileU = data.GetFloatArg(0);
            fTileV = data.GetFloatArg(1);
            break;
        case 0xc9b2bcc5:
            fFalloff = data.GetFloatArg(0);
            break;
        case 0xdd404b6a:
            fInnerCone = data.GetFloatArg(0);
            fOuterCone = data.GetFloatArg(1);
            break;
        case 0xd290c23b:
            bStatic = true;
            break;
        case 0xe7e90aee:
            bCastShadow = true;
            break;
        case 0xfadc0cd2:
            fRange = data.GetFloatArg(0);
            break;
        }
    }

    D3DXQUATERNION tmp;
    PblMatrix mTransform;
    D3DXMatrixRotationQuaternion(reinterpret_cast<D3DXMATRIX*>(&mTransform), D3DXQuaternionNormalize(&tmp, reinterpret_cast<const D3DXQUATERNION*>(&qRotation)));
    mTransform.m[3][0] = vPosition.x;
    mTransform.m[3][1] = vPosition.y;
    mTransform.m[3][2] = vPosition.z;
    mTransform.m[3][3] = 1.0f;
    const PblVector3& vDirection = mTransform.GetZAxis();

    RedLight* pLight = 0;
    switch (uiType)
    {
    case TYPE_DIRECTIONAL:
    {
        RedDirectionalLight* pDirectional = new RedDirectionalLight(vDirection, color);
        pDirectional->m_uiRegionName = uiRegion;
        pDirectional->SetOverbright(bOverbright);
        pDirectional->SetColor(color);
        pDirectional->SetProjectionTextureTile(fTileU, fTileV);
        pDirectional->SetProjectionTextureOffset(fOffsetU, fOffsetV);
        pLight = pDirectional;
        break;
    }
    case TYPE_POINT:
    {
        RedOmniLight* pOmni = new RedOmniLight(vPosition, fRange, color);
        pOmni->SetOverbright(bOverbright);
        pOmni->SetColor(color);
        pLight = pOmni;
        break;
    }
    case TYPE_SPOT:
    {
        RedSpotLight* pSpot = new RedSpotLight(color, vDirection, vPosition, fRange, fFalloff);
        pSpot->SetInnerConeAngle(fInnerCone);
        pSpot->SetOuterConeAngle(fOuterCone);
        pSpot->SetOverbright(bOverbright);
        pSpot->SetColor(color);
        pSpot->SetBidirectional(bBidirectional);
        pLight = pSpot;
        break;
    }
    default:
        return;
    }

    if (pLight)
    {
        pLight->SetShadowCaster(bCastShadow);
        pLight->SetSpecularCaster(bCastSpecular);
        if (uiTexture)
        {
            pLight->SetProjectionTexture(uiTexture);
            pLight->SetProjectionTextureWrapMode(uiWrapMode);
        }
        pLight->SetName(uiName);
        pLight->SetStatic(bStatic);
        pLight->Activate();
    }
}

void RedLight::SetGlobalAmbientLightColor(RedColorValue& color)
{
    m_sGlobalAmbient->SetColor(color);
}

void RedLight::SetGlobalDirectionalAmbientColors(RedColorValue& topColor,
                                                 RedColorValue& bottomColor)
{
    m_sGlobalAmbient->SetTopColor(topColor);
    m_sGlobalAmbient->SetBottomColor(bottomColor);
}

void RedLight::SetGlobalDirectionalLightColor(RedColorValue& color, int i)
{
    m_sGlobalDirectionals[i]->SetColor(color);
}

void RedShadowRegion::UpdateAllVisibility(const RedCamera* pCamera)
{
    RedShadowRegion::s_VisibleList.Clear();
    if (!pCamera)
    {
        return;
    }

    for (PblList<RedShadowRegion>::Itor it(RedShadowRegion::s_List); it != RedShadowRegion::s_List.End();
         ++it)
    {
        if (it->IsVisible(pCamera, 25.0f))
        {
            RedShadowRegion::s_VisibleList.Add(&it->m_VisibleNode, it);
        }
    }
    R0ShadowRegionTable();
    static unsigned int s_uiCalls = 0;
    if (++s_uiCalls % 1000 == 0)
    {
        Stage2Log("R0LREUSE /1000 views: lighting states reused=%u new=%u, shadow regions visible now=%d, omni lights=%d", g_r0LightReuseN, g_r0LightNewN, RedShadowRegion::s_VisibleList.GetCount(), RedLight::s_VisibleOmniLightList.GetCount());
        g_r0LightReuseN = g_r0LightNewN = 0;
    }
}

void RedLight::UpdateAllVisibility(const RedCamera* pCamera, unsigned int uiView)
{
    s_VisibleOmniLightList.Clear();
    s_VisibleSpotLightList.Clear();
    s_VisibleDirectionalLightList.Clear();
    RedShadowRegion::UpdateAllVisibility(pCamera);
    if (!pCamera)
    {
        return;
    }

    for (PblList<RedLight>::Itor it(s_GlobalList); it != s_GlobalList.End(); ++it)
    {
        if ((it->m_uiHideInView & (1 << uiView)) || !it->IsVisible(pCamera))
        {
            continue;
        }

        RedLight* pLight = it;
        switch (pLight->m_eType)
        {
        case TYPE_DIRECTIONAL:
            if (it->IsStatic() && !it->IsSpecularCaster())
            {
                s_VisibleDirectionalLightList.AddLast(&pLight->m_VisibleNode, pLight);
            }
            else
            {
                s_VisibleDirectionalLightList.AddFirst(&pLight->m_VisibleNode, pLight);
            }
            break;
        case TYPE_POINT:
            if (pLight->IsStatic())
            {
                s_VisibleOmniLightList.AddLast(&pLight->m_VisibleNode, pLight);
            }
            else
            {
                s_VisibleOmniLightList.AddFirst(&pLight->m_VisibleNode, pLight);
            }
            break;
        case TYPE_SPOT:
            if (pLight->IsStatic())
            {
                s_VisibleSpotLightList.AddLast(&pLight->m_VisibleNode, pLight);
            }
            else
            {
                s_VisibleSpotLightList.AddFirst(&pLight->m_VisibleNode, pLight);
            }
            break;
        }
    }

    RedLightingState state;
    memset(&state, 0, sizeof(state));
    state.pDirectionalLights[0] = m_sGlobalDirectionals[0];
    state.pDirectionalFactor[0] = m_sGlobalDirectionalFactor[0];
    state.pDirectionalLights[1] = m_sGlobalDirectionals[1];
    state.numDirectionalLights = 2;
    state.pDirectionalFactor[1] = m_sGlobalDirectionalFactor[1];
    state.ambientLight = *m_sGlobalAmbient;
    state.pEnvMap = RedTexture::Find(m_sGlobalEnvMapHash);
    state.envMapFactor = 1.0f;
    if (state.pDirectionalLights[0]->IsSpecularCaster())
    {
        ++state.numSpecularLights;
    }
    if (state.pDirectionalLights[1]->IsSpecularCaster())
    {
        ++state.numSpecularLights;
    }
    RedRenderer::SetDefaultLightingState(state);
}

RedTexture* RedShadowMap::_pShadowMapTexture = 0;
