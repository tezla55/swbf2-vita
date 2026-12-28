#include "CommandPostManager.h"

#include "CommandPost.h"
#include "PebbleFL/Common/PblHashTable.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "Team.h"

#include <float.h>

CommandPostManager* CommandPostManager::sInstance;

CommandPostManager::CommandPostManager()
{
}

void CommandPostManager::Create()
{
    sInstance = new CommandPostManager();
}

void CommandPostManager::Destroy()
{
    CommandPost::Destroy();
}

CommandPost* CommandPostManager::FindPostFromID(unsigned int uID) const
{
    for (CommandPostItor itor = GetItor(); itor; ++itor)
    {
        CommandPost* pPost = *itor;
        GameObject* pObject = pPost->mObject;
        if (pObject->GetId() == uID)
        {
            return pPost;
        }
    }
    return 0;
}

CommandPost* CommandPostManager::FindPost(const char* pName) const
{
    return FindPostFromID(PblHash(pName));
}

CommandPost* CommandPostManager::FindPostClosestToEnemy(int iTeam) const
{
    CommandPost* pClosest = 0;
    float fClosest = FLT_MAX;
    Team* pTeam = Team::sTeams[iTeam];

    for (CommandPostItor itor = GetItor(); itor; ++itor)
    {
        CommandPost* pPost = *itor;
        if (!pPost->CanTeamSpawnHere(iTeam))
        {
            continue;
        }

        const PblVector3& vPost = pPost->GetMatrix().GetTranslation();
        for (CommandPostItor enemy = GetItor(); enemy; ++enemy)
        {
            CommandPost* pEnemy = *enemy;
            GameObject* pObject = pEnemy->mObject;
            if (pTeam->GetAffiliation(pObject->mTeam) < 0)
            {
                const PblVector3& vEnemy = pEnemy->GetMatrix().GetTranslation();
                float fDist2 = SquaredLength(vPost - vEnemy);
                if (fClosest > fDist2)
                {
                    fClosest = fDist2;
                    pClosest = pPost;
                }
            }
        }
    }
    return pClosest;
}

CommandPost* CommandPostManager::FindPostFromIndex(int iIndex) const
{
    int i = 0;
    for (CommandPostItor itor = GetItor(); itor; ++itor)
    {
        CommandPost* pPost = *itor;
        if (i == iIndex)
        {
            return pPost;
        }
        ++i;
    }
    return 0;
}

int CommandPostManager::GetCount() const
{
    return CommandPost::GetCount();
}

CommandPost* CommandPostItor::operator*()
{
    return CommandPost::GetActive(mIndex);
}

CommandPostItor::operator bool()
{
    while (mIndex < 16)
    {
        if (CommandPost::GetActive(mIndex))
        {
            return true;
        }
        ++mIndex;
    }
    return false;
}

const CommandPostItor& CommandPostItor::operator++()
{
    ++mIndex;
    return *this;
}

CommandPostItor CommandPostManager::GetItor() const
{
    CommandPostItor itor;
    itor.mIndex = 0;
    return itor;
}
