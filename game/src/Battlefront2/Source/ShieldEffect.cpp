#include "ShieldEffect.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "Battlefront2Lod.h"

MemoryPool ShieldEffect::sMemoryPool("ShieldEffect", sizeof(ShieldEffect));

ShieldEffectManager* ShieldEffectManager::s_pInstance;

void ShieldEffectManager::Create()
{
    s_pInstance = new ShieldEffectManager();
}

ShieldEffectManager::ShieldEffectManager()
    : FLEffect(0x337519B0u  , 3)
{
}

void ShieldEffectManager::Init()
{
    ShieldEffect::sMemoryPool.Setup(64, ShieldEffect::sMemoryPool.GetSize(),
                                    ShieldEffect::sMemoryPool.GetGrow());
}

void ShieldEffectManager::Destroy()
{
    if (s_pInstance)
    {
        delete s_pInstance;
    }
    s_pInstance = 0;
}

void ShieldEffectManager::Render(int)
{
}

ShieldEffectManager::~ShieldEffectManager()
{
    Cleanup();
}

void ShieldEffectManager::Cleanup()
{
    while (m_listClasses.GetCount())
    {
        ShieldEffectClass* pClass = m_listClasses.GetFirst()->_pObject;
        m_listClasses.Remove(&pClass->m_Node);
        delete pClass;
    }
}

void ShieldEffectManager::ReadConfig(PblConfig&)
{
}

FLEffectClass* ShieldEffectManager::BuildClass(PblConfig& config) const
{
    ShieldEffectClass* pClass = new ShieldEffectClass(config);
    const_cast<PblList<ShieldEffectClass>&>(m_listClasses).Add(&pClass->m_Node, pClass);
    return pClass;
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

inline void ReadColor(const PblConfig::Data& data, RedColor& color)
{
    if (data.GetNumArgs() >= 3)
    {
        color.r = ClampColorComponent(data.GetFloatArg(0));
        color.g = ClampColorComponent(data.GetFloatArg(1));
        color.b = ClampColorComponent(data.GetFloatArg(2));
    }
    if (data.GetNumArgs() >= 4)
    {
        color.a = ClampColorComponent(data.GetFloatArg(3));
    }
}
}

ShieldEffectClass::ShieldEffectClass(PblConfig& config)
{
    m_type = 0;
    m_uiTextureHash = 0;
    m_color = RedColor::WHITE;
    m_colorSpecular = RedColor::WHITE;
    m_fRadius = 1.0f;
    m_fHeight = 1.0f;
    m_fViewAngleFactor = 0.0f;
    m_fTurnOnTime = 1.0f;
    m_fTurnOffTime = 1.0f;
    m_fScrollRate = 1.0f;

    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x5127F14Du:
            if (data.GetStringArg(0)[0] == 'f')
            {
                m_type = 1;
            }
            break;
        case 0x3C6468F4u:
            m_uiTextureHash = PblHash(data.GetStringArg(0));
            break;
        case 0x3D7E6258u:
            ReadColor(data, m_color);
            break;
        case 0x01E4AAF7u:
            ReadColor(data, m_colorSpecular);
            break;
        case 0x0DBA4CB3u:
            m_fRadius = data.GetFloatArg(0);
            break;
        case 0xD5BDBB42u:
            m_fHeight = data.GetFloatArg(0);
            break;
        case 0xB28AF6F4u:
            m_fViewAngleFactor = data.GetFloatArg(0);
            break;
        case 0x08AAB3AAu:
            m_fTurnOnTime = data.GetFloatArg(0);
            break;
        case 0xC8A9E3C6u:
            m_fTurnOffTime = data.GetFloatArg(0);
            break;
        case 0xD8BB237Eu:
            m_fScrollRate = data.GetFloatArg(0);
            break;
        }
    }

    PlatformInit();
}

ShieldEffectClass::~ShieldEffectClass()
{
    PlatformCleanup();
}

class FambaaShieldEffectLodData : public RedLodData
{
public:
    FambaaShieldEffectLodData()
    {
        _LodCost[0] = 1;
        _LodCost[1] = 1;
        _LodCost[2] = 1;
        _LodCost[3] = 0;
        _LodBitmask = 1;
        _LodClass = 3;
        mLowRezFlags = 3;
        mMaxDist = 500.0f;
    }
};

FambaaShieldEffectLodData fambaaShieldEffectLodData;

FLEffectObject* ShieldEffectClass::BuildEffect()
{
    return new ShieldEffect(this);
}

ShieldEffect::ShieldEffect(const ShieldEffectClass* pClass)
    : RedSceneObject(&fambaaShieldEffectLodData)
{
    m_uiAttachFlags |= UPDATE_REQUIRED;
    m_pClass = pClass;
    m_fScrollTimer = 0.0f;
    m_fTurnOnTimer = 0.0f;
    m_fTurnOnFactor = 0.0f;
    m_bTurnOn = true;
    m_bStopAndFinish = false;
    PlatformInit();
}

ShieldEffect::~ShieldEffect()
{
    PlatformCleanup();
}

bool ShieldEffect::IsEffectActive() const
{
    return _bActive;
}

const PblMatrix& ShieldEffect::GetBBoxMatrix() const
{
    return m_mWorldMatrix;
}

bool ShieldEffect::IsReflected() const
{
    return true;
}

void ShieldEffect::ActivateEffect()
{
    if (!_bActive)
    {
        SetRenderPos(m_mWorldMatrix.GetTranslation());
        SetRenderRadius(m_pClass->m_fRadius);
        Activate();
        FLEffectObject::ActivateEffect();
    }
}

void ShieldEffect::DeactivateEffect()
{
    if (_bActive)
    {
        Deactivate();
        FLEffectObject::DeactivateEffect();
    }
}

void ShieldEffect::StopAndFinish()
{
    TurnOff();
    m_bStopAndFinish = true;
}

void ShieldEffect::TurnOff()
{
    if (m_bTurnOn)
    {
        m_bTurnOn = false;
        m_fTurnOnTimer = 0.0f;
    }
}

void ShieldEffect::Render(unsigned char ucViewport, float, unsigned int uiFlags)
{
    InterpolateWorldMatrix();
    const PblMatrix* pMatrix = &m_mWorldMatrix;
    PblMatrix mScaled;
    if (m_pClass->m_type == 0)
    {
        float fScale;
        if (m_bTurnOn)
        {
            const float fPeak = 0.94f;

            static float s_fInvPeak = 1.0f / fPeak;

            static float s_fInvSettle = 1.0f / (1.0f - fPeak);
            if (m_fTurnOnFactor < fPeak)
            {
                fScale = m_fTurnOnFactor * 1.06f * s_fInvPeak;
            }
            else
            {
                fScale = (1.0f - m_fTurnOnFactor) * (1.06f - 1.0f) * s_fInvSettle + 1.0f;
            }
        }
        else
        {
            fScale = m_fTurnOnFactor;
        }
        mScaled = m_mWorldMatrix;
        if (fScale != 1.0f)
        {
            for (int r = 0; r < 3; r++)
            {
                mScaled[r] = mScaled[r] * fScale;
                mScaled.m[r][3] = 0.0f;
            }
        }
        pMatrix = &mScaled;
    }
    PlatformRender(*pMatrix, ucViewport, uiFlags);
}

bool ShieldEffect::Update(float fDeltaTime)
{
    m_fTurnOnTimer += fDeltaTime;
    m_fScrollTimer += fDeltaTime;
    if (m_bTurnOn)
    {
        if (m_fTurnOnTimer < m_pClass->m_fTurnOnTime)
        {
            m_fTurnOnFactor = m_fTurnOnTimer / m_pClass->m_fTurnOnTime;
        }
        else
        {
            m_fTurnOnFactor = 1.0f;
        }
    }
    else
    {
        if (m_fTurnOnTimer < m_pClass->m_fTurnOffTime)
        {
            m_fTurnOnFactor = 1.0f - m_fTurnOnTimer / m_pClass->m_fTurnOffTime;
        }
        else
        {
            if (m_bStopAndFinish)
            {
                return false;
            }
            m_fTurnOnFactor = 0.0f;
        }
    }
    return FLEffectObject::Update(fDeltaTime);
}

void ShieldEffect::UpdatedWorldMatrix()
{
    SetRenderPos(m_mWorldMatrix.GetTranslation());
}
