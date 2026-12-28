#include "VoiceOverManager.h"
#include "GameLoop.h"
#include "Team.h"
#include "NetGame.h"
#include "Character.h"

extern bool gAttractMode;

VoiceOverManager* VoiceOverManager::sInstance;

void VoiceOverManager::Create()
{
    sInstance = new VoiceOverManager;
}

VoiceOverManager::VoiceOverManager()
{
    mPlay = false;
    mTeamBleeding[0] = false;
    mTeamBleeding[1] = false;
    mLowReinforcements[0] = 20;
    mBleedingTime[0] = 0.0f;
    mLowReinforcements[1] = 20;
    mLowReinforcementsTriggered = false;
    mMusicTeamIndexPrev = 0;
    mBleedingTime[1] = 0.0f;
    mBleedingRepeatTime = 30.0f;
    if (NetGame::IsEnabled())
    {
        Enable(true);
    }
    ActivateThread(0, PER_LOCAL_TURN);
    mAttackingTeam = 0;
}

VoiceOverManager::~VoiceOverManager()
{
    DeactivateThread();
}

VoiceOverManager::GameStage VoiceOverManager::DetermineGameStage() const
{
    int stage = gameStage_max;
    for (int team = 0; team < 2; ++team)
    {
        int reinforcements = Team::sTeams[team + 1]->mCurReinforcements;
        for (int i = gameStage_max; i > 0; --i)
        {
            if (reinforcements <= mAmbientMusic[team][i - 1].mReinforcementCount)
            {
                if (i - 1 < stage)
                {
                    stage = i - 1;
                }
                break;
            }
        }
    }
    if (stage == gameStage_max)
    {
        stage = gameStage_beginning;
    }
    return (GameStage)stage;
}

bool VoiceOverManager::Update(float fDeltaTime)
{
    unsigned int startBleeding = 0;
    unsigned int stopBleeding = 0;
    unsigned int repeatBleeding = 0;

    if (GameLoop::IsGameOver() || !mPlay)
    {
        return true;
    }

    unsigned int mask = 1;
    for (int team = 0; team < 2; ++team, mask = (mask << 1) | (mask >> 31))
    {
        if (Team::sTeams[team + 1]->IsBleeding())
        {
            mBleedingTime[team] += fDeltaTime;
            if (mTeamBleeding[team])
            {
                if (mBleedingTime[team] > mBleedingRepeatTime)
                {
                    repeatBleeding |= mask;
                }
                else
                {
                    continue;
                }
            }
            else
            {
                startBleeding |= mask;
                mTeamBleeding[team] = true;
            }
        }
        else
        {
            if (!mTeamBleeding[team])
            {
                continue;
            }
            stopBleeding |= mask;
            mTeamBleeding[team] = false;
        }
        mBleedingTime[team] = 0.0f;
    }

    mask = 1;
    for (int team = 0; team < 2; ++team, mask = (mask << 1) | (mask >> 31))
    {
        Team* pTeam = Team::sTeams[team + 1];
        if ((startBleeding & mask) || ((repeatBleeding & mask) && team == GetPlayerTeamNumber()))
        {
            PlayVoiceOverBleeding(team, true);
        }
        else if (stopBleeding & mask)
        {
            PlayVoiceOverBleeding(team, false);
        }

        if (!mLowReinforcementsTriggered && pTeam->mCurReinforcements <= mLowReinforcements[team])
        {
            PlayVoiceOverLowReinforcements(team);
            mLowReinforcementsTriggered = true;
        }
    }

    if (!GameLoop::IsGameOver())
    {
        GameStage stage = DetermineGameStage();
        int musicTeam = GetPlayerTeamNumber();
        mAmbientMusic[musicTeam][stage].mMusic.Play();
        if (mMusicTeamIndexPrev != musicTeam)
        {
            mAmbientMusic[mMusicTeamIndexPrev][stage].mMusic.Stop();
        }
        if (stage > gameStage_beginning)
        {
            mAmbientMusic[0][stage - 1].mMusic.Stop();
            mAmbientMusic[1][stage - 1].mMusic.Stop();
        }
        mMusicTeamIndexPrev = musicTeam;
    }
    return true;
}

int VoiceOverManager::GetPlayerTeamNumber() const
{
    if (gAttractMode)
    {
        return 0;
    }
    int iTeam = 1;
    if (NetGame::GetLocalPlayer(0))
    {
        iTeam = NetGame::GetLocalPlayer(0)->mTeamNumber - 1;
    }
    if (NetGame::GetLocalPlayer(1) && iTeam != NetGame::GetLocalPlayer(1)->mTeamNumber - 1)
    {
        iTeam = mAttackingTeam;
    }
    return iTeam;
}

void VoiceOverManager::PlayVoiceOverBleeding(int iTeam, bool bStart)
{
    if (gAttractMode || GameLoop::IsGameOver())
    {
        return;
    }
    const int iPlayerTeam = GetPlayerTeamNumber();
    if (!bStart)
    {
        return;
    }
    if (iPlayerTeam == iTeam || !mTeamBleeding[iPlayerTeam])
    {
        mVoiceOverStartBleed[iPlayerTeam][iTeam].Play(0, 0, iTeam != 0, true);
    }
    else
    {
        mVoiceOverStopBleed[iPlayerTeam][iTeam].Play(0, 0, iTeam != 0, true);
    }
}

void VoiceOverManager::PlayVoiceOverLowReinforcements(int iTeam)
{
    if (GameLoop::IsGameOver())
    {
        return;
    }
    mVoiceOverLowReinforcements[GetPlayerTeamNumber()][iTeam].Play(0, 0, iTeam != 0, true);
}

void VoiceOverManager::Enable(bool bEnable)
{
    mPlay = bEnable;
}

GameMusic& VoiceOverManager::GetAmbientMusic()
{
    return mAmbientMusic[mMusicTeamIndexPrev][DetermineGameStage()].mMusic;
}

void VoiceOverManager::PlayVoiceOver(unsigned int uSoundID, int iTeamMask)
{
    GameSoundStream sound;
    sound.SetID(uSoundID, false, false);
    const int iLocalIndex = NetGame::GetLocalIndex(0);
    Character* pPlayer = Character::GetPtr(iLocalIndex);
    if (pPlayer && pPlayer->GetPlayerId() == iLocalIndex && (iTeamMask & (1 << pPlayer->mTeamNumber)))
    {
        sound.Play(0, 0, pPlayer->mTeamNumber, true);
    }
}

VoiceOverManager::AmbientMusic::AmbientMusic()
    : mReinforcementCount(0), mTriggered(false)
{
}

void VoiceOverManager::SetBleedingVoiceOver(int iTeam, int iIndex, const char* pName, bool bStart)
{
    if (bStart)
    {
        mVoiceOverStartBleed[iTeam][iIndex].SetID(pName, false, false);
    }
    else
    {
        mVoiceOverStopBleed[iTeam][iIndex].SetID(pName, false, false);
    }
}

void VoiceOverManager::SetLowReinforcementsVoiceOver(int iTeam, int iIndex, const char* pName,
                                                     int iCount)
{
    mVoiceOverLowReinforcements[iTeam][iIndex].SetID(pName, false, false);
    mLowReinforcements[iTeam] = iCount;
}

void VoiceOverManager::SetAmbientMusic(int iTeam, int iCount, const char* pName, GameStage eStage)
{
    mAmbientMusic[iTeam][eStage].mReinforcementCount = iCount;
    mAmbientMusic[iTeam][eStage].mMusic.SetID(pName);
}

void VoiceOverManager::SetAttackingTeam(int iTeam)
{
    mAttackingTeam = iTeam;
}
