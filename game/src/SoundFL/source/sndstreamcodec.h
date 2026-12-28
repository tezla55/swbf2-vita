#pragma once

#include "sndstreamnode.h"
#include "sndstreamsourceproducer.h"

namespace Snd
{

class StreamCodec : public StreamNode,
                    public StreamNodeSink,
                    public StreamSourceProducer
{
public:

    virtual ~StreamCodec()
    {

    }

    virtual StreamPacket* GetPacket(unsigned int uiOutput)
    {
        if (StreamNode::GetCurrentPlayState() == playState_playing)
        {
            StreamPacket* const pPacket = StreamSourceProducer::GetPacket(uiOutput);
            if (pPacket != 0)
            {
                if (pPacket->GetLast())
                {
                    StreamNode::Stop();
                }
                return pPacket;
            }
        }

        return 0;
    }

protected:

    bool BufferPackets();
    bool Update();
};

}
