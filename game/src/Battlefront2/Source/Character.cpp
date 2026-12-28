#include "AmmoCounter.h"
#include <float.h>
#include <math.h>
#include <string.h>

#include "Character.h"
#include "PebbleFL/Common/PblValues.h"
#include "AIGoalManager.h"
#include "AIUtil.h"
#include "BonusManager.h"
#include "BoundaryManager.h"
#include "CollisionObject.h"
#include "CollisionManager.h"
#include "CommandFlyer.h"
#include "Controllable.h"
#include "Damageable.h"
#include "Entity.h"
#include "EntityFlyer.h"
#include "EntitySoldier.h"
#include "EventManager_Character.h"
#include "FlagItem.h"
#include "EntityPortableTurret.h"
#include "CameraManager.h"
#include "ControllerManager.h"
#include "UnitController.h"
#include "FLEffect.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "HUDEvent.h"
#include "HUDGameEvents.h"
#include "MedalsMgr.h"
#include "NetComm.h"
#include "NetGame.h"
#include "PauseMenu.h"
#include "PassengerSlot.h"
#include "PlayerProfile.h"
#include "PlayerStats.h"
#include "PebbleFL/Common/PblMath.h"
#include "PebbleFL/Common/PblRandom.h"
#include "SpawnManager.h"
#include "Team.h"
#include "Tracker.h"
#include "VoiceOverManager.h"
#include "Weapon.h"
#include "WeaponCannonInstance.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblVector.h"
#include "PebbleFL/Common/PblUnicode.h"

#include "RedEngineFL/Interface/RedTextElement.h"
#include "EventManager_Timer.h"
#include "HUDEventQueue.h"
#include "HUDObjectiveList.h"
#include "LuaCallbacks_Options.h"
#include "GameMusic.h"
#include "ShellLoop.h"
#include "TeamAssist.h"

int Character::sCharacterLimit;

Character* Character::sCharacters;

PlayerStats* Character::sPlayerStats;

int sHostCharacterLimit;

int sClientCharacterCount;

Character* sHostCharacters;

int sClientCharacterLimit;

Character* sClientCharacters;

int sHostCharacterCount;

extern int netCurMaxPlayers;
extern NetPlayer netPlayers[64];

namespace AIDebug
{
namespace TestSpawn
{

Character* aic[4];
}
}

namespace AIDebug
{
namespace TestSpawn
{

PblMatrix GetTestSpawnMatrix(Character* pCharacter)
{
    if (pCharacter->mPlayerId < 0 &&
        AIDebug::TestSpawn::aic[0] != pCharacter &&
        AIDebug::TestSpawn::aic[1] != pCharacter &&
        AIDebug::TestSpawn::aic[2] != pCharacter &&
        AIDebug::TestSpawn::aic[3] != pCharacter)
    {
        PblMatrix mSpawn(gMatrixIdentity);
        mSpawn.SetTranslation(PblVector3((float)(pCharacter - Character::sCharacters) * 3.0f, 100.0f, 0.0f));
        return mSpawn;
    }

    const float kHalfHeight = 25.0f;
    const PblVector3 kCylinderCenter(-74.0f, 12.0f, 20.0f);

    const float fAngle = PblRandom::_Global.GetFloat() * 6.2831855f;
    float fCos, fSin;
    PblMath::SinCos(&fSin, &fCos, fAngle);
    const float fRadius = PblRandom::_Global.GetFloat() * 32.0f;
    const PblVector3 vStart = fRadius * PblVector3(fSin, 0.0f, fCos) + kCylinderCenter + PblVector3(0.0f, kHalfHeight, 0.0f);
    const PblVector3 vDown = -PblVector3(0.0f, 1.0f, 0.0f);
    CollisionObject* pHitObject = 0;
    const float fHit = CollisionManager::RayHit(vStart, vDown, kHalfHeight * 2.0f,
                                                 pHitObject, 0, 0, 0, 0, false);
    const PblVector3 vPosition = vStart - PblVector3(0.0f, fHit * kHalfHeight * 2.0f, 0.0f);

    PblMatrix result;
    result.SetXAxis(-fCos, 0.0f, fSin, 0.0f);
    result.SetYAxis(0.0f, 1.0f, 0.0f, 0.0f);
    result.SetZAxis(-fSin, 0.0f, -fCos, 0.0f);
    result.SetTranslation(vPosition);
    return result;
}
}
}

namespace AIDebug
{

PblMatrix GetTestSpawnMatrix(Character* pCharacter)
{
    return AIDebug::TestSpawn::GetTestSpawnMatrix(pCharacter);
}
}

float Character::TimeSinceLastVehicleOrRemoteChange()
{
    return GameLoop::GetMissionTime() - mLastVehicleOrRemoteChangeTime;
}

void Character::EnterClient()
{
    if (!NetGame::IsOneWorld())
    {
        sHostCharacterLimit = sCharacterLimit;
        sHostCharacterCount = sCharacterCount;
        sHostCharacters = sCharacters;
        sCharacterLimit = sClientCharacterLimit;
        sCharacterCount = sClientCharacterCount;
        sCharacters = sClientCharacters;
    }
}

void Character::LeaveClient()
{
    if (!NetGame::IsOneWorld())
    {
        sClientCharacterLimit = sCharacterLimit;
        sClientCharacterCount = sCharacterCount;
        sClientCharacters = sCharacters;
        sCharacterLimit = sHostCharacterLimit;
        sCharacterCount = sHostCharacterCount;
        sCharacters = sHostCharacters;
    }
}

bool CommandFlyer::IsLanded()
{
    return mState == LANDED;
}

Controllable* CommandFlyer::GetPassengerSlot(int)
{
    if (EntityFlyer::mClass->mPassengerSlotClass)
    {
        Controllable* pLast = 0;
        for (int i = 0; i < EntityFlyer::mClass->mNumPassengerSlots; ++i)
        {
            PassengerSlot* pCraft = mPassengerSlots[i];
            if (!pCraft)
            {
                continue;
            }
            Controllable* pThis = (Controllable*)this;
            Controllable* pCurrent = (pThis->mPilotType == PILOT_SELF ||
                                     (pThis->mPilotType == PILOT_VEHICLESELF && pThis->mPilot == pThis))
                                        ? 0 : pThis->mPilot;
            if (pCurrent == (Controllable*)pCraft || pCraft->mPlayerId >= 0)
            {
                continue;
            }
            pLast = (Controllable*)pCraft;
            if (!((Trackable*)pCraft)->GetControllable())
            {
                return (Controllable*)pCraft;
            }
        }
        return pLast;
    }
    return 0;
}

namespace EventManager
{
template <>
void Event<Character, char>::Callback::Trigger(Character& item, char& param);

template <>
void Event<Character, DamageOwner>::Callback::Trigger(Character& item, DamageOwner& param);
}

namespace AI
{
enum VOType
{
    VOT_Kill = 8
};
namespace VOHelper
{
int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget,
         const GameObject* pOther, float fDelay);
}
}

extern int netHeroKillerID[4];
extern bool netHeroUnlocked[3];

static char sEventParam;

extern bool netHeroesEnabled;
extern int netHeroLastPlayerID[3];
extern bool gDoTakeoverSpawns;
extern bool gNoAIRespawn;

extern int netNumBots;

bool gCharacterSpawned;
extern int netHeroPlayerID[3];
extern int netHeroAIID[3];
extern int gDebugCount;

namespace AIDebug
{
bool GetTestSpawnMode();
}
namespace AIDebug
{
PblMatrix GetTestSpawnMatrix(Character* pCharacter);
}

namespace
{

GameObject* GetPostObject(CommandPost* pPost)
{
    PblHandle<GameObject>& handle = pPost->mObject;
    if (handle.mObject &&
        handle.mObject->GetHandleId() !=
            handle.mSavedHandleId)
    {
        handle.mObject = 0;
        handle.mSavedHandleId = 0;
    }
    return handle.mObject;
}

inline Damageable* GetDamageable(GameObject* pObject)
{
    return (Damageable*)pObject;
}

const GameObjectClass* GetGameObjectClass(GameObject* pObject)
{
    return pObject->GetGameObjectClass();
}

inline const PblVector3& GetPosition(GameObject* pObject)
{
    return ((CollisionObject*)pObject)->GetPosition();
}

inline int GetTeam(const GameObject* pObject)
{
    return pObject->GetTeam();
}

EntityFlyer* GetFlyer(Controllable* pControllable)
{
    return pControllable ? (EntityFlyer*)pControllable : 0;
}

bool GetFlyerAutoCorrectingToStayInBattlefield(const EntityFlyer* pFlyer)
{
    return pFlyer->mFlyerAutoCorrectingToStayInBattlefield;
}

const EntityFlyerClass* GetFlyerClass(const EntityFlyer* pFlyer)
{
    return pFlyer->mClass;
}

inline Controllable* GetSoldierControllable(Entity* pSoldier)
{
    return (Controllable*)(EntitySoldier*)pSoldier;
}

inline const GameObjectClass* GetSoldierClass(Entity* pSoldier)
{
    return ((EntitySoldier*)pSoldier)->mClass;
}

int GetWeaponChannelByWeaponIndex(Entity* pSoldier, int iIndex)
{
    return ((EntitySoldier*)pSoldier)->GetWeaponChannelByWeaponIndex(iIndex);
}

inline bool EnterControllable(Entity* pSoldier, Controllable* pControllable)
{
    return ((EntitySoldier*)pSoldier)->EnterControllable(pControllable);
}

inline const WeaponClass* GetWeaponClass(Weapon* pWeapon)
{
    return pWeapon->mClass;
}

AmmoCounter* GetAmmoCounter(Weapon* pWeapon)
{
    return pWeapon->m_pAmmoCounter;
}
}

extern "C" void Stage2Log(const char* fmt, ...);
extern int netPlayerLimit, netNumBots;

void Character::CreateAll(int iCount)
{
    Stage2Log("CHARACTERS create %d (player limit %d, bots %d)", iCount, netPlayerLimit, netNumBots);
    sCharacterLimit = 0;
    sCharacterCount = iCount;
    sCharacters = new Character[iCount];
    if (NetGame::IsEnabled() && NetGame::IsClient() && !NetGame::IsOneWorld())
    {
        return;
    }
    sPlayerStats = new PlayerStats[sCharacterCount];
    for (int i = 0; i < sCharacterCount; i++)
    {
        sPlayerStats[i].Init(i, sCharacterCount);
    }
}

Character::Character()
    : mAssignedPost(0), mGoalNode(), mPlayerId(-1), mTeamNumber(0), mTeamPtr(0), mClassIndex(0),
      mClassPtr(0), mPost(0), mUnit(0), mVehicle(0), mRemote(0), mLastVehicleOrRemoteChangeTime(0.0f),
      mDelayTimer(0.0f), mSpawnCycle(0), mSpawnSlot(-1), mSpawnReady(true), mHeroFlag(false),
      mVehicleBlockTime(-1.0f), mOutOfBoundsTimer(-1.0f), mCarriedFlagPtr(0), mCPHold(0)
{
    memset(mName, 0, sizeof(mName));
    memset(mRegularName, 0, sizeof(mRegularName));
    memset(mObjectHitTimer, 0, sizeof(mObjectHitTimer));
    for (int i = 0; i < 3; ++i)
    {
        mObjectHitMultiplier[i] = 1.0f;
    }
    mTakeoverFirstTime = true;
    mTakeoverChr = 0;
    mMedalsMgr = new MedalsMgr(this);
}

Character::~Character()
{
    if (mGoalNode.IsInList())
    {
        mGoalNode.GetList()->Remove(&mGoalNode);
    }
    if (mMedalsMgr)
    {
        delete mMedalsMgr;
    }
}

void Character::Init(int iTeamNumber, const unsigned short* pName, int iPlayerId)
{
    mTeamNumber = iTeamNumber;
    mPlayerId = iPlayerId;
    memset(mName, 0, sizeof(mName));
    memset(mRegularName, 0, sizeof(mRegularName));
    SetName(pName);
    PblUnicode::ustrncpy(mRegularName, pName, 64);
    if (mMedalsMgr)
    {
        mMedalsMgr->Init();
        mMedalsMgr->LoadMedals();
    }
}

void Character::SetName(const unsigned short* pName)
{
    PblUnicode::ustrncpy(mName, pName, 64);
}

void Character::GetHeroName(unsigned short* pName, int iSize) const
{
    if (IsHero() && Team::sTeams[mTeamNumber])
    {
        const GameObjectClass* pClass = Team::sTeams[mTeamNumber]->GetHeroClass();
        if (pClass)
        {
            PblUnicode::ustrlcpy(pName, pClass->mLabel, iSize);
        }
    }
}

void Character::InitialUpdate()
{
    mTeamPtr = Team::sTeams[mTeamNumber];
    SelectClass(0);
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        mDelayTimer = 60.0f;
        ActivateThread(0, PER_LOCAL_TURN);
    }
    else
    {
        Respawn();
        ActivateThread(0, PER_LOCAL_TURN);
    }
}

bool Character::Update(float fDeltaTime)
{
    if (mMedalsMgr)
    {
        mMedalsMgr->Update(fDeltaTime);
    }

    if (!(NetGame::IsEnabled() && NetGame::IsClient()))
    {
        if (Controllable* pUnit = mUnit)
        {
            if (mClassPtr)
            {
                GetPlayerStats(this).AddTimePlayedAsClass(mClassPtr, fDeltaTime);
            }
            if (GameObject* pObject = pUnit->GetGameObject())
            {
                Damageable* pDamageable = GetDamageable(pObject);
                GetPlayerStats(this).UpdateStatHealth(pDamageable->mCurHealth / pDamageable->mMaxHealth);
            }
        }

        if (Controllable* pControllable = GetControllable())
        {
            GetPlayerStats(this).AddCampingTime(pControllable->GetMatrix().GetTranslation(), fDeltaTime);
            Weapon* pWeapon = pControllable->GetWeaponPtr(GetControllable()->GetWeaponIndex(0));
            if (pWeapon && GetWeaponClass(pWeapon))
            {
                GetPlayerStats(this).AddTimePlayedWithWeapon(GetWeaponClass(pWeapon), fDeltaTime);
            }
            if (pControllable != mUnit)
            {
                GetPlayerStats(this).AddTimePlayedInsideVehicle(pControllable->GetEntity(), fDeltaTime);
            }
        }
    }

    for (int i = 0; i < 3; ++i)
    {
        float fTimer = mObjectHitTimer[i] - fDeltaTime;
        if (!(fTimer > 0.0f))
        {
            fTimer = 0.0f;
        }
        mObjectHitTimer[i] = fTimer;
        if (fTimer == 0.0f)
        {
            mObjectHitMultiplier[i] = 1.0f;
        }
    }

    if (mUnit)
    {

        if (mPlayerId >= 0)
        {
            Entity* pEntity = mUnit->GetEntity();
            if (pEntity && pEntity->IsRtti(EntitySoldier::rttiHashEntitySoldier) && netHeroesEnabled && IsHero())
            {
                Damageable* pDamageable = GetDamageable(reinterpret_cast<GameObject*>(pEntity));
                pDamageable->SetCurHealth(pDamageable->mCurHealth - fDeltaTime * 10.0f, true, 0);
                if (pDamageable->mCurHealth <= 0.0f && mVehicle)
                {
                    GetSoldierControllable(pEntity)->ExitVehicle(true, true);
                }
            }
        }
        SetSpawnReady(false);
        CheckOutOfBounds(fDeltaTime);
        return true;
    }

    if (gDoTakeoverSpawns && mTakeoverChr && mTakeoverChr->GetControllable())
    {
        if (GameLoop::GetMissionTime() >= mTakeoverTime)
        {
            PlayerTakeoverAI(mTakeoverChr);
            mTakeoverChr = 0;
        }
        return true;
    }

    if (mPlayerId < 0 && NetGame::IsEnabled() && NetGame::IsClient())
    {
        DeactivateThread();
        return true;
    }

    mDelayTimer -= fDeltaTime;
    if (mDelayTimer > 0.0f)
    {
        return true;
    }

    if (!mSpawnReady)
    {
        Respawn();
    }

    if (mCPHold && GetControllable())
    {
        if (!mCPHold->IsInsideCaptureRegion(GetControllable()->GetGameObject()))
        {
            mCPHold = 0;
            mCPHoldTimestamp = 0.0f;
        }
    }

    if (gNoAIRespawn && mPlayerId < 0)
    {
        return true;
    }

    if (mPlayerId < 0 && mTeamPtr->mCurReinforcements <= mTeamPtr->GetMemberActive())
    {
        return true;
    }
    if (mPlayerId < 0 && mTeamPtr->mMemberCount > mTeamPtr->GetMemberLimit())
    {
        SelectPost(0);
        SelectTeam(3 - mTeamNumber);
    }

    if (mPost)
    {
        mPost->GetGameObject();
    }

    if (!mSpawnReady || !mPost)
    {
        if (NetGame::IsEnabled() && !NetGame::IsPreGame())
        {
            mSpawnCycle = SpawnManager::Instance()->GetCycleIndex(mTeamNumber) + 1;
        }
        SelectPost(SpawnManager::Instance()->RequestSpawnPoint(mPost, this));
        return true;
    }

    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return true;
    }

    if (NetGame::IsEnabled() || mPlayerId < 0)
    {
        SpawnManager* pSpawnManager = SpawnManager::Instance();
        if (pSpawnManager->GetCycleIndex(mTeamNumber) < mSpawnCycle ||
            pSpawnManager->GetSlotTimer(mTeamNumber) > 0.0f)
        {
            return true;
        }
        if (!NetGame::IsEnabled())
        {
            pSpawnManager->ResetSlotTimer(mTeamNumber);
        }
    }

    Team* pTeam = mTeamPtr;
    Character* pFirstAI = 0;
    int iPlayersAlive = 0;
    int iPlayersDead = 0;
    int iAIAlive = 0;
    for (int i = 0; i < pTeam->mMemberCount; ++i)
    {
        Character* pMember = pTeam->GetMemberPtr(i);
        if (pMember)
        {
            if (pMember->mUnit)
            {
                if (pMember->mPlayerId >= 0)
                {
                    ++iPlayersAlive;
                }
                else
                {
                    ++iAIAlive;
                    if (!pFirstAI)
                    {
                        pFirstAI = pMember;
                    }
                }
            }
            else if (pMember->mPlayerId >= 0)
            {
                ++iPlayersDead;
            }
        }
    }

    if (mPlayerId < 0 && !mHeroFlag && !GameLoop::mbHistoricalRules && !GameLoop::AreMetagameRulesOn())
    {
        if (!AIUtil::IsUberMode() && iAIAlive >= netNumBots)
        {
            mDelayTimer = 5.0f;
            return true;
        }
        if (mTeamNumber > 2 && iAIAlive >= SpawnManager::Instance()->GetAllyUnitCount())
        {
            return true;
        }
    }

    if (NetGame::IsEnabled())
    {

        if (iPlayersDead + iAIAlive + iPlayersAlive >= SpawnManager::Instance()->GetUnitCount(mTeamNumber))
        {
            if (mPlayerId < 0)
            {
                return true;
            }
            if (iAIAlive > 0)
            {
                if (pFirstAI && pFirstAI->mUnit)
                {
                    GameObject* pObject = pFirstAI->mUnit->GetGameObject();
                    if (pFirstAI->mRemote)
                    {
                        pFirstAI->mUnit->ExitRemote();
                    }
                    if (pFirstAI->mVehicle)
                    {
                        pFirstAI->mUnit->ExitVehicle(true, true);
                    }
                    pObject->mIsAlive = false;
                    pObject->mVanishing = true;
                }
            }
            else if (iPlayersAlive + iAIAlive >= SpawnManager::Instance()->GetUnitCount(mTeamNumber))
            {
                return true;
            }
        }
        if (mPlayerId >= 0 && NetGame::GetSpawnOrder(mPlayerId))
        {
            return true;
        }
    }

    if (gDoTakeoverSpawns && mPlayerId >= 0 && !mTakeoverFirstTime)
    {
        Team* pOwnTeam = mTeamPtr;
        Character* pBest = 0;
        float fBest = 1000.0f;
        for (int i = 0; i < pOwnTeam->mMemberCount; ++i)
        {
            Character* pMember = pOwnTeam->GetMemberPtr(i);
            if (pMember && pMember != this && pMember->mClassIndex == mClassIndex &&
                pMember->GetControllable() && pMember->GetControllable()->GetGameObject())
            {
                GameObject* pObject = pMember->GetControllable()->GetGameObject();
                const PblMatrix& mPostMatrix = mPost->GetMatrix();
                const PblVector3& vPos = pObject->GetPosition();
                float fX = mPostMatrix.GetTranslation().x - vPos.x;
                float fY = mPostMatrix.GetTranslation().y - vPos.y;
                float fZ = mPostMatrix.GetTranslation().z - vPos.z;
                float fDist = PblMath::Sqrt(fX * fX + fY * fY + fZ * fZ);
                Damageable* pDamageable = GetDamageable(pObject);
                float fWeight = pDamageable->mMaxHealth > 0.0f
                                    ? 2.0f - pDamageable->mCurHealth / pDamageable->mMaxHealth
                                    : 0.0f;
                float fScore = fWeight * fDist;
                if (fBest > fScore)
                {
                    pBest = pMember;
                    fBest = fScore;
                }
            }
        }
        if (pBest)
        {
            Tracker::SetTrackable(pBest->GetControllable()->GetTrackable(), mPlayerId);
            if (!mTakeoverChr)
            {
                mTakeoverTime = GameLoop::GetMissionTime() + 1.0f;
            }
            mTakeoverChr = pBest;
            return true;
        }
    }

    mTakeoverFirstTime = false;
    Spawn(mPost->GetMatrixOnSpawnPath(mTeamNumber != GetTeam(mPost->GetGameObject())));
    return true;
}

namespace
{
inline int GetWeaponChannelByWeaponIndex(Entity* pSoldier, int iIndex);
inline AmmoCounter* GetAmmoCounter(Weapon* pWeapon);
}

void Character::PlayerTakeoverAI(Character* pCharacter)
{
    if (pCharacter->mUnit)
    {
        SetUnit(pCharacter->mUnit);
        pCharacter->SetUnit(0);
        mUnit->ClearControllable();
        mUnit->ReleaseController();
        mUnit->SetCharacter(this);
    }
    if (pCharacter->mVehicle)
    {
        SetVehicle(pCharacter->mVehicle);
        pCharacter->SetVehicle(0);
        mVehicle->ClearControllable();
        mVehicle->ReleaseController();
        mVehicle->SetCharacter(this);
    }
    if (pCharacter->mRemote)
    {
        SetRemote(pCharacter->mRemote);
        pCharacter->SetRemote(0);
        mRemote->ClearControllable();
        mRemote->ReleaseController();
        mRemote->SetCharacter(this);
    }
    GetControllable()->SetupController();
}

void Character::SetSpawnReady(bool bReady)
{
    mSpawnReady = bReady;
    if (NetGame::IsEnabled() && !NetGame::IsClient() && mPlayerId >= 0)
    {
        if (bReady)
        {
            NetGame::AddToSpawnQueue(mPlayerId);
        }
        else
        {
            NetGame::RemoveFromSpawnQueue(mPlayerId);
        }
    }
}

bool Character::IsHero() const
{
    bool bHero = false;
    if (mHeroFlag)
    {
        bHero = true;
    }
    else if (!mUnit)
    {
        if (netHeroLastPlayerID[mTeamNumber] == mPlayerId && mPlayerId != -1)
        {
            bHero = true;
        }
    }
    else if (mUnit->GetGameObject()->GetGameObjectClass()->mHeroFlag)
    {
        bHero = true;
    }
    return bHero;
}

void Character::ChangeClass(int iClassIndex)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (!mUnit)
    {
        return;
    }

    delete mRemote;
    SetRemote(0);

    PblMatrix mMatrix = mUnit->GetMatrix();
    MedalsMgr* pMedals = mMedalsMgr;
    float fHealth = 1.0f;
    float fAmmo[2] = { 1.0f, 1.0f };
    int iAmmoCount[2] = { 0, 0 };

    Entity* pEntity = mUnit->GetEntity();
    if (pEntity && pEntity->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        Damageable* pDamageable = GetDamageable(reinterpret_cast<GameObject*>(pEntity));
        if (pDamageable->mMaxHealth > 0.0001f)
        {
            fHealth = pDamageable->mCurHealth / pDamageable->mMaxHealth;
        }

        Controllable* pControllable = GetSoldierControllable(pEntity);
        int iCount = pControllable->GetWeaponCount();
        for (int i = 0; i < iCount; ++i)
        {
            Weapon* pWeapon = pControllable->GetWeaponPtr(i);
            const WeaponClass* pWeaponClass = GetWeaponClass(pWeapon);
            bool bAvailable;
            if (pMedals)
            {
                bAvailable = pWeaponClass->mMedalsTypeToUnlock == -1 ||
                             pMedals->IsAwardAvailable(pWeaponClass->mMedalsTypeToUnlock);
                short sLock = pWeaponClass->mMedalsTypeToLock;
                if (bAvailable && sLock != -1 && pMedals->IsAwardAvailable(sLock))
                {
                    bAvailable = false;
                }
            }
            else
            {
                bAvailable = pWeaponClass->mMedalsTypeToUnlock == -1;
            }

            AmmoCounter* pAmmo = GetAmmoCounter(pWeapon);
            if (pAmmo)
            {
                float fMaxClips = pAmmo->mMaxClips;
                if (fMaxClips != FLT_MAX && bAvailable && fMaxClips > 0.0001f)
                {
                    float fCurClip = pAmmo->mCurClip;
                    float fNumClips = pAmmo->mNumClips;
                    int iChannel = GetWeaponChannelByWeaponIndex(pEntity, i);
                    float fFraction = (fNumClips + fCurClip) / fMaxClips;
                    int iOld = iAmmoCount[iChannel];
                    float fOldTotal = (float)iOld * fAmmo[iChannel];
                    int iNew = iOld + 1;
                    iAmmoCount[iChannel] = iNew;
                    fAmmo[iChannel] = (fFraction + fOldTotal) / (float)iNew;
                }
            }
        }
    }

    delete mUnit;
    mUnit = 0;
    SelectClass(iClassIndex);
    Spawn(mMatrix);

    if (!mUnit)
    {
        return;
    }
    pEntity = mUnit->GetEntity();
    if (!pEntity || !pEntity->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return;
    }

    if (GetSoldierClass(pEntity)->mHeroFlag)
    {
        fHealth = 1.0f;
        fAmmo[0] = 1.0f;
        fAmmo[1] = 1.0f;
    }
    Damageable* pDamageable = GetDamageable(reinterpret_cast<GameObject*>(pEntity));
    if (pDamageable->mMaxHealth > 0.0001f)
    {
        pDamageable->SetCurHealth(pDamageable->mMaxHealth * fHealth, false, 0);
    }

    Controllable* pControllable = GetSoldierControllable(pEntity);
    int iCount = pControllable->GetWeaponCount();
    for (int i = 0; i < iCount; ++i)
    {
        Weapon* pWeapon = pControllable->GetWeaponPtr(i);
        bool bAvailable;
        if (pMedals)
        {
            bAvailable = GetWeaponClass(pWeapon)->mMedalsTypeToUnlock == -1 ||
                         pMedals->IsAwardAvailable(GetWeaponClass(pWeapon)->mMedalsTypeToUnlock);
            short sLock = GetWeaponClass(pWeapon)->mMedalsTypeToLock;
            if (bAvailable && sLock != -1 && pMedals->IsAwardAvailable(sLock))
            {
                bAvailable = false;
            }
        }
        else
        {
            bAvailable = GetWeaponClass(pWeapon)->mMedalsTypeToUnlock == -1;
        }

        AmmoCounter* pAmmo = GetAmmoCounter(pWeapon);
        if (pAmmo && pAmmo->mMaxClips != FLT_MAX && bAvailable && pAmmo->mMaxClips > 0.0001f)
        {
            int iChannel = GetWeaponChannelByWeaponIndex(pEntity, i);
            float fTotal = fAmmo[iChannel] * pAmmo->mMaxClips;
            float fClips = (float)floor((double)fTotal);
            pAmmo->mNumClips = fClips;
            pAmmo->mCurClip = fTotal - fClips;
            pAmmo->LoadClip();
        }
    }
}

PlayerProfile::tProfile* Character::GetProfile() const
{
    int iLocal = NetGame::GetJoystickIndex(mPlayerId);
    if (iLocal < 0)
    {
        return 0;
    }
    if (iLocal >= 1)
    {
        return 0;
    }
    if (PlayerPrefs::mAllUserPrefs[iLocal].mJoystick >= 0)
    {
        return PlayerProfile::GetProfile(PlayerPrefs::mAllUserPrefs[iLocal].mJoystick);
    }
    return 0;
}

PlayerStats& Character::GetPlayerStats(Character* pCharacter)
{
    return pCharacter->GetPlayerStats();
}

void Character::Spawn(const PblMatrix& mMatrix)
{
    if (mUnit)
    {
        return;
    }
    if (mPost && mTeamPtr->GetAffiliation(GetTeam(mPost->GetGameObject())) <= 0)
    {
        SelectPost(0);
        Respawn();
        return;
    }

    int iPlayerId = mPlayerId;
    if (iPlayerId < 0 && !mTeamPtr->mbAllowAISpawn)
    {
        return;
    }

    gCharacterSpawned = true;
    mSpawnTime = NetComm::GetTime();
    if (iPlayerId >= 0 && NetGame::IsEnabled())
    {
        NetGame::SetSpawning(iPlayerId, false);
        if (!(netEnabledNext && netClientActive))
        {
            NetGame::SetSpectator(iPlayerId, -1);
        }
    }
    if (mPlayerId >= 0)
    {
        int iJoystick = NetGame::GetJoystickIndex(mPlayerId);
        if (iJoystick >= 0)
        {
            HUD::Event event(HUD::GameEvents::gPlayerEvents[iJoystick].spawn, true);
            event.Send();
            if (!PauseMenu::GetPaused(iJoystick))
            {
                PauseMenu::SetPaused(iJoystick, false);
            }
        }
    }

    EntityDesc desc;
    desc.mMatrix = mMatrix;
    desc.mPlayerId = mPlayerId;
    if (AIDebug::GetTestSpawnMode())
    {
        desc.mMatrix = AIDebug::GetTestSpawnMatrix(this);
    }

    if ((NetGame::IsPreGame() || gNoAIRespawn) && mPlayerId < 0)
    {
        return;
    }
    if (!mClassPtr)
    {
        return;
    }

    if (mPlayerId >= 0 && mClassIndex)
    {
        if (!GetPlayerStats(this).IsClassSelectable(mClassIndex, 0))
        {
            SelectClass(0);
        }
        else if (NetGame::IsEnabled() && mTeamPtr->GetClassPtr(mClassIndex)->mHeroFlag &&
                 mPlayerId != netHeroPlayerID[mTeamNumber])
        {
            SelectClass(0);
        }
    }

    Entity* pEntity = mClassPtr->Build(desc);
    if (!pEntity)
    {
        if (!mClassIndex)
        {
            return;
        }
        SelectClass(0);
        pEntity = mClassPtr->Build(desc);
        if (!pEntity)
        {
            return;
        }
    }

    GameObject* pObject = pEntity->GetGameObject();
    mUnit = pObject->GetControllable();
    pObject->SetTeam(mTeamNumber);
    pObject->mPerceivedTeam = mTeamNumber;
    mUnit->SetCharacter(this);
    pEntity->Init();
    mHeroFlag = pObject->GetGameObjectClass()->mHeroFlag;
    if (BonusManager::Instance()->IsTeamBonusActive(mTeamNumber, 0xDDB212E1  ))
    {
        pObject->SetCurHealth(pObject->mCurHealth + pObject->mMaxHealth * 0.25f, true, 0);
    }

    if (!mHeroFlag)
    {
        ++mTeamPtr->mMemberActive;
        if (mPlayerId != -1)
        {
            if (netHeroLastPlayerID[mTeamNumber] == mPlayerId)
            {
                NetGame::ClearLastHero(mTeamNumber);
            }
            NetGame::DeclineHero(mTeamNumber, mPlayerId);
        }
    }
    else if (!(NetGame::IsEnabled() && (netEnabledNext && netClientActive)))
    {
        if (mPlayerId != -1)
        {
            NetGame::AcceptHero(mTeamNumber, mPlayerId);
            NetGame::HeroSpawned(mTeamNumber);
        }
        else
        {
            int iHeroId = netHeroAIID[mTeamNumber];
            if (iHeroId != -1 && GetPtr(iHeroId) == this)
            {
                NetGame::AcceptHero(mTeamNumber, iHeroId);
                NetGame::HeroSpawned(mTeamNumber);
            }
        }
    }

    if (mPost && mSpawnSlot >= 0)
    {
        bool bPlayer = mPlayerId >= 0;
        mPost->PopSpawnQueue(bPlayer, mTeamNumber == GetTeam(mPost->GetGameObject()));
        mSpawnSlot = -1;
    }

    if (mPlayerId >= 0 &&
        ((NetGame::GetNumLocalPlayers() == 1 && NetGame::GetLocalIndex(0) == mPlayerId) ||
         NetGame::GetNumLocalPlayers() > 1))
    {
        VoiceOverManager::sInstance->Enable(true);
    }

    GameObject* pPostObject;
    Controllable* pCraft;
    if (mPost && mPost->GetGameObject() &&
        mPost->GetGameObject()->IsRtti(CommandFlyer::rttiHashCommandFlyer) &&
        (pPostObject = mPost->GetGameObject(), (pCraft = ((CommandFlyer*)pPostObject)->GetPassengerSlot(0)) != 0) &&
        pEntity->IsRtti(EntitySoldier::rttiHashEntitySoldier) && !((CommandFlyer*)pPostObject)->IsLanded())
    {
        EnterControllable(pEntity, pCraft);
    }
    else if (FLEffectClass* pEffectClass = FLEffect::Get(0x24D98596))
    {

        if (FLEffectObject* pEffect = pEffectClass->BuildEffect())
        {
            pEffect->AttachEffectToObject(pObject, true);
        }
    }

    EventManager::CharacterEvent::mSpawn.Trigger(*this, sEventParam);

    if (mPlayerId >= 0 && NetGame::IsEnabled() && !(netEnabledNext && netClientActive))
    {
        mSpawnTime = NetComm::GetTime();
        NetGame::CreateEvent_UpdateInvincibility(this);
    }
    SetSpawnReady(false);
}

void Character::SetVehicle(Controllable* pVehicle)
{
    Character* pFirst = 0;
    if (sCharacters && sCharacterLimit > 0)
    {
        pFirst = sCharacters;
    }
    if (this - pFirst == 5)
    {
        ++gDebugCount;
    }
    mVehicle = pVehicle;
    mLastVehicleOrRemoteChangeTime = GameLoop::GetMissionTime();
}

void Character::SetRemote(Controllable* pRemote)
{
    mRemote = pRemote;
    mLastVehicleOrRemoteChangeTime = GameLoop::GetMissionTime();
}

bool Character::ChangeTeam(int iTeam)
{
    if (!mHeroFlag && mTeamNumber != iTeam)
    {
        Team* pTeam = Team::sTeams[iTeam];
        if (pTeam->mMemberCount < pTeam->GetMemberLimit())
        {
            mTeamPtr->RemoveMember(this);
            mTeamNumber = iTeam;
            mTeamPtr = pTeam;
            pTeam->AddMember(this);
            return true;
        }
    }
    return false;
}

void Character::SelectTeam(int iTeam)
{
    if (!ChangeTeam(iTeam))
    {
        return;
    }
    if (mPlayerId >= 0)
    {
        const int iLast = mTeamPtr->GetClassCount() - 1;
        SelectClass(Clamp(mClassIndex, 0, iLast));
    }
    else
    {
        int iClass = mTeamPtr->PickRandomClassIndex(this);
        if (iClass >= 0)
        {
            SelectClass(iClass);
        }
        else
        {
            SelectClass(-1);
            SetSpawnReady(false);
        }
    }
    SelectPost(SpawnManager::Instance()->RequestSpawnPoint(mPost, this));
}

void Character::SelectClass(int iClassIndex)
{
    if (iClassIndex >= 0 && iClassIndex < mTeamPtr->GetClassCount())
    {
        mClassIndex = iClassIndex;
        mClassPtr = mTeamPtr->GetClassPtr(iClassIndex);
        if (mTeamPtr->GetClassMaxUnits(iClassIndex) <= 1 && mClassPtr->mLabel && mPlayerId < 0)
        {
            SetName(mClassPtr->mLabel);
        }
        else
        {
            SetName(mRegularName);
        }
    }
    else
    {
        mClassIndex = -1;
        mClassPtr = 0;
    }
}

void Character::SelectPost(CommandPost* pPost)
{
    PblValues::Record(pPost ? pPost->GetIndex() : 0, PVT_MOVES_HIGH);
    if (mPost != pPost)
    {
        if (mPost)
        {
            mPost->PopSpawnQueue(IsPlayer(), mTeamNumber == GetTeam(mPost->GetGameObject()));
        }
        mPost = pPost;
        mSpawnSlot = -1;
        if (mPost)
        {
            mSpawnSlot = mPost->PushSpawnQueue(IsPlayer(), mTeamNumber == GetTeam(mPost->GetGameObject()));
        }
    }
    PblValues::Record(mSpawnSlot, PVT_MOVES_HIGH);
}

void Character::SelectSpawn(int iTeam, int iClass, CommandPost* pPost)
{
    SelectTeam(iTeam);
    SelectClass(iClass);
    SelectPost(pPost);
    int iPlayerId = mPlayerId;
    if (iPlayerId >= 0 && NetGame::IsEnabled())
    {
        NetGame::SetSpawning(iPlayerId, true);
        if (!NetGame::IsClient())
        {
            NetGame::SetPlayerToSpectator(iPlayerId);
        }
    }
}

void Character::Died()
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (mCarriedFlagPtr)
    {
        mCarriedFlagPtr->Drop();
    }
    if (mMedalsMgr)
    {
        mMedalsMgr->ClearAllMedalPoints();
    }

    UnitControllerPtr(GetControllable());
    DamageOwner& rOwner = mUnit->GetGameObject()->mDamageOwner;
    mDelayTimer = 4.0f;
    if (gDoTakeoverSpawns && mPlayerId < 0)
    {
        mDelayTimer = FLT_MAX;
    }
    if (mPlayerId < 0)
    {
        mPost = 0;
    }
    if (GetControllable() && GetControllable()->GetGameObject())
    {
        mAdrenaline.AddDied(GetControllable()->GetGameObject());
    }
    if (rOwner.mCharacter)
    {
        if (rOwner.mCharacter->mPlayerId >= 0)
        {
            AI::VOHelper::Play(AI::VOT_Kill, 0, 0, mUnit->GetGameObject(), 0.0f);
        }
        if (rOwner.mCharacter && GetControllable())
        {
            ControllerManager::LogVODeath(mTeamNumber, rOwner.mTeam,
                                          GetControllable()->GetMatrix().GetTranslation());
        }
    }
    Controllable* pControllable = GetControllable();
    if (pControllable)
    {
        HUD::GameEvents::Die(pControllable);
    }

    int iTeam = mTeamNumber;
    if (netHeroesEnabled && netHeroUnlocked[iTeam] &&
        (netHeroPlayerID[iTeam] != -1 || netHeroAIID[iTeam] != -1))
    {
        bool bIsHero = netHeroPlayerID[iTeam] != -1 ? mPlayerId == netHeroPlayerID[iTeam]
                                                    : this == GetPtr(netHeroAIID[iTeam]);
        if (bIsHero && mUnit && mHeroFlag)
        {
            if (rOwner.mCharacter && rOwner.mCharacter != this)
            {
                netHeroKillerID[rOwner.mCharacter->mTeamNumber] = rOwner.mCharacter->mPlayerId;
            }
            NetGame::HeroKilled(iTeam);
        }
    }

    GameObject* pDeadObject = mUnit->GetGameObject();
    mUnit = 0;
    SetVehicle(0);
    if (!mHeroFlag)
    {
        --mTeamPtr->mMemberActive;
    }
    const bool bVanishing = pDeadObject->mVanishing;
    if (bVanishing)
    {
        mDelayTimer = 0.0001f;
        return;
    }

    EventManager::CharacterEvent::mDeath.Trigger(*this, rOwner);
    GetPlayerStats(this).AddDeath(rOwner.mCharacter);

    Team* pEnemyTeam = Team::GetPtr(3 - mTeamNumber);
    bool bPlayer = mPlayerId >= 0;
    bool bTurret = rOwner.mGameObject &&
                   rOwner.mGameObject->GetEntity()->IsRtti(EntityPortableTurret::rttiHashEntityPortableTurret);
    Character* pKiller = rOwner.mCharacter;
    if (!pKiller && bTurret)
    {
        pKiller = reinterpret_cast<EntityPortableTurret*>(rOwner.mGameObject->GetEntity())->mOwnerChar;
    }

    NetGame::MessageType eType;
    bool bMessage;
    if (pKiller)
    {
        int iAffiliation = pKiller->mTeamPtr->GetAffiliation(mTeamNumber);
        if (iAffiliation < 0)
        {
            GetPlayerStats(pKiller).AddKill(this, pDeadObject);
        }
        else if (iAffiliation > 0)
        {
            GetPlayerStats(pKiller).AddAllyKill(this, pDeadObject);
        }
        pKiller->mAdrenaline.AddKill();
        if (!NetGame::IsEnabled() && CameraManager::Instance()->GetNumCameras() == 1)
        {
            bMessage = bPlayer | (pKiller->mPlayerId >= 0 || pKiller->mHeroFlag);
        }
        else
        {
            bMessage = bPlayer;
        }
        if (pKiller == this)
        {
            eType = NetGame::MSG_SUICIDE;
        }
        else
        {
            eType = pKiller->mTeamNumber != mTeamNumber ? NetGame::MSG_KILLED : NetGame::MSG_KILLED_TEAMMATE;
        }
    }
    else
    {
        int iKillerTeam = rOwner.mTeam;
        if (!iKillerTeam && rOwner.mGameObject)
        {
            iKillerTeam = rOwner.mGameObject->GetTeam();
        }
        if (iKillerTeam)
        {
            int iAffiliation = Team::GetPtr(iKillerTeam)->GetAffiliation(mTeamNumber);
            if (iAffiliation < 0)
            {
                unsigned char ucPoints;
                if (IsHero())
                {
                    ucPoints = 20;
                }
                else if (mPlayerId >= 0)
                {
                    ucPoints = 1;
                }
                else
                {
                    ucPoints = 0;
                }
                PlayerStats::PointsProcessTeam(iKillerTeam, ucPoints);
            }
            else if (iAffiliation > 0)
            {
                PlayerStats::PointsProcessTeam(iKillerTeam, 4);
            }
        }
        else
        {
            GetPlayerStats(this).PointsProcess(3, 0);
        }
        eType = NetGame::MSG_DIED;
        bMessage = bPlayer;
    }
    if (bMessage)
    {
        NetGame::CreateEvent_Message(eType, this, pKiller, const_cast<EntityClass*>(rOwner.mClass), const_cast<WeaponClass*>(rOwner.mWeapon), pEnemyTeam, 0);
    }
}

void Character::Respawn()
{
    mUnit = 0;
    SetVehicle(0);
    mCarriedFlagPtr = 0;
    if (mPlayerId < 0)
    {
        AI::AIGoalManager::Instance()->ReassignIfNeeded(this);
        int iClassIndex = mTeamPtr->PickRandomClassIndex(this);
        SelectClass(iClassIndex);
        if (iClassIndex >= 0)
        {
            SetSpawnReady(true);
        }
        else
        {
            SetSpawnReady(false);
        }
        SelectPost(SpawnManager::Instance()->RequestSpawnPoint(mPost, this));

        CommandPost* pPost = mPost;
        if (pPost)
        {
            pPost->GetGameObject();
        }
        mSpawnCycle = SpawnManager::Instance()->GetCycleIndex(mTeamNumber) + 1;
    }
    else
    {
        SetSpawnReady(false);
    }
}

float Character::GetVehicleBlockTime() const
{
    return mVehicleBlockTime;
}

void Character::SetVehicleBlockTime(float fTime)
{
    mVehicleBlockTime = fTime;
}

const CommandPost* Character::GetAssignedCP() const
{
    return mAssignedPost;
}

void Character::SetAssignedCP(const CommandPost* pPost)
{
    mAssignedPost = pPost;
}

void Character::CheckOutOfBounds(float fDeltaTime)
{
    Controllable* pUnits[3] = { mUnit, mVehicle, mRemote };
    bool bGuidedMissile = false;
    for (int i = 0; i < 3; ++i)
    {
        Controllable* pUnit = pUnits[i];
        if (!pUnit)
        {
            continue;
        }

        EntityFlyer* pFlyer = pUnit->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer)
                            ? (EntityFlyer*)pUnit : 0;
        if (pFlyer && pFlyer->mClass->mGuidedMissile)
        {
            bGuidedMissile = true;
        }

        if (!BoundaryManager::Instance()->IsOutOfBounds(pUnit->GetMatrix().GetTranslation()) &&
            !(pFlyer && pFlyer->mFlyerAutoCorrectingToStayInBattlefield))
        {
            pUnits[i] = 0;
        }
    }

    if (pUnits[0] || pUnits[1] || pUnits[2])
    {
        if (mOutOfBoundsTimer < 0.0f)
        {
            mOutOfBoundsTimer = 6.5f;
            if (bGuidedMissile)
            {
                mOutOfBoundsTimer = 2.1666667f;
            }
        }
        mOutOfBoundsTimer -= fDeltaTime;
        if (mOutOfBoundsTimer < 0.0f)
        {
            for (int i = 0; i < 3; ++i)
            {
                if (pUnits[i])
                {
                    pUnits[i]->GetGameObject()->InstantDeath(DamageOwner(0, 0, 0, 0, 0, 1.0f), true);
                }
            }
        }
    }
    else
    {
        mOutOfBoundsTimer = -1.0f;
    }
}

PlayerStats& Character::GetPlayerStats()
{
    return sPlayerStats[this - sCharacters];
}

namespace EventManager
{

template <>
void Event<Character, DamageOwner>::Callback::Trigger(Character& item, DamageOwner& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}
}

namespace EventManager
{

template <>
void Event<Character, char>::Callback::Trigger(Character& item, char& param)
{
    AddRef();
    if ((*this)(item, param))
    {
        Callback* pChild = (Callback*)mChild;
        if (pChild)
        {
            pChild->AddRef();
        }
        while (pChild)
        {
            if (!pChild->IsAlive())
            {
                pChild->Release();
                break;
            }
            Callback* pNext = (Callback*)pChild->mSibling;
            if (pNext)
            {
                pNext->AddRef();
            }
            pChild->Trigger(item, param);
            pChild->Release();
            pChild = pNext;
        }
    }
    Release();
}
}

float Character::GetObjectHitValue(int iAffiliation) const
{
    float fValue = mObjectHitTimer[iAffiliation + 1] * 10.0f;
    return (fValue < 1.0f) ? fValue : 1.0f;
}

float Character::GetObjectHitMultiplier(int iAffiliation) const
{
    return mObjectHitMultiplier[iAffiliation + 1];
}

void Character::SetUnit(Controllable* pUnit)
{
    Character* pBase = 0;
    if (sCharacters)
    {
        if (sCharacterLimit > 0)
        {
            pBase = sCharacters;
        }
    }
    if ((reinterpret_cast<char*>(this) - reinterpret_cast<char*>(pBase)) / 432 == -1)
    {
        ++gDebugCount;
    }
    mUnit = pUnit;
}

void Character::Validate()
{
    return;
}

namespace
{
void RemoveCharacterUnit(Character* pCharacter)
{
    Controllable* pUnit = pCharacter->mUnit;
    if (!pUnit)
    {
        return;
    }
    if (netEnabledNext && netClientActive)
    {
        GameObject* pObject = pUnit->GetGameObject();
        if (pObject)
        {
            NetGame::Unlink(pObject);
        }
        if (pCharacter->mUnit)
        {
            pCharacter->mUnit->SetCharacter(0);
        }
    }
    else
    {
        pCharacter->SetUnit(0);
        pUnit->SetPilot(0);
        delete pUnit;
    }
    pCharacter->mUnit = 0;
    --pCharacter->mTeamPtr->mMemberActive;
}

void RemoveCharacterPilots(Character* pCharacter)
{
    if (pCharacter->mVehicle)
    {
        pCharacter->mVehicle->SetPilot(0);
        pCharacter->SetVehicle(0);
    }
    if (pCharacter->mRemote)
    {
        pCharacter->mRemote->SetPilot(0);
        pCharacter->SetRemote(0);
    }
    RemoveCharacterUnit(pCharacter);
}
}

void Character::MakePlayer(int iTeam, const unsigned short* pName, int iPlayerId)
{
    if (mVehicle)
    {
        mVehicle->SetPilot(0);
        SetVehicle(0);
    }
    if (mRemote)
    {
        mRemote->SetPilot(0);
        SetRemote(0);
    }
    Controllable* pUnit = mUnit;
    if (pUnit)
    {
        if (netEnabledNext && netClientActive)
        {
            GameObject* pObject = pUnit->GetGameObject();
            if (pObject)
            {
                NetGame::Unlink(pObject);
            }
            if (mUnit)
            {
                mUnit->SetCharacter(0);
            }
        }
        else
        {
            SetUnit(0);
            pUnit->SetPilot(0);
            delete pUnit;
        }
        mUnit = 0;
        --mTeamPtr->mMemberActive;
    }
    SetName(pName);
    PblUnicode::ustrncpy(mRegularName, pName, 64);
    mPlayerId = iPlayerId;
    ChangeTeam(iTeam);
    mTeamPtr = Team::sTeams[mTeamNumber];
    SelectClass(0);
    SelectPost(0);
    mDelayTimer = 0.0f;
    GetPlayerStats(this).Reset();
    Respawn();
}

void Character::MakeAI()
{
    if (mVehicle)
    {
        mVehicle->SetPilot(0);
        SetVehicle(0);
    }
    if (mRemote)
    {
        mRemote->SetPilot(0);
        SetRemote(0);
    }
    Controllable* pUnit = mUnit;
    if (pUnit)
    {
        if (netEnabledNext && netClientActive)
        {
            GameObject* pObject = pUnit->GetGameObject();
            if (pObject)
            {
                NetGame::Unlink(pObject);
            }
            if (mUnit)
            {
                mUnit->SetCharacter(0);
            }
        }
        else
        {
            SetUnit(0);
            pUnit->SetPilot(0);
            delete pUnit;
        }
        mUnit = 0;
        --mTeamPtr->mMemberActive;
    }
    mPlayerId = -1;
    Character* pFirst = 0;
    if (sCharacters && sCharacterLimit > 0)
    {
        pFirst = sCharacters;
    }
    const int iIndex = pFirst - this;
    const bool bOdd = (iIndex & 1) != 0;
    ChangeTeam(bOdd ? 1 : 2);
    mTeamPtr = Team::sTeams[mTeamNumber];
    unsigned short name[64];
    mTeamPtr->GenerateRandomName(name, mTeamNumber);
    SetName(name);
    PblUnicode::ustrncpy(mRegularName, name, 64);
    SelectClass(0);
    SelectPost(0);
    mDelayTimer = 0.0f;
    Respawn();
}

void Character::AddPlayer(int iPlayerId)
{
    const int iTeam = NetGame::GetStartTeam(iPlayerId);
    Character* pCharacter = Character::GetPtr(iPlayerId);
    if (!(NetGame::IsEnabled() && netEnabledNext && netClientActive))
    {
        pCharacter->GetPlayerStats().Reset();
    }
    unsigned short name[64];
    if (NetGame::IsEnabled())
    {
        PblUnicode::ustrncnv(name, NetGame::GetPlayerName(iPlayerId), 64);
    }
    else
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
        const unsigned short* pName = pProfile ? pProfile->GetName() : 0;
        if (pName && *pName)
        {
            PblUnicode::ustrlcpy(name, pName, 64);
        }
        else
        {
            PblUnicode::usnprintf(name, 64, "Player %d", iPlayerId + 1);
        }
    }
    pCharacter->MakePlayer(iTeam, name, iPlayerId);
}

void Character::RemovePlayer(int iPlayerId)
{
    Character* pCharacter = Character::GetPtr(iPlayerId);
    if (!(NetGame::IsEnabled() && netEnabledNext && netClientActive))
    {
        pCharacter->GetPlayerStats().Reset();
    }
    pCharacter->MakeAI();
}

void Character::RegisterHit(int iTeam, float fMultiplier)
{
    int i = mTeamPtr->GetAffiliation(iTeam) + 1;
    if (mObjectHitTimer[i] == 0.0f || fMultiplier > mObjectHitMultiplier[i])
    {
        mObjectHitTimer[i] = 0.5f;
        mObjectHitMultiplier[i] = fMultiplier;
    }
}

int Character::sCharacterCount;

void Character::DestroyAll()
{
    sCharacterCount = 0;
    sCharacterLimit = 0;
    if (sCharacters)
    {
        delete[] sCharacters;
        sCharacters = 0;
    }
    if (sPlayerStats)
    {
        delete[] sPlayerStats;
        sPlayerStats = 0;
    }
}

bool gDoTakeoverSpawns = false;
