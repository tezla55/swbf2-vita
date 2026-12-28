#pragma once

#include "PebbleFL/Common/PblHashTable.h"

#include <stddef.h>

#include "FoleyFX.h"
#include "GameSound.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "SoundFL/source/sndfreelist.h"

class FoleyFXImpact : public FoleyFX
{
public:
    static void* operator new(unsigned int) { return smFreeList.Alloc(); }
    static void operator delete(void* p) { smFreeList.Free(p); }

    FoleyFXImpact();

    virtual bool IsRtti(unsigned int uRtti) const;
    virtual unsigned int GetDerivedRtti() const;
    virtual const char* GetDerivedRttiName() const;
    virtual ~FoleyFXImpact();
    virtual bool Read(PblFileChunk& chunk, unsigned int uChunkID);

    GameSound mImpact;

    static PblHash rttiHashFoleyFXImpact;
    static const char rttiNameFoleyFXImpact[];
    static Snd::FreeList smFreeList;
};

inline bool FoleyFXImpact::IsRtti(unsigned int uRtti) const
{
    if (rttiHashFoleyFXImpact == uRtti)
    {
        return true;
    }
    return FoleyFX::IsRtti(uRtti);
}

inline unsigned int FoleyFXImpact::GetDerivedRtti() const
{
    return rttiHashFoleyFXImpact;
}

inline const char* FoleyFXImpact::GetDerivedRttiName() const
{
    return rttiNameFoleyFXImpact;
}
