#include "sndvoicevirtualmanager.h"

#include <stddef.h>

#include "sndvoicebase.h"
#include "sndvoicevirtual.h"

extern "C" { extern volatile int g_r0SndJobBusy; void R0SndJobGuard(const char* pcWhere, void* pCaller); }
#define R0SND_GUARD(where) do { if (__builtin_expect(g_r0SndJobBusy, 0)) R0SndJobGuard(where, __builtin_return_address(0)); } while (0)

namespace Snd
{

VoiceBase* VoiceVirtualManager::GetFreeVoice()
{
    for (PblListSingle::Itor itor(mVoiceList);
         itor.GetNode() != mVoiceList.GetTerminator(); ++itor)
    {
        VoiceBase* const pVoice = (VoiceBase*)itor.GetNode()->GetObjectA(
            &mVoiceList, offsetof(VoiceBase, mNode));
        if (!pVoice->GetLocked())
        {
            return pVoice;
        }
    }
    return 0;
}

void VoiceVirtualManager::InsertVoice(VoiceVirtual* pVoice)
{
    R0SND_GUARD("VoiceVirtualManager::InsertVoice");
    pVoice->mNode.mNode.Remove();
    pVoice->DetermineClosestListener();
    pVoice->CalculatePriority(false);
    mActiveList.Add(&pVoice->mNode);
}

void VoiceVirtualManager::RemoveVoice(VoiceVirtual* pVoice)
{
    R0SND_GUARD("VoiceVirtualManager::RemoveVoice");
    VoiceBase* pActive = pVoice->mVoice;
    if (pActive)
    {
        pActive->SourceTransport::Stop();
        pActive->SetSample(0);
        pVoice->SetVoice(0);
    }
    pVoice->mNode.mNode.Remove();
    mInactiveList.Add(&pVoice->mNode);
}

void VoiceVirtualManager::Update(float fDeltaTime)
{
    unsigned int uiNumActive = 0;

    PblListDoubleSorted::Itor itor = mInactiveList.Begin();
    while (itor.GetNode(&mInactiveList) != mInactiveList.GetTerminator())
    {
        PblListDoubleSorted::Node* pNode = itor.GetNode(&mInactiveList);
        VoiceVirtual* pVoice = (VoiceVirtual*)pNode->GetObjectA(&mInactiveList, offsetof(VoiceVirtual, mNode));
        ++itor;
        pVoice->Update(fDeltaTime);
    }

    for (itor = mActiveList.Begin(); itor.GetNode(&mActiveList) != mActiveList.GetTerminator(); ++itor)
    {
        PblListDoubleSorted::Node* pNode = itor.GetNode(&mActiveList);
        VoiceVirtual* pVoice = (VoiceVirtual*)pNode->GetObjectA(&mActiveList, offsetof(VoiceVirtual, mNode));
        pVoice->DetermineClosestListener();
        pVoice->CalculatePriority(false);
        ++uiNumActive;
    }

    if (uiNumActive > mNumManagedVoices)
    {
        mActiveList.Sort();
    }

    for (itor = mActiveList.End(); itor.GetNode(&mActiveList) != mActiveList.GetTerminator();)
    {
        --uiNumActive;
        PblListDoubleSorted::Node* pNode = itor.GetNode(&mActiveList);
        VoiceVirtual* pVoice = (VoiceVirtual*)pNode->GetObjectA(&mActiveList, offsetof(VoiceVirtual, mNode));
        VoiceBase* pHardwareVoice = pVoice->GetVoice();
        --itor;
        if (uiNumActive < mNumManagedVoices)
        {
            if (!pHardwareVoice)
            {
                pVoice->SetVoice(GetFreeVoice());
            }
        }
        else if (pHardwareVoice)
        {
            pHardwareVoice->SourceTransport::Stop();
            pVoice->SetVoice(0);
        }
        pVoice->Update(fDeltaTime);
    }
}

}
