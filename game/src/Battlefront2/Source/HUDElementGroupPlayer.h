#pragma once

#include <stddef.h>

#include "HUDElementGroup.h"
#include "HUDEvent.h"

namespace HUD
{

class ElementGroupPlayer : public HUD::ElementGroupBase
{
public:

    class Factory : public HUD::ElementGroupBase::Factory
    {
    public:

        Factory(unsigned int uHashID);

        Property mEventPlayerIndex;
    };

    ElementGroupPlayer(RedGroupElement& group, const char* const pName,
                       Factory::ItemCallback pCallback, void* const pUserData)
        : HUD::ElementGroupBase(group, pName, pCallback, pUserData), mPlayerIndex(-1)
    {
        mEventPlayerIndex.Init(EventPlayerIndex, this);
    }

    virtual ~ElementGroupPlayer() { RemoveAllElements(); }

    bool SetProperty(const unsigned int, const void*);
    bool GetProperty(const unsigned int, void*);

    bool ReadData(PblConfig&, PblConfig::Data&);
    void WriteData(HUD::File&, unsigned int);

protected:

    static void EventPlayerIndex(const HUD::Event& event, void* const pData);

    virtual void PlayerIndexChanged();

public:

    int mPlayerIndex;
    EventHandler mEventPlayerIndex;
};
}
