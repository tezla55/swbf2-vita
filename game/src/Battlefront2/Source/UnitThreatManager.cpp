#include <d3dx9math.h>
#include <float.h>
#include <string.h>

#include "UnitThreatManager.h"
#include "AIDifficulty.h"
#include "AIUtil.h"
#include "Controllable.h"
#include "ControllerManager.h"
#include "Entity.h"
#include "EntityCarrier.h"
#include "FlagItem.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "PlayerController.h"
#include "UnitController.h"
#include "VisionManager.h"

namespace AI
{

Threat::Threat()
{
    Reset();
}

void Threat::Reset()
{
    mThreatObject = 0;
    mThreatStatus = TS_UNKNOWN;
    mLastStatusTime = 0.0f;
    mLastSeenTime = 0.0f;
    mLastSeenPos = PblVector3(0.0f, 0.0f, 0.0f);
}

Threat::Threat(GameObject* pObj, ThreatStatus eStatus)
{
    Reset();
    mThreatObject = pObj;
    mThreatStatus = eStatus;
    mLastStatusTime = GameLoop::GetMissionTime();
    if (eStatus == TS_SEEN || eStatus == TS_FORCEDSEEN || eStatus == TS_LOCKED)
    {
        mLastSeenTime = GameLoop::GetMissionTime();
        mLastSeenPos = pObj->GetMatrix().GetTranslation();
    }
}

unsigned char Threat::GetPriority(float fTime, Controllable* pMe) const
{
    if (!mThreatObject)
    {
        return 0;
    }

    const PblMatrix& mMe = pMe->GetMatrix();
    const PblVector3& vHim = mThreatObject->GetPosition();
    const PblVector3 vToMe = mMe.GetTranslation() - vHim;
    PblVector3 vDir;
    vDir = Normalize(vToMe);

    if (pMe->GetEntity()->IsRtti(EntityFlyer::rttiHashEntityFlyer))
    {
        const PblVector3& vFwd = mMe.GetZAxis();
        if (DotProduct(-vDir, vFwd) <= 0.0f)
        {
            return 0;
        }
    }

    if (mThreatStatus == TS_LOCKED)
    {
        return (fTime - mLastSeenTime < 4.0f) ? 255 : 0;
    }

    int iPriority = 18 * mThreatStatus + 100;
    int iVisual = 100 - (int)((float)VisionManager::GetVisualPriority(pMe, mThreatObject) * 100.0f /
                              (float)60000);

    if (!mThreatObject->GetFirstControllable() ||
        !PlayerControllerPtr(mThreatObject->GetFirstControllable()->mCtrl))
    {
        iVisual /= 2;
    }
    else
    {
        const PblVector3& vHisFwd = mThreatObject->GetMatrix().GetZAxis();
        float fFacing = DotProduct(vHisFwd, vDir);
        float fMin = Max(0.0f, AIDifficulty::GetPlayerThreatAngle() * 2.0f - 1.0f);
        const float fScale = Clamp((fFacing - 0.6f) / 0.4f, fMin, 1.0f);
        iVisual = (int)((float)iVisual * fScale);
    }

    if (mThreatObject->GetFirstControllable())
    {
        for (PblList<FlagItem>::Itor it(*FlagItem::sList); (FlagItem*)it; ++it)
        {
            const Character* pOwner = reinterpret_cast<EntityItem*>((FlagItem*)it)->mOwner;
            if (pOwner == mThreatObject->GetFirstControllable()->mCharacter)
            {
                iVisual = 100;
                break;
            }
        }
    }

    iPriority += iVisual;
    float fSinceSeen = fTime - mLastSeenTime;
    if (mThreatStatus != TS_UNKNOWN)
    {
        iPriority += (int)(fSinceSeen * -10.0f);
    }
    if (mThreatStatus == TS_FORCEDSEEN)
    {
        iPriority += (int)(fSinceSeen * -10.0f);
    }
    return (unsigned char)(iPriority > 0 ? iPriority : 0);
}

Threat::~Threat()
{
}

UnitThreatManager::~UnitThreatManager()
{
}

UnitThreatManager::UnitThreatManager()
{
    memset(mThreats, 0, sizeof(mThreats));
    mMyCtrl = 0;
    mVisibleObjectIndex = -1;
}

void UnitThreatManager::Update(float dt, UnitController* pCtrl)
{
    mMyCtrl = pCtrl;
    float fTime = GameLoop::GetMissionTime();

    for (int i = 0; i < MAX_THREATS; ++i)
    {
        Threat& threat = mThreats[i];
        if (threat.mThreatObject && !threat.GetPriority(fTime, mMyCtrl->mOwner))
        {
            threat.mThreatObject = 0;
        }
    }

    if (fTime > AIUtil::GetThreatSwitchTime(mMyCtrl) + mLastVisObjUpdateTime)
    {
        int iBest = GetHighestPriorityIndex(false);
        if (iBest != mVisibleObjectIndex)
        {
            mLastVisObjUpdateTime = fTime;
            if ((unsigned int)iBest > MAX_THREATS - 1 || mVisibleObjectIndex < 0 ||
                mVisibleObjectIndex >= MAX_THREATS)
            {
                mVisibleObjectIndex = iBest;
            }
            else
            {
                Controllable* pMe = mMyCtrl->mOwner;
                int iCurPriority = mThreats[mVisibleObjectIndex].GetPriority(fTime, pMe) + 10;
                if (mThreats[iBest].GetPriority(fTime, pMe) > iCurPriority)
                {
                    mVisibleObjectIndex = iBest;
                }
            }
        }
    }
}

const GameObject* UnitThreatManager::GetVisibleObject() const
{
    if (mVisibleObjectIndex < 0)
    {
        return 0;
    }
    return mThreats[mVisibleObjectIndex].mThreatObject;
}

const PblVector3& UnitThreatManager::GetVisibleObjectPos() const
{

    static PblVector3 sZero(0.0f, 0.0f, 0.0f);
    if (mVisibleObjectIndex < 0)
    {
        return sZero;
    }
    return mThreats[mVisibleObjectIndex].mLastSeenPos;
}

int UnitThreatManager::GetHighestPriorityIndex(bool) const
{
    int iBest = -1;
    int iBestPriority = -1;
    float fTime = GameLoop::GetMissionTime();

    for (int i = 0; i < MAX_THREATS; ++i)
    {
        const Threat& threat = mThreats[i];
        if (!threat.mThreatObject)
        {
            continue;
        }
        ThreatStatus eStatus = threat.mThreatStatus;
        if (eStatus != TS_SEEN && eStatus != TS_FORCEDSEEN && eStatus != TS_LOCKED)
        {
            continue;
        }
        int iPriority = threat.GetPriority(fTime, mMyCtrl->mOwner);
        if (iPriority > iBestPriority)
        {
            iBestPriority = iPriority;
            iBest = i;
        }
    }
    return iBest;
}

void UnitThreatManager::RayhitResult(GameObject* pObj, bool bHit)
{
    UpdateThreat(pObj, bHit ? TS_SEEN : TS_UNSEEN);
}

void UnitThreatManager::ForceThreat(GameObject* pObj)
{
    UpdateThreat(pObj, TS_FORCEDSEEN);
}

void UnitThreatManager::LockThreat(GameObject* pObj)
{
    UpdateThreat(pObj, TS_LOCKED);
}

void UnitThreatManager::AudibleResult(GameObject* pObj)
{
    UpdateThreat(pObj, TS_UNKNOWN);
}

void UnitThreatManager::UpdateThreat(GameObject* pObj, ThreatStatus eStatus)
{
    if (!mMyCtrl || !pObj)
    {
        return;
    }

    int iIndex = -1;
    float fTime = GameLoop::GetMissionTime();
    Threat newThreat(pObj, eStatus);
    unsigned char uNewPriority = newThreat.GetPriority(fTime, mMyCtrl->mOwner);

    for (int i = 0; i < MAX_THREATS; ++i)
    {
        if (mThreats[i].mThreatObject == pObj)
        {
            if (eStatus == TS_UNKNOWN && mThreats[i].mThreatStatus > TS_UNKNOWN)
            {
                return;
            }
            iIndex = i;
            break;
        }
    }

    if (iIndex < 0)
    {
        if (eStatus == TS_UNSEEN)
        {
            return;
        }

        int iWorst = -1;
        unsigned char uWorst = uNewPriority;
        for (int i = 0; i < MAX_THREATS; ++i)
        {
            if (!mThreats[i].mThreatObject && uWorst > 0)
            {
                uWorst = 0;
                iWorst = i;
            }
            else if (mThreats[i].GetPriority(fTime, mMyCtrl->mOwner) < uWorst)
            {
                iWorst = i;
                uWorst = mThreats[i].GetPriority(fTime, mMyCtrl->mOwner);
            }
        }
        if (iWorst >= 0)
        {
            iIndex = iWorst;
            mThreats[iIndex].Reset();
        }
        if (iIndex < 0)
        {
            return;
        }
    }

    Threat& threat = mThreats[iIndex];
    threat.mThreatObject = pObj;
    threat.mLastStatusTime = GameLoop::GetMissionTime();
    threat.mThreatStatus = eStatus;
    if (eStatus == TS_SEEN || eStatus == TS_FORCEDSEEN || eStatus == TS_LOCKED)
    {
        threat.mLastSeenTime = GameLoop::GetMissionTime();
        threat.mLastSeenPos = pObj->GetMatrix().GetTranslation();
    }

    if (PlayerControllerPtr(pObj->GetControllable()))
    {
        ControllerManager::RequestControllerUpdateASAP(mMyCtrl);
    }
}

float UnitThreatManager::TimeSinceLastRaytest(const GameObject* pObj) const
{
    for (int i = 0; i < MAX_THREATS; ++i)
    {
        if ((const GameObject*)mThreats[i].mThreatObject == pObj)
        {
            return GameLoop::GetMissionTime() - mThreats[i].mLastStatusTime;
        }
    }
    return FLT_MAX;
}

bool UnitThreatManager::ShouldRaytestUnit(const GameObject* pObj) const
{
    bool bPlayer = false;
    Controllable* pHim = pObj->GetFirstControllable();
    if (pHim && pHim->mCtrl)
    {
        bPlayer = PlayerControllerPtr(pHim->mCtrl) != 0;
    }

    const float fRaytestInterval[5] = { 4.0f, 4.0f, 2.0f, 1.0f, 1.0f };
    if (!bPlayer)
    {
        const GameObject* pVisible = GetVisibleObject();
        if (!pVisible)
        {
            return true;
        }
        bool bVisPlayer = false;
        Controllable* pVisCtl = pVisible->GetFirstControllable();
        if (pVisCtl && pVisCtl->mCtrl)
        {
            bVisPlayer = PlayerControllerPtr(pVisCtl->mCtrl) != 0;
        }
        if (bVisPlayer)
        {
            return false;
        }
    }
    const int iLodState = mMyCtrl->mLodState;
    return TimeSinceLastRaytest(pObj) >= fRaytestInterval[iLodState];
}

}

void AI::UnitThreatManager::AddThreat(GameObject* pObj)
{
    Controllable* pHim = pObj->mControllableList.GetFirst()->_pObject;
    if (pHim && pHim->mPlayerId >= 0)
    {
        if (GetVisibleObject() &&
            GetVisibleObject()->mControllableList.GetFirst()->_pObject &&
            GetVisibleObject()->mControllableList.GetFirst()->_pObject->mPlayerId < 0)
        {
            ControllerManager::RequestControllerUpdateASAP(mMyCtrl);
        }
        UpdateThreat(pObj, AI::TS_SEEN);
    }
    else
    {
        UpdateThreat(pObj, AI::TS_UNKNOWN);
    }
}
