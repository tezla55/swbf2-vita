#include "sndsampleinfo.h"

namespace Snd
{

unsigned int SampleInfo::smSamplesPerFrame[] = { 28, 1, 1, 64, 64 };

unsigned int SampleInfo::smFrameSize[] = { 16, 2, 1, 36, 36 };

unsigned char SampleInfo::smBitDepth[] = { 4, 16, 8, 4, 4 };

unsigned int __cdecl SampleInfo::GetBitDepth(Format eFormat)
{
    return smBitDepth[eFormat - 1];
}

unsigned int __cdecl SampleInfo::GetFrameSize(Format eFormat)
{
    return smFrameSize[eFormat - 1];
}

unsigned int __cdecl SampleInfo::GetSamplesPerFrame(Format eFormat)
{
    return smSamplesPerFrame[eFormat - 1];
}

}
