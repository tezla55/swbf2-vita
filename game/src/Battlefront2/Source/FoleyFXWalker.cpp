#include "FoleyFXWalker.h"

#include <stdio.h>

#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

PblHash FoleyFXWalker::rttiHashFoleyFXWalker("FoleyFXWalker");

const char FoleyFXWalker::rttiNameFoleyFXWalker[] = "FoleyFXWalker";

Snd::FreeList FoleyFXWalker::smFreeList(sizeof(FoleyFXWalker), 4, true, 8);

FoleyFXWalker::FoleyFXWalker()
{
}

FoleyFXWalker::~FoleyFXWalker()
{
}

bool FoleyFXWalker::Read(PblFileChunk& chunk, unsigned int uChunkID)
{
    for (unsigned int i = 0; i < 6; i++)
    {
        char acName[64];
        _snprintf(acName, sizeof(acName), "Walker%d", i);
        if (uChunkID == PblHash(acName))
        {
            mFootstep[i].SetID(chunk._pFile->Read32(), false, false);
            return true;
        }
    }

    return FoleyFXImpact::Read(chunk, uChunkID);
}
