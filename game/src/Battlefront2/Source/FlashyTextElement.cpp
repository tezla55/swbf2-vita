#include "FlashyTextElement.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/PC/pcRedPrimitive.h"
#include "RedEngineFL/Graphics/PC/pcRedShader.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Graphics/PC/Shaders/pcInterfaceShader.h"
#include "RedEngineFL/Application/pc/pcRenderHelpers.h"

#include <string.h>

FlashyTextManager::FlashyTextManager()
{
}

FlashyTextManager sFlashyTextManagerInstance;

void FlashyTextManager::Init(bool bMission)
{
    Thread* pThread = &sFlashyTextManagerInstance;
    if (bMission)
    {
        pThread->ActivateThread(0, PER_FRAME);
    }
    else
    {
        pThread->ActivateThread(0, PER_TURN);
    }
}

static float cStateTimes[6] = { 0.0f, 0.1f, 0.05f, 0.05f, 0.15f, 0.15f };

FlashyTextElement::FlashyTextElement(const char* pcName)
    : RedTextElement(pcName)
{
    CommonConstructor();
    PlatformConstructor();
}

FlashyTextElement::~FlashyTextElement()
{
    Cleanup();
}

void FlashyTextElement::CommonConstructor()
{
    mState = FLASHY_STATE_DONE;
    mTime = 0.0f;
    mTimeDelay = 0.0f;
    mWidth = 0;
    mTail = 0;
    mTextYScale = 1.0f;
    mTextColor = RedColor::WHITE;
    mBGOffsetX = 0;
    mBGOffsetY = 0;
    mBGExpandX = 0;
    mBGExpandY = 0;
    mHashRight = 0;
    mHashMid = 0;
    mHashLeft = 0;
    mFlipped = false;
    mXFlipped = false;
    mRightJustifyBG = false;
    mDrawBG = false;
}

void FlashyTextElement::SetBackgroundSize(unsigned char cOffsetX, unsigned char cOffsetY, unsigned char cExpandX,
                                          unsigned char cExpandY)
{
    mBGOffsetX = cOffsetX - 12;
    mBGOffsetY = cOffsetY;
    mBGExpandX = cExpandX;
    mBGExpandY = cExpandY;
}

void FlashyTextElement::SetBackground(unsigned int uHashLeft, unsigned int uHashMid, unsigned int uHashRight)
{
    if (uHashLeft)
    {
        mDrawBG = true;
        mHashLeft = uHashLeft;
        mHashMid = uHashMid;
        mHashRight = uHashRight;
    }
    else
    {
        mDrawBG = false;
    }
}

extern "C" void Stage2Log(const char* fmt, ...);
void FlashyTextElement::RenderUsingContext(const PblMatrix& mContext, const RedColor& color)
{
    if (!GetFont())
    {

        static unsigned s_n = 0;
        if (s_n++ < 20)
        {
            char t[40]; unsigned i = 0;
            const unsigned short* w = m_text.GetData();
            for (; w && w[i] && i < sizeof(t) - 1; ++i) t[i] = (char)(w[i] < 128 ? w[i] : '?');
            t[i] = 0;
            Stage2Log("R0NOFONT flashy=%p text=\"%s\" n=%u", (void*)this, t, s_n);
        }
        return;
    }
    float fLeft, fTop, fRight, fBottom;
    GetRect(fLeft, fTop, fRight, fBottom);

    TextHAlignT eHAlign;
    TextVAlignT eVAlign;
    GetTextAlign(eHAlign, eVAlign);
    if (eHAlign != TEXT_HALIGN_LEFT)
    {
        float fTextWidth = fRight - fLeft;
        float fShift;
        if (mRightJustifyBG)
        {
            fShift = (mWidth ? (float)mWidth : fTextWidth) - fTextWidth;
        }
        else
        {
            fShift = ((mWidth ? (float)mWidth : fTextWidth) - fTextWidth) * 0.5f;
        }
        fRight -= fShift;
        fLeft -= fShift;
    }

    if (mDrawBG && mState > FLASHY_STATE_DELAY)
    {
        int iExpandX = mBGExpandX;
        float fX = (float)mBGOffsetX + fLeft - (float)iExpandX;
        int iExpandY = mBGExpandY;
        float fY = (float)mBGOffsetY + fTop - (float)iExpandY;
        float fWidth = (float)(iExpandX * 2) + (mWidth ? (float)mWidth : fRight - fLeft) + (float)mTail;
        float fHeight = (float)(iExpandY * 2) + (fBottom - fTop);
        if (mState == FLASHY_STATE_BG)
        {
            fWidth = mTime / cStateTimes[FLASHY_STATE_BG] * fWidth;
        }

        RedColor bgColor = color;
        if (mHashMid != 0x83245ab6   && m_eStyle != TEXT_STYLE_SELECTED)
        {
            bgColor = RedColor(0x96, 0x96, 0x96, color.a);
        }

        if (mXFlipped)
        {
            float fY1 = fHeight + fY;
            float fCapX = fHeight + fX;
            RenderBitmap(mContext, bgColor, mHashLeft, fCapX, fY, fX, fY1);
            float fMidX = fWidth + fX;
            RenderBitmap(mContext, bgColor, mHashMid, fMidX, fY, fCapX, fY1);
            if (mFlipped)
            {
                RenderBitmap(mContext, bgColor, mHashRight, fMidX + fHeight, fY1, fMidX, fY);
            }
            else
            {
                RenderBitmap(mContext, bgColor, mHashRight, fMidX + fHeight, fY, fMidX, fY1);
            }
        }
        else
        {
            float fCapX = fHeight + fX;
            float fY1 = fHeight + fY;
            if (mFlipped)
            {
                RenderBitmap(mContext, bgColor, mHashLeft, fX, fY1, fCapX, fY);
            }
            else
            {
                RenderBitmap(mContext, bgColor, mHashLeft, fX, fY, fCapX, fY1);
            }
            float fMidX = fWidth + fX;
            RenderBitmap(mContext, bgColor, mHashMid, fCapX, fY, fMidX, fY1);
            if (mFlipped)
            {
                RenderBitmap(mContext, bgColor, mHashRight, fMidX, fY1, fMidX + fHeight, fY);
            }
            else
            {
                RenderBitmap(mContext, bgColor, mHashRight, fMidX, fY, fMidX + fHeight, fY1);
            }
        }
    }

    float fCursor = 0.0f;
    if (mState == FLASHY_STATE_DELAY2 || mState == FLASHY_STATE_CURSOR)
    {
        if (mState == FLASHY_STATE_CURSOR)
        {
            fCursor = mTime / cStateTimes[FLASHY_STATE_CURSOR];
        }
        float fX = (fRight - fLeft) * fCursor + fLeft;
        RenderBitmap(mContext, color, 0xe336320f  , fX, fTop, (fBottom - fTop) + fX, fBottom);
    }

    if (mState >= FLASHY_STATE_EXPAND)
    {
        float fScale = 1.0f;
        if (mState == FLASHY_STATE_EXPAND)
        {
            fScale = mTime / cStateTimes[FLASHY_STATE_EXPAND];
        }

        PblMatrix mScaled = mContext;
        mScaled[1] = mContext[1] * fScale;
        mScaled.m[1][3] = 0.0f;
        mScaled.m[3][1] = mContext.m[3][1] - (1.0f - fScale) * 0.5f * (fBottom - fTop);

        RedColor fade = RedColor::WHITE;
        if (mState == FLASHY_STATE_ALPHAIN)
        {
            fade.a = (unsigned char)(int)(mTime / cStateTimes[FLASHY_STATE_ALPHAIN] * 255.0f);
        }

        RedColor textColor = mTextColor;
        if (!mDrawBG && m_eStyle == TEXT_STYLE_SELECTED)
        {
            float fGreen = color.a * 1.2f + 50.0f;
            if (!(255.0f > fGreen))
            {
                fGreen = 255.0f;
            }
            textColor = RedColor(0xff, (unsigned char)(int)fGreen, 100, 0xff);
        }

        RedTextElement::RenderUsingContext(mScaled, fade * textColor * color);
    }
}

void FlashyTextElement::StartFlashiness()
{
    mState = FLASHY_STATE_DELAY;
    mTime = 0.0f;
    if (!FlashyTextManager::IsElementActive(this))
    {
        FlashyTextManager::AddToUpdateList(this);
    }
}

bool FlashyTextElement::UpdateFlashiness(float fDeltaTime)
{
    mTime += fDeltaTime;
    cStateTimes[FLASHY_STATE_DELAY] = mTimeDelay;
    if (mTime >= cStateTimes[mState])
    {
        do
        {
            mTime -= cStateTimes[mState];
            mState = mState + 1;
            if (mState == FLASHY_STATE_DONE)
            {
                FlashyTextManager::RemoveFromUpdateList(this);
                break;
            }
        } while (mTime >= cStateTimes[mState]);
    }
    return true;
}

void FlashyTextManager::Clean()
{
    sFlashyTextManagerInstance.mFTEList.Clear();
}

bool FlashyTextManager::Update(float fDeltaTime)
{
    for (PblList<FlashyTextElement>::Itor it(sFlashyTextManagerInstance.mFTEList); (FlashyTextElement*)it; ++it)
    {
        it->UpdateFlashiness(fDeltaTime);
    }
    return true;
}

void FlashyTextManager::AddToUpdateList(FlashyTextElement* pElement)
{
    sFlashyTextManagerInstance.mFTEList.Add(&pElement->mNode, pElement);
}

void FlashyTextManager::RemoveFromUpdateList(FlashyTextElement* pElement)
{
    sFlashyTextManagerInstance.mFTEList.Remove(&pElement->mNode);
}

bool FlashyTextManager::IsElementActive(FlashyTextElement* pElement)
{
    return pElement->mNode.IsInList();
}
