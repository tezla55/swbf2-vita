#include <d3dx9math.h>
#include "ReticuleDisplay.h"
#include "CameraManager.h"
#include "Character.h"
#include "ChaseCamera.h"
#include "Controllable.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "HUDElementMap.h"
#include "HUDEvent.h"
#include "HUDGameEvents.h"
#include "NetGame.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "RedEngineFL/Graphics/RedCamera.h"

namespace
{
int GetMapMode(const HUD::ElementMap* pMap)
{
    return pMap->GetMode();
}
}

extern bool netFrameLock;

extern bool netIsLocalTurn;

ReticuleDisplay* ReticuleDisplay::sInstance[1];

ReticuleInterpolator reticuleInterpolator[1];

bool ReticuleInterpolator::Update(float)
{
    if (mCount >= 2)
    {
        NetGame::GetTurnRatio();
    }
    return true;
}

void ReticuleInterpolator::Create()
{
    mCount = 0;
    mGroupAimArea = 0;
    mJoystickIndex = -1;
    if (!netFrameLock)
    {
        ActivateThread(0, PER_FRAME);
    }
}

void ReticuleInterpolator::Destroy()
{
    if (!netFrameLock)
    {
        DeactivateThread();
    }
}

void ReticuleInterpolator::SetNext(PblVector3* pPos, RedScreenGroupElement*, int iJoystickIndex)
{
    mGroupAimArea = 0;
    mJoystickIndex = iJoystickIndex;
    if (pPos)
    {
        mPos[mCount & 1] = *pPos;
        mCount++;
    }
    else
    {
        mCount = 0;
    }
}

ReticuleDisplay::ReticuleDisplay()
{
    mCanRender = true;
    mVisible = false;
    mJoystickIndex = -1;
    mViewport = (unsigned int)-1;
}

ReticuleDisplay::~ReticuleDisplay()
{
}

void ReticuleDisplay::Create()
{
    sInstance[0] = new ReticuleDisplay;
    if (NetGame::IsEnabled())
    {
        reticuleInterpolator[0].Create();
    }
}

void ReticuleDisplay::Destroy()
{
    if (sInstance[0])
    {
        delete sInstance[0];
        sInstance[0] = 0;
    }
    if (NetGame::IsEnabled())
    {
        reticuleInterpolator[0].Destroy();
    }
}

void ReticuleDisplay::EnableViewport(unsigned int uiViewport, bool bEnable)
{
    if (sInstance[0] && sInstance[0]->mViewport == uiViewport && !bEnable)
    {
        sInstance[0]->Hide();
    }
}

void ReticuleDisplay::Bind(unsigned int uiJoystickIndex)
{
    mJoystickIndex = uiJoystickIndex;
    if (NetGame::IsEnabled())
    {
        ActivateThread(-101, PER_LOCAL_TURN);
    }
    else
    {
        ActivateThread(-1, PER_FRAME);
    }
}

bool ReticuleDisplay::Update(float fDeltaTime)
{
    if (!mCanRender)
    {
        return true;
    }

    int iLocalIndex = NetGame::GetLocalIndex(mJoystickIndex);
    Character* pCharacter = 0;
    if (Character::sCharacters && iLocalIndex >= 0 && iLocalIndex < Character::sCharacterLimit)
    {
        Character* pCandidate = &Character::sCharacters[iLocalIndex];
        pCharacter = pCandidate->mPlayerId == iLocalIndex ? pCandidate : 0;
    }
    if (!pCharacter)
    {
        return true;
    }

    bool bShow;
    if (pCharacter->GetControllable() && pCharacter->GetControllable()->GetGameObject() &&
        pCharacter->GetControllable()->GetGameObject()->ShouldShowReticule() &&
        CameraManager::sInstance->IsChaseMode(mJoystickIndex))
    {
        Trackable* pOwner = CameraManager::sInstance->mChaseCamera[mJoystickIndex]->GetOwner();
        bShow = pOwner && pOwner->GetControllable() == pCharacter->GetControllable();
    }
    else
    {
        bShow = false;
    }

    if (mVisible)
    {
        if (!bShow)
        {
            Hide(pCharacter);
        }
    }
    else if (bShow)
    {
        Show(pCharacter);
    }

    if (!mVisible)
    {
        if (!netFrameLock && NetGame::IsEnabled() && netIsLocalTurn)
        {
            reticuleInterpolator[mJoystickIndex].SetNext(0, 0, mJoystickIndex);
        }
        return true;
    }

    RedCamera* pCamera = CameraManager::sInstance->mRedCamera[mJoystickIndex];
    Controllable* pControllable = pCharacter->GetControllable();
    if (!pControllable)
    {
        return true;
    }
    if (pControllable->GetControllableClass()->mControlsUnit)
    {
        pControllable = pCharacter->mUnit;
    }

    PblVector3 vAim = pControllable->mTargetInfo.mAimStart + pControllable->mEyeDir * 1024.0f;
    PblVector3 vPos = pCamera->TransformWorldPointToProjectionSpace(vAim);

    HUD::ElementMap* pMap = HUD::ElementMap::FindByPlayerIndex(mJoystickIndex);
    if ((!pMap || pMap->GetMode() != HUD::ElementMap::mode_Large) && !GameLoop::sPauseMode)
    {
        for (unsigned int i = 0; i < 2; ++i)
        {
            vPos.x = 0.5f;
            vPos.y = vPos.y * 0.5f + 0.5f;
            vPos.z = 0.0f;
            HUD::Event event(HUD::GameEvents::gPlayerEvents[mJoystickIndex].weapons[i].reticulePosition, &vPos);
            event.Send();
        }
    }

    if (!netFrameLock && NetGame::IsEnabled() && netIsLocalTurn)
    {
        reticuleInterpolator[mJoystickIndex].SetNext(&vPos, 0, mJoystickIndex);
    }
    return true;
}

void ReticuleDisplay::Show(Character*)
{
    mVisible = true;
}

void ReticuleDisplay::Hide(Character*)
{
    Hide();
}

void ReticuleDisplay::Hide()
{
    mVisible = false;
}
