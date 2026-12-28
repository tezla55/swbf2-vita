#include "SpaceAssault.h"

#include <math.h>
#include <stdio.h>
#include <string.h>

#include "AIUtil.h"
#include "CameraManager.h"
#include "Character.h"
#include "Entity.h"
#include "GameObject.h"
#include "HUDElementGroup.h"
#include "HUDElementMap.h"
#include "HUDEvent.h"
#include "HUDGameEvents.h"
#include "NetGame.h"
#include "Team.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Interface/RedGroupElement.h"

namespace
{

inline float GetCurHealth(const GameObject* p) { return p->mCurHealth; }
inline float GetMaxHealth(const GameObject* p) { return p->mMaxHealth; }
inline float GetCurShield(const GameObject* p) { return p->mCurShield; }
inline float GetMaxShield(const GameObject* p) { return p->mMaxShield; }
inline bool IsAlive(const GameObject* p) { return p->IsAlive(); }
inline int GetTeam(const GameObject* p) { return p->GetTeam(); }

inline int GetMapMode(const HUD::ElementMap* pMap)
{
    return pMap->mMode;
}

}

SpaceAssault* SpaceAssault::mInstance;

MemoryPool SpaceAssault::ViewportData::sMemoryPool("SpaceAssault::ViewportData", sizeof(SpaceAssault::ViewportData));

SpaceAssault::ViewportData::ViewportData()
    : team(0), isVisible(false)
{
}

void SpaceAssault::Create()
{
    mInstance = new SpaceAssault;
}

void SpaceAssault::CreateClient()
{
    if (NetGame::IsOneWorld() && !NetGame::IsHost())
    {
        if (mInstance)
        {
            mInstance->DeactivateThread();
            mInstance->ActivateThread(-10, PER_TURN);
        }
    }
}

void SpaceAssault::Destroy()
{
    delete mInstance;
    mInstance = 0;
}

SpaceAssault::SpaceAssault()
    : mpViewportData(0),
      mNumCriticalSystems(0),
      mAreCriticalSystemsDirty(true),
      mbEnabled(false),
      mTeamATT(1),
      mTeamDEF(2),
      mShipBitmapATTHashId(0),
      mShipBitmapDEFHashId(0),
      mShieldBitmapATTHashId(0),
      mShieldBitmapDEFHashId(0),
      mCriticalSystemBitmapATTHashId(0),
      mCriticalSystemBitmapDEFHashId(0),
      mShieldFlashTimerATT(0.0f),
      mShieldFlashTimerDEF(0.0f),
      mLastShieldATT(0.0f),
      mLastShieldDEF(0.0f),
      mWidth(0.0f),
      mHeight(0.0f),
      mpGroupElement(0)
{
    memset(mCriticalSystems, 0, sizeof(mCriticalSystems));
}

SpaceAssault::~SpaceAssault()
{
    delete[] mpViewportData;
}

bool SpaceAssault::IsCriticalSystem(GameObject* pObject) const
{
    if (mbEnabled && NetGame::IsEnabled() && NetGame::IsHost())
    {
        for (int i = 0; i < mNumCriticalSystems; ++i)
        {
            GameObject* pSystem = mCriticalSystems[i].pGameObject;
            if (pSystem && pSystem == pObject)
            {
                return true;
            }
        }
    }
    return false;
}

unsigned int SpaceAssault::GetIsAliveTurnNumber(GameObject* pObject) const
{
    if (mbEnabled && NetGame::IsEnabled() && NetGame::IsHost())
    {
        for (int i = 0; i < mNumCriticalSystems; ++i)
        {
            GameObject* pSystem = mCriticalSystems[i].pGameObject;
            if (pSystem && pSystem == pObject)
            {
                return mCriticalSystems[i].isAliveTurnNumber;
            }
        }
    }
    return 0;
}

bool SpaceAssault::Update(float fDeltaTime)
{
    if (mbEnabled && NetGame::IsEnabled() && NetGame::IsHost())
    {
        for (int i = 0; i < mNumCriticalSystems; ++i)
        {
            CriticalSystemData& system = mCriticalSystems[i];
            if (!system.pGameObject)
            {
                continue;
            }
            if (system.isAlive)
            {
                if (!IsAlive(system.pGameObject))
                {
                    system.isAliveTurnNumber = NetGame::GetTurnNumber();
                    system.isAlive = false;
                }
            }
            else if (IsAlive(system.pGameObject))
            {
                system.isAliveTurnNumber = NetGame::GetTurnNumber();
                system.isAlive = true;
            }
        }
    }

    if (!mbEnabled)
    {
        return true;
    }
    if (NetGame::IsEnabled() && NetGame::IsHost() && NetGame::IsDedicated())
    {
        return true;
    }

    for (int iView = 0; iView < (int)CameraManager::Instance()->GetNumCameras(); ++iView)
    {
        ViewportData& vp = mpViewportData[iView];
        Character* pPlayer = NetGame::GetLocalPlayer(iView);
        if (!pPlayer)
        {
            continue;
        }

        if (mAreCriticalSystemsDirty || vp.team != pPlayer->mTeamNumber || !mpGroupElement ||
            mpGroupElement->GetHeightPixelsFloat() != mHeight ||
            mpGroupElement->GetWidthPixelsFloat() != mWidth)
        {
            vp.team = pPlayer->mTeamNumber;
            InitBitmaps(iView);
        }
        if (!mpGroupElement)
        {
            continue;
        }

        vp.elemShipFriendly.SetColor(Team::GetColorByAffiliation(1));
        vp.elemShipEnemy.SetColor(Team::GetColorByAffiliation(-1));

        for (int i = 0; i < mNumCriticalSystems; ++i)
        {
            CriticalSystemData& system = mCriticalSystems[i];
            RedBitmapElement& marker = vp.elemCriticalSystem[i];
            if (!system.bShowMarker || !IsAlive(system.pGameObject))
            {
                marker.SetColor(RedColor::BLACK);
                continue;
            }

            float fHealth = CalcHealthPercentage(system);
            RedColor color = CalcDamageColor(fHealth);
            if (system.lastHealth > fHealth && system.flashTimer <= 0.0f)
            {
                system.flashTimer = 1.0f;
            }
            if (system.flashTimer > 0.0f)
            {
                color = Interpolate(color, RedColor::WHITE, system.flashTimer);
                system.flashTimer -= fDeltaTime;
            }

            marker.m_color.b = color.b;
            marker.m_color.g = color.g;
            marker.m_color.r = color.r;
            system.lastHealth = fHealth;
        }

        int iFriendly = vp.team;
        bool bFriendlyDone = false;
        bool bEnemyDone = false;
        int iEnemy = (iFriendly == 1) ? 2 : 1;
        for (int i = 0; i < mNumCriticalSystems; ++i)
        {
            CriticalSystemData& system = mCriticalSystems[i];
            int iTeam = system.team;
            if (!iTeam || iTeam > 2)
            {
                continue;
            }
            if (iTeam == iFriendly && bFriendlyDone)
            {
                continue;
            }
            if (iTeam == iEnemy && bEnemyDone)
            {
                continue;
            }

            float fMaxShield = GetMaxShield(system.pGameObject);
            if (fMaxShield <= 0.0001f)
            {
                continue;
            }
            float fCurShield = GetCurShield(system.pGameObject);

            const RedColor empty = { 255, 0, 0, 0 };
            const RedColor full = { 0, 200, 150, 255 };
            RedColor color = Interpolate(empty, full, fCurShield / fMaxShield);

            float* pLastShield = (iTeam == mTeamATT) ? &mLastShieldATT : &mLastShieldDEF;
            float* pFlashTimer = (iTeam == mTeamATT) ? &mShieldFlashTimerATT : &mShieldFlashTimerDEF;
            if (*pLastShield > fCurShield && *pFlashTimer <= 0.0f)
            {
                *pFlashTimer = 1.0f;
            }
            if (*pFlashTimer > 0.0f)
            {
                color = Interpolate(color, RedColor::WHITE, *pFlashTimer);
                *pFlashTimer -= fDeltaTime;
            }
            *pLastShield = GetCurShield(system.pGameObject);

            if (system.team == vp.team)
            {
                vp.elemShieldFriendly.SetColor(color);
                bFriendlyDone = true;
            }
            else if (system.team == iEnemy)
            {
                vp.elemShieldEnemy.SetColor(color);
                bEnemyDone = true;
            }
            else if (bFriendlyDone && bEnemyDone)
            {
                break;
            }
        }

        HUD::ElementMap* pMap = HUD::ElementMap::FindByPlayerIndex(iView);
        if (pMap)
        {
            if (GetMapMode(pMap) == HUD::ElementMap::mode_Small)
            {
                if (!vp.isVisible)
                {
                    vp.isVisible = true;
                    HUD::Event event(HUD::GameEvents::gPlayerEvents[iView].spaceAssaultStatus, true);
                    event.Send();
                }
            }
            else if (vp.isVisible)
            {
                vp.isVisible = false;
                HUD::Event event(HUD::GameEvents::gPlayerEvents[iView].spaceAssaultStatusDisable, true);
                event.Send();
            }
        }
    }

    mAreCriticalSystemsDirty = false;
    return true;
}

void SpaceAssault::AddCriticalSystem(const char* pName, short pointValue, float hudPosX,
                                     float hudPosY, bool bShowMarker)
{
    if (mNumCriticalSystems >= MAX_CRITICAL_SYSTEMS)
    {
        return;
    }

    unsigned int uNameHashId = PblHash(pName);
    EntityEx* pEntity = EntityEx::Find(uNameHashId);
    if (!pEntity)
    {
        return;
    }

    CriticalSystemData& system = mCriticalSystems[mNumCriticalSystems];
    system.pointValue = pointValue;
    system.hudPosX = hudPosX;
    system.nameHashId = uNameHashId;
    system.hudPosY = hudPosY;
    system.bShowMarker = bShowMarker;
    system.pGameObject = pEntity->GetGameObject();
    if (system.pGameObject)
    {
        system.team = GetTeam(system.pGameObject);
        ++mNumCriticalSystems;
        mAreCriticalSystemsDirty = true;
    }
}

void SpaceAssault::LinkCriticalSystems(unsigned int* const pNameHashIds, int iCount)
{
    CriticalSystemData* pPrev = FindCriticalSystemData(pNameHashIds[0]);
    if (!pPrev)
    {
        return;
    }

    for (int i = 1; i < iCount; ++i)
    {
        CriticalSystemData* pNext = FindCriticalSystemData(pNameHashIds[i]);
        pPrev->pNextLinkedSystem = pNext;
        pPrev = pNext;
        if (!pPrev)
        {
            return;
        }
        pPrev->bShowMarker = false;
    }
    pPrev->pNextLinkedSystem = 0;
}

short SpaceAssault::GetPointValue(unsigned int uNameHashId, Character* pCharacter)
{
    if (!pCharacter || !uNameHashId)
    {
        return 0;
    }

    short value = 0;
    for (int i = 0; i < mNumCriticalSystems; ++i)
    {
        if (mCriticalSystems[i].nameHashId == uNameHashId)
        {
            value = mCriticalSystems[i].pointValue;
            break;
        }
    }

    EntityEx* pEntity = EntityEx::mIdMap.Find(uNameHashId);
    if (pEntity && GetTeam(pEntity->GetGameObject()) == pCharacter->mTeamNumber)
    {
        value = -value;
    }
    return value;
}

void SpaceAssault::Enable(bool bEnable)
{
    mbEnabled = bEnable;
    if (bEnable)
    {
        ActivateThread(0, PER_LOCAL_TURN);
    }
    else
    {
        DeactivateThread();
    }

    if (!mpViewportData && bEnable)
    {
        ViewportData::SetupMemoryPool(1, ViewportData::sMemoryPool.GetSize(),
                                      ViewportData::sMemoryPool.GetGrow());
        mpViewportData = new ViewportData[1];
    }
}

void SpaceAssault::SetTeamNumbers(int iTeamATT, int iTeamDEF)
{
    mTeamATT = iTeamATT;
    mTeamDEF = iTeamDEF;
    mAreCriticalSystemsDirty = true;
}

void SpaceAssault::SetHUDBitmaps(unsigned int uShipATT, unsigned int uShipDEF,
                                 unsigned int uShieldATT, unsigned int uShieldDEF,
                                 unsigned int uCriticalSystemATT, unsigned int uCriticalSystemDEF)
{
    mShipBitmapATTHashId = uShipATT;
    mShipBitmapDEFHashId = uShipDEF;
    mShieldBitmapATTHashId = uShieldATT;
    mShieldBitmapDEFHashId = uShieldDEF;
    mCriticalSystemBitmapATTHashId = uCriticalSystemATT;
    mCriticalSystemBitmapDEFHashId = uCriticalSystemDEF;
    mAreCriticalSystemsDirty = true;
}

void SpaceAssault::InitBitmaps(int iViewport)
{
    ViewportData& vp = mpViewportData[iViewport];

    char acName[64];
    _snprintf(acName, sizeof(acName), "player%dspaceassaultgroup", iViewport + 1);
    HUD::Element* pElement = HUD::Element::FindByHashID(PblHash(acName));
    if (!pElement || !pElement->GetRedInterfaceElement().IsGroup())
    {
        return;
    }

    mpGroupElement = (HUD::ElementGroup*)pElement;
    RedGroupElement& group = (RedGroupElement&)pElement->GetRedInterfaceElement();
    mWidth = mpGroupElement->GetWidthPixelsFloat();
    mHeight = mpGroupElement->GetHeightPixelsFloat();

    vp.elemShipFriendly.SetPosition(mWidth * 0.5f, 0.0f);
    vp.elemShipFriendly.SetRect(mWidth * 0.5f, mHeight, RedBitmapElement::BITMAP_HALIGN_LEFT,
                                RedBitmapElement::BITMAP_VALIGN_TOP);
    vp.elemShieldFriendly.SetPosition(mWidth * 0.5f, 0.0f);
    vp.elemShieldFriendly.SetRect(mWidth * 0.5f, mHeight, RedBitmapElement::BITMAP_HALIGN_LEFT,
                                  RedBitmapElement::BITMAP_VALIGN_TOP);
    vp.elemShipEnemy.SetPosition(0.0f, 0.0f);
    vp.elemShipEnemy.SetRect(mWidth * 0.5f, mHeight, RedBitmapElement::BITMAP_HALIGN_LEFT,
                             RedBitmapElement::BITMAP_VALIGN_TOP);
    vp.elemShieldEnemy.SetPosition(0.0f, 0.0f);
    vp.elemShieldEnemy.SetRect(mWidth * 0.5f, mHeight, RedBitmapElement::BITMAP_HALIGN_LEFT,
                               RedBitmapElement::BITMAP_VALIGN_TOP);

    for (int i = 0; i < mNumCriticalSystems; ++i)
    {
        CriticalSystemData& system = mCriticalSystems[i];
        RedBitmapElement& marker = vp.elemCriticalSystem[i];
        marker.SetPosition(system.team == vp.team ? system.hudPosX * (mWidth * 0.5f) + mWidth * 0.5f
                                                  : mWidth * 0.5f * system.hudPosX,
                           mHeight * system.hudPosY);
        marker.SetRect(mWidth * 0.15f, mHeight * 0.15f, RedBitmapElement::BITMAP_HALIGN_CENTER,
                       RedBitmapElement::BITMAP_VALIGN_CENTER);
    }

    group.RemoveElement(&vp.elemShipFriendly);
    group.RemoveElement(&vp.elemShipEnemy);
    group.RemoveElement(&vp.elemShieldFriendly);
    group.RemoveElement(&vp.elemShieldEnemy);
    group.AddElement(&vp.elemShipFriendly);
    group.AddElement(&vp.elemShipEnemy);
    group.AddElement(&vp.elemShieldFriendly);
    group.AddElement(&vp.elemShieldEnemy);
    for (int i = 0; i < MAX_CRITICAL_SYSTEMS; ++i)
    {
        group.RemoveElement(&vp.elemCriticalSystem[i]);
        group.AddElement(&vp.elemCriticalSystem[i]);
    }

    if (vp.team == mTeamATT)
    {
        vp.elemShipFriendly.SetTexture(mShipBitmapATTHashId);
        vp.elemShieldFriendly.SetTexture(mShieldBitmapATTHashId);
        vp.elemShipEnemy.SetTexture(mShipBitmapDEFHashId);
        vp.elemShieldEnemy.SetTexture(mShieldBitmapDEFHashId);
    }
    else if (vp.team == mTeamDEF)
    {
        vp.elemShipFriendly.SetTexture(mShipBitmapDEFHashId);
        vp.elemShieldFriendly.SetTexture(mShieldBitmapDEFHashId);
        vp.elemShipEnemy.SetTexture(mShipBitmapATTHashId);
        vp.elemShieldEnemy.SetTexture(mShieldBitmapATTHashId);
    }

    for (int i = 0; i < mNumCriticalSystems; ++i)
    {
        RedBitmapElement& marker = vp.elemCriticalSystem[i];
        if (mCriticalSystems[i].team == mTeamATT)
        {
            marker.SetTexture(mCriticalSystemBitmapATTHashId);
        }
        else if (mCriticalSystems[i].team == mTeamDEF)
        {
            marker.SetTexture(mCriticalSystemBitmapDEFHashId);
        }
    }

    vp.elemShipFriendly.Enable(true);
    vp.elemShipFriendly.SetZOrder(50);
    vp.elemShipEnemy.Enable(true);
    vp.elemShipEnemy.SetZOrder(50);
    vp.elemShieldFriendly.Enable(true);
    vp.elemShieldFriendly.SetZOrder(49);
    vp.elemShieldEnemy.Enable(true);
    vp.elemShieldEnemy.SetZOrder(49);

    for (int i = 0; i < mNumCriticalSystems; ++i)
    {
        RedBitmapElement& marker = vp.elemCriticalSystem[i];
        if (mCriticalSystems[i].bShowMarker)
        {
            marker.Enable(true);
        }
        else
        {
            marker.Enable(false);
        }
        marker.SetZOrder(48);
    }
}

float SpaceAssault::CalcHealthPercentage(CriticalSystemData& data)
{
    float fCur = 0.0f;
    float fMax = 0.0f;
    for (CriticalSystemData* p = &data; p; p = p->pNextLinkedSystem)
    {
        fCur += GetCurHealth(p->pGameObject);
        fMax += GetMaxHealth(p->pGameObject);
    }
    if (fMax > 0.0f)
    {
        return fCur / fMax;
    }
    return 0.0f;
}

SpaceAssault::CriticalSystemData* SpaceAssault::FindCriticalSystemData(unsigned int uNameHashId)
{
    for (int i = 0; i < MAX_CRITICAL_SYSTEMS; ++i)
    {
        CriticalSystemData* pData = &mCriticalSystems[i];
        if (!pData->nameHashId)
        {
            break;
        }
        if (pData->nameHashId == uNameHashId)
        {
            return pData;
        }
    }
    return 0;
}

bool SpaceAssault::IsOkForRandom(const CriticalSystemData& data, int iTeam)
{
    return data.nameHashId && data.team == iTeam && data.bShowMarker && data.pGameObject &&
           GetCurHealth(data.pGameObject) > 0.0f;
}

GameObject* SpaceAssault::GetRandomCritSys(const Team* pTeam, float fBias) const
{
    int iTeam = pTeam->mTeamNumber;
    int iCount = 0;
    for (int i = 0; i < mNumCriticalSystems; ++i)
    {
        if (IsOkForRandom(mCriticalSystems[i], iTeam))
        {
            ++iCount;
        }
    }
    if (!iCount)
    {
        return 0;
    }

    float fRandom = AIUtil::GetRandomFloat(0.0f, 1.0f);
    fRandom = fmodf(fRandom * fRandom + fBias, 1.0f);
    int iPick = (int)(fRandom * (float)iCount);
    for (int i = 0; i < mNumCriticalSystems; ++i)
    {
        if (IsOkForRandom(mCriticalSystems[i], iTeam) && --iPick < 0)
        {
            return mCriticalSystems[i].pGameObject;
        }
    }
    return 0;
}

RedColor SpaceAssault::CalcDamageColor(float fHealth)
{
    if (fHealth > 0.5f)
    {
        return Interpolate(RedColor::YELLOW, RedColor::GREEN, (fHealth - 0.5f) * 2.0f);
    }
    return Interpolate(RedColor::RED, RedColor::YELLOW, fHealth * 2.0f);
}
