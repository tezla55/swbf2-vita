#include "GameVoiceChatUtil.h"

#include "NetGame.h"
#include "GameVoiceChat.h"
#include "GameVoiceChatNode.h"
#include "GameVoiceChatTransport.h"
#include "VoiceChatNode.h"

#include "NetPacket.h"
#include "SoundFL/source/sndqueue.h"

void* VoiceChat::NetPacketAudio::Receive()
{
    NetPacket* pPacket = 0;
    for (unsigned int i = 0; i < 4; ++i)
    {
        if (!GameVoiceChat::gPacketQueue[i].IsEmpty())
        {
            GameVoiceChat::gPacketQueue[i].Get(pPacket);
            break;
        }
    }

    if (pPacket == 0)
    {
        pPacket = NetComm::Recv(PKT_VOICE, PKT_NONE);
        if (pPacket == 0)
        {
            return 0;
        }
    }

    pPacket->BeginRead();
    return pPacket;
}

VoiceChat::NetPacketAudio::NetPacketAudio(void* packet) : mAppPacket(packet) {}

unsigned int VoiceChat::NetPacketAudio::Write(const void* pData, unsigned int uiSize)
{
    return ((NetPacket*)mAppPacket)->Write((const char*)pData, (int)uiSize);
}

unsigned int VoiceChat::NetPacketAudio::Read(void* pData, unsigned int uiSize)
{
    return ((NetPacket*)mAppPacket)->Read((char*)pData, (int)uiSize);
}

void* VoiceChat::NetPacketAudio::Read(unsigned int& length)
{
    NetPacket* current = (NetPacket*)mAppPacket;
    unsigned int available = (unsigned int)((int)current->mMaxIndex - (int)current->mCurIndex);
    if (length > available)
    {
        length = available;
    }
    char* data = current->mData + current->mCurIndex;
    current->mCurIndex += (short)length;
    return data;
}

void* VoiceChat::NetPacketAudio::Alloc()
{
    NetPacket* packet = NetPacket::Alloc(false);
    if (packet)
    {
        packet->BeginWrite();
        return packet;
    }
    return 0;
}

void VoiceChat::NetPacketAudio::Free(void* pPacket)
{
    ((NetPacket*)pPacket)->Free();
}

template Snd::Queue<NetPacket*, 4>::~Queue();

namespace GameVoiceChat
{

bool __cdecl SendVoice(NetPacket* packet, unsigned char destination, unsigned int voiceDataOffset)
{
    unsigned int node = destination == 0xff ? 64 : destination;
    if (netInShell ? netEnabled : netEnabledNext)
    {
        if (NetComm::IsConnected(node))
        {
            NetComm::SendVoice(node, PKT_VOICE, packet, voiceDataOffset);
            return true;
        }
    }
    else if (destination != 0xff)
    {
        GameVoiceChat::Transport* transport = GameVoiceChat::GetTransport();
        if (transport)
        {
            if (transport->IsLocal((unsigned char)node))
            {
                unsigned int count = GameVoiceChat::GetNumNodes();
                unsigned int i = 0;
                if (count)
                {
                    VoiceChat::Node* voiceNode = GameVoiceChat::GetNode(i);
                    do
                    {
                        if (voiceNode && voiceNode->GetID() == node)
                        {
                            break;
                        }
                        ++i;
                    } while (i < count);
                }
                if (!GameVoiceChat::gPacketQueue[i].IsFull())
                {
                    GameVoiceChat::gPacketQueue[i].Add(packet);
                    return true;
                }
            }
        }
    }
    VoiceChat::NetPacketAudio::Free(packet);
    return false;
}

}

void __cdecl VoiceChat::NetPacketAudio::Send(NetPacketAudio* packet, unsigned char destination,
                            unsigned int voiceDataOffset)
{
    NetPacket* appPacket = (NetPacket*)packet->mAppPacket;
    appPacket->EndWrite();
    GameVoiceChat::SendVoice(appPacket, destination, voiceDataOffset);
}

template class Snd::Queue<NetPacket*, 4>;

class NetPacket;

namespace GameVoiceChat
{

Snd::Queue<NetPacket*, 4> gPacketQueue[4];
}
