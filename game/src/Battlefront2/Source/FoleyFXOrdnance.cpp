#include "FoleyFXOrdnance.h"
#include "PebbleFL/Common/PblChunk.h"
#include "PebbleFL/Common/PblFile.h"

PblHash FoleyFXImpact::rttiHashFoleyFXImpact("FoleyFXImpact");

const char FoleyFXImpact::rttiNameFoleyFXImpact[] = "FoleyFXImpact";

Snd::FreeList FoleyFXImpact::smFreeList(sizeof(FoleyFXImpact), 4, true, 8);

FoleyFXImpact::FoleyFXImpact()
{
}

FoleyFXImpact::~FoleyFXImpact()
{
}

bool FoleyFXImpact::Read(PblFileChunk& chunk, unsigned int uChunkID)
{
    if (uChunkID != 0x1e71b297  )
    {
        return FoleyFX::Read(chunk, uChunkID);
    }

    chunk._pFile->Read8();
    mImpact.SetID(chunk._pFile->Read32(), false, false);
    return true;
}
