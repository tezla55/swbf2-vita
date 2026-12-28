#include "UnitAgent.h"

#include <new>

#include "AILowLevel.h"
#include "AIUtil.h"
#include "AttackHelper.h"
#include "Character.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "ControllerManager.h"
#include "Entity.h"
#include "EventInfo.h"
#include "GameObject.h"
#include "EntitySoldier.h"
#include "EntityCarrier.h"
#include "EntityDroideka.h"
#include "FlyRegion.h"
#include "GameLoop.h"
#include "Team.h"
#include "UnitCmdInfo.h"
#include "UnitController.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblRandom.h"

#include "UnitThreatManager.h"

namespace AI
{

enum AIAffil
{
    AFFIL_ENEMY = 1,
    AFFIL_NEUTRAL = 2,
    AFFIL_ALLY = 4,
    AFFIL_ALLYNEUTRAL = 6,
    AFFIL_ALL = 7
};

enum VOType
{
    VOT_FriendlyFire = 2,
    VOT_SC_FollowResponse = 23,
    VOT_SC_GetInResponse = 29
};

namespace VOHelper
{

int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget, const GameObject* pOther, float fDelay);
}
}

namespace AIUtil
{

    bool IsVehicle(const GameObject* pObj);

    bool IsValidEnemy(const GameObject* pMe, const GameObject* pObj);
}

namespace CombatUtil
{
    bool HasNoWeapons(const Controllable* pMe);

    bool EngageInCombat(const UnitController* pCtrl, const GameObject* pTarget, bool bFlag);

    bool CanFaceDisturbance(const GameObject* pObj, const PblVector3& vPos);
}

namespace CombatUtil
{
float GetCombatRange(const Controllable* pMe);
}

namespace TeamManager
{

    int GetObjectsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                          int iMax, const GameObject* pIgnore, AI::AIAffil eAffil);

    int GetApproxObjectsAlongLine(const PblVector3& vStart, const PblVector3& vEnd, float fRadius,
                                  GameObject** const ppObjects, int iMax, const GameObject* pIgnore,
                                  AI::AIAffil eAffil);
}

namespace ReserveManager
{

    int GetOpenReservableSlots(const GameObject* pObj, int iTeam, ReserveType eType);

    void Reserve(const GameObject* pObj, const GameObject* pReserver, ReserveType eType);
}

namespace VisionManager
{

    float MaxVisibleDist(const GameObject* pSeer, const GameObject* pTarget);
}

namespace ControllerManager
{

    void BroadcastEvent(AI::EventInfo* pInfo, const PblVector3& vPos, float fRadius,
                        const UnitController* pCtrl, const Team* pTeam, AI::AIAffil eAffil);
}

namespace
{

    enum
    {
        SOLDIER_REPAIR = 2,
        SOLDIER_PILOT = 3
    };

    inline int GetTeam(const GameObject* pObj)
    {
    return pObj->GetTeam();
    }

    inline const Entity* AsEntity(const GameObject* pObj)
    {
        return reinterpret_cast<const Entity*>(pObj);
    }

    inline Entity* AsEntity(GameObject* pObj)
    {
        return reinterpret_cast<Entity*>(pObj);
    }

    inline const CollisionObject* GetCollisionObject(const GameObject* pObj)
    {
        return (const CollisionObject*)pObj;
    }

    inline float GetMaxSpeed(const GameObject* pObj)
    {
        return pObj->GetMaxSpeed();
    }

    inline const Controllable* GetControllable(const GameObject* pObj)
    {
        return pObj->GetControllable();
    }

    void HeardEnemy(GameObject* pObj)
    {
        pObj->HeardEnemy();
    }

    void Charge(GameObject* pObj)
    {
        pObj->Charge();
    }

    int GetSoldierType(const GameObject* pObj)
    {
        return pObj->GetGameObjectClass()->GetSoldierType();
    }

    const Controllable* FirstControllable(const GameObject* pObj)
    {
        const PblList<Controllable>& list =
            pObj->mControllableList;
        return list.GetFirst()->_pObject;
    }

    float GetVehicleBlockTime(const Character* pChr)
    {
        return pChr->mVehicleBlockTime;
    }

    void SetVehicleBlockTime(Character* pChr, float fTime)
    {
        pChr->mVehicleBlockTime = fTime;
    }

    inline AcklayData* GetAcklayData(const Entity* pEntity)
    {
        return ((const EntitySoldier*)pEntity)->mAcklayData;
    }

    inline const AttackHelper& GetAttackHelper(const UnitAgent* pAgent)
    {
        return pAgent->mAttackHelper;
    }
}

PblHash UnitAgent::rttiHashUnitAgent("UnitAgent");

const char UnitAgent::rttiNameUnitAgent[] = "UnitAgent";

MemoryPool UnitAgent::sMemoryPool("UnitAgent", sizeof(UnitAgent));

bool UnitAgent::ShouldQueueCurCmd(const UnitCmdInfo& cmd) const
{
    return true;
}

UnitAgent::UnitAgent(UnitController* pCtrl)
    : mAttackHelper(this)
{
    mCtrl = pCtrl;
    mCheckNearbyUnitsTime = -1.0f;
}

UnitAgent::~UnitAgent()
{
}

void UnitAgent::Kill()
{
    Fsm::Kill();
}

float UnitAgent::GetUpdateRate() const
{
    return 1.0f;
}

void UnitAgent::UpdateState(float dt)
{
    UpdateStatePostVision(dt);
}

void UnitAgent::FaceTargetCommon(ControllableHeight eHeight, bool bFlag, const PblVector3& vTarget)
{
    if (eHeight != HEIGHT_COUNT)
    {
        GetLowLevel().SetHeight(eHeight);
    }

    const AttackHelper& attack = GetAttackHelper(this);
    if (attack.GetVisibleTarget())
    {
        GetLowLevel().SetHeading(attack.GetVisibleTarget());
    }
    else if (attack.HasTarget())
    {
        const PblVector3& vLastSeen = attack.GetLastSeenTargetPos();
        GetLowLevel().SetHeading(PblVector3(vLastSeen.x + 0.0f, vLastSeen.y + 1.6f, vLastSeen.z + 0.0f), 0.0f);
    }
    else if (bFlag)
    {
        GetLowLevel().SetHeading(vTarget, 0.0f);
    }
    else
    {
        GetLowLevel().SetHeadingDefault();
    }
}

void UnitAgent::FaceTarget()
{
    FaceTargetCommon(HEIGHT_COUNT, false, PblVector3(0, 0, 0));
}

void UnitAgent::FaceTarget(ControllableHeight eHeight)
{
    FaceTargetCommon(eHeight, false, PblVector3(0, 0, 0));
}

void UnitAgent::FaceTarget(ControllableHeight eHeight, const PblVector3& vTarget)
{
    FaceTargetCommon(eHeight, true, vTarget);
}

bool UnitAgent::RunForVehicle(const GameObject* pVehicle) const
{
    PblVector3 vVehiclePos = pVehicle->GetMatrix().GetTranslation();
    const GameObject* pMe = GetMe()->GetGameObject();
    GameObject* pObjects[30];
    int iCount = TeamManager::GetApproxObjectsAlongLine(GetMe()->GetMatrix().GetTranslation(), vVehiclePos, 8.0f,
                                                        pObjects, 30, pMe, AI::AFFIL_ENEMY);
    for (int i = 0; i < iCount; ++i)
    {
        if (AIUtil::IsValidEnemy(pMe, pObjects[i]))
        {
            return false;
        }
    }
    return true;
}

bool UnitAgent::AreNearbyUnitsInCombat()
{
    if (GameLoop::GetMissionTime() > mCheckNearbyUnitsTime)
    {
        mCheckNearbyUnitsTime = GameLoop::GetMissionTime();
        mNearbyUnitsInCombat = false;

        GameObject* pMe = GetMe()->GetGameObject();
        if (AsEntity(pMe)->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            GameObject* pObjects[30];
            int iCount = TeamManager::GetObjectsInRange(GetMe()->GetMatrix().GetTranslation(), 7.0f, pObjects, 30,
                                                        pMe, AI::AFFIL_ALLY);
            int iInCombat = 0;
            for (int i = 0; i < iCount && iInCombat < 3; ++i)
            {
                const GameObject* pObj = pObjects[i];
                if (AsEntity(pObj)->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier) &&
                    GetControllable(pObj) && GetControllable(pObj)->mCtrl &&
                    GetControllable(pObj)->mCtrl->IsRtti(UnitController::rttiHashUnitController) &&
                    ((const UnitController*)GetControllable(pObj)->mCtrl)->IsInCombat())
                {
                    ++iInCombat;
                }
            }
            if (iInCombat == 3)
            {
                GetMe()->GetGameObject()->Charge();
                mNearbyUnitsInCombat = true;
            }
        }
    }
    return mNearbyUnitsInCombat;
}

bool UnitAgent::ShouldAgentGetInNearbyVehicle(const GameObject* pVehicle) const
{
    if (!GetMe()->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        return false;
    }
    if (!((const EntitySoldier*)GetMe())->CanEnterVehicle(pVehicle))
    {
        return false;
    }

    int iTeam = GetMe()->mCharacter->mTeamNumber;
    if (ReserveManager::GetOpenReservableSlots(pVehicle, iTeam, RT_BOARD) < 1)
    {
        return false;
    }

    Team* pTeam = Team::sTeams[iTeam];
    if (pTeam && pTeam->GetAIMembersIgnoreVehicles())
    {
        return false;
    }

    if (GameLoop::GetMissionTime() < GetMe()->mCharacter->GetVehicleBlockTime())
    {
        return false;
    }

    if (GetMaxSpeed(pVehicle) > 0.0f)
    {
        return true;
    }

    if (AIUtil::gStayInTurrets)
    {
        int eType = GetMe()->GetGameObject()->GetGameObjectClass()->GetSoldierType();
        if (eType == SOLDIER_REPAIR || eType == SOLDIER_PILOT)
        {
            return false;
        }
        return true;
    }

    if (GetAttackHelper(this).HasTarget())
    {
        return CombatUtil::CanFaceDisturbance(pVehicle, GetAttackHelper(this).GetLastSeenTargetPos());
    }
    return false;
}

void UnitAgent::PlayDamageEventVO(AI::EventInfo* pEvent)
{
    AI::EventInfo_Damaged* pInfo = (AI::EventInfo_Damaged*)pEvent;
    GameObject* pMe = GetMe()->GetGameObject();
    const Character* pOwner = pInfo->mDamageOwner;
    if (pOwner->mTeamPtr->GetAffiliation(GetTeam(pMe)) > 0 && pOwner->GetControllable())
    {
        AI::VOHelper::Play(AI::VOT_FriendlyFire, pMe, 0, pOwner->GetControllable()->GetGameObject(), 0.0f);
    }
}

int UnitAgent::DamagedEventPlayerCentricness(AI::EventInfo* pEvent)
{
    AI::EventInfo_Damaged* pInfo = (AI::EventInfo_Damaged*)pEvent;
    if (pInfo->mType != AI::EVT_Damaged)
    {
        return 0;
    }

    if (!pInfo->mIsPropagated && pInfo->mDamageOwner && pInfo->mDamageOwner->GetControllable())
    {
        const PblVector3& vAttacker = pInfo->mDamageOwner->GetControllable()->GetMatrix().GetTranslation();
        const PblVector3& vMe = GetMe()->GetMatrix().GetTranslation();
        float fDX = vAttacker.x - vMe.x;
        float fDY = vAttacker.y - vMe.y;
        float fDZ = vAttacker.z - vMe.z;
        if (fDY * fDY + fDX * fDX + fDZ * fDZ > 2500.0f)
        {
            AI::EventInfo_Damaged info(*pInfo);
            info.mIsPropagated = true;
            ControllerManager::BroadcastEvent(&info, vMe, 20.0f, mCtrl, 0, AI::AFFIL_ALL);
        }
    }

    if (!pInfo->mDamageOwner || !pInfo->mDamageOwner->GetControllable())
    {
        return 0;
    }
    if (pInfo->mDamageOwner->mPlayerId < 0)
    {
        return 0;
    }

    GameObject* pMe = GetMe()->GetGameObject();
    if (Team::sTeams[GetTeam(pMe)]->GetAffiliation(pInfo->mDamageOwner->mTeamNumber) < 0)
    {
        GameObject* pAttacker = pInfo->mDamageOwner->GetControllable()->GetGameObject();
        mCtrl->mThreatManager.AddThreat(pAttacker);
        mCtrl->ForceSetAttackHelperTarget(pAttacker);
        return 1;
    }
    return 0;
}

int UnitAgent::HandleDamagedEvent(AI::EventInfo* pEvent)
{
    AI::EventInfo_Damaged* pInfo = (AI::EventInfo_Damaged*)pEvent;
    DamagedEventPlayerCentricness(pInfo);
    PlayDamageEventVO(pInfo);

    GameObject* pMe = GetMe()->GetGameObject();
    const Character* pOwner = pInfo->mDamageOwner;
    if (pOwner && pOwner->mTeamPtr->GetAffiliation(GetTeam(pMe)) >= 0)
    {
        return 0;
    }

    if (GetMe()->GetControllableClass() &&
        !GetMe()->GetControllableClass()->DoesCombatInterrupt())
    {
        return 0;
    }

    if (GetMe()->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        PblVector3 vPos = GetMe()->GetMatrix().GetTranslation();
        float fRadius = AIUtil::GetCollisionRadius(GetMe()->GetGameObject());
        if (FlyRegionManager::IsInside(vPos, 15.0f > fRadius ? 15.0f : fRadius))
        {
            return 0;
        }
    }

    if (CombatUtil::HasNoWeapons(GetMe()) || !pOwner || !pOwner->GetControllable())
    {
        return 0;
    }

    const GameObject* pAttacker = pOwner->GetControllable()->GetGameObject();
    PblVector3 vMyPos = GetMe()->GetMatrix().GetTranslation();
    PblVector3 vAttackerPos = pOwner->GetControllable()->GetMatrix().GetTranslation();
    float fRange = VisionManager::MaxVisibleDist(pAttacker, pMe);
    float fDX = vAttackerPos.x - vMyPos.x;
    float fDY = vAttackerPos.y - vMyPos.y;
    float fDZ = vAttackerPos.z - vMyPos.z;
    if (fRange * fRange > fDY * fDY + fDX * fDX + fDZ * fDZ &&
        CombatUtil::EngageInCombat(mCtrl, pAttacker, false))
    {
        pInfo->mNextCmd = UnitCombatInfo(UnitCombatInfo::TURN, vAttackerPos, true);
        if (pMe)
        {
            if (GetMaxSpeed(pMe) == 0.0f && !AIUtil::gStayInTurrets && !CombatUtil::CanFaceDisturbance(pMe, vAttackerPos))
            {
                GetLowLevel().SetExitVehicle(0);
                pInfo->mNextCmd = UnitCmdInfo(CMD_NONE, NULL, PblVector3(0, 0, 0), NULL);
            }
        }
        Controllable* pOwnerControllable = pInfo->mDamageOwner->GetControllable();
        UnitController* pCtrl = mCtrl;
        pCtrl->mThreatManager.AddThreat(pOwnerControllable->GetGameObject());
        return 1;
    }

    if (AIUtil::GetEntityType(AsEntity(GetMe()->GetGameObject())) != AIUtil::ENTITY_SOLDIER)
    {
        return 0;
    }

    bool bAllowRoll = pInfo->mAmountLost > 0.0f;
    PblVector3 vRand = PblRandom::GetGlobalVector3();
    pInfo->mNextCmd = UnitCombatInfo(UnitCombatInfo::FLEE_EVENT,
                                     PblVector3(vRand.x + vMyPos.x, vRand.y + vMyPos.y, vRand.z + vMyPos.z),
                                     bAllowRoll);
    return 1;
}

int UnitAgent::HandleSquadCommandEvent(AI::EventInfo* pInfo)
{
    for (int i = CMD_SC_START; i <= CMD_SC_END; ++i)
    {
        mCtrl->RemoveQueuedCommands(i);
    }

    if (pInfo->mType == AI::EVT_SC_FollowChr || pInfo->mType == AI::EVT_SC_FollowChrLoose)
    {
        const bool bStrict = pInfo->mType == AI::EVT_SC_FollowChr;
        pInfo->mNextCmd = UnitFollowInfo(pInfo->mGameObject, pInfo->mGameObject, bStrict);
        Controllable* pMe = GetMe();
        AI::VOHelper::Play(AI::VOT_SC_FollowResponse, pMe->GetGameObject(), 0, 0,
                           AIUtil::GetRandomFloat(0.5f, 1.2f) + GameLoop::GetMissionTime());
        return 1;
    }

    if (pInfo->mType == AI::EVT_SC_GetIntoVehicle)
    {
        int iVOHandle = -1;
        if (((GameObject*)pInfo->mGameObject)->mControllableList.GetFirst()->_pObject &&
            ((GameObject*)pInfo->mGameObject)->mControllableList.GetFirst()->_pObject->mPlayerId >= 0)
        {
            Controllable* pMe = GetMe();
            GameObject* pVehicle = (GameObject*)pInfo->mGameObject;
            iVOHandle = AI::VOHelper::Play(AI::VOT_SC_GetInResponse, pMe->GetGameObject(), 0, pVehicle,
                                           AIUtil::GetRandomFloat(0.5f, 1.2f) + GameLoop::GetMissionTime());
        }
        pInfo->mNextCmd = UnitBoardInfo(pInfo->mGameObject, iVOHandle);
        return 1;
    }

    if (pInfo->mType == AI::EVT_SC_GetOutOfVehicle)
    {
        pInfo->mNextCmd = UnitUnBoardInfo();
        if (GetMe() && GetMe()->mCharacter)
        {
            GetMe()->mCharacter->SetVehicleBlockTime(GameLoop::GetMissionTime() + 20.0f);
        }
        return 1;
    }

    return 0;
}

int UnitAgent::Handle_Vision_CanSeeEnemy(AI::EventInfo* pInfo)
{
    GameObject* pEnemy = (GameObject*)pInfo->mGameObject;

    if (GetMe()->GetControllableClass() &&
        !GetMe()->GetControllableClass()->DoesCombatInterrupt())
    {
        return AI::EVT_Ignored;
    }

    if (AIUtil::GetEntityType(GetMe()->GetEntity()) == AIUtil::ENTITY_DROIDEKA)
    {
        const PblVector3& vMe = GetMe()->GetMatrix().GetTranslation();
        const PblVector3& vEnemy = pEnemy->GetMatrix().GetTranslation();
        float fDX = vEnemy.x - vMe.x;
        float fDY = vEnemy.y - vMe.y;
        float fDZ = vEnemy.z - vMe.z;
        if (fDY * fDY + fDX * fDX + fDZ * fDZ > 100.0f)
        {
            return 0;
        }
    }

    const UnitController* pCtrl = (const UnitController*)GetMe()->mCtrl;
    if (!CombatUtil::EngageInCombat(pCtrl, pEnemy, false))
    {
        return 0;
    }

    pInfo->mNextCmd = UnitCombatInfo(UnitCombatInfo::ENGAGE, pEnemy);
    return 1;
}

int UnitAgent::Handle_Audible_CanHearEnemy(AI::EventInfo* pInfo)
{
    if (AIUtil::IsVehicle(GetMe()->GetGameObject()))
    {
        return AI::EVT_Ignored;
    }

    if (GetMe()->GetControllableClass() &&
        !GetMe()->GetControllableClass()->DoesCombatInterrupt())
    {
        return AI::EVT_Ignored;
    }

    if (GetMe()->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        PblVector3 vPos = GetMe()->GetMatrix().GetTranslation();
        float fRadius = AIUtil::GetCollisionRadius(GetMe()->GetGameObject());
        if (FlyRegionManager::IsInside(vPos, 15.0f > fRadius ? 15.0f : fRadius))
        {
            return AI::EVT_Ignored;
        }
    }

    if (CombatUtil::HasNoWeapons(GetMe()))
    {
        return AI::EVT_Ignored;
    }

    if (CombatUtil::EngageInCombat(mCtrl, (GameObject*)pInfo->mGameObject, false))
    {
        pInfo->mNextCmd = UnitCombatInfo(UnitCombatInfo::INVESTIGATE, PblHandle<const GameObject>(pInfo->mGameObject));
        GetMe()->GetGameObject()->HeardEnemy();
        return 1;
    }

    PblVector3 vMyPos = GetMe()->GetMatrix().GetTranslation();
    PblVector3 vEnemyPos = (pInfo->mGameObject->GetMatrix()).GetTranslation();
    PblVector3 vDiff(vEnemyPos.x - vMyPos.x, vEnemyPos.y - vMyPos.y, vEnemyPos.z - vMyPos.z);
    float fRange = CombatUtil::GetCombatRange(GetMe());
    if (AIUtil::GetEntityType(GetMe()->GetEntity()) == AIUtil::ENTITY_DROIDEKA)
    {
        fRange *= 0.5f;
    }
    if (fRange * fRange > vDiff.z * vDiff.z + vDiff.x * vDiff.x)
    {
        GameObject* pMe = GetMe()->GetGameObject();
        if (pMe && GetMaxSpeed(pMe) == 0.0f && !AIUtil::gStayInTurrets && !CombatUtil::CanFaceDisturbance(pMe, vEnemyPos))
        {
            GetLowLevel().SetExitVehicle(0);
            return 1;
        }
    }
    return AI::EVT_Ignored;
}

int UnitAgent::EventHandler(AI::EventInfo* pInfo)
{
    switch (pInfo->mType)
    {
    case AI::EVT_EmptyVehicle:
        if (!ShouldAgentGetInNearbyVehicle((GameObject*)pInfo->mGameObject))
        {
            return 0;
        }
        pInfo->mNextCmd = UnitBoardInfo(pInfo->mGameObject, -1);
        ReserveManager::Reserve((GameObject*)pInfo->mGameObject, GetMe()->GetGameObject(), RT_BOARD);
        return 1;

    case AI::EVT_Grenade:
        if (GetMe()->GetControllableClass() &&
            !GetMe()->GetControllableClass()->DoesCombatInterrupt())
        {
            return 0;
        }
        if (AIUtil::GetEntityType(AsEntity(GetMe()->GetGameObject())) != AIUtil::ENTITY_SOLDIER)
        {
            return 0;
        }
        if (GetAcklayData(AsEntity(GetMe()->GetGameObject())->GetEntity()) != 0)
        {
            return AI::EVT_Ignored;
        }
        if (CombatUtil::HasNoWeapons(GetMe()))
        {
            return 0;
        }
        pInfo->mNextCmd = UnitCombatInfo(UnitCombatInfo::FLEE_EVENT, pInfo->mPos, true);
        return 1;

    case AI::EVT_Damaged:
        return HandleDamagedEvent(pInfo);

    case AI::EVT_SC_FollowChr:
    case AI::EVT_SC_FollowChrLoose:
        return HandleSquadCommandEvent(pInfo);

    case AI::EVT_SC_GetIntoVehicle:
    case AI::EVT_SC_GetOutOfVehicle:
        return HandleSquadCommandEvent(pInfo);

    case AI::EVT_Vehicle_WaitForPickUp:
        pInfo->mNextCmd = UnitWaitSecondaryInfo(pInfo->mFloat, false);
        return 1;

    case AI::EVT_Vision_CanSeeEnemy:
        return Handle_Vision_CanSeeEnemy(pInfo);

    case AI::EVT_Audible_CanHearEnemy:
        return Handle_Audible_CanHearEnemy(pInfo);

    case AI::EVT_Path_PathFollowerStuck:
        if (GetMe()->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier) ||
            GetMe()->GetEntity()->IsRtti(EntityDroideka::rttiHashEntityDroideka))
        {
            pInfo->mNextCmd = UnitRandomInfo();
            return 1;
        }
        return 0;

    case AI::EVT_Path_PathResult:
        GetLowLevel().ReceivePathResult((AIPath*)pInfo->mVoidPtr);
        return 1;

    case AI::EVT_Path_DynamicCongraphChange:
        if (!GetMe() || !GetMe()->GetGameObject() || !AIUtil::IsVehicle(GetMe()->GetGameObject()))
        {
            return AI::EVT_Ignored;
        }
        pInfo->mNextCmd = UnitCmdInfo(CMD_WAIT, NULL, PblVector3(0, 0, 0), NULL);
        return 1;

    case AI::EVT_Nav_NavigatorFinished:
        if (mCtrl->mLodState >= AILOD_NORMAL)
        {
            ControllerManager::RequestControllerUpdateASAP(mCtrl);
        }
        return 1;

    case AI::EVQ_GetSkillModifier:
        pInfo->mInt = 0;
        return 0;

    case AI::EVT_EndInvisibility:
        pInfo->mNextCmd = UnitCombatInfo(UnitCombatInfo::TURN,
                                         pInfo->mGameObject->GetPosition(), true);
        return 1;

    case AI::EVT_None:
    case AI::EVT_Path_NextNode:
    case AI::EVT_CTF_FlagPickup:
    case AI::EVT_CTF_FlagDrop:
    case AI::EVT_CTF_FlagKill:
    case AI::EVQ_SC_IsFollowingChr:
    case AI::EVT_SC_StopFollowChr:
        return 0;
    }
    return 0;
}
