#include "MissionTimer.h"
#include "HUDEvent.h"
#include "HUDGameEvents.h"
#include "NetGame.h"
#include "Team.h"

class Timer;

static Timer* mTimer;

static MissionTimer::Show mShow;

static int mTeam;

static Timer* mHostTimer;

static MissionTimer::Show mHostShow;

static int mHostTeam;

static Timer* mClientTimer;

static MissionTimer::Show mClientShow;

static int mClientTeam;

void MissionTimer::Init()
{
    mTimer = 0;
    mShow = SHOW_NEUTRAL;
    mTeam = 0;
}

void MissionTimer::Set(Timer* pTimer, Show eShow, int iTeam)
{
    mShow = eShow;
    mTeam = iTeam;
    mTimer = pTimer;
    if ((!NetGame::IsEnabled() || NetGame::OnClient() || (NetGame::IsHost() && NetGame::IsOneWorld())) &&
        !pTimer)
    {
        HUD::Event eventDefeatTimerDisable(HUD::GameEvents::gObjectiveEvents.defeatTimerDisable, true);
        eventDefeatTimerDisable.Send();
        HUD::Event eventVictoryTimerDisable(HUD::GameEvents::gObjectiveEvents.victoryTimerDisable, true);
        eventVictoryTimerDisable.Send();
    }
}

Timer* MissionTimer::GetTimer()
{
    return mTimer;
}

MissionTimer::Show MissionTimer::GetShow()
{
    return mShow;
}

int MissionTimer::GetTeam()
{
    return mTeam;
}

MissionTimer::Show MissionTimer::GetTeamShow(int iTeam)
{
    int show = mShow;
    if (mTeam > 0)
    {
        show *= Team::sTeams[iTeam]->GetAffiliation(mTeam);
    }
    return (Show)show;
}

void MissionTimer::EnterClient()
{
    mHostTimer = mTimer;
    mHostShow = mShow;
    mHostTeam = mTeam;
    mTimer = mClientTimer;
    mShow = mClientShow;
    mTeam = mClientTeam;
}

void MissionTimer::LeaveClient()
{
    mClientTimer = mTimer;
    mClientShow = mShow;
    mClientTeam = mTeam;
    mTimer = mHostTimer;
    mShow = mHostShow;
    mTeam = mHostTeam;
}
