#pragma once

#include <stddef.h>

#include "HUDElementGroup.h"
#include "HUDElementText.h"

namespace HUD
{

class ElementMultilineText : public HUD::ElementGroup
{
public:

    enum State
    {
        state_Invalid = 0,
        state_Waiting = 1,
        state_DisablingLine = 2,
        state_Scrolling = 3,
        state_EnablingLine = 4
    };

    class __declspec(align(16)) Line : public HUD::ElementText
    {
    public:
        Line();

        void SetGroup(HUD::ElementMultilineText* const pGroup) { mGroup = pGroup; }

        Line& operator=(const Line& rhs)
        {
            HUD::ElementText::operator=(rhs);
            mGroup = rhs.mGroup;
            return *this;
        }

    protected:

        virtual bool SetProperty(const unsigned int uHashID, const void* pValue);

    public:
        HUD::ElementMultilineText* mGroup;
    };

    class Factory : public HUD::ElementGroup::Factory
    {
    public:

        Factory();

        virtual HUD::Item* CreateItem(const char* const pName, ItemCallback pCallback,
                                      void* const pUserData);

        Property mNumLines;
        Property mDisplayTime;
        Property mAlwaysScroll;
        Property mDisableOnEmpty;
        Property mScrollSpeed;
        Property mEventText;
        Property mEventColor;
        Property mAddToTop;
    };

    ElementMultilineText(const char* const pName, Factory::ItemCallback pCallback,
                         void* const pUserData);

    virtual ~ElementMultilineText();

    virtual void Read(PblConfig& config, Factory::ItemCallback pCallback, void* const pUserData);

    virtual bool SetProperty(const unsigned int uHashID, const void* pValue);

    virtual bool GetProperty(const unsigned int uHashID, void* pValue);

    virtual void Update(const float fElapsed);

    bool AddText(const unsigned short* const pText, const RedColor* const pColor);

    void RefreshFormatting(bool bAddToGroup);

protected:

    virtual bool ReadData(PblConfig& config, PblConfig::Data& data);

    virtual void PostReadSetup();

    virtual void WriteData(HUD::File& file, unsigned int uTabs);

    unsigned int GetNextPendingLineIndex() const;

    unsigned int GetEldestLineIndex(unsigned int uIndex) const;

    Line* GetTop();

    Line* GetBottom();

    bool TopLineAtTop();

    bool BottomLineOutOfBottomRegion(float fHeight, float fLineHeight);

    void EnableNextLine(unsigned int uIndex);

    void DisableAndScroll(Line& line, unsigned int uIndex);

    void RefreshTextBoxSize(unsigned int uLineHeight, unsigned int uWidth, unsigned int uHeight);

    void FreeLines();

    void SetupLines(unsigned int uNumLines);

    static void EventText(const HUD::Event& event, void* const pData);
    static void EventColor(const HUD::Event& event, void* const pData);

public:
    Line* mLines;
    unsigned int mNumLines;
    unsigned int mMaxDisplayLines;
    unsigned int mLinesPending;
    unsigned int mNumLinesDisplayed;
    unsigned int mNextLine;
    float mDisplayInterval;
    Line mFormat;
    EventHandler mEventText;
    EventHandler mEventColor;
    State mState;
    float mScrollSpeed;
    bool mAlwaysScroll : 1;
    bool mAddToTop : 1;
    bool mDisableOnEmpty : 1;
};
}

inline HUD::ElementMultilineText::Line::Line()
    : HUD::ElementText(0, 0, 0),
      mGroup(0)
{
}
