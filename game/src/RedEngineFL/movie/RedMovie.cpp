#include "RedMovie.h"

#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "SoundFL/source/sndbus.h"

#include <stdlib.h>

namespace FLRenderer
{
void AddInterfaceElement(RedScreenGroupElement* pElement, float fX, float fY,
                         bool bUseSafeZone);
}

RedMovie::Properties::Properties()
    : mHashID(0), mMovieID(0), mFadeInTime(0.0f), mFadeOutTime(0.0f), mSelList(&mList),
      mPrevSegmentInfo(0), mFlags(0)
{
    sPropertyList.Add(this, this);
}

RedMovie::RedMovie()
    : mPlayTime(0.0f), mNumLoops(0), mPropertiesCur(0), mSegmentCur(0), mPropertiesPrev(0),
      mPropertiesNext(0), mSegmentNext(0), mPosX(0), mPosY(0), mWidth(0), mHeight(0),
      mAudioBus(0), mChangedSegmentTime(0.0f), mCurSubtitles(0), mDisplaySubtitle(0), mFlags(0)
{
    SetNotifyCallback(MovieNotification, this);
    mTextures.Clear();
    mFadeTextures.Clear();

    FLRenderer::AddInterfaceElement(&mSubtitleGroup, RedInterfaceScreen::LEFT,
                                    RedInterfaceScreen::TOP, false);

    mSubtitleGroup.AddElement(&mSubtitles);

    if (0.75f > RedRenderer::GetScreenAspectRatio())
    {
        mSubtitleGroup.SetUsePerspectiveHack(true);
    }

    mSubtitles.Enable(true);
}

RedMovie::SegmentInfo::SegmentInfo(unsigned int uiHashID, float fPlayProbability, int iNumLoops,
                                   PblList<SegmentInfo>& list)
    : mHashID(uiHashID), mPlayProbability(fPlayProbability), mNumLoops(iNumLoops)
{
    list.Add(this, this);
}

RedMovie::SegmentSubtitles::SegmentSubtitles()
    : mSegmentID(0), mSubtitles(0), mSelSubtitles(0), mNumSubtitles(0), mColor(RedColor::YELLOW)
{
    sList.Add(this, this);
}

RedMovie::~RedMovie()
{
    if (IsOpen())
    {
        Close();
    }
}

PblList<RedMovie::SegmentSubtitles> RedMovie::SegmentSubtitles::sList;

PblList<RedMovie::Properties> RedMovie::Properties::sPropertyList;

PblRandom RedMovie::Properties::sRandom;

bool RedMovie::sSubtitlesEnabled;

void RedMovie::Close()
{
    Stop(true);
    RedMoviePlayer::Close();
}

int RedMovie::Subtitle::CompareSearch(const void* pKey, const void* pElement)
{
    const float fTime = *(const float*)pKey;
    const Subtitle* pSubtitle = (const Subtitle*)pElement;

    if (fTime >= pSubtitle->mEnableTime && fTime <= pSubtitle->mDisableTime)
    {
        return 0;
    }
    return (int)((fTime - pSubtitle->mEnableTime) * 100.0f);
}

int RedMovie::Subtitle::CompareSort(const void* pElement1, const void* pElement2)
{
    return (int)(((const Subtitle*)pElement1)->mEnableTime -
                 ((const Subtitle*)pElement2)->mEnableTime);
}

RedMovie::Properties::~Properties()
{
    GetList()->Remove(this);
    for (PblList<SegmentInfo>::Itor it(*mSelList); it != mSelList->End();)
    {
        SegmentInfo* pInfo = it;
        ++it;
        delete pInfo;
    }
}

RedMovie::SegmentInfo::~SegmentInfo()
{
    GetList()->Remove(this);
}

RedMovie::SegmentSubtitles::~SegmentSubtitles()
{
    GetList()->Remove(this);
    FreeSubtitles();
}

void RedMovie::Properties::DestroyAll()
{
    while (sPropertyList.GetCount())
    {
        delete sPropertyList.GetFirst()->_pObject;
    }
}

void RedMovie::SegmentSubtitles::DestroyAll()
{
    while (sList.GetCount())
    {
        delete sList.GetFirst()->_pObject;
    }
}

void RedMovie::DestroyAll()
{
    Properties::DestroyAll();
    SegmentSubtitles::DestroyAll();
}

const RedMovie::Properties* RedMovie::Properties::FindByHashID(unsigned int uiHashID)
{
    for (PblList<Properties>::Itor it(sPropertyList); it != sPropertyList.End(); ++it)
    {
        if (it->GetHashID() == uiHashID)
        {
            return it;
        }
    }
    return 0;
}

const RedMovie::SegmentSubtitles* RedMovie::SegmentSubtitles::FindBySegmentID(
    unsigned int uiSegmentID)
{
    for (PblList<SegmentSubtitles>::Itor it(sList); it; ++it)
    {
        const SegmentSubtitles* pSubtitles = it;
        if (uiSegmentID == pSubtitles->GetSegmentID())
        {
            return pSubtitles;
        }
    }
    return 0;
}

void RedMovie::Flush(bool bFlushPlayer)
{
    const RedTexture* pLocked = 0;
    const RedTexture* pTexture = 0;
    do
    {
        UnlockTexture(pTexture);
        pTexture = pLocked;
        pLocked = LockTexture();
    } while (pLocked);

    if (!pTexture)
    {
        pTexture = mTextures.GetRecent();
    }

    if (pTexture)
    {
        const RedTexture* pOut;
        do
        {
            pOut = mFadeTextures.Flow(pTexture);
            UnlockTexture(pOut);
        } while (pOut != pTexture);
    }

    if (bFlushPlayer)
    {
        RedMoviePlayer::Flush();
    }
}

void RedMovie::FlushPipe(RedPipePointer<const RedTexture*, 1>& pipe)
{
    const RedTexture* pTexture;
    while ((pTexture = pipe.Flow(0)) != 0)
    {
        UnlockTexture(pTexture);
    }
}

void RedMovie::SegmentSubtitles::FreeSubtitles()
{
    if (mSubtitles)
    {
        delete[] mSubtitles;
        mSelSubtitles = 0;
        mSubtitles = 0;
        mNumSubtitles = 0;
    }
}

RedColor RedMovie::SegmentSubtitles::GetColor() const
{
    return mColor;
}

float RedMovie::Properties::GetFadeInTime() const
{
    return mFadeInTime;
}

float RedMovie::Properties::GetFadeOutTime() const
{
    return mFadeOutTime;
}

unsigned int RedMovie::SegmentSubtitles::GetFontID() const
{
    return mFontID;
}

unsigned int RedMovie::Properties::GetHashID() const
{
    return mHashID;
}

unsigned int RedMovie::SegmentInfo::GetHashID() const
{
    return mHashID;
}

unsigned int RedMovie::Properties::GetMovieID() const
{
    return mMovieID;
}

int RedMovie::SegmentInfo::GetNumLoops() const
{
    return mNumLoops;
}

const RedMovie::Properties* RedMovie::GetProperties() const
{
    return mPropertiesCur;
}

bool RedMovie::GetPropertiesScheduled(const Properties* const pProperties) const
{
    if (pProperties == GetProperties())
    {
        return true;
    }

    if (!mPropertyQueue.IsEmpty())
    {
        const unsigned short usNumItems = mPropertyQueue.GetNumItems();
        for (unsigned short i = 0; i < usNumItems; ++i)
        {
            if (pProperties == *mPropertyQueue.Peek(i))
            {
                return true;
            }
        }
    }
    return false;
}

unsigned int RedMovie::SegmentSubtitles::GetSegmentID() const
{
    return mSegmentID;
}

const RedMovie::SegmentInfo* RedMovie::Properties::GetSegmentInfo() const
{
    if (mPrevSegmentInfo && (mFlags & 1))
    {
        PblList<SegmentInfo>::Itor itNext(mPrevSegmentInfo);
        ++itNext;
        if (itNext == mSelList->End())
        {
            itNext = mSelList->Begin();
        }
        mPrevSegmentInfo = itNext;
        if (mPrevSegmentInfo)
        {
            return mPrevSegmentInfo;
        }
    }

    PblList<SegmentInfo>::Itor it(*mSelList);
    SegmentInfo* pSegmentInfo = it;
    const float fRandom = sRandom.GetFloat();
    for (; it != mSelList->End(); ++it)
    {
        pSegmentInfo = it;
        if (fRandom >= it->GetPlayProbability())
        {
            break;
        }
    }
    mPrevSegmentInfo = pSegmentInfo;
    return pSegmentInfo;
}

const RedMovie::Subtitle* RedMovie::SegmentSubtitles::GetSubtitle(float fTime) const
{
    return (const Subtitle*)bsearch(&fTime, mSubtitles, mNumSubtitles, sizeof(Subtitle),
                                    Subtitle::CompareSearch);
}

bool RedMovie::IsOpen() const
{
    return RedMoviePlayerBase::IsOpen();
}

bool RedMovie::IsPlaying() const
{
    return (mFlags & flags_Playing) != 0;
}

void RedMovie::LoadSubtitles(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('D', 'A', 'T', 'A'))
        {
            continue;
        }

        const unsigned int uiClass = (unsigned int)child._pFile->Read32();
        child = chunk.ReadNextChild();
        if (uiClass == 0x1dcef1fe || uiClass == 0xe396fe20)
        {
            (new SegmentSubtitles)->Read(child);
        }
    }
}

void RedMovie::Load(PblFileChunk& chunk, bool bOne)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('D', 'A', 'T', 'A'))
        {
            continue;
        }

        const unsigned int uiClass = (unsigned int)child._pFile->Read32();
        child = chunk.ReadNextChild();

        switch (uiClass)
        {
        case 0xb0e44c26:
        case 0xaef39ccf:
            (new Properties)->Read(child);
            break;
        case 0x1dcef1fe:
        case 0xe396fe20:
            (new SegmentSubtitles)->Read(child);
            break;
        default:
            continue;
        }

        if (bOne)
        {
            break;
        }
    }
}

void RedMovie::Loop(const SegmentInfo* const pSegmentInfo)
{
    if (pSegmentInfo->GetNumLoops() == -1 || (int)mNumLoops < pSegmentInfo->GetNumLoops())
    {
        ++mNumLoops;
        mPropertiesNext = mPropertiesPrev;
        mSegmentNext = (SegmentInfo*)pSegmentInfo;
    }
    else if (mFlags & flags_Loop)
    {
        Play(mPropertiesPrev, true);
    }
}

void RedMovie::MovieNotification(RedMoviePlayerBase* pPlayer, NotifyType eType, void* pData)
{
    RedMovie* pMovie = (RedMovie*)pData;
    const SegmentInfo* pSegmentInfo = pMovie->mSegmentCur;
    bool bEmpty = pMovie->mPropertyQueue.IsEmpty();

    switch (eType)
    {
    case notifyType_BufferingComplete:
        if (!bEmpty)
        {
            if ((*pMovie->mSegmentInfoQueue.Peek(0))->GetHashID() !=
                pPlayer->GetCurrentSegment()->GetHashID())
            {
                return;
            }

            pMovie->mPropertyQueue.Get(pMovie->mPropertiesPrev);
            pMovie->mSegmentInfoQueue.Get(pSegmentInfo);
        }
        if (pMovie->mPropertyQueue.GetNumItems() == 0)
        {
            pMovie->Loop(pSegmentInfo);
        }
        break;

    case notifyType_End:
    case notifyType_Discontinuity:
        if (pMovie->mNumLoops)
        {
            pMovie->mPropertyQueue.Add(pMovie->mPropertiesNext);
            pMovie->mSegmentInfoQueue.Add(pMovie->mSegmentNext);
            pMovie->mPropertiesNext = 0;
            pMovie->mSegmentNext = 0;
            bEmpty = false;
        }
        pMovie->UpdateCurrent();
        pMovie->Flush(false);
        pMovie->mFlags &= ~flags_Rendering;
        pMovie->mPlayTime = 0.0f;
        if (bEmpty)
        {
            pMovie->Stop(false);
        }
        break;
    }
}

bool RedMovie::Open(const char* const pFileName, int iHeap, int iUnused, unsigned int uiArg4,
                    unsigned int uiBufferSize, unsigned int uiReadSize,
                    unsigned int uiNumTextures)
{
    RedMoviePlayerBase::SetLooping(true);
    return RedMoviePlayer::Open(pFileName, uiNumTextures, iHeap, iUnused, uiArg4,
                                uiBufferSize == 0xffffffffu ? 0x40000 : uiBufferSize,
                                uiReadSize == 0xffffffffu ? 0x20000 : uiReadSize, 2);
}

bool RedMovie::PipeTextureExists(const RedTexture* pTexture) const
{
    return mTextures.Exists(pTexture) || mFadeTextures.Exists(pTexture);
}

void RedMovie::Play(const Properties* const pProperties, const SegmentInfo* const pSegmentInfo,
                    bool bResetLoops, bool bPlayAtEnd)
{
    const Segment* pSegment = GetInfo()->FindSegmentByHashID(pSegmentInfo->GetHashID());
    if (pSegment)
    {
        if (bResetLoops)
        {
            mNumLoops = 0;
        }

        mPropertyQueue.Add(pProperties);
        mSegmentInfoQueue.Add(pSegmentInfo);
        UpdateCurrent();
        SeekSegment(pSegment, bPlayAtEnd);

        if (GetPlayState() == playState_stopped)
        {
            Pause();
        }
        else
        {
            RedMoviePlayerBase::Play();
        }

        mFlags |= flags_Playing;
    }
    else
    {
        RedMoviePlayerBase::Stop();
    }
}

void RedMovie::Play(const Properties* const pProperties, bool bPlayAtEnd)
{
    const SegmentInfo* pSegmentInfo = pProperties->GetSegmentInfo();
    if (pSegmentInfo)
    {
        Play(pProperties, pSegmentInfo, !bPlayAtEnd, bPlayAtEnd);
    }
}

void RedMovie::Properties::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch ((unsigned int)child._pFile->Read32())
        {
        case 0x5083ecd9:
            child._pFile->Read8();
            SetFadeInTime(child._pFile->ReadFloat());
            break;
        case 0x4d5af670:
            child._pFile->Read8();
            SetCyclePlayback(child._pFile->Read32() > 0);
            break;
        case 0x0a8325f2:
            child = chunk.ReadNextChild();
            ReadSegments(child);
            mSelList = &mList;
            break;
        case 0x798dc484:
            child._pFile->Read8();
            SetFadeOutTime(child._pFile->ReadFloat());
            break;
        case 0x8d39bde6:
            child._pFile->Read8();
            mHashID = child._pFile->Read32();
            break;
        case 0xaef39ccf:
            child._pFile->Read8();
            SetMovieID(child._pFile->Read32());
            break;
        case 0xca04efe0:
        {
            child._pFile->Read8();
            const Properties* pBase = FindByHashID(child._pFile->Read32());
            if (pBase)
            {
                SetMovieID(pBase->GetMovieID());
                SetFadeInTime(pBase->GetFadeInTime());
                SetFadeOutTime(pBase->GetFadeOutTime());
                mSelList = pBase->mSelList;
            }
            break;
        }
        }
    }
}

void RedMovie::SegmentSubtitles::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch ((unsigned int)child._pFile->Read32())
        {
        case 0x274e1290:
            child._pFile->Read8();
            mFontID = child._pFile->Read32();
            break;
        case 0x09836605:
            child = chunk.ReadNextChild();
            ReadSubtitles(child);
            break;
        case 0x3d7e6258:
        {
            const char cNumValues = child._pFile->Read8();
            mColor.r = cNumValues >= 1 ? (unsigned char)child._pFile->ReadFloat() : 0xff;
            mColor.g = cNumValues >= 2 ? (unsigned char)child._pFile->ReadFloat() : 0xff;
            mColor.b = cNumValues >= 3 ? (unsigned char)child._pFile->ReadFloat() : 0xff;
            mColor.a = cNumValues >= 4 ? (unsigned char)child._pFile->ReadFloat() : 0xff;
            break;
        }
        case 0xf3c342e6:
            child._pFile->Read8();
            mSegmentID = child._pFile->Read32();
            break;
        }
    }
}

void RedMovie::Properties::ReadSegments(PblFileChunk& chunk)
{
    float fTotalProbability = 0.0f;
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if ((unsigned int)child._pFile->Read32() != 0xf3c342e6  )
        {
            continue;
        }

        child._pFile->Read8();
        const unsigned int uiHashID = child._pFile->Read32();
        const float fProbability = child._pFile->ReadFloat();
        const float fNumLoops = child._pFile->ReadFloat();
        fTotalProbability += fProbability;
        new SegmentInfo(uiHashID, fTotalProbability, (int)fNumLoops, mList);
    }

    if (fTotalProbability > 0.0f)
    {
        for (PblList<SegmentInfo>::Itor it(mList); it != mList.End(); ++it)
        {
            SegmentInfo& info = *it;
            info.mPlayProbability = 1.0f - info.mPlayProbability / fTotalProbability;
        }
    }
}

void RedMovie::SegmentSubtitles::ReadSubtitles(PblFileChunk& chunk)
{
    unsigned int uiNumSubtitles = 0;
    Subtitle subtitles[256];

    FreeSubtitles();

    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if ((unsigned int)child._pFile->Read32() != 0x115bfcb9  )
        {
            continue;
        }

        child._pFile->Read8();
        const unsigned int uiStringID = child._pFile->Read32();
        const float fStart = child._pFile->ReadFloat();
        const float fDuration = child._pFile->ReadFloat();
        if (uiNumSubtitles < 256)
        {
            subtitles[uiNumSubtitles++].Init(uiStringID, fStart, fStart + fDuration);
        }
    }

    if (uiNumSubtitles)
    {
        mSubtitles = new Subtitle[uiNumSubtitles];
        if (mSubtitles)
        {
            for (unsigned int i = 0; i < uiNumSubtitles; ++i)
            {
                const Subtitle& rSource = subtitles[i];
                mSubtitles[i].Init(rSource.mStringID, rSource.mEnableTime, rSource.mDisableTime);
            }
            mSelSubtitles = mSubtitles;
            mNumSubtitles = uiNumSubtitles;
            qsort(mSubtitles, uiNumSubtitles, sizeof(Subtitle), Subtitle::CompareSort);
        }
    }
}

void RedMovie::Render()
{
    if (!IsPlaying())
    {
        return;
    }

    if (GetPlayState() != playState_playing)
    {
        const RedTexture* pTexture = mTextures.Flow(mTextures.GetRecent());
        if (pTexture)
        {
            RedMoviePlayer::Render(pTexture, mPosX, mPosY, mWidth, mHeight, 0x80);
        }
        return;
    }

    const Properties* pProperties = GetProperties();

    const RedTexture* pFadeTexture = mFadeTextures.Peek(0);
    if (pFadeTexture)
    {
        if (mPropertiesPrev && mPropertiesPrev->GetFadeOutTime() > mPlayTime)
        {
            const float fFade = 1.0f - mPlayTime / mPropertiesPrev->GetFadeOutTime();
            mFadeTextures.Flow(pFadeTexture);

            const float fAlpha = fFade * 255.0f;
            const float fClamped = 0.0f > fAlpha ? 0.0f : (fAlpha > 255.0f ? 255.0f : fAlpha);
            RedMoviePlayer::Render(pFadeTexture, mPosX, mPosY, mWidth, mHeight,
                                   (unsigned char)fClamped);
        }
        else
        {
            UnlockTexture(mFadeTextures.Flow(0));
        }
    }

    const RedTexture* pTexture = LockTexture();

    unsigned char ucAlpha = 0xff;
    if (pProperties->GetFadeInTime() > mPlayTime)
    {
        const float fAlpha = mPlayTime / pProperties->GetFadeInTime() * 255.0f;
        const float fClamped = 0.0f > fAlpha ? 0.0f : (fAlpha > 255.0f ? 255.0f : fAlpha);
        ucAlpha = (unsigned char)fClamped;
    }

    if (!pTexture)
    {
        pTexture = mTextures.GetRecent();
    }
    else
    {
        mFlags |= flags_Rendering;
    }

    if (pTexture)
    {
        RedMoviePlayer::Render(pTexture, mPosX, mPosY, mWidth, mHeight, ucAlpha);
        if (mNumTextures > 1)
        {
            pTexture = mTextures.Flow(pTexture);
        }
        UnlockTexture(pTexture);
    }
}

void RedMovie::SetAudioBus(Snd::Bus* pBus)
{
    mAudioBus = pBus;
}

void RedMovie::Properties::SetCyclePlayback(bool bCycle)
{
    if (bCycle)
    {
        mFlags |= 1;
    }
    else
    {
        mFlags &= ~1;
    }
}

void RedMovie::SetDimensions(int iX, int iY, unsigned int uiWidth, unsigned int uiHeight,
                             bool bSafeArea)
{
    mPosX = iX;
    mPosY = iY;
    mWidth = uiWidth;
    mHeight = uiHeight;

    float fLeft, fTop, fRight, fBottom;
    if (bSafeArea)
    {
        RedInterfaceScreen::s_screenFull.GetSafeArea(fLeft, fTop, fRight, fBottom);
    }
    else
    {
        fLeft = (float)iX;
        fTop = (float)iY;
        fRight = (float)(int)uiWidth + fLeft;
        fBottom = (float)(int)uiHeight + fTop;
    }

    float fWidth = fRight - fLeft;
    float fHeight = fBottom - fTop;

    mSubtitles.SetPosition(fLeft > (float)mPosX ? fLeft : (float)mPosX,
                           fTop > (float)mPosY ? fTop : (float)mPosY);
    mSubtitles.SetTextAlign(RedTextElement::TEXT_HALIGN_CENTER,
                            RedTextElement::TEXT_VALIGN_BOTTOM);

    if (!((float)mHeight > fHeight))
    {
        fHeight = (float)mHeight;
    }
    if (!((float)mWidth > fWidth))
    {
        fWidth = (float)mWidth;
    }
    mSubtitles.SetTextBox((unsigned int)fWidth, (unsigned int)fHeight);
}

void RedMovie::Properties::SetFadeInTime(float fTime)
{
    mFadeInTime = fTime;
}

void RedMovie::Properties::SetFadeOutTime(float fTime)
{
    mFadeOutTime = fTime;
}

void RedMovie::SetLooping(bool bLoop)
{
    if (bLoop)
    {
        mFlags |= flags_Loop;
    }
    else
    {
        mFlags &= ~flags_Loop;
    }
}

void RedMovie::Properties::SetMovieID(unsigned int uiMovieID)
{
    mMovieID = uiMovieID;
}

void RedMovie::Stop(bool bUpdate)
{
    FlushPipe(mTextures);
    FlushPipe(mFadeTextures);
    mPropertyQueue.Empty(0, 0);
    mSegmentInfoQueue.Empty(0, 0);
    UpdateCurrent();
    RedMoviePlayerBase::Stop();

    if (bUpdate)
    {
        RedMoviePlayer::Update();
    }

    mFlags &= ~(flags_Playing | flags_Rendering);
    mPlayTime = 0.0f;
    mPropertiesCur = 0;
    mSegmentCur = 0;
    mPropertiesPrev = 0;
    mCurSubtitles = 0;
    mDisplaySubtitle = 0;
    mSubtitleGroup.Enable(false);
}

void RedMovie::SubtitlesEnable(bool bEnable)
{
    sSubtitlesEnabled = bEnable;
}

void RedMovie::UnlockTexture(const RedTexture* const pTexture)
{
    if (pTexture && !PipeTextureExists(pTexture))
    {
        RedMoviePlayerBase::UnlockTexture(pTexture);
    }
}

void RedMovie::Update(float fDeltaTime)
{
    Properties::sRandom.GetInt();

    RedMoviePlayer::Update();
    mChangedSegmentTime = 0.0f;

    if (IsPlaying())
    {
        if (mAudioBus)
        {
            SetGain(mAudioBus->mFinalGain);
        }

        if (mCurSubtitles)
        {
            const Subtitle* pSubtitle = mCurSubtitles->GetSubtitle(GetPlaybackTime());
            if (mDisplaySubtitle != pSubtitle)
            {
                const unsigned short* pText = 0;
                if (pSubtitle)
                {
                    pText = RedLocalizeDB::Find(pSubtitle->mStringID, false);
                }
                if (pText)
                {
                    mSubtitles.SetText(pText, true);
                }
                mSubtitleGroup.Enable(pText && sSubtitlesEnabled);
                mDisplaySubtitle = (Subtitle*)pSubtitle;
            }
        }
        else
        {
            mSubtitleGroup.Enable(false);
        }

        switch (GetPlayState())
        {
        case playState_stopped:
            mSubtitleGroup.Enable(false);
            mSubtitles.SetText((const unsigned short*)0, true);
            break;
        case playState_paused:
            RedMoviePlayerBase::Play();
            break;
        case playState_playing:
            if (mFlags & flags_Rendering)
            {
                mPlayTime = fDeltaTime + mPlayTime;
            }
            break;
        }
    }
    else
    {
        mSubtitleGroup.Enable(false);
    }
}

void RedMovie::UpdateCurrent()
{
    mPropertiesCur = mPropertyQueue.IsEmpty() ? 0 : (Properties*)*mPropertyQueue.Peek(0);
    mSegmentCur = mSegmentInfoQueue.IsEmpty() ? 0 : (SegmentInfo*)*mSegmentInfoQueue.Peek(0);
    mCurSubtitles = mSegmentCur ? (SegmentSubtitles*)SegmentSubtitles::FindBySegmentID(
                                      mSegmentCur->GetHashID())
                                : 0;
    mDisplaySubtitle = 0;

    if (mCurSubtitles)
    {
        mSubtitles.SetColor(mCurSubtitles->GetColor());
        const RedFont* pFont = RedFont::Find(mCurSubtitles->GetFontID());
        if (!pFont)
        {
            pFont = RedFont::Find(RedFont::GAMEFONT_TINY);
        }
        mSubtitles.SetFont(pFont);
    }
}
