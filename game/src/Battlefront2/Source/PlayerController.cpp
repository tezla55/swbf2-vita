#include "stage4_prof.h"
#include "PebbleFL/Common/PblMath.h"
#include <d3dx9math.h>
#include "PlayerController.h"
#include "AIUtil.h"
#include "Character.h"
#include "CollisionManager.h"
#include "CollisionObject.h"
#include "Controllable.h"
#include "Entity.h"
#include "EntityDroideka.h"
#include "MountedTurret.h"
#include "EntityBuildingArmed.h"
#include "EntityTrap.h"
#include "EntityItem.h"
#include "EntityMine.h"
#include "EntityCarrier.h"
#include "EntitySoldier.h"
#include "FLInputManager.h"
#include "FLJoystick.h"
#include "GameModel.h"
#include "GameObject.h"
#include "HUDElementMap.h"
#include "NetComm.h"
#include "NetGame.h"
#include "PauseMenu.h"
#include "ToolTips.h"
#include "Weapon.h"
#include "WeaponCannonInstance.h"
#include "RedEngineFL/Graphics/RedModel.h"
#include "Aimer.h"
#include "CollisionModel.h"
#include "EntityGeometry.h"
#include "EventInfo.h"
#include "GameLoop.h"
#include "Team.h"
#include "UnitController.h"
#include "VOHelper.h"

#include <float.h>
#include <math.h>

namespace PopupText
{

    enum PopupType { DISABLED = 0, HINT = 1, OBJECTIVE = 2, SELECTION = 3, MAX_POPUP_TYPES = 4 };
    bool IsEnabled();
    void ShowPopup(PopupType eType, unsigned int uID);
    void SetPreventJump(bool bPrevent);
    bool GetPreventJump();
}

void ClearFireTriggerBlock();
bool IsFireTriggerBlocked();
namespace ObjectiveManager
{
unsigned int GetCurrentPopupText();
}
void RecordRecentPlayerObject(int iPlayer, const GameObject* pObject);

extern int gSpawnInvicibility;

extern bool netHeroesEnabled;
extern bool netHeroUnlocked[3];
extern int netHeroNextPlayerID[3];
extern int netHeroPlayerID[3];
extern bool netIsLocalTurn;

static const PblMatrix& GetObjectMatrix(const GameObject* pObject)
{
    return ((const CollisionObject*)pObject)->GetMatrix();
}

static float GetInvisibility(const GameObject* pObject)
{
    return (float)((const EntitySoldier*)pObject)->GetInvisibilityAlpha() * (1.0f / 255.0f);
}

PblHash PlayerController::rttiHashPlayerController("PlayerController");

const char PlayerController::rttiNamePlayerController[] = "PlayerController";

MemoryPool PlayerController::sMemoryPool("PlayerController", sizeof(PlayerController));

PlayerController* PlayerControllerPtr(Controller* pCtrl)
{
    if (pCtrl && pCtrl->IsRtti(PlayerController::rttiHashPlayerController))
    {
        return (PlayerController*)pCtrl;
    }
    return 0;
}

const PlayerController* PlayerControllerPtr(const Controller* pCtrl)
{
    if (pCtrl && pCtrl->IsRtti(PlayerController::rttiHashPlayerController))
    {
        return (const PlayerController*)pCtrl;
    }
    return 0;
}

PlayerController* PlayerControllerPtr(Controllable* pControllable)
{
    if (pControllable)
    {
        Controller* pCtrl = pControllable->mCtrl;
        if (pCtrl && pCtrl->IsRtti(PlayerController::rttiHashPlayerController))
        {
            return (PlayerController*)pControllable->mCtrl;
        }
    }
    return 0;
}

const PlayerController* PlayerControllerPtr(const Controllable* pControllable)
{
    return pControllable ? PlayerControllerPtr((const Controller*)pControllable->mCtrl) : 0;
}

PlayerController::PlayerController(Controllable* pOwner)
    : Controller(pOwner)
{
    mJoystick = NetGame::GetJoystick(pOwner->mPlayerId);
    mLanding = false;
    mMouseTurnBuildup = 0.0f;
    mAutoAimScale = 0.0f;
    mNextCritHitTime = 0.0f;
    if (pOwner->mPlayerId >= 0)
    {
        mIsFireButtonDebounced = false;
        mUseButtonDebounced = false;
    }
    else
    {
        mIsFireButtonDebounced = true;
        mUseButtonDebounced = true;
    }
    for (int i = 0; i < 4; ++i)
    {
        mEnemyDeaths[i] = -1000.0f;
        mAllyDeaths[i] = -1000.0f;
        mTeamKills[i] = -1000.0f;
    }
    mAutoFollowTime = 0.0f;
}

float PlayerController::GetMouseBuildup()
{
    return mMouseTurnBuildup;
}

extern "C" unsigned R0FrameNo(void);
extern "C" void Stage4Log(const char* fmt, ...);
extern "C" int R0VitaAimOn(void);
namespace
{
const char* R0CtlKey(int a, unsigned m)
{
    switch (a)
    {
    case 0:  return m == 3 ? "ifs.controls.LightsaberAttack" : m == 4 ? "ifs.controls.Attack" : "ifs.controls.primaryfire";
    case 1:  return m != 3 ? "ifs.controls.secondaryfire" : "ifs.controls.LightsaberBlock";
    case 2:  return m == 0 ? "ifs.controls.sprint" : (m == 3 ? "ifs.controls.JediSprint" : "ifs.controls.boost");
    case 3:  return m == 2 ? "ifs.controls.General.Land_Takeoff" : m == 3 ? "ifs.controls.ForceJump" : "ifs.controls.Jump";
    case 4:  return m == 1 ? "ifs.controls.DroidekaDeploy" : m == 2 ? "ifs.controls.trick" : "ifs.controls.Crouch";
    case 5:  return m == 2 ? "ifs.controls.RollLock" : "ifs.controls.zoom";
    case 6:  return m == 1 ? "ifs.controls.DroidekaView" : "ifs.controls.view";
    case 7:  return m != 3 ? "ifs.controls.Reload" : "ifs.controls.UseForcePower";
    case 8:  return m == 1 ? "ifs.controls.ExitVehicle" : m == 2 ? "ifs.controls.ExitStarfighter"
                  : m == 4 ? "ifs.controls.ExitTurret" : "ifs.controls.General.Enter";
    case 9:  return "ifs.controls.squadcom";
    case 12: return "ifs.controls.locktarget";
    case 13: return (m > 0 && (m <= 2 || m == 4)) ? "ifs.controls.NextPosition" : "ifs.controls.PrimaryNext";
    case 14: return (m > 0 && (m <= 2 || m == 4)) ? "ifs.controls.PrevPosition" : "ifs.controls.PrimaryPrev";
    case 15: return m != 3 ? "ifs.controls.SecondaryNext" : "ifs.controls.SwitchForcePower";
    case 16: return "ifs.controls.SecondaryPrev";
    case 28: return "ifs.controls.map";
    }
    return "?";
}
void R0CtlEdge(ProcessedInputs* j, unsigned& prev)
{
    unsigned now = 0;
    if (j->IsPrimaryFireButtonDown())             now |= 1u << 0;
    if (j->IsSecondaryFireButtonDown())           now |= 1u << 1;
    if (j->IsSprintButtonDown())                  now |= 1u << 2;
    if (j->IsJumpButtonDown())                    now |= 1u << 3;
    if (j->IsCrouchButtonDown())                  now |= 1u << 4;
    if (j->IsZoomButtonDown())                    now |= 1u << 5;
    if (j->IsViewButtonDown())                    now |= 1u << 6;
    if (j->IsReloadButtonDown())                  now |= 1u << 7;
    if (j->IsUseButtonPressed())                  now |= 1u << 8;
    if (j->IsSquadCommandButtonDown())            now |= 1u << 9;
    if (j->IsLockTargetButtonPressed())           now |= 1u << 12;
    if (j->IsPrimarySwitchButtonPressed() > 0.5f) now |= 1u << 13;
    if (j->IsPrimarySwitchButtonPressed() < -0.5f) now |= 1u << 14;
    if (j->IsSecondarySwitchButtonPressed() > 0.5f) now |= 1u << 15;
    if (j->IsSecondarySwitchButtonPressed() < -0.5f) now |= 1u << 16;
    if (j->GetDigital(ePROCESSEDINPUT_Map))       now |= 1u << 28;
    const unsigned rise = now & ~prev;
    prev = now;
    RawControllerInputs* raw = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    const unsigned m = raw ? raw->GetInputMode() : 255u;
    if (rise)
    {
        for (int a = 0; a <= 16; ++a)
            if (rise & (1u << a))
                Stage4Log("R0CTRL f=%u mode=%u action=%d key=\"%s\"", R0FrameNo(), m, a, R0CtlKey(a, m));
        if (rise & (1u << 28))
            Stage4Log("R0CTRL f=%u mode=%u action=28 key=\"%s\"", R0FrameNo(), m, R0CtlKey(28, m));
    }

    static unsigned s_axisTick = 0;
    const float st = j->GetStrafeAxis(), mv = j->GetMoveAxis();
    const float tu = j->GetTurnAxis(), pi = j->GetPitchAxis();
    if ((st != 0.0f || mv != 0.0f || tu != 0.0f || pi != 0.0f) && (s_axisTick++ % 6 == 0))
        Stage4Log("R0CTRLAXIS f=%u mode=%u strafe=%.3f move=%.3f turn=%.3f pitch=%.3f",
                  R0FrameNo(), m, st, mv, tu, pi);
}
}

#include "LockOnManager.h"
#include "PlayerProfile.h"
extern "C" int g_r0SimFast;
extern "C" int R0AssistTest(void);

static void R0PS2AimAssist(Controllable* pOwner, float dt, float& rfTimer, float& rfTurn, float& rfPitch)
{
    const int iChannel = pOwner->GetActiveWeaponChannel();
    const int iIndex = pOwner->GetWeaponIndex(iChannel);
    Weapon* pWeapon = iIndex >= 0 ? pOwner->GetWeaponPtr(iIndex) : 0;
    const GameObject* pTarget = pWeapon ? (const GameObject*)pWeapon->mTarget : 0;
    if (!pTarget || pOwner->mPlayerId < 0 || NetGame::IsEnabled()) return;
    const int iPlayer = NetGame::GetJoystickIndex(pOwner->mPlayerId);
    if (iPlayer < 0) return;
    const PblVector3 vStart = pOwner->mTargetInfo.mAimStart;
    const PblVector3 vBody = ((const CollisionObject*)pTarget)->GetMatrix().GetTranslation() - vStart;
    if (Length(vBody) >= 50.0f) return;

    const Entity* pEntity = pOwner->GetEntity();
    PlayerProfile::tProfile* pProfile = 0;
    if (pEntity->IsRtti(EntitySoldier::rttiHashEntitySoldier) || pEntity->IsRtti(EntityDroideka::rttiHashEntityDroideka) ||
        pEntity->IsRtti(MountedTurret::rttiHashMountedTurret))
    {
        pProfile = PlayerProfile::GetProfile(iPlayer);
    }

    float fSlow = 1.0f;
    if (pProfile && pProfile->mGameOptions.mbStickyReticule)
    {
        fSlow = 0.5f;
    }
    else
    {
        const LockOnManager* pLock = LockOnManager::GetByPlayerIndex(iPlayer);
        if (pLock && pLock->GetLockedTarget() == pTarget) fSlow = 0.65f;
    }
    rfTurn *= fSlow;
    rfPitch *= fSlow;

    if (!pProfile || !pProfile->mGameOptions.mbAimAssist) return;
    if (pOwner->mControlFire[iChannel].IsDown()) rfTimer = 1.0f;
    const float fWeight = 1.0f - fabsf(rfTurn);
    if (fWeight <= 0.0f || rfTimer <= 0.0f) return;

    float fRate = pOwner->GetAimTurnRate();
    if (pOwner->mTargetInfo.mIsAiming) fRate /= pWeapon->mZoomTurnScale;
    const PblVector3 vFwd = Normalize(pOwner->mEyeDir);
    const PblVector3 vUp = pOwner->GetMatrix().GetYAxis();
    const PblVector3 vLeft = Normalize(PblVector3(vUp.y * vFwd.z - vUp.z * vFwd.y, vUp.z * vFwd.x - vUp.x * vFwd.z,
                                                  vUp.x * vFwd.y - vUp.y * vFwd.x));
    float fPull = fWeight * rfTimer * 0.75f;
    const CollisionObject* pHit = pTarget->GetCollisionObject();
    const PblVector3 vCenter = pHit->GetCollisionCenter() - vStart;
    const float fDist = vCenter.x * vFwd.x + vCenter.y * vFwd.y + vCenter.z * vFwd.z;
    const float fRadii = pHit->GetCollisionRadius() + pOwner->GetGameObject()->GetCollisionObject()->GetCollisionRadius();
    const float fRange = pWeapon->mClass->mLockOnRange;
    if (fRadii < fDist && fRadii < fRange)
    {
        fPull *= Clamp(1.0f - (fDist - fRadii) / (fRange - fRadii), 0.0f, 1.0f);
    }
    if (fPull > 0.0f)
    {
        const PblVector3 vPoint = pTarget->GetTargetPoint(vStart, vFwd, pWeapon->mTargetBodyID);
        PblVector3 vLead;
        const Aimer* pAimer = pWeapon->mAimer;
        if (pAimer && pAimer->GetLeadPos(vPoint, pTarget->GetVelocity(), &vLead))
        {
            const PblVector3 vDir = Normalize(vLead - vStart);
            const float fSide = vDir.x * vLeft.x + vDir.y * vLeft.y + vDir.z * vLeft.z;
            const float fBefore = rfTurn;
            rfTurn -= fPull * Clamp(fSide / (fRate * dt), -1.0f, 1.0f);
            static unsigned s_n = 0;
            if (s_n++ % 30 == 0)
                Stage4Log("AIMASSIST f=%u dist=%.1f side=%.4f pull=%.3f turn %.3f -> %.3f slow=%.2f timer=%.2f",
                          R0FrameNo(), fDist, fSide, fPull, fBefore, rfTurn, fSlow, rfTimer);
        }
    }
    rfTimer -= dt * 4.0f;
}

static void R0AssistTestSteer(Controllable* pOwner, float& rfTurn, float& rfPitch, bool& rbSkip)
{
    const int iMode = R0AssistTest();
    rbSkip = iMode == 2;
    if (!iMode || pOwner->mPlayerId < 0 || NetGame::GetJoystickIndex(pOwner->mPlayerId) < 0) return;
    GameObject* pMe = pOwner->GetGameObject();
    const PblVector3 vStart = pOwner->mTargetInfo.mAimStart;
    GameObject* apObjects[300];
    const int iCount = CollisionManager::GetObjectsInRange(vStart, 40.0f, apObjects, 300, pMe, 0x3b);
    static const GameObject* s_pPick;
    static unsigned s_n;
    const unsigned uPhase = s_n++ % 150;
    const GameObject* pBest = 0;
    float fBest = 1e9f;
    for (int i = 0; i < iCount; ++i)
    {
        GameObject* pObject = apObjects[i];
        if (!pObject->IsRtti(EntitySoldier::rttiHashEntitySoldier) || !pObject->IsAlive() ||
            pMe->GetAffiliationToMe(pObject) >= 0) continue;
        const PblVector3 vPoint = pObject->GetTargetPoint(vStart, pOwner->mEyeDir, -1);
        GameObject* apIgnore[] = { pMe, pObject, 0 };
        if (CollisionManager::RayTest(vStart, vPoint, apIgnore, 2, 0x90)) continue;
        float fDist = Length(vPoint - vStart);
        if (uPhase && pObject == s_pPick) fDist = 0.0f;
        if (fDist < fBest) { fBest = fDist; pBest = pObject; }
    }
    s_pPick = pBest;
    if (!pBest) return;
    const PblVector3 vFwd = Normalize(pOwner->mEyeDir);
    const PblVector3 vUp = pOwner->GetMatrix().GetYAxis();
    const PblVector3 vLeft = Normalize(PblVector3(vUp.y * vFwd.z - vUp.z * vFwd.y, vUp.z * vFwd.x - vUp.x * vFwd.z,
                                                  vUp.x * vFwd.y - vUp.y * vFwd.x));
    const PblVector3 vDir = Normalize(pBest->GetTargetPoint(vStart, vFwd, -1) - vStart);
    const float fSide = vDir.x * vLeft.x + vDir.y * vLeft.y + vDir.z * vLeft.z;
    const float fAhead = vDir.x * vFwd.x + vDir.y * vFwd.y + vDir.z * vFwd.z;
    const int iIndex = pOwner->GetWeaponIndex(0);
    Weapon* pWeapon = iIndex >= 0 ? pOwner->GetWeaponPtr(iIndex) : 0;
    if (uPhase < 100)
    {
        rfTurn = fAhead < 0.3f ? 1.0f : Clamp(-(fSide - 0.04f) * 6.0f, -0.9f, 0.9f);
        rfPitch = Clamp((vDir.y - vFwd.y) * 6.0f, -0.9f, 0.9f);
    }
    else
    {
        rfTurn = rfPitch = 0.0f;
        if (uPhase % 5 == 0)
            Stage4Log("ASSISTTEST mode=%d n=%u dist=%.1f side=%.4f up=%.4f held=%d fire=%d range=%.1f", iMode, uPhase - 100,
                      Length(pBest->GetTargetPoint(vStart, vFwd, -1) - vStart), fSide, vDir.y - vFwd.y,
                      pWeapon && (const GameObject*)pWeapon->mTarget == pBest ? 1 : 0,
                      (int)pOwner->mControlFire[0].IsDown(), pWeapon ? pWeapon->mClass->mLockOnRange : 0.0f);
    }
}

void PlayerController::Update(float dt)
{
    S4P_SCOPE(s4p_plr, PF_PLAYER);
    if (NetGame::IsSkipped(mOwner->GetGameObject(), dt) || dt <= 0.0f)
    {
        return;
    }

    UpdateTargetBubbleSize(dt);
    UpdateTotalVisFactor();

    bool bIsSoldier = mOwner->GetEntity()->IsRtti(EntitySoldier::rttiHashEntitySoldier);
    bool bIsPlane = mOwner->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer) &&
                    mOwner->GetGameObject()->GetMaxStrafe() < 0.0001f;
    bool bIsDroideka = mOwner->GetEntity()->IsRtti(EntityDroideka::rttiHashEntityDroideka);
    bool bIsJedi = mOwner->GetWeaponPtr(0) && mOwner->GetWeaponPtr(0)->IsMelee();
    bool bIsTurret = mOwner->GetEntity()->IsRtti(MountedTurret::rttiHashMountedTurret) ||
                     mOwner->GetEntity()->IsRtti(EntityBuildingArmed::rttiHashEntityBuildingArmed);

    int iInputMode;
    if (bIsPlane)
    {
        iInputMode = 2;
    }
    else if (bIsJedi)
    {
        iInputMode = 3;
    }
    else if (bIsTurret)
    {
        iInputMode = 4;
    }
    else
    {
        iInputMode = !bIsSoldier;
    }

    int iJoystick = NetGame::GetJoystickIndex(mOwner->mPlayerId);
    if (iJoystick >= 0)
    {
        if (!NetGame::IsEnabled() || NetGame::IsClient() || (NetGame::IsHost() && NetGame::IsOneWorld()))
        {
            if (!PauseMenu::GetPaused(iJoystick))
            {
                RawControllerInputs* pRawInputs = FLInputManager::s_instance.GetPlayerJoystick(iJoystick);
                pRawInputs->SetInputMode(iInputMode);
                ToolTipsDisplay::sInstance->SetControllerDefault(pRawInputs->IsDefaultBindings(iInputMode));
            }
        }
        if (((1 << iJoystick) & PlayerController::sEnabled) == 0)
        {
            mOwner->ClearControllable();
            return;
        }
    }

    bool bMouseMode = NetGame::IsMouseMode(mOwner->mPlayerId);
    float fStrafe = mJoystick->GetStrafeAxis();
    float fMove = mJoystick->GetMoveAxis();
    float fTurn = mJoystick->GetTurnAxis();
    float fPitch = mJoystick->GetPitchAxis();

    float fBuildup = mMouseTurnBuildup + fTurn;
    fBuildup = Clamp(fBuildup, -1.0f, 1.0f);
    mMouseTurnBuildup = fBuildup;

    fStrafe = Clamp(fStrafe, -1.0f, 1.0f);
    fMove = Clamp(fMove, -1.0f, 1.0f);

    if (bMouseMode && bIsSoldier)
    {
        fTurn = Clamp(fTurn, -16.0f, 16.0f);
        fPitch = Clamp(fPitch, -16.0f, 16.0f);
    }
    else
    {
        fTurn = Clamp(fTurn, -1.0f, 1.0f);
        fPitch = Clamp(fPitch, -1.0f, 1.0f);
    }

    if (!(bMouseMode && bIsSoldier))
    {
        if (fPitch * fPitch + fTurn * fTurn >= 0.9f)
        {
            float fTurnBuildup = mOwner->GetTurnBuildup() + dt;
            mOwner->SetTurnBuildup(Min(fTurnBuildup, 1.0f));
            float fPitchBuildup = mOwner->GetPitchBuildup() + dt;
            mOwner->SetPitchBuildup(Min(fPitchBuildup, 1.0f));
        }
        else
        {
            mOwner->SetTurnBuildup(0.0f);
            mOwner->SetPitchBuildup(0.0f);
        }
    }

    bool bNoAssist = false;
    if (R0AssistTest()) R0AssistTestSteer(mOwner, fTurn, fPitch, bNoAssist);
    if (!bMouseMode && !bNoAssist) R0PS2AimAssist(mOwner, dt, mAutoAimScale, fTurn, fPitch);

    if (fStrafe > 0.0f && fStrafe < 0.3f)
    {
        fStrafe = 0.3f;
    }
    else if (fStrafe < 0.0f && fStrafe > -0.3f)
    {
        fStrafe = -0.3f;
    }
    if (fMove > 0.0f && fMove < 0.3f)
    {
        fMove = 0.3f;
    }
    else if (fMove < 0.0f && fMove > -0.3f)
    {
        fMove = -0.3f;
    }

    if (fMove != 0.0f)
    {
        if (fMove != 1.0f)
        {
            mOwner->mControlThrustFwd.ClearUntilPressed();
        }
        if (fMove != -1.0f)
        {
            mOwner->mControlThrustBack.ClearUntilPressed();
        }
    }
    if (fStrafe != 0.0f)
    {
        if (fStrafe != 1.0f)
        {
            mOwner->mControlStrafeRight.ClearUntilPressed();
        }
        if (fStrafe != -1.0f)
        {
            mOwner->mControlStrafeLeft.ClearUntilPressed();
        }
    }
    mOwner->mControlThrustFwd.Update(dt, fMove >= 0.7f);
    mOwner->mControlThrustBack.Update(dt, fMove <= -0.7f);
    mOwner->mControlStrafeLeft.Update(dt, fStrafe <= -0.7f);
    mOwner->mControlStrafeRight.Update(dt, fStrafe >= 0.7f);

    float fLength = sqrtf(fStrafe * fStrafe + fMove * fMove);
    if (fLength > 1.0f)
    {
        fStrafe /= fLength;
        fMove /= fLength;
    }
    mOwner->mControlStrafe = fStrafe;
    mOwner->mControlMove = fMove;

    if (!(bMouseMode && bIsSoldier) && (!R0VitaAimOn() || NetGame::IsEnabled()))
    {
        fLength = sqrtf(fPitch * fPitch + fTurn * fTurn);
        if (fLength > 1.0f)
        {
            fPitch /= fLength;
            fTurn /= fLength;
        }
    }
    mOwner->mControlPitch = fPitch;
    mOwner->mControlTurn = fTurn;

    if (!(NetGame::IsEnabled() && NetGame::IsClient()) && mOwner->mPlayerId >= 0)
    {
        Character* pCharacter = mOwner->mCharacter;
        if (pCharacter && pCharacter->mUnit && netHeroesEnabled)
        {
            int iTeam = pCharacter->mTeamNumber;
            if (netHeroUnlocked[iTeam] && netHeroPlayerID[iTeam] == -1 &&
                netHeroNextPlayerID[iTeam] == pCharacter->mPlayerId)
            {
                if (mJoystick->IsAcceptHeroPressed())
                {
                    NetGame::AcceptHero(iTeam, pCharacter->mPlayerId);
                    GameObject* pUnitObject = pCharacter->mUnit->GetGameObject();
                    if (pCharacter->mRemote)
                    {
                        pCharacter->mUnit->ExitRemote();
                    }
                    if (pCharacter->mVehicle)
                    {
                        pCharacter->mUnit->ExitVehicle(true, true);
                    }
                    pUnitObject->InstantVanish();
                    return;
                }
                if (mJoystick->IsDeclineHeroPressed())
                {
                    NetGame::DeclineHero(iTeam, pCharacter->mPlayerId);
                }
            }
        }
    }

    mOwner->mTriggerControlSwitch[0].Update(dt, mJoystick->IsPrimarySwitchButtonPressed());
    mOwner->mTriggerControlSwitch[1].Update(dt, mJoystick->IsSecondarySwitchButtonPressed());

    bool bCanUse = true;
    bool bCanExit = true;
    if (NetGame::IsEnabled())
    {
        Character* pCharacter;
        if (mOwner->mPlayerId >= 0 && (pCharacter = mOwner->mCharacter) != 0 &&
            (int)(NetComm::GetTime() - pCharacter->GetSpawnTime()) < gSpawnInvicibility)
        {
            if (mJoystick->IsPrimaryFireButtonDown() || mJoystick->IsSecondaryFireButtonDown())
            {
                pCharacter->SetSpawnTime(NetComm::GetTime() - (float)gSpawnInvicibility - 0.1f);
                NetGame::CreateEvent_UpdateInvincibility(pCharacter);
            }
            else if (!bIsDroideka)
            {
                bCanUse = false;
            }
        }
        if (!NetGame::IsClient())
        {
            if (!NetGame::CanExitVehicle(mOwner->mPlayerId))
            {
                bCanExit = false;
            }
        }
    }

    mOwner->SetSwitch(mJoystick->IsPrimarySwitchButtonPressed(), 0);
    mOwner->SetSwitch(mJoystick->IsSecondarySwitchButtonPressed(), 1);

    if (mIsFireButtonDebounced && !IsFireTriggerBlocked())
    {
        mOwner->mControlFire[0].Update(dt, mJoystick->IsPrimaryFireButtonDown());
    }
    else
    {
        mOwner->mControlFire[0].Update(dt, false);
        if (!mJoystick->IsPrimaryFireButtonDown())
        {
            ClearFireTriggerBlock();
            mIsFireButtonDebounced = true;
        }
    }
    mOwner->mControlFire[1].Update(dt, mJoystick->IsSecondaryFireButtonDown());
    mOwner->mControlReload.Update(dt, mJoystick->IsReloadButtonDown());
    mOwner->mControlCrouch.Update(dt, mJoystick->IsCrouchButtonDown());

    mOwner->mControlSpecialMove.Update(dt, (mJoystick->bits.mBoolInputs & 0x20000000) != 0);
    mOwner->mControlSprint.Update(dt, mJoystick->IsSprintButtonDown());
    mOwner->mControlZoom.Update(dt, mJoystick->IsZoomButtonDown());
    mOwner->mControlView.Update(dt, mJoystick->IsViewButtonDown());
    mOwner->mControlSquadCommand.Update(dt, mJoystick->IsSquadCommandButtonDown());
    mOwner->mControlLockTarget.Update(dt, mJoystick->IsLockTargetButtonPressed());
    mOwner->mControlUse.Update(dt, bCanUse && bCanExit && mJoystick->IsUseButtonPressed());

    if (PopupText::GetPreventJump())
    {
        mOwner->mControlJump.Update(dt, false);
        if (!mJoystick->IsJumpButtonDown() && !PopupText::IsEnabled())
        {
            PopupText::SetPreventJump(false);
        }
    }
    else
    {
        mOwner->mControlJump.Update(dt, mJoystick->IsJumpButtonDown());
    }

    {
        static unsigned s_r0CtlPrev = 0;
        R0CtlEdge(mJoystick, s_r0CtlPrev);
    }

    HUD::ElementMap* pMap;
    if ((iJoystick >= 0 && (pMap = HUD::ElementMap::FindByPlayerIndex(iJoystick)) != 0 &&
         pMap->GetMode() == HUD::ElementMap::mode_Large) ||
        PopupText::IsEnabled())
    {
        mOwner->mControlUse.Update(dt, false);
        mOwner->mControlLockTarget.Update(dt, false);
        if (!mJoystick->IsUseButtonPressed())
        {
            mUseButtonDebounced = true;
        }
        if (!PopupText::IsEnabled())
        {
            if (mUseButtonDebounced && mJoystick->IsUseButtonPressed())
            {
                mUseButtonDebounced = false;
                int iID = ObjectiveManager::GetCurrentPopupText();
                if (iID)
                {
                    PopupText::ShowPopup(PopupText::OBJECTIVE, iID);
                }
            }
            else if (mJoystick->IsLockTargetButtonPressed() && ObjectiveManager::GetCurrentPopupText())
            {
                PopupText::ShowPopup(PopupText::HINT, 0);
            }
        }
    }

    if (mOwner->mControlFire[0].IsDown() || mOwner->mControlFire[1].IsDown() || mOwner->mControlJump.IsDown() ||
        mOwner->mControlSquadCommand.IsDown())
    {
        SetForceAudible(true);
    }

    if (mOwner->GetWeaponCount() > 0 && mOwner->GetWeaponPtr(0)->IsMelee() && mOwner->mControlReload.IsDown())
    {
        ToolTipsDisplay::sInstance->CancelTimeoutTip(TTT_JediForcePower, 0);
    }

    if (!(NetGame::IsEnabled() && NetGame::IsClient()) ||
        (NetGame::GetJoystickIndex(mOwner->mPlayerId) >= 0 && netIsLocalTurn))
    {
        for (int iChannel = 0; iChannel < 2; ++iChannel)
        {
            int iIndex = mOwner->GetWeaponIndex(iChannel);
            if (iIndex < 0)
            {
                continue;
            }
            Weapon* pWeapon = mOwner->GetWeaponPtr(iIndex);
            if (!pWeapon)
            {
                continue;
            }

            const WeaponClass* pClass = pWeapon->mClass;
            const GameObject* pTarget = pWeapon->mTarget;
            const GameObject* pAITarget = pWeapon->mTarget;
            int iBodyID = pWeapon->mTargetBodyID;
            bool bLocked = pTarget != 0;
            GameObject* pMe = mOwner->GetGameObject();

            if (pTarget && pTarget->GetDerivedRtti() == EntitySoldier::GetRtti() &&
                ((const EntitySoldier*)pTarget)->GetInvisibilityFactor() > 0.0f &&
                pMe->GetAffiliationToMe(pTarget) < 0)
            {
                pTarget = 0;
                iBodyID = -1;
                pAITarget = 0;
                bLocked = false;
            }

            float fAIPrio = FLT_MAX;
            PblVector3 vStart = mOwner->mTargetInfo.mAimStart;
            PblVector3 vDir = mOwner->mEyeDir;
            float fLockOnRange = pClass->mLockOnRange;
            float fLockOnAngle = pClass->mLockOnAngle;
            float fRange = pClass->mExtremeRange;
            int iTargetSides = pClass->mTargetSides;
            int iTargetTypes = pClass->mTargetTypes;
            float fTargetPrio = FLT_MAX;

            if (pTarget)
            {
                bool bHoldLock;
                float fAngle;
                if (pClass->mLockOffAngle > 0.0f && pWeapon->IsLocked())
                {
                    bHoldLock = true;
                    fAngle = pClass->mLockOffAngle;
                }
                else
                {
                    bHoldLock = false;
                    if (mOwner->mControlFire[iChannel].IsDown())
                    {
                        fAngle = fLockOnAngle + 0.78539819f;
                    }
                    else
                    {
                        fAngle = fLockOnAngle;
                    }
                }

                PblVector3 vCenter;
                float fRadius;
                if (pTarget->GetHealthType() == HEALTH_TYPE_BUILDING_UNBUILT &&
                    pTarget->IsRtti(EntityTrap::rttiHashEntityTrap))
                {
                    vCenter = pTarget->GetCollisionObject()->GetCollisionCenter();
                    fRadius = pTarget->GetCollisionObject()->GetCollisionRadius();
                }
                else
                {
                    const PblBox& box = pTarget->GetModel()->GetTotalBoundingBox();
                    PblVector3 vMid((box._vMax.x + box._vMin.x) * 0.5f, (box._vMax.y + box._vMin.y) * 0.5f,
                                    (box._vMax.z + box._vMin.z) * 0.5f);
                    vCenter = ((const CollisionObject*)pTarget)->GetMatrix().ApplyTransform(vMid);
                    fRadius = Length(box._vMax - box._vMin) * 0.5f;
                }

                float fPrio = TargetInfo::GetTargetPrio(vStart, vDir, vCenter, fRadius, fAngle, fRange, false);
                bool bKeep = false;

                if (!(fPrio < 0.0f) &&
                    (pTarget->IsAlive() || pTarget->GetHealthType() == HEALTH_TYPE_BUILDING_DEAD ||
                     pTarget->GetHealthType() == HEALTH_TYPE_BUILDING_UNBUILT) &&
                    pTarget->IsTargetable() && pTarget->IsVisibleToMe(pMe))
                {
                    if (!bHoldLock)
                    {
                        iBodyID = pTarget->GetTargetBodyID(vStart, vDir);
                    }
                    PblVector3 vPoint = pTarget->GetTargetPoint(vStart, vDir, iBodyID);
                    PblVector3 vBack = vStart - vPoint;
                    PblVector3 vBackDir = Normalize(vBack);
                    vPoint += vBackDir * fRadius;
                    const GameObject* apIgnore[2] = { pMe, pTarget };
                    if (!CollisionManager::RayTest(vStart, vPoint, apIgnore, 2, 0x90))
                    {
                        bKeep = true;
                        bLocked = ((1 << (pMe->GetAffiliationToMe(pTarget) + 1)) & iTargetSides) != 0 &&
                                  ((1 << pTarget->GetHealthType()) & iTargetTypes) != 0 &&
                                  fRadius + fLockOnRange >= Length(vCenter - vStart);
                        if (bHoldLock)
                        {
                            fTargetPrio = 0.0f;
                        }
                        else
                        {
                            fTargetPrio = fPrio;
                            fAIPrio = fPrio;
                        }
                    }
                }
                if (!bKeep)
                {
                    pTarget = 0;
                    bLocked = false;
                    iBodyID = -1;
                }
            }

            if (fTargetPrio > 0.0f)
            {
                PblVector3 vSearch = vDir * fRange * 0.5f + vStart;
                PblMatrix mInverse = pMe->GetMatrix().GetInverse();
                GameObject* apObjects[300];
                int iCount = CollisionManager::GetObjectsInRange(vSearch, fRange, apObjects, 300, pMe, 0x3b);
                for (int i = 0; i < iCount; ++i)
                {
                    if (g_r0SimFast && i + 3 < iCount)
                    {
                        const GameObject* pNext = apObjects[i + 3];
                        __builtin_prefetch(pNext);
                        __builtin_prefetch(&pNext->mEntityClass);
                        __builtin_prefetch(&pNext->mCurHealth);
                    }
                    GameObject* pObject = apObjects[i];
                    if (pObject->IsRtti(EntityItem::rttiHashEntityItem) &&
                        !pObject->IsRtti(EntityMine::rttiHashEntityMine))
                    {
                        continue;
                    }
                    if (!(pObject->IsAlive() || pObject->GetHealthType() == HEALTH_TYPE_BUILDING_DEAD ||
                          pObject->GetHealthType() == HEALTH_TYPE_BUILDING_UNBUILT) ||
                        !pObject->IsTargetable() || !pObject->IsVisibleToMe(pMe))
                    {
                        continue;
                    }
                    if (mOwner->mPlayerId >= 0 &&
                        ((GameObjectClass*)pObject->mEntityClass)->IsNotTargetableByPlayer())
                    {
                        continue;
                    }
                    if (pObject->GetDerivedRtti() == EntitySoldier::GetRtti() &&
                        ((const EntitySoldier*)pObject)->GetInvisibilityFactor() > 0.0f &&
                        pMe->GetAffiliationToMe(pObject) < 0)
                    {
                        continue;
                    }

                    bool bLockable = ((1 << (pMe->GetAffiliationToMe(pObject) + 1)) & iTargetSides) != 0 &&
                                     ((1 << pObject->GetHealthType()) & iTargetTypes) != 0;
                    if (bLocked && !bLockable)
                    {
                        continue;
                    }

                    PblVector3 vCenter;
                    float fRadius;
                    if (pObject->GetHealthType() == HEALTH_TYPE_BUILDING_UNBUILT &&
                        pObject->IsRtti(EntityTrap::rttiHashEntityTrap))
                    {
                        vCenter = pObject->GetCollisionObject()->GetCollisionCenter();
                        fRadius = pObject->GetCollisionObject()->GetCollisionRadius();
                    }
                    else
                    {
                        const PblBox& box = pObject->GetModel()->GetTotalBoundingBox();
                        PblVector3 vMid((box._vMin.x + box._vMax.x) * 0.5f, (box._vMin.y + box._vMax.y) * 0.5f,
                                        (box._vMin.z + box._vMax.z) * 0.5f);
                        vCenter = ((const CollisionObject*)pObject)->GetMatrix().ApplyTransform(vMid);
                        fRadius = Length(box._vMax - box._vMin) * 0.5f;
                    }

                    if (pObject->GetControllable() && pObject->GetControllable()->mCharacter &&
                        pObject->GetControllable()->mCharacter->mVehicle &&
                        pObject->GetControllable()->mCharacter->mVehicle->GetGameObject() == pMe)
                    {
                        continue;
                    }

                    if (bLockable)
                    {
                        bLockable = fRadius + fLockOnRange >= Length(vCenter - vStart);
                    }

                    float fPrio = TargetInfo::GetTargetPrio(vStart, vDir, vCenter, fRadius, fLockOnAngle, fRange, false);
                    float fPrioAI = TargetInfo::GetTargetPrio(vStart, vDir, vCenter, fRadius, 0.25f, fRange, false);
                    if (fPrioAI >= 0.0f && fAIPrio > fPrioAI)
                    {
                        fAIPrio = fPrioAI;
                        pAITarget = pObject;
                    }
                    if (fPrio >= 0.0f && fTargetPrio > fPrio)
                    {
                        int iObjectBodyID = pObject->GetTargetBodyID(vStart, vDir);
                        PblVector3 vPoint = pObject->GetTargetPoint(vStart, vDir, iObjectBodyID);
                        PblVector3 vBack = vStart - vPoint;
                        PblVector3 vBackDir = Normalize(vBack);
                        vPoint += vBackDir * fRadius;
                        const GameObject* apIgnore[2] = { pMe, pObject };
                        if (!CollisionManager::RayTest(vStart, vPoint, apIgnore, 2, 0x90))
                        {
                            iBodyID = iObjectBodyID;
                            pTarget = pObject;
                            bLocked = bLockable;
                            fTargetPrio = fPrio;
                        }
                    }
                }
            }

            if (bLocked)
            {
                pWeapon->mTarget = pTarget;
                pWeapon->mTargetBodyID = iBodyID;
            }
            else
            {
                pWeapon->mTarget = 0;
                pWeapon->mTargetBodyID = -1;
                if (pTarget && pTarget->mCurHealth <= 0.0f)
                {
                    pTarget = 0;
                }
            }

            RecordRecentPlayerObject(mOwner->mPlayerId, pTarget);
            mOwner->mReticuleTarget[iChannel] = pTarget;
            mOwner->mAIReticuleTarget[iChannel] = pAITarget;
            mOwner->mReticuleAffiliation[iChannel] = pTarget ? pMe->GetAffiliationToMe(pTarget) : 0;
        }
    }

    DeployCargo();
    CheckForVisibleCriticalPts();
    CheckForAutoFollow(dt);
}

void PlayerController::DeployCargo()
{
    GameObject* pObject = mOwner->GetGameObject();
    Controllable* pControl = pObject->GetControllable();
    if (pControl != mOwner ||
        ((GameObjectClass*)pObject->mEntityClass)->GetVehicleType() != 5)
    {
        return;
    }

    EntityFlyer* pFlyer = mOwner ? (EntityFlyer*)mOwner : 0;
    EntityFlyer::State eState = pFlyer->mState;
    if (eState == EntityFlyer::LANDING)
    {
        mLanding = true;
        return;
    }
    if (mLanding && eState == EntityFlyer::LANDED)
    {
        const CommandPost* pPost = 0;
        if (AIUtil::IsNearNonAllyCommandPost(pObject, &pPost))
        {
            AIUtil::DeployCargo((GameObject*)pFlyer, pPost);
        }
    }
    mLanding = false;
}

namespace ReserveManager
{
int GetReservationCountForObject(const GameObject* pObj, int iTeam, ReserveType eType);
}

namespace TeamManager
{
int GetObjectsInRange(const PblVector3& vPos, float fRange, GameObject** const ppObjects, int iMax,
               const Team* pTeam, int iAffilMask); }

namespace AI
{

namespace VOHelper
{
int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget,
         const GameObject* pOther, float fDelay);
}
}

void PlayerController::LogVODeath(int iVictimTeam, int iKillerTeam)
{
    if (!mOwner || !mOwner->mCharacter || !mOwner->GetGameObject())
    {
        return;
    }

    Controllable* pOwner = mOwner;
    const Team* pTeam = pOwner->mCharacter->mTeamPtr;
    float* pDeaths;
    AI::VOType eType;
    if (pTeam->GetAffiliation(iVictimTeam) > 0)
    {
        if (pTeam->GetAffiliation(iKillerTeam) > 0)
        {
            pDeaths = mTeamKills;
            eType = AI::VOT_NearbyTeamKillSlaughter;
        }
        else
        {
            pDeaths = mAllyDeaths;
            eType = AI::VOT_NearbyFriendlySlaughter;
        }
    }
    else
    {
        pDeaths = mEnemyDeaths;
        eType = AI::VOT_NearbyEnemySlaughter;
    }

    const float fTime = GameLoop::GetMissionTime();
    const float fWindow = fTime - 8.0f;
    int i;
    for (i = 0; i < 4; ++i)
    {
        if (fWindow > pDeaths[i])
        {
            pDeaths[i] = fTime;
            break;
        }
    }
    for (i = 0; i < 4; ++i)
    {
        if (fWindow > pDeaths[i])
        {
            break;
        }
    }
    if (i == 4)
    {
        AI::VOHelper::Play(eType, 0, pOwner->GetGameObject(), 0, 0.0f);
        for (i = 0; i < 4; ++i)
        {
            pDeaths[i] = -1000.0f;
        }
    }
}

void PlayerController::CheckForVisibleCriticalPts()
{
    Controllable* pOwner = mOwner;
    if (!pOwner->mControlFire[0].IsDown() && !pOwner->mControlFire[1].IsDown())
    {
        return;
    }
    float fTime = GameLoop::GetMissionTime();
    if (mNextCritHitTime > fTime)
    {
        return;
    }
    mNextCritHitTime = fTime + 5.0f;
    if (!mOwner)
    {
        return;
    }

    GameObject* pMine = pOwner->GetGameObject();
    if (pMine && pMine->IsRtti(EntityDroideka::rttiHashEntityDroideka))
    {
        if (!mOwner->mControlFire[0].IsDown() || ((const EntityDroideka*)pMine)->IsRollingOrTransition())
        {
            return;
        }
    }

    const GameObject* pTarget = pOwner->mReticuleTarget[0];
    if (!pTarget || !AIUtil::IsVehicle(pTarget))
    {
        return;
    }
    const EntityGeometryClass* pClass = (const EntityGeometryClass*)pTarget->mEntityClass;
    int iNumHitLocations = pClass->mNumHitLocations;
    if (iNumHitLocations <= 0)
    {
        return;
    }
    if (!pOwner->GetAimer(0))
    {
        return;
    }
    const PblMatrix& mFire = pOwner->GetAimer(0)->GetFireMatrix();
    const PblVector3& vForward = mFire.GetZAxis();
    const PblVector3& vFirePos = pOwner->GetAimer(0)->mFirePos;
    CollisionModel* pModel = pTarget->mCollisionModel;
    if (!pModel)
    {
        return;
    }
    CollisionMask mask = pModel->GetCollisionMask(COLL_ORDNANCE);

    for (int i = 0; i < iNumHitLocations; ++i)
    {
        int iBody = pClass->mHitLocations[i].mBodyId;
        if (!mask.IsSet(iBody))
        {
            continue;
        }
        const PblVector3 vBody = pModel->GetWorldMatrix(iBody, pTarget->GetMatrix(), pTarget->GetPose()).GetTranslation();
        const PblVector3 vDelta = vBody - vFirePos;
        float fDist = Length(vDelta);
        if (fDist > 50.0f)
        {
            return;
        }
        float fInv = 1.0f / fDist;
        PblVector3 vDir(vDelta.x * fInv, vDelta.y * fInv, vDelta.z * fInv);
        if (vForward.y * vDir.y + vDir.x * vForward.x + vForward.z * vDir.z < 0.99026805f)
        {
            continue;
        }
        PblVector3 vHit;
        CollisionObject* pCollision = ((GameObject*)pTarget)->GetCollisionObject();
        int iHitBody = -1;
        float fHit = pCollision->RayHit(vFirePos, vDir, fDist, &vHit, &iHitBody, true, 0.0f);
        if (fHit >= 1.0f)
        {
            continue;
        }
        if (iHitBody == iBody)
        {
            return;
        }
    }
    AI::VOHelper::Play(AI::VOT_NotShootingCriticalHit, 0, mOwner->GetGameObject(), pTarget, 0.0f);
}

void PlayerController::CheckForAutoFollow(float dt)
{
    if (!mOwner || !mOwner->GetGameObject())
    {
        mAutoFollowTime = 0.0f;
        return;
    }
    GameObject* pSoldier = mOwner->GetGameObject();
    if (!pSoldier->IsRtti(EntitySoldier::rttiHashEntitySoldier))
    {
        mAutoFollowTime = 0.0f;
        return;
    }
    if (ReserveManager::GetReservationCountForObject(pSoldier, pSoldier->GetTeam(), RT_FORMATION) >= 2)
    {
        return;
    }

    const PblVector3& vVelocity = mOwner->GetGameObject()->GetVelocity();
    float fSpeedSq = SquaredLength(vVelocity);
    if (pSoldier->GetMaxSpeed() * pSoldier->GetMaxSpeed() * 0.9f * 0.9f > fSpeedSq)
    {
        float fTime = mAutoFollowTime - dt * 4.0f;
        mAutoFollowTime = Max(0.0f, fTime);
        return;
    }

    const PblMatrix& mMatrix = mOwner->GetMatrix();
    mAutoFollowTime = dt + mAutoFollowTime;
    if (4.0f > mAutoFollowTime)
    {
        return;
    }
    float fTime = mAutoFollowTime - 1.0f;
    mAutoFollowTime = Max(0.0f, fTime);

    const Team* pTeam = Team::GetPtr(pSoldier->GetTeam());
    PblVector3 vBehind = (vVelocity * mMatrix.GetZAxis()) * 10.0f / 2.0f;
    PblVector3 vCenter = pSoldier->GetPosition() - vBehind;
    GameObject* apObjects[15];
    int iCount = TeamManager::GetObjectsInRange(vCenter, 10.0f, apObjects, 15, pTeam, 4);
    for (int i = 0; i < iCount; ++i)
    {
        GameObject* pObject = apObjects[i];
        if (!pObject->IsRtti(EntitySoldier::rttiHashEntitySoldier))
        {
            continue;
        }
        UnitController* pUnit = UnitControllerPtr(pObject->GetControllable());
        if (!pUnit)
        {
            continue;
        }
        AI::EventInfo query(AI::EVQ_SC_IsFollowingChr, pSoldier);
        if (pUnit->SendEvent(&query))
        {
            continue;
        }
        AI::EventInfo follow(AI::EVT_SC_FollowChrLoose, pSoldier);
        if (pUnit->SendEvent(&follow) == 1)
        {
            return;
        }
    }
}
