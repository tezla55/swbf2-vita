#include <winsock2.h>
#include "NetComm.h"
#include "NetGame.h"
#include "NetPacket.h"
#include "pcNetSocket.h"
#include "PebbleFL/Common/PblJournal.h"
#include "PebbleFL/Common/PblRandom.h"

extern int dragLatency;
extern int dragJitter;
extern int gDebugCount;
NetPacket* PopLocal();
void __fastcall QueueLossPacket(NetPacket* pPacket);

int gLatencyDebugPacketCount;

int gLatencyDebugPacketLimit;

void AddToLatency(NetPacket* pPkt, float fLate);
void AddToDuplication(NetPacket* pPkt);

extern bool dragEnabled;
extern bool dragEnabledHost;
extern int dragBandwidth;

int netSocketErrorCount;
extern float thisDrag;

unsigned int netDirectSocket;

unsigned int netBroadcastSendSocket;

unsigned int netBroadcastRecvSocket;
extern int netOutBytes;

void AddToBandwidth(NetPacket* pPacket, int iDest);
void Deliver(NetPacket* pPacket, int iDest);

class NetDrag
{
public:
    static void Create(bool bMission);
    static void Reset();
    static void BeginShell();
    static void Update();
    static void EndShell();
    static void Send(NetPacket* pPacket, int iDest);
    static void FreePackets();
    static NetPacket* ReceiveLocal();
};

void CreateAll();

NetPktGroup bandwidthQueue[3];

NetPktGroup lossQueue;

NetPktGroup latencyQueue;

NetPktGroup localQueue;

float lastDrag;

float bandwidthAvailTime[3];

void NetDrag::Create(bool  )
{
    CreateAll();
}

void NetDrag::EndShell()
{
}

void NetDrag::BeginShell()
{
}

void CreateAll()
{
    lastDrag = NetComm::GetTime();
    bandwidthAvailTime[2] = 0.0f;
    bandwidthAvailTime[0] = bandwidthAvailTime[1] = 0.0f;

    for (unsigned int i = 0; i < 3; i++)
    {
        bandwidthQueue[i].Reset();
    }

    latencyQueue.Reset();
    lossQueue.Reset();
    localQueue.Reset();
}

bool DoDrag(int iDest)
{
    if (!dragEnabled)
    {
        return false;
    }
    if (dragEnabledHost || !netIsHost)
    {
        return true;
    }
    if (iDest != 64 && iDest != NetComm::GetLocalIndex(0))
    {
        return true;
    }
    return false;
}

int GetPipe(int iDest)
{
    if (netIsHost)
    {
        if (iDest == 64)
        {
            return 1;
        }
        if (iDest == NetComm::GetLocalIndex(0))
        {
            return 0;
        }
    }
    return 2;
}

float __fastcall GetBandwidth(int iDest)
{
    if (netIsHost && (iDest == 64 || iDest == NetComm::GetLocalIndex(0)))
    {
        return 1572864.0f;
    }
    return (float)dragBandwidth * 1024.0f;
}

void NetDrag::Send(NetPacket* pPacket, int iDest)
{
    if (!DoDrag(iDest))
    {
        Deliver(pPacket, iDest);
    }
    else
    {
        AddToBandwidth(pPacket, iDest);
    }
}

void AddToBandwidth(NetPacket* pPacket, int iDest)
{
    int iQueue = GetPipe(iDest);
    float* pNextTime = &bandwidthAvailTime[iQueue];
    float fTime = *pNextTime;
    if (thisDrag > fTime)
    {
        fTime = thisDrag;
    }
    const int iBytes = (int)pPacket->mMaxIndex - (int)pPacket->mCommIndex;
    fTime += (float)(iBytes * 8) / GetBandwidth(iDest);
    NetComm::Header(pPacket).idx = (unsigned char)iDest;
    *(float*)pPacket->mData = fTime;
    bandwidthQueue[iQueue].PushBack(pPacket);
    *pNextTime = fTime;
}

void Deliver(NetPacket* pPacket, int iDest)
{
    if (iDest >= 64 && iDest - 64 == NetGameP::GetHostIndex())
    {
        localQueue.PushBack(pPacket);
        return;
    }
    for (int i = 0; i < 2; ++i)
    {
        if (iDest == NetComm::GetLocalIndex(i))
        {
            localQueue.PushBack(pPacket);
            return;
        }
    }

    const int iLen = pPacket->mMaxIndex - pPacket->mCommIndex;
    char* pData = pPacket->mData + pPacket->mCommIndex;
    if ((unsigned char)*pData == PKT_VOICE)
    {
        NetSocket::SendVoiceSocket(iDest, pData, iLen, 2);
    }
    else
    {
        NetGame::GetKey(iDest);
        pPacket = pPacket->Encrypt(iDest);
        pData = pPacket->mData + pPacket->mCommIndex;
        NetSocket::SendSocket(iDest, pData, iLen);
    }
    netOutBytes += iLen;
    pPacket->Free();
}

template void PblJournal::Record<bool>(bool& value, PblJournalType type);

template void PblJournal::Record<int>(int& value, PblJournalType type);

float thisDrag;

float dragDt;

int dragLoss;

static float GetTime(NetPacket* pPkt)
{
    return *(float*)pPkt->mData;
}

static int GetDst(NetPacket* pPkt)
{
    return (char)NetComm::Header(pPkt).idx;
}

static void UpdateTime();
static void UpdateBandwidth();
static void UpdateLatency();
static void UpdateLoss();

void NetDrag::Update()
{
    UpdateTime();
    UpdateBandwidth();
    UpdateLatency();
    UpdateLoss();
}

static void UpdateTime()
{
    thisDrag = NetComm::GetTime();
    dragDt = thisDrag - lastDrag;
    lastDrag = thisDrag;
    if (dragDt > 0.5f)
    {
        dragDt = 0.5f;
    }
}

static void UpdateBandwidth()
{
    for (unsigned int i = 0; i < 3; i++)
    {
        NetPacket* pPkt;
        while ((pPkt = bandwidthQueue[i].GetFront()) != 0)
        {
            if (GetTime(pPkt) > thisDrag)
            {
                break;
            }
            AddToLatency(bandwidthQueue[i].PopFront(), thisDrag - GetTime(pPkt));
        }
    }
}

static void UpdateLatency()
{
    NetPacket* pPkt;
    while ((pPkt = latencyQueue.GetFront()) != 0)
    {
        if (GetTime(pPkt) > thisDrag)
        {
            break;
        }
        AddToDuplication(latencyQueue.PopFront());
    }
}

static void UpdateLoss()
{
    NetPacket* pPkt;
    while ((pPkt = lossQueue.PopFront()) != 0)
    {
        if ((float)dragLoss > PblRandom::_Global.GetFloat() * 100.0f)
        {
            pPkt->Free();
        }
        else
        {
            Deliver(pPkt, GetDst(pPkt));
        }
    }
}

static void FreeAllPackets()
{
    for (unsigned int i = 0; i < 3; i++)
    {
        bandwidthQueue[i].Free();
    }
    latencyQueue.Free();
    lossQueue.Free();
    localQueue.Free();
}

void NetDrag::FreePackets()
{
    FreeAllPackets();
}

static void ResetTime()
{
    thisDrag = 0.0f;
    lastDrag = 0.0f;
    dragDt = 0.0f;
    for (unsigned int i = 0; i < 3; ++i)
    {
        bandwidthAvailTime[i] = 0.0f;
    }
}

void NetDrag::Reset()
{
    FreeAllPackets();
    ResetTime();
}

float GetLatency(int iDest)
{
    float latency;
    if (netIsHost && (iDest == 64 || iDest == NetComm::GetLocalIndex(0)))
    {
        latency = 2.5f;
    }
    else
    {
        latency = (float)dragLatency;
    }
    return latency * 0.001f;
}

static float GetJitter(int iDest)
{
    const float fWidth = (float)dragJitter * (float)dragLatency / 100.0f;
    return ((PblRandom::_Global.GetFloat() * fWidth * 2.0f) - fWidth) * 0.001f;
}

NetPacket* NetDrag::ReceiveLocal()
{
    return PopLocal();
}

static void AddWithPriority(NetPktGroup& queue, NetPacket* pPacket)
{
    NetPacket* pCurrent = queue.GetFront();
    if (pCurrent)
    {
        const float fTime = *(float*)pPacket->mData;
        do
        {
            if (*(float*)pCurrent->mData > fTime)
            {
                queue.InsertBefore(pCurrent, pPacket);
                return;
            }
            pCurrent = NetPacket::Get(pCurrent->mNextPkt);
        } while (pCurrent);
    }
    queue.PushBack(pPacket);
}

void AddToLatency(NetPacket* pPacket, float fElapsed)
{
    const int iDest = (signed char)NetComm::Header(pPacket).idx;
    const float fLatency = GetLatency(iDest);
    const float fJitter = GetJitter(iDest);
    *(float*)pPacket->mData = ((thisDrag - fElapsed) + fLatency) + fJitter;
    if (++gLatencyDebugPacketCount == gLatencyDebugPacketLimit)
    {
        ++gDebugCount;
    }

    AddWithPriority(latencyQueue, pPacket);
}

void AddToDuplication(NetPacket* pPacket)
{
    QueueLossPacket(pPacket);
}

NetPacket* PopLocal()
{
    return localQueue.PopFront();
}

void __fastcall QueueLossPacket(NetPacket* pPacket)
{
    lossQueue.PushBack(pPacket);
}

bool dragEnabled = false;

int dragLatency = 0;

int dragJitter = 0;

int dragBandwidth = 8000;
