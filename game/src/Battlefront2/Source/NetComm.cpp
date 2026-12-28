#include <string.h>
#include <winsock2.h>
#include <windows.h>

#include "NetComm.h"
#include "NetGame.h"
#include "GameLoop.h"
#include "pcNetSocket.h"
#include "PebbleFL/Common/PblTimeBase.h"
#include "PebbleFL/Common/PblJournal.h"

#include "NetSetup.h"
#include "Steam/galaxy_api.h"

bool __fastcall RoutesToHostDestination(unsigned int uType);
extern int netCurMaxHosts, netCurMaxPlayers;

extern int gDebugCount;
bool __fastcall IsAdminPacketAuthorized(const unsigned char* pPacket);

class NetDrag
{
public:
    static void Send(NetPacket* pPacket, int iDest);
    static void FreePackets();
    static void Update();
    static NetPacket* ReceiveLocal();
};

struct NetDest
{
    bool connected;
    NetPktGroup outQueue;

    NetSocketPeerRecord mAddress;
    NetArch arch;
    float lastRecv;
    PipeType pipe;
    int ping;
    int PLKills;
    int PLDeaths;
    int PLCPs;
    int upBandwidth;
    int downBandwidth;
    int nextGroupNum;

    void Init()
    {
        ping = 250;
        PLDeaths = 0;
        PLKills = 0;
        upBandwidth = 0x10000;
        downBandwidth = 0x10000;
        pipe = PIPE_INTERNET;
        nextGroupNum = 0;
    }
    void Clean()
    {
        connected = false;
        lastRecv = 0.0f;
        ping = 250;
        PLDeaths = 0;
        PLKills = 0;
        upBandwidth = 0x10000;
        downBandwidth = 0x10000;
        pipe = PIPE_INTERNET;
        nextGroupNum = 0;
    }
};

int netLocalIndex[2];

NetDest netDests[MAX_DESTS];

float netTime;

bool netIsHost;

PblTimeBase netTimeBase;

PblTimeBase::Stamp netTimeStamp(&netTimeBase);

NetPktGroup inPktGroups[64];

NetPktGroup inQueue;

#pragma pack(push, 4)
struct JoinSlot
{
    float reqTime;
    NetSocketPeerRecord addr;
};
#pragma pack(pop)

static_assert(sizeof(JoinSlot) == 28, "JoinSlot size");
static_assert(__alignof(JoinSlot) == 4, "JoinSlot alignment");
static_assert(offsetof(JoinSlot, reqTime) == 0, "JoinSlot request time offset");
static_assert(offsetof(JoinSlot, addr) == 4, "JoinSlot address offset");

static JoinSlot joinSlots[64];
static_assert(sizeof(joinSlots) == 1792, "joinSlots array size");

unsigned __int64 lastTicks;

int ticketTail[2];

TicketHolder ticketQueue[PIPE_MAX][3];

int bwPercent = 100;

extern int TEMP_bandwith;

extern int bps[PIPE_MAX];
extern float sendBits[PIPE_MAX];

int inBytes;

int netOutBytes;

inline bool IsSame(const void* pLeft, const void* pRight)
{
    if (NetComm::IsLAN())
    {
        int leftIP, leftPort, rightIP, rightPort;
        NetSocket::GetAddr(pLeft, leftIP, leftPort);
        NetSocket::GetAddr(pRight, rightIP, rightPort);
        return leftIP == rightIP && leftPort == rightPort;
    }
    const unsigned int* pA = (const unsigned int*)pLeft;
    const unsigned int* pB = (const unsigned int*)pRight;
    return pA[0] == pB[0] && pA[1] == pB[1];
}

void NetComm::Init()
{
    netLocalIndex[0] = -1;
    netLocalIndex[1] = -1;

    for (int i = 0; i < _countof(netDests); i++)
    {
        netDests[i].Init();
    }

    NetSocket::StartSockets();
}

void NetComm::Create(bool bMission)
{
    NetPacket::Create();

    LARGE_INTEGER liTicks;
    QueryPerformanceCounter(&liTicks);
    lastTicks = liTicks.QuadPart;
    netTimeBase.AdvanceTicks(lastTicks);
    netTimeStamp.Mark();
    netTime = netTimeStamp.GetElapsed();

    if (!bMission)
    {
        netLocalIndex[0] = -1;
        netLocalIndex[1] = -1;
    }

    inBytes = 0;
    netOutBytes = 0;

    const float fTime = GetTime();
    for (int i = 0; i < _countof(netDests); i++)
    {
        NetDest& dest = netDests[i];
        if (!bMission)
        {
            dest.Clean();
            dest.arch = GetMyArch();
        }
        else
        {
            dest.nextGroupNum = 0;
        }
        dest.outQueue.Reset();
        dest.lastRecv = fTime;
    }

    inQueue.Reset();
    for (unsigned int i = 0; i < _countof(inPktGroups); i++)
    {
        inPktGroups[i].Reset();
    }

    ticketTail[0] = 0;
    ticketTail[1] = 0;
    memset(joinSlots, 0, sizeof(joinSlots));

    if (!NetGame::IsEnabled())
    {
        for (unsigned int i = 0; i < 2; i++)
        {
            if (!bMission || i < GameLoop::GetNumCameras())
            {
                netLocalIndex[i] = i;
            }
            else
            {
                netLocalIndex[i] = -1;
            }
        }
        netIsHost = true;
    }
}

void NetComm::CreateClient()
{
    if (NetGame::IsEnabled())
    {
        int iLocal = GetLocalIndex(0);
        if (iLocal >= 0)
        {
            netDests[iLocal].pipe = PIPE_LAN;
        }
    }
}

bool isLink;

extern bool isLAN;

void NetComm::EndShell()
{
}

void NetComm::BeginShell()
{
    const float fTime = GetTime();
    for (int i = 0; i < _countof(netDests); ++i)
    {
        netDests[i].lastRecv = fTime;
    }
}

void NetComm::GetBytes(unsigned int& uIn, unsigned int& uOut)
{
    uIn = inBytes;
    uOut = netOutBytes;
}

bool NetComm::IsConnected(int iDest)
{
    return netDests[iDest].connected;
}

void NetComm::SetPLCommandPostPoints(int iIndex, int iPoints)
{
    netDests[iIndex].PLCPs = iPoints;
}

void NetComm::SetPLDeaths(int iIndex, int iDeaths)
{
    netDests[iIndex].PLDeaths = iDeaths;
}

extern "C" void Stage2Log(const char* fmt, ...);
void* GetGalaxyNetworkingForNetComm();

void NetComm::SetConnectType(ConnectType eType)
{
    if (eType == CT_WAN && !GetGalaxyNetworkingForNetComm()) eType = CT_LAN;
    Stage2Log("R0LAN connect type %d", (int)eType);
    switch (eType)
    {
    case CT_LINK:
        isLink = true;
        isLAN = true;
        break;
    case CT_LAN:
        isLink = false;
        isLAN = true;
        break;
    case CT_WAN:
        isLAN = false;
        isLink = false;
        break;
    }
}

void NetComm::SetHost(bool bHost)
{
    netIsHost = bHost;
}

ConnectType NetComm::GetConnectType()
{
    if (isLAN)
    {
        return isLink ? CT_LINK : CT_LAN;
    }
    return CT_WAN;
}

int NetComm::GetJoystickIndex(int iJoystick)
{
    if (iJoystick < 0)
    {
        return -1;
    }
    if (netInShell && iJoystick < 2)
    {
        return iJoystick;
    }
    for (int i = 0; i < 2; ++i)
    {
        if (netLocalIndex[i] == iJoystick)
        {
            return i;
        }
    }
    return -1;
}

int NetComm::GetLocalIndex(int iLocal)
{
    return netLocalIndex[iLocal];
}

float NetComm::GetTime()
{
    return netTime;
}

bool NetCommP::SameAddr(int iDest, int iOther)
{
    if (iDest == iOther)
    {
        return true;
    }
    const int iLocal = NetComm::GetLocalIndex(0);
    if (iDest == iLocal || iOther == iLocal)
    {
        return false;
    }
    const unsigned __int64* pLeft = (unsigned int)iDest < MAX_DESTS
        ? &netDests[iDest].mAddress.mGalaxyId.value
        : &joinSlots[iDest - 69].addr.mGalaxyId.value;
    const unsigned __int64* pRight = (unsigned int)iOther < MAX_DESTS
        ? &netDests[iOther].mAddress.mGalaxyId.value
        : &joinSlots[iOther - 69].addr.mGalaxyId.value;
    return IsSame(pLeft, pRight);
}

NetArch NetComm::GetMyArch()
{
    return NET_ARCH_PC;
}

NetArch NetComm::GetArch(int iDest)
{
    return netDests[iDest].arch;
}

void NetCommP::SetArch(int iDest, NetArch arch)
{
    netDests[iDest].arch = arch;
}

void NetComm::GetTicket(TicketHolder eHolder, PipeType ePipe)
{
    ticketQueue[ePipe][ticketTail[ePipe]++] = eHolder;
}

bool NetComm::IsTicketReady(TicketHolder eHolder, PipeType ePipe)
{
    return ticketQueue[ePipe][0] == eHolder;
}

void NetComm::UseTicket(TicketHolder, PipeType ePipe)
{
    int iCount = ticketTail[ePipe];
    for (int i = 0; i < iCount; ++i)
    {
        ticketQueue[ePipe][i] = ticketQueue[ePipe][i + 1];
    }
    ticketTail[ePipe] = iCount - 1;
}

float NetComm::GetLastRecv(int iDest)
{
    return netDests[iDest].lastRecv;
}

PipeType NetComm::GetPipe(int iDest)
{
    return netDests[iDest].pipe;
}

bool NetComm::IsPipeFull(PipeType ePipe, int iPacketBytes)
{
    float fSent = sendBits[ePipe];
    if (1024.0f > fSent)
    {
        return false;
    }
    return (float)(iPacketBytes * 8) * 0.75f > (float)bps[ePipe] / 20.0f - fSent;
}

void NetComm::SetBandwidth(int iDest, int iUp, int iDown)
{
    netDests[iDest].upBandwidth = iUp;
    netDests[iDest].downBandwidth = iDown;
    if (netIsHost && iDest == 64)
    {
        bool bLAN = NetComm::IsLAN();
        int iPipe = bLAN ? PIPE_LAN : PIPE_INTERNET;
        int iPercent = bLAN ? 100 : bwPercent;
        sendBits[iPipe] = 0.0f;
        bps[iPipe] = iPercent * iUp / 100;
    }
}

extern unsigned __int64 netEnteredLobbyId;

unsigned __int64* __fastcall NetCommP::GetAddr(int iDest)
{
    if ((unsigned int)iDest < MAX_DESTS)
    {
        return &netDests[iDest].mAddress.mGalaxyId.value;
    }
    return &joinSlots[iDest - 69].addr.mGalaxyId.value;
}

void NetComm::SetPing(int iDest, int iPing)
{
    netDests[iDest].ping = iPing;
}

int NetComm::GetPLKills(int iPlayer)
{
    return netDests[iPlayer].PLKills;
}

void NetComm::SetPLKills(int iDest, int iKills)
{
    netDests[iDest].PLKills = iKills;
}

unsigned __int64* __fastcall CopyEnteredLobbyId(unsigned __int64* pID)
{
    *pID = netEnteredLobbyId;
    return pID;
}

void NetSocket::SetAddr(NetSocketPeerRecord& peer, int ip, int port)
{
    peer.mSocketAddress.sin_family = AF_INET;
    peer.mSocketAddress.sin_addr.s_addr = ip;
    peer.mSocketAddress.sin_port = htons(port);
}

void* GetGalaxyMatchmakingForNetComm()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Matchmaking();
}

void* GetGalaxyNetworkingForNetComm()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Networking();
}

int NetComm::GetPing(int iDest)
{
    NetDest& dest = netDests[iDest];
    if (!dest.mAddress.mGalaxyId.value)
    {
        return dest.ping;
    }
    void* pNetworking = GetGalaxyNetworkingForNetComm();
    int iPing = ((galaxy::api::INetworking*)pNetworking)->GetPingWith(dest.mAddress.mGalaxyId);
    return iPing < 0 ? dest.ping : iPing;
}

void NetComm::GetBandwidth(int iDest, int& iUp, int& iDown)
{
    iUp = netDests[iDest].upBandwidth;
    iDown = netDests[iDest].downBandwidth;
    if (netIsHost && iDest == 64)
    {
        iUp = bps[NetComm::IsLAN() ? PIPE_LAN : PIPE_INTERNET];
    }
}

void DoSends();
void DoRecvs();
void __fastcall SendLow(NetPacket* pPacket);
bool __fastcall RecvGroup(NetPktGroup& group, NetPacket* pPacket);
void __fastcall HandleCommPacketOut(NetPacket* pPacket);
namespace gf
{
bool checkError();
}

void NetComm::Update()
{
    DoSends();
    DoRecvs();
}

void NetComm::Send(int iDest, PktType uType, NetPacket* pPacket)
{
    Header(pPacket).src = (unsigned char)iDest;
    Header(pPacket).type = uType;
    if ((unsigned int)iDest < MAX_DESTS)
    {
        netDests[iDest].outQueue.PushBack(pPacket);
    }
    else
    {
        SendLow(pPacket);
    }
    DoSends();
    DoRecvs();
}

void NetComm::Send(int iDest, int uType, NetPktGroup* pGroup)
{
    int uSequence = 0;
    if ((unsigned int)iDest < MAX_DESTS)
    {
        uSequence = netDests[iDest].nextGroupNum++;
    }
    const int iCount = pGroup->pktCount;
    for (int i = 0; i < iCount; ++i)
    {
        NetPacket* pPacket = pGroup->PopFront();
        SetGroup(pPacket, uSequence, i, iCount);
        NetComm::Send(iDest, (PktType)uType, pPacket);
    }
}

bool NetComm::Recv(NetPktGroup& group, PktType eType)
{
    for (NetPacket* pPacket = NetComm::Recv(eType, PKT_NONE);
         pPacket; pPacket = NetComm::Recv(eType, PKT_NONE))
    {
        if (RecvGroup(group, pPacket))
        {
            return true;
        }
    }
    return false;
}

void __fastcall ClearGroup(NetPktGroup& group, int iDest)
{
    for (NetPacket* pPacket = group.GetFront(); pPacket; )
    {
        NetPacket* pNext = pPacket->GetNext();
        if (GetSrc(pPacket) == iDest)
        {
            group.Remove(pPacket);
        }
        pPacket = pNext;
    }
}

void NetComm::Disconnect(int iDest)
{
    ClearGroup(inQueue, iDest);
    for (int i = 0; i < _countof(inPktGroups); ++i)
    {
        ClearGroup(inPktGroups[i], iDest);
    }
    netDests[iDest].Clean();
    if (iDest == 64 && netDests[iDest].mAddress.mGalaxyId.value)
    {
        void* pInterface = GetGalaxyMatchmakingForNetComm();
        ((galaxy::api::IMatchmaking*)pInterface)->LeaveLobby(galaxy::api::GalaxyID(netDests[iDest].mAddress.mGalaxyId.value));
        gf::checkError();
    }
    netDests[iDest].mAddress.mGalaxyId.value = 0;
    NetSocket::SetAddr(netDests[iDest].mAddress, 0, 0);
}

int freeGroupCycle;

void NetCommP::FreePackets()
{
    if (inQueue.pktCount)
    {
        unsigned int iCycle = (unsigned int)freeGroupCycle;
        inPktGroups[iCycle].Free();
        freeGroupCycle = iCycle < 64 ? iCycle : 0;
        for (int i = 0; i < 64; ++i)
        {
            NetPacket* pPacket = inQueue.PopFront();
            if (!pPacket)
            {
                break;
            }
            pPacket->Free();
        }
    }
    else
    {
        inQueue.Free();
        for (int i = 0; i < _countof(netDests); ++i)
        {
            netDests[i].outQueue.Free();
        }
        for (int i = 0; i < _countof(inPktGroups); ++i)
        {
            inPktGroups[i].Free();
        }
    }
}

void __fastcall SendLow(NetPacket* pPacket)
{
    const unsigned int iDest = GetSrc(pPacket);
    HandleCommPacketOut(pPacket);
    NetDrag::Send(pPacket, iDest);
    if (iDest < MAX_DESTS && iDest != 64)
    {
        const int iBytes = pPacket->mMaxIndex - pPacket->mCommIndex;
        sendBits[netDests[iDest].pipe] += (float)(iBytes * 8 + 224);
    }
}

void __fastcall PackHeader(NetPacket* pPacket);

void __fastcall HandleCommPacketOut(NetPacket* pPacket)
{
    PackHeader(pPacket);
}

void __fastcall PackHeader(NetPacket* pPacket)
{
    pPacket->mCommIndex = pPacket->mDataIndex - 5;
    pPacket->mCurIndex = (signed char)pPacket->mCommIndex;
    NetComm::PktHeader header = NetComm::Header(pPacket);
    pPacket->Write(header.type);
    pPacket->Write(header.group);
    pPacket->Write(header.idx);
    pPacket->Write((unsigned char)(header.count | (header.compressed ? 0x80 : 0)));
}

void __fastcall CleanGroups(int iDest, int iSequence)
{
    int iRecent = iSequence - 16;
    int iOld = iRecent - 256;
    if (iRecent < 0)
    {
        iRecent += 0x10000;
    }
    if (iOld < 0)
    {
        iOld += 0x10000;
    }
    for (int i = 0; i < _countof(inPktGroups); ++i)
    {
        NetPktGroup& group = inPktGroups[i];
        if (!group.pktCount)
        {
            continue;
        }
        NetPacket* pFirst = NetPacket::Get(group.firstPkt);
        if (NetComm::Header(pFirst).src != iDest)
        {
            continue;
        }
        const int iGroupSequence = NetComm::Header(pFirst).group;
        const bool bExpired = iOld < iRecent
            ? iGroupSequence >= iOld && iGroupSequence <= iRecent
            : iGroupSequence <= iRecent || iGroupSequence >= iOld;
        if (bExpired)
        {
            group.Free();
        }
    }
}

bool __fastcall RecvGroup(NetPktGroup& complete, NetPacket* pPacket)
{
    CleanGroups(NetComm::Header(pPacket).src, NetComm::Header(pPacket).group);
    if (NetComm::Header(pPacket).count == 1 && NetComm::Header(pPacket).idx == 0)
    {
        pPacket->mNextPkt = pPacket->mPrevPkt = -1;
        complete.Set(pPacket);
        return true;
    }

    NetPktGroup* pPartial = 0;
    for (int i = 0; i < _countof(inPktGroups); ++i)
    {
        NetPktGroup& group = inPktGroups[i];
        if (!group.pktCount)
        {
            continue;
        }
        NetPacket* pFirst = NetPacket::Get(group.firstPkt);
        if (NetComm::Header(pFirst).group == NetComm::Header(pPacket).group &&
            NetComm::Header(pFirst).type == NetComm::Header(pPacket).type &&
            NetComm::Header(pFirst).src == NetComm::Header(pPacket).src)
        {
            pPartial = &group;
            break;
        }
    }
    if (!pPartial)
    {
        for (int i = 0; i < _countof(inPktGroups); ++i)
        {
            if (!inPktGroups[i].pktCount)
            {
                pPartial = &inPktGroups[i];
                break;
            }
        }
        if (!pPartial)
        {
            pPacket->Free();
            return false;
        }
        pPartial->PushBack(pPacket);
        return false;
    }
    else
    {
        NetPacket* pCur = NetPacket::Get(pPartial->firstPkt);
        const int iPackets = pPartial->pktCount;
        for (int i = 0; i < iPackets; ++i)
        {
            NetPacket* pNext = NetPacket::Get(pCur->mNextPkt);
            if (NetComm::Header(pCur).idx == NetComm::Header(pPacket).idx)
            {
                pPartial->Remove(pCur);
            }
            pCur = pNext;
        }
    }
    pPartial->PushBack(pPacket);
    if (pPartial->pktCount != NetComm::Header(pPacket).count)
    {
        return false;
    }

    complete.Reset();
    for (int i = 0; i < NetComm::Header(pPacket).count; ++i)
    {
        NetPacket* pNext = pPartial->PopFront();
        while (NetComm::Header(pNext).idx != i)
        {
            pPartial->PushBack(pNext);
            pNext = pPartial->PopFront();
        }
        complete.PushBack(pNext);
    }
    return true;
}

float& NetCommP::GetLastRecv(int iIndex)
{
    return netDests[iIndex].lastRecv;
}

PipeType& NetCommP::GetPipe(int iDest)
{
    return netDests[iDest].pipe;
}

bool& NetCommP::GetConnected(int iDest)
{
    return netDests[iDest].connected;
}

int& NetCommP::GetLocalIndex(int iDest)
{
    return netLocalIndex[iDest];
}

extern int netDirectPort;

int NetComm::GetDirectPort()
{
    return netDirectPort;
}

NetPacket* NetComm::RecvRange(int iFirstType, int iLastType)
{
    for (NetPacket* pPkt = NetPacket::Get(inQueue.firstPkt); pPkt;
         pPkt = NetPacket::Get(pPkt->mNextPkt))
    {
        int iType = (unsigned char)pPkt->mData[2];
        if (iType >= iFirstType && iType <= iLastType)
        {
            inQueue.Remove(pPkt);
            return pPkt;
        }
    }
    return 0;
}

void NetComm::Reset()
{
    NetPacket::Reset();
}

void NetComm::AdvanceTime(bool bClamp)
{
    LARGE_INTEGER perfCount;
    QueryPerformanceCounter(&perfCount);
    unsigned __int64 ticks = perfCount.QuadPart;
    PblJournal::Record(ticks, PJT_FULL);
    unsigned __int64 dt = ticks - lastTicks;
    lastTicks = ticks;
    netTimeBase.AdvanceTicks(dt);

    float fOld = netTime;
    float fElapsed = netTimeStamp.GetElapsed();
    if (fElapsed < 0.01f)
    {
        return;
    }

    netTimeStamp.Mark();
    netTime = fOld + fElapsed;
    if (bClamp && netTime > fOld + 1.0f)
    {
        netTime = fOld + 0.05f;
    }

    float fDt = netTime - fOld;
    sendBits[0] -= (float)bps[0] * fDt;
    if (sendBits[0] < 0.0f)
    {
        sendBits[0] = 0.0f;
    }
    sendBits[1] -= (float)bps[1] * fDt;
    if (sendBits[1] < 0.0f)
    {
        sendBits[1] = 0.0f;
    }

    NetDrag::Update();
}

NetPacket* NetComm::Recv(PktType eType, PktType eType2)
{
    for (NetPacket* pPkt = NetPacket::Get(inQueue.firstPkt); pPkt; pPkt = NetPacket::Get(pPkt->mNextPkt))
    {
        const int iType = (unsigned char)pPkt->mData[2];
        if (iType == eType || iType == eType2)
        {
            inQueue.Remove(pPkt);
            return pPkt;
        }
    }
    return 0;
}

template void PblJournal::Record<unsigned __int64>(unsigned __int64& value, PblJournalType type);

bool NetComm::IsLAN()
{
    return isLAN;
}

void NetComm::SetBandwidthPercent(int percent)
{
    bwPercent = percent;
    sendBits[PIPE_INTERNET] = 0.0f;
    bps[PIPE_INTERNET] = percent * netDests[64].upBandwidth / 100;
}

int __fastcall FindSource(const void* pSource, unsigned int uType)
{
    NetSocketPeerRecord address = *static_cast<const NetSocketPeerRecord*>(pSource);
    int iDest = 0;
    if (RoutesToHostDestination(uType))
    {
        iDest = 64;
        if (!NetComm::IsLAN())
        {
            unsigned __int64 peerID;
            CopyEnteredLobbyId(&peerID);
            void* pInterface = GetGalaxyMatchmakingForNetComm();
            if (((galaxy::api::IMatchmaking*)pInterface)->GetLobbyOwner(galaxy::api::GalaxyID(peerID)) ==
                static_cast<const NetSocketPeerRecord*>(pSource)->mGalaxyId)
            {
                address.mGalaxyId.value = peerID;
            }
        }
    }

    const unsigned __int64 sourceId = address.mGalaxyId.ToUint64();
    for (; iDest < _countof(netDests); ++iDest)
    {
        if (NetComm::IsLAN())
        {
            int sourceIP, sourcePort, destIP, destPort;
            NetSocket::GetAddr(&address, sourceIP, sourcePort);
            NetSocket::GetAddr(&netDests[iDest].mAddress, destIP, destPort);
            if (sourceIP == destIP && sourcePort == destPort)
            {
                return iDest;
            }
        }
        else if (sourceId == netDests[iDest].mAddress.mGalaxyId.value)
        {
            return iDest;
        }
    }
    return -1;
}

void NetComm::SendVoice(int iDest, PktType type, NetPacket* pPacket, int voiceDataOffset)
{
    Header(pPacket).src = (unsigned char)iDest;
    Header(pPacket).type = static_cast<unsigned char>(type);
    SetGroup(pPacket, voiceDataOffset, 0, 1);
    if ((unsigned int)iDest < MAX_DESTS)
    {
        netDests[iDest].outQueue.PushBack(pPacket);
    }
    else
    {
        SendLow(pPacket);
    }
    DoSends();
    DoRecvs();
}

void DoSends()
{
    for (int iDest = 0; iDest < 64 + netCurMaxHosts; ++iDest)
    {
        if (iDest < 64 && iDest >= netCurMaxPlayers)
        {
            iDest = 64;
        }
        if (NetComm::IsConnected(iDest))
        {
            while (netDests[iDest].outQueue.pktCount > 0)
            {
                NetPacket* pPacket = netDests[iDest].outQueue.PopFront();
                SendLow(pPacket);
            }
        }
    }
}

void __fastcall UnpackHeader(NetPacket* pPacket);

void __fastcall HandleCommPacketIn(NetPacket* pPacket)
{
    UnpackHeader(pPacket);
}

void __fastcall UnpackHeader(NetPacket* pPacket)
{
    pPacket->mCurIndex = (signed char)pPacket->mCommIndex;
    NetComm::PktHeader header;
    unsigned char type;
    pPacket->Read(type);
    header.type = type;
    unsigned short group;
    pPacket->Read(group);
    header.group = group;
    unsigned char idx;
    pPacket->Read(idx);
    header.idx = idx;
    unsigned char count;
    pPacket->Read(count);
    header.count = count & 0x7f;
    header.compressed = count >> 7;
    pPacket->mDataIndex = (char)pPacket->mCurIndex;
    NetComm::Header(pPacket) = header;
}

void DoRecvs()
{
    if (NetComm::IsLAN())
    {
        NetSocket::RecvSockets();
    }
    else
    {
        NetSocket::RecvGalaxySockets();
    }

    for (NetPacket* pPacket = NetDrag::ReceiveLocal(); pPacket; pPacket = NetDrag::ReceiveLocal())
    {
        const unsigned char uType = (unsigned char)pPacket->mData[(signed char)pPacket->mCommIndex];
        int iDest = RoutesToHostDestination(uType) ? 64 : NetComm::GetLocalIndex(0);
        HandleCommPacketIn(pPacket);
        NetComm::Header(pPacket).src = (unsigned char)iDest;
        if ((unsigned int)iDest < MAX_DESTS)
        {
            netDests[iDest].lastRecv = NetComm::GetTime();
            if (iDest < 64)
            {
                const int iGuest = NetGame::GetMyGuest(iDest, 0);
                if (iGuest >= 0)
                {
                    netDests[NetGame::GetMyGuest(iDest, 0)].lastRecv = NetComm::GetTime();
                }
            }
        }
        inQueue.PushBack(pPacket);
    }
}

void __fastcall NetCommP::RecvPacket(NetPacket* pPacket, const void* pSource)
{
    const int iRead = (signed char)pPacket->mCommIndex;
    inBytes += pPacket->mMaxIndex - iRead;
    const unsigned char uType = (unsigned char)pPacket->mData[iRead];
    if (uType == 0xfe || uType == 92 || uType == 0xfd || uType == 59)
    {
        NetSetupP::Recv(pPacket, pSource);
        pPacket->Free();
        return;
    }
    if (uType >= PKT_NONE)
    {
        pPacket->Free();
        return;
    }
    if (uType == PKT_FIND || uType == PKT_FOUND)
    {
        HandleCommPacketIn(pPacket);
        NetSetupP::RecvLan(pPacket, pSource);
        return;
    }

    int iDest;
    if (uType == PKT_JOIN)
    {
        ++gDebugCount;
        iDest = FindSource(pSource, uType);
    }
    else if (uType == PKT_CONSOLE)
    {
        if (IsAdminPacketAuthorized((const unsigned char*)pPacket))
        {
            iDest = NetCommP::FindJoinSource((const int*)pSource);
        }
        else
        {
            iDest = -1;
        }
    }
    else
    {
        iDest = FindSource(pSource, uType);
    }

    if (iDest == -1)
    {
        if (uType == PKT_JOIN || (NetComm::IsLAN() && (uType == PKT_QUERY || uType == PKT_QUERY_RESPONSE)))
        {
            iDest = NetCommP::FindJoinSource((const int*)pSource);
        }
        if (iDest == -1)
        {
            pPacket->Free();
            return;
        }
    }

    if (iDest < MAX_DESTS)
    {
    pPacket = pPacket->Decrypt(NetGame::GetKey(iDest));
    }
    if (!pPacket)
    {
        return;
    }

    HandleCommPacketIn(pPacket);
    NetComm::Header(pPacket).src = (unsigned char)iDest;
    if ((unsigned int)iDest < MAX_DESTS)
    {
        netDests[iDest].lastRecv = NetComm::GetTime();
        if (iDest < 64)
        {
            const int iGuest = NetGame::GetMyGuest(iDest, 0);
            if (iGuest >= 0)
            {
                netDests[NetGame::GetMyGuest(iDest, 0)].lastRecv = NetComm::GetTime();
            }
        }
    }
    inQueue.PushBack(pPacket);
}

bool isLAN;

bool __fastcall RoutesToHostDestination(unsigned int uType)
{
    switch (uType)
    {
    case 0: case 2: case 4: case 7: case 11:
    case 16: case 17: case 18: case 19:
    case 22: case 24: case 25: case 26: case 28:
        return false;
    default:
        return true;
    }
}

int bps[2] = { 0x00a00000, 0x0004b000 };

float sendBits[2];

char netGameName[64] = "SWBF2";

void __fastcall NetCommP::Connect(int iDest, const void* pAddress)
{
    netDests[iDest].mAddress = *static_cast<const NetSocketPeerRecord*>(pAddress);
    netDests[iDest].connected = true;
    netDests[iDest].lastRecv = NetComm::GetTime();
}

int __fastcall NetCommP::FindJoinSource(const int* pAddress)
{
    const float fNow = NetComm::GetTime();
    for (int i = 0; i < _countof(joinSlots); ++i)
    {
        if (IsSame(pAddress, &joinSlots[i].addr))
        {
            joinSlots[i].reqTime = fNow;
            return i + 69;
        }
    }
    for (int i = 0; i < _countof(joinSlots); ++i)
    {
        const float fLast = joinSlots[i].reqTime;
        if (fNow - fLast > 1.0f || fLast == 0.0f)
        {
            joinSlots[i].addr = *reinterpret_cast<const NetSocketPeerRecord*>(pAddress);
            joinSlots[i].reqTime = fNow;
            return i + 69;
        }
    }
    return -1;
}
