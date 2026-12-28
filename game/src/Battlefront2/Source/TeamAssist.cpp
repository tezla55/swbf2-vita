#include "TeamAssist.h"
#include "TargetManager.h"
#include "Character.h"
#include "Controllable.h"
#include "GameObject.h"

namespace AI
{

enum VOType
{
    VOT_TA_First = 40
};
namespace VOHelper
{
int Play(VOType eType, const GameObject* pSpeaker, const GameObject* pTarget,
         const PblVector3& vPos, float fDelay);
}
}

unsigned int TeamAssist::sColorHash;

static const unsigned int sMarkerTexture[TeamAssistManager::Max] = {
    0x1e9ab20a  ,
    0x16d1df7b  ,
    0x407c4980  ,
    0x11171965  ,
    0x6533cbcf  ,
    0x971f3155  ,
    0xb3804d5f  ,
    0x4cd87d13  ,
};

TeamAssistManager* TeamAssistManager::sInstance;

float TeamAssistManager::sDuration = 5.0f;

MemoryPool TeamAssist::sMemoryPool("TeamAssist", sizeof(TeamAssist));

void TeamAssistManager::Create()
{
    sInstance = new TeamAssistManager;
}

TeamAssistManager::TeamAssistManager()
{
    mList = 0;
    ActivateThread(0, PER_LOCAL_TURN);
}

TeamAssistManager::~TeamAssistManager()
{
    DeactivateThread();
    DeleteRest(mList);
}

void TeamAssistManager::DeleteRest(TeamAssist* pAssist)
{
    while (pAssist)
    {
        TeamAssist* pCurrent = pAssist;
        pAssist = pAssist->mNext;
        delete pCurrent;
    }
}

void TeamAssistManager::AddRequest(Code code, Character* pCharacter)
{
    sInstance->mList = new TeamAssist(sInstance->mList, code, pCharacter, sDuration);
}

bool TeamAssistManager::Update(float fDeltaTime)
{
    if (mList)
    {
        if (!mList->Update(fDeltaTime))
        {
            DeleteRest(mList);
            mList = 0;
            return true;
        }
        TeamAssist* pPrev = mList;
        for (TeamAssist* pAssist = pPrev->mNext; pAssist; pAssist = pAssist->mNext)
        {
            if (!pAssist->Update(fDeltaTime))
            {
                DeleteRest(pAssist);
                pPrev->mNext = 0;
                break;
            }
            pPrev = pAssist;
        }
    }
    return true;
}

TeamAssist::TeamAssist(TeamAssist* pNext, int type, Character* pRequestor, float fTimer)
{
    mNext = pNext;
    mType = type;
    mRequestor = 0;
    mTimer = fTimer;
    Controllable* pControllable = pRequestor->GetRemote();
    if (!pControllable)
    {
        pControllable = pRequestor->mVehicle;
    }
    if (!pControllable)
    {
        pControllable = pRequestor->mUnit;
    }
    if (pControllable)
    {
        mRequestor = ((Trackable*)pControllable)->GetGameObject();
        mTeamMask = 1 << pRequestor->mTeamNumber;
        TargetManager::AddMarker(mRequestor, 0, sMarkerTexture[type], 5.0f, mTeamMask, sColorHash, false, true, true, 0.0f);
        AI::VOHelper::Play((AI::VOType)(AI::VOT_TA_First + type), mRequestor, 0,
                           mRequestor->GetPosition(), 0.0f);
    }
}

TeamAssist::~TeamAssist()
{
    if (mRequestor)
    {
        TargetManager::RemoveMarker(mRequestor, 0, mTeamMask);
    }
}

bool TeamAssist::Update(float fDeltaTime)
{
    mTimer -= fDeltaTime;
    return mTimer > 0.0f;
}

void TeamAssistManager::Destroy()
{
    delete sInstance;
    sInstance = 0;
}
