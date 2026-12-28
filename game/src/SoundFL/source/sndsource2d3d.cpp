#include "sndsource2d3d.h"
#include "PebbleFL/Common/PblFile.h"
#include "PebbleFL/Common/PblChunk.h"

namespace Snd
{

float Source2D3D::CalculatePitch(const Source3D* pSource3D) const
{
    if (Get3DMode())
    {
        const float fPitch = mPitch;
        return pSource3D->CalculatePitch() * fPitch;
    }
    return mPitch;
}

bool Source2D3D::Read(PblFileChunk& chunk, unsigned int uiPropertyID)
{
    bool bResult = true;
    if (uiPropertyID != 0x1A8B16B5u  )
    {
        bResult = Source::Read(chunk, uiPropertyID);
        if (!bResult)
        {
            bResult = Source2D::Read(chunk, uiPropertyID);
        }
        if (!bResult)
        {
            bResult = Source3D::Properties::Read(chunk, uiPropertyID);
        }
    }
    else
    {
        chunk._pFile->Read8();
        Set3DMode(chunk._pFile->ReadFloat() > 0.0f);
    }
    return bResult;
}

}
