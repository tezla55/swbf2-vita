#include "SpawnManager.h"

#include <float.h>

#include "AIGoalManager.h"
#include "Character.h"
#include "CommandPost.h"
#include "CommandPostManager.h"
#include "Controllable.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "NetGame.h"
#include "PlayerProfile.h"
#include "Team.h"
#include "ToolTips.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

class EntitySoldier { public: static MemoryPool sMemoryPool; };

SpawnManager* SpawnManager::sInstance;

SpawnManager* SpawnManager::sHostInstance;

SpawnManager* SpawnManager::sClientInstance;

void SpawnManager::CreateClient()
{
    if (!NetGame::IsOneWorld())
    {
        sClientInstance = new SpawnManager;
    }
    else
    {
        sHostInstance->DeactivateThread();
        sHostInstance->ActivateThread(0, PER_LOCAL_TURN);
    }
}

void SpawnManager::DestroyClient()
{
    if (!NetGame::IsOneWorld())
    {
        Character::DestroyAll();
    }
}

void SpawnManager::EnterClient()
{
    if (!netIsOneWorld)
    {
        sInstance = sClientInstance;
    }
}

void SpawnManager::LeaveClient()
{
    if (!netIsOneWorld)
    {
        sInstance = sHostInstance;
    }
}

extern int netPlayerLimit;
extern int netNumBots;
extern bool gAttractMode;

namespace PlayerPrefs
{
int __fastcall FindByPlayerId(int iPlayer);
}

namespace FriendBuddyList
{
bool __fastcall IsFriendBuddy(int iLocalIndex, int iPlayerId);
}

namespace PblUnicode
{
unsigned int ustrncnv(unsigned short* pDest, const unsigned char* pSrc, unsigned int uiCount);
}

static inline int GetTeam(const GameObject* pObject)
{
    return pObject->GetTeam();
}

static inline int GetAllyCount(const CommandPost* pPost)
{
    return pPost->mAllyCount;
}

int __fastcall PlayerPrefs::FindByPlayerId(int iPlayer)
{
    for (unsigned int i = 0; i < 1; ++i)
    {
        if ((&PlayerPrefs::mAllUserPrefs[0].mPlayerId)[i * 11] == iPlayer)
        {
            return i;
        }
    }
    return -1;
}

void SpawnManager::Create()
{
    sHostInstance = new SpawnManager;
    sClientInstance = 0;
    sInstance = sHostInstance;
}

SpawnManager::SpawnManager()
{
    memset(mMaxUnitCount, 0, sizeof(mMaxUnitCount));
    memset(mCurrentUnitCount, 0, sizeof(mCurrentUnitCount));
    mAllyUnitCount = 0;
    for (int iTeam = 0; iTeam < 8; ++iTeam)
    {
        if (iTeam >= 1 && iTeam <= 2)
        {
            SetSpawnDelay(15.0f, 0.5f, iTeam);
        }
        else
        {
            SetSpawnDelay(0.0f, 0.0f, iTeam);
        }
    }
    mHistorical = false;
    ActivateThread(0, PER_LOCAL_TURN);
}

SpawnManager::~SpawnManager()
{
}

void SpawnManager::SetSpawnDelay(float fCycleDelay, float fSlotDelay, int iTeam)
{
    if (iTeam >= 0 && iTeam < 8)
    {
        mCycleDelay[iTeam] = fCycleDelay;
        mSlotDelay[iTeam] = fSlotDelay;
    }
}

void SpawnManager::AddPlayerCharacter(int iTeam, int iPlayer)
{
    unsigned short name[32];
    if (NetGame::IsEnabled())
    {
        PblUnicode::ustrncnv(name, (const unsigned char*)NetGame::GetPlayerName(iPlayer), 32);
    }
    else
    {
        PlayerProfile::tProfile* pProfile = 0;
        int iSlot = PlayerPrefs::FindByPlayerId(iPlayer);
        if (iSlot >= 0)
        {
            pProfile = PlayerProfile::GetProfile(PlayerPrefs::mAllUserPrefs[iSlot].mJoystick);
        }
        const unsigned short* pName = pProfile->GetName();
        if (pProfile && *pName)
        {
            PblUnicode::ustrlcpy(name, pName, 32);
        }
        else
        {
            PblUnicode::usnprintf(name, 32, "Player %d", iPlayer + 1);
        }
    }
    Team::sTeams[iTeam]->CreateCharacter(name, iPlayer);
    ++mCurrentUnitCount[iTeam];

    if (NetGame::IsEnabled() && ToolTipsDisplay::sInstance->ShouldTestForToolTipState(TTT_FriendsListColor))
    {
        Team* pTeam = Team::sTeams[iTeam];
        int iCount = pTeam->mMemberCount;
        for (int i = 0; i < iCount; ++i)
        {
            if (pTeam->GetMemberPtr(i)->GetControllable() &&
                pTeam->GetMemberPtr(i)->GetControllable()->GetGameObject())
            {
                int iPlayerId = pTeam->GetMemberPtr(i)->mPlayerId;
                if (FriendBuddyList::IsFriendBuddy(NetGame::GetLocalIndex(iPlayer), iPlayerId))
                {
                    ToolTipsDisplay::sInstance->ShowTip(TTT_FriendsListColor, 0);
                }
            }
        }
    }
}

int SpawnManager::GetTotalCharacterCount()
{
    int iCount = mMaxUnitCount[1] + mMaxUnitCount[2];
    if (NetGame::IsEnabled() && 2 * netNumBots + netPlayerLimit > iCount)
    {
        iCount = 2 * netNumBots + netPlayerLimit;
    }
    iCount += mMaxUnitCount[0] + mMaxUnitCount[3] + mMaxUnitCount[4] + mMaxUnitCount[5] +
              mMaxUnitCount[6] + mMaxUnitCount[7];
    if (iCount > 600)
    {
        iCount = 600;
    }
    return iCount;
}

void SpawnManager::SetupSoldierMemoryPool()
{
    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        EntitySoldier::sMemoryPool.Setup(GetTotalCharacterCount(), EntitySoldier::sMemoryPool.mSize,
                                         EntitySoldier::sMemoryPool.mGrow);
    }
}

int Team::FindSide(Side eSide)
{
    for (int i = 0; i < Team::kMaxTeams; i++)
    {
        if (sTeams[i]->GetSide() == eSide)
        {
            return i;
        }
    }
    return -1;
}

void SpawnManager::InitialUpdate()
{
    if (NetGame::IsEnabled() && NetGame::IsClient() && !NetGame::IsOneWorld())
    {
        SpawnManager* pHost = sHostInstance;
        for (unsigned int i = 0; i < Team::kMaxTeams; ++i)
        {
            mMaxUnitCount[i] = pHost->mMaxUnitCount[i];
            mCycleDelay[i] = pHost->mCycleDelay[i];
            mSlotDelay[i] = pHost->mSlotDelay[i];
        }
    }

    Character::CreateAll(GetTotalCharacterCount());

    for (unsigned int i = 0; i < Team::kMaxTeams; ++i)
    {
        mCycleTimer[i] = mCycleDelay[i];
        if (gAttractMode || !NetGame::IsEnabled())
        {
            mCycleTimer[i] = 0.1f;
        }
        mSlotTimer[i] = mSlotDelay[i];
        mCycleIndex[i] = 0;
    }

    if (NetGame::IsEnabled())
    {
        for (int i = 0; i < netPlayerLimit; ++i)
        {
            int iTeam = NetGame::GetStartTeam(i);
            if (mCurrentUnitCount[iTeam] >= mMaxUnitCount[iTeam])
            {
                iTeam = 3 - iTeam;
                NetGame::SetStartTeam(i, iTeam);
            }

            unsigned short name[64];
            unsigned short otherName[64];
            Team::sTeams[iTeam]->GenerateRandomName(name, iTeam);
            Team::sTeams[3 - iTeam]->GenerateRandomName(otherName, 3 - iTeam);

            if (NetGame::IsPlaying(i, false))
            {
                AddPlayerCharacter(iTeam, i);
            }
            else
            {
                int iBotTeam = mCurrentUnitCount[1] < mCurrentUnitCount[2] ? 1 : 2;
                if (mCurrentUnitCount[iBotTeam] >= mMaxUnitCount[iBotTeam])
                {
                    iBotTeam = 3 - iBotTeam;
                }
                unsigned short* pName = iBotTeam == NetGame::GetStartTeam(i) ? name : otherName;
                Team::sTeams[iBotTeam]->CreateCharacter(pName, -1);
                ++mCurrentUnitCount[iBotTeam];
            }
        }
    }
    else if (GameLoop::AreMetagameRulesOn())
    {
        for (unsigned int i = 0; i < GameLoop::mNumCameras; ++i)
        {
            int iTeam = 1;
            int iSlot = PlayerPrefs::FindByPlayerId(i);
            if (iSlot >= 0)
            {
                iTeam = Team::FindSide((Team::Side)GameLoop::GetMetagameSide(iSlot));
            }
            AddPlayerCharacter(iTeam, i);
        }
    }
    else if (!gAttractMode)
    {
        for (unsigned int i = 0; i < GameLoop::mNumCameras; ++i)
        {
            int iTeam = 1;
            int iSlot = PlayerPrefs::FindByPlayerId(i);
            if (iSlot >= 0)
            {
                iTeam = PlayerPrefs::mAllUserPrefs[iSlot].mTeamNum;
            }
            AddPlayerCharacter(iTeam, i);
        }
    }

    for (int iTeam = 1; iTeam < Team::kMaxTeams; ++iTeam)
    {
        for (int i = mCurrentUnitCount[iTeam]; i < mMaxUnitCount[iTeam]; ++i)
        {
            if (Character::sCharacterLimit < Character::sCharacterCount)
            {
                unsigned short name[64];
                Team::sTeams[iTeam]->GenerateRandomName(name, iTeam);
                Team::sTeams[iTeam]->CreateCharacter(name, -1);
            }
        }
    }
}

bool SpawnManager::Update(float fDeltaTime)
{
    mAllyUnitCount = 0;
    for (CommandPostItor itor = CommandPostManager::Instance()->GetItor(); itor; ++itor)
    {
        CommandPost* pPost = NetGame::ConvertCP(*itor);
        if (pPost && Team::sTeams[GetTeam(pPost->GetGameObject())]->mAffiliation[3] > 0)
        {
            mAllyUnitCount += pPost->mAllyCount;
        }
    }
    mAllyUnitCount = mAllyUnitCount < mMaxUnitCount[3] ? mAllyUnitCount : mMaxUnitCount[3];

    bool bPreGame = NetGame::IsPreGame();
    for (int i = 0; i < Team::kMaxTeams; ++i)
    {
        mCycleTimer[i] -= fDeltaTime;
        if (mCycleTimer[i] <= 0.0f)
        {
            if (!bPreGame)
            {
                mCycleTimer[i] += mCycleDelay[i];
                if (gAttractMode && mCycleIndex[i] < 3)
                {
                    mCycleTimer[i] = 1.0f;
                }
            }
            else
            {
                mCycleTimer[i] += 0.5f;
            }
            ++mCycleIndex[i];
            mSlotTimer[i] = mSlotDelay[i];
        }
        mSlotTimer[i] -= fDeltaTime;
    }

    for (int iTeam = 1; iTeam < 8; ++iTeam)
    {
        Team::sTeams[iTeam]->Update(fDeltaTime);
    }
    return true;
}

CommandPost* SpawnManager::RequestSpawnPoint(CommandPost* pPost, Character* pChr)
{
    if (pChr->GetPlayerId() >= 0)
    {
        return Request(pPost, pChr->mTeamNumber);
    }
    if (pPost && pPost->GetGameObject()->IsAlive() && pPost->CanTeamSpawnHere(pChr->mTeamNumber))
    {
        return pPost;
    }
    return AI::AIGoalManager::Instance()->GetSpawnLocation(pChr);
}

CommandPost* SpawnManager::Request(CommandPost* pPost, int iTeam)
{
    if (!pPost || !pPost->GetGameObject())
    {
        return NetGame::ConvertCP(CommandPostManager::Instance()->FindPostClosestToEnemy(iTeam));
    }

    if (pPost->GetGameObject()->IsAlive() && pPost->CanTeamSpawnHere(iTeam))
    {
        return pPost;
    }

    float fBestDistSq = FLT_MAX;
    const PblVector3& vPos = pPost->GetMatrix().GetTranslation();
    CommandPost* pBest = 0;
    for (CommandPostItor itor = CommandPostManager::Instance()->GetItor(); itor; ++itor)
    {
        CommandPost* pOther = NetGame::ConvertCP(*itor);
        if (pOther && pOther->CanTeamSpawnHere(iTeam))
        {
            float fDistSq = SquaredLength(pOther->GetMatrix().GetTranslation() - vPos);
            if (fDistSq < fBestDistSq)
            {
                fBestDistSq = fDistSq;
                pBest = pOther;
            }
        }
    }
    return pBest;
}

CommandPost* SpawnManager::GetRandomSpawnPoint(int iTeam)
{
    CommandPost* posts[64];
    int iCount = 0;
    for (CommandPostItor itor = CommandPostManager::Instance()->GetItor(); itor; ++itor)
    {
        CommandPost* pPost = NetGame::ConvertCP(*itor);
        if (pPost && pPost->CanTeamSpawnHere(iTeam))
        {
            posts[iCount++] = pPost;
        }
    }
    if (iCount <= 0)
    {
        return 0;
    }
    return posts[PblRandom::GetSim().GetInt() % iCount];
}

void Team::OverrideMaxReinforcements(int iTeam, int iMax)
{
    sTeamMaxReinforcementsOverride[iTeam] = iMax;
}

void SpawnManager::Destroy()
{
    sInstance = 0;
    sHostInstance = 0;
    sClientInstance = 0;
    for (int i = 0; i < 2; ++i)
    {
        Team::OverrideMaxReinforcements(i, -1);
    }
    Character::DestroyAll();
}

int SpawnManager::GetUnitCount(int iTeam) const { return mMaxUnitCount[iTeam]; }
