#pragma once

#include <stddef.h>
#include "RedBitmapElement.h"
#include "PebbleFL/Common/PblHashTable.h"

class pcInterfaceShader;

class RedMaskedBitmapElement : public RedBitmapElement
{
public:
    RedMaskedBitmapElement();

    RedMaskedBitmapElement(const char* pcName);
    virtual ~RedMaskedBitmapElement();

    virtual bool IsMaskedBitmap() const { return true; }
    virtual void Cleanup();
protected:
    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color);
public:
    virtual void Init();
    virtual void SetTexture(unsigned int uiTextureHash);
    void SetMaskTexture(unsigned int uHash);
    void SetMaskTexture(const char* texName) { SetMaskTexture((unsigned int)PblHash(texName)); }
    const RedTexture* GetMaskTexture() const;

    void GetMaskTexCoords(float& rf0, float& rf1, float& rf2, float& rf3) const;
    void SetMaskTexCoords(float fU0, float fU1, float fV0, float fV1);

    pcInterfaceShader* m_pInterfaceMaskedBitmapShader;
};
