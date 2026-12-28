#include "HUDElementBarBitmap.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"
#include "RedEngineFL/Interface/RedGroupElement.h"
#include <math.h>

static const unsigned int kScaleSize = 0xf5b1a000  ;
static const unsigned int kScaleTexture = 0x79b5f340  ;
static const unsigned int kFlashyScale = 0xf5989fb2  ;
static const unsigned int kFlashyIncFadeOutTime = 0x2b76908f  ;
static const unsigned int kFlashyDecFadeOutTime = 0x2deba703  ;

HUD::ElementBarBitmap::Factory::Factory()
{
    mHashID = 0x3BD46D91u  ;
    mName = "BarBitmap";

    mScaleSize.Init("ScaleSize", mProperties, Property::type_Bool);
    mScaleTexture.Init("ScaleTexture", mProperties, Property::type_Bool);
    mFlashyScale.Init("FlashyScale", mProperties, Property::type_Float);
    mFlashyIncFadeOutTime.Init("FlashIncFadeOutTime", mProperties, Property::type_Float);
    mFlashyDecFadeOutTime.Init("FlashDecFadeOutTime", mProperties, Property::type_Float);

    Setup(this);
}

HUD::Item* HUD::ElementBarBitmap::Factory::CreateItem(const char* const pName, ItemCallback pCallback,
                                                       void* const pUserData)
{
    HUD::Item* pItem = new ElementBarBitmap(pName, pCallback, pUserData);
    if (pItem)
    {
        return pItem->SetFactory(this);
    }
    return 0;
}

HUD::Item* HUD::ElementBitmap::Factory::CreateItem(const char* const pName, ItemCallback pCallback,
                                                    void* const pUserData)
{
    HUD::Item* pItem = new ElementBitmap(pName, pCallback, pUserData);
    if (pItem)
    {
        return pItem->SetFactory(this);
    }
    return 0;
}

void* HUD::ElementBitmap::GetParent()
{
    return this;
}

HUD::ElementBarBitmap::ElementBarBitmap(const char* const pName, HUD::Item::Factory::ItemCallback pCallback,
                                        void* const pUserData)
    : HUD::ElementBitmap(pName, pCallback, pUserData),
      mFlashyScale(0.2f),
      mFlashyIncFadeOutTime(0.0f),
      mFlashyDecFadeOutTime(0.0f),
      mBarWidth(1.0f),
      mBarU1(1.0f)
{
    mScaleTex = true;
    mScaleSize = true;
    mIncreasedValue = false;
    mInitialValueSet = false;

    mFlashyBit.SetWriteEnabled(false);
    mFlashyBit.SetDynamicallyAllocated(false);
    mFlashyBit.SetTexture(0xDE020766u  );
    mFlashyBit.SetColor(RedColor::WHITE);
    mFlashyBit.mFader.SetPhaseTime(HUD::Envelope::phase_Hold, 0.0f);
    mFlashyBit.mFader.SetPhaseTime(HUD::Envelope::phase_Sustain, 0.0f);
    mEventDisable.Init(EventDisable, this);
}

void HUD::ElementBarBitmap::PostReadSetup()
{
    HUD::ElementBitmapBase::PostReadSetup();
    HUD::ElementBar::PostReadSetup();

    RedBitmapElement* pBitmap = (RedBitmapElement*)mElement;
    float fLeft, fTop, fRight, fBottom;
    pBitmap->GetRect(fLeft, fTop, fRight, fBottom);
    mBarWidth = fRight - fLeft;
    pBitmap->GetTexCoords(fLeft, fTop, mBarU1, fBottom);
    RefreshFlashyBit();
}

void HUD::ElementBarBitmap::RefreshFlashyBit()
{
    RedGroupElement* pGroup = RedBitmapElement::GetGroup();
    RedGroupElement* pFlashyGroup = mFlashyBit.GetGroup();
    if (pGroup != pFlashyGroup)
    {
        if (pFlashyGroup)
        {
            pFlashyGroup->RemoveElement(&mFlashyBit);
        }
        if (pGroup)
        {
            pGroup->AddElement(&mFlashyBit);
        }
    }
    mFlashyBit.RedBitmapElement::SetMatrix(m_mLocal);
    mFlashyBit.mAlpha = mAlpha;
    const unsigned char uZOrder = m_zorder;
    mFlashyBit.SetZOrder(uZOrder ? uZOrder - 1 : 0);
    mFlashyBit.SetBlendMode(GetBlendMode());
    mFlashyBit.mFader.SetPhaseTime(HUD::Envelope::phase_Release,
                                   mIncreasedValue ? mFlashyIncFadeOutTime : mFlashyDecFadeOutTime);
    const RedTexture* pTexture = GetTexture();
    if (pTexture)
    {
        mFlashyBit.SetTexture(pTexture->GetName());
    }
}

bool HUD::ElementBarBitmap::ReadData(PblConfig& config, PblConfig::Data& data)
{
    switch (data.GetId())
    {
    case kFlashyDecFadeOutTime:
        mFlashyDecFadeOutTime = data.GetFloatArg(0);
        return true;
    case kFlashyIncFadeOutTime:
        mFlashyIncFadeOutTime = data.GetFloatArg(0);
        return true;
    case kScaleTexture:
        mScaleTex = data.GetBoolArg(0);
        return true;
    case kFlashyScale:
        mFlashyScale = data.GetFloatArg(0);
        return true;
    case kScaleSize:
        mScaleSize = data.GetBoolArg(0);
        return true;
    }
    return HUD::ElementBar::ReadData(config, data) || HUD::ElementBitmapBase::ReadData(config, data);
}

void HUD::ElementBarBitmap::Update(const float fElapsed)
{
    HUD::Element::Update(fElapsed);
    if (!mFlashyBit.RedInterfaceElement::IsEnabled() || mIncreasedValue)
    {
        return;
    }

    float fLeft, fTop, fRight, fBottom;
    RedBitmapElement::GetRect(fLeft, fTop, fRight, fBottom);
    float fFlashyLeft, fFlashyTop, fFlashyRight, fFlashyBottom;
    mFlashyBit.RedBitmapElement::GetRect(fFlashyLeft, fFlashyTop, fFlashyRight, fFlashyBottom);

    float fFade;
    if (mFlashyBit.mFader.GetPhase() == HUD::Envelope::phase_Release)
    {
        fFade = mFlashyBit.mFader.GetElapsed();
    }
    else
    {
        fFade = 0.0f;
    }
    const float fT = fFade < 0.0f ? 0.0f : (fFade > 1.0f ? 1.0f : fFade);

    mFlashyBit.RedBitmapElement::SetRect(
        fFlashyLeft, fFlashyBottom - ((fBottom - fTop) * (1.0f - fT) + mFlashyScale * fT), fFlashyRight,
        fFlashyBottom);

    RedBitmapElement::GetTexCoords(fLeft, fTop, fRight, fBottom);
    mFlashyBit.RedBitmapElement::GetTexCoords(fFlashyLeft, fFlashyTop, fFlashyRight, fFlashyBottom);
    mFlashyBit.SetTexCoords(fFlashyLeft,
                            fFlashyBottom - ((fBottom - fTop) * (1.0f - fT) + mFlashyScale * fT),
                            fFlashyRight, fFlashyBottom, false);
}

void HUD::ElementBarBitmap::EventDisable(const HUD::Event& event, void* const pData)
{
    ((ElementBarBitmap*)pData)->mInitialValueSet = false;
    HUD::Element::EventDisable(event, pData);
}

bool HUD::ElementBarBitmap::SetProperty(const unsigned int uHashID, const void* const pValue)
{
    switch (uHashID)
    {
    case kFlashyIncFadeOutTime: mFlashyIncFadeOutTime = *(const float*)pValue; return true;
    case kFlashyDecFadeOutTime: mFlashyDecFadeOutTime = *(const float*)pValue; return true;
    case kFlashyScale: mFlashyScale = *(const float*)pValue; return true;
    case kScaleTexture:
        mScaleTex = *(const bool*)pValue;
        ((ElementBar*)this)->SetValue(mValue);
        return true;
    case kScaleSize:
        mScaleSize = *(const bool*)pValue;
        ((ElementBar*)this)->SetValue(mValue);
        return true;
    case 0x1ffad2e0u:   mBarU1 = ((const float*)pValue)[2]; break;
    case 0x967ad461u:   mBarWidth = *(const float*)pValue; break;
    }
    if (!ElementBitmapBase::SetProperty(uHashID, pValue) && !ElementBar::SetProperty(uHashID, pValue))
    {
        return false;
    }
    return true;
}

bool HUD::ElementBarBitmap::GetProperty(const unsigned int uHashID, void* const pValue)
{
    switch (uHashID)
    {
    case kFlashyIncFadeOutTime: *(float*)pValue = mFlashyIncFadeOutTime; return true;
    case kFlashyDecFadeOutTime: *(float*)pValue = mFlashyDecFadeOutTime; return true;
    case kFlashyScale: mFlashyScale = *(const float*)pValue; return true;
    case kScaleTexture: *(bool*)pValue = mScaleTex; return true;
    }
    if (uHashID == kScaleSize)
    {
        *(bool*)pValue = mScaleSize;
        return true;
    }
    if (!ElementBitmapBase::GetProperty(uHashID, pValue) && !ElementBar::GetProperty(uHashID, pValue))
    {
        return false;
    }
    return true;
}

void HUD::ElementBarBitmap::GetSize(float& rfWidth, float& rfHeight)
{
    ElementBitmapBase::GetSize(rfWidth, rfHeight);
    rfWidth = mBarWidth;
}

void HUD::ElementBarBitmap::WriteData(HUD::File& file, unsigned int uTabs)
{
    RedBitmapElement* const pBitmap = (RedBitmapElement*)mElement;
    float fX0, fY0, fX1, fY1;
    pBitmap->GetTexCoords(fX0, fY0, fX1, fY1);
    pBitmap->SetTexCoords(fX0, fY0, mBarU1, fY1, false);
    file.WriteProperty("ScaleSize", uTabs, (int)mScaleSize, 1);
    file.WriteProperty("ScaleTexture", uTabs, (int)mScaleTex, 1);
    file.WriteProperty("FlashyScale", uTabs, mFlashyScale, 0.2f);
    file.WriteProperty("FlashyIncFadeOutTime", uTabs, mFlashyIncFadeOutTime, 0.0f);
    file.WriteProperty("FlashyDecFadeOutTime", uTabs, mFlashyDecFadeOutTime, 0.0f);
    ElementBar::WriteData(file, uTabs);
    pBitmap->GetRect(fX0, fY0, fX1, fY1);
    pBitmap->SetRect(fX0, fY0, fX0 + mBarWidth, fY1);
    ElementBitmapBase::WriteData(file, uTabs);
    pBitmap->SetRect(fX0, fY0, fX1, fY1);
}

float HUD::ElementBarBitmap::SetValue(const float fValue)
{
    RedBitmapElement* pBitmap = (RedBitmapElement*)mElement;
    const float fOldValue = mValue;
    const float fNewValue = HUD::ElementBar::SetValue(fValue);

    if (fabsf(fOldValue - fNewValue) > 0.0001f)
    {
        float fU0, fV0, fU1, fV1;
        pBitmap->GetTexCoords(fU0, fV0, fU1, fV1);
        const float fScaledU1 = mScaleTex ? mBarU1 * fNewValue + fU0 : fU1;
        pBitmap->SetTexCoords(fU0, fV0, fScaledU1, fV1, false);

        if (mScaleSize)
        {
            float fPrevLeft, fPrevTop, fPrevRight, fPrevBottom;
            pBitmap->GetRect(fPrevLeft, fPrevTop, fPrevRight, fPrevBottom);
            float fTop = fPrevTop;
            float fBottom = fPrevBottom;
            const float fScaledRight = mBarWidth * fNewValue + fPrevLeft;
            pBitmap->SetRect(fPrevLeft, fTop, fScaledRight, fBottom);

            if (mFlashyBit.RedInterfaceElement::IsEnabled())
            {
                mFlashyBit.HUD::Element::Enable(false);
            }

            mIncreasedValue = fScaledRight > fPrevRight;
            if (mInitialValueSet &&
                ((mIncreasedValue && mFlashyIncFadeOutTime > 0.0001f) ||
                 (!mIncreasedValue && mFlashyDecFadeOutTime > 0.0001f)))
            {
                RefreshFlashyBit();
                if (mFlashyBit.GetTexture() == pBitmap->GetTexture())
                {
                    mFlashyBit.SetTexCoords(fScaledU1, fV0, fU1, fV1, false);
                }
                mFlashyBit.RedBitmapElement::SetRect(fScaledRight, fTop, fPrevRight, fBottom);
                mFlashyBit.HUD::Element::Enable(true);
            }
        }
        Changed();
    }

    mInitialValueSet = RedInterfaceElement::IsEnabled();
    return fNewValue;
}
