#pragma once

#include <stddef.h>

#include "Team.h"
#include "Thread.h"

class Character;
class CommandPost;

class SpawnManager : public Thread
{
public:
    static void Create();
    static void CreateClient();
    static void Destroy();
    static void DestroyClient();
    static void EnterClient();
    static void LeaveClient();

    static SpawnManager* Instance() { return sInstance; }

    SpawnManager();
    virtual ~SpawnManager();

    virtual bool Update(float fDeltaTime);

    void InitialUpdate();
    void SetSpawnDelay(float fCycleDelay, float fSlotDelay, int iTeam);
    void SetupSoldierMemoryPool();

    CommandPost* GetRandomSpawnPoint(int iTeam);
    CommandPost* Request(CommandPost* pPost, int iTeam);
    CommandPost* RequestSpawnPoint(CommandPost* pPost, Character* pChr);

    int GetAllyUnitCount() const { return mAllyUnitCount; }
    bool IsHistorical() const { return mHistorical; }

    int GetCycleIndex(int iTeam) const { return mCycleIndex[iTeam]; }
    float GetSlotTimer(int iTeam) const { return mSlotTimer[iTeam]; }
    void ResetSlotTimer(int iTeam) { mSlotTimer[iTeam] = mSlotDelay[iTeam]; }

    float GetCycleDelay(int iTeam) const { return mCycleDelay[iTeam]; }
    float GetCycleTimer(int iTeam) const { return mCycleTimer[iTeam]; }

    int GetUnitCount(int iTeam) const;

    void SetUnitCount(int iTeam, int iCount) { mMaxUnitCount[iTeam] = iCount; }
    void SetHistorical(bool bHistorical) { mHistorical = bHistorical; }

private:
    void AddPlayerCharacter(int iTeam, int iPlayer);
    int GetTotalCharacterCount();

public:
    int mMaxUnitCount[Team::kMaxTeams];
    int mCurrentUnitCount[Team::kMaxTeams];
    int mAllyUnitCount;
    float mCycleDelay[Team::kMaxTeams];
    float mSlotDelay[Team::kMaxTeams];
    float mCycleTimer[Team::kMaxTeams];
    int mCycleIndex[Team::kMaxTeams];
    float mSlotTimer[Team::kMaxTeams];
    bool mHistorical;

    static SpawnManager* sInstance;
    static SpawnManager* sHostInstance;
    static SpawnManager* sClientInstance;
};
