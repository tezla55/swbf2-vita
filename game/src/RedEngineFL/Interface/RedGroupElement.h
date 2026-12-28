#pragma once

#include <stddef.h>

#include "RedInterfaceElement.h"

class RedGroupElement : public RedInterfaceElement
{
public:

    RedGroupElement();

    RedGroupElement(const char* pcName);

    virtual ~RedGroupElement();

    virtual void Enable(bool bEnable);

    virtual void Visible(bool bVisible);

    virtual void SetBlendMode(BlendModeT eBlendMode);

    virtual bool IsGroup() const { return true; }

    virtual void Cleanup();

    virtual bool AddElement(RedInterfaceElement* pElement);

    virtual bool RemoveElement(RedInterfaceElement* pElement);

protected:

    virtual void RenderUsingContext(const PblMatrix& mContext, const RedColor& color);

public:

    void RemoveAllElements();

    void PropagateAlpha(bool bPropagate) { mPropagateAlpha = bPropagate; }
    bool GetPropagateAlpha() const { return mPropagateAlpha; }
    PblList<RedInterfaceElement>& GetChildrenList() { return m_children; }

    PblList<RedInterfaceElement> m_children;
    bool mPropagateAlpha : 1;
};
