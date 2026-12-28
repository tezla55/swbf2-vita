#include "sndstreamcodec.h"

namespace Snd
{

bool StreamCodec::BufferPackets()
{
    switch (StreamNode::GetCurrentPlayState())
    {
    case SourceTransport::playState_playing:
        return true;

    case SourceTransport::playState_pausing:
        if (GetReadPacket())
        {
            return true;
        }
        StreamNode::SetPlayState(SourceTransport::playState_paused);
        return false;
    }
    return false;
}
}

namespace Snd
{

bool StreamCodec::Update()
{
    return StreamNode::UpdateNode(true);
}
}
