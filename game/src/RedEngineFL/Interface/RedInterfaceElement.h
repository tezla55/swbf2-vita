#pragma once

#include <stddef.h>

#include "RedHotSpot.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblList.h"
#include "PebbleFL/Common/PblMatrix.h"

class RedGroupElement;
class PblVector3;

class RedInterfaceElement
{
public:

    enum BlendModeT
    {
        BLEND_ALPHA = 0,
        BLEND_ADDITIVE = 1
    };

    RedInterfaceElement();

    RedInterfaceElement(const char* pcName);

    virtual ~RedInterfaceElement();

    virtual void Enable(bool bEnable) { m_bEnabled = bEnable; }

    virtual void Visible(bool bVisible) { m_bVisible = bVisible; }

    virtual void SetBlendMode(BlendModeT) {}

    virtual BlendModeT GetBlendMode() const { return BLEND_ALPHA; }

    virtual bool IsGroup() const { return false; }

    virtual bool IsScreenGroup() const { return false; }

    virtual bool IsText() const { return false; }

    virtual bool IsFlashyText() const { return false; }

    virtual bool IsBitmap() const { return false; }

    virtual bool IsMaskedBitmap() const { return false; }

    virtual bool IsBorderElement() const { return false; }

    virtual bool IsModel() const { return false; }

    virtual void* GetParent() { return 0; }

    virtual void CreateHotSpot(float fRadius)
    {
        if (!m_pHotSpot)
        {
            m_pHotSpot = new RedHotSpot;
        }
        m_pHotSpot->SetRect(-fRadius, -fRadius, fRadius, fRadius);
    }

    virtual void Cleanup() {}

    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color) = 0;

    void SetName(const char* pcName);

    void AddToSearchList(const char* pcName);

    void SetMatrixPosScale(float fX, float fY, float fScaleX, float fScaleY);
    void SetMatrixPosScale(float fX, float fY, float fScale)
    {
        SetMatrixPosScale(fX, fY, fScale, fScale);
    }

    void SetMatrix(const PblMatrix& matrix);

    const PblMatrix& GetMatrix() const { return m_mLocal; }
    void SetAlphaOnly(unsigned char uAlpha) { m_color.a = uAlpha; }

    void Scale(float fScaleX, float fScaleY);
    void Scale(float fScale) { Scale(fScale, fScale); }

    void Rotate(float fAngle);
    void Rotate(float fX, float fY, float fZ);

    void CreateHotSpot(float fLeft, float fTop, float fRight, float fBottom)
    {
        if (!m_pHotSpot)
        {
            m_pHotSpot = new RedHotSpot;
        }
        m_pHotSpot->SetRect(fLeft, fTop, fRight, fBottom);
    }

    void SetColor(RedColor color) { m_color = color; }

    bool TestHotSpot(float fX, float fY) const { return m_pHotSpot && m_pHotSpot->IsPointInside(fX, fY); }

    void RemoveHotSpot()
    {
        delete m_pHotSpot;
        m_pHotSpot = 0;
    }

    void SetColorOnly(RedColor color)
    {
        m_color.r = color.r;
        m_color.g = color.g;
        m_color.b = color.b;
    }

    void SetMatrixPosRotScale(float fX, float fY, float fRotation, float fScaleX,
                              float fScaleY);
    void SetMatrixPosRotScale(float fX, float fY, float fRotation, float fScale)
    {
        SetMatrixPosRotScale(fX, fY, fRotation, fScale, fScale);
    }

    bool IsEnabled() const { return m_bEnabled; }

    static RedInterfaceElement* Find(const char* pcName);

    static RedInterfaceElement* Find(unsigned int uiNameHash);

    void SetZOrder(unsigned char uZOrder);

    void BringToFront();

    void SendToBack();

    void SetPosition(float fX, float fY);

    void SetPosition(float fX, float fY, float fZ);
    void SetPosition(const PblVector3& vPos);

    RedGroupElement* GetGroup() const;

    const PblVector3& GetPosition() const { return *(const PblVector3*)m_mLocal.m[3]; }

protected:

    void Render(const PblMatrix& mParent, const RedColor& color);

    friend class RedGroupElement;

    friend class RedInterfaceScreen;

public:

    unsigned int m_crcName;

    unsigned int m_zorder : 8;
    unsigned int m_bEnabled : 1;
    unsigned int m_bInAllObjectList : 1;
    unsigned int m_bVisible : 1;
    unsigned int m_uiFlags : 21;

    RedHotSpot* m_pHotSpot;
    PblList<RedInterfaceElement>::Node m_groupNode;
    RedColor m_color;
    PblMatrix m_mLocal;

    static PblHashTable<RedInterfaceElement, 32768> sAllObjectsList;
    static void Reset();

    static unsigned int s_uiUnnamedCRC;
};
