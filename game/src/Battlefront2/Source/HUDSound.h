#pragma once

#include <stddef.h>

#include "HUDItem.h"
#include "HUDEvent.h"
#include "GameSound.h"

namespace HUD
{

class Sound : public HUD::Item
{
public:
    Sound(const char* const pName, Factory::ItemCallback pCallback, void* const pUserData);
    virtual ~Sound();

    virtual bool SetProperty(const unsigned int uHashID, const void* pValue);
    virtual bool GetProperty(const unsigned int uHashID, void* pValue);
    virtual const char* PropertyTranslateEnum(const unsigned int uHashID, const unsigned int uValue);

protected:
    virtual void PostReadSetup();
    virtual void WriteData(HUD::File& file, unsigned int uTabs);

    bool ReadData(PblConfig& config, PblConfig::Data& data);

public:
    static PblListSingle sList;

    static void DestroyAll();

    EventHandler mEventTrigger;
    EventHandler mEventStop;
    PblListSingle::Node mSoundNode;
    GameSoundControllable mSoundControl;
    GameSound mSound;
    char* mSoundID;

    class Factory : public HUD::Item::Factory
    {
    public:
        Factory();

        virtual HUD::Item* CreateItem(const char* const pName, ItemCallback pCallback,
                                      void* const pUserData);
    };
};
}

inline HUD::Sound::Factory::Factory()
    : HUD::Item::Factory(0x0E0D9594u  )
{
    mName = "Sound";
}
