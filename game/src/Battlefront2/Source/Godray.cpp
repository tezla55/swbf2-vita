#include <math.h>
#include <stdio.h>
#include <d3dx9math.h>

#include "Godray.h"
#include "CameraManager.h"
#include "CollisionManager.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/RedDirectionalLight.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"

GodrayManager* GodrayManager::s_pInstance;

bool GodrayEffectObject::IsEffectActive() const
{
    return true;
}

void GodrayEffectObject::UpdatedWorldMatrix()
{
    GodrayManager::s_pInstance->UpdateGodrayPosition(m_hGodray, m_mWorldMatrix.GetTranslation());
}

void GodrayManager::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new GodrayManager();
    }
}

void GodrayManager::Destroy()
{
    if (s_pInstance)
    {
        delete s_pInstance;
        s_pInstance = 0;
    }
}

GodrayManager::GodrayManager()
    : FLEffect(0xBA5B0537u  , 3)
{
    Enable(false);
    m_pFirstFreeGodray = 0;
    m_pFirstAllocatedGodray = 0;
    m_aGodrays = 0;
    m_uiNumGodrays = 0;
    m_aVisibleGodrays = 0;
    m_uiNumVisibleGodrays = 0;
    m_pShader = 0;
}

GodrayManager::~GodrayManager()
{
    Cleanup();
}

void GodrayManager::Init()
{
    Enable(false);
    m_vTextureVelocity = PblVector3(0.0f, -0.1f, 0.0f);
    m_uiMaxGodrays = 0;
    m_uiMaxVisibleGodrays = 0;
    m_fMaxViewRadius = 80.0f;
    m_fFadeViewRadius = 70.0f;
    m_fMaxGodrayLength = 40.0f;
    m_fOffsetAngle = 0.0f;
    m_uiTextureHash = 0xAC3632BEu  ;
    m_fTexScaleW = 1.5f;
    m_fTexScaleL = 1.5f;
    m_fTextureRandomWalkSpeed = 0.05f;
    m_uiMinRaysPerGodray = 3;
    m_uiMaxRaysPerGodray = 6;
    m_fRadiusForMaxRays = 2.0f;
    m_pFirstFreeGodray = 0;
    m_pFirstAllocatedGodray = 0;
    m_aGodrays = 0;
    m_uiNumGodrays = 0;
    m_aVisibleGodrays = 0;
    m_uiNumVisibleGodrays = 0;
    m_uiFrame = 1;
    m_fTime = 0.0f;
    m_fTimeLastVisibleCheck = 0.0f;
    m_fTexOffsetW = 0.0f;
    m_fTexOffsetL = 0.0f;
    PlatformInit();
}

void GodrayManager::Cleanup()
{
    PlatformCleanup();
    delete[] m_aGodrays;
    m_aGodrays = 0;
    m_pFirstAllocatedGodray = 0;
    m_pFirstFreeGodray = 0;
    m_uiNumGodrays = 0;
    delete[] m_aVisibleGodrays;
    m_aVisibleGodrays = 0;
    m_uiNumVisibleGodrays = 0;
}

void GodrayManager::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x3C6468F4u:
            m_uiTextureHash = PblHash(data.GetStringArg(0));
            break;
        case 0x34904329u:
            m_fOffsetAngle = data.GetFloatArg(0) * 0.017453292f;
            break;
        case 0x209F61AFu:
            m_vTextureVelocity = PblVector3(data.GetFloatArg(0), data.GetFloatArg(1), data.GetFloatArg(2));
            break;
        case 0x3F7364CDu:
            m_fRadiusForMaxRays = data.GetFloatArg(0);
            break;
        case 0x5D6614A1u:
            m_fMaxGodrayLength = data.GetFloatArg(0);
            break;
        case 0x6D9B436Eu:
            m_fTexScaleW = data.GetFloatArg(0);
            m_fTexScaleL = data.GetFloatArg(1);
            break;
        case 0x74E6240Du:
            m_uiMaxGodrays = data.GetUint32Arg(0);
            if (m_uiMaxGodrays < 1)
            {
                m_uiMaxGodrays = 1;
            }
            break;
        case 0x7C0DAA5Du:
            m_uiMaxRaysPerGodray = data.GetUint32Arg(0);
            if (m_uiMaxRaysPerGodray > 8)
            {
                m_uiMaxRaysPerGodray = 8;
            }
            else if (m_uiMaxRaysPerGodray < 1)
            {
                m_uiMaxRaysPerGodray = 1;
            }
            break;
        case 0xEF3FAB75u:
            m_fTextureRandomWalkSpeed = data.GetFloatArg(0);
            break;
        case 0xAF8BB8CEu:
            Enable(data.GetUint32Arg(0) != 0);
            break;
        case 0xD760C55Du:
            m_uiMaxVisibleGodrays = data.GetUint32Arg(0);
            if (m_uiMaxVisibleGodrays < 1)
            {
                m_uiMaxVisibleGodrays = 1;
            }
            break;
        case 0xDA62178Fu:
            m_fMaxViewRadius = data.GetFloatArg(0);
            break;
        case 0xF21598CFu:
            m_uiMinRaysPerGodray = data.GetUint32Arg(0);
            if (m_uiMinRaysPerGodray > 8)
            {
                m_uiMinRaysPerGodray = 8;
            }
            else if (m_uiMinRaysPerGodray < 1)
            {
                m_uiMinRaysPerGodray = 1;
            }
            break;
        case 0xF300705Du:
            m_fFadeViewRadius = data.GetFloatArg(0);
            break;
        }
    }

    delete[] m_aGodrays;
    m_aGodrays = 0;
    if (m_uiMaxGodrays)
    {
        m_aGodrays = new Godray[m_uiMaxGodrays];
        for (unsigned int i = 1; i < m_uiMaxGodrays; ++i)
        {
            m_aGodrays[i - 1].pNext = &m_aGodrays[i];
        }
        m_aGodrays[m_uiMaxGodrays - 1].pNext = 0;
    }
    m_pFirstAllocatedGodray = 0;
    m_pFirstFreeGodray = m_aGodrays;
    m_uiNumGodrays = 0;

    delete[] m_aVisibleGodrays;
    m_aVisibleGodrays = 0;
    if (m_uiMaxVisibleGodrays)
    {
        m_aVisibleGodrays = new VisibleGodray[m_uiMaxVisibleGodrays];
    }
    m_uiNumVisibleGodrays = 0;

    PlatformInit();
}

FLEffectClass* GodrayManager::BuildClass(PblConfig& config) const
{
    return new GodrayClass(config);
}

GodrayManager::Godray* GodrayManager::NewGodray()
{
    Godray* pGodray = m_pFirstFreeGodray;
    if (!pGodray)
    {
        return 0;
    }
    m_pFirstFreeGodray = pGodray->pNext;
    pGodray->pNext = m_pFirstAllocatedGodray;
    ++m_uiNumGodrays;
    m_pFirstAllocatedGodray = pGodray;
    return pGodray;
}

void GodrayManager::DeleteGodray(Godray* pGodray, Godray* pPrev)
{
    if (pPrev)
    {
        pPrev->pNext = pGodray->pNext;
    }
    else
    {
        m_pFirstAllocatedGodray = pGodray->pNext;
    }
    pGodray->pNext = m_pFirstFreeGodray;
    --m_uiNumGodrays;
    m_pFirstFreeGodray = pGodray;

    if (pGodray->uiFrameLastVisible == 0)
    {
        for (unsigned int i = 0; i < m_uiNumVisibleGodrays; ++i)
        {
            if (m_aVisibleGodrays[i].pGodray == pGodray)
            {
                pGodray->uiFrameLastVisible = m_uiFrame;
                --m_uiNumVisibleGodrays;
                m_aVisibleGodrays[i] = m_aVisibleGodrays[m_uiNumVisibleGodrays];
                return;
            }
        }
    }
}

unsigned int GodrayManager::AddGodray(const GodrayDesc& desc, const PblVector3& vPos)
{
    Godray* pGodray = NewGodray();
    if (!pGodray)
    {
        return 0;
    }
    pGodray->fLength = -1.0f;
    pGodray->vStartPos = vPos;
    pGodray->uiFrameLastVisible = 1;
    pGodray->fLifetimeMin = desc.fLifetimeMin;
    pGodray->fLifetimeMax = desc.fLifetimeMax;
    pGodray->fRadius = desc.fRadius;
    pGodray->color = desc.color;
    pGodray->fAlphaMin = desc.fAlphaMin;
    pGodray->fAlphaMax = desc.fAlphaMax;
    return (unsigned int)(pGodray - m_aGodrays) + 1;
}

void GodrayManager::UpdateGodrayPosition(unsigned int uiId, const PblVector3& vPos)
{
    if (uiId == 0 || uiId > m_uiMaxGodrays || !m_aGodrays)
    {
        return;
    }
    Godray* pGodray = &m_aGodrays[uiId - 1];
    if (SquaredLength(pGodray->vStartPos - vPos) <= 0.0001f)
    {
        return;
    }
    pGodray->vStartPos = vPos;
    pGodray->fLength = -1.0f;
    if (pGodray->uiFrameLastVisible == 0)
    {
        for (unsigned int i = 0; i < m_uiNumVisibleGodrays; ++i)
        {
            if (m_aVisibleGodrays[i].pGodray == pGodray)
            {
                UpdateVisibleGodray(&m_aVisibleGodrays[i]);
                return;
            }
        }
    }
}

void GodrayManager::RemoveGodray(unsigned int uiId)
{
    if (uiId == 0 || uiId > m_uiMaxGodrays || !m_aGodrays)
    {
        return;
    }
    Godray* pTarget = &m_aGodrays[uiId - 1];
    Godray* pPrev = 0;
    for (Godray* pGodray = m_pFirstAllocatedGodray; pGodray; pGodray = pGodray->pNext)
    {
        if (pGodray == pTarget)
        {
            DeleteGodray(pGodray, pPrev);
        }
        pPrev = pGodray;
    }
}

void GodrayManager::Update(float fDeltaTime)
{
    if (!m_uiNumGodrays)
    {
        return;
    }

    m_uiFrame = (m_uiFrame + 1 == 0) ? 1 : m_uiFrame + 1;
    m_fTime += fDeltaTime;

    PblVector3 vTemp = RedLight::GetGlobalDirectionalLight(0)->m_vDirection;
    vTemp = PblVector3(vTemp.y * 0.0f - vTemp.z, vTemp.z * 0.0f - vTemp.x * 0.0f,
                       vTemp.x - vTemp.y * 0.0f);
    PblVector3 vAxis;
    D3DXVec3Normalize((D3DXVECTOR3*)&vAxis, (const D3DXVECTOR3*)&vTemp);
    PblMatrix mRotation;
    D3DXMatrixRotationAxis((D3DXMATRIX*)&mRotation, (const D3DXVECTOR3*)&vAxis, m_fOffsetAngle);
    D3DXVec3TransformNormal((D3DXVECTOR3*)&vTemp,
                            (const D3DXVECTOR3*)&RedLight::GetGlobalDirectionalLight(0)->m_vDirection,
                            (const D3DXMATRIX*)&mRotation);
    m_vLengthDir = vTemp;

    m_Rand.SetSeed((unsigned int)(m_fTime * 4099.0f));

    for (unsigned int i = 0; i < m_uiNumVisibleGodrays; ++i)
    {
        VisibleGodray* pVisible = &m_aVisibleGodrays[i];
        if (pVisible->iVisible && AnimateVisibleGodray(pVisible, m_fTime, fDeltaTime))
        {
            m_aVisibleGodrays[i].iVisible = 0;
        }
        else
        {
            m_aVisibleGodrays[i].pGodray->uiFrameLastVisible = m_uiFrame;
            m_aVisibleGodrays[i] = m_aVisibleGodrays[--m_uiNumVisibleGodrays];
            --i;
        }
    }

    if (m_uiNumVisibleGodrays < m_uiMaxVisibleGodrays && m_fTime > m_fTimeLastVisibleCheck + 2.0f)
    {
        Godray* pGodray = ChooseNewGodray();
        if (pGodray)
        {
            VisibleGodray* pVisible = CreateVisibleGodray(pGodray);
            pVisible->iVisible = 1;
            AnimateVisibleGodray(pVisible, m_fTime, fDeltaTime);
        }
        m_fTimeLastVisibleCheck = m_fTime;
    }

    if (m_uiNumVisibleGodrays)
    {
        const RedColorValue& color = RedLight::GetGlobalDirectionalLight(0)->m_color;
        RedColor c;
        c.b = (unsigned char)(int)(color.b * 255.0f);
        c.g = (unsigned char)(int)(color.g * 255.0f);
        c.r = (unsigned char)(int)(color.r * 255.0f);
        c.a = (unsigned char)(int)(color.a * 255.0f);
        m_color = c;
    }
}

void GodrayManager::Render(int value)
{
    if (!m_uiNumVisibleGodrays)
    {
        return;
    }

    const RedCamera* pCamera = RedRenderer::GetCamera();
    float fNear, fFar, fWidth, fHeight;
    pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
    const PblVector3& vFront = pCamera->GetMatrix().GetZAxis();
    const PblVector3& vPos = pCamera->GetMatrix().GetTranslation();

    const float fViewDot =
        -(vFront.y * m_vLengthDir.y + m_vLengthDir.x * vFront.x + vFront.z * m_vLengthDir.z);
    m_bTowardCamera = fViewDot < 0.0f;
    m_fNearDist = fNear - (vFront.y * vPos.y + vPos.x * vFront.x + vPos.z * vFront.z);

    bool bAnyVisible = false;
    for (unsigned int i = 0; i < m_uiNumVisibleGodrays; ++i)
    {
        m_aVisibleGodrays[i].fAlpha = m_aVisibleGodrays[i].fAlphaAnimated;
        if (ClipVisibleGodray(&m_aVisibleGodrays[i]))
        {
            bAnyVisible = true;
            ++m_aVisibleGodrays[i].iVisible;
        }
    }
    if (!bAnyVisible)
    {
        return;
    }

    m_vWidthDir = Normalize(CrossProduct(m_vLengthDir, vFront));

    const PblVector3 vNormal = CrossProduct(m_vWidthDir, m_vLengthDir);
    const float fViewDot2 = fViewDot * fViewDot;
    const float fSideFactor = 1.0f - fViewDot2 * fViewDot2;
    for (unsigned int i = 0; i < m_uiNumVisibleGodrays; ++i)
    {
        const float fSide = (vPos.x - m_aVisibleGodrays[i].vStartPosClipped.x) * vNormal.x +
                            (vPos.y - m_aVisibleGodrays[i].vStartPosClipped.y) * vNormal.y +
                            (vPos.z - m_aVisibleGodrays[i].vStartPosClipped.z) * vNormal.z;
        float fFade = 1.0f;
        if (fSide <= 0.0f)
        {
            fFade = 0.0f;
        }
        else if (fSide < m_aVisibleGodrays[i].pGodray->fRadius)
        {
            fFade = fSide / m_aVisibleGodrays[i].pGodray->fRadius;
        }
        m_aVisibleGodrays[i].fAlpha = fFade * fSideFactor * m_aVisibleGodrays[i].fAlpha;
    }

    m_fTexOffsetAngle = (float)atan2((double)-vFront.x, (double)-vFront.z);
    m_fTexOffsetW -= (float)(int)m_fTexOffsetW;
    m_fTexOffsetL -= (float)(int)m_fTexOffsetL;
    PlatformRender((unsigned int)value);
}

bool GodrayManager::ClipVisibleGodray(VisibleGodray* pVisible) const
{
    const float* vCamPos = RedRenderer::GetCamera()->GetMatrix().m[3];
    const float* vFront = RedRenderer::GetCamera()->GetMatrix().m[2];
    const Godray* pGodray = pVisible->pGodray;
    const PblVector3& vStart = pGodray->vStartPos;
    const PblVector3& vEnd = pGodray->vEndPos;
    float fDist2;

    if (m_bTowardCamera)
    {
        const float fStartDot = -(vStart.x * vFront[0] + vStart.y * vFront[1] + vStart.z * vFront[2]);
        if (m_fNearDist > fStartDot)
        {
            pVisible->fAlpha = 0.0f;
            return false;
        }
        const float fDX = vEnd.x - vCamPos[0];
        const float fDY = vEnd.y - vCamPos[1];
        const float fDZ = vEnd.z - vCamPos[2];
        fDist2 = fDY * fDY + fDX * fDX + fDZ * fDZ;
        if (fDist2 > m_fMaxViewRadius * m_fMaxViewRadius)
        {
            pVisible->fAlpha = 0.0f;
            return false;
        }
        pVisible->vStartPosClipped = vStart;
        const float fEndDot = -(vFront[0] * vEnd.x + vEnd.y * vFront[1] + vEnd.z * vFront[2]);
        if (m_fNearDist > fEndDot)
        {
            const float fT = (fStartDot - m_fNearDist) / (fStartDot - fEndDot);
            pVisible->vEndPosClipped = PblVector3((vEnd.x - vStart.x) * fT + vStart.x,
                                                  (vEnd.y - vStart.y) * fT + vStart.y,
                                                  (vEnd.z - vStart.z) * fT + vStart.z);
            pVisible->fLengthClipped = pGodray->fLength * fT;
        }
        else
        {
            pVisible->vEndPosClipped = vEnd;
            pVisible->fLengthClipped = pGodray->fLength;
        }
        pVisible->bStartClipped = false;
    }
    else
    {
        const float fEndDot = -(vEnd.x * vFront[0] + vEnd.y * vFront[1] + vEnd.z * vFront[2]);
        if (m_fNearDist > fEndDot)
        {
            pVisible->fAlpha = 0.0f;
            return false;
        }
        const float fDX = vStart.x - vCamPos[0];
        const float fDY = vStart.y - vCamPos[1];
        const float fDZ = vStart.z - vCamPos[2];
        fDist2 = fDY * fDY + fDX * fDX + fDZ * fDZ;
        if (fDist2 > m_fMaxViewRadius * m_fMaxViewRadius)
        {
            pVisible->fAlpha = 0.0f;
            return false;
        }
        pVisible->vEndPosClipped = vEnd;
        const float fStartDot = -(vFront[0] * vStart.x + vStart.y * vFront[1] + vStart.z * vFront[2]);
        if (m_fNearDist > fStartDot)
        {
            const float fT = (fStartDot - m_fNearDist) / (fStartDot - fEndDot);
            pVisible->vStartPosClipped = PblVector3((vEnd.x - vStart.x) * fT + vStart.x,
                                                    (vEnd.y - vStart.y) * fT + vStart.y,
                                                    (vEnd.z - vStart.z) * fT + vStart.z);
            pVisible->bStartClipped = true;
            pVisible->fLengthClipped = (1.0f - fT) * pGodray->fLength;
        }
        else
        {
            pVisible->vStartPosClipped = vStart;
            pVisible->fLengthClipped = pGodray->fLength;
            pVisible->bStartClipped = false;
        }
    }

    const float fFade2 = m_fFadeViewRadius * m_fFadeViewRadius;
    if (fDist2 > fFade2)
    {
        const float fMax2 = m_fMaxViewRadius * m_fMaxViewRadius;
        pVisible->fAlpha = (fMax2 - fDist2) / (fMax2 - fFade2) * pVisible->fAlpha;
    }
    return true;
}

bool GodrayManager::AnimateVisibleGodray(VisibleGodray* pVisible, float fTime, float fDeltaTime)
{
    const float fAge = fTime - pVisible->fTime0;
    if (fAge < 1.0f)
    {
        pVisible->fAlphaAnimated = fAge / 1.0f;
    }

    for (unsigned int i = 0; i < pVisible->uiNumRays; ++i)
    {
        VisibleGodray::Ray& ray = pVisible->aRays[i];
        float fT = (fTime - ray.fTime0) / ray.fLifeTime;
        if (fT >= 1.0f)
        {
            CreateRay(pVisible, i);
            fT = 0.0f;
        }
        float fAlpha;
        if (fT < 0.4f)
        {
            fAlpha = fT * 2.5f;
        }
        else if (fT > 0.6f)
        {
            fAlpha = (1.0f - fT) * 2.5f;
        }
        else
        {
            fAlpha = 1.0f;
        }
        ray.fAlpha = ray.fAlpha0 * fAlpha;
        ray.fRadius = ((1.0f - fAlpha) * 0.5f + fAlpha) * ray.fRadius0;
        ray.fTexOffsetL0 += (m_Rand.GetFloat() * 2.0f - 1.0f) * (m_fTextureRandomWalkSpeed * fDeltaTime);
        ray.fTexOffsetW0 += (m_Rand.GetFloat() * 2.0f - 1.0f) * (m_fTextureRandomWalkSpeed * fDeltaTime);
    }
    return true;
}

bool GodrayManager::UpdateVisibleGodray(VisibleGodray* pVisible)
{
    AnimateVisibleGodray(pVisible, m_fTime, 0.0f);
    return true;
}

GodrayManager::Godray* GodrayManager::ChooseNewGodray()
{
    if (m_uiNumVisibleGodrays == m_uiNumGodrays)
    {
        return 0;
    }

    Godray* pPrev = 0;
    const int iNumCameras = CameraManager::Instance()->GetNumCameras();
    unsigned int uiBestScore = 0;
    Godray* pBest = 0;
    for (Godray* pGodray = m_pFirstAllocatedGodray; pGodray; pPrev = pGodray, pGodray = pGodray->pNext)
    {
        if (pGodray->uiFrameLastVisible == 0)
        {
            continue;
        }

        if (pGodray->fLength < 0.0f)
        {
            const float fMaxLength = m_fMaxGodrayLength;
            const PblVector3& vDir = m_vLengthDir;
            CollisionObject* pHitObject;
            float fLength = CollisionManager::RayHit(pGodray->vStartPos, vDir, fMaxLength,
                                                     pHitObject, 0, 0, 0, 0x80, false) *
                            fMaxLength;
            if (fLength <= 0.0f)
            {
                DeleteGodray(pGodray, pPrev);
                continue;
            }
            if (fLength > fMaxLength)
            {
                fLength = fMaxLength;
            }
            pGodray->fLength = fLength;
            pGodray->vEndPos = pGodray->vStartPos + vDir * fLength;
        }

        unsigned int uiScore = m_uiFrame - pGodray->uiFrameLastVisible;
        if (uiScore < uiBestScore)
        {
            continue;
        }

        for (int iCam = 0; iCam < iNumCameras; ++iCam)
        {
            RedCamera* pCamera = CameraManager::Instance()->GetCamera(iCam);
            float fNear, fFar, fWidth, fHeight;
            pCamera->GetFrustum(fNear, fFar, fWidth, fHeight);
            const float* vFront = pCamera->GetMatrix().m[2];
            const float* vPos = pCamera->GetMatrix().m[3];
            const float fNearDist = fNear - (vFront[0] * vPos[0] + vFront[1] * vPos[1] + vFront[2] * vPos[2]);
            const PblVector3& vStart = pGodray->vStartPos;
            const PblVector3& vEnd = pGodray->vEndPos;

            float fDot;
            if (-(m_vLengthDir.y * vFront[1] + m_vLengthDir.x * vFront[0] + m_vLengthDir.z * vFront[2]) < 0.0f)
            {
                const float fDX = vEnd.x - vPos[0];
                const float fDY = vEnd.y - vPos[1];
                const float fDZ = vEnd.z - vPos[2];
                if (fDX * fDX + fDY * fDY + fDZ * fDZ > m_fMaxViewRadius * m_fMaxViewRadius)
                {
                    continue;
                }
                fDot = vStart.x * vFront[0] + vStart.y * vFront[1] + vStart.z * vFront[2];
            }
            else
            {
                const float fDX = vStart.x - vPos[0];
                const float fDY = vStart.y - vPos[1];
                const float fDZ = vStart.z - vPos[2];
                if (fDX * fDX + fDY * fDY + fDZ * fDZ > m_fMaxViewRadius * m_fMaxViewRadius)
                {
                    continue;
                }
                fDot = vEnd.x * vFront[0] + vEnd.y * vFront[1] + vEnd.z * vFront[2];
            }
            if (fNearDist > -fDot)
            {
                continue;
            }

            const PblVector3 vCenter = (vStart + vEnd) * 0.5f;
            if (pCamera->ClassifySphere(vCenter, pGodray->fLength * 0.5f, -1.0f) == RedCamera::VISIBILITY_NONE)
            {
                continue;
            }

            if (uiScore > 1800)
            {
                uiScore = 1800;
            }
            for (unsigned int i = 0; i < m_uiNumVisibleGodrays; ++i)
            {
                const PblVector3& vOther = m_aVisibleGodrays[i].pGodray->vStartPos;
                const float fDX = vOther.x - vStart.x;
                const float fDY = vOther.y - vStart.y;
                const float fDZ = vOther.z - vStart.z;
                const float fDist2 = fDY * fDY + fDX * fDX + fDZ * fDZ;
                if (fDist2 < 400.0f)
                {
                    uiScore = (unsigned int)((1.0f - fDist2 * 0.0025f) * (float)uiScore);
                }
            }
            if (uiScore > uiBestScore)
            {
                uiBestScore = uiScore;
                pBest = pGodray;
            }
            break;
        }
    }
    return pBest;
}

GodrayManager::VisibleGodray* GodrayManager::CreateVisibleGodray(Godray* pGodray)
{
    VisibleGodray* pVisible = &m_aVisibleGodrays[m_uiNumVisibleGodrays++];
    pGodray->uiFrameLastVisible = 0;
    pVisible->pGodray = pGodray;
    pVisible->fTime0 = m_fTime;

    unsigned int uiMaxRays;
    if (pGodray->fRadius > m_fRadiusForMaxRays)
    {
        uiMaxRays = m_uiMaxRaysPerGodray;
    }
    else
    {
        uiMaxRays = (unsigned int)((float)(m_uiMaxRaysPerGodray - m_uiMinRaysPerGodray) *
                                       (pGodray->fRadius / m_fRadiusForMaxRays) +
                                   (float)m_uiMinRaysPerGodray);
    }
    pVisible->uiNumRays = (unsigned int)(((float)(uiMaxRays - m_uiMinRaysPerGodray) + 0.99f) * m_Rand.GetFloat() +
                                         (float)m_uiMinRaysPerGodray);

    for (unsigned int i = 0; i < pVisible->uiNumRays; ++i)
    {
        CreateRay(pVisible, i);
        pVisible->aRays[i].fTime0 -= m_Rand.GetFloat() * pVisible->aRays[i].fLifeTime * 0.7f;
    }
    return pVisible;
}

void GodrayManager::CreateRay(VisibleGodray* pVisible, unsigned int uiRay)
{
    VisibleGodray::Ray& ray = pVisible->aRays[uiRay];

    ray.fTime0 = m_fTime;
    ray.fLifeTime = pVisible->pGodray->fLifetimeMin +
                    (pVisible->pGodray->fLifetimeMax - pVisible->pGodray->fLifetimeMin) * m_Rand.GetFloat();

    const float r = m_Rand.GetFloat();
    const float fDist = (1.0f - r * r) * (pVisible->pGodray->fRadius - ray.fRadius);
    const float fAngle = m_Rand.GetFloat() * (PblMath::fPi * 2.0f);
    ray.fPosX = PblMath::Cos(fAngle) * fDist;
    ray.fPosZ = PblMath::Sin(fAngle) * fDist;

    ray.fRadius0 = (pVisible->pGodray->fRadius * 0.5f - 0.1f) * m_Rand.GetFloat() + 0.1f;
    ray.fAlpha0 = pVisible->pGodray->fAlphaMin +
                  (pVisible->pGodray->fAlphaMax - pVisible->pGodray->fAlphaMin) * m_Rand.GetFloat();
    ray.fTexOffsetL0 = m_Rand.GetFloat();
    ray.fTexOffsetW0 = m_Rand.GetFloat();
    ray.fRadius = 0.0f;
    ray.fAlpha = 0.0f;
}

GodrayClass::GodrayClass(unsigned int uHash)
    : EntityClass(uHash)
    , FLEffectClass()
{
    m_fRadius = 1.0f;
    m_fLifetimeMin = 2.0f;
    m_fLifetimeMax = 5.0f;
    m_fAlphaMin = 0.5f;
    m_fAlphaMax = 1.0f;
    m_color = RedColor::WHITE;
    mNumGodRays = 1;
    mSpreadRadius = 0.0f;
}

GodrayClass::GodrayClass(PblConfig& config)
    : EntityClass(config.m_uiNameHash)
    , FLEffectClass()
{
    m_fLifetimeMin = 2.0f;
    m_fLifetimeMax = 5.0f;
    m_fRadius = 1.0f;
    m_fAlphaMin = 0.5f;
    m_fAlphaMax = 1.0f;
    m_color = RedColor::WHITE;
    mNumGodRays = 1;
    mSpreadRadius = 0.0f;
    ReadConfig(config);
}

EntityClass* GodrayClass::Derive(unsigned int uHash)
{
    return new GodrayClass(uHash);
}

FLEffectObject* GodrayClass::BuildEffect()
{
    GodrayDesc desc;
    desc.fLifetimeMin = m_fLifetimeMin;
    desc.fLifetimeMax = m_fLifetimeMax;
    desc.fRadius = m_fRadius;
    desc.fAlphaMin = m_fAlphaMin;
    desc.fAlphaMax = m_fAlphaMax;
    desc.color = m_color;
    unsigned int hGodray = GodrayManager::s_pInstance->AddGodray(desc, PblVector3(0.0f, 0.0f, 0.0f));
    return new GodrayEffectObject(hGodray);
}

Entity* GodrayClass::Build(const EntityDesc& desc)
{
    for (int i = 0; i < mNumGodRays; ++i)
    {
        GodrayDesc godrayDesc;
        godrayDesc.fLifetimeMin = m_fLifetimeMin;
        godrayDesc.fLifetimeMax = m_fLifetimeMax;
        godrayDesc.fRadius = m_fRadius;
        godrayDesc.fAlphaMin = m_fAlphaMin;
        godrayDesc.fAlphaMax = m_fAlphaMax;
        godrayDesc.color = m_color;

        const PblVector3 vOffset(PblRandom::_Global.GetFloat() - 0.5f, PblRandom::_Global.GetFloat() - 0.5f,
                                 PblRandom::_Global.GetFloat() - 0.5f);
        GodrayManager::s_pInstance->AddGodray(godrayDesc, vOffset * (mSpreadRadius * 2.0f) + desc.mMatrix.GetTranslation());
    }
    return 0;
}

void GodrayClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x3D7E6258u:
    {
        unsigned int r = 255, g = 255, b = 255, a = 255;
        if (sscanf(pszValue, "%u %u %u %u", &r, &g, &b, &a) >= 3)
        {
            RedColor color;
            color.b = (unsigned char)b;
            color.g = (unsigned char)g;
            color.r = (unsigned char)r;
            color.a = (unsigned char)a;
            m_color = color;
        }
        break;
    }
    case 0x0DBA4CB3u:
        sscanf(pszValue, "%f", &m_fRadius);
        break;
    case 0x7DB59929u:
        sscanf(pszValue, "%f", &m_fAlphaMin);
        break;
    case 0x9D399B92u:
        sscanf(pszValue, "%f", &m_fLifetimeMax);
        break;
    case 0x82A0379Cu:
        sscanf(pszValue, "%f", &mSpreadRadius);
        break;
    case 0xB1E439AFu:
        sscanf(pszValue, "%f", &m_fAlphaMax);
        break;
    case 0xBD9397ECu:
        sscanf(pszValue, "%f", &m_fLifetimeMin);
        break;
    case 0xF357466Au:
        sscanf(pszValue, "%i", &mNumGodRays);
        break;
    default:
        EntityClass::SetProperty(uProperty, pszValue);
        break;
    }
}

namespace
{

inline unsigned char ClampColorComponent(float f)
{
    if (f < 0.0f)
    {
        f = 0.0f;
    }
    else if (f > 255.0f)
    {
        f = 255.0f;
    }
    return (unsigned char)(int)f;
}
}

void GodrayClass::ReadConfig(PblConfig& config)
{
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x3D7E6258u:
        {
            RedColor color;
            color.r = ClampColorComponent(data.GetFloatArg(0));
            color.g = ClampColorComponent(data.GetFloatArg(1));
            color.b = ClampColorComponent(data.GetFloatArg(2));
            if (data.GetNumArgs() > 3)
            {
                color.a = ClampColorComponent(data.GetFloatArg(3));
            }
            else
            {
                color.a = 0xFF;
            }
            m_color = color;
            break;
        }
        case 0x0DBA4CB3u:
            m_fRadius = data.GetFloatArg(0);
            break;
        case 0x7DB59929u:
            m_fAlphaMin = data.GetFloatArg(0);
            break;
        case 0x9D399B92u:
            m_fLifetimeMax = data.GetFloatArg(0);
            break;
        case 0xB1E439AFu:
            m_fAlphaMax = data.GetFloatArg(0);
            break;
        case 0xBD9397ECu:
            m_fLifetimeMin = data.GetFloatArg(0);
            break;
        }
    }
}
