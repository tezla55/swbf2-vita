#include <math.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblRegion.h"
#include "sndi3dl2reverbpreset.h"
#include "sndspace.h"

namespace Snd
{

Space Space::smDefaultSpace;

PblListSingle Space::smSpaceList;

FreeList Space::Connected::smFreeList(8, 1, true, 8);

FreeList Space::smFreeList(sizeof(Space), 1, true, 8);

bool Space::Open()
{
    smDefaultSpace.mHashID = 0x933B5BDEu  ;
    smDefaultSpace.mPriority = -1.0f;
    return true;
}

Space* __cdecl Space::GetSpace(const ::PblVector3& rPos)
{
    Space* pBest = &smDefaultSpace;

    for (PblListSingle::Node* pNode = smSpaceList.mHead.mNext;
         pNode != &smSpaceList.mHead;
         pNode = pNode->mNext)
    {

        Space* const pSpace = (Space*)pNode->GetObjectA(&smSpaceList, offsetof(Space, mNode));

        if (pSpace->mPriority > pBest->mPriority)
        {
            if (pSpace->IsPointInside(rPos, 0.0f))
            {
                pBest = pSpace;
            }
        }
    }
    return pBest;
}

bool Space::IsPointInside(const ::PblVector3& rPoint, float fRadius) const
{
    if (mList.IsEmpty())
    {
        if (this == &smDefaultSpace)
        {
            return GetSpace(rPoint) == &smDefaultSpace;
        }
        return false;
    }

    const bool bHasRadius = fRadius > 0.0f;
    float fDistance = 0.0f;

    for (const PblListSingle::Node* pNode = mList.GetFirst();
         pNode != mList.GetTerminator();
         pNode = pNode->GetNext())
    {
        const PblRegion* const pRegion = (const Space::Region*)(
            pNode->GetObjectA(&mList, offsetof(Space::Region, mSpaceNode)));

        ::PblVector3 vDelta;

        if (bHasRadius)
        {
            vDelta = pRegion->mMatrix.GetTranslation() - rPoint;

            fDistance = LengthEst(vDelta);

            if (fRadius >= fDistance)
            {
                return true;
            }
        }

        if (pRegion->IsPointInside(rPoint))
        {
            return true;
        }

        if (bHasRadius)
        {
            const float fScale = 1.0f / fDistance;
            const ::PblVector3 vProbe = rPoint + vDelta * fScale * fRadius;
            if (pRegion->IsPointInside(vProbe))
            {
                return true;
            }
        }
    }
    return false;
}

void Space::CalculateObstructionOcclusion(SourceI3DL2* pSource,
                                          float& rfObstructionHFGain,
                                          float& rfOcclusionHFGain,
                                          float& rfObstructionLFRatio,
                                          float& rfOcclusionLFRatio,
                                          bool bInsideSpace) const
{
    if (bInsideSpace)
    {
        rfObstructionHFGain = 1.0f;
        rfObstructionLFRatio = 1.0f;
        rfOcclusionHFGain = 1.0f;
        rfOcclusionLFRatio = 1.0f;
        return;
    }

    const Space* const pSourceSpace = pSource->mSpace;
    float fGainFactor = 1.0f;

    for (const PblListSingle::Node* pNode = mConnected.mHead.mNext;
         pNode != &mConnected.mHead;
         pNode = pNode->mNext)
    {

        const Connected* const pConnected =
            (const Connected*)((const ObjectList::Node*)pNode)->mObject;
        if (pConnected->mSpace == pSourceSpace)
        {
            fGainFactor = pConnected->mGainFactor;
            break;
        }
    }

    rfObstructionHFGain = 1.0f - (1.0f - mObstructionHFGain) * fGainFactor;
    rfObstructionLFRatio = mObstructionLFRatio * fGainFactor;
    rfOcclusionHFGain = 1.0f - (1.0f - mOcclusionHFGain) * fGainFactor;
    rfOcclusionLFRatio = mOcclusionLFRatio * fGainFactor;
}

void Space::SetupSource(SourceI3DL2* pSource, bool bInsideSpace) const
{
    float fObstructionHFGain;
    float fOcclusionHFGain;
    float fObstructionLFRatio;
    float fOcclusionLFRatio;
    CalculateObstructionOcclusion(pSource, fObstructionHFGain, fOcclusionHFGain,
                                  fObstructionLFRatio, fOcclusionLFRatio,
                                  bInsideSpace);

    pSource->mFlags |= (unsigned short)(SourceI3DL2::flags_obstructionHFGain
                                        | SourceI3DL2::flags_obstructionLFRatio
                                        | SourceI3DL2::flags_occlusionHFGain
                                        | SourceI3DL2::flags_occlusionLFRatio);
    pSource->mObstructionHFGain = fObstructionHFGain;
    pSource->mObstructionLFRatio = fObstructionLFRatio;
    pSource->mOcclusionHFGain = fOcclusionHFGain;
    pSource->mOcclusionLFRatio = fOcclusionLFRatio;

    pSource->SetDirectGain(mDirectGain);
    pSource->SetDirectHFGain(mDirectHFGain);
    pSource->SetRoomGain(mRoomGain);
    pSource->SetRoomHFGain(mRoomHFGain);
    pSource->SetRoomRollOff(mRoomRollOffFactor);
}

void Space::SetupSourceInterpolated(SourceI3DL2Interpolated* pSource,
                                    bool bInsideSpace) const
{
    float fObstructionHFGain;
    float fOcclusionHFGain;
    float fObstructionLFRatio;
    float fOcclusionLFRatio;
    CalculateObstructionOcclusion(pSource, fObstructionHFGain, fOcclusionHFGain,
                                  fObstructionLFRatio, fOcclusionLFRatio,
                                  bInsideSpace);

    pSource->SetObstructionHFGain(fObstructionHFGain);
    pSource->SetObstructionLFRatio(fObstructionLFRatio);
    pSource->SetOcclusionHFGain(fOcclusionHFGain);
    pSource->SetOcclusionLFRatio(fOcclusionLFRatio);

    pSource->SetDirectGain(mDirectGain);
    pSource->SetDirectHFGain(mDirectHFGain);
    pSource->SetRoomGain(mRoomGain);
    pSource->SetRoomHFGain(mRoomHFGain);
    pSource->SetRoomRollOff(mRoomRollOffFactor);
}

Space::~Space()
{

    mList.mHead.mNext = &mList.mHead;

    while (!mConnected.IsEmpty())
    {
        Connected* const pConnected =
            (Connected*)((ObjectList::Node*)mConnected.mHead.mNext)->mObject;

        mConnected.Remove(pConnected);
        Connected::smFreeList.Free(pConnected);
    }

    if (mReverbPreset != 0)
    {
        mReverbPreset = 0;
    }

}

void __cdecl Space::operator delete(void* p)
{
    smFreeList.Free(p);
}

Space* __cdecl Space::Find(unsigned int uiHashID)
{
    for (PblListSingle::Node* pNode = smSpaceList.mHead.mNext;
         pNode != &smSpaceList.mHead; pNode = pNode->mNext)
    {
        Space* const pSpace = (Space*)pNode->GetObjectA(&smSpaceList, offsetof(Space, mNode));
        if (pSpace->mHashID == uiHashID)
        {
            return pSpace;
        }
    }
    return 0;
}

void Space::SetReverbPreset(I3DL2ReverbPreset* const pPreset)
{
    if (mReverbPreset)
    {
        mReverbPreset = 0;
    }
    if (pPreset)
    {
        mReverbPreset = pPreset;
    }
}

void Space::ConnectSpace(Space* const pSpace, float fGainFactor)
{
    if (mConnected.FindByObject(pSpace))
    {
        return;
    }

    Connected* const pConnected = (Connected*)Connected::smFreeList.Alloc();
    if (pConnected)
    {
        pConnected->mSpace = pSpace;
        pConnected->mGainFactor = fGainFactor;
        mConnected.Add(pConnected);
    }
}

void Space::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        const unsigned int uiID = child._pFile->Read32();
        switch (uiID)
        {
        case 0x94E4E309u:
            child._pFile->Read8();
            mPriority = child._pFile->ReadFloat();
            break;
        case 0x8D39BDE6u:
            child._pFile->Read8();
            mHashID = child._pFile->Read32();
            break;
        case 0xABD36816u:
            child._pFile->Read8();
            SetReverbPreset(I3DL2ReverbPreset::Find(child._pFile->Read32()));
            break;
        case 0x148F0D58u:
        {
            PblFileChunk list = chunk.ReadNextChild();
            while (!list.IsDone())
            {
                PblFileChunk entry = list.ReadNextChild();
                if (entry._pFile->Read32() != 0x3553E285u  )
                {
                    continue;
                }
                entry._pFile->Read8();
                const unsigned int uiHashID = child._pFile->Read32();
                const float fGainFactor = child._pFile->ReadFloat();
                Space* const pOther = Find(uiHashID);
                if (pOther)
                {
                    ConnectSpace(pOther, fGainFactor);
                    pOther->ConnectSpace(this, fGainFactor);
                }
            }
            break;
        }
        default:
            SourceI3DL2::Read(child, uiID);
            break;
        }
    }
}

void __cdecl Space::Load(PblFileChunk& chunk, bool bOnce)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != 0x41544144u)
        {
            continue;
        }

        child._pFile->Read32();
        child = chunk.ReadNextChild();

        Space* const pSpace = new Space(true);
        pSpace->Read(child);
        if (smDefaultSpace.mHashID == pSpace->mHashID)
        {
            smDefaultSpace.SetReverbPreset((I3DL2ReverbPreset*)pSpace->mReverbPreset);
            smDefaultSpace.CopyParameters(*pSpace);
            delete pSpace;
        }
        if (bOnce)
        {
            break;
        }
    }
}

}

namespace Snd
{

void Space::Close()
{
}
}

namespace Snd
{

void __cdecl Space::DestroyAll()
{
    for (PblListSingle::Node* pNode = smSpaceList.mHead.mNext; pNode != &smSpaceList.mHead;)
    {
        Space* const pSpace = (Space*)((char*)pNode - offsetof(Space, mNode));
        pNode = pNode->mNext;
        delete pSpace;
    }
    smDefaultSpace.mReverbPreset = 0;
}
}
