#include <stdio.h>
#include <string.h>
#include <winsock2.h>

#include "NetMatch.h"
#include "R0Wire.h"
#include "NetSetup.h"
#include "pcNetSocket.h"
#include "NetComm.h"
#include "NetGame.h"
#include "NetPacket.h"
#include "PebbleFL/Common/PblJournal.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "Steam/gfGalaxy.h"

#include "Team.h"
#include "PlayerProfile.h"
#include "LuaCallbacks_Options.h"

const char* GetNextMissionForLobby();
const char* GetEncodedLobbyPassword();
extern bool netAutoAim, netAutoAssignTeams, netTeamDamage, netShowNames, netHeroesEnabled;
extern int netNumBots, netPlayerLimit, netMinPlayersToAutoLaunchDedicated;
extern int gSpawnInvicibility;
extern int netHeroRuleUnlock, netHeroRuleUnlockVal, netHeroRuleTeam;
extern int netHeroRulePlayer, netHeroRuleRespawn, netHeroRuleRespawnVal;

#include "Steam/gfSteamAuth.h"
#include "Steam/utf8.h"
#include "FLGuiManager.h"
#include "ShellLoop.h"
#include "PebbleFL/Common/PblRandom.h"

void* GetGalaxyFriends();
void* GetGalaxyUser();
extern bool netLoginPending;
extern int netLoginFailureReason;
static void HandleQueryPackets();

char netLoginOverrideName[256];

extern int netDirectPort;
extern int netLoginErrorLevel;
extern int updatePercent;
extern int netNoCableCount;
extern int netConnectState;
extern int netMatchOperation;
extern int netLobbyState;
extern int netLanRegisterState;
extern char const* gameErrorMsg;
extern int gameErrorLvl;
extern char const* netLoginErrorMessage;
extern float netNextLanQueryTime;
extern int netLanQueryCount;
extern unsigned int netLanQuerySequence;
extern unsigned __int64 netLocalGSID;
extern unsigned int netBroadcastSendSocket;
extern unsigned int netBroadcastRecvSocket;
extern bool netLobbyRequestPending;
extern bool netLeavingLobby;
extern bool netHandlingFindPacket;

static NetArch archFilter = NET_ARCH_ANY;
extern unsigned __int64 netEnteredLobbyId;
extern unsigned __int64 netCreatedLobbyId;
extern unsigned __int64 netFindSessionId;
extern char netLocalIPText[18];
extern NetAddr myAddr;

void* GetGalaxyMatchmaking();
hostent* getlocalhost();
bool PumpGalaxyMatchmaking();
void StartRegisterLanGame();
void UpdateRegisterLanGame();
void EndFindLanGames();

void ReadString(NetPktGroup& group, char* text, unsigned int capacity);
void WriteString(NetPktGroup& group, const char* text, unsigned int capacity);

unsigned int NetSetup::GetPassword()
{
    return NetSetup::mPasswordHash;
}

static bool IsPrivateIP(unsigned long addr)
{
    unsigned int ip = ntohl(addr);
    unsigned int b1 = ip >> 24;
    unsigned int b2 = (ip >> 16) & 0xff;
    return b1 == 10 || (b1 == 172 && b2 - 16 <= 15) ||
           (b1 == 192 && b2 == 168);
}

unsigned long GetPrivateIP()
{
    hostent* host = getlocalhost();
    if (!host)
    {
        return 0;
    }
    int index = 0;
    char* address;
    while ((address = host->h_addr_list[index]) != 0)
    {
        unsigned long ip = *(unsigned long*)address;
        if (IsPrivateIP(ip))
        {
            return ip;
        }
        ++index;
    }
    return 0;
}

void NetAddr::GetAddr(NetSocketPeerRecord& out, NetKey*) const
{
    out.mGalaxyId = mGalaxyId;
    if (NetComm::IsLAN())
    {
        if (!hasPriv)
        {
            __debugbreak();
        }
        NetSocket::SetAddr(out, privAddr, privPort);
    }
}

bool IsSameNet(NetAddr& left, NetAddr& right)
{
    if (NetComm::IsLAN())
    {
        return true;
    }
    return left.mGalaxyId.value == right.mGalaxyId.value;
}

extern "C" void Stage2Log(const char* fmt, ...);
bool R0Wire::sOld = false;
static bool r0HostOld;
static bool r0PlayerOld[64];
static struct { int iAddr, iPort; } r0OldHosts[64];
static unsigned int r0OldHostCount;

bool R0Wire::HostIsOld()
{
    return r0HostOld && !NetComm::IsHost();
}

bool R0Wire::PlayerIsOld(int iPlayer)
{
    return (unsigned int)iPlayer < 64 && iPlayer != NetComm::GetLocalIndex(0) && r0PlayerOld[iPlayer];
}

void R0Wire::SetPlayerOld(int iPlayer, bool bOld)
{
    if ((unsigned int)iPlayer < 64)
    {
        r0PlayerOld[iPlayer] = bOld;
        Stage2Log("R0WIRE player %d speaks %s", iPlayer, bOld ? "v1.1" : "2017");
    }
}

void R0Wire::NoteHost(int iAddr, int iPort, bool bOld)
{
    int iFree = -1;
    for (int i = 0; i < 64; ++i)
    {
        if (r0OldHosts[i].iAddr == iAddr && r0OldHosts[i].iPort == iPort)
        {
            if (!bOld)
            {
                r0OldHosts[i].iAddr = 0;
            }
            return;
        }
        if (iFree < 0 && !r0OldHosts[i].iAddr)
        {
            iFree = i;
        }
    }
    if (bOld)
    {
        if (iFree < 0)
        {
            iFree = r0OldHostCount++ % 64;
        }
        r0OldHosts[iFree].iAddr = iAddr;
        r0OldHosts[iFree].iPort = iPort;
    }
}

void R0Wire::SelectHost(int iAddr, int iPort)
{
    r0HostOld = false;
    for (int i = 0; i < 64; ++i)
    {
        if (iAddr && r0OldHosts[i].iAddr == iAddr && r0OldHosts[i].iPort == iPort)
        {
            r0HostOld = true;
        }
    }
    Stage2Log("R0WIRE host speaks %s", r0HostOld ? "v1.1" : "2017");
}

struct R0JoinWalk
{
    const unsigned char* pData;
    unsigned int uBits, uPos;

    unsigned int Get(unsigned int uCount)
    {
        unsigned int uValue = 0;
        for (unsigned int i = 0; i < uCount; ++i, ++uPos)
        {
            if (uPos < uBits && (pData[uPos >> 3] >> (uPos & 7) & 1))
            {
                uValue |= 1u << i;
            }
        }
        return uValue;
    }

    bool Zero(unsigned int uCount)
    {
        bool bZero = true;
        while (uCount--)
        {
            bZero &= !Get(1);
        }
        return bZero;
    }

    bool Align() { return Zero(-(int)uPos & 31); }

    bool Walk(bool bOld, unsigned int uGuests)
    {
        bool bValid = true;
        uPos = 12 + 32 + 3 + 2;
        uPos += 8 * Get(8);
        bValid &= Align();
        uPos += bOld ? 32 : 64;
        for (unsigned int i = 0; i < uGuests; ++i)
        {
            uPos += 8 * Get(8);
        }
        uPos += 32 * (1 + uGuests);
        if (Get(1))
        {
            uPos += 32;
        }
        uPos += 2;
        for (int j = 0; j < 2; ++j)
        {
            if (bOld)
            {
                uPos += 48;
                if (Get(1))
                {
                    uPos += 49;
                }
            }
            else
            {
                bValid &= Align();
                bValid &= Zero(64);
                if (Get(1))
                {
                    uPos += 48;
                }
            }
        }
        uPos += bOld ? 33 : 1;
        bValid &= Align();
        return bValid && uPos == uBits;
    }
};

bool R0Wire::IsOldJoin(NetPktGroup& group, unsigned int uGuests)
{
    NetPacket* pPacket = group.GetFront();
    if (!pPacket)
    {
        return false;
    }
    R0JoinWalk walk;
    walk.pData = (const unsigned char*)&pPacket->mData[pPacket->mDataIndex];
    walk.uBits = 8 * (pPacket->mMaxIndex - pPacket->mDataIndex);
    const bool bOld = walk.Walk(true, uGuests);
    const bool bNew = walk.Walk(false, uGuests);
    Stage2Log("R0WIRE join of %u words fits v1.1 %d, 2017 %d", walk.uBits / 32, bOld, bNew);
    return bOld && !bNew;
}

void R0WriteGsid(NetPktGroup& group, unsigned __int64 id)
{
    group.WriteBytes((const char*)&id, R0Wire::sOld ? 4 : 8);
}

void R0ReadGsid(NetPktGroup& group, unsigned __int64& id)
{
    id = 0;
    group.ReadBytes((char*)&id, R0Wire::sOld ? 4 : 8);
}

void ReadSessionId(NetPktGroup& group, NetSessionId& session)
{
    if (R0Wire::sOld)
    {
        unsigned int uId;
        group.ReadBits(uId, 32);
        session.id = uId;
        return;
    }
    unsigned __int64 bits;
    group.ReadBytes((char*)&bits, sizeof(bits));
    session.id = bits;
}

void NetMatch::StartRegisterGame(bool)
{
    netMatchOperation = 0;
    if (NetComm::IsLAN())
    {
        if (!netLanRegisterState)
        {
            netDirectPort = NetSocket::OpenDirectSocket(true);
            NetAddr* addr = &NetSetupP::GetMyAddr();
            if (addr->hasPriv)
            {
                addr->privPort = NetComm::GetDirectPort();
                netLanRegisterState = 1;
                StartRegisterLanGame();
                netMatchOperation = 1;
            }
        }
        return;
    }
    if (!gf::isInitialized() || !GetGalaxyMatchmaking() || netEnteredLobbyId ||
        netLobbyRequestPending || netLobbyState)
    {
        return;
    }

    netMatchOperation = 1;
    void* matchmaking = GetGalaxyMatchmaking();
    ((galaxy::api::IMatchmaking*)matchmaking)->CreateLobby(2, NetSetup::GetMaxPlayers(), false, 2);
    if (!gf::checkError())
    {
        netLobbyState = 3;
        netLobbyRequestPending = true;
        netLeavingLobby = false;
        netCreatedLobbyId = 0;
        netEnteredLobbyId = 0;
    }
}

bool NetMatch::GetPlayerDataByAddress(const NetAddr&, int, FindGamePlayer&)
{
    return false;
}

bool NetMatch::PingServerByAddress(const NetAddr&)
{
    return gf::isInitialized() != 0;
}

int NetMatch::GetPercentDone()
{
    return NetMatch::IsDoneFindGames() ? 101 : updatePercent;
}

void __fastcall NetMatch::EndFindGames(bool clearMatchmaking)
{
    if (clearMatchmaking)
    {
        netMatchOperation = 0;
        if (netLanRegisterState != 2)
        {
            NetSocket::CloseDirectSocket();
            netDirectPort = 0;
        }
    }
    if (NetComm::IsLAN())
    {
        EndFindLanGames();
        return;
    }
    netLobbyState = 0;
}

void NetMatch::UpdateFindGames()
{
    if (NetComm::IsLAN())
    {
        UpdateFindLanGames();
    }
    else
    {
        PumpGalaxyMatchmaking();
    }
}

bool NetMatch::IsDoneFindGames()
{
    if (NetComm::IsLAN())
    {
        return false;
    }
    return netLobbyState == 2;
}

void NetMatch::StartJoinGame(NetAddr& address, NetKey&)
{
    R0Wire::SelectHost(address.privAddr, address.privPort);
    netMatchOperation = 2;
    if (NetComm::IsLAN())
    {
        NetAddr* addr = &NetSetupP::GetMyAddr();
        if (addr->hasPriv)
        {
            addr->privPort = NetComm::GetDirectPort();
        }
        else
        {
            __debugbreak();
        }
    }
    else if (gf::isInitialized())
    {
        void* matchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)matchmaking)->JoinLobby(address.mGalaxyId);
        if (gf::checkError())
        {
            return;
        }
        netLobbyState = 3;
        netConnectState = 0;
    }
    else
    {
        netLobbyState = 3;
        netConnectState = 0;
    }
    netEnteredLobbyId = 0;
    netCreatedLobbyId = 0;
}

void NetMatch::EndJoinGame()
{
    netMatchOperation = 0;
    if (NetComm::IsLAN())
    {
        if (netLanRegisterState != 2)
        {
            NetSocket::CloseDirectSocket();
            netDirectPort = 0;
        }
    }
    else
    {
        netLobbyState = 0;
    }
    netEnteredLobbyId = 0;
}

bool NetMatch::StartConnect(NetAddr& address, NetKey& key, int destination)
{
    if (NetComm::IsLAN())
    {
        return true;
    }
    return false;
}

bool NetMatch::UpdateConnect(NetAddr&, NetKey&, int, int& connected)
{
    if (!NetComm::IsLAN())
    {
        bool hasLobby = netEnteredLobbyId != 0;
        connected = hasLobby ? 13 : JRR_CONNECTION_LOST;
        PumpGalaxyMatchmaking();
        if (netLobbyState != 3)
        {
            int state = netConnectState;
            switch (state)
            {
            case 0:
                break;
            case 1:
                connected = 11;
                break;
            case 2:
                connected = JRR_FULL;
                break;
            default:
                connected = 12;
                break;
            }
            return state == 0;
        }
    }
    else
    {
        connected = 13;
    }
    return true;
}

void NetMatch::EndConnect(NetAddr&, NetKey&, int) {}

void NetMatch::SetNoCableError()
{
    int count = ++netNoCableCount;
    if (count > 4 && netLoginErrorLevel < 9)
    {
        NetSetup::SetErrorMode(true);
        bool link = NetComm::IsLAN();
        netLoginErrorLevel = 9;
        netLoginErrorMessage = "xlive.errors.nocable_syslink";
        if (!link)
        {
            netLoginErrorMessage = "xlive.errors.nocable";
        }
        return;
    }
}

void NetMatch::SetLocalGSID(unsigned __int64 id)
{
    netLocalGSID = id;
    NetGame::SetPlayerGSID(0, id);
}

void NetMatch::ClearGameError()
{
    gameErrorMsg = 0;
    gameErrorLvl = 0;
}

void __fastcall NetMatch::ReceiveLanRegisterPacket(NetPacket* packet, const void* source)
{
    if (netIsHost)
    {
        HandleFindPacket(packet);
    }
    else
    {
        HandleFoundPacket(packet, source);
    }
}

void __fastcall HandleFindPacket(NetPacket* packet)
{
    if (netHandlingFindPacket)
    {
        packet->Free();
        return;
    }
    netHandlingFindPacket = true;
    if (packet->mData[2])
    {
        packet->Free();
        netHandlingFindPacket = false;
        return;
    }

    NetPktGroup group;
    group.Set(packet);
    group.BeginRead();
    unsigned int challenge = 0;
    unsigned int type;
    group.ReadBits(challenge, 32);
    group.ReadBits(type, 12);
    bool accepted = false;
    if (type == 1)
    {
        group.ReadBits(type, 2);
        accepted = archFilter == NET_ARCH_ANY || type == (unsigned int)archFilter;
    }
    packet->Free();
    if (accepted)
    {
        group.BeginWrite();
        group.WriteBits(challenge, 32);
        group.WriteBits(1, 12);
        group.WriteBits(NetComm::GetMyArch(), 2);
        WriteString(group, NetSetup::GetHostName(), 64);
        WriteString(group, NetSetup::GetGameType(), 64);
        if (NetComm::IsLAN())
        {
            group.WriteBits(0, 32);
            group.WriteBits(0, 32);
            group.WriteBits(NetComm::GetDirectPort(), 16);
        }
        group.WriteBits(NetSetup::GetMaxPlayers(), 6);
        group.WriteBits(NetSetup::GetNumPlayers(), 6);
        group.EndWrite();
        NetComm::Send(68, PKT_FOUND, group.pktPtr);
    }
    netHandlingFindPacket = false;
}

void __fastcall HandleFoundPacket(NetPacket* packet, const void* source)
{
    NetPktGroup group;
    group.Set(packet);
    group.BeginRead();
    if ((unsigned char)packet->mData[2] == 1)
    {
        unsigned int sequence;
        group.ReadBits(sequence, 32);
        if (sequence == netLanQuerySequence)
        {
            unsigned int type;
            group.ReadBits(type, 12);
            if (type == 1)
            {
                group.ReadBits(type, 2);
                FindGameData data;
                ReadString(group, data.mName, 64);
                ReadString(group, data.mMapType, 32);
                NetAddr address;
                NetKey key;

                NetSessionId session;
                if (NetComm::IsLAN())
                {
                    unsigned int bits;
                    group.ReadBits(bits, 32);
                    key.id = bits;
                    group.ReadBits(bits, 32);
                    group.ReadBits(bits, 16);
                    int sourceIp, sourcePort;
                    NetSocket::GetAddr(source, sourceIp, sourcePort);
                    address = NetAddr(sourceIp, bits, 0);
                    R0Wire::NoteHost(sourceIp, bits, key.id != 0);
                }
                unsigned int maxPlayers, numPlayers;
                group.ReadBits(maxPlayers, 6);
                group.ReadBits(numPlayers, 6);
                data.mNumPlayers = numPlayers;
                data.mMaxPlayers = maxPlayers ? maxPlayers : 64;
                data.mMapName[0] = 0;
                NetSetupP::AddGame(address);
                NetSetupP::UpdateGame(address, &key, &session, NetSetup::GetGameVersion(), data, 0);
            }
        }
    }
    packet->Free();
}

void UpdateFindLanGames()
{
    float now = NetComm::GetTime();
    if (now > netNextLanQueryTime)
    {
        ++netLanQueryCount;
        netNextLanQueryTime = now + 0.2f;
        NetPktGroup packet;
        packet.BeginWrite();
        packet.WriteBits(netLanQuerySequence, 32);
        packet.WriteBits(1, 12);
        packet.WriteBits(NetComm::GetMyArch(), 2);
        packet.EndWrite();
        NetComm::Send(68, PKT_FIND, packet.pktPtr);
    }
    for (NetPacket* packet = NetComm::Recv(PKT_FOUND, PKT_FIND);
         packet; packet = NetComm::Recv(PKT_FOUND, PKT_FIND))
    {
        HandleFoundPacket(packet, 0);
    }
}

void NetMatch::HostGetAddr(NetAddr& address, NetAddr& output, int destination)
{
    unsigned __int64* peer = NetCommP::GetAddr(destination);
    if (NetComm::IsLAN())
    {
        int ip, port;
        NetSocket::GetAddr(peer, ip, port);
        if (ip)
        {
            output.mGalaxyId = address.mGalaxyId;
            output.hasPriv = address.hasPriv;
            output.privAddr = ip;
            output.privPort = port;
        }
        else
        {
            __debugbreak();
        }
        NetSetupP::GetMyAddr() = address;
    }
    else
    {
        output.mGalaxyId.value = *peer;
    }
}

char* NetMatch::GetIPAddr()
{
    netLocalIPText[0] = 0;
    hostent* host = getlocalhost();
    if (host)
    {
        for (int i = 0; host->h_addr_list[i]; ++i)
        {
            strlcpy(netLocalIPText, inet_ntoa(*(in_addr*)host->h_addr_list[i]), sizeof(netLocalIPText));
        }
        JournalString(netLocalIPText, sizeof(netLocalIPText));
    }
    return netLocalIPText;
}

void NetMatch::GetSessionId(NetSessionId& session)
{
    session.id = netCreatedLobbyId;
}

char const* NetMatch::GetLoginOverrideName(int  )
{
    if (NetComm::IsLAN() || !gf::isInitialized())
    {
        return 0;
    }

    if (!netLoginOverrideName[0])
    {
        std::string sName;
        const char* pcName = 0;
        if (gf::_sap())
        {
            pcName = gf::_sap()->GetPersonaName();
        }
        if (!pcName)
        {
            void* pFriends = GetGalaxyFriends();
            pcName = ((galaxy::api::IFriends*)pFriends)->GetPersonaName();
        }
        sName = pcName;

        std::string sValid;
        utf8::replace_invalid(sName.begin(), sName.end(), std::back_inserter(sValid), '?');
        sName.clear();

        std::string::iterator it = sValid.begin();
        std::string::iterator end = sValid.end();
        while (it != end)
        {
            unsigned int cp = utf8::next(it, end);
            if (cp > 0x80)
            {
                cp = '?';
            }
            utf8::append(cp, std::back_inserter(sName));
        }

        memset(netLoginOverrideName, 0, sizeof(netLoginOverrideName));
        sName.copy(netLoginOverrideName, sizeof(netLoginOverrideName) - 1);
    }
    return netLoginOverrideName;
}

bool NetMatch::UpdateLogin(int iViewport)
{
    PumpGalaxyMatchmaking();
    return !netLoginPending;
}

void NetMatch::UpdateRegisterGame()
{
    if (NetComm::IsLAN())
    {
        if (netLanRegisterState)
        {
            UpdateRegisterLanGame();
        }
    }
    else
    {
        HandleQueryPackets();
        PumpGalaxyMatchmaking();
    }
}

bool NetMatch::IsLoginSuccessful(int  , bool  )
{
    if (!gf::isInitialized())
    {
        return false;
    }
    void* pUser = GetGalaxyUser();
    return ((galaxy::api::IUser*)pUser)->SignedIn();
}

bool NetMatch::UpdatePresence(bool  )
{
    return false;
}

void NetMatch::GetLoginError(char const*& pcError, int& iSeverity)
{
    pcError = netLoginErrorMessage;
    iSeverity = netLoginErrorLevel;
}

void NetMatch::CancelLogin(int  , bool  )
{
    netLoginErrorMessage = 0;
    netLoginErrorLevel = 0;
    netNoCableCount = 0;
    if (gf::isInitialized())
    {
        void* pFriends = GetGalaxyFriends();
        ((galaxy::api::IFriends*)pFriends)->DeleteRichPresence("connect");
    }
    netLobbyState = 0;
    netCreatedLobbyId = 0;
    netEnteredLobbyId = 0;
    netConnectState = 0;
    netLoginPending = false;
    netLoginFailureReason = 0;
    netLobbyRequestPending = false;
    netLeavingLobby = false;
    updatePercent = 0;
}

void NetMatch::GetGameError(char const*& pcError, int& iSeverity)
{
    pcError = gameErrorMsg;
    iSeverity = gameErrorLvl;
}

char const* gameErrorMsg;

int gameErrorLvl;

int updatePercent;

void ReadAddr(NetPktGroup& group, NetAddr& address)
{
    if (R0Wire::sOld)
    {
        unsigned int uAddr, uPort, uFlag;
        group.ReadBits(uAddr, 32);
        group.ReadBits(uPort, 16);
        group.ReadBits(uFlag, 1);
        if (uFlag)
        {
            group.ReadBits(uFlag, 1);
            group.ReadBits(uAddr, 32);
            group.ReadBits(uPort, 16);
        }
        address.mGalaxyId.value = 0;
        address.hasPriv = uAddr != 0;
        address.privAddr = uAddr;
        address.privPort = uPort;
        return;
    }
    unsigned __int64 publicId;
    group.ReadBytes((char*)&publicId, sizeof(publicId));
    address.mGalaxyId.value = publicId;
    unsigned int bits;
    group.ReadBits(bits, 1);
    address.hasPriv = bits != 0;
    if (address.hasPriv)
    {
        group.ReadBits(bits, 32);
        address.privAddr = bits;
        group.ReadBits(bits, 16);
        address.privPort = bits;
    }
}

bool NetMatch::UpdateFindAddress()
{
    return true;
}

void NetMatch::SetAddr(NetAddr& address, const NetSocketPeerRecord& peer)
{
    address.mGalaxyId = peer.mGalaxyId;
}

void WriteSessionId(NetPktGroup& group, NetSessionId& session)
{
    unsigned __int64 bits = session.id;
    if (R0Wire::sOld)
    {
        group.WriteBits((unsigned int)bits, 32);
        return;
    }
    group.WriteBytes((const char*)&bits, sizeof(bits));
}

void WriteAddr(NetPktGroup& group, NetAddr& address)
{
    if (R0Wire::sOld)
    {

        const bool bKnown = address.hasPriv && address.privAddr;
        const bool bPrivate = bKnown && IsPrivateIP((unsigned int)address.privAddr);
        group.WriteBits(bKnown && !bPrivate ? (unsigned int)address.privAddr : 0, 32);
        group.WriteBits(bKnown && !bPrivate ? (unsigned int)address.privPort : 0, 16);
        group.WriteBits(bPrivate ? 1 : 0, 1);
        if (bPrivate)
        {
            group.WriteBits(1, 1);
            group.WriteBits((unsigned int)address.privAddr, 32);
            group.WriteBits((unsigned int)address.privPort, 16);
        }
        return;
    }
    unsigned __int64 publicId = address.mGalaxyId.value;
    group.WriteBytes((const char*)&publicId, sizeof(publicId));
    group.WriteBits(address.hasPriv ? 1 : 0, 1);
    if (address.hasPriv)
    {
        group.WriteBits((unsigned int)address.privAddr, 32);
        group.WriteBits((unsigned int)address.privPort, 16);
    }
}

void NetMatch::EndFindAddress() {}

void NetMatch::ClientGetAddr(NetAddr&) {}

NetAddr::NetAddr(int addr, int port, int overridePort)
{
    mGalaxyId.value = 0;
    if (!addr)
    {
        __debugbreak();
        return;
    }
    privAddr = addr;
    privPort = overridePort ? overridePort : port;
    hasPriv = true;
}

void NetMatch::StartFindAddress()
{
    if (NetComm::IsLAN())
    {
        NetAddr* addr = &NetSetupP::GetMyAddr();
        unsigned long ip = GetPrivateIP();
        addr->privAddr = ip;
        if (ip)
        {
            addr->mGalaxyId.value = 0;
            addr->hasPriv = true;
        }
    }
    else
    {
        NetAddr* addr = &NetSetupP::GetMyAddr();
        addr->hasPriv = false;
        addr->privAddr = 0;
        addr->privPort = 0;
    }
}

unsigned __int64 NetMatch::GetLocalGSID()
{
    return netLocalGSID;
}

void NetMatch::SetRegisterArchFilter()
{
    archFilter = NET_ARCH_ANY;
}

void StartRegisterLanGame()
{
    netLobbyState = 0;
    netLobbyRequestPending = false;
    netLeavingLobby = false;
    netCreatedLobbyId = 0;
    netEnteredLobbyId = 0;
    NetSocket::OpenBroadcastSockets();
}

void EndRegisterLanGame()
{
    NetMatch::SetRegisterArchFilter();
    NetSocket::CloseBroadcastSockets();
}

void UpdateRegisterLanGame()
{
    NetPacket* packet;
    while ((packet = NetComm::Recv(PKT_FIND, PKT_FOUND)) != 0)
    {
        HandleFindPacket(packet);
    }
    HandleQueryPackets();
}

void NetMatch::SetGameError(const char* message, int severity)
{
    extern const char* gameErrorMsg;
    extern int gameErrorLvl;
    gameErrorMsg = message;
    gameErrorLvl = severity;
    if (netInShell || severity < 6)
    {
        return;
    }
    GuiManager* gui = GuiManager::Instance();
    if (gui->IsErrorOpen())
    {
        gui->CloseError(false, true);
    }
    NetSetup::RequestQuit(0);
    ShellLoop::SetNetCableErrorOnEnter(gameErrorLvl, gameErrorMsg);
    gameErrorMsg = 0;
    gameErrorLvl = 0;
}

void NetMatch::EndRegisterGame()
{
    if (NetComm::IsLAN())
    {
        EndRegisterLanGame();
        NetSocket::CloseDirectSocket();
        netDirectPort = 0;
        netLanRegisterState = 0;
        return;
    }
    if (!gf::isInitialized())
    {
        return;
    }
    if (netCreatedLobbyId)
    {
        void* matchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)matchmaking)->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "galaxy_lobby_cancelled", gf::utils::ToString(true));
    }
    if (netEnteredLobbyId)
    {
        void* matchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)matchmaking)->LeaveLobby(galaxy::api::GalaxyID(netEnteredLobbyId));
        netLeavingLobby = true;
    }
    netEnteredLobbyId = 0;
    netCreatedLobbyId = 0;
}

void NetMatch::ChangeRegisterGame()
{
}

void __cdecl NetMatch::ReceiveRegisterPacket(const char*  , int  , const void*  )
{
}

void NetMatch::HandleLoginError(bool)
{
    netLoginErrorMessage = 0;
    netLoginErrorLevel = 0;
    netNoCableCount = 0;
}

void NetMatch::PauseFindGames() {}

static void StartFindLanGames()
{
    NetSocket::OpenBroadcastSockets();
    netNextLanQueryTime = 0.0f;
    netLanQueryCount = 0;
    netLanQuerySequence = netRandom.GetInt();
}

void NetMatch::StartFindGames(bool, FindType, const char*, NetSessionId* id)
{
    if (id)
    {
        netFindSessionId = id->id;
    }
    netMatchOperation = 2;
    if (NetComm::IsLAN())
    {
        if (!netDirectPort)
        {
            netDirectPort = NetSocket::OpenDirectSocket(false);
        }
        StartFindLanGames();
        return;
    }
    if (gf::isInitialized())
    {
        netLobbyState = 1;
        void* matchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)matchmaking)->AddRequestLobbyListStringFilter("galaxy_lobby_cancelled", "1", 1);
        matchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)matchmaking)->RequestLobbyList(false);
    }
}

void NetMatch::UpdateJoinGame()
{
    if (!NetComm::IsLAN())
    {
        PumpGalaxyMatchmaking();
    }
}

void EndFindLanGames()
{
    NetSocket::CloseBroadcastSockets();
}

unsigned int netLobbyPublishPumps = 5;

static void HandleQueryPackets()
{
    if (NetComm::IsLAN())
    {
        NetPacket* pPkt;
        while ((pPkt = NetComm::Recv(PKT_QUERY, PKT_NONE)) != 0)
        {
            if (!NetGame::IsHost())
            {
                pPkt->Free();
                continue;
            }

            int iSrc = GetSrc(pPkt);
            NetPktGroup group;
            group.Set(pPkt);
            group.BeginRead();
            unsigned int uWord = 0;
            unsigned int uNibble = 0;
            unsigned int uNone;
            group.ReadBits(uNone, 1);
            if (!uNone)
            {
                group.ReadBits(uWord, 32);
                group.ReadBits(uNibble, 4);
            }
            pPkt->Free();

            int iReinf0 = Team::GetPtr(1) ? Team::GetPtr(1)->GetCurReinforcements() : 300;
            int iReinf1 = Team::GetPtr(2) ? Team::GetPtr(2)->GetCurReinforcements() : 300;
            int iPlaying = 0;
            for (int i = 0; i < 64; i++)
            {
                bool bPlaying = NetGame::IsPlaying(i, false);
                if (!NetGame::IsClient())
                {
                    bPlaying |= NetGame::IsPlayingNext(i);
                }
                if (bPlaying)
                {
                    iPlaying++;
                }
            }
            unsigned char u8Turns = PlayerProfile::GetCurProfile()->mOnlineOptions.mu8TurnsPerSecond;

            group.BeginWrite();
            group.WriteBits(uWord, 32);
            group.WriteBits(uNibble, 4);
            WriteString(group, NetSetup::GetHostName(), 64);
            WriteString(group, NetSetup::GetGameType(), 64);
            WriteString(group, GetNextMissionForLobby(), 64);
            group.WriteBits(netAutoAim != 0, 1);
            group.WriteBits(netAutoAssignTeams != 0, 1);
            group.WriteBits(netTeamDamage != 0, 1);
            group.WriteBits(NetSetup::mPasswordHash != 0, 1);
            group.WriteBits(netNumBots, 8);
            group.WriteBits(iReinf0, 11);
            group.WriteBits(iReinf1, 11);
            group.WriteBits(iPlaying, 7);
            group.WriteBits(netPlayerLimit, 7);
            group.WriteBits(1, 3);
            group.WriteBits(u8Turns, 8);
            group.WriteBits(netMinPlayersToAutoLaunchDedicated, 7);
            group.WriteBits(PlayerPrefs::mAllUserPrefs[0].mDifficulty, 2);
            group.WriteBits(netShowNames != 0, 1);
            group.WriteBits(gSpawnInvicibility, 6);
            group.WriteBits(netHeroesEnabled != 0, 1);
            if (netHeroesEnabled)
            {
                group.WriteBits(netHeroRuleUnlock, 4);
                group.WriteBits(netHeroRuleUnlockVal, 8);
                group.WriteBits(netHeroRuleTeam, 3);
                group.WriteBits(netHeroRulePlayer, 4);
                group.WriteBits(netHeroRuleRespawn, 2);
                group.WriteBits(netHeroRuleRespawnVal, 10);
            }
            group.EndWrite();
            NetComm::Send(iSrc, PKT_QUERY_RESPONSE, group.pktPtr);
        }
        return;
    }

    if (!NetGame::IsHost() || netCreatedLobbyId == 0)
    {
        return;
    }

    if (netLobbyPublishPumps >= 5)
    {
        netLobbyPublishPumps = 0;
        galaxy::api::IMatchmaking* matchmaking;
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_str_host_name", NetSetup::GetHostName());
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_str_game_type", NetSetup::GetGameType());
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_str_map_name", GetNextMissionForLobby());
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_bool_netAutoAim", gf::utils::ToString(netAutoAim));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_bool_netAutoAssignTeams", gf::utils::ToString(netAutoAssignTeams));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_bool_netTeamDamage", gf::utils::ToString(netTeamDamage));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_bool_has_password", gf::utils::ToString(NetSetup::mPasswordHash != 0));
        if (NetSetup::mPasswordHash)
        {
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "galaxy_lobby_password", GetEncodedLobbyPassword());
        }

        int iReinf0 = Team::GetPtr(1) ? Team::GetPtr(1)->GetCurReinforcements() : 300;
        int iReinf1 = Team::GetPtr(2) ? Team::GetPtr(2)->GetCurReinforcements() : 300;
        int iPlaying = 0;
        for (int i = 0; i < 64; i++)
        {
            bool bPlaying = NetGame::IsPlaying(i, false);
            if (!NetGame::IsClient())
            {
                bPlaying |= NetGame::IsPlayingNext(i);
            }
            if (bPlaying)
            {
                iPlaying++;
            }
        }
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_netNumBots", gf::utils::ToString(netNumBots));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_r0", gf::utils::ToString(iReinf0));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_r1", gf::utils::ToString(iReinf1));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_int_numPlayers", gf::utils::ToString(iPlaying));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_int_netPlayerLimit", gf::utils::ToString(netPlayerLimit));
        unsigned char u8Turns = PlayerProfile::GetCurProfile()->mOnlineOptions.mu8TurnsPerSecond;
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_int_serverType", gf::utils::ToString(1));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgd_int_turns_per_second", gf::utils::ToString((int)u8Turns));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_netMinPlayersToAutoLaunchDedicated", gf::utils::ToString(netMinPlayersToAutoLaunchDedicated));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_mDifficulty", gf::utils::ToString(PlayerPrefs::mAllUserPrefs[0].mDifficulty));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_netShowNames", gf::utils::ToString(netShowNames));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_gSpawnInvicibility", gf::utils::ToString(gSpawnInvicibility));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_netHeroesEnabled", gf::utils::ToString(netHeroesEnabled));
        if (netHeroesEnabled)
        {
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_uint_netHeroRuleUnlock", gf::utils::ToString((unsigned int)netHeroRuleUnlock));
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_int_netHeroRuleUnlockVal", gf::utils::ToString(netHeroRuleUnlockVal));
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_uint_netHeroRuleTeam", gf::utils::ToString((unsigned int)netHeroRuleTeam));
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_uint_netHeroRulePlayer", gf::utils::ToString((unsigned int)netHeroRulePlayer));
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_uint_netHeroRuleRespawn", gf::utils::ToString((unsigned int)netHeroRuleRespawn));
            matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
            matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "fgr_uint_netHeroRuleRespawnVal", gf::utils::ToString((unsigned int)netHeroRuleRespawnVal));
        }
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "galaxy_revision", gf::utils::ToString(1u));
        matchmaking = (galaxy::api::IMatchmaking*)GetGalaxyMatchmaking();
        matchmaking->SetLobbyData(
            galaxy::api::GalaxyID(netCreatedLobbyId), "galaxy_lobby_cancelled", gf::utils::ToString(false));

        void* pMatchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)pMatchmaking)->SetLobbyJoinable(galaxy::api::GalaxyID(netCreatedLobbyId), true);
    }
    netLobbyPublishPumps++;
}
