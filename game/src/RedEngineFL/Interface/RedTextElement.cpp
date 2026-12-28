#include "RedTextElement.h"

#include "RedFont.h"
#include "RedGlyphMemoryManager.h"
#include "RedEngineFL/Util/ext/types.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "PebbleFL/Common/PblHashTable.h"
#include <stdarg.h>

static inline int R0GlyphTop(const RedFont::Glyph& g)
{
    return g.top >= 200 && g.value >= 0xC0 && g.value <= 0xDE ? (int)g.top - 256 : (int)g.top;
}

int RedTextElement::SetTextFormattedV(const char* pcFormat, va_list pArgs)
{
    unsigned short buffer[1024];
    PblUnicode::uvsnprintf(buffer, 0x3ff, pcFormat, pArgs);
    return SetText(buffer, true);
}

int RedTextElement::SetTextFormatted(const char* pcFormat, ...)
{
    va_list args;
    va_start(args, pcFormat);
    int result = SetTextFormattedV(pcFormat, args);
    va_end(args);
    return result;
}

unsigned short CURSOR_CHAR = 124;

float CURSOR_X = -0.5f;

float CURSOR_Y;

util::HashTable<unsigned short, unsigned int, util::NewAllocator>* mMagicCharMap_;

bool sFindReplaceError;

unsigned int FindReplaceMagicStrings_(const unsigned short* const pcSource,
                                      unsigned short* pcDest);

template const float& util::Min_<float>(const float&, const float&);

RedTextElement::RedTextElement()
    : m_bUnknown0090(1),
      m_uiWidth(0),
      m_uiHeight(0),
      m_fScaleX(1.0f),
      m_fScaleY(1.0f),
      m_iTextExtent(0),
      m_uiNumLines(0),
      m_leading(0),
      m_iSpacing(1),
      m_uiTabSpacing(0),
      m_uiCursorPos(0xffff),
      m_halign(TEXT_HALIGN_LEFT),
      m_valign(TEXT_VALIGN_TOP),
      m_break(TEXT_BREAK_WORD),
      m_clip(TEXT_CLIP_CHARACTER),
      m_dirtyGlyphCache(0)
{
    m_text.SetSize(32);
}

RedTextElement::~RedTextElement()
{
}

void RedTextElement::ClearCache()
{
    m_iTextExtent = 0;
    m_uiNumLines = 0;
    m_uiMaxLineExtent = 0;

    Clear();
}

unsigned int RedTextElement::ClipString(const unsigned short* const pcText,
                                        TextLine* const aLines,
                                        unsigned int& ruiMaxLines,
                                        unsigned int& ruiNumLines,
                                        const unsigned short*& rpcEnd,
                                        unsigned int uiTextHeight,
                                        short& rsCursorX)
{
    const bool bWordBreak = m_break == TEXT_BREAK_WORD || m_break == TEXT_BREAK_WORD_REFORMAT;
    const bool bReformat = m_break == TEXT_BREAK_NONE_REFORMAT || m_break == TEXT_BREAK_WORD_REFORMAT;

    const unsigned int uiTab = (unsigned short)GetTabSpacing();
    unsigned int uiLine = 0;

    ruiNumLines = 0;
    if (m_uiHeight)
    {
        ruiMaxLines = GetMaxLines(uiTextHeight);
    }

    bool bLastWasSpace = bReformat;
    const unsigned short* pcBreak = 0;
    short sBreakX = 0;
    short sLineStartX = 0;
    const unsigned short* pcLineStart = pcText;
    aLines[0].pcStart = (unsigned short*)pcText;
    rsCursorX = 0;
    bool bFull = false;

    for (rpcEnd = pcText; *rpcEnd; ++rpcEnd)
    {
        short sWidth = 0;
        short sAdvance = 0;
        bool bSpace = false;
        bool bNewline = false;

        const unsigned short c = *rpcEnd;
        if (c == '\n')
        {
            bNewline = true;
            bSpace = true;
        }
        else if (c == '\t')
        {
            sWidth = (short)(unsigned short)(uiTab - rsCursorX % (short)uiTab);
            sAdvance = sWidth;
            bSpace = true;
        }
        else
        {
            const RedFont::Glyph* pGlyph = m_pFont->FindGlyph(c);
            if (pGlyph)
            {
                sWidth = (short)(int)(pGlyph->width * m_fScaleX + 0.5f);
                sAdvance = (short)(sWidth + m_iSpacing);
                if (!m_pFont->IsPrintingChar(*rpcEnd))
                {
                    bSpace = true;
                }
            }
        }

        if (bReformat && bSpace)
        {
            if (bLastWasSpace)
            {
                continue;
            }

            const RedFont::Glyph* pSpace = m_pFont->FindGlyph(' ');
            const int iWidth = pSpace ? (int)(pSpace->width * m_fScaleX + 0.5f)
                                      : (int)(uiTextHeight >> 1);
            sWidth = (short)iWidth;
            sAdvance = (short)(iWidth + m_iSpacing);
        }

        m_iTextExtent += sAdvance;

        if (bFull)
        {
            continue;
        }

        if (bSpace)
        {
            if (!bLastWasSpace)
            {
                pcBreak = rpcEnd;
                sBreakX = rsCursorX;
            }
        }
        else if (bLastWasSpace)
        {
            if (!aLines[uiLine].pcStart)
            {
                aLines[uiLine].pcStart = (unsigned short*)rpcEnd;
                rsCursorX = 0;
            }
            pcLineStart = rpcEnd;
            sLineStartX = rsCursorX;
        }
        bLastWasSpace = bSpace;

        if (bNewline)
        {
            aLines[uiLine].pcEnd = (unsigned short*)rpcEnd;
            if (aLines[uiLine].pcStart)
            {
                aLines[uiLine].iWidth = rsCursorX;
                aLines[uiLine].bClipped = m_uiWidth && rsCursorX > (int)m_uiWidth;
            }
            else
            {
                aLines[uiLine].pcStart = (unsigned short*)rpcEnd;
                aLines[uiLine].iWidth = 0;
                aLines[uiLine].bClipped = false;
            }
            pcLineStart = rpcEnd + 1;
            rsCursorX = 0;

            int iExtent = aLines[uiLine].iWidth;
            if (iExtent > 0xffff)
            {
                iExtent = 0xffff;
            }
            if (iExtent > 0 && m_uiMaxLineExtent < (unsigned short)iExtent)
            {
                m_uiMaxLineExtent = (unsigned short)iExtent;
            }

            uiLine = ++ruiNumLines % ruiMaxLines;
            if (ruiNumLines == ruiMaxLines && m_valign != TEXT_VALIGN_BOTTOM)
            {
                bFull = true;
            }
            else
            {
                aLines[uiLine].pcStart = (unsigned short*)pcLineStart;
            }
        }
        else if (bWordBreak && m_uiWidth && sWidth + rsCursorX > (int)m_uiWidth)
        {
            aLines[uiLine].bClipped = false;
            if (!pcBreak)
            {
                aLines[uiLine].pcEnd = (unsigned short*)rpcEnd;
                aLines[uiLine].iWidth = rsCursorX;
                pcLineStart = rpcEnd;
                rsCursorX = 0;
            }
            else
            {
                aLines[uiLine].pcEnd = (unsigned short*)pcBreak;
                aLines[uiLine].iWidth = sBreakX;
                const unsigned short* pcOldBreak = pcBreak;
                pcBreak = 0;
                if (pcOldBreak < pcLineStart)
                {
                    rsCursorX -= sLineStartX;
                }
                else
                {
                    pcLineStart = 0;
                    rsCursorX = 0;
                }
            }

            int iExtent = aLines[uiLine].iWidth;
            if (iExtent > 0xffff)
            {
                iExtent = 0xffff;
            }
            if (iExtent > 0 && m_uiMaxLineExtent < (unsigned short)iExtent)
            {
                m_uiMaxLineExtent = (unsigned short)iExtent;
            }

            uiLine = ++ruiNumLines % ruiMaxLines;
            if (ruiNumLines == ruiMaxLines && m_valign != TEXT_VALIGN_BOTTOM)
            {
                bFull = true;
                continue;
            }
            aLines[uiLine].pcStart = (unsigned short*)pcLineStart;
            rsCursorX += sAdvance;
        }
        else
        {
            rsCursorX += sAdvance;
        }
    }

    if (!aLines[uiLine].pcStart || bFull)
    {
        return uiLine;
    }

    aLines[uiLine].pcEnd = (unsigned short*)rpcEnd;
    aLines[uiLine].iWidth = rsCursorX;

    int iExtent = aLines[uiLine].iWidth;
    if (iExtent > 0xffff)
    {
        iExtent = 0xffff;
    }
    if (iExtent > 0 && m_uiMaxLineExtent < (unsigned short)iExtent)
    {
        m_uiMaxLineExtent = (unsigned short)iExtent;
    }

    return ++ruiNumLines % ruiMaxLines;
}

void RedTextElement::Enable(bool bEnable)
{
    Visible(bEnable);

    m_bEnabled = bEnable;

    if (m_dirtyGlyphCache && bEnable)
    {
        WriteCache(m_text.GetData());

        if (!m_bVisible)
        {
            ClearCache();
        }
    }
}

void RedTextElement::SetIntercharacterSpacing(int iSpacing)
{
    m_dirtyGlyphCache = 1;
    m_iSpacing = (short)iSpacing;
}

void RedTextElement::SetTextAlign(TextHAlignT eHAlign, TextVAlignT eVAlign)
{
    m_halign = eHAlign;
    m_valign = eVAlign;
    m_dirtyGlyphCache = 1;
}

void RedTextElement::SetTextBox(unsigned int uiWidth, unsigned int uiHeight)
{
    m_dirtyGlyphCache = 1;
    m_uiWidth = (unsigned short)uiWidth;
    m_uiHeight = (unsigned short)uiHeight;
}

void RedTextElement::SetTextBreak(TextBreakT eBreak)
{
    m_break = eBreak;
    m_dirtyGlyphCache = 1;
}

void RedTextElement::SetTextClip(TextClipT eClip)
{
    m_clip = eClip;
    m_dirtyGlyphCache = 1;
}

void RedTextElement::SetTextScale(float fScaleX, float fScaleY)
{
    m_dirtyGlyphCache = 1;
    m_fScaleX = fScaleX;
    m_fScaleY = fScaleY;
}

void RedTextElement::Visible(bool bVisible)
{
    if (!m_bVisible && bVisible)
    {
        if (m_text.GetData())
        {
            WriteCache(m_text.GetData());
        }
    }
    else if (m_bVisible && !bVisible)
    {
        ClearCache();
    }

    m_bVisible = bVisible;
}

#ifdef VITA
extern "C" int g_r0TextMin;
extern "C" void Stage4Log(const char* fmt, ...);

static void R0TextMinClamp(const RedFont* pFont, float& rfScaleX, float& rfScaleY)
{
    if (g_r0TextMin <= 0 || !pFont) return;
    const RedFont::Glyph* pA = pFont->FindGlyph('A');
    if (!pA || pA->bottom <= pA->top) return;
    const float fCap = (float)(pA->bottom - pA->top) * rfScaleY;
    if (fCap >= (float)g_r0TextMin - 0.01f) return;
    const float fK = (float)g_r0TextMin / fCap;
    rfScaleX *= fK;
    rfScaleY *= fK;
    static unsigned s_seen[16]; static int s_n = 0;
    const unsigned uKey = (unsigned)pFont->m_crcName ^ ((unsigned)g_r0TextMin << 20);
    for (int i = 0; i < s_n; ++i) if (s_seen[i] == uKey) return;
    if (s_n < 16)
    {
        s_seen[s_n++] = uKey;
        Stage4Log("R0TEXTMIN clamp font %08x: cap %.1f px < %d -> x%.3f (cap %.1f px)",
                  (unsigned)pFont->m_crcName, (double)fCap, g_r0TextMin, (double)fK, (double)fCap * fK);
    }
}
#endif

extern "C" void Stage2Log(const char* fmt, ...);
int RedTextElement::WriteCache(const unsigned short* pcText)
{

    if (!m_pFont)
    {
        static int s_n = 0;
        if (s_n < 20) { ++s_n; char t[48]; int k = 0; for (; pcText && pcText[k] && k < 47; ++k) t[k] = (char)(pcText[k] < 128 ? pcText[k] : '?'); t[k] = 0;
                        Stage2Log("R0NOFONT2 elem=%p text=\"%s\"", (void*)this, t); }
        return 0;
    }
    TextLine aLines[80];
    unsigned short acBuffer[1024];

    const unsigned short* pcWork = pcText;
#ifdef VITA
    struct R0Scale
    {
        float& x; float& y; const float sx, sy;
        R0Scale(float& a, float& b) : x(a), y(b), sx(a), sy(b) {}
        ~R0Scale() { x = sx; y = sy; }
    } r0Scale(m_fScaleX, m_fScaleY);
    R0TextMinClamp(m_pFont, m_fScaleX, m_fScaleY);
#endif

    m_iTextExtent = 0;
    m_uiNumLines = 0;
    m_uiMaxLineExtent = 0;

    if (!m_pFont)
    {
        return 0;
    }

    Begin();
    m_dirtyGlyphCache = 0;

    if (!pcText)
    {
        End();
        return 0;
    }

    if (*pcText != 0)
    {
        m_dirtyGlyphCache = 0;
    }

    if (m_bUnknown0090 && PblUnicode::ustrlen(pcText) < 0x3ff)
    {
        const int iLength = FindReplaceMagicStrings_(pcText, acBuffer);

        if (sFindReplaceError)
        {
            sFindReplaceError = false;
            End();
            return 0;
        }

        if (iLength > 0)
        {
            pcWork = acBuffer;
        }
    }

    const unsigned int uiTabSpacing = (unsigned short)GetTabSpacing();
    unsigned int uiMaxLines = 80;
    const unsigned int uiTextHeight = GetTextHeight();

    unsigned int uiNumLines;
    const unsigned short* pc;
    short sCursorX;

    unsigned int uiFirstLine = ClipString(pcWork, aLines, uiMaxLines, uiNumLines,
                                          pc, uiTextHeight, sCursorX);

    int iY = 0;

    if (uiNumLines != 0)
    {
        bool bCursorDone = ((int)(pc - pcWork) < (int)m_uiCursorPos);

        const unsigned int uiLines = uiNumLines < uiMaxLines ? (unsigned short)uiNumLines
                                                             : (unsigned short)uiMaxLines;
        uiFirstLine = uiNumLines < uiMaxLines ? 0 : uiFirstLine;

        m_uiNumLines = (unsigned short)uiLines;

        switch (m_valign)
        {
        case TEXT_VALIGN_BOTTOM:
            iY = (int)m_uiHeight - (int)((unsigned short)uiLines * uiTextHeight);
            break;

        case TEXT_VALIGN_CENTER:
            iY = ((int)m_uiHeight - (int)((unsigned short)uiLines * uiTextHeight)) / 2;
            break;

        case TEXT_VALIGN_BASELINE:
            iY = -(int)(m_pFont->m_iAscent * m_fScaleY + 0.5f);
            break;

        default:
            iY = 0;
            break;
        }

        for (unsigned int uiLine = 0; uiLine < m_uiNumLines; uiLine++)
        {
            const unsigned int uiSlot = (uiFirstLine + uiLine) % uiMaxLines;

            int iLineX = 0;
            if (m_halign == TEXT_HALIGN_CENTER)
            {
                iLineX = ((int)m_uiWidth - aLines[uiSlot].iWidth) / 2;
            }
            else if (m_halign == TEXT_HALIGN_RIGHT)
            {
                iLineX = (int)m_uiWidth - aLines[uiSlot].iWidth;
            }

            int iX = iLineX;

            const unsigned short* pcLineEnd = aLines[uiSlot].pcEnd;

            for (pc = aLines[uiSlot].pcStart; pc < pcLineEnd; pc++)
            {
                if (!bCursorDone && pc >= pcWork + m_uiCursorPos)
                {
                    const RedFont::Glyph* pCursor = m_pFont->FindGlyph(CURSOR_CHAR);
                    if (pCursor)
                    {
                        AddGlyph(*pCursor,
                                 (float)iX - pCursor->width * 0.5f + CURSOR_X,
                                 (float)iY + CURSOR_Y,
                                 m_fScaleX, m_fScaleY);
                    }

                    bCursorDone = true;
                }

                if (*pc == 9)
                {

                    iX += (short)uiTabSpacing - (iX - iLineX) % (short)uiTabSpacing;
                    continue;
                }

                const RedFont* pFont = m_pFont;
                const RedFont::Glyph* pGlyph = pFont->FindGlyph(*pc);
                if (!pGlyph)
                {
                    continue;
                }

                const float fOne = 1.0f;
                const float fFit = (float)uiTextHeight
                                   / (float)(pGlyph->bottom - R0GlyphTop(*pGlyph))
                                   * 1.2f;

                const float fScale = util::Min_(fFit, fOne);

                const float fScaleY = fScale * m_fScaleY;
                const float fScaleX = fScale * m_fScaleX;

                const int iAdvance = (int)(pGlyph->width * fScaleX + 0.5f);

                if (pFont->IsPrintingChar(*pc))
                {
                    if (m_clip == 0 && m_uiWidth != 0
                        && iAdvance + iX > (int)m_uiWidth)
                    {
                        break;
                    }

                    AddGlyph(*pGlyph, (float)iX, (float)iY, fScaleX, fScaleY);
                }

                iX += m_iSpacing + iAdvance;
            }

            iY += uiTextHeight;
        }

        if (!bCursorDone && pc >= pcWork + m_uiCursorPos)
        {
            const RedFont::Glyph* pCursor = m_pFont->FindGlyph(CURSOR_CHAR);
            if (pCursor)
            {
                iY -= uiTextHeight;

                AddGlyph(*pCursor,
                         (float)sCursorX - pCursor->width * 0.5f + CURSOR_X,
                         (float)iY + CURSOR_Y,
                         m_fScaleX, m_fScaleY);
            }
        }
    }
    else
    {
        m_uiNumLines = 0;
    }

    End();

    if (m_uiNumLines == 0)
    {
        return 0;
    }

    return (int)(aLines[m_uiNumLines - 1].pcEnd - aLines[0].pcStart);
}

util::HashTable<unsigned short, unsigned int, util::NewAllocator>&
RedTextElement::GetMagicCharMap()
{
    if (!mMagicCharMap_)
    {
        mMagicCharMap_ = new util::HashTable<unsigned short, unsigned int,
                                             util::NewAllocator>();
    }

    return *mMagicCharMap_;
}

void RedTextElement::ClearMagicCharMap()
{
    delete mMagicCharMap_;
    mMagicCharMap_ = 0;
}

unsigned short FindMagicChar_(unsigned int uiHash)
{
    unsigned short c = (*mMagicCharMap_)[uiHash];
    if (c == 0)
    {
        CustomFontData& rFontData = RedFont::GetMagicCharFontData();
        c = rFontData.defaultMap_[uiHash];
    }
    return c;
}

unsigned int FindReplaceMagicStrings_(const unsigned short* const pcSource,
                                      unsigned short* pcDest)
{
    unsigned short acMagic[256];
    char acMagicA[256];
    unsigned int uiCount = 0;
    bool bInMagic = false;
    unsigned short uiLen = 0;

    for (const unsigned short* pc = pcSource; *pc; ++pc)
    {
        if (*pc == '{')
        {
            bInMagic = true;
            uiLen = 0;
        }
        else if (bInMagic)
        {
            if (*pc == '}')
            {
                bInMagic = false;
                acMagic[uiLen] = 0;
                PblUnicode::ustrncnv(acMagicA, acMagic, 256);
                const unsigned short c = FindMagicChar_(PblHash(acMagicA));
                if (!c)
                {
                    *pcDest++ = ' ';
                }
                else
                {
                    ++uiCount;
                    *pcDest++ = c;
                }
            }
            else
            {
                acMagic[uiLen++] = *pc;
            }
        }
        else
        {
            *pcDest++ = *pc;
        }
    }

    *pcDest = 0;
    return uiCount;
}

unsigned int RedTextElement::GetMaxLines(unsigned int uiLineHeight) const
{
    if (m_uiHeight > uiLineHeight && uiLineHeight)
    {
        return m_uiHeight / uiLineHeight;
    }
    return 1;
}

void RedTextElement::GetRect(float& rfLeft, float& rfTop, float& rfRight, float& rfBottom)
{
    if (m_dirtyGlyphCache ||
        (m_iTextExtent == 0 && m_uiNumLines == 0 && m_text.GetData() && *m_text.GetData()))
    {
        WriteCache(m_text.GetData());
    }

    rfLeft = 0.0f;
    rfTop = 0.0f;

    const float fWidth = m_uiNumLines > 1 ? (float)m_uiMaxLineExtent : (float)m_iTextExtent;
    if (m_halign == TEXT_HALIGN_RIGHT)
    {
        rfLeft = (float)m_uiWidth - fWidth;
    }
    else if (m_halign == TEXT_HALIGN_CENTER)
    {
        rfLeft = (float)m_uiWidth * 0.5f - fWidth * 0.5f;
    }

    const float fHeight =
        (float)(unsigned int)(m_pFont->m_uiHeight * m_fScaleY + 0.5f) * (float)m_uiNumLines;
    if (m_valign == TEXT_VALIGN_BOTTOM)
    {
        rfTop = (float)m_uiHeight - fHeight;
    }
    else if (m_valign == TEXT_VALIGN_CENTER)
    {
        rfTop = (float)m_uiHeight * 0.5f - fHeight * 0.5f;
    }
    else if (m_valign == TEXT_VALIGN_BASELINE)
    {
        rfTop = -(float)(int)(m_pFont->m_iAscent * m_fScaleY + 0.5f);
    }

    rfRight = rfLeft + fWidth;
    rfBottom = rfTop + fHeight;
}

unsigned int RedTextElement::GetTabSpacing() const
{
    if (m_uiTabSpacing)
    {
        return m_uiTabSpacing;
    }

    if (m_pFont)
    {
        const RedFont::Glyph* pSpace = m_pFont->FindGlyph(' ');
        if (pSpace)
        {
            return ((int)(pSpace->width * m_fScaleX + 0.5f) + m_iSpacing) << 3;
        }
    }
    return 0;
}

void RedTextElement::GetTextAlign(TextHAlignT& reHAlign, TextVAlignT& reVAlign) const
{
    reHAlign = (TextHAlignT)m_halign;
    reVAlign = (TextVAlignT)m_valign;
}

void RedTextElement::GetTextBox(unsigned int& ruiWidth, unsigned int& ruiHeight) const
{
    ruiWidth = m_uiWidth;
    ruiHeight = m_uiHeight;
}

unsigned int RedTextElement::GetTextHeight() const
{
    return (unsigned int)(m_pFont->m_uiHeight * m_fScaleY + 0.5f) + m_leading;
}

void RedTextElement::RenderUsingContext(const PblMatrix& mContext, const RedColor& color)
{
    if (color.a)
    {
        if (m_dirtyGlyphCache)
        {
            WriteCache(m_text.GetData());
        }
        RedGlyphCacheElement::RenderUsingContext(mContext, color);
    }
}

template bool util::Vector<unsigned short,
                           util::BaseArray<unsigned short,
                                           util::TNewArrayAlloc<unsigned short> > >::SetSizeGrow(int);

void RedTextElement::SetTabSpacing(unsigned int uiTabSpacing)
{
    ClearCache();
    m_dirtyGlyphCache = 1;
    m_uiTabSpacing = (unsigned short)uiTabSpacing;
}

int RedTextElement::SetText(const char* pcText, bool bFlag)
{
    unsigned short acBuffer[1024];
    PblUnicode::ustrncnv(acBuffer, pcText, 0x3ff);
    return SetText(acBuffer, bFlag);
}

int RedTextElement::SetText(const unsigned short* pcText, bool bFlag)
{
    if (pcText)
    {
        m_text.SetSizeGrow(PblUnicode::ustrlen(pcText) + 1);
        PblUnicode::ustrncpy(m_text.GetData(), pcText, PblUnicode::ustrlen(pcText) + 1);

        int iResult;
        if (bFlag)
        {
            iResult = WriteCache(pcText);
            if (!m_bVisible)
            {
                ClearCache();
            }
        }
        else
        {
            iResult = 0;
            m_dirtyGlyphCache = 1;
        }
        return iResult;
    }

    ClearCache();
    return 0;
}

RedTextElement::RedTextElement(const char* pcName)
    : RedGlyphCacheElement(pcName),
      m_bUnknown0090(1),
      m_uiWidth(0),
      m_uiHeight(0),
      m_fScaleX(1.0f),
      m_fScaleY(1.0f),
      m_iTextExtent(0),
      m_uiNumLines(0),
      m_leading(0),
      m_iSpacing(1),
      m_uiTabSpacing(0),
      m_uiCursorPos(0xffff),
      m_halign(TEXT_HALIGN_LEFT),
      m_valign(TEXT_VALIGN_TOP),
      m_break(TEXT_BREAK_WORD),
      m_clip(TEXT_CLIP_CHARACTER),
      m_dirtyGlyphCache(0)
{
    m_text.SetSize(32);
}

void RedTextElement::Cleanup()
{
    SetFont("");
    ClearCache();
    if (m_text)
    {
        m_text.Clear();
    }
}

void RedTextElement::CreateHotSpot(float fRadius)
{
    float fLeft, fTop, fRight, fBottom;
    GetRect(fLeft, fTop, fRight, fBottom);

    fLeft -= fRadius;
    fTop -= fRadius;
    fRight += fRadius;
    fBottom += fRadius;

    if (!m_pHotSpot)
    {
        m_pHotSpot = new RedHotSpot;
    }
    m_pHotSpot->SetRect(fLeft, fTop, fRight, fBottom);
}
