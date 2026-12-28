#include "PlayerStats.h"
#include "PlayerProfile.h"
#include "Character.h"
#include "Controllable.h"
#include "FlagItem.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "MedalsMgr.h"
#include "NetComm.h"
#include "NetGame.h"
#include "NetPacket.h"
#include "Factory.h"
#include "CommandPost.h"
#include "PowerupUtility.h"
#include "SpaceAssault.h"
#include "Team.h"
#include "EntityDroideka.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include "PebbleFL/Common/PblList.h"
#include "PebbleFL/Common/PblMath.h"
#include <float.h>

const EntityClass* PlayerStats::GetFavoriteSoldierClass(int) const
{
    float bestTime = 0.0f;
    int bestClass = 0, bestTeam = 0;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int slot = 0; slot < MAX_STAT_CLASSES; ++slot)
        {
            if (mTimePlayedPerClassList[team][slot] && mTimePlayedPerClass[team][slot]._val > bestTime)
            {
                bestTime = mTimePlayedPerClass[team][slot]._val;
                bestClass = slot;
                bestTeam = team;
            }
        }
    }
    return mTimePlayedPerClassList[bestTeam][bestClass];
}

float PlayerStats::GetFavoriteSoldierTime(int) const
{
    float bestTime = 0.0f;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int slot = 0; slot < MAX_STAT_CLASSES; ++slot)
        {
            if (mTimePlayedPerClassList[team][slot] && mTimePlayedPerClass[team][slot]._val > bestTime)
            {
                bestTime = mTimePlayedPerClass[team][slot]._val;
            }
        }
    }
    return bestTime;
}

const WeaponClass* PlayerStats::GetFavoriteWeaponClass(int) const
{
    float bestTime = 0.0f;
    int bestWeapon = 0, bestTeam = 0;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int slot = 0; slot < MAX_STAT_WEAPONS; ++slot)
        {
            if (mTimePlayedPerWeaponList[team][slot] && mTimePlayedPerWeapon[team][slot]._val > bestTime)
            {
                bestTime = mTimePlayedPerWeapon[team][slot]._val;
                bestWeapon = slot;
                bestTeam = team;
            }
        }
    }
    return mTimePlayedPerWeaponList[bestTeam][bestWeapon];
}

float PlayerStats::GetFavoriteWeaponTime(int) const
{
    float bestTime = 0.0f;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int slot = 0; slot < MAX_STAT_WEAPONS; ++slot)
        {
            if (mTimePlayedPerWeaponList[team][slot] && mTimePlayedPerWeapon[team][slot]._val > bestTime)
            {
                bestTime = mTimePlayedPerWeapon[team][slot]._val;
            }
        }
    }
    return bestTime;
}

const EntityClass* PlayerStats::GetFavoriteVehicleClass(int) const
{
    float bestTime = 0.0f;
    int bestVehicle = 0, bestTeam = 0;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int slot = 0; slot < MAX_STAT_VEHICLES; ++slot)
        {
            if (mTimeInsideVehicleList[team][slot] && mTimeInsideVehicle[team][slot]._val > bestTime)
            {
                bestTime = mTimeInsideVehicle[team][slot]._val;
                bestVehicle = slot;
                bestTeam = team;
            }
        }
    }
    return mTimeInsideVehicleList[bestTeam][bestVehicle];
}

float PlayerStats::GetFavoriteVehicleTime(int) const
{
    float bestTime = 0.0f;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int slot = 0; slot < MAX_STAT_VEHICLES; ++slot)
        {
            if (mTimeInsideVehicleList[team][slot] && mTimeInsideVehicle[team][slot]._val > bestTime)
            {
                bestTime = mTimeInsideVehicle[team][slot]._val;
            }
        }
    }
    return bestTime;
}

int PlayerStats::GetExperiencePoints(int, int) const
{
    return 0;
}

Character* PlayerStats::GetBait(int, int iTeamStat) const
{
    int iBest = 0, iBestIndex = 0;
    const int iOwnTeam = Character::GetPtr(mStatId)->mTeamNumber;
    for (int iTeam = 0; iTeam < MAX_STAT_TEAMS; ++iTeam)
    {
        for (int i = 0; i < Character::sCharacterLimit; ++i)
        {
            int iValue = mKillsByPlayer[iTeam][iTeamStat][i]._val;
            if (iValue > iBest || (iValue == iBest && iTeam != iOwnTeam))
            {
                iBest = iValue;
                iBestIndex = i;
            }
        }
    }
    return Character::GetPtr(iBestIndex);
}

int PlayerStats::GetBaitVal(int, int iTeamStat) const
{
    const int iOwnTeam = Character::GetPtr(mStatId)->mTeamNumber;
    int iBest = 0;
    for (int iTeam = 0; iTeam < MAX_STAT_TEAMS; ++iTeam)
    {
        for (int i = 0; i < Character::sCharacterLimit; ++i)
        {
            int iValue = mKillsByPlayer[iTeam][iTeamStat][i]._val;
            if (iValue > iBest || (iValue == iBest && iTeam != iOwnTeam))
            {
                iBest = iValue;
            }
        }
    }
    return iBest;
}

Character* PlayerStats::GetNemesis(int, int iTeamStat) const
{
    int iBest = 0, iBestIndex = 0;
    const int iStatId = mStatId;
    const int iCharacterLimit = Character::sCharacterLimit;
    const int iOwnTeam = Character::GetPtr(iStatId)->mTeamNumber;
    for (int iTeam = 0; iTeam < MAX_STAT_TEAMS; ++iTeam)
    {
        for (int i = 0; i < iCharacterLimit; ++i)
        {
            PlayerStats& candidate = Character::GetPlayerStats(Character::GetPtr(i));
            int iValue = candidate.mKillsByPlayer[iTeam][iTeamStat][iStatId]._val;
            if (iValue > iBest || (iValue == iBest && iTeam != iOwnTeam))
            {
                iBest = iValue;
                iBestIndex = i;
            }
        }
    }
    return Character::GetPtr(iBestIndex);
}

int PlayerStats::GetNemesisVal(int, int iTeamStat) const
{
    int iBest = 0;
    const int iStatId = mStatId;
    const int iOwnTeam = Character::GetPtr(iStatId)->mTeamNumber;
    for (int iTeam = 0; iTeam < MAX_STAT_TEAMS; ++iTeam)
    {
        for (int i = 0; i < Character::sCharacterLimit; ++i)
        {
            PlayerStats& candidate = Character::GetPlayerStats(Character::GetPtr(i));
            int iValue = candidate.mKillsByPlayer[iTeam][iTeamStat][iStatId]._val;
            if (iValue > iBest || (iValue == iBest && iTeam != iOwnTeam))
            {
                iBest = iValue;
            }
        }
    }
    return iBest;
}

class MountedTurret { public: static PblHash rttiHashMountedTurret; };

bool PlayerStats::mStatsActive = true;

bool PlayerStats::mGotMPStats;

char PlayerStatsPoints[35];

void PlayerStats::PointsProcessTeam(int iTeam, unsigned char ucType)
{
    SpaceAssault* pSpaceAssault = SpaceAssault::Instance();
    if (pSpaceAssault && pSpaceAssault->IsEnabled())
    {
        short pointVal = PlayerStatsPoints[ucType];
        if (pointVal > 0)
        {
            Team::GetPtr(iTeam)->AddPoints(pointVal);
        }
    }
}

int PlayerStats::PointsProcess(unsigned char ucType, unsigned int uParam)
{
    if (NetGame::IsPreGame())
    {
        return 0;
    }

    Character* pCharacter = Character::GetPtr(mStatId);
    mPointsDelta = PlayerStatsPoints[ucType];

    SpaceAssault* pSpaceAssault = SpaceAssault::Instance();
    if (pSpaceAssault && pSpaceAssault->IsEnabled())
    {
        if (ucType == 32)
        {
            short sPoints = pSpaceAssault->GetPointValue(uParam, pCharacter);
            if (sPoints)
            {
                mPointsDelta = sPoints;
            }
        }
        if (pCharacter->mPlayerId >= 0 || mPointsDelta > 0)
        {
            pCharacter->mTeamPtr->AddPoints(mPointsDelta);
        }
    }

    if (pCharacter->IsHero())
    {
        mHeroPoints += mPointsDelta;
        return mHeroPoints;
    }

    mPlayerPoints += mPointsDelta;
    if (MedalsMgr* pMedals = pCharacter->mMedalsMgr)
    {
        for (int i = 0; i < MedalsMgr::MEDAL_TYPES_COUNT; ++i)
        {
            pMedals->AddMedalPoints(i, false, false, NUM_HEALTH_TYPES, false, true, mPointsDelta);
        }
    }
    return mPlayerPoints;
}

int PlayerStats::GetPoints() const
{
    Character* pChar = Character::GetPtr(mStatId);
    bool is_player = !pChar->IsHero() || !pChar->mUnit;
    return GetPoints(is_player);
}

int PlayerStats::GetPoints(bool bPlayer) const
{
    if (bPlayer)
    {
        return mPlayerPoints;
    }
    return mHeroPoints;
}

void PlayerStats::SetPoints(short sPoints)
{
    Character* pChar = Character::GetPtr(mStatId);
    bool is_player = !pChar->IsHero() || !pChar->mUnit;
    SetPoints(is_player, sPoints);
}

void PlayerStats::SetPoints(bool bPlayer, short sPoints)
{
    if (bPlayer)
    {
        mPointsDelta = sPoints - mPlayerPoints;
        mPlayerPoints = sPoints;
    }
    else
    {
        mPointsDelta = sPoints - mHeroPoints;
        mHeroPoints = sPoints;
    }
}

PlayerStats::PlayerStats()
{
    mCampingPos = PblVector3(0.0f, 0.0f, 0.0f);
    mNarrowEscapeFlag = false;
    mLastKillTime = 0.0f;
    mConsecutiveKillCnt = 0;
    for (int i = 0; i < MAX_STAT_TEAMS; ++i)
    {
        for (int j = 0; j < MAX_STAT_HERO_STATES; ++j)
        {
            mKillsByPlayer[i][j] = 0;
        }
    }
    mPlayerPoints = 0;
    mHeroPoints = 0;
    mPointsDelta = 0;
}

PlayerStats::~PlayerStats()
{
    for (int i = 0; i < MAX_STAT_TEAMS; ++i)
    {
        for (int j = 0; j < MAX_STAT_HERO_STATES; ++j)
        {
            delete[] mKillsByPlayer[i][j];
        }
    }
    mPlayerPoints = 0;
    mHeroPoints = 0;
    mPointsDelta = 0;
}

void PlayerStats::Init(int iStatId, int iNumPlayers)
{
    mStatId = (unsigned char)iStatId;
    mKillsByPlayerSize = iNumPlayers;
    for (int i = 0; i < MAX_STAT_TEAMS; ++i)
    {
        for (int j = 0; j < MAX_STAT_HERO_STATES; ++j)
        {
            mKillsByPlayer[i][j] = new CntStat<unsigned char>[iNumPlayers];
            for (int k = 0; k < MAX_STAT_CLASSES; ++k)
            {
                mTimePlayedPerClassList[i][k] = 0;
            }
            for (int k = 0; k < MAX_STAT_VEHICLES; ++k)
            {
                mTimeInsideVehicleList[i][k] = 0;
            }
            for (int k = 0; k < MAX_STAT_WEAPONS; ++k)
            {
                mTimePlayedPerWeaponList[i][k] = 0;
            }
        }
    }
    mGotMPStats = false;
    mPauseCount = 0;
    mStatsActive = true;
    mNextNetAuthTime = 0.0f;
}

void PlayerStats::Reset()
{
    for (int i = 0; i < MAX_STAT_TEAMS; ++i)
    {
        for (int j = 0; j < MAX_STAT_HERO_STATES; ++j)
        {
            mKills[i][j].Set(0);
            mSameTeamKills[i][j].Set(0);
            mVehicleKills[i][j].Set(0);
            mFlagCaps[i][j].Set(0);
            mKillingSpree[i][j].SetMax(0);
            mKillsUnder25Health[i][j].Set(0);
            mKillsPerSpawn[i][j].ResetCurrent();
            mKillsPerSpawn[i][j].SetMax(0);
            mShotsFired[i][j].Set(0);
            mShotsHit[i][j].Set(0);
            mCriticalShots[i][j].Set(0);
            mDeaths[i][j].Set(0);
            for (int k = 0; k < Character::sCharacterLimit; ++k)
            {
                mKillsByPlayer[i][j][k].Set(0);
            }

            for (int k = 0; k < MAX_STAT_CLASSES; ++k)
            {
                mTimePlayedPerClassList[i][k] = 0;
                mTimePlayedPerClass[i][k].Set(0.0f);
            }
            for (int k = 0; k < MAX_STAT_VEHICLES; ++k)
            {
                mTimeInsideVehicleList[i][k] = 0;
                mTimeInsideVehicle[i][k].Set(0.0f);
            }
            for (int k = 0; k < MAX_STAT_WEAPONS; ++k)
            {
                mTimePlayedPerWeaponList[i][k] = 0;
                mTimePlayedPerWeapon[i][k].Set(0.0f);
            }
            mMaxAliveTime[i].SetMax(0.0f);
            mMaxAliveTime[i].ResetCurrent();
            mCampingTime[i].SetMax(0.0f);
            mCampingTime[i].ResetCurrent();
            mCommandPostPoints[i].Set(0);
            mNarrowEscapes[i].Set(0);
            mBattlePoints[i].Set(0);
        }
    }
    mNextNetAuthTime = 0.0f;
    ResetStats();
}

namespace AI
{
enum VOType
{
    VOT_KillingSpree4 = 12,
    VOT_KillingSpree8 = 13,
    VOT_KillingSpree12 = 14,
    VOT_KillingSpree16 = 15
};
namespace VOHelper
{
int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget,
         const GameObject* pOther, float fDelay);
}
}

void PlayerStats::AddKill(Character* pVictim, GameObject* pObject)
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    bool bHero = Character::GetPtr(mStatId)->IsHero();
    if (bHero)
    {
        Character* pCharacter = Character::GetPtr(mStatId);
        if (pCharacter && pCharacter->mUnit &&
            (!pCharacter->GetControllable() || !pCharacter->GetControllable()->GetPilot()))
        {
            GameObject* pUnitObject = pCharacter->mUnit->GetGameObject();
            float fHealth;
            if (mKillsPerSpawn[iTeam][bHero].GetCurrent() >= 30)
            {
                fHealth = 50.0f;
            }
            else if (mKillsPerSpawn[iTeam][bHero].GetCurrent() >= 15)
            {
                fHealth = 100.0f;
            }
            else
            {
                fHealth = 150.0f;
            }
            PowerupUtility::ApplyHealth(pUnitObject, fHealth, 0, true);
        }
    }

    bool bBonus = false;
    for (int i = 0; i < 16; ++i)
    {
        CommandPost* pPost = CommandPost::sPostArray[i];
        if (!pPost || !pPost->GetGameObject() || !pObject)
        {
            continue;
        }

        int iAffiliation = pVictim->GetTeamPtr()->GetAffiliation(pPost->mBiasTeam);
        float fDistSq = SquaredLength(pObject->GetMatrix().GetTranslation() - pPost->GetMatrix().GetTranslation());
        if (iAffiliation < 0 && pPost->mBiasTeam == iTeam + 1 && pPost->IsInsideCaptureRegion(pObject))
        {
            PointsProcess(23, 0);
            bBonus = true;
            break;
        }
        if (iAffiliation <= 0 && fDistSq < 400.0f)
        {
            PointsProcess(24, 0);
            bBonus = true;
            break;
        }
    }

    for (PblList<FlagItem>::Itor it(*FlagItem::sList); (FlagItem*)it; ++it)
    {
        if (((FlagItem*)it)->GetLastCarrierCharacter() == pVictim)
        {
            PointsProcess(30, 0);
            bBonus = true;
        }

        if (reinterpret_cast<GameObject*>((FlagItem*)it)->GetTeam() == pVictim->GetTeamNumber() || !pObject)
        {
            continue;
        }

        if (SquaredLength(reinterpret_cast<GameObject*>((FlagItem*)it)->GetPosition() -
                          pObject->GetMatrix().GetTranslation()) <= 100.0f)
        {
            Controllable* pMine = Character::GetPtr(mStatId)->GetControllable();
            if (((FlagItem*)it)->GetCarrier())
            {
                if (pMine && ((FlagItem*)it)->GetCarrier() != pMine->GetGameObject())
                {
                    PointsProcess(29, 0);
                    bBonus = true;
                }
            }
            else
            {
                PointsProcess(27, 0);
                bBonus = true;
            }
        }
    }

    mKills[iTeam][bHero].Inc(1);
    mKillsByPlayer[iTeam][bHero][Character::GetPlayerStats(pVictim).mStatId].Inc(1);
    if (mLastHealth < 64)
    {
        mKillsUnder25Health[iTeam][bHero].Inc(1);
    }
    mKillsPerSpawn[iTeam][bHero].Inc(1);

    if (!bBonus)
    {
        if (pVictim->IsHero())
        {
            PointsProcess(20, 0);
        }
        else if (pVictim->IsPlayer())
        {
            PointsProcess(1, 0);
        }
        else
        {
            PointsProcess(0, 0);
        }
    }

    float fTime = GameLoop::GetMissionTime();
    if (fTime > mLastKillTime + 4.0f)
    {
        mConsecutiveKillCnt = 0;
    }
    ++mConsecutiveKillCnt;
    mLastKillTime = fTime;
    mKillingSpree[iTeam][bHero].Add(mConsecutiveKillCnt);

    Character* pCharacter = Character::GetPtr(mStatId);
    if (pCharacter && pCharacter->IsPlayer() && pCharacter->GetControllable() &&
        pCharacter->GetControllable()->GetGameObject())
    {
        switch (mConsecutiveKillCnt)
        {
        case 4:
            AI::VOHelper::Play(AI::VOT_KillingSpree4, pCharacter->GetControllable()->GetGameObject(), 0, 0, 0.0f);
            break;
        case 8:
            AI::VOHelper::Play(AI::VOT_KillingSpree8, pCharacter->GetControllable()->GetGameObject(), 0, 0, 0.0f);
            break;
        case 12:
            AI::VOHelper::Play(AI::VOT_KillingSpree12, pCharacter->GetControllable()->GetGameObject(), 0, 0, 0.0f);
            break;
        case 16:
            AI::VOHelper::Play(AI::VOT_KillingSpree16, pCharacter->GetControllable()->GetGameObject(), 0, 0, 0.0f);
            break;
        }
    }

    if (NetGame::IsEnabled() && !NetGame::IsClient())
    {
        Character* pPlayer = Character::GetPtr(mStatId);
        if (pPlayer)
        {
            int iPlayerId = pPlayer->mPlayerId;
            if (iPlayerId >= 0)
            {
                NetComm::SetPLKills(iPlayerId, GetKills(-1, -1));
            }
        }
    }
}

void PlayerStats::AddAllyKill(Character* pVictim, GameObject*)
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    int iHero = Character::GetPtr(mStatId)->IsHero();
    mKills[iTeam][iHero].Inc(1);
    mSameTeamKills[iTeam][iHero].Inc(1);
    mKillsByPlayer[iTeam][iHero][Character::GetPlayerStats(pVictim).mStatId].Inc(1);

    if (Character::GetPtr(mStatId) == pVictim)
    {
        PointsProcess(3, 0);
    }
    else
    {
        bool bCarried = false;
        for (PblList<FlagItem>::Itor it(*FlagItem::sList); (FlagItem*)it; ++it)
        {
            if (it->GetLastCarrierCharacter() == pVictim)
            {
                PointsProcess(31, 0);
                bCarried = true;
                break;
            }
        }
        if (!bCarried)
        {
            PointsProcess(4, 0);
        }
    }

    if (NetGame::IsEnabled() && !NetGame::IsClient())
    {
        Character* pCharacter = Character::GetPtr(mStatId);
        if (pCharacter)
        {
            int iPlayerId = pCharacter->mPlayerId;
            if (iPlayerId >= 0)
            {
                NetComm::SetPLKills(iPlayerId, GetKills(-1, -1));
            }
        }
    }
}

void PlayerStats::AddVehicleKill(int iVehicleType)
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    int iHero = Character::GetPtr(mStatId)->IsHero();
    int iMyVehicleType = 0;
    if (Controllable* pVehicle = Character::GetPtr(mStatId)->mVehicle)
    {
        GameObject* pObject = pVehicle->GetGameObject();
        iMyVehicleType = ((GameObjectClass*)pObject->mEntityClass)->GetVehicleType();
    }

    if (iVehicleType == 8)
    {
        PointsProcess(12, 0);
    }
    else if (iMyVehicleType < 1 || iMyVehicleType > 3)
    {
        PointsProcess(5, 0);
    }
    else if (iMyVehicleType > iVehicleType)
    {
        PointsProcess(9, 0);
    }
    else
    {
        PointsProcess(6, 0);
    }
    mVehicleKills[iTeam][iHero].Inc(1);
}

void PlayerStats::AddFlagCapture()
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    int iHero = Character::GetPtr(mStatId)->IsHero();
    mFlagCaps[iTeam][iHero].Inc(1);
    PointsProcess(28, 0);
}

void PlayerStats::AddShot()
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iHero = Character::GetPtr(mStatId)->IsHero();
    mShotsFired[_GetTeamNumber()][iHero].Inc(1);
}

void PlayerStats::AddHit()
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iHero = Character::GetPtr(mStatId)->IsHero();
    mShotsHit[_GetTeamNumber()][iHero].Inc(1);
}

void PlayerStats::AddCriticalShot()
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iHero = Character::GetPtr(mStatId)->IsHero();
    mCriticalShots[_GetTeamNumber()][iHero].Inc(1);
}

void PlayerStats::AddDeath(Character*)
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iHero = Character::GetPtr(mStatId)->IsHero();
    int iTeam = _GetTeamNumber();
    mDeaths[iTeam][iHero].Inc(1);
    mNarrowEscapeFlag = false;
    mKillsPerSpawn[iTeam][iHero].ResetCurrent();
    mMaxAliveTime[iTeam].ResetCurrent();

    if (NetGame::IsEnabled() && !NetGame::IsClient())
    {
        Character* pCharacter = Character::GetPtr(mStatId);
        if (pCharacter)
        {
            int iPlayerId = pCharacter->mPlayerId;
            if (iPlayerId >= 0)
            {
                NetComm::SetPLDeaths(iPlayerId, GetDeaths(-1, -1));
            }
        }
    }
}

void PlayerStats::AddTimePlayedWithWeapon(const WeaponClass* pWeaponClass, float fTime)
{
    if (!mStatsActive || GameLoop::IsGameOver() || mPauseCount > 0)
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    float fMinTime = FLT_MAX;
    int iMin = 0;
    int iEmpty = -1;
    for (int i = 0; i < MAX_STAT_WEAPONS; ++i)
    {
        if (mTimePlayedPerWeaponList[iTeam][i])
        {
            if (mTimePlayedPerWeaponList[iTeam][i] == pWeaponClass)
            {
                mTimePlayedPerWeapon[iTeam][i].Inc(fTime);
                return;
            }
            if (mTimePlayedPerWeapon[iTeam][i]._val < fMinTime)
            {
                fMinTime = mTimePlayedPerWeapon[iTeam][i]._val;
                iMin = i;
            }
        }
        else if (iEmpty == -1)
        {
            iEmpty = i;
        }
    }
    if (iEmpty != -1)
    {
        iMin = iEmpty;
    }
    mTimePlayedPerWeaponList[iTeam][iMin] = pWeaponClass;
    mTimePlayedPerWeapon[iTeam][iMin].Set(fTime);
}

void PlayerStats::AddTimePlayedInsideVehicle(const Entity* pVehicle, float fTime)
{
    if (!mStatsActive || GameLoop::IsGameOver() || mPauseCount > 0)
    {
        return;
    }

    const EntityClass* pClass = pVehicle->GetEntityClass();
    if (pVehicle->IsRtti(MountedTurret::rttiHashMountedTurret))
    {
        pClass = pVehicle->GetGameObject()->GetEntityClass();
    }

    int iTeam = _GetTeamNumber();
    float fMinTime = FLT_MAX;
    int iMin = 0;
    int iEmpty = -1;
    for (int i = 0; i < MAX_STAT_VEHICLES; ++i)
    {
        if (mTimeInsideVehicleList[iTeam][i])
        {
            if (mTimeInsideVehicleList[iTeam][i] == pClass)
            {
                mTimeInsideVehicle[iTeam][i].Inc(fTime);
                return;
            }
            if (mTimeInsideVehicle[iTeam][i]._val < fMinTime)
            {
                fMinTime = mTimeInsideVehicle[iTeam][i]._val;
                iMin = i;
            }
        }
        else if (iEmpty == -1)
        {
            iEmpty = i;
        }
    }
    if (iEmpty != -1)
    {
        iMin = iEmpty;
    }
    mTimeInsideVehicleList[iTeam][iMin] = pClass;
    mTimeInsideVehicle[iTeam][iMin].Set(fTime);
}

void PlayerStats::AddTimePlayedAsClass(const EntityClass* pClass, float fTime)
{
    if (!mStatsActive || GameLoop::IsGameOver() || mPauseCount > 0)
    {
        return;
    }

    int iEmpty = -1;
    int iTeam = _GetTeamNumber();
    mTimePlayedPerTeam[iTeam].Inc(fTime);
    mMaxAliveTime[iTeam].Inc(fTime);
    int iMin = 0;
    float fMinTime = FLT_MAX;

    for (int i = 0; i < MAX_STAT_CLASSES; ++i)
    {
        if (mTimePlayedPerClassList[iTeam][i])
        {
            if (mTimePlayedPerClassList[iTeam][i] == pClass)
            {
                mTimePlayedPerClass[iTeam][i].Inc(fTime);
                return;
            }
            if (mTimePlayedPerClass[iTeam][i]._val < fMinTime)
            {
                fMinTime = mTimePlayedPerClass[iTeam][i]._val;
                iMin = i;
            }
        }
        else if (iEmpty == -1)
        {
            iEmpty = i;
        }
    }
    if (iEmpty != -1)
    {
        iMin = iEmpty;
    }
    mTimePlayedPerClassList[iTeam][iMin] = pClass;
    mTimePlayedPerClass[iTeam][iMin].Set(fTime);
}

void PlayerStats::AddCampingTime(PblVector3 vPos, float fTime)
{
    if (!mStatsActive || GameLoop::IsGameOver() || mPauseCount > 0)
    {
        return;
    }

    const int iTeam = _GetTeamNumber();
    if (SquaredLength(vPos - mCampingPos) > CAMPING_DIST_SQ)
    {
        mCampingPos = vPos;
        mCampingTime[iTeam].ResetCurrent();
    }
    else
    {
        mCampingTime[iTeam].Inc(fTime);
    }
}

void PlayerStats::AddCommandPostPoints(unsigned short, bool bCapture)
{
    if (!mStatsActive || GameLoop::IsGameOver() || NetGame::IsPreGame())
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    if (bCapture)
    {
        PointsProcess(21, 0);
    }
    else
    {
        PointsProcess(22, 0);
    }
    mCommandPostPoints[iTeam].Inc(1);

    if (NetGame::IsEnabled() && !NetGame::IsClient())
    {
        Character* pCharacter = Character::GetPtr(mStatId);
        if (pCharacter && pCharacter->mPlayerId >= 0)
        {
            NetComm::SetPLCommandPostPoints(pCharacter->mPlayerId, GetCommandPostPoints(iTeam, -1));
        }
    }
}

void PlayerStats::UpdateStatHealth(float fHealth)
{
    if (!mStatsActive || GameLoop::IsGameOver())
    {
        return;
    }

    int iTeam = _GetTeamNumber();
    const float fClamped = Clamp(fHealth, 0.0f, 1.0f);
    mLastHealth = (unsigned char)(int)(fClamped * 255.0f);

    if (mNarrowEscapeFlag)
    {
        if (fHealth >= 1.0f)
        {
            mNarrowEscapeFlag = false;
            mNarrowEscapes[iTeam].Inc(1);
        }
    }
    else if (fHealth < 0.1f)
    {
        mNarrowEscapeFlag = true;
    }
}

void PlayerStats::SetClientMiniStats(unsigned short usKills, unsigned char ucTeamKills,
                                     unsigned char ucDeaths, unsigned short usCommandPostPoints)
{
    int iHero = Character::GetPtr(mStatId)->IsHero();
    mKills[0][iHero].Set(usKills);
    mSameTeamKills[0][iHero].Set(ucTeamKills);
    mDeaths[0][iHero].Set(ucDeaths);
    mCommandPostPoints[0].Set(usCommandPostPoints);
}

int PlayerStats::GetKills(int iTeam, int iHero) const
{
    const int type = iHero == -1 ? Character::GetPtr(mStatId)->IsHero() : iHero;
    int kills;
    if (iTeam >= 0)
    {
        kills = mKills[iTeam][type].Get(iTeam) - 2 * mSameTeamKills[iTeam][type].Get(iTeam);
    }
    else
    {
        kills = mKills[0][type].Get(0) + mKills[1][type].Get(1) -
                2 * (mSameTeamKills[0][type].Get(0) + mSameTeamKills[1][type].Get(1));
    }
    return kills;
}

int PlayerStats::GetTeamKills(int iTeam, int iHero) const
{
    const int type = iHero == -1 ? Character::GetPtr(mStatId)->IsHero() : iHero;
    int kills;
    if (iTeam >= 0)
    {
        kills = mSameTeamKills[iTeam][type].Get(iTeam);
    }
    else
    {
        kills = mSameTeamKills[0][type].Get(0) + mSameTeamKills[1][type].Get(1);
    }
    return kills;
}

int PlayerStats::GetEnemyKills(int iTeam, int iHero) const
{
    const int type = iHero == -1 ? Character::GetPtr(mStatId)->IsHero() : iHero;
    int kills;
    if (iTeam >= 0)
    {
        kills = mKills[iTeam][type].Get(iTeam);
    }
    else
    {
        kills = mKills[0][type].Get(0) + mKills[1][type].Get(1);
    }
    return kills;
}

int PlayerStats::GetFlagCaptures(int iTeam, int iHero) const
{
    int caps;
    if (iTeam >= 0)
    {
        caps = mFlagCaps[iTeam][iHero].Get(iTeam);
    }
    else
    {
        caps = mFlagCaps[0][iHero].Get(0) + mFlagCaps[1][iHero].Get(1);
    }
    return caps;
}

int PlayerStats::GetDeaths(int iTeam, int iHero) const
{
    const int type = iHero == -1 ? Character::GetPtr(mStatId)->IsHero() : iHero;
    int deaths;
    if (iTeam >= 0)
    {
        deaths = mDeaths[iTeam][type].Get(iTeam);
    }
    else
    {
        deaths = mDeaths[0][type].Get(0) + mDeaths[1][type].Get(1);
    }
    return deaths;
}

int PlayerStats::GetCommandPostPoints(int iTeam, int) const
{
    int points;
    if (iTeam >= 0)
    {
        points = mCommandPostPoints[iTeam].Get(iTeam);
    }
    else
    {
        points = mCommandPostPoints[0].Get(0) + mCommandPostPoints[1].Get(1);
    }
    return points;
}

int PlayerStats::GetCriticalShots(int iTeam, int iHero) const
{
    if (iTeam < 0)
    {
        return mCriticalShots[0][iHero]._val + mCriticalShots[1][iHero]._val;
    }
    return mCriticalShots[iTeam][iHero]._val;
}

int PlayerStats::_GetPlayerAwardVal(AwardStatT eAward, int iTeam, int) const
{
    const int iHero = Character::GetPtr(mStatId)->IsHero();
    switch (eAward)
    {
    case AWARDSTAT_TANK_BUSTER:    return mVehicleKills[iTeam][iHero]._val;
    case AWARDSTAT_KILLING_SPREE:  return mKillingSpree[iTeam][iHero].GetMax();
    case AWARDSTAT_CAMPER:         return (int)mCampingTime[iTeam].GetMax();
    case AWARDSTAT_SURVIVALIST:    return mKillsUnder25Health[iTeam][iHero]._val;
    case AWARDSTAT_TRAITOR:        return mSameTeamKills[iTeam][iHero]._val;
    case AWARDSTAT_PUBLIC_ENEMY:   return mKillsPerSpawn[iTeam][iHero].GetMax();
    case AWARDSTAT_MEAT:           return mDeaths[iTeam][iHero]._val;
    case AWARDSTAT_DEADEYE:        return mCriticalShots[iTeam][iHero]._val;
    case AWARDSTAT_POINTMAN:       return mCommandPostPoints[iTeam]._val;
    default:                       return 0;
    }
}

void PlayerStats::_GetPlayerAwardMax(AwardStatT eAward, int& iValue,
                                     int& iCharacter, int& iTeam)
{
    const int iCharacterLimit = Character::sCharacterLimit;
    iValue = 0;
    iCharacter = 0;
    iTeam = 0;
    for (int team = 0; team < MAX_STAT_TEAMS; ++team)
    {
        for (int character = 0; character < iCharacterLimit; ++character)
        {
            int value = Character::GetPlayerStats(Character::GetPtr(character))
                            ._GetPlayerAwardVal(eAward, team, character);
            if (value > iValue)
            {
                iValue = value;
                iCharacter = character;
                iTeam = team;
            }
        }
    }
}

int PlayerStats::GetAwardVal(AwardStatT eAward)
{
    int value, character, team;
    _GetPlayerAwardMax(eAward, value, character, team);
    return value;
}

Character* PlayerStats::GetAwardChr(AwardStatT eAward)
{
    int value, character, team;
    _GetPlayerAwardMax(eAward, value, character, team);
    return Character::GetPtr(character);
}

int PlayerStats::_GetTeamNumber() const
{
    int team = Character::GetPtr(mStatId)->GetTeamNumber();
    if (team >= 1 && team <= 2)
    {
        return team - 1;
    }
    return 0;
}

void PlayerStats::ResetStats()
{
    for (int i = 0; i < MAX_STAT_TEAMS; ++i)
    {
        mClientExperiencePoints[i] = 0;
        mTimePlayedPerTeam[i].Set(0.0f);
    }
    mCampingPos = PblVector3(0.0f, 0.0f, 0.0f);
    mLastHealth = 0;
    mNarrowEscapeFlag = false;
    mLastKillTime = 0.0f;
    mConsecutiveKillCnt = 0;
    mRankOrder = 0;
    mPauseCount = 0;
    mPlayerPoints = 0;
    mHeroPoints = 0;
    mPointsDelta = 0;
}

bool PlayerStats::IsClassSelectable(int iClassIndex, UnselectableReason* pReason)
{
    Team* pTeam = Team::sTeams[Character::GetPtr(mStatId)->mTeamNumber];
    GameObjectClass* pClass;
    if (!pTeam || !(pClass = pTeam->GetClassPtr(iClassIndex)) ||
        (GetPoints(true) < pClass->mPointsToUnlock && pClass->mPointsToUnlock))
    {
        if (pReason)
        {
            *pReason = NOT_ENOUGH_POINTS;
        }
        return false;
    }

    if (pClass->mPointsToUnlock > 0 &&
        pTeam->GetClassCurrentUnits(iClassIndex) >= pTeam->GetClassMaxUnits(iClassIndex))
    {
        if (pReason)
        {
            *pReason = TOO_MANY_UNITS;
        }
        return false;
    }

    if (pClass->IsRtti(EntityDroidekaClass::rttiHashEntityDroidekaClass))
    {
        MemoryPool* pPool = MemoryPool::Find("EntityDroideka");
        if (!pPool || pPool->mCount - pPool->mUsed == 0)
        {
            if (pReason)
            {
                *pReason = TOO_MANY_UNITS;
            }
            return false;
        }
    }
    return true;
}

namespace PopupText
{
extern bool gPopupShownLatch;
}

void ClearFireTriggerBlock()
{
    PopupText::gPopupShownLatch = false;
}

bool IsFireTriggerBlocked()
{
    return PopupText::gPopupShownLatch;
}

void PlayerStats::AddGameStatsToProfile()
{
    for (int side = 0; side < MAX_STAT_TEAMS; ++side)
    {
        Team* team = Team::sTeams[side + 1];
        const int count = team->mMemberCount;
        for (int i = 0; i < count; ++i)
        {
            Character* character = team->GetMemberPtr(i);
            if (!character || !character->GetProfile())
            {
                continue;
            }
            PlayerStats& stats = Character::GetPlayerStats(character);
            PlayerProfile::tProfile* profile = character->GetProfile();
            profile->mAccumPoints.mTotalDeaths += stats.GetDeaths(side, 1) + stats.GetDeaths(side, 0);
            profile->mAccumPoints.mTotalKills += stats.GetKills(side, 1) + stats.GetKills(side, 0);
            profile->mAccumPoints.mTotalPoints += stats.GetPoints(true) + stats.GetPoints(false);
            profile->UpdateProfCRC();
        }
    }
}

namespace
{
inline unsigned int ReadStatBits(NetPktGroup& group, int iBits)
{
    unsigned int uValue = 0;
    group.ReadBits(uValue, iBits);
    return uValue;
}
}

void PlayerStats::Read(NetPktGroup& group)
{
    unsigned int uId;
    unsigned int uValue;

    group.ReadBits(uId, 8);
    group.ReadBits(uValue, 8);
    mKillsByPlayer[0][0][uId].Set((unsigned char)uValue);
    mKillsByPlayer[0][1][uId].Set((unsigned char)uValue);

    group.ReadBits(uId, 8);
    group.ReadBits(uValue, 8);
    Character* pOther = Character::GetPtr(uId);
    if (!pOther)
    {
        return;
    }
    PlayerStats& other = pOther->GetPlayerStats();
    other.mKillsByPlayer[0][0][mStatId].Set((unsigned char)uValue);
    other.mKillsByPlayer[0][1][mStatId].Set((unsigned char)uValue);

    for (int iSide = 0; iSide < MAX_STAT_TEAMS; ++iSide)
    {
        for (int iHero = 0; iHero < MAX_STAT_HERO_STATES; ++iHero)
        {
            MaxCntStat<unsigned char>& killsPerSpawn = mKillsPerSpawn[iSide][iHero];
            group.ReadBits(uValue, 16);
            mKills[iSide][iHero].Set((unsigned short)uValue);
            group.ReadBits(uValue, 8);
            mSameTeamKills[iSide][iHero].Set((unsigned char)uValue);
            group.ReadBits(uValue, 8);
            mVehicleKills[iSide][iHero].Set((unsigned char)uValue);
            group.ReadBits(uValue, 8);
            mKillingSpree[iSide][iHero].SetMax((unsigned char)uValue);
            group.ReadBits(uValue, 8);
            mKillsUnder25Health[iSide][iHero].Set((unsigned char)uValue);
            group.ReadBits(uValue, 8);
            killsPerSpawn.SetMax((unsigned char)uValue);
            killsPerSpawn.ResetCurrent();
            group.ReadBits(uValue, 8);
            mFlagCaps[iSide][iHero].Set((unsigned char)uValue);
            group.ReadBits(uValue, 16);
            mShotsFired[iSide][iHero].Set((unsigned short)uValue);
            group.ReadBits(uValue, 16);
            mShotsHit[iSide][iHero].Set((unsigned short)uValue);
            group.ReadBits(uValue, 16);
            mCriticalShots[iSide][iHero].Set((unsigned short)uValue);
            group.ReadBits(uValue, 8);
            mDeaths[iSide][iHero].Set((unsigned char)uValue);
        }
        group.ReadBits(uValue, 32);
        mMaxAliveTime[iSide].ResetCurrent();
        mMaxAliveTime[iSide].SetMax((float)uValue);
        group.ReadBits(uValue, 32);
        mCampingTime[iSide].ResetCurrent();
        mCampingTime[iSide].SetMax((float)uValue);
        group.ReadBits(uValue, 32);
        mTimePlayedPerTeam[iSide].Set((float)uValue);
        group.ReadBits(uValue, 16);
        mCommandPostPoints[iSide].Set((unsigned short)uValue);
        group.ReadBits(uValue, 8);
        mNarrowEscapes[iSide].Set((unsigned char)uValue);
        group.ReadBits(uValue, 16);
        mBattlePoints[iSide].Set((unsigned short)uValue);
        group.ReadBits(uValue, 32);
        mClientExperiencePoints[iSide] = (int)uValue;
    }

    group.ReadBits(uValue, 32);
    auto pWeaponClass = Factory<Weapon, WeaponClass, WeaponDesc>::Find(uValue);
    group.ReadBits(uValue, 16);
    mTimePlayedPerWeaponList[0][0] = pWeaponClass;
    mTimePlayedPerWeapon[0][0].Set((float)uValue);
    group.ReadBits(uValue, 32);
    auto pVehicleClass = Factory<Entity, EntityClass, EntityDesc>::Find(uValue);
    group.ReadBits(uValue, 16);
    mTimeInsideVehicleList[0][0] = pVehicleClass;
    mTimeInsideVehicle[0][0].Set((float)uValue);
    group.ReadBits(uValue, 32);
    auto pSoldierClass = Factory<Entity, EntityClass, EntityDesc>::Find(uValue);
    group.ReadBits(uValue, 16);
    mTimePlayedPerClassList[0][0] = pSoldierClass;
    mTimePlayedPerClass[0][0].Set((float)uValue);
    group.ReadBits(uValue, 16);
    mPlayerPoints = (short)uValue;
    group.ReadBits(uValue, 16);
    mHeroPoints = (short)uValue;
}

void PlayerStats::ReadAll(NetPktGroup& group)
{
    mGotMPStats = true;
    mStatsActive = false;
    if (NetGame::IsHost())
    {
        PlayerStats temporary;
        temporary.Init(0, Character::sCharacterLimit);
        mGotMPStats = true;
        mStatsActive = false;
        const int iCount = Character::sCharacterLimit;
        for (int i = 0; i < iCount; ++i)
        {
            unsigned int uHasStats = 0;
            group.ReadBits(uHasStats, 1);
            if (uHasStats != 0)
            {
                temporary.Reset();
                temporary.Read(group);
            }
        }
    }
    else
    {
        const int iCount = Character::sCharacterLimit;
        for (int i = 0; i < iCount; ++i)
        {
            Character* pCharacter = Character::GetPtr(i);
            if (pCharacter)
            {
                if (PlayerStats* pStats = &pCharacter->GetPlayerStats())
                {
                    pStats->Reset();
                }
            }
        }
        for (int i = 0; i < iCount; ++i)
        {
            unsigned int uHasStats = 0;
            group.ReadBits(uHasStats, 1);
            if (uHasStats)
            {
                Character* pCharacter = Character::GetPtr(i);
                pCharacter->GetPlayerStats().Read(group);
            }
        }
    }
}

void PlayerStats::WriteAll(NetPktGroup& group)
{
    for (int i = 0; i < Character::sCharacterLimit; ++i)
    {
        Character* pCharacter = Character::GetPtr(i);
        PlayerStats* pStats = pCharacter ? &pCharacter->GetPlayerStats() : 0;
        if (pStats)
        {
            group.WriteBits(1, 1);
            pStats->Write(group);
        }
        else
        {
            group.WriteBits(0, 1);
        }
    }
    mStatsActive = false;
}

void PlayerStats::Write(NetPktGroup& group)
{
    if (GetBaitVal(0, 0) > GetBaitVal(0, 1))
    {
        Character* pBait = GetBait(0, 0);
        group.WriteBits((reinterpret_cast<int>(pBait) - reinterpret_cast<int>(Character::sCharacters)) / (int)sizeof(Character), 8);
        group.WriteBits(GetBaitVal(0, 0), 8);
    }
    else
    {
        Character* pBait = GetBait(0, 1);
        group.WriteBits((reinterpret_cast<int>(pBait) - reinterpret_cast<int>(Character::sCharacters)) / (int)sizeof(Character), 8);
        group.WriteBits(GetBaitVal(0, 1), 8);
    }

    if (GetNemesisVal(0, 0) > GetNemesisVal(0, 1))
    {
        Character* pNemesis = GetNemesis(0, 0);
        group.WriteBits((reinterpret_cast<int>(pNemesis) - reinterpret_cast<int>(Character::sCharacters)) / (int)sizeof(Character), 8);
        group.WriteBits(GetNemesisVal(0, 0), 8);
    }
    else
    {
        Character* pNemesis = GetNemesis(0, 1);
        group.WriteBits((reinterpret_cast<int>(pNemesis) - reinterpret_cast<int>(Character::sCharacters)) / (int)sizeof(Character), 8);
        group.WriteBits(GetNemesisVal(0, 1), 8);
    }

    const int iExperience = GetExperiencePoints(0, 0);
    for (int iSide = 0; iSide < MAX_STAT_TEAMS; ++iSide)
    {
        for (int iHero = 0; iHero < MAX_STAT_HERO_STATES; ++iHero)
        {
            group.WriteBits(mKills[iSide][iHero]._val, 16);
            group.WriteBits(mSameTeamKills[iSide][iHero]._val, 8);
            group.WriteBits(mVehicleKills[iSide][iHero]._val, 8);
            group.WriteBits(mKillingSpree[iSide][iHero]._max, 8);
            group.WriteBits(mKillsUnder25Health[iSide][iHero]._val, 8);
            group.WriteBits(mKillsPerSpawn[iSide][iHero]._max, 8);
            group.WriteBits(mFlagCaps[iSide][iHero]._val, 8);
            group.WriteBits(mShotsFired[iSide][iHero]._val, 16);
            group.WriteBits(mShotsHit[iSide][iHero]._val, 16);
            group.WriteBits(mCriticalShots[iSide][iHero]._val, 16);
            group.WriteBits(mDeaths[iSide][iHero]._val, 8);
        }
        group.WriteBits((unsigned int)mMaxAliveTime[iSide]._max, 32);
        group.WriteBits((unsigned int)mCampingTime[iSide]._max, 32);
        group.WriteBits((unsigned int)mTimePlayedPerTeam[iSide]._val, 32);
        group.WriteBits(mCommandPostPoints[iSide]._val, 16);
        group.WriteBits(mNarrowEscapes[iSide]._val, 8);
        group.WriteBits(mBattlePoints[iSide]._val, 16);
        group.WriteBits(iExperience, 32);
    }

    const WeaponClass* pWeapon = GetFavoriteWeaponClass(0);
    group.WriteBits(pWeapon ? pWeapon->mId : 0, 32);
    group.WriteBits((unsigned int)GetFavoriteWeaponTime(0), 16);
    const EntityClass* pVehicle = GetFavoriteVehicleClass(0);
    group.WriteBits(pVehicle ? pVehicle->mId : 0, 32);
    group.WriteBits((unsigned int)GetFavoriteVehicleTime(0), 16);
    const EntityClass* pClass = GetFavoriteSoldierClass(0);
    group.WriteBits(pClass ? pClass->mId : 0, 32);
    group.WriteBits((unsigned int)GetFavoriteSoldierTime(0), 16);
    group.WriteBits(mPlayerPoints, 16);
    group.WriteBits(mHeroPoints, 16);
}

void PlayerStats::SetPointsTable(int iType, int iPoints)
{
    if (iType < 35)
    {
        PlayerStatsPoints[iType] = (char)iPoints;
    }
}
