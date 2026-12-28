#include "RedEngineFL/Graphics/RedCamera.h"

#include "GameLoop.h"
#include "NetGame.h"
#include "PlayerProfile.h"
#include "CameraManager.h"

unsigned int Hash16(unsigned short const* pusString);

namespace AIDebugR
{

    bool mBulletTimeEnabled;
}

bool gTestSpawnTakeoverPending;

bool gTestSpawnForced;

bool gTestSpawnEnabled;

bool gTestSpawnOptionEnabled = true;

extern bool gNoAIRespawn;

namespace AIDebugR
{

    float mBulletTimeScale;
}
namespace AIDebugR
{

    float mBulletTimeStart;
}
namespace AIDebugR
{

    float mBulletTimeUntil;
}

namespace AIDebug
{
    namespace TestSpawn
    {
        void Create();
    }
}

namespace AIDebug
{

bool GetTestSpawnMode()
{
    return false;
}

}

namespace AIDebugR
{

void Create()
{
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
    const unsigned int uTail = Hash16(pProfile->GetName() + 1);
    AIDebugR::mBulletTimeEnabled = Hash16(pProfile->GetName()) - uTail == 0x60081D20;
}

void StartBulletTime(float fFirst, float fSecond, float fThird)
{
    if (!AIDebugR::mBulletTimeEnabled)
    {
        return;
    }
    float fTime = GameLoop::GetMissionTime() + fFirst;
    AIDebugR::mBulletTimeStart = fTime;
    AIDebugR::mBulletTimeUntil = fTime + fThird;
    AIDebugR::mBulletTimeScale = fSecond;
}

}

namespace AIDebug
{

void Create()
{
    AIDebugR::Create();
    TestSpawn::Create();
}

void StartBulletTime(float fFirst, float fSecond, float fThird)
{
    if (!NetGame::IsEnabled() && CameraManager::Instance()->GetNumCameras() == 1)
    {
        AIDebugR::StartBulletTime(fFirst, fSecond, fThird);
    }
}

void TestSpawn::Create()
{
    if (!gTestSpawnForced)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
        const unsigned int uDiff = Hash16(pProfile->GetName()) - Hash16(pProfile->GetName() + 1);
        gTestSpawnEnabled = false;
        if (uDiff == 0xC2ADE824)
        {
            gTestSpawnEnabled = true;
        }
    }
    else
    {
        gTestSpawnEnabled = true;
    }
    if (GetTestSpawnMode())
    {
        gTestSpawnTakeoverPending = false;
        gTestSpawnOptionEnabled = true;
        gNoAIRespawn = true;
    }
}

}

bool __cdecl IsCoverHintFilteringEnabled()
{
    return false;
}

namespace AIDebug
{

bool OnlyOneAI()
{
    return false;
}

}

static const PblVector3 CYL_CENTER(-74.0f, 12.0f, 20.0f);

namespace AIDebug
{
namespace TestSpawn
{

RedCamera mCamera;

PblVector3 camDir = CYL_CENTER;

}
}
