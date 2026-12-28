#include "sndstreamformat.h"

namespace Snd
{

StreamFormat::StreamFormat(SampleInfo::Format eFormat, unsigned int uiFrequency,
                           unsigned short uNumChannels)
{
    mFrequency = uiFrequency;
    mNumChannels = uNumChannels;
    mFormat = (unsigned short)eFormat;
}

StreamFormat::StreamFormat()
    : mFrequency(0),
      mNumChannels(0),
      mFormat(0)
{
}

SampleInfo::Format StreamFormat::GetFormat() const
{
    return (SampleInfo::Format)mFormat;
}

unsigned int StreamFormat::GetFrequency() const
{
    return mFrequency;
}

unsigned short StreamFormat::GetNumChannels() const
{
    return mNumChannels;
}

void StreamFormat::SetFrequency(unsigned int uiFrequency)
{
    mFrequency = uiFrequency;
}

}
