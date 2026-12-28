#pragma once

#include <stddef.h>

#include "RedInterfaceElement.h"

class RedTexture;

class pcInterfaceShader;

class RedBitmapElement : public RedInterfaceElement
{
public:

    enum BitmapStyleT
    {
        BITMAP_STYLE_NORMAL = 0,
        BITMAP_STYLE_SHADOW = 1
    };

    enum BitmapHAlignT
    {
        BITMAP_HALIGN_LEFT = 0,
        BITMAP_HALIGN_CENTER = 1,
        BITMAP_HALIGN_RIGHT = 2
    };

    enum BitmapVAlignT
    {
        BITMAP_VALIGN_TOP = 0,
        BITMAP_VALIGN_CENTER = 1,
        BITMAP_VALIGN_BOTTOM = 2
    };

    struct BitmapVertexT
    {
        float x;
        float y;
        float z;
        float u0;
        float v0;
        float u1;
        float v1;
    };

    RedBitmapElement();

    RedBitmapElement(const char* pcName);

    virtual ~RedBitmapElement();

    virtual void SetBlendMode(BlendModeT eBlendMode) { m_eBlendMode = eBlendMode; }

    virtual BlendModeT GetBlendMode() const { return m_eBlendMode; }

    virtual bool IsBitmap() const { return true; }

    virtual void CreateHotSpot(float fRadius);

    virtual void Cleanup();

protected:
    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color);

public:

    virtual void Init();

    virtual void SetRect(float fLeft, float fTop, float fRight, float fBottom);

    virtual void SetRect(float fX, float fY, BitmapHAlignT eHAlign,
                         BitmapVAlignT eVAlign);

    virtual void SetTexture(unsigned int uiTextureHash);

protected:

    virtual void OnRender() {}

public:

    void SetTexCoords(float fU0, float fV0, float fU1, float fV1,
                      bool bSwapDiagonal);

    const RedTexture* GetTexture() const;

protected:

    void SetRect_(float fLeft, float fTop, float fRight, float fBottom);

public:

    void GetRect(float& rfLeft, float& rfTop, float& rfRight, float& rfBottom) const;
    void GetTexCoords(float& rfU0, float& rfV0, float& rfU1, float& rfV1) const;
    void SetTexture(const RedTexture* const pTexture);
    void SetTexture(const char* texName) { SetTexture((unsigned int)PblHash(texName)); }

    BitmapStyleT GetStyle() const { return m_eStyle; }
    void SetStyle(BitmapStyleT eStyle) { m_eStyle = eStyle; }

    BitmapStyleT m_eStyle;
    BlendModeT m_eBlendMode;

    float left_;
    float right_;
    float top_;
    float bottom_;

    BitmapVertexT m_vertices[4];
    pcInterfaceShader* m_pInterfaceBitmapShader;
};
