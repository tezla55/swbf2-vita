#include "NetGame.h"
#include "NetComm.h"

int state;

bool saveChanged;

bool isShell;

extern int netGameCount;

int netThrottle;

int gAutoNetPlayers;

void DoThrottle();

void NetQOS::Init()
{
    state = 0;
    saveChanged = false;
}

void NetQOS::Create(bool bMission)
{
    isShell = !bMission;
    if (isShell)
    {
        return;
    }

    if (NetGame::IsHost() && netGameCount == 1)
    {
        DoThrottle();
    }
}

void NetQOS::EndShell()
{
}

void NetQOS::BeginShell()
{
}

int netGameThrottle;

void NetQOS::Reset()
{
    if (isShell)
    {
        return;
    }

    state = 0;
    netGameThrottle = 0;
}

void DoThrottle()
{
    int iUp, iDown;
    if (netThrottle)
    {
        NetComm::GetBandwidth(64, iUp, iDown);
        NetComm::SetBandwidth(64, netThrottle * 1024, iDown);
    }
    else if (NetComm::IsLAN())
    {
        NetComm::SetBandwidth(64, 0x500000, 0x500000);
    }
    else if (gAutoNetPlayers)
    {
        NetComm::GetBandwidth(64, iUp, iDown);
        NetComm::SetBandwidth(64, gAutoNetPlayers * 0xa000, iDown);
    }
}

bool NetQOS::Update(bool)
{
    return false;
}

bool NetQOS::IsDone()
{
    return true;
}

void NetQOS::CancelGame() {}
