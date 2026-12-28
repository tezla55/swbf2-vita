#pragma once

#include <stddef.h>

#include "HUDElementBar.h"
#include "HUDElementBitmap.h"
#include "HUDElementGroup.h"

namespace HUD
{

class ElementBarSegmented : public HUD::ElementGroup, protected HUD::ElementBar
{
public:

    class Factory : public HUD::ElementGroup::Factory, protected HUD::ElementBar::Factory
    {
    public:

        Factory();

        virtual HUD::Item* CreateItem(const char* const pName, ItemCallback pCallback,
                                      void* const pUserData);

        Property mAngleStart;
        Property mAngleEnd;
        Property mNumSegments;
        Property mCircular;
    };

    class Segment : public HUD::ElementBitmap
    {
    public:
        Segment();

        virtual bool SetProperty(const unsigned int uHashID, const void* const pValue);

        void SetGroup(HUD::ElementBarSegmented* const pGroup) { mGroup = pGroup; }

        Segment& operator=(Segment& rhs)
        {
            HUD::ElementBitmap::operator=(rhs);
            mGroup = rhs.mGroup;
            return *this;
        }

        HUD::ElementBarSegmented* mGroup;
    };

    ElementBarSegmented(const char* const pName, Factory::ItemCallback pCallback,
                        void* const pUserData);

    virtual ~ElementBarSegmented();

    virtual bool SetProperty(const unsigned int uHashID, const void* const pValue);

    virtual bool GetProperty(const unsigned int uHashID, void* pValue);

    virtual float SetValue(const float fValue);

    void RefreshFormatting(bool bAddToGroup);

    virtual void Read(PblConfig& config, Factory::ItemCallback pCallback, void* const pUserData);

protected:

    virtual bool ReadData(PblConfig& config, PblConfig::Data& data);

    virtual void PostReadSetup();

    virtual void WriteData(HUD::File& file, unsigned int uTabs);

    void SetupSegments(unsigned int uNumSegments);

public:

    Segment mSegmentAll;
    Segment* mSegments;
    unsigned int mNumSegments;
    float mAngleStart;
    float mAngleEnd;
    bool mCircular : 1;
};
}

inline HUD::ElementBarSegmented::Segment::Segment()
    : HUD::ElementBitmap(0, 0, 0)
{
    mGroup = 0;
}
