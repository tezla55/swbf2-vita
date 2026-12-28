#include "HUDSound.h"

PblListSingle HUD::Sound::sList;

static const unsigned int kSoundHash = 0x0e0d9594  ;
static const unsigned int kEventTriggerHash = 0x4cb6be21  ;
static const unsigned int kEventStopHash = 0xc061c1e7  ;

bool HUD::Sound::SetProperty(const unsigned int, const void* const)
{
    return false;
}

bool HUD::Sound::GetProperty(const unsigned int, void* const)
{
    return false;
}

const char* HUD::Sound::PropertyTranslateEnum(const unsigned int, const unsigned int)
{
    return 0;
}

HUD::Sound::Sound(const char* const, Factory::ItemCallback, void* const)
    : HUD::Item(0, 0, 0)
    , mSoundID(0)
{
    sList.AddLast(&mSoundNode);
}

HUD::Sound::~Sound()
{
    HUD::FreeName(&mSoundID);
}

bool HUD::Sound::ReadData(PblConfig&, PblConfig::Data& data)
{
    switch (data.GetId())
    {
    case kSoundHash:
        HUD::FreeName(&mSoundID);
        HUD::CopyName(&mSoundID, data.GetStringArg(0), 0);
        mSound.SetID(data.GetStringArg(0), false, true);
        return true;
    case kEventTriggerHash:
        Item::ReadEvent(data, mEventTrigger);
        return true;
    case kEventStopHash:
        Item::ReadEvent(data, mEventStop);
        return true;
    }
    return false;
}

void HUD::Sound::PostReadSetup()
{
}

void HUD::Sound::WriteData(HUD::File& file, unsigned int uTabs)
{
    file.WriteProperty("EventTrigger", uTabs, mEventTrigger.GetRegisteredClassName(true), "");
    file.WriteProperty("EventStop", uTabs, mEventStop.GetRegisteredClassName(true), "");
    file.WriteProperty("Sound", uTabs, mSoundID, "");
}

void HUD::Sound::DestroyAll()
{
    while (!sList.IsEmpty())
    {
        delete (Sound*)((char*)sList.mHead.mNext - offsetof(Sound, mSoundNode));
    }
}
