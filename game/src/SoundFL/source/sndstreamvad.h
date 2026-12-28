#pragma once

#include <stddef.h>

#include "sndqueue.h"
#include "sndstreamnode.h"
#include "sndstreampacket.h"

namespace Snd
{

class StreamVAD : public StreamNode,
                  public StreamNodeSource,
                  public StreamNodeSink
{
public:
    StreamVAD();
    virtual ~StreamVAD();
    virtual StreamPacket* GetPacket(unsigned int uiOutput);
    void Update();
    void Flush();

    Queue<StreamPacket*, 4> mPacketQueue;
    unsigned int mSampleRate;
    unsigned int mReleaseTimeBytes;
    unsigned int mReleaseTimeBytesRemaining;
    bool mActive;
};

}
