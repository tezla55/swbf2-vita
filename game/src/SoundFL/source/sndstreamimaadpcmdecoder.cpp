#include "sndstreamimaadpcmdecoder.h"
#include <string.h>

namespace Snd
{

StreamIMAADPCMDecoder::StreamIMAADPCMDecoder()
    : mNumChannels(0),
      mNextPos(0)
{

}

}

namespace Snd
{

char StreamIMAADPCMDecoder::smAsNextStep[16] =
{
    -1, -1, -1, -1, 2, 4, 6, 8,
    -1, -1, -1, -1, 2, 4, 6, 8
};

short StreamIMAADPCMDecoder::smAsStep[89] =
{
    7, 8, 9, 10, 11, 12, 13, 14, 16, 17,
    19, 21, 23, 25, 28, 31, 34, 37, 41, 45,
    50, 55, 60, 66, 73, 80, 88, 97, 107, 118,
    130, 143, 157, 173, 190, 209, 230, 253, 279, 307,
    337, 371, 408, 449, 494, 544, 598, 658, 724, 796,
    876, 963, 1060, 1166, 1282, 1411, 1552, 1707, 1878, 2066,
    2272, 2499, 2749, 3024, 3327, 3660, 4026, 4428, 4871, 5358,
    5894, 6484, 7132, 7845, 8630, 9493, 10442, 11487, 12635, 13899,
    15289, 16818, 18500, 20350, 22385, 24623, 27086, 29794, 32767
};

bool StreamIMAADPCMDecoder::ValidateStepIndex(unsigned char uStepIndex)
{
    return uStepIndex < 89;
}

short StreamIMAADPCMDecoder::DecodeImaAdpcmSample(unsigned char uNibble, short sPredictor,
                                                  short sStepSize)
{
    int iDiff = sStepSize >> 3;
    if (uNibble & 4)
    {
        iDiff += sStepSize;
    }
    if (uNibble & 2)
    {
        iDiff += sStepSize >> 1;
    }
    if (uNibble & 1)
    {
        iDiff += sStepSize >> 2;
    }
    if (uNibble & 8)
    {
        iDiff = -iDiff;
    }

    int iSample = sPredictor + iDiff;
    if (iSample < -32768)
    {
        iSample = -32768;
    }
    else if (iSample > 32767)
    {
        iSample = 32767;
    }
    return (short)iSample;
}

char StreamIMAADPCMDecoder::GetNextStepIndex(unsigned char uNibble, short sStepIndex)
{
    if (!ValidateStepIndex((unsigned char)sStepIndex))
    {
        return 0;
    }

    sStepIndex += smAsNextStep[uNibble];
    if (sStepIndex < 0)
    {
        sStepIndex = 0;
    }
    else if (sStepIndex >= 89)
    {
        sStepIndex = 88;
    }
    return (char)sStepIndex;
}

void StreamIMAADPCMDecoder::DecodeImaAdpcmFrame(unsigned char const* pSrc, short* pDst)
{
    unsigned char cLeft = 63;
    const int iHeader = *(const int*)pSrc;
    short sPredictor = (short)iHeader;
    char cStepIndex = (char)((iHeader >> 16) & ~0x80);
    pSrc += 4;

    if (!ValidateStepIndex((unsigned char)cStepIndex))
    {
        memset(pDst, 0, 64 * sizeof(short));
        return;
    }

    *pDst++ = sPredictor;

    for (;;)
    {
        unsigned char uByte = *pSrc++;

        const unsigned char uNibble = uByte & 0xf;
        sPredictor = DecodeImaAdpcmSample(uNibble, sPredictor, smAsStep[cStepIndex]);
        cStepIndex = GetNextStepIndex(uNibble, cStepIndex);
        *pDst++ = sPredictor;
        if (--cLeft == 0)
        {
            break;
        }

        uByte >>= 4;
        sPredictor = DecodeImaAdpcmSample(uByte, sPredictor, smAsStep[cStepIndex]);
        cStepIndex = GetNextStepIndex(uByte, cStepIndex);
        *pDst++ = sPredictor;
        if (--cLeft == 0)
        {
            break;
        }
    }
}

extern "C" { extern int g_r0AdpcmOld; extern int g_r0SndPassLog; extern unsigned g_r0SndPass[8]; unsigned R0ThreadProfNow(void); }
static int s_aiR0Ima[89 * 16];
static volatile bool s_bR0Ima = false;

void StreamIMAADPCMDecoder::R0BuildTable()
{
    for (int iStep = 0; iStep < 89; ++iStep)
    {
        for (int iNibble = 0; iNibble < 16; ++iNibble)
        {
            const int iSize = smAsStep[iStep];
            int iDiff = (iSize >> 3) + ((iNibble & 4) ? iSize : 0) + ((iNibble & 2) ? iSize >> 1 : 0) + ((iNibble & 1) ? iSize >> 2 : 0);
            if (iNibble & 8)
            {
                iDiff = -iDiff;
            }
            s_aiR0Ima[iStep * 16 + iNibble] = iDiff * 256 + GetNextStepIndex((unsigned char)iNibble, (short)iStep);
        }
    }
    s_bR0Ima = true;
}

static inline int R0Clamp16(int i)
{
#if defined(__arm__)
    __asm__("ssat %0, #16, %1" : "=r"(i) : "r"(i));
    return i;
#else
    return i < -32768 ? -32768 : i > 32767 ? 32767 : i;
#endif
}

static void R0DecodeFrame(const unsigned char* pSrc, unsigned int uiSrcStep, short* pDst, unsigned int uiDstStep)
{
    unsigned int uiWord;
    memcpy(&uiWord, pSrc, 4);
    int iPredictor = (short)uiWord;
    unsigned int uiIndex = (uiWord >> 16) & 0x7f;
    if (uiIndex >= 89)
    {
        for (unsigned int i = 0; i < 64; ++i, pDst += uiDstStep)
        {
            *pDst = 0;
        }
        return;
    }

    *pDst = (short)iPredictor;
    pDst += uiDstStep;
    for (unsigned int uiW = 0; uiW < 8; ++uiW)
    {
        pSrc += uiSrcStep;
        memcpy(&uiWord, pSrc, 4);
        for (unsigned int uiN = uiW == 7 ? 7 : 8; uiN != 0; --uiN)
        {
            const int iEntry = s_aiR0Ima[uiIndex * 16 + (uiWord & 0xf)];
            uiWord >>= 4;
            uiIndex = iEntry & 0xff;
            iPredictor = R0Clamp16(iPredictor + (iEntry >> 8));
            *pDst = (short)iPredictor;
            pDst += uiDstStep;
        }
    }
}

void StreamIMAADPCMDecoder::DecodeImaAdpcmFrameInterleaved(unsigned char const* pSrc, short* pDst)
{
    ++g_r0SndPass[0];
    if (!g_r0AdpcmOld)
    {
        if (!s_bR0Ima)
        {
            R0BuildTable();
        }
        for (unsigned int uiChannel = 0; uiChannel < mNumChannels; ++uiChannel)
        {
            R0DecodeFrame(pSrc + uiChannel * 4, mNumChannels * 4, pDst + uiChannel, mNumChannels);
        }
        return;
    }

    if (mNumChannels == 1)
    {
        DecodeImaAdpcmFrame(pSrc, pDst);
        return;
    }

    for (unsigned char uChannel = 0; uChannel < mNumChannels; ++uChannel)
    {
        unsigned char auFrame[36];
        for (unsigned int i = 0; i < sizeof(auFrame); i += sizeof(unsigned int))
        {
            memcpy(auFrame + i, pSrc + uChannel * sizeof(unsigned int) + i * mNumChannels,
                   sizeof(unsigned int));
        }

        short asSamples[64];
        DecodeImaAdpcmFrame((unsigned char const*)auFrame, asSamples);

        unsigned int uiOut = uChannel;
        for (unsigned int i = 0; i < 64; ++i)
        {
            pDst[uiOut] = asSamples[i];
            uiOut += mNumChannels;
        }
    }
}

void StreamIMAADPCMDecoder::Flush()
{
    StartFlush();
    mInputPacketIO.Flush();
    mInputBufferIO.Reset();
    mOutputPacketIO.Reset();
    StreamSourceProducer::Flush();
    mNextPos = 0;
    EndFlush();
}

StreamPacket* StreamIMAADPCMDecoder::GetPacket(unsigned int uiOutput)
{
    StreamPacket* pPacket = StreamCodec::GetPacket(uiOutput);
    if (pPacket != 0 || IsFlushing())
    {
        return pPacket;
    }

    Update();
    return StreamCodec::GetPacket(uiOutput);
}

void StreamIMAADPCMDecoder::Update()
{
    if (StreamCodec::Update())
    {
        Flush();
    }

    if (!BufferPackets())
    {
        return;
    }

    struct R0Time
    {
        unsigned uStart, uFile;
        R0Time() : uStart(g_r0SndPassLog ? R0ThreadProfNow() : 0), uFile(g_r0SndPass[3]) {}
        ~R0Time() { if (g_r0SndPassLog) g_r0SndPass[2] += R0ThreadProfNow() - uStart - (g_r0SndPass[3] - uFile); }
    } r0Time;

    StreamPacket* pOutput = GetReadPacket();
    StreamPacket* pInput = mInputPacketIO.GetPacket();
    while (pOutput != 0)
    {
        if (pInput == 0)
        {
            pInput = ConnectionGetPacket();
            if (pInput == 0)
            {
                return;
            }

            if (mNextPos != pInput->mPos && !pInput->GetDiscontinuity() &&
                !pInput->GetLast())
            {
                pInput->Unlock();
                Flush();
                return;
            }

            mNextPos = pInput->mPos + pInput->mBufferUsed;
            if (pInput->GetDiscontinuity() || pInput->GetLast())
            {
                mNextPos = 0;
            }
            mInputPacketIO.SetPacket(pInput, pInput->mBufferUsed);
        }

        while (pInput != 0 && pOutput != 0)
        {
            void* const pSamples = mOutputPacketIO.GetData(pOutput);
            const unsigned int uiFrameSize = mNumChannels * 36;
            mInputBufferIO.GetOffset();
            bool bDiscontinuity = false;
            bool bLast = false;

            mInputPacketIO.GetDataLeft(mInputPacketIO.GetPacketSize());
            const unsigned int uiCopy = mInputBufferIO.ClampToDataLeft(
                uiFrameSize, mInputPacketIO.GetDataLeft(mInputPacketIO.GetPacketSize()));
            memcpy(mInputBuffer + mInputBufferIO.GetOffset(),
                   mInputPacketIO.GetData(), uiCopy);
            mInputPacketIO.UpdateOffset(uiCopy);

            if (mInputBufferIO.UpdateOffset(uiFrameSize, uiCopy))
            {
                const unsigned char* const pFrame = mInputBuffer;
                mInputBufferIO.Reset();

                if (pFrame != 0)
                {
                    DecodeImaAdpcmFrameInterleaved(pFrame, (short*)pSamples);
                    mOutputPacketIO.UpdateOffset(GetPacketSize(), mNumChannels << 7);
                }
            }

            if (mInputPacketIO.GetDataLeft(mInputPacketIO.GetPacketSize()) == 0)
            {
                bLast = pInput->GetLast();
                bDiscontinuity = pInput->GetDiscontinuity();
                mInputPacketIO.Flush();
                pInput = 0;
                if (bLast || bDiscontinuity)
                {
                    mNextPos = 0;
                    mInputBufferIO.Reset();
                }
            }

            if (mOutputPacketIO.GetDataLeft(GetPacketSize()) == 0 ||
                (bLast | bDiscontinuity))
            {
                const unsigned int uiBytes = mOutputPacketIO.GetOffset();
                const unsigned int uiSamples = uiBytes / (mNumChannels * 2);
                const unsigned int uiPos = mPlaybackPosition;
                PacketComplete(pOutput, uiBytes, uiSamples, bLast,
                               bDiscontinuity, uiPos);
                mPlaybackPosition = uiPos + uiSamples;
                mOutputPacketIO.Reset();
                pOutput = 0;
            }
        }

        pOutput = GetReadPacket();
        pInput = mInputPacketIO.GetPacket();
    }
}

}

namespace Snd
{

StreamIMAADPCMDecoder::~StreamIMAADPCMDecoder()
{
}
}

namespace Snd
{

void StreamIMAADPCMDecoder::SetPackets(unsigned int uiPacketSize, StreamPacket* pPackets,
                                       unsigned int uiNumPackets, unsigned int uiNumChannels)
{
    mNumChannels = uiNumChannels;
    StreamSourceProducer::SetPackets(uiPacketSize, pPackets, uiNumPackets);
}
}
