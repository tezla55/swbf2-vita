#include "WeaponDisguise.h"
#include "AIUtil.h"
#include "Controllable.h"
#include "GameObject.h"
#include "NetGame.h"
#include "SoldierAnimationBank.h"
#include "Team.h"
#include "Trigger.h"
#include "PebbleFL/Common/PblHeap.h"
#include "PebbleFL/Common/PblList.h"
#include "RedEngineFL/Memory/RedMemoryPool.h"
#include <new>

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

namespace TeamManager
{
int GetObjectsInRange(const PblVector3& vPos, float fRange, GameObject** const ppObjects, int iMax,
                      const GameObject* pObject, AI::AIAffil eAffil);
}

PblHash WeaponDisguiseClass::rttiHashWeaponDisguiseClass("WeaponDisguiseClass");

const char WeaponDisguiseClass::rttiNameWeaponDisguiseClass[] = "WeaponDisguiseClass";

WeaponDisguiseClass::WeaponDisguiseClass(unsigned int uHash)
    : WeaponClass(uHash)
{
    mTargetSides = 0;
    mTargetTypes = 0;
    mAITargetTypes = 0;
}

WeaponDisguiseClass::WeaponDisguiseClass(WeaponDisguiseClass* pBase, unsigned int uHash)
    : WeaponClass(pBase, uHash)
{
}

WeaponDisguiseClass::~WeaponDisguiseClass()
{
}

void WeaponDisguiseClass::SetProperty(unsigned int uProperty, const char* pszValue)
{
    if (uProperty == 0x8DA6FEC5  )
    {
        return;
    }
    WeaponClass::SetProperty(uProperty, pszValue);
}

WeaponClass* WeaponDisguiseClass::Derive(unsigned int uHash)
{
    return new WeaponDisguiseClass(this, uHash);
}

PblHash WeaponDisguise::rttiHashWeaponDisguise("WeaponDisguise");

const char WeaponDisguise::rttiNameWeaponDisguise[] = "WeaponDisguise";

WeaponDisguise::WeaponDisguise(const WeaponDisguiseClass* pClass, const WeaponDesc& desc)
    : Weapon(pClass, desc)
{
    mSavedOwnerModel = 0;
    mOtherTeam = 0;
    m_eState = STATE_OFF;
}

WeaponDisguise::~WeaponDisguise()
{
}

void WeaponDisguise::Select(unsigned int uFlags, bool bOffhand)
{
    Weapon::Select(uFlags, bOffhand);
    mOtherTeam = Team::GetPtr(3 - mOwner->GetGameObject()->GetTeam());
}

void WeaponDisguise::Deselect(unsigned int uFlags, bool bOffhand)
{
    if (m_eState != STATE_OFF)
    {
        InputToggleDisguise();
    }
    Weapon::Deselect(uFlags, bOffhand);
}

void WeaponDisguise::EnterIdle()
{
    Weapon::EnterIdle();
}

bool WeaponDisguise::UpdateIdle(float fDeltaTime)
{
    return Weapon::UpdateIdle(fDeltaTime);
}

void WeaponDisguise::ExitIdle()
{
    Weapon::ExitIdle();
}

void WeaponDisguise::EnterFire()
{
    InputToggleDisguise();
    Weapon::EnterFire();
}

bool WeaponDisguise::UpdateFire(float fDeltaTime)
{
    return Weapon::UpdateFire(fDeltaTime);
}

void WeaponDisguise::ExitFire()
{
    Weapon::ExitFire();
}

bool WeaponDisguise::CheckFire() const
{
    return mTrigger && mTrigger->IsPressed();
}

bool WeaponDisguise::CheckReload() const
{
    return false;
}

bool WeaponDisguise::CheckEmpty() const
{
    return false;
}

bool WeaponDisguise::FireDone() const
{
    return mTrigger->m_uiButtonState == Trigger::BUTTONSTATE_RELEASED;
}

void WeaponDisguise::InputToggleDisguise()
{
    switch (m_eState)
    {
    case STATE_OFF:
        StartRaisingDisguise();
        FinishRaisingDisguise();
        break;
    case STATE_ON:
        StartDroppingDisguise();
    default:
        FinishDroppingDisguise();
        break;
    }
}

void WeaponDisguise::StartRaisingDisguise()
{
    mSavedOwnerModel = mOwner->GetGameObject()->GetModel();
}

void WeaponDisguise::FinishRaisingDisguise()
{
    GameObjectClass* pDisguise = mOtherTeam->GetClassPtr(0);
    mOwner->GetGameObject()->SetModel(pDisguise->GetModel());
    mRenderClass = pDisguise->GetWeaponClass(0);
    mSoldierAnimationMap = SoldierAnimationBank::INVALID_MAP;
    if (mRenderClass->mSoldierAnimationWeapon != -1 && mOwner &&
        mOwner->GetSoldierAnimationBank() != SoldierAnimationBank::INVALID_BANK)
    {
        mSoldierAnimationMap = SoldierAnimationBank::FindMap(
            mOwner->GetSoldierAnimationBank(),
            (SoldierAnimationBank::WEAPON)mRenderClass->mSoldierAnimationWeapon);
    }
    if (mSoldierAnimationMap == SoldierAnimationBank::INVALID_MAP)
    {
        mSoldierAnimationMap = 0;
    }

    if (!NetGame::IsEnabled() || !NetGame::IsClient())
    {
        WhoTwiggedMe();
    }

    mOwner->GetGameObject()->SetPerceivedTeam(mOtherTeam->mTeamNumber);
    m_eState = STATE_ON;
}

void WeaponDisguise::StartDroppingDisguise()
{
    mOwner->GetGameObject()->SetPerceivedTeam(mOwner->GetGameObject()->GetTeam());
    AIUtil::ResetSpied(mOwner->mCharacter);
}

void WeaponDisguise::FinishDroppingDisguise()
{
    mOwner->GetGameObject()->SetModel(mSavedOwnerModel);
    mRenderClass = mStart;
    mSoldierAnimationMap = SoldierAnimationBank::INVALID_MAP;
    if (mRenderClass->mSoldierAnimationWeapon != -1 && mOwner &&
        mOwner->GetSoldierAnimationBank() != SoldierAnimationBank::INVALID_BANK)
    {
        mSoldierAnimationMap = SoldierAnimationBank::FindMap(
            mOwner->GetSoldierAnimationBank(),
            (SoldierAnimationBank::WEAPON)mRenderClass->mSoldierAnimationWeapon);
    }
    if (mSoldierAnimationMap == SoldierAnimationBank::INVALID_MAP)
    {
        mSoldierAnimationMap = 0;
    }
    mSavedOwnerModel = 0;
    m_eState = STATE_OFF;
}

typedef PblHeap<const Controllable*, float> TwiggerHeap;

template void PblHeap<const Controllable*, float>::Pop();

template int PblHeap<const Controllable*, float>::FindLowest();

void WeaponDisguise::WhoTwiggedMe()
{
    GameObject* pMe = mOwner->GetGameObject();
    PblVector3 vPos = pMe->GetMatrix().GetTranslation();
    TwiggerHeap heap(5, 6400.0f, 0);

    GameObject* apObjects[30];
    const int iCount = TeamManager::GetObjectsInRange(vPos, 40.0f, apObjects, 30, pMe, AI::AFFIL_ENEMY);
    GameObject* pObject = 0;
    for (int i = 0; i < iCount; ++i)
    {
        pObject = apObjects[i];
        if (!pObject->IsAlive())
        {
            continue;
        }
        for (PblList<Controllable>::Itor it(pObject->GetControllableList()); (Controllable*)it; ++it)
        {
            const Controllable* pWatcher = it;
            if (!pWatcher->mCharacter)
            {
                continue;
            }
            float fDistSq = -1.0f;
            if (!AIUtil::CanPotentiallySee(pWatcher, pMe, &fDistSq))
            {
                continue;
            }
            float fKey = 6400.0f - fDistSq;
            if (heap.IsFull())
            {
                const int iLowest = heap.FindLowest();
                if (fKey > heap.Value(iLowest))
                {
                    heap.ReplaceLowest(pWatcher, fKey, iLowest);
                }
            }
            else
            {
                heap.Push(pWatcher, fKey);
            }
        }
    }

    Character* pMyCharacter = mOwner->mCharacter;
    while (!heap.IsEmpty())
    {
        const Controllable* pWatcher = heap.Get(0);
        heap.Pop();
        if (AIUtil::CanSee(mOwner, pObject, &vPos))
        {
            AIUtil::AddSpied(pMyCharacter, pWatcher->mCharacter);
        }
    }
}

Weapon* WeaponDisguiseClass::Build(const WeaponDesc& desc)
{
    PostLoadInit();
    return new WeaponDisguise(this, desc);
}
