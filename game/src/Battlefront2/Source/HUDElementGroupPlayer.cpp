#include "HUDElementGroupPlayer.h"

HUD::ElementGroupPlayer::Factory::Factory(unsigned int uHashID)
    : HUD::ElementGroupBase::Factory(uHashID)
{
    mName = "GroupPlayer";
    mEventPlayerIndex.Init("EventPlayerIndex", mProperties, Property::type_Event);
}

static const unsigned int kEventPlayerIndexHash = 0x3c80f682  ;

bool HUD::ElementGroupPlayer::SetProperty(const unsigned int uHashID, const void* pValue)
{
    if (uHashID != kEventPlayerIndexHash)
    {
        return ElementGroupBase::SetProperty(uHashID, pValue);
    }
    Item::SetEvent(*(const char* const*)pValue, mEventPlayerIndex);
    return true;
}

bool HUD::ElementGroupPlayer::GetProperty(const unsigned int uHashID, void* pValue)
{
    if (uHashID != kEventPlayerIndexHash)
    {
        return ElementGroupBase::GetProperty(uHashID, pValue);
    }
    *(const char**)pValue = mEventPlayerIndex.GetRegisteredClassName(false);
    return true;
}

bool HUD::ElementGroupPlayer::ReadData(PblConfig& config, PblConfig::Data& data)
{
    if (*(const unsigned int*)&data != kEventPlayerIndexHash)
    {
        return ElementGroupBase::ReadData(config, data);
    }
    Item::ReadEvent(data, mEventPlayerIndex);
    return true;
}

void HUD::ElementGroupPlayer::WriteData(HUD::File& file, unsigned int uTabs)
{
    file.WriteProperty("EventPlayerIndex", uTabs,
                       mEventPlayerIndex.GetRegisteredClassName(true), "");
    ElementGroupBase::WriteData(file, uTabs);
}

void HUD::ElementGroupPlayer::EventPlayerIndex(const HUD::Event& event, void* const pData)
{
    if (event.GetClass()->GetType() == EventClass::type_Int)
    {
        ElementGroupPlayer* pGroup = (ElementGroupPlayer*)pData;
        const int iPlayerIndex = event.GetData().intValue;
        if (iPlayerIndex != pGroup->mPlayerIndex)
        {
            pGroup->mPlayerIndex = iPlayerIndex;
            pGroup->PlayerIndexChanged();
        }
    }
}
