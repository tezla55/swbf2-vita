#include "PebbleFL/Common/PblMath.h"
#include "TeamManager.h"
#include "GameObject.h"
#include "NetGame.h"
#include "Team.h"
#include "AIUtil.h"
#include <math.h>
#include "NetGame.h"
#include "TeamManager.h"
extern "C" int g_r0SimFast;

static TeamManager::ObjCacheData sTeamList[8][600];

static int sMemberCount[8];

int sUnmatchedRemovalCount = 1;

static bool sDirty[8];

namespace TeamManager
{
void Init();
}

void TeamManager::Init()
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    for (int i = 0; i < 8; ++i)
    {
        sDirty[i] = true;
        sMemberCount[i] = 0;
    }
}

void TeamManager::UpdatePositions()
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    for (int i = 0; i < 8; ++i)
    {
        sDirty[i] = true;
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

namespace TeamManager
{

static void UpdatePositionsInternal(int iTeam)
{
    for (int i = 0; i < sMemberCount[iTeam]; ++i)
    {
        if (g_r0SimFast && i + 4 < sMemberCount[iTeam])
        {
            const GameObject* pNext = sTeamList[iTeam][i + 4].mObj.mObject;
            if (pNext)
            {
                __builtin_prefetch(pNext);
                __builtin_prefetch(&((const CollisionObject*)pNext)->mStackPtr);
            }
        }
        ObjCacheData& rData = sTeamList[iTeam][i];
        if (GameObject* pObject = rData.mObj)
        {
            rData.mSphere = pObject->GetCollisionObject()->GetCollisionSphere();
        }
    }
    sDirty[iTeam] = false;
}

int sGetObjectsInRange(const PblVector3& vPos, float fRange, GameObject** const ppObjects, int iMax,
                       const Team* pTeam, int iAffilMask, const GameObject* pIgnore)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }

    int iCount = 0;
    for (int iTeam = 0; iTeam < 8; ++iTeam)
    {
        const int iAffil = pTeam ? pTeam->GetAffiliation(iTeam) : 0;
        if (!(iAffilMask & (1 << (iAffil + 1))))
        {
            continue;
        }
        if (sDirty[iTeam])
        {
            UpdatePositionsInternal(iTeam);
        }
        for (int i = 0; i < sMemberCount[iTeam]; ++i)
        {

            if (g_r0SimFast)
            {
                __builtin_prefetch((const char*)&sTeamList[iTeam][i] + 96);
                const float fReach = sTeamList[iTeam][i].mSphere.GetRadius() + fRange;
                if (!(fReach * fReach > SquaredLength(vPos - sTeamList[iTeam][i].mSphere.GetCenter())))
                {
                    continue;
                }
            }
            GameObject* pObject = sTeamList[iTeam][i].mObj;
            if (!pObject || pObject == pIgnore)
            {
                continue;
            }
            const int iObjAffil = pTeam ? pTeam->GetAffiliation(pObject->mPerceivedTeam) : 0;
            if (iObjAffil > iAffil && !(iAffilMask & (1 << (iObjAffil + 1))))
            {
                continue;
            }
            const float fRadius = sTeamList[iTeam][i].mSphere.GetRadius() + fRange;
            if (fRadius * fRadius > SquaredLength(vPos - sTeamList[iTeam][i].mSphere.GetCenter()))
            {
                ppObjects[iCount++] = pObject;
                if (iCount == iMax)
                {
                    return iCount;
                }
            }
        }
    }
    return iCount;
}

int GetObjectsInRange(const PblVector3& vPos, float fRange, GameObject** const ppObjects, int iMax,
                      const GameObject* pObject, AI::AIAffil eAffil)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }
    return sGetObjectsInRange(vPos, fRange, ppObjects, iMax, Team::GetPtr(pObject->GetTeam()), eAffil,
                              pObject);
}

int GetApproxObjectsAlongLine(const PblVector3& vStart, const PblVector3& vEnd, float fRadius,
                              GameObject** const ppObjects, int iMax, const GameObject* pIgnore,
                              AI::AIAffil eAffil)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }

    const PblVector3 vCenter = (vEnd + vStart) * 0.5f;
    const PblVector3 vDelta = vEnd - vStart;
    const PblVector3 vDir = AIUtil::GetSafeNormal(vDelta);
    const float fHalfLength = Length(vDelta) * 0.5f;

    GameObject* apObjects[1200];
    const int iCount = GetObjectsInRange(vCenter, fHalfLength, apObjects, iMax, pIgnore, eAffil);
    int iFound = 0;
    for (int i = 0; i < iCount; ++i)
    {
        GameObject* pObject = apObjects[i];
        const PblVector3 vPos = pObject->GetMatrix().GetTranslation();
        if (fRadius * fRadius > SquaredLength(CrossProduct(vPos - vStart, vDir)))
        {
            ppObjects[iFound++] = pObject;
        }
    }
    return iFound;
}

void AddObject(GameObject* pObject)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (!pObject->AddToTeamManager())
    {
        return;
    }

    const int iTeam = pObject->mTeam;
    ObjCacheData& rData = sTeamList[iTeam][sMemberCount[iTeam]];
    rData.mObj = pObject;
    rData.mSphere = pObject->GetCollisionObject()->GetCollisionSphere();
    ++sMemberCount[iTeam];
}

void RemoveObject(GameObject* pObject)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return;
    }
    if (!pObject || !pObject->AddToTeamManager())
    {
        return;
    }

    const int iTeam = pObject->mTeam;
    for (int i = 0; i < sMemberCount[iTeam]; ++i)
    {
        if (sTeamList[iTeam][i].mObj == pObject)
        {
            const int iLast = --sMemberCount[iTeam];
            sTeamList[iTeam][i] = sTeamList[iTeam][iLast];
            return;
        }
    }
    ++sUnmatchedRemovalCount;
}

}

namespace TeamManager
{

void EnterClient() {}

void LeaveClient() {}
}

namespace TeamManager
{

int GetObjectsInRange(const PblVector3& vPos, float fRange, GameObject** const ppObjects, int iMax,
               const Team* pTeam, int iAffilMask)
{
    if (NetGame::IsEnabled() && NetGame::IsClient())
    {
        return 0;
    }
    return TeamManager::sGetObjectsInRange(vPos, fRange, ppObjects, iMax, pTeam, iAffilMask, 0);
}

}
