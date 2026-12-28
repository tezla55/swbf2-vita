#include "LensFlare.h"
#include "PebbleFL/Common/PblConfig.h"
#include "PebbleFL/Common/PblVector.h"

LensFlareEffect* LensFlareEffect::s_pInstance;

void LensFlareEffect::Create()
{
    if (!s_pInstance)
    {
        s_pInstance = new LensFlareEffect();
    }
}

void LensFlareEffect::Destroy()
{
    delete s_pInstance;
    s_pInstance = 0;
}

void LensFlareEffect::Init()
{
    PlatformInit();
}

void LensFlareEffect::Cleanup()
{
    PlatformCleanup();
    _List.Cleanup();
}

FLEffectClass* LensFlareEffect::BuildClass(PblConfig& config) const
{
    LensFlare* pFlare = new LensFlare;
    while (!config.IsDone())
    {
        PblConfig::Data data = config.ReadNextData();
        switch (data.GetId())
        {
        case 0x23a0d95cu:
            pFlare->SetSize(data.GetFloatArg(0));
            break;
        case 0x1612c34cu:
            pFlare->SetDrawDistance(data.GetFloatArg(0));
            break;
        case 0x3d7e6258u:
        {
            RedColor color;
            color.r = data.GetUint8Arg(0);
            color.g = data.GetUint8Arg(1);
            color.b = data.GetUint8Arg(2);
            color.a = data.GetNumArgs() > 3 ? data.GetUint8Arg(3) : 255;
            pFlare->SetColor(color);
            break;
        }
        case 0x934f4e0au:
        {
            const PblVector3 vPos(data.GetFloatArg(0), data.GetFloatArg(1), data.GetFloatArg(2));
            pFlare->SetPosition(vPos);
            break;
        }
        }
    }
    pFlare->ActivateEffect();
    return pFlare;
}

LensFlare::LensFlare(const LensFlare& that)
    : _fSize(that._fSize)
    , _color(that._color)
    , _fSquaredDrawDistance(that._fSquaredDrawDistance)
    , _uiHideInView(0)
{
}

void LensFlareEffect::LensFlareList::Cleanup()
{
    Clear();
}

void LensFlareEffect::LensFlareList::Add(LensFlare* pFlare)
{
    PblList<LensFlare>::Add(&pFlare->_Node, pFlare);
}

void LensFlareEffect::LensFlareList::Remove(LensFlare* pFlare)
{
    PblList<LensFlare>::Remove(&pFlare->_Node);
}

FLEffectObject* LensFlare::BuildEffect()
{
    LensFlare* pFlare = new LensFlare(*this);
    pFlare->ActivateEffect();
    return pFlare;
}

bool LensFlare::IsEffectActive() const
{
    return _Node.IsInList();
}

void LensFlare::ActivateEffect()
{
    if (!IsEffectActive())
    {
        LensFlareEffect::s_pInstance->_List.Add(this);
        FLEffectObject::ActivateEffect();
    }
}

void LensFlare::DeactivateEffect()
{
    if (IsEffectActive())
    {
        LensFlareEffect::s_pInstance->_List.Remove(this);
        FLEffectObject::DeactivateEffect();
    }
}

bool LensFlare::Update(float fDeltaTime)
{
    return FLEffectObject::Update(fDeltaTime) ? true : false;
}

void LensFlare::UpdatedWorldMatrix()
{
}
