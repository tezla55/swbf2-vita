#include "Tracker.h"
#include "GameLoop.h"
#include "NetGame.h"
#include "Trackable.h"
#include "CameraManager.h"
#include "Controllable.h"

extern int netCurMaxPlayers;

Tracker::Tracker()
{
    mTrackable = 0;
    mIsFirstPersonView = false;
    mIsSpectating = false;
    sAllInstances.AddLast(&m_AllListNode, this);
}

Tracker::~Tracker()
{
    sAllInstances.Remove(&m_AllListNode);
}

extern Tracker sHostInstances[64];
extern Tracker sClientInstances[64];
static Tracker (*sInstances)[64] = &sHostInstances;

Tracker* Tracker::GetTracker(int iIndex)
{
    return &(*sInstances)[iIndex];
}

void Tracker::RemoveTrackable(Trackable* pTrackable)
{
    int iCount = NetGame::IsEnabled() ? netCurMaxPlayers : (int)NetGame::GetNumLocalPlayers();
    for (int i = 0; i < iCount; ++i)
    {
        if ((*sInstances)[i].mTrackable == pTrackable)
        {
            (*sInstances)[i].mTrackable = 0;
        }
    }
    pTrackable->SetTracker(0);
}

PblList<Tracker> Tracker::sAllInstances;

Tracker sHostInstances[64];

Tracker sClientInstances[64];

extern bool netIsOneWorld;

void Tracker::EnterClient()
{
    if (!netIsOneWorld)
    {
        sInstances = &sClientInstances;
    }
}

void Tracker::LeaveClient()
{
    if (!netIsOneWorld)
    {
        sInstances = &sHostInstances;
    }
}

void Tracker::CreateClient()
{
}

void Tracker::SetDeathTrackable(Trackable* pTrackable, int iPlayer, Character* pKiller)
{
    if (iPlayer < 0)
    {
        return;
    }
    Tracker& rTracker = (*sInstances)[iPlayer];
    if (rTracker.mTrackable && rTracker.mTrackable->mTracker == &rTracker)
    {
        rTracker.mTrackable->SetTracker(0);
    }
    rTracker.mTrackable = pTrackable;
    if (pTrackable)
    {
        pTrackable->SetTracker(&rTracker);
    }
    int iJoystick = NetGame::GetJoystickIndex(iPlayer);
    if (iJoystick >= 0 &&
        (!NetGame::IsEnabled() || NetGame::IsClient() ||
         (NetGame::IsOneWorld() && NetGame::IsHost())))
    {
        CameraManager::sInstance->TrackDeath(pTrackable, iJoystick, pKiller);
    }
}

void Tracker::SetTrackable(Trackable* pTrackable, int iPlayer)
{
    if (iPlayer < 0)
    {
        return;
    }
    if ((*sInstances)[iPlayer].mTrackable)
    {
        Tracker* pOld = (*sInstances)[iPlayer].mTrackable->mTracker;
        if ((unsigned int)pOld != 0xDDDDDDDDu && pOld && (*sInstances)[iPlayer].IsFirstPersonView())
        {
            (*sInstances)[iPlayer].mTrackable->SetFirstPersonView(iPlayer, false);
        }
        if (pOld == &(*sInstances)[iPlayer])
        {
            (*sInstances)[iPlayer].mTrackable->SetTracker(0);
        }
    }
    (*sInstances)[iPlayer].mTrackable = pTrackable;
    if (pTrackable)
    {
        pTrackable->SetTracker(&(*sInstances)[iPlayer]);
    }
    int iJoystick = NetGame::GetJoystickIndex(iPlayer);
    if (iJoystick >= 0 &&
        (!NetGame::IsEnabled() || NetGame::IsClient() || (NetGame::IsOneWorld() && NetGame::IsHost())))
    {
        CameraManager::sInstance->Chase(pTrackable, iJoystick);
    }
    if (!pTrackable)
    {
        (*sInstances)[iPlayer].SetFirstPersonView(iPlayer, false);
    }
    if ((*sInstances)[iPlayer].IsFirstPersonView())
    {
        (*sInstances)[iPlayer].mTrackable->SetFirstPersonView(iPlayer, true);
    }
}

void Tracker::SetFirstPersonView(int iPlayer, bool bFirstPerson)
{
    if (mTrackable)
    {
        Controllable* pCtrl = mTrackable->GetControllable();
        unsigned int uForce = pCtrl->GetControllableClass()->mForceMode;
        if (uForce != 0 && uForce <= 2)
        {
            return;
        }
    }
    mIsFirstPersonView = bFirstPerson;
    if (mTrackable)
    {
        mTrackable->SetFirstPersonView(iPlayer, bFirstPerson);
    }
}

void Tracker::Cleanup()
{
    for (PblList<Tracker>::Itor it(sAllInstances); it != sAllInstances.End(); ++it)
    {
        it->mTrackable = 0;
    }
}
