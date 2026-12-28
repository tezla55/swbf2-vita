#pragma once

#include <stddef.h>

#include "RedInterfaceElement.h"

#include "RedFont.h"

class pcInterfaceShader;
class RedGlyphMemoryManager;

class RedGlyphCacheElement : public RedInterfaceElement
{
public:

    enum TextStyleT
    {
        TEXT_STYLE_NORMAL = 0,
        TEXT_STYLE_SHADOW = 1,
        TEXT_STYLE_SELECTED = 2
    };

    RedGlyphCacheElement();
    RedGlyphCacheElement(const char* pcName);

    virtual ~RedGlyphCacheElement();

    virtual void SetBlendMode(BlendModeT eBlendMode) { m_eBlendMode = eBlendMode; }

    virtual BlendModeT GetBlendMode() const { return m_eBlendMode; }

    virtual void Cleanup();

protected:

    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color);

public:

    static void InitPool(unsigned int uiNumVertices);

    void AddGlyph(const RedFont::Glyph& rGlyph,
                  float fX, float fY, float fScaleX, float fScaleY);

    void Begin();

    void Clear();

    void SetFont(const char* pcName);

    void SetFont(const RedFont* pFont);

    void SetFont(unsigned int uiFontHash);

    void SetTextStyle(TextStyleT eStyle) { m_eStyle = eStyle; }

    const RedFont* GetFont() const { return m_pFont; }
private:

    void ReallocateCache();
public:

    void End();

    static unsigned int s_uiNumQuads;
    static bool s_bQuadsInUse;
    static RedGlyphMemoryManager* s_pMemoryManager;
    static void CleanupPool();

    struct Quad
    {
        float x0;
        float y0;
        float u0;
        float v0;
        float x1;
        float y1;
        float u1;
        float v1;
        unsigned char texnum;
    };

    static Quad s_aQuads[512];

    const RedFont* m_pFont;
    BlendModeT m_eBlendMode;
    TextStyleT m_eStyle;
    unsigned int* m_puiNumGlyphs;
    void** m_ppGlyphData;
    pcInterfaceShader** m_ppInterfaceShader;
};
