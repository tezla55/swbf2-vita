#include "RedAnimation.h"
#include "Zephyr/Source/ZephyrAnimBank.h"
#include "Zephyr/Source/ZephyrEvent.h"
#include "PebbleFL/Common/PblChunk.h"
#include <new>
#include <string.h>
#include "Zephyr/Source/ZephyrSkinShared.h"

PblHashTable<RedAnimation, 1024> RedAnimation::_HashTable;

RedAnimation::RedAnimation()
    : _uiNameHash(0)
    , _pSkeleton(0)
    , _pSkeletonShared(0)
    , _pZephyrAnimBank(0)
    , _pEventBank(0)
{
}

RedAnimation::~RedAnimation()
{
}

ZephyrEventBank::ZephyrEventBank()
{
    _Lists = 0;
    _iNumLists = 0;
}

void RedAnimation::_ReadEvents(PblMemChunk& chunk)
{
    if (_pEventBank)
    {
        return;
    }

    int iNumAnims = chunk.Read32();
    if (!iNumAnims)
    {
        return;
    }

    _pEventBank = new ZephyrEventBank;
    _pEventBank->Init((short)iNumAnims);
    char name[100];
    for (int i = 0; i < iNumAnims; ++i)
    {
        chunk.ReadString(name, sizeof(name));
        unsigned int uiAnimHash = PblHash(name);
        short iNumEvents = (short)chunk.Read32();
        const ZephyrAnim* pAnim = _pZephyrAnimBank->Find(uiAnimHash);
        int iNumFrames = pAnim->GetNumFrames();
        ZephyrEventList* pEvents = _pEventBank->New(uiAnimHash);
        pEvents->Init(iNumEvents);
        for (int j = 0; j < iNumEvents; ++j)
        {
            int iFrame = chunk.Read32();
            chunk.ReadString(name, sizeof(name));
            pEvents->AddEvent((float)iFrame /
                                  (float)iNumFrames, PblHash(name));
        }
    }
}

void RedAnimation::_ReadZaa(PblMemChunk& kChunk)
{
    if (!_pZephyrAnimBank)
    {
        _kZephyrAnimBankReader.ReadFile(kChunk);
        _pZephyrAnimBank = _kZephyrAnimBankReader.GetBank();
    }
}

void RedAnimation::_ReadZaf(PblMemChunk& kChunk)
{
    if (!_pSkeletonShared)
    {
        _kZephyrSkinReader.ReadFile(kChunk);
        _pSkeletonShared = _kZephyrSkinReader.GetSkin()->GetSkeleton();
    }
}

void RedAnimation::ReadZaa(PblMemChunk& kChunk)
{
    RedAnimation* pAnim = 0;
    while (!kChunk.IsDone())
    {
        PblMemChunk kChild = kChunk.ReadNextChild();
        switch (kChild.GetId())
        {
        case CHUNK_ID('N', 'A', 'M', 'E'):
        {
            char szName[48];
            kChild.ReadString(szName, 48);
            unsigned int uiHash = PblHash(szName);
            pAnim = RedAnimation::_HashTable.Find(uiHash);
            if (!pAnim)
            {
                pAnim = new RedAnimation;
                pAnim->_uiNameHash = uiHash;
                RedAnimation::_HashTable.Store(uiHash, pAnim);
            }
            break;
        }
        case CHUNK_ID('E', 'V', 'N', 'T'):
            pAnim->_ReadEvents(kChild);
            break;
        case CHUNK_ID('B', 'I', 'N', '_'):
            pAnim->_ReadZaa(kChild);
            break;
        }
    }
}

void RedAnimation::ReadZaf(PblMemChunk& kChunk)
{
    RedAnimation* pAnim = 0;
    while (!kChunk.IsDone())
    {
        PblMemChunk kChild = kChunk.ReadNextChild();
        switch (kChild.GetId())
        {
        case CHUNK_ID('N', 'A', 'M', 'E'):
        {
            char szName[48];
            kChild.ReadString(szName, 48);
            unsigned int uiHash = PblHash(szName);
            pAnim = RedAnimation::_HashTable.Find(uiHash);
            if (!pAnim)
            {
                pAnim = new RedAnimation;
                pAnim->_uiNameHash = uiHash;
                RedAnimation::_HashTable.Store(uiHash, pAnim);
            }
            break;
        }
        case CHUNK_ID('B', 'I', 'N', '_'):
            pAnim->_ReadZaf(kChild);
            break;
        }
    }
}
