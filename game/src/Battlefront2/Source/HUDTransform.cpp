#include "HUDTransform.h"

PblListSingle HUD::Transform::sList;

static const unsigned int kEventInputHash = 0xcce718ed  ;
static const unsigned int kEventOutputHash = 0x6903ed32  ;

bool HUD::Transform::SetProperty(const unsigned int, const void* const)
{
    return false;
}

bool HUD::Transform::GetProperty(const unsigned int, void* const)
{
    return false;
}

const char* HUD::Transform::PropertyTranslateEnum(const unsigned int, const unsigned int)
{
    return 0;
}

HUD::Transform::Transform(const char* const pName, Factory::ItemCallback pCallback,
                          void* const pUserData)
    : HUD::Item(pName, pCallback, pUserData)
{
    sList.AddFirst(&mTransformNode);
}

HUD::Transform::~Transform()
{
}

bool HUD::Transform::ReadData(PblConfig&, PblConfig::Data& data, EventClass::Type eOutputType)
{
    switch (data.GetId())
    {
    case kEventOutputHash:
        mEventClassOutput = Item::CreateEventA(data.GetStringArg(0), eOutputType);
        return true;
    case kEventInputHash:
        Item::ReadEvent(data, mEventInput);
        return true;
    }
    return false;
}

void HUD::Transform::PostReadSetup()
{
}

void HUD::Transform::WriteData(HUD::File& file, unsigned int uTabs)
{
    file.WriteProperty("EventInput", uTabs, mEventInput.GetRegisteredClassName(true), "");
    if (mEventClassOutput)
    {
        file.WriteProperty("EventOutput", uTabs, mEventClassOutput->GetName(), "");
    }
}

void HUD::Transform::DestroyAll()
{
    while (!sList.IsEmpty())
    {
        delete (Transform*)((char*)sList.mHead.mNext - offsetof(Transform, mTransformNode));
    }
}
