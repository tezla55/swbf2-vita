#pragma once

#include <stddef.h>
#include "HUDTransformNumberColor.h"
#include "PebbleFL/Common/PblVector.h"

namespace HUD
{

class TransformNumberVector3 : public HUD::TransformNumberType
{
public:

    TransformNumberVector3(const char* const pName, Factory::ItemCallback pCallback, void* const pUserData);

    static void EventInput(const HUD::Event& event, void* const pData);
    virtual ~TransformNumberVector3();

    class Factory : public HUD::Item::Factory
    {
    public:
        Factory();

        virtual HUD::Item* CreateItem(const char* const pName, ItemCallback pCallback,
                                      void* const pUserData);
    };

    struct NumberVector3
    {
        float number;
        PblVector3 vector3;
    };

    void Read(PblConfig& config, Factory::ItemCallback pCallback, void* const pUserData);

protected:

    PblVector3 CalculateOutputVector3(float fInput) const;

    bool ReadData(PblConfig& config, PblConfig::Data& data);
    void WriteData(HUD::File& file, unsigned int uTabs);

public:
    NumberVector3* mMapping;
    unsigned int mNumMappings;
};
}

inline HUD::TransformNumberVector3::Factory::Factory()
    : HUD::Item::Factory(0x2ef8f006u  )
{
    mName = "TransformNumberVector3";
}
