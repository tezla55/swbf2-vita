#include "RedIFScreen.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "RedInterfaceScreen.h"

PblList<IFScreen> IFScreen::sAllScreensList;

IFScreen* IFScreen::spCurrentScreen[1];

IFScreen::~IFScreen()
{
    sAllScreensList.Remove(&m_AllListNode);
}

IFScreen::IFScreen(const char* pcName)
{
    mName = pcName ? (unsigned int)PblHash(pcName) : 0;
    memset(mNameStr, 0, sizeof(mNameStr));
    strlcpy(mNameStr, pcName, sizeof(mNameStr));
    memset(mElements, 0, sizeof(mElements));
    mNumElements = 0;
    mViewport = -1;
    sAllScreensList.AddLast(&m_AllListNode, this);
}

void IFScreen::AddToRedScreen()
{
    for (int i = 0; i < mNumElements; i++)
    {
        mElements[i]->Visible(true);
        if (mViewport == -1)
        {
            FLRenderer::AddInterfaceElement(mElements[i], mElements[i]->m_fScreenRelativeX,
                                            mElements[i]->m_fScreenRelativeY, mElements[i]->m_bUseSafeZone);
        }
        else
        {
            FLRenderer::AddInterfaceElement(mViewport, mElements[i], mElements[i]->m_fScreenRelativeX,
                                            mElements[i]->m_fScreenRelativeY, mElements[i]->m_bUseSafeZone);
        }
    }
}

void IFScreen::AddToScreen(RedScreenGroupElement* pElement)
{
    if (mNumElements < 256)
    {
        mElements[mNumElements++] = pElement;
    }
}

IFScreen* IFScreen::Find(unsigned int uiName)
{
    for (PblList<IFScreen>::Itor it = sAllScreensList.Begin(); it != sAllScreensList.End(); ++it)
    {
        if (it->mName == uiName)
        {
            return it;
        }
    }
    return 0;
}

void IFScreen::RemoveFromRedScreen()
{
    for (int i = 0; i < mNumElements; i++)
    {
        mElements[i]->Visible(false);
        if (mViewport == -1)
        {
            FLRenderer::RemoveInterfaceElement(mElements[i]);
        }
        else
        {
            FLRenderer::RemoveInterfaceElement(mViewport, mElements[i]);
        }
    }
}

void IFScreen::Visible(bool bVisible)
{
    for (int i = 0; i < mNumElements; i++)
    {
        mElements[i]->Visible(bVisible);
    }
}
