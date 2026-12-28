#include "sndstreamnode.h"

namespace Snd
{

void StreamNodeSinkNInput::Connect(StreamNodeSource* const pSource,
                                   unsigned int uiOutput, unsigned int uiInput)
{
    mConnections[uiInput].Initialize(pSource, uiOutput);
}

StreamNodeSource* StreamNodeSinkNInput::ConnectionGetNode(unsigned int uiInput) const
{
    return mConnections[uiInput].GetInputNode();
}

StreamNodeSinkNInput::StreamNodeSinkNInput()
    : mConnections(0),
      mNumConnections(0)
{
}

StreamNodeSinkNInput::~StreamNodeSinkNInput()
{
}

void StreamNodeSinkNInput::SetConnectionArray(StreamNodeConnection* const pArray,
                                              unsigned int uiCount)
{
    mConnections = pArray;
    mNumConnections = uiCount;
}

bool StreamNode::IsStarving() const
{
    return (mFlags & 1) != 0;
}

void StreamNode::EndFlush()
{
    mFlags &= ~2;
}

bool StreamNode::IsFlushing() const
{
    return (mFlags & 2) != 0;
}

void StreamNode::StartFlush()
{
    mFlags |= 2;
}

void StreamNode::SetStarved(bool bStarved)
{
    if (bStarved)
    {
        mFlags = (unsigned char)(mFlags | 1u);
    }
    else
    {
        mFlags = (unsigned char)(mFlags & ~1u);
    }
}

bool StreamNode::UpdateNode(bool bAllowPausing)
{

    bool bResult = false;
    const PlayState eDesired = QueryDesiredPlayState();

    SourceTransport::mFlags = (unsigned short)
        (SourceTransport::mFlags & ~(unsigned int)flags_updateTransport);

    switch (eDesired)
    {
    case playState_playing:
        SetPlayState(playState_playing);
        break;

    case playState_paused:
        SetStarved(false);

        SetPlayState(bAllowPausing ? playState_pausing : playState_paused);
        break;

    case playState_stopped:
        SetStarved(false);

        bResult = true;
        SourceTransport::mPlaybackPosition = 0;
        SetPlayState(playState_stopped);
        break;

    default:

        break;
    }
    return bResult;
}

}

namespace Snd
{

StreamPacket* StreamNodeSinkNInput::ConnectionGetPacket(unsigned int uiInput) const
{
    return mConnections[uiInput].GetPacket();
}
}

namespace Snd
{

unsigned int StreamNodeSinkNInput::GetNumInputs() const
{
    return mNumConnections;
}
}
