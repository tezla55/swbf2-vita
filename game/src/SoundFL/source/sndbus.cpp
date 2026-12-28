extern "C" void Stage2Log(const char* fmt, ...);
#include "sndbus.h"

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"
#include "sndglobals.h"

namespace Snd
{

void Fader::Fade(float fLength, float fEndLevel, float fStartLevel)
{
    Stage2Log("FADE this=%p", (void*)this);
    mTimeElasped = 0.0f;

    mStartLevel = (fStartLevel == -1.0f) ? mGain : fStartLevel;

    mEndLevel = fEndLevel;
    mLength = fLength;
    Stage2Log("FADE done this=%p", (void*)this);
}

static inline Bus* BusFromNode(PblListSingle::Node* pNode)
{
    return reinterpret_cast<Bus*>(reinterpret_cast<char*>(pNode) - offsetof(Bus, mNode));
}

FreeList Bus::smFreeList(sizeof(Bus), 1, true, 8);

Bus Bus::smRootBus(0, 0x20FD0E45u  );

bool Bus::smBusSolo;

void Bus::Update(float fDeltaTime, bool bForce)
{
    const float fOldGain = Fader::mGain;
    Fader::Update(fDeltaTime);
    if (fOldGain != Fader::mGain || bForce)
    {
        UpdateFinalGain();
        bForce = true;
    }

    int s2w = 0;
    for (PblListSingle::Node* pNode = mSubBusList.mHead.mNext;
         pNode != &mSubBusList.mHead; pNode = pNode->mNext)
    {
        if ((++s2w & 0xFFFF) == 0)
        {
            Stage2Log("BUSWALK this=%p hash=%08x node=%p wire=%d", (void*)this,
                      mHashID, (void*)pNode, s2w);
        }
        Bus* const pSub = (Bus*)pNode->GetObjectA(&mSubBusList, offsetof(Bus, mNode));
        pSub->Update(fDeltaTime, bForce);
    }
}

void Bus::SetGain(float fGain, bool bStopFade)
{
    if (mFlags & flags_Mute)
    {
        return;
    }

    mGain = fGain;
    if (bStopFade)
    {
        Stop();
    }
    Fader::Update(0.0f);
    UpdateFinalGain();

    for (PblListSingle::Node* pNode = mSubBusList.mHead.mNext;
         pNode != &mSubBusList.mHead; pNode = pNode->mNext)
    {
        Bus* const pSub = (Bus*)pNode->GetObjectA(&mSubBusList, offsetof(Bus, mNode));
        pSub->Update(0.0f, true);
    }
}

void __cdecl Bus::MuteAll(Bus* pBus)
{
    if (!pBus)
    {
        pBus = &smRootBus;
    }

    for (PblListSingle::Itor itor(&pBus->mSubBusList);
         itor.GetNode() != pBus->mSubBusList.GetTerminator(); ++itor)
    {
        Bus* const pSub = BusFromNode(itor.GetNode());
        if (!(pSub->mFlags & flags_Solo))
        {
            pSub->SetGain(0.0f, true);
            pSub->mFlags |= flags_Mute;
        }
        MuteAll(pSub);
    }
}

void Bus::DestroySubBuses()
{
    for (;;)
    {
        PblListSingle::Node* const pNode = mSubBusList.mHead.mNext;
        Bus* const pBus = pNode == &mSubBusList.mHead ? 0 : BusFromNode(pNode);
        if (!pBus)
        {
            break;
        }
        delete pBus;
    }
}

Bus* Bus::AddSubBus(unsigned int uiHashID)
{
    Stage2Log("BUS AddSubBus parent=%08x child=%08x", mHashID, uiHashID);
    return new Bus(this, uiHashID);
}

Bus* Bus::FindSubBusByHashID(unsigned int uiHashID)
{
    if (mHashID == uiHashID)
    {
        return this;
    }

    for (PblListSingle::Node* pNode = mSubBusList.mHead.mNext;
         pNode != &mSubBusList.mHead; pNode = pNode->mNext)
    {
        Bus* const pSub = (Bus*)pNode->GetObjectA(&mSubBusList, offsetof(Bus, mNode));
        static int s2depth = 0;
        static int s2once = 0;
        if (s2depth < 250)
        {
            Stage2Log("BUSVISIT depth=%d sub=%p hash=%08x node=%p", s2depth,
                      (void*)pSub, pSub->mHashID, (void*)pNode);
        }
        if (s2depth > 4000)
        {
            if (!s2once)
            {
                s2once = 1;
                Stage2Log("BUSDEPTH over 4000, stopping the walk at sub=%p hash=%08x",
                          (void*)pSub, pSub->mHashID);
            }
            return 0;
        }
        ++s2depth;
        Bus* const pFound = pSub->FindSubBusByHashID(uiHashID);
        --s2depth;
        if (pFound)
        {
            return pFound;
        }
    }
    return 0;
}

Bus* Bus::FindByHashID(unsigned int uiHashID)
{
    Stage2Log("BUS FindByHashID %08x root=%p head=%p", uiHashID,
              (void*)&smRootBus, (void*)smRootBus.mSubBusList.mHead.mNext);
    return smRootBus.FindSubBusByHashID(uiHashID);
}

void Bus::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        switch ((unsigned int)child._pFile->Read32())
        {
        case 0x247DB064u:
            child._pFile->Read8();
            mAttenuateBus = FindByHashID(child._pFile->Read32());
            break;
        case 0x1B5426FEu:
            child._pFile->Read8();
            SetGain(Clamp(child._pFile->ReadFloat(), 0.0f, 1.0f), true);
            break;
        case 0x5BA00EF7u:
            child._pFile->Read8();
            mAttenuation = Clamp(child._pFile->ReadFloat(), 0.0f, 1.0f);
            break;
        case 0x8D39BDE6u:
            child._pFile->Read8();
            mHashID = child._pFile->Read32();
            break;
        case 0xD16089AAu:
            child._pFile->Read8();
            mAttenuationLeadInTime = child._pFile->ReadFloat();
            break;
        case 0xE9634B4Au:
            child._pFile->Read8();
            mFlags = (unsigned char)((mFlags & ~flags_Mute) | flags_Solo);
            smBusSolo = true;
            break;
        case 0xD6069F54u:
            child._pFile->Read8();
            SetGain(0.0f, true);
            mFlags |= flags_Mute;
            break;
        case 0xEACDFCFDu:
        {
            child._pFile->Read8();
            Bus* const pParent = FindByHashID(child._pFile->Read32());
            Stage2Log("BUS parent: this=%p hash=%08x node.next=%p parent=%p",
                      (void*)this, mHashID, (void*)mNode.mNext, (void*)pParent);
            mNode.Remove();
            Stage2Log("BUS parent: removed ok");
            pParent->mSubBusList.AddLast(&mNode);
            Stage2Log("BUS parent: added ok");
            mParentBus = pParent;
            UpdateFinalGain();
            break;
        }
        case 0xF247D163u:
            child._pFile->Read8();
            mAttenuationLeadOutTime = child._pFile->ReadFloat();
            break;
        }
    }

    if (smBusSolo)
    {
        for (Bus* pBus = mParentBus; pBus && pBus != &smRootBus; pBus = pBus->mParentBus)
        {
            pBus->mFlags |= flags_Solo;
        }
        MuteAll(0);
    }
}

void __cdecl Bus::Load(PblFileChunk& chunk, bool bOnce)
{
    Stage2Log("BUS Load enter root head=%p", (void*)smRootBus.mSubBusList.mHead.mNext);
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != 0x41544144u)
        {
            continue;
        }

        child._pFile->Read32();
        child = chunk.ReadNextChild();
        Bus* const pBus = smRootBus.AddSubBus(0);
        pBus->Read(child);
        if (bOnce)
        {
            break;
        }
    }
}

}
