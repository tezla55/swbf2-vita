#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "FoleyFXOrdnance.h"

class FoleyFXWalker : public FoleyFXImpact
{
public:
    static void* operator new(unsigned int) { return smFreeList.Alloc(); }

    static void operator delete(void* p) { smFreeList.Free(p); }

    FoleyFXWalker();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~FoleyFXWalker();
    virtual bool Read(PblFileChunk& chunk, unsigned int uChunkID);

    GameSound mFootstep[6];

    static PblHash rttiHashFoleyFXWalker;
    static const char rttiNameFoleyFXWalker[];
    static Snd::FreeList smFreeList;
};

inline bool FoleyFXWalker::IsRtti(unsigned int uRtti) const
{
    if (rttiHashFoleyFXWalker == uRtti)
    {
        return true;
    }
    return FoleyFX::IsRtti(uRtti);
}

inline unsigned int FoleyFXWalker::GetDerivedRtti() const
{
    return rttiHashFoleyFXWalker;
}

inline const char* FoleyFXWalker::GetDerivedRttiName() const
{
    return rttiNameFoleyFXWalker;
}
