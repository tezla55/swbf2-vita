#include "FoleyFX.h"
#include "FoleyFXOrdnance.h"
#include "FoleyFXSoldier.h"
#include "FoleyFXWalker.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

PblHash FoleyFX::rttiHashFoleyFX("FoleyFX");

const char FoleyFX::rttiNameFoleyFX[] = "FoleyFX";

PblListSingle FoleyFX::smList;

FoleyFX::FoleyFX()
    : mID(0), mClass(0)
{
    smList.AddFirst(&mNode);
}

FoleyFX::~FoleyFX()
{
}

unsigned int FoleyFX::GetID() const
{
    return mID;
}

unsigned int FoleyFX::GetClassID() const
{
    return mClass;
}

void FoleyFX::ReadChunk(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        const unsigned int uChunkID = child._pFile->Read32();
        if (!Read(child, uChunkID))
        {
            break;
        }
    }
}

bool FoleyFX::Read(PblFileChunk& chunk, unsigned int uChunkID)
{
    switch (uChunkID)
    {
    case 0x8d39bde6:
        chunk._pFile->Read8();
        mID = chunk._pFile->Read32();
        return true;
    case 0xab3e0bff:
        chunk._pFile->Read8();
        mClass = chunk._pFile->Read32();
        return true;
    }
    return false;
}

void FoleyFX::Load(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        if (child._iId != CHUNK_ID('D', 'A', 'T', 'A'))
        {
            continue;
        }

        switch ((unsigned int)child._pFile->Read32())
        {
        case 0xa1c9cbc5:
        {
            FoleyFXGroup* pGroup = new FoleyFXGroup;
            child = chunk.ReadNextChild();
            pGroup->Read(child);
            continue;
        }
        case 0xd098618c:
        {
            FoleyFX* pFX = new FoleyFXSoldier;
            child = chunk.ReadNextChild();
            pFX->ReadChunk(child);
            continue;
        }
        case 0x5e9b9948:
        {
            FoleyFX* pFX = new FoleyFXWalker;
            child = chunk.ReadNextChild();
            pFX->ReadChunk(child);
            continue;
        }
        case 0xfd545f86:
        {
            FoleyFX* pFX = new FoleyFXImpact;
            child = chunk.ReadNextChild();
            pFX->ReadChunk(child);
            continue;
        }
        default:
            continue;
        }
    }
}

FoleyFX* FoleyFX::FindByID(unsigned int uID)
{
    for (PblListSingle::Node* pNode = smList.mHead.mNext; pNode != &smList.mHead;
         pNode = pNode->mNext)
    {
        FoleyFX* pFX = (FoleyFX*)((char*)pNode - offsetof(FoleyFX, mNode));
        if (pFX->GetID() == uID)
        {
            return pFX;
        }
    }
    return 0;
}

void FoleyFX::DestroyAll()
{
    while (smList.mHead.mNext != &smList.mHead)
    {
        FoleyFX* pFX = (FoleyFX*)((char*)smList.mHead.mNext - offsetof(FoleyFX, mNode));
        delete pFX;
    }
    smList.mHead.mNext = &smList.mHead;
}
