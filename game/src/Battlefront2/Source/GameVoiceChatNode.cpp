#include "GameVoiceChatNode.h"
#include "GameVoiceChat.h"
#include "GameVoiceChatDecoder.h"
#include "GameVoiceChatEncoder.h"
#include "GameVoiceChatTransport.h"
#include "VoiceChatNode.h"

GameVoiceChat::Node::Node(Encoder* const encoder, Decoder* const decoder)
    : VoiceChat::Node(encoder, decoder)
{
}

void GameVoiceChat::Node::SetID(unsigned int uChannel)
{
    if (!IsOpen())
    {
        return;
    }

    if (GameVoiceChat::IsSuspended())
    {
        GameVoiceChat::SetNodeID(this, (unsigned char)uChannel);
        return;
    }

    const bool bNoChannel = GameVoiceChat::IsBanned();
    VoiceChat::Node::SetID(bNoChannel ? (unsigned char)0xFF : (unsigned char)uChannel);
    if (bNoChannel && (unsigned char)uChannel != 0xFF)
    {
        GameVoiceChat::GetTransport()->SetLocalNode((unsigned char)uChannel, false, false, false);
    }
}

void GameVoiceChat::Node::SetSendMask(Transport::Mask mask, bool enable, bool maskExisting)
{
    mSendMask.mMask = mask;
    mSendMask.mEnable = enable;
    mSendMask.mMaskExisting = maskExisting;
}

void GameVoiceChat::Node::GetSendMask(Transport::Mask& mask, bool& enable, bool& maskExisting) const
{
    mask = mSendMask.mMask;
    enable = mSendMask.mEnable;
    maskExisting = mSendMask.mMaskExisting;
}

void GameVoiceChat::Node::SetReceiveMask(Transport::Mask mask, bool enable, bool maskExisting)
{
    mReceiveMask.mMask = mask;
    mReceiveMask.mEnable = enable;
    mReceiveMask.mMaskExisting = maskExisting;
}

void GameVoiceChat::Node::GetReceiveMask(Transport::Mask& mask, bool& enable, bool& maskExisting) const
{
    mask = mReceiveMask.mMask;
    enable = mReceiveMask.mEnable;
    maskExisting = mReceiveMask.mMaskExisting;
}

void GameVoiceChat::Node::Update()
{
    const unsigned char id = GetID();
    if (id == 0xff)
    {
        return;
    }
    GameVoiceChat::Transport* transport = (GameVoiceChat::Transport*)VoiceChat::Node::sTransport;
    transport->SetSendEnableUsingMask(id, mSendMask.mMask, mSendMask.mEnable, mSendMask.mMaskExisting);
    transport->SetReceiveEnableUsingMask(id, mReceiveMask.mMask, mReceiveMask.mEnable,
                                         mReceiveMask.mMaskExisting);
}

void GameVoiceChat::Node::Update(float fDeltaTime)
{
    VoiceChat::Node::Update(fDeltaTime);
}
