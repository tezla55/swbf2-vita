#include <stdlib.h>
#include <string.h>
#include "AmmoCounter.h"

#include "ControllerManager.h"
#include "GameLoop.h"
#include "NetGame.h"
#include "PlayerController.h"
#include "Thread.h"
#include "UnitController.h"
#include "AIUtil.h"
#include "AIVisRegion.h"
#include "Adrenaline.h"
#include "Character.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "Entity.h"
#include "GameObject.h"
#include "Team.h"
#include "PathManager.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "AIDifficulty.h"
#include "FlagItem.h"
#include "PlayerProfile.h"
#include "SpaceAssault.h"
#include "SpawnManager.h"
#include "CameraManager.h"
#include "EntityCarrier.h"
#include "EntitySoldier.h"
#include "WeaponCannonInstance.h"
#include "Damageable.h"
#include "Ordnance.h"
#include "CombatUtil.h"
#include "VOHelper.h"

namespace ControllerManager
{

PblList<PlayerController>* sPlayerCtrls;

PblOrderedList<UnitController, float>* sAICtrls;

int sFrameCount;

float sPeriodicUpdateTime;

int sHostFrameCount;

float sHostPeriodicUpdateTime;

int sClientFrameCount;

float sClientPeriodicUpdateTime;
}

namespace ControllerManager
{

    extern const int UPDATES_PER_SECOND = 2;
}

PblList<PlayerController>* sHostPlayerCtrls;

PblOrderedList<UnitController, float>* sHostAICtrls;

PblList<PlayerController>* sClientPlayerCtrls;

PblOrderedList<UnitController, float>* sClientAICtrls;

void ControllerManager::EnterClient()
{
    sPlayerCtrls = sClientPlayerCtrls;
    sAICtrls = sClientAICtrls;
    sHostPeriodicUpdateTime = sPeriodicUpdateTime;
    sHostFrameCount = sFrameCount;
    sFrameCount = sClientFrameCount;
    sPeriodicUpdateTime = sClientPeriodicUpdateTime;
}

void ControllerManager::LeaveClient()
{
    sPlayerCtrls = sHostPlayerCtrls;
    sAICtrls = sHostAICtrls;
    sClientPeriodicUpdateTime = sPeriodicUpdateTime;
    sClientFrameCount = sFrameCount;
    sFrameCount = sHostFrameCount;
    sPeriodicUpdateTime = sHostPeriodicUpdateTime;
}

void ControllerManager::Init()
{
    sPlayerCtrls = new PblList<PlayerController>;
    sAICtrls = new PblOrderedList<UnitController, float>;
    sFrameCount = 0;
    sPeriodicUpdateTime = 0.0f;
    sHostPlayerCtrls = sPlayerCtrls;
    sHostAICtrls = sAICtrls;
    EnterClient();

    sPlayerCtrls = new PblList<PlayerController>;
    sAICtrls = new PblOrderedList<UnitController, float>;
    sClientPlayerCtrls = sPlayerCtrls;
    sClientAICtrls = sAICtrls;
    LeaveClient();
}

void ControllerManager::Reset()
{
    sPlayerCtrls = 0;
    sAICtrls = 0;
}

void ControllerManager::AddController(Controller* pCtrl)
{
    if (pCtrl->IsRtti(PlayerController::rttiHashPlayerController))
    {
        PlayerController* pPlayer = (PlayerController*)pCtrl;
        sPlayerCtrls->AddLast(pPlayer->GetManagerNode(), pPlayer);
    }
    else if (pCtrl->IsRtti(UnitController::rttiHashUnitController))
    {
        UnitController* pUnit = (UnitController*)pCtrl;
        sAICtrls->Add(pUnit->GetManagerNode(), pUnit, 0.0f);
    }
}

void ControllerManager::RemoveController(Controller* pCtrl)
{
    if (pCtrl->IsRtti(PlayerController::rttiHashPlayerController))
    {
        PlayerController* pPlayer = (PlayerController*)pCtrl;
        sPlayerCtrls->Remove(pPlayer->GetManagerNode());
    }
    else if (pCtrl->IsRtti(UnitController::rttiHashUnitController))
    {
        sAICtrls->Remove(((UnitController*)pCtrl)->GetManagerNode());
    }
}

void ControllerManager::RequestControllerUpdateASAP(UnitController* pCtrl)
{
    const float fScheduledTime = pCtrl->mNextUpdateTime;
    const float fSoon = GameLoop::GetMissionTime() + 0.0001f;
    pCtrl->mNextUpdateTime = (fSoon > fScheduledTime) ? fScheduledTime : fSoon;

    PblOrderedList<UnitController, float>::Node* pNode = pCtrl->GetManagerNode();
    sAICtrls->Remove(pNode);
    sAICtrls->Add(pNode, pCtrl, pCtrl->mNextUpdateTime);
}

void ControllerManager::BroadcastEvent(AI::EventInfo* pInfo, int iMaxCount)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }

    PblOrderedList<UnitController, float>::Itor it(*sAICtrls);
    while (UnitController* pCtrl = it)
    {
        ++it;
        if (pCtrl->SendEvent(pInfo) == 1 && --iMaxCount <= 0)
        {
            break;
        }
    }
}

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
}

namespace VehicleManager
{

void Update();
}

namespace TeamManager
{

int GetObjectsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                      int iMax, const GameObject* pIgnore, AI::AIAffil eAffil);
}

namespace AI
{
namespace VOHelper
{
void Update();
}
}
namespace AIDifficulty
{
void UpdateAutoBalance();
}
namespace VisionManager
{
bool RayTests(int i);
}

namespace ControllerManager
{
int GetPlayersInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                      int iMax, const Team* pTeam, AI::AIAffil eAffil);
int GetAIInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                 int iMax, const Team* pTeam, AI::AIAffil eAffil);
int GetUnitsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                    int iMax, const Team* pTeam, AI::AIAffil eAffil);
void BroadcastEvent(AI::EventInfo* pInfo, const PblVector3& vPos, float fRadius,
                    const UnitController* pSender, const Team* pTeam, AI::AIAffil eAffil);

template <class T> void UpdateControllerAudibles(T* pCtrl);
}

namespace AudibleManager
{
void UpdateAudience(Controller* pController);
}

namespace ControllerManager
{

static void sUpdateFriendlyFire()
{
    if (sPlayerCtrls->GetCount() > 8)
    {
        return;
    }

    for (PblOrderedList<UnitController, float>::Itor it(*sAICtrls); it; ++it)
    {
        it->ResetFriendlyList();
    }

    for (PblList<PlayerController>::Itor it(*sPlayerCtrls); (PlayerController*)it; ++it)
    {
        Controllable* pOwner = it->mOwner;
        if (!pOwner || !pOwner->GetGameObject())
        {
            continue;
        }

        GameObject* pPlayer = it->mOwner->GetGameObject();
        GameObject* apObjects[20];
        int iCount = TeamManager::GetObjectsInRange(
            pPlayer->GetMatrix().GetTranslation(),
            50.0f, apObjects, 20, pPlayer, AI::AFFIL_ALLYNEUTRAL);
        for (int i = 0; i < iCount; ++i)
        {
            GameObject* pObject = apObjects[i];
            if (!pObject->GetControllable() || !pObject->GetControllable()->mCtrl ||
                !pObject->GetControllable()->mCtrl->IsRtti(UnitController::rttiHashUnitController))
            {
                continue;
            }

            for (PblList<Controllable>::Itor itC(pObject->GetControllableList()); (Controllable*)itC; ++itC)
            {
                if (itC->mCtrl && itC->mCtrl->IsRtti(UnitController::rttiHashUnitController))
                {
                    ((UnitController*)itC->mCtrl)->AddFriendlyFire(pPlayer);
                }
            }
        }
    }
}
}

void ControllerManager::UpdatePilotSelf()
{
    for (PblOrderedList<UnitController, float>::Itor it(*sAICtrls); it; ++it)
    {
        Controllable* pOwner = it->mOwner;
        if (!pOwner)
        {
            continue;
        }
        if (!pOwner->IsSelfPilotable() || pOwner->GetPilot())
        {
            continue;
        }
        if (pOwner->mCharacter || it->GetCurCmdType() || it->IsNewCommand())
        {
            continue;
        }

        UnitCmdInfo cmd(CMD_DEATHMATCH, NULL, PblVector3(0.0f, 0.0f, 0.0f), NULL);
        it->QueueCommand(cmd);
    }
}

void ControllerManager::UpdateCrowd(Controller* pCtrl)
{
    if (GameLoop::GetMissionTime() < pCtrl->mCrowdTestTimer + 1.0f)
    {
        return;
    }

    Controllable* pOwner = pCtrl->mOwner;
    pCtrl->mCrowdEnemies = 0;
    pCtrl->mCrowdAllies = 0;
    if (!pOwner || !pOwner->GetGameObject())
    {
        return;
    }

    const Team* pTeam = Team::sTeams[pOwner->GetGameObject()->GetTeam()];
    const PblVector3& vPos = pOwner->GetMatrix().GetTranslation();

    for (PblList<PlayerController>::Itor it(*sPlayerCtrls); it; ++it)
    {
        Controllable* pOtherOwner = it->mOwner;
        if (it == pCtrl || !pOtherOwner || !pOtherOwner->GetGameObject() ||
            !pOtherOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            continue;
        }
        if (SquaredLength(pOtherOwner->GetMatrix().GetTranslation() - vPos) < 81.0f)
        {
            if (pTeam->GetAffiliation(pOtherOwner->GetGameObject()->GetTeam()) < 0)
            {
                ++pCtrl->mCrowdEnemies;
            }
            else
            {
                ++pCtrl->mCrowdAllies;
            }
        }
    }

    for (PblOrderedList<UnitController, float>::Itor it(*sAICtrls); it; ++it)
    {
        Controllable* pOtherOwner = it->mOwner;
        if (it == pCtrl || !pOtherOwner || !pOtherOwner->GetGameObject() ||
            !pOtherOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            continue;
        }
        if (SquaredLength(pOtherOwner->GetMatrix().GetTranslation() - vPos) < 81.0f)
        {
            if (pTeam->GetAffiliation(pOtherOwner->GetGameObject()->GetTeam()) < 0)
            {
                ++pCtrl->mCrowdEnemies;
            }
            else
            {
                ++pCtrl->mCrowdAllies;
            }
        }
    }
}

namespace AIDifficulty
{
float SpaceAssault_GetFlyerKillForPlayerTeam();
}
namespace AIDifficulty
{
float SpaceAssault_GetCritSysKillForPlayerTeam();
}

void ControllerManager::DoPeriodicUpdate(float fDeltaTime)
{
    UpdatePilotSelf();
    for (PblList<PlayerController>::Itor it(*sPlayerCtrls); it; ++it)
    {
        UpdateControllerAudibles<PlayerController>(it);
        it->UpdateFreeSpace();
        UpdateCrowd(it);
        Controllable* pOwner = it->mOwner;
        Character* pCharacter = pOwner->mCharacter;
        pCharacter->mAdrenaline.Update(fDeltaTime, pOwner->GetGameObject());
    }
    sUpdateFriendlyFire();
    AIDifficulty::UpdateAutoBalance();
}

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" void R0AiTraceUnit(void* pUnit, const void* pHuman, float dist, float now);
extern "C" void R0AiTraceReset(void);
static void R0AiTrace(float fTime)
{
    static float s_next = 0.0f;
    if (fTime + 1.0f < s_next) { s_next = 0.0f; R0AiTraceReset(); }
    if (fTime < s_next) return;
    s_next = fTime + 0.5f;
    for (PblList<PlayerController>::Itor p(*ControllerManager::sPlayerCtrls); (PlayerController*)p; ++p)
    {
        Controllable* pHim = p->mOwner;
        if (!pHim || !pHim->GetGameObject() || !pHim->GetGameObject()->IsAlive()) continue;
        for (PblOrderedList<UnitController, float>::Itor it(*ControllerManager::sAICtrls); UnitController* pCtrl = it; ++it)
        {
            Controllable* pMe = pCtrl->mOwner;
            if (!pMe || !pMe->GetGameObject() || pMe->GetWeaponCount() < 1) continue;
            const float d2 = SquaredLength(pHim->GetMatrix().GetTranslation() - pMe->GetMatrix().GetTranslation());
            if (d2 > 400.0f || !pMe->GetGameObject()->IsMyEnemy(pHim->GetGameObject())) continue;
            R0AiTraceUnit(pCtrl, pHim->GetGameObject(), PblMath::Sqrt(d2), fTime);
        }
    }
}
static void R0AiCount(float fTime)
{
    R0AiTrace(fTime);
    static float s_last = 0.0f;
    if (fTime < s_last) s_last = 0.0f;
    if (fTime - s_last < 10.0f) return;
    s_last = fTime;
    int c[8][9];
    memset(c, 0, sizeof(c));
    for (PblOrderedList<UnitController, float>::Itor it(*ControllerManager::sAICtrls); UnitController* pCtrl = it; ++it)
    {
        Controllable* pMe = pCtrl->mOwner;
        if (!pMe || !pMe->GetGameObject()) continue;
        const int iTeam = pMe->GetGameObject()->GetTeam();
        if (iTeam < 0 || iTeam > 7) continue;
        int* n = c[iTeam];
        ++n[0];
        const GameObject* pSee = pCtrl->mThreatManager.GetVisibleObject();
        const bool bPlr = pSee && pSee->GetControllable() && pSee->GetControllable()->GetPlayerId() >= 0;
        bool bAny = false;
        for (int i = 0; i < pMe->GetWeaponCount(); ++i)
            if (pMe->GetWeaponPtr(i) && pMe->GetWeaponPtr(i)->m_pAmmoCounter->GetNumRounds() > 0) bAny = true;
        const bool bDry = pMe->GetWeaponCount() > 0 && !bAny;
        const bool bFire = pMe->mControlFire[0].IsDown() || pMe->mControlFire[1].IsDown();
        if (pSee) ++n[1];
        if (bPlr) ++n[2];
        if (bDry) ++n[3];
        if (bDry && pSee) ++n[4];
        if (bFire) ++n[5];
        for (PblList<PlayerController>::Itor p(*ControllerManager::sPlayerCtrls); (PlayerController*)p; ++p)
        {
            Controllable* pHim = p->mOwner;
            if (!pHim || !pHim->GetGameObject() || !pMe->GetGameObject()->IsMyEnemy(pHim->GetGameObject())) continue;
            if (SquaredLength(pHim->GetMatrix().GetTranslation() - pMe->GetMatrix().GetTranslation()) > 1600.0f) continue;
            ++n[6];
            if (bDry) ++n[7];
            if (bFire) ++n[8];
            break;
        }
    }
    for (int t = 0; t < 8; ++t)
        if (c[t][0])
            Stage4Log("R0AI t=%.0f team=%d units=%d seen=%d plr=%d dry=%d dryT=%d fire=%d near=%d nearDry=%d nearFire=%d", fTime, t,
                      c[t][0], c[t][1], c[t][2], c[t][3], c[t][4], c[t][5], c[t][6], c[t][7], c[t][8]);
}

void ControllerManager::Update(float fDeltaTime)
{
    for (PblList<PlayerController>::Itor it(*sPlayerCtrls); PlayerController* pCtrl = it; )
    {
        ++it;
        pCtrl->Update(fDeltaTime);
    }

    AI::VOHelper::Update();

    if (++sFrameCount > 15)
    {
        sFrameCount = 1;
        float fTime = GameLoop::GetMissionTime();
        DoPeriodicUpdate(fTime - sPeriodicUpdateTime);
        sPeriodicUpdateTime = fTime;
    }

    VehicleManager::Update();
    AIVisRegionManager::UpdateNextRegion();

    int iMaxUpdates = AIUtil::IsUberMode() ? 100 : 10;
    float fTime = GameLoop::GetMissionTime();
    for (int i = 0; i < iMaxUpdates; ++i)
    {
        UnitController* pCtrl = sAICtrls->Begin();
        if (!pCtrl || pCtrl->GetUpdateTime() > fTime)
        {
            break;
        }
        pCtrl->UpdateHighLevel();
        UpdateCrowd(pCtrl);
        PblOrderedList<UnitController, float>::Node* pNode = pCtrl->GetManagerNode();
        sAICtrls->Remove(pNode);
        sAICtrls->Add(pNode, pCtrl, pCtrl->mNextUpdateTime);
    }

    for (PblOrderedList<UnitController, float>::Itor it(*sAICtrls); UnitController* pCtrl = it; )
    {
        ++it;
        pCtrl->UpdateLowLevel(fDeltaTime);
    }

    int iScale = 1;
    if (!PathManager::IsDone())
    {
        if (AIUtil::IsUberMode())
        {
            PathManager::Update(10.0f);
        }
        else
        {
            PathManager::Update(1.0f);
        }
    }
    else
    {
        iScale = 2;
    }
    if (!VisionManager::RayTests((AIUtil::IsUberMode() ? 50 : 10) * iScale))
    {
        PathManager::Update(1.0f);
    }
    R0AiCount(fTime);
}

void ControllerManager::LogVODeath(int iVictimTeam, int iKillerTeam, const PblVector3& vPos)
{
    for (PblList<PlayerController>::Itor it(*sPlayerCtrls); (PlayerController*)it; ++it)
    {
        PlayerController* pPlayer = it;
        Controllable* pOwner = pPlayer->mOwner;
        if (pOwner && SquaredLength(vPos - pOwner->GetMatrix().GetTranslation()) < 625.0f)
        {
            pPlayer->LogVODeath(iVictimTeam, iKillerTeam);
        }
    }
}

int ControllerManager::GetPlayersInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                                         int iMax, const Team* pTeam, AI::AIAffil eAffil)
{
    if (iMax <= 0)
    {
        return 0;
    }

    float fRadiusSq = fRadius * fRadius;
    int iCount = 0;
    for (PblList<PlayerController>::Itor it(*sPlayerCtrls); (PlayerController*)it; ++it)
    {
        Controllable* pOwner = it->mOwner;
        if (!pOwner)
        {
            continue;
        }
        GameObject* pObject = pOwner->GetGameObject();
        if (!pObject)
        {
            continue;
        }
        int iAffil = pTeam ? pTeam->GetAffiliation(pObject->GetPerceivedTeam()) : 0;
        if (!(eAffil & (1 << (iAffil + 1))))
        {
            continue;
        }
        const PblVector3& vObject = pObject->GetPosition();
        if (SquaredLength(vPos - vObject) < fRadiusSq)
        {
            ppObjects[iCount++] = pObject;
            if (iCount >= iMax)
            {
                break;
            }
        }
    }
    return iCount;
}

int ControllerManager::GetAIInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                                    int iMax, const Team* pTeam, AI::AIAffil eAffil)
{
    if (iMax <= 0)
    {
        return 0;
    }

    float fRadiusSq = fRadius * fRadius;
    int iCount = 0;
    for (PblOrderedList<UnitController, float>::Itor it(*sAICtrls); it; ++it)
    {
        Controllable* pOwner = it->mOwner;
        if (!pOwner)
        {
            continue;
        }
        GameObject* pObject = pOwner->GetGameObject();
        if (!pObject)
        {
            continue;
        }
        int iAffil = pTeam ? pTeam->GetAffiliation(pObject->GetPerceivedTeam()) : 0;
        if (!(eAffil & (1 << (iAffil + 1))))
        {
            continue;
        }
        const PblVector3& vObject = pObject->GetPosition();
        if (SquaredLength(vPos - vObject) < fRadiusSq)
        {
            ppObjects[iCount++] = pObject;
            if (iCount >= iMax)
            {
                break;
            }
        }
    }
    return iCount;
}

int ControllerManager::GetUnitsInRange(const PblVector3& vPos, float fRadius, GameObject** const ppObjects,
                                       int iMax, const Team* pTeam, AI::AIAffil eAffil)
{
    int iPlayers = GetPlayersInRange(vPos, fRadius, ppObjects, iMax, pTeam, eAffil);
    return iPlayers + GetAIInRange(vPos, fRadius, ppObjects + iPlayers, iMax - iPlayers, pTeam, eAffil);
}

void ControllerManager::BroadcastEvent(AI::EventInfo* pInfo, const PblVector3& vPos, float fRadius,
                                      const UnitController* pSender, const Team* pTeam, AI::AIAffil eAffil)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }

    float fRadiusSq = fRadius * fRadius;
    PblOrderedList<UnitController, float>::Itor it(*sAICtrls);
    while (UnitController* pCtrl = it)
    {
        ++it;
        if (!pCtrl->mOwner || !pCtrl->mOwner->GetGameObject())
        {
            continue;
        }
        GameObject* pObject = pCtrl->mOwner->GetGameObject();
        if (pTeam && !(eAffil & (1 << (pTeam->GetAffiliation(pObject->GetTeam()) + 1))))
        {
            continue;
        }
        if (!pCtrl->mOwner || pCtrl == pSender)
        {
            continue;
        }
        if (SquaredLength(pCtrl->mOwner->GetMatrix().GetTranslation() - vPos) < fRadiusSq)
        {
            pCtrl->SendEvent(pInfo);
        }
    }
}

template void PblOrderedList<UnitController, float>::Add(PblOrderedList<UnitController, float>::Node*, UnitController*, float);

namespace ControllerManager
{
template <class T> void UpdateControllerAudibles(T* pCtrl)
{
    AudibleManager::UpdateAudience(pCtrl);
}

template void UpdateControllerAudibles<PlayerController>(PlayerController* pCtrl);
}
