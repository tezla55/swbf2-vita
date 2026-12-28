#include "HUDBorderedBox.h"
#include "RedEngineFL/Graphics/PC/pcRedTexture.h"

HUD::Item::Factory::Type HUD::Element::GetType() const
{
    return Factory::type_Element;
}

bool HUD::Element::WriteEnabled() const
{
    return mWriteEnabled && !mGroupNode.IsAttached();
}

void HUD::ElementGroupBase::GetSize(float& fWidth, float& fHeight)
{
    fWidth = GetWidthPixelsFloat();
    fHeight = GetHeightPixelsFloat();
}

void* HUD::ElementGroup::GetParent()
{
    return this;
}

HUD::BorderedBox::Factory::Factory()
    : HUD::ElementGroupBase::Factory(0xB3A05A43u  )
{
    mName = "BorderedBox";
    mBorder.Init("Border", mProperties, Property::type_Vector2);
    mBackground.Init("Background", mProperties, Property::type_Texture);
}

HUD::Item* HUD::BorderedBox::Factory::CreateItem(const char* const pName, ItemCallback pCallback,
                                                 void* const pUserData)
{
    HUD::Item* pItem = new BorderedBox(pName, pCallback, pUserData);
    if (pItem)
    {
        return pItem->SetFactory(this);
    }
    return 0;
}

HUD::BorderedBox::BorderedBox(const char* const pName, Factory::ItemCallback pCallback,
                              void* const pUserData)
    : HUD::ElementGroup(pName, pCallback, pUserData),
      mTextureName(0),
      mBorderWidth(0.0f),
      mBorderHeight(0.0f),
      mTextureHash(0)
{
}

HUD::BorderedBox::~BorderedBox()
{
}

static const unsigned int kBorderHash = 0x1F523237u  ;
static const unsigned int kBackgroundHash = 0x4BABD89Du  ;

bool HUD::BorderedBox::ReadData(PblConfig& config, PblConfig::Data& data)
{
    const unsigned int uId = data.GetId();
    switch (uId)
    {
    case kBorderHash:
        SetBorder(data.GetFloatArg(0), data.GetFloatArg(1));
        return true;
    case kBackgroundHash:
        SetTexture(data.GetStringArg(0));
        return true;
    default:
        return ElementGroupBase::ReadData(config, data);
    }
}

void HUD::BorderedBox::SetTexture(const char* const pName)
{
    FreeName(&mTextureName);
    CopyName(&mTextureName, pName, 0);
    mTextureHash = PblHash(pName);
    SetupElements();
}

void HUD::BorderedBox::SetBorder(float fBorderWidth, float fBorderHeight)
{
    mBorderWidth = fBorderWidth;
    mBorderHeight = fBorderHeight;
    SetupElements();
}

void HUD::BorderedBox::PostReadSetup()
{
    ElementGroupBase::PostReadSetup();
    SetupElements();
}

void HUD::BorderedBox::SetupElements()
{
    if (!mTextureHash || !(mWidth > 0.0f) || !(mHeight > 0.0f) || !(mBorderWidth >= 0.0f) ||
        !(mBorderHeight >= 0.0f))
    {
        return;
    }

    RedGroupElement::RemoveElement(&mBorderElement);
    mBorderElement.SetTextureHash(mTextureHash);
    const RedTexture* pTexture = mBorderElement.GetTexture();
    if (!pTexture)
    {
        return;
    }

    const float fWidth = GetWidthPixelsFloat();
    const float fHeight = GetHeightPixelsFloat();
    const float fU = mBorderWidth / (float)pTexture->GetWidth();
    const float fV = mBorderHeight / (float)pTexture->GetHeight();
    mBorderElement.SetBorderRect(-mBorderWidth, -mBorderHeight, mBorderWidth + fWidth,
                                  mBorderHeight + fHeight, mBorderWidth, mBorderHeight);
    mBorderElement.SetBorderTexCoords(0.0f, 0.0f, 1.0f, 1.0f, fU, fV, 0);
    mBorderElement.SetPosition(0.0f, 0.0f);
    RedGroupElement::AddElement(&mBorderElement);
    mBorderElement.Enable(true);
}

bool HUD::BorderedBox::SetProperty(const unsigned int uHashID, const void* pValue)
{
    const unsigned int* words = (const unsigned int*)pValue;
    switch (uHashID)
    {
    case 0xEAE44D07u:
    {
        const bool accepted = ElementGroupBase::SetProperty(uHashID, pValue);
        if (accepted)
        {
            SetupElements();
        }
        return accepted;
    }
    case kBackgroundHash:
        mTextureHash = words[1];
        SetupElements();
        return true;
    case kBorderHash:
        SetBorder(*(const float*)&words[0], *(const float*)&words[1]);
        return true;
    }
    return ElementGroupBase::SetProperty(uHashID, pValue);
}

bool HUD::BorderedBox::GetProperty(const unsigned int uHashID, void* pValue)
{
    switch (uHashID)
    {
    case kBorderHash:
    {
        float* values = (float*)pValue;
        values[0] = mBorderWidth;
        values[1] = mBorderHeight;
        return true;
    }
    case kBackgroundHash:
        *(RedTexture**)pValue = RedTexture::Find(mTextureHash);
        return true;
    default:
        return ElementGroupBase::GetProperty(uHashID, pValue);
    }
}

void HUD::BorderedBox::WriteData(HUD::File& file, unsigned int uTabs)
{
    file.WriteProperty("Background", uTabs, mTextureName, "");
    file.WriteProperty("Border", uTabs, mBorderWidth, mBorderHeight, 0.0f, 0.0f);
    ElementGroupBase::WriteData(file, uTabs);
}
