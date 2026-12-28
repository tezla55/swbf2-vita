#pragma once

#include <stddef.h>

#include "RedGlyphCacheElement.h"
#include "RedEngineFL/Util/ext/basevector.h"

#include "RedEngineFL/Util/ext/hashtable.h"

class RedTextElement : public RedGlyphCacheElement
{
public:

    enum TextHAlignT
    {
        TEXT_HALIGN_LEFT = 0,
        TEXT_HALIGN_RIGHT = 1,
        TEXT_HALIGN_CENTER = 2
    };

    enum TextVAlignT
    {
        TEXT_VALIGN_TOP = 0,
        TEXT_VALIGN_BOTTOM = 1,
        TEXT_VALIGN_CENTER = 2,
        TEXT_VALIGN_BASELINE = 3
    };

    enum TextBreakT
    {
        TEXT_BREAK_NONE = 0,
        TEXT_BREAK_WORD = 1,
        TEXT_BREAK_NONE_REFORMAT = 2,
        TEXT_BREAK_WORD_REFORMAT = 3
    };

    enum TextClipT
    {
        TEXT_CLIP_CHARACTER = 0
    };

    struct TextLine
    {
        unsigned short* pcStart;
        unsigned short* pcEnd;
        int iWidth;
        bool bClipped;
    };

    RedTextElement();

    RedTextElement(const char* pcName);

    virtual ~RedTextElement();

    virtual void Enable(bool bEnable);

    virtual void Visible(bool bVisible);

    void SetIntercharacterSpacing(int iSpacing);

    void SetTextAlign(TextHAlignT eHAlign, TextVAlignT eVAlign);

    int SetText(const unsigned short* pText, bool bFlag);

    int SetText(const char* pcText, bool bFlag);

    int SetTextFormattedV(const char* pcFormat, va_list pArgs);

    void GetTextAlign(TextHAlignT& reHAlign, TextVAlignT& reVAlign) const;

    void GetTextBox(unsigned int& ruiWidth, unsigned int& ruiHeight) const;

    void SetTabSpacing(unsigned int uiTabSpacing);

    unsigned int GetMaxLines(unsigned int uiLineHeight) const;

    void GetRect(float& rfLeft, float& rfTop, float& rfRight, float& rfBottom);

    void SetTextBox(unsigned int uiWidth, unsigned int uiHeight);

    void SetTextScale(float fScaleX, float fScaleY);

    void SetTextBreak(TextBreakT eBreak);

    void SetTextClip(TextClipT eClip);
    int SetTextFormatted(const char* pFormat, ...);

    virtual bool IsText() const { return true; }

    virtual void CreateHotSpot(float fRadius);

    virtual void Cleanup();

protected:

    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color);

private:

    int WriteCache(const unsigned short* pcText);

    void ClearCache();

public:

    unsigned int ClipString(const unsigned short* const pcText,
                            TextLine* const aLines,
                            unsigned int& ruiMaxLines,
                            unsigned int& ruiNumLines,
                            const unsigned short*& rpcEnd,
                            unsigned int uiTextHeight,
                            short& rsCursorX);

    unsigned int GetTabSpacing() const;

    unsigned int GetTextHeight() const;

    unsigned char m_bUnknown0090;

    unsigned short m_uiWidth;
    unsigned short m_uiHeight;

    float m_fScaleX;
    float m_fScaleY;
    short m_iTextExtent;
    unsigned short m_uiNumLines;

    unsigned short m_uiMaxLineExtent;

    short m_leading;
    short m_iSpacing;
    unsigned short m_uiTabSpacing;
    unsigned short m_uiCursorPos;

    unsigned short m_halign : 2;
    unsigned short m_valign : 2;
    unsigned short m_break : 2;
    unsigned short m_clip : 2;
    unsigned short m_dirtyGlyphCache : 1;
    unsigned short z_reserved : 8;

    util::Vector<unsigned short,
                 util::BaseArray<unsigned short,
                                 util::TNewArrayAlloc<unsigned short> > > m_text;

    static util::HashTable<unsigned short, unsigned int, util::NewAllocator>&
        GetMagicCharMap();

    static void ClearMagicCharMap();
};
