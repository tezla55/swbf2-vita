#include "RedGroupElement.h"

RedGroupElement::RedGroupElement(const char* pcName)
    : RedInterfaceElement(pcName)
{
    mPropagateAlpha = false;
}

RedGroupElement::RedGroupElement()
{
    mPropagateAlpha = false;
}

RedGroupElement::~RedGroupElement()
{
    RemoveAllElements();
}

void RedGroupElement::Enable(bool bEnable)
{
    Visible(bEnable);
    m_bEnabled = bEnable;
}

void RedGroupElement::Visible(bool bVisible)
{
    if (bVisible == (bool)m_bVisible)
    {
        return;
    }

    PblList<RedInterfaceElement>::Node* pNode = m_children.GetFirst();
    RedInterfaceElement* pChild = pNode->_pObject;
    while (pChild != m_children._head._pObject)
    {
        pChild->Visible(bVisible);
        pNode = pNode->_pNext;
        pChild = pNode->_pObject;
    }

    m_bVisible = bVisible;
}

void RedGroupElement::SetBlendMode(BlendModeT eBlendMode)
{
    PblList<RedInterfaceElement>::Node* pNode = m_children.GetFirst();
    RedInterfaceElement* pChild = pNode->_pObject;
    while (pChild != m_children._head._pObject)
    {
        pChild->SetBlendMode(eBlendMode);
        pNode = pNode->_pNext;
        pChild = pNode->_pObject;
    }
}

void RedGroupElement::Cleanup()
{
    PblList<RedInterfaceElement>::Node* pNode = m_children.GetFirst();
    RedInterfaceElement* pChild = pNode->_pObject;
    while (pChild != m_children._head._pObject)
    {
        pChild->Cleanup();
        pNode = pNode->_pNext;
        pChild = pNode->_pObject;
    }
}

void RedGroupElement::RemoveAllElements()
{
    while (m_children.GetCount() != 0)
    {
        m_children.GetFirst()->_pObject->Cleanup();
        m_children.Remove(m_children.GetFirst());
    }
}

bool RedGroupElement::AddElement(RedInterfaceElement* pElement)
{
    if (pElement->m_groupNode._pList)
    {
        return false;
    }

    PblList<RedInterfaceElement>::Node* pAt = m_children.GetFirst();
    while (pAt->_pObject != m_children._head._pObject)
    {
        const unsigned char uiOrder = pElement->m_zorder;
        const unsigned char uiOther = pAt->_pObject->m_zorder;
        if (uiOrder > uiOther)
        {
            break;
        }
        pAt = pAt->_pNext;
    }

    m_children.AddBefore(pAt, &pElement->m_groupNode, pElement);
    return true;
}

bool RedGroupElement::RemoveElement(RedInterfaceElement* pElement)
{
    PblList<RedInterfaceElement>* pList = pElement->m_groupNode._pList;
    if (!pList)
    {
        return false;
    }

    pList->Remove(&pElement->m_groupNode);
    return true;
}

void RedGroupElement::RenderUsingContext(const PblMatrix& mContext, const RedColor& color)
{
    PblList<RedInterfaceElement>::Node* pNode = m_children.GetFirst();
    RedInterfaceElement* pChild = pNode->_pObject;
    if (pChild == m_children._head._pObject)
    {
        return;
    }

    RedColor childColor;
    childColor.a = 0xFF;

    while (pChild != m_children._head._pObject)
    {
        childColor.r = color.r;
        childColor.g = color.g;
        childColor.b = color.b;

        if (mPropagateAlpha)
        {
            unsigned char ucChildAlpha = pNode->_pObject->m_color.a;
            pNode->_pObject->m_color.a =
                (unsigned char)((m_color.a * ucChildAlpha) / 255);
            pNode->_pObject->Render(mContext, childColor);
            pNode->_pObject->m_color.a = ucChildAlpha;
        }
        else
        {
            pChild->Render(mContext, childColor);
        }

        pNode = pNode->_pNext;
        pChild = pNode->_pObject;
    }
}
