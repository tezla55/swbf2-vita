#pragma once

#include <stddef.h>
#include "HUDTransformNumberColor.h"

namespace HUD
{

class TransformNumberColorBlend : public HUD::TransformNumberColor
{
public:

    TransformNumberColorBlend(const char* const pName, Factory::ItemCallback pCallback, void* const pUserData);
    static void EventInput(const Event& event, void* const pData);
    static void EventBlend(const Event& event, void* const pData);
    static void EventAlpha(const Event& event, void* const pData);

    enum BlendMode
    {
        blendMode_Invalid  = 0,
        blendMode_Alpha    = 1,
        blendMode_Additive = 2
    };

    virtual ~TransformNumberColorBlend();

    bool ReadData(PblConfig& config, PblConfig::Data& data);

    void WriteData(HUD::File& file, unsigned int uTabs);

    static char* sBlendMode[2];

    class Factory : public HUD::Item::Factory
    {
    public:
        Factory();

        virtual HUD::Item* CreateItem(const char* const pName, ItemCallback pCallback,
                                      void* const pUserData);
    };

    EventHandler mEventBlend;
    EventHandler mEventAlpha;
    char mBlendColor[4];
    BlendMode mBlendMode;
    unsigned char mAlpha;
};
}

inline HUD::TransformNumberColorBlend::Factory::Factory()
    : HUD::Item::Factory(0xf3c47270u  )
{
    mName = "TransformNumberColorBlend";
}
