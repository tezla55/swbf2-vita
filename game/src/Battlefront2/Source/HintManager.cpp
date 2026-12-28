#include <d3dx9math.h>
#include "HintManager.h"

#include <float.h>
#include <stdio.h>

#include "PebbleFL/Common/PblMatrix.h"

#include "AIUtil.h"
#include "CombatUtil.h"
#include "CommandPost.h"
#include "CommandPostManager.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "TreeGrid.h"
#include "UnitController.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"

#include "AIGoalManager.h"
#include "ListPool.h"
#include "PebbleFL/Common/PblHeap.h"
#include "NetGame.h"
#include "TeamManager.h"

MemoryPool BaseHint::sMemoryPool("BaseHint", sizeof(BaseHint));

extern int WORLD_EXTENTS;

void HintManager::AddHint(BaseHint* pHint)
{
    if (pHint->GetType() == BaseHint::HINT_LAND && !pHint->GetCommandPost())
    {
        const PblVector3 vPos = pHint->GetCollisionCenter();
        const CommandPost* pBest = 0;
        float fBestDistSq = FLT_MAX;
        for (int i = 0; i < CommandPostManager::Instance()->GetCount(); ++i)
        {
            const CommandPost* pPost = CommandPostManager::Instance()->FindPostFromIndex(i);
            const PblVector3& vPost = pPost->GetMatrix().GetTranslation();
            const float fDX = vPost.x - vPos.x;
            const float fDY = vPost.y - vPos.y;
            const float fDZ = vPost.z - vPos.z;
            const float fDistSq = fDY * fDY + fDX * fDX + fDZ * fDZ;
            if (fDistSq < fBestDistSq)
            {
                fBestDistSq = fDistSq;
                pBest = pPost;
            }
        }
        pHint->SetCommandPost(pBest);
    }

    pHint->SetCollisionCenter(pHint->GetCollisionCenter());
    pHint->SetCollisionRadius(1.0f);
    sHints->Add(pHint, pHint->GetCollisionCenter(), pHint->GetCollisionRadius());
}

void HintManager::Initialize()
{
    sHints = new TreeGrid(PblVector3(-(float)WORLD_EXTENTS, 0.0f, -(float)WORLD_EXTENTS),
                          PblVector3((float)WORLD_EXTENTS, 0.0f, (float)WORLD_EXTENTS), 16.0f);
}

BaseHint::BaseHint(const HintDesc& desc, Type eType)
    : TreeGridObject(-1),
      mForward(desc.mMatrix.GetZAxis())
{
    SetCollisionCenter(desc.mMatrix.GetTranslation());
    mType = eType;
    mPrimaryStance = 1;
    mSecondaryStance = 1;
    mSidestep = 0;
}

BaseHint::Type BaseHint::GetType() const
{
    return (Type)mType;
}

float BaseHint::GetReserveTime() const
{
    return mType == HINT_MINE ? 10.0f : -1.0f;
}

bool BaseHint::IsReserved(int iTeam) const
{
    return mReserve.IsReserved(iTeam, GetReserveTime());
}

void BaseHint::Reserve(const GameObject* pObj) const
{
    const_cast<ReserveObject&>(mReserve).Reserve(pObj);
}

void BaseHint::Unreserve(const GameObject* pObj) const
{
    const_cast<ReserveObject&>(mReserve).Unreserve(pObj);
}

const PblVector3& BaseHint::GetZAxis() const
{
    return mForward;
}

void BaseHint::SetReserveDelay(const GameObject* pObj, float fDelay) const
{

    (void)pObj;
    const_cast<ReserveObject&>(mReserve).SetReserveDelay(0, fDelay);
}

PblMatrix BaseHint::BuildMatrix() const
{
    PblMatrix mat;
    const PblVector3& vPos = GetCollisionCenter();
    mat.SetTranslation(vPos);
    mat[2] = mForward;
    mat.m[2][3] = 0.0f;

    const PblVector3 vUp(0.0f, 1.0f, 0.0f);
    const PblVector3 vRight = CrossProduct(mForward, vUp);
    PblVector3 vX;
    D3DXVec3Normalize(reinterpret_cast<D3DXVECTOR3*>(&vX), reinterpret_cast<const D3DXVECTOR3*>(&vRight));
    mat[0] = vX;
    mat.m[0][3] = 0.0f;

    mat[1] = CrossProduct(mForward, mat[0]);
    mat.m[1][3] = 0.0f;
    return mat;
}

const CommandPost* BaseHint::GetCommandPost() const
{
    return 0;
}

ControllableHeight BaseHint::GetRandomStance(char cStanceMask) const
{
    int iStance;
    do
        iStance = AIUtil::GetRandomInt(0, 2);
    while (!((1 << iStance) & cStanceMask));
    return (ControllableHeight)iStance;
}

ControllableHeight BaseHint::GetRandomPrimaryStance() const
{
    return GetRandomStance(mPrimaryStance);
}

ControllableHeight BaseHint::GetRandomSecondaryStance() const
{
    return GetRandomStance(mSecondaryStance);
}

bool BaseHint::HasSidestep() const
{
    return (unsigned short)mSidestep > (unsigned short)0;
}

BaseHint::Sidestep BaseHint::GetRandomSidestep() const
{
    if (!HasSidestep())
    {
        return STEP_LEFT;
    }
    int iStep;
    do
        iStep = AIUtil::GetRandomInt(0, 1);
    while (!((1 << iStep) & mSidestep));
    return (Sidestep)iStep;
}

bool ReserveObject::IsReserved(int iTeam, float fDelay) const
{
    const float fNow = GameLoop::GetMissionTime();
    float fWait = 2.0f;
    if (fDelay >= 0.0f)
    {
        fWait = fDelay;
    }
    return GetReserveTime(iTeam) + fWait > fNow;
}

float ReserveObject::GetReserveTime(int  ) const
{
    return mReserveTime;
}

void ReserveObject::Reserve(const GameObject* pObj)
{
    mReserver = pObj;
    mReserveTime = GameLoop::GetMissionTime();
}

SnipeHint::SnipeHint(const HintDesc& desc)
    : BaseHint(desc, HINT_SNIPE)
{
}

CoverHint::CoverHint(const HintDesc& desc)
    : BaseHint(desc, HINT_COVER)
{
}

FortificationHint::FortificationHint(const HintDesc& desc)
    : BaseHint(desc, HINT_FORTIFICATION)
{
}

VehicleCoverHint::VehicleCoverHint(const HintDesc& desc)
    : BaseHint(desc, HINT_VEHICLECOVER)
{
}

PatrolHint::PatrolHint(const HintDesc& desc)
    : BaseHint(desc, HINT_PATROL)
{
}

JetJumpHint::JetJumpHint(const HintDesc& desc)
    : BaseHint(desc, HINT_JETJUMP)
{
}

MinefieldHint::MinefieldHint(const HintDesc& desc)
    : BaseHint(desc, HINT_MINE)
{
}

LandHint::LandHint(const HintDesc& desc)
    : BaseHint(desc, HINT_LAND)
{
}

void BaseHint::SetCommandPost(const CommandPost*  )
{
}

void BaseHint::SetProperty(unsigned int uProperty, const char* pszValue)
{
    switch (uProperty)
    {
    case 0x844CCDB4:
        SetCommandPost(CommandPostManager::Instance()->FindPost(pszValue));
        break;
    case 0xBF0F1CD1:
    {
        int iValue;
        sscanf(pszValue, "%d", &iValue);
        int iStance = iValue & 3;
        if (iStance > 0)
        {
            mPrimaryStance = iStance;
        }
        break;
    }
    case 0x92C05A59:
    {
        int iValue;
        sscanf(pszValue, "%d", &iValue);
        int iStance = iValue & 7;
        if ((iStance & 3) > 0)
        {
            mSecondaryStance = iStance;
        }
        mSidestep = iValue >> 3;
        break;
    }
    }
}

namespace HintManager
{

struct HintList : public TreeGridCallbackData
{
    HintList(const GameObject* pMe, int iTypes, int iMaxHints, const BaseHint** ppHints)
        : mCount(0), mMaxHints(iMaxHints), mHints(ppHints), mTypes(iTypes), mMe(pMe)
    {
    }

    int mCount;
    int mMaxHints;
    const BaseHint** mHints;
    int mTypes;
    const GameObject* mMe;
};

bool GenerateHintListCallback(const TreeGridObject* pObject, TreeGridCallbackData* pData, float&  )
{
    const BaseHint* pHint = (const BaseHint*)pObject;
    HintList* pList = (HintList*)pData;
    if ((pHint->GetType() & pList->mTypes) > 0 &&
        (!pList->mMe || AIUtil::IsHintAvailable(pList->mMe, pHint)))
    {
        if (pList->mCount < pList->mMaxHints)
        {
            pList->mHints[pList->mCount++] = pHint;
        }
        else
        {
            return false;
        }
    }
    return true;
}

int RequestHintsCommon(int iType, const UnitController* pController,
                       const PblVector3& vPos, int iRadius, int iMaxHints,
                       const BaseHint** ppHints)
{
    const GameObject* pMe = 0;
    if (pController)
    {

        const Controllable* pOwner = pController->mOwner;
        if (pOwner)
        {
            for (int i = 0; i < pOwner->GetWeaponCount(); ++i)
            {
                if (CombatUtil::GetWeaponLabel(pOwner->GetWeaponPtr(i)) == WeaponClass::MELEE)
                {
                    return 0;
                }
            }
        }
        pMe = pController->GetMe()->GetGameObject();
        if (pOwner && pOwner->GetControllableClass()->mIgnoreHintNodes)
        {
            return 0;
        }
    }

    const float fRadius = (float)iRadius;
    const PblVector3 vMin(vPos.x - fRadius, vPos.y - fRadius, vPos.z - fRadius);
    const PblVector3 vMax(vPos.x + fRadius, vPos.y + fRadius, vPos.z + fRadius);
    HintList list(pMe, iType, iMaxHints, ppHints);
    sHints->CallbackOnRect(vMin, vMax, HintManager::GenerateHintListCallback, &list);
    return list.mCount;
}

static int RequestCPHintsCommon(const UnitController* pController, int iType, const CommandPost* pPost,
                                int iMaxHints, const BaseHint** ppHints)
{

    static const BaseHint* pCPHints[50];
    int iCount = RequestHintsCommon(iType, pController, AIUtil::GetCommandPostPos(pPost), 300, 50, pCPHints);
    int iFound = 0;
    for (int i = 0; i < iCount && iFound < iMaxHints; ++i)
    {
        const CommandPost* pHintPost = pCPHints[i]->GetCommandPost();
        if (pHintPost && pHintPost == pPost)
        {
            ppHints[iFound++] = pCPHints[i];
        }
    }
    return iFound;
}

int RequestSnipeHints(const UnitController* pController, const PblVector3& vPos,
                      int iRadius, int iMaxHints, const BaseHint** ppHints)
{
    return RequestHintsCommon(BaseHint::HINT_SNIPE, pController, vPos, iRadius, iMaxHints, ppHints);
}

int RequestCoverHints(const UnitController* pController, const PblVector3& vPos,
                      int iRadius, int iMaxHints, const BaseHint** ppHints)
{
    return RequestHintsCommon(BaseHint::HINT_COVER, pController, vPos, iRadius, iMaxHints, ppHints);
}

int RequestPatrolHints(const UnitController* pController, const CommandPost* pPost,
                       int iMaxHints, const BaseHint** ppHints)
{
    return RequestCPHintsCommon(pController, BaseHint::HINT_PATROL, pPost, iMaxHints, ppHints);
}

int RequestMinefieldHints(const UnitController* pController, const PblVector3& vPos,
                          int iArg3, int iArg4, const BaseHint** ppHints)
{
    int iCount = RequestHintsCommon(16  , pController, vPos,
                                    iArg3, iArg4, ppHints);

    int i = 0;
    const int iTeam = pController->GetMe()->GetGameObject()->GetTeam();

    if (iCount > 0)
    {
        const BaseHint** ppLast = &ppHints[iCount - 1];
        do
        {
            const CommandPost* const pTest = ppHints[i]->GetCommandPost();
            if (pTest == 0 || pTest->CanTeamSpawnHere(iTeam))
            {
                ++i;
            }
            else
            {
                --iCount;
                ppHints[i] = *ppLast--;
            }
        } while (i < iCount);
    }
    return iCount;
}

int RequestFortificationHints(const UnitController* pController, const PblVector3& vPos,
                              int iArg3, int iArg4, const BaseHint** ppHints)
{
    return RequestHintsCommon(BaseHint::HINT_FORTIFICATION, pController, vPos,
                              iArg3, iArg4, ppHints);
}

int RequestVehicleCoverHints(const UnitController* pController, const PblVector3& vPos,
                             int iArg3, int iArg4, const BaseHint** ppHints)
{
    return RequestHintsCommon(BaseHint::HINT_VEHICLECOVER, pController, vPos,
                              iArg3, 30, ppHints);
}

}

namespace HintManager
{

int RequestJetJumpHints(const UnitController* pController, const PblVector3& vPos,
                        int iArg3, int iArg4, const BaseHint** ppHints)
{
    return RequestHintsCommon(BaseHint::HINT_JETJUMP, pController, vPos, iArg3, iArg4, ppHints);
}

int RequestLandHints(const UnitController* pController, const PblVector3& vPos,
                     int iArg3, int iArg4, const BaseHint** ppHints, bool bGotoNonOwnedCP)
{
    int iCount = RequestHintsCommon(BaseHint::HINT_LAND, pController, vPos, iArg3, iArg4, ppHints);

    int i = 0;
    const int iTeam = pController->GetMe()->GetGameObject()->GetTeam();

    if (iCount > 0)
    {
        const BaseHint** ppLast = &ppHints[iCount - 1];
        for (; i < iCount;)
        {
            const BaseHint* pHint = ppHints[i];
            const CommandPost* const pPost = pHint->GetCommandPost();
            if (pPost)
            {
                const bool bOwned = pPost->CanTeamSpawnHere(iTeam);
                if ((bGotoNonOwnedCP && !bOwned) || (!bGotoNonOwnedCP && bOwned))
                {
                    if (!(pHint->GetCollisionCenter().y > vPos.y))
                    {
                        ++i;
                        continue;
                    }
                }
            }
            --iCount;
            ppHints[i] = *ppLast--;
        }
    }
    return iCount;
}

}

namespace HintManager
{

void Reset()
{
    sHints = 0;
}
}

TreeGrid* sHints;
