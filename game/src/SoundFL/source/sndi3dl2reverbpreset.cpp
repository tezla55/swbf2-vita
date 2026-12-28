#include "sndi3dl2reverbpreset.h"

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

namespace Snd
{

FreeList I3DL2ReverbPreset::smFreeList(sizeof(I3DL2ReverbPreset), 1, true, 4);

PblListSingle I3DL2ReverbPreset::smList;

void __cdecl I3DL2ReverbPreset::operator delete(void* p)
{
    smFreeList.Free(p);
}

I3DL2ReverbPreset* __cdecl I3DL2ReverbPreset::Find(unsigned int uiHashID)
{
    for (PblListSingle::Node* pNode = smList.mHead.mNext; pNode != &smList.mHead;
         pNode = pNode->mNext)
    {
        I3DL2ReverbPreset* const pPreset = (I3DL2ReverbPreset*)pNode->GetObjectA(&smList, offsetof(I3DL2ReverbPreset, mNode));
        if (uiHashID == pPreset->mHashID)
        {
            return pPreset;
        }
    }
    return 0;
}

void I3DL2ReverbPreset::Read(PblFileChunk& chunk)
{
    while (!chunk.IsDone())
    {
        PblFileChunk child = chunk.ReadNextChild();
        const unsigned int uiID = child._pFile->Read32();
        if (uiID != 0x8D39BDE6u  )
        {
            I3DL2Reverb::Read(child, uiID);
        }
        else
        {
            child._pFile->Read8();
            mHashID = child._pFile->Read32();
        }
    }
}

void __cdecl I3DL2ReverbPreset::Load(PblFileChunk& chunk, bool bOnce)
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

        I3DL2ReverbPreset* const pPreset = new I3DL2ReverbPreset;
        pPreset->Read(child);
        if (bOnce)
        {
            break;
        }
    }
}

}

namespace Snd
{

void __cdecl I3DL2ReverbPreset::DestroyAll()
{
    for (PblListSingle::Itor itor(smList); itor.GetNode() != smList.GetTerminator();)
    {
        I3DL2ReverbPreset* const pPreset = (I3DL2ReverbPreset*)itor.GetNode()->GetObjectA(
            &smList, offsetof(I3DL2ReverbPreset, mNode));
        ++itor;
        delete pPreset;
    }
}
}

namespace Snd
{

I3DL2ReverbPreset::~I3DL2ReverbPreset()
{
}
}
