#include "VoiceChatUtil.h"

unsigned int VoiceChat::GetMSBIndex(unsigned int uiValue)
{
    unsigned int iBits = 0;
    while (uiValue >>= 1)
    {
        ++iBits;
    }
    return iBits;
}

unsigned char* VoiceChat::GetBitmapElementAndMask(unsigned char* const bitmap, unsigned int bit,
                                                  unsigned char& mask)
{
    const unsigned int element = bit >> 3;
    mask = (unsigned char)(1 << (bit - element * 8));
    return bitmap + element;
}

void VoiceChat::SetBit(unsigned char* const bitmap, unsigned int bit, bool value)
{
    unsigned char mask;
    unsigned char* element = GetBitmapElementAndMask(bitmap, bit, mask);
    if (value)
    {
        *element |= mask;
    }
    else
    {
        *element &= ~mask;
    }
}

const unsigned char* VoiceChat::GetBitmapElementAndMask(const unsigned char* const bitmap,
                                                        unsigned int bit, unsigned char& mask)
{
    return GetBitmapElementAndMask(const_cast<unsigned char*>(bitmap), bit, mask);
}

bool VoiceChat::GetBit(const unsigned char* const bitmap, unsigned int bit)
{
    unsigned char mask;
    const unsigned char* element = GetBitmapElementAndMask(bitmap, bit, mask);
    return (*element & mask) != 0;
}

void VoiceChat::SetBits(unsigned char* const pBitmap, unsigned int value,
                        unsigned int bit, unsigned int count)
{
    while (count--)
    {
        VoiceChat::SetBit(pBitmap, bit++, (value & 1) != 0);
        value >>= 1;
    }
}

unsigned int VoiceChat::GetBits(const unsigned char* const pBitmap, unsigned int bit,
                                unsigned int count)
{
    unsigned int value = 0;
    for (unsigned int i = bit + count; i > bit; )
    {
        value = (value << 1) | (VoiceChat::GetBit(pBitmap, --i) != 0);
    }
    return value;
}
