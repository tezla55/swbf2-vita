#include "GameVoiceChat.h"
#include "GameVoiceChatTransport.h"
#include "GameVoiceChatNode.h"
#include "GameVoiceChatDecoder.h"
#include "GameVoiceChatEncoder.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "SoundFL/source/win/sndengine.h"
#include "NetGame.h"
#include "SoundFL/source/sndthreadupdate.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"

int sVoiceChatHeap;

namespace GameVoiceChat
{

    bool gPlayerChange = true;
}

GameVoiceChat::Encoder* GameVoiceChat::gEncoders[1];
namespace GameVoiceChat
{

    Node* gNodes[1];
}

GameVoiceChat::Decoder* GameVoiceChat::gDecoders[1];

namespace GameVoiceChat
{

    unsigned char _gDecoderStorage[sizeof(Decoder) + 4];
}
namespace GameVoiceChat
{

    unsigned char _gNodeStorage[sizeof(Node) + 4];
}
namespace GameVoiceChat
{

    unsigned char _gEncoderStorage[sizeof(Encoder) + 4];
}

unsigned char* GameVoiceChat::gEncoderStorage = (unsigned char*)(((unsigned int)GameVoiceChat::_gEncoderStorage + 3) & ~3u);

unsigned char* GameVoiceChat::gDecoderStorage = (unsigned char*)(((unsigned int)GameVoiceChat::_gDecoderStorage + 3) & ~3u);

unsigned char* GameVoiceChat::gNodeStorage = (unsigned char*)(((unsigned int)GameVoiceChat::_gNodeStorage + 3) & ~3u);

unsigned int GameVoiceChat::GetNumNodes()
{
    return 1;
}

namespace VoiceChat
{
    void* Alloc(unsigned int uiSize); void Free(void* pBlock);
}

void* VoiceChat::Alloc(unsigned int uiSize)
{
    return RedAllocFromHeap(sVoiceChatHeap, uiSize, 0);
}

void VoiceChat::Free(void* pBlock)
{
    RedFreeToHeap(sVoiceChatHeap, pBlock, 0);
}

void GameVoiceChat::Reset()
{
    for (unsigned int i = (unsigned int)GameVoiceChat::GetNumNodes(); i; --i)
    {
        GameVoiceChat::Node* pNode = GameVoiceChat::GetNode(i - 1);
        if (!pNode)
        {
            continue;
        }
        pNode->SetSendMask(GameVoiceChat::Transport::mask_TeamFriend, true, false);
        pNode->SetReceiveMask(GameVoiceChat::Transport::mask_Everyone, true, false);
        pNode->SetID(0xFF);
    }
}

void GameVoiceChat::Close()
{
    unsigned int uiNodes = (unsigned int)GameVoiceChat::GetNumNodes();
    int iOldHeap = RedSetCurrentHeap(sVoiceChatHeap);

    for (unsigned int i = 0; i < uiNodes; ++i)
    {
        if (!GameVoiceChat::gNodes[i])
        {
            continue;
        }

        if (GameVoiceChat::gNodes[i]->IsOpen())
        {
            GameVoiceChat::gNodes[i]->SetID(0xFF);
            GameVoiceChat::gNodes[i]->Close();
        }
        GameVoiceChat::gNodes[i] = 0;

        if (GameVoiceChat::gEncoders[i])
        {
            GameVoiceChat::gEncoders[i]->~Encoder();
            GameVoiceChat::gEncoders[i] = 0;
        }

        if (GameVoiceChat::gDecoders[i])
        {
            GameVoiceChat::gDecoders[i]->~Decoder();
            GameVoiceChat::gDecoders[i] = 0;
        }
    }

    VoiceChat::Node::CloseStatic();
    GameVoiceChat::gTransport.Close();
    GameVoiceChat::gPlayerChange = false;
    RedSetCurrentHeap(iOldHeap);
}

bool GameVoiceChat::IsSuspended()
{
    return false;
}

GameVoiceChat::Transport GameVoiceChat::gTransport;

GameVoiceChat::Transport* GameVoiceChat::GetTransport()
{
    return &gTransport;
}

bool GameVoiceChat::IsBanned()
{
    return false;
}

void GameVoiceChat::PlayerChange()
{
    GameVoiceChat::gPlayerChange = true;
}

namespace GameVoiceChat
{
    extern Node* gNodes[1];
}
namespace GameVoiceChat
{
    unsigned int GetNumNodes();
}

GameVoiceChat::Node* GameVoiceChat::GetEnabledNode(unsigned int uiEnabledIndex, unsigned int& uiIndex)
{
    const unsigned int uiNumNodes = GameVoiceChat::GetNumNodes();
    uiIndex = 0;
    for (unsigned int i = 0; i < uiNumNodes; ++i)
    {
        GameVoiceChat::Node* pNode = GameVoiceChat::gNodes[i];
        if (pNode->GetID() == 0xFF)
        {
            continue;
        }
        if (uiEnabledIndex == uiIndex)
        {
            return pNode;
        }
        ++uiIndex;
    }
    return 0;
}

GameVoiceChat::Node* GameVoiceChat::GetEnabledNode(unsigned int uiEnabledIndex)
{
    unsigned int uiIndex;
    return GetEnabledNode(uiEnabledIndex, uiIndex);
}

unsigned int GameVoiceChat::GetNumEnabledNodes()
{
    unsigned int uiCount;
    GetEnabledNode(GameVoiceChat::GetNumNodes(), uiCount);
    return uiCount;
}

namespace GameVoiceChat
{
    struct SuspendState
    {
        unsigned char mNodeID;
        unsigned char pad[3];
        unsigned int mCaptureDeviceIndex;
        unsigned int mRenderDeviceIndex;
    };

    SuspendState gSuspend[1] = { { 0xff, { 0, 0, 0 }, 0xffffffffu, 0xffffffffu } };
}

void GameVoiceChat::SetNodeID(Node* const pNode, unsigned char uNodeID)
{
    unsigned int count = (unsigned int)GameVoiceChat::GetNumNodes();
    for (unsigned int i = 0; i < count; ++i)
    {
        if (GameVoiceChat::gNodes[i] == pNode)
        {
            GameVoiceChat::gSuspend[i].mNodeID = uNodeID;
            return;
        }
    }
}

bool GameVoiceChat::IsOpen()
{
    return VoiceChat::Node::IsOpenStatic();
}

void GameVoiceChat::Update(float fDeltaTime)
{
    if (!IsOpen())
    {
        return;
    }

    Snd::Engine::GetThreadUpdate()->Pause(false);

    SpawnDisplay* pSpawnDisplay = SpawnDisplay::Instance(0);
    bool abNotSelectingTeam[1];
    abNotSelectingTeam[0] = !pSpawnDisplay || !pSpawnDisplay->IsSelectingTeam();

    const unsigned int uiNodes = (unsigned int)GameVoiceChat::GetNumNodes();
    for (unsigned int i = 0; i < uiNodes; ++i)
    {
        VoiceChat::Node* pNode = GameVoiceChat::gNodes[i];
        if (pNode && pNode->GetID() != 0xFF)
        {
            const int iLocal = NetGame::GetJoystickIndex(pNode->GetID());
            if (GameVoiceChat::gPlayerChange && iLocal >= 0 && abNotSelectingTeam[iLocal])
            {
                ((GameVoiceChat::Node*)pNode)->Update();
            }
        }
    }

    GameVoiceChat::gPlayerChange = false;
    for (unsigned int i = 0; i < uiNodes; ++i)
    {
        if (!abNotSelectingTeam[i])
        {
            GameVoiceChat::gPlayerChange = true;
        }
    }

    GameVoiceChat::Node::Update(fDeltaTime);
    Snd::Engine::GetThreadUpdate()->Resume();
}

namespace GameVoiceChat
{

Node* GetNode(const unsigned int nodeIndex)
{
    return GameVoiceChat::gNodes[0];
}

}

namespace GameVoiceChat
{

Node* FindNodeByDeviceID(const unsigned int deviceID)
{
    return GameVoiceChat::gNodes[0];
}

}
