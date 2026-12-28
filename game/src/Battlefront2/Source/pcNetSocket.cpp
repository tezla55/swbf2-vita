#include <winsock2.h>

#include "pcNetSocket.h"
#include <string.h>
#include "NetPacket.h"
#include "NetComm.h"
#include "PebbleFL/Common/PblJournal.h"
#include "Steam/galaxy_api.h"

extern unsigned int netDirectSocket;
extern unsigned int netBroadcastSendSocket;
extern unsigned int netBroadcastRecvSocket;
extern int hostshort;

extern int netSocketErrorCount;

void NetSocket::GetAddr(const void* pPeer, int& iIP, int& iPort)
{
    const NetSocketPeerRecord* pRecord = (const NetSocketPeerRecord*)pPeer;
    const sockaddr_in& addr = pRecord->mSocketAddress;
    iIP = (int)addr.sin_addr.s_addr;
    iPort = ntohs(addr.sin_port);
}

void DecodeError(int iError)
{
    switch (iError)
    {
    case 10022: case 10035: case 10038: case 10048:
    case 10057: case 10065: case 10093:
        ++netSocketErrorCount;
        break;
    }
}

void NetSocket::StartSockets()
{

    WSADATA wsaData;
    WSAStartup(0x0202, &wsaData);
}

void NetSocket::OpenBroadcastSockets()
{
    sockaddr_in addr;
    netBroadcastSendSocket = (unsigned int)socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    BOOL bBroadcast = TRUE;
    setsockopt((SOCKET)netBroadcastSendSocket, SOL_SOCKET, SO_BROADCAST, (const char*)&bBroadcast,
               sizeof(bBroadcast));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_BROADCAST;
    addr.sin_port = htons(3656);
    if (connect((SOCKET)netBroadcastSendSocket, (const sockaddr*)&addr, sizeof(addr)) < 0)
    {
        DecodeError(WSAGetLastError());
    }

    netBroadcastRecvSocket = (unsigned int)socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    BOOL bReuse = TRUE;
    setsockopt((SOCKET)netBroadcastRecvSocket, SOL_SOCKET, SO_REUSEADDR, (const char*)&bReuse,
               sizeof(bReuse));
    addr.sin_family = AF_INET;
    addr.sin_addr.s_addr = INADDR_ANY;
    addr.sin_port = htons(3656);
    bind((SOCKET)netBroadcastRecvSocket, (const sockaddr*)&addr, sizeof(addr));
    u_long ulNonBlocking = 1;
    ioctlsocket((SOCKET)netBroadcastRecvSocket, FIONBIO, &ulNonBlocking);
}

void NetSocket::CloseBroadcastSockets()
{
    closesocket((SOCKET)netBroadcastSendSocket);
    netBroadcastSendSocket = 0;
    closesocket((SOCKET)netBroadcastRecvSocket);
    netBroadcastRecvSocket = 0;
}

int NetSocket::OpenDirectSocket(bool bHost)
{
    netDirectSocket = (unsigned int)socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    int iPort = hostshort;
    if (!bHost)
    {
        ++iPort;
    }
    int iResult;
    do
    {
        sockaddr_in addr;
        addr.sin_addr.s_addr = INADDR_ANY;
        addr.sin_family = AF_INET;
        addr.sin_port = htons((u_short)iPort);
        iResult = bind((SOCKET)netDirectSocket, (const sockaddr*)&addr, sizeof(addr));
        if (iResult == SOCKET_ERROR)
        {
            DecodeError(WSAGetLastError());
            ++iPort;
        }
    } while (iResult == SOCKET_ERROR);
    int iSize = 0x8000;
    setsockopt((SOCKET)netDirectSocket, SOL_SOCKET, SO_RCVBUF, (const char*)&iSize, sizeof(iSize));
    iSize = 0x10000;
    setsockopt((SOCKET)netDirectSocket, SOL_SOCKET, SO_SNDBUF, (const char*)&iSize, sizeof(iSize));
    u_long ulNonBlocking = 1;
    ioctlsocket((SOCKET)netDirectSocket, FIONBIO, &ulNonBlocking);
    return iPort;
}

void NetSocket::CloseDirectSocket()
{
    closesocket((SOCKET)netDirectSocket);
    netDirectSocket = 0;
}

extern unsigned __int64* __fastcall CopyEnteredLobbyId(unsigned __int64* pID);
namespace gf
{
bool isInitialized();
}
extern void* GetGalaxyNetworking();

int NetSocket::SendSocket(int iDest, char* pData, int iLen)
{
    if (!NetComm::IsLAN())
    {
        const NetSocketPeerRecord* pPeer = (const NetSocketPeerRecord*)NetCommP::GetAddr(iDest);
        if (gf::isInitialized())
        {
            unsigned __int64 lobbyId;
            if (iDest <= 64 && *CopyEnteredLobbyId(&lobbyId))
            {
                void* pNetworking = GetGalaxyNetworking();
                return ((galaxy::api::INetworking*)pNetworking)->SendP2PPacket(
                           pPeer->mGalaxyId, pData, iLen, 2, 0)
                     ? iLen : -1;
            }
            return -1;
        }
        return 0;
    }
    else
    {
        const NetSocketPeerRecord* pPeer = (const NetSocketPeerRecord*)NetCommP::GetAddr(iDest);
        int n = iDest > 64 && iDest == 68
              ? send((SOCKET)netBroadcastSendSocket, pData, iLen, 0)
              : sendto((SOCKET)netDirectSocket, pData, iLen, 0,
                       (const sockaddr*)&pPeer->mSocketAddress, sizeof(sockaddr_in));
        if (n == SOCKET_ERROR)
        {
            DecodeError(WSAGetLastError());
        }
        return n;
    }
}

int NetSocket::SendVoiceSocket(int iDest, char* pData, int iLen, int iChannel)
{
    return SendSocket(iDest, pData, iLen);
}

extern bool netIsHost;
extern int netHostIndex;

unsigned char netGalaxyReceiveBuffer[2048];

unsigned char netLanReceiveBuffer[2048];

struct ReceivePacketPrefix
{
    int value;
    ReceivePacketPrefix() : value(3) {}
};

void NetSocket::RecvSockets()
{

    static ReceivePacketPrefix packetPrefix;

    sockaddr_in from;
    int fromLength;
    int remaining = 80;
    int received = SOCKET_ERROR;
    do
    {
        fromLength = sizeof(from);
        --remaining;
        received = recvfrom((SOCKET)netDirectSocket, (char*)netLanReceiveBuffer,
                            sizeof(netLanReceiveBuffer), 0, (sockaddr*)&from, &fromLength);
        if (received == SOCKET_ERROR)
        {
            int error = WSAGetLastError();
            if (error != WSAEWOULDBLOCK)
            {
                DecodeError(error);
            }
            break;
        }
        JournalBytes(reinterpret_cast<char*>(netLanReceiveBuffer), received);
        JournalBytes(reinterpret_cast<char*>(&from), sizeof(from));
        NetPacket* packet;
        if (netLanReceiveBuffer[0] < 0x1e)
        {
            if (received > 1012 - packetPrefix.value)
            {
                continue;
            }
            packet = NetPacket::Alloc(received <= 116 - packetPrefix.value);
            packet->BeginWrite();
            memcpy(packet->mData + packetPrefix.value, netLanReceiveBuffer, received);
            packet->mCommIndex = (char)packetPrefix.value;
            packet->mMaxIndex = (short)(received + packetPrefix.value);
        }
        else
        {
            if (received > 1012)
            {
                continue;
            }
            packet = NetPacket::Alloc(received <= 116);
            packet->BeginWrite();
            memcpy(packet->mData, netLanReceiveBuffer, received);
            packet->mMaxIndex = (short)received;
            packet->mCommIndex = 0;
        }
        NetSocketPeerRecord peer;
        peer.mSocketAddress = from;
        NetCommP::RecvPacket(packet, &peer);
    }
    while (remaining);
    if (!remaining)
    {
        do
        {
            fromLength = sizeof(from);
            received = recvfrom((SOCKET)netDirectSocket, (char*)netLanReceiveBuffer,
                                sizeof(netLanReceiveBuffer), 0, (sockaddr*)&from, &fromLength);
            if (received != SOCKET_ERROR)
            {
                JournalBytes(reinterpret_cast<char*>(netLanReceiveBuffer), 1);
                JournalBytes(reinterpret_cast<char*>(&from), sizeof(from));
            }
        }
        while (received != SOCKET_ERROR);
    }

    if (netBroadcastSendSocket)
    {
        remaining = 64;
        do
        {
            fromLength = sizeof(from);
            --remaining;
            received = recvfrom((SOCKET)netBroadcastRecvSocket, (char*)netLanReceiveBuffer,
                                1012 - packetPrefix.value, 0, (sockaddr*)&from, &fromLength);
            if (received == SOCKET_ERROR)
            {
                int error = WSAGetLastError();
                if (error != WSAEWOULDBLOCK)
                {
                    DecodeError(error);
                }
                break;
            }
            JournalBytes(reinterpret_cast<char*>(netLanReceiveBuffer), received);
            JournalBytes(reinterpret_cast<char*>(&from), sizeof(from));
            NetPacket* packet = NetPacket::Alloc(received <= 116 - packetPrefix.value);
            packet->BeginWrite();
            memcpy(packet->mData + packetPrefix.value, netLanReceiveBuffer, received);
            packet->mCommIndex = (char)packetPrefix.value;
            packet->mMaxIndex = (short)(received + packetPrefix.value);
            NetSocketPeerRecord peer;
            peer.mSocketAddress = from;
            NetCommP::RecvPacket(packet, &peer);
        }
        while (remaining);
        if (!remaining)
        {
            do
            {
                fromLength = sizeof(from);
                received = recvfrom((SOCKET)netBroadcastRecvSocket, (char*)netLanReceiveBuffer,
                                    sizeof(netLanReceiveBuffer), 0, (sockaddr*)&from, &fromLength);
            }
            while (received != SOCKET_ERROR);
        }
    }
}

extern void* GetGalaxyNetworking();
extern void* GetGalaxyHostNetworking();

void NetSocket::RecvGalaxySockets()
{

    static ReceivePacketPrefix packetPrefix;

    unsigned int size = 0;
    for (int count = 0; ; )
    {
        void* pNetworking = GetGalaxyNetworking();
        if (!((galaxy::api::INetworking*)pNetworking)->IsP2PPacketAvailable(&size, 0))
        {
            break;
        }
        if (++count >= 80 || size > 2048)
        {
            ((galaxy::api::INetworking*)GetGalaxyNetworking())->PopP2PPacket(0);
            continue;
        }
        NetSocketPeerRecord peer;
        if (((galaxy::api::INetworking*)GetGalaxyNetworking())->ReadP2PPacket(
                netGalaxyReceiveBuffer, 2048, &size, peer.mGalaxyId, 0))
        {
            JournalBytes(reinterpret_cast<char*>(netGalaxyReceiveBuffer), size);
            JournalBytes(reinterpret_cast<char*>(&peer), sizeof(peer));
            NetPacket* packet;
            if (netGalaxyReceiveBuffer[0] < 0x1e)
            {
                if (size > 1012 - packetPrefix.value)
                {
                    continue;
                }
                packet = NetPacket::Alloc(size <= 116 - packetPrefix.value);
                packet->BeginWrite();
                const int prefix = packetPrefix.value;
                memcpy(packet->mData + prefix, netGalaxyReceiveBuffer, size);
                packet->mCommIndex = (char)prefix;
                packet->mMaxIndex = (short)(size + prefix);
            }
            else
            {
                if (size > 1012)
                {
                    continue;
                }
                packet = NetPacket::Alloc(size <= 116);
                packet->BeginWrite();
                memcpy(packet->mData, netGalaxyReceiveBuffer, size);
                packet->mCommIndex = 0;
                packet->mMaxIndex = (short)size;
            }
            NetCommP::RecvPacket(packet, &peer);
        }
    }

    if (netIsHost || netHostIndex >= 0)
    {
        for (int count = 0; ; )
        {
            void* pNetworking = GetGalaxyHostNetworking();
            if (!((galaxy::api::INetworking*)pNetworking)->IsP2PPacketAvailable(&size, 0))
            {
                break;
            }
            if (++count >= 64 || size > 2048)
            {
                ((galaxy::api::INetworking*)GetGalaxyHostNetworking())->PopP2PPacket(0);
                continue;
            }
            NetSocketPeerRecord peer;
            if (((galaxy::api::INetworking*)GetGalaxyHostNetworking())->ReadP2PPacket(
                    netGalaxyReceiveBuffer, 1012 - packetPrefix.value, &size, peer.mGalaxyId, 0))
            {
                JournalBytes(reinterpret_cast<char*>(netGalaxyReceiveBuffer), size);
                JournalBytes(reinterpret_cast<char*>(&peer), sizeof(peer));
                NetPacket* packet = NetPacket::Alloc(size <= 116 - packetPrefix.value);
                packet->BeginWrite();
                const int prefix = packetPrefix.value;
                memcpy(packet->mData + prefix, netGalaxyReceiveBuffer, size);
                packet->mCommIndex = (char)prefix;
                packet->mMaxIndex = (short)(size + prefix);
                NetCommP::RecvPacket(packet, &peer);
            }
        }
    }
}
