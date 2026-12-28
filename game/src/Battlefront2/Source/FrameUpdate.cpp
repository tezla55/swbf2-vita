#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Graphics/RedMaterial.h"

#include "NetGame.h"
#include "PebbleFL/Common/PblTime.h"
#include "PebbleFL/Common/PblJournal.h"
#include "GameVoiceChat.h"
#include "FLInputManager.h"
#include "RedEngineFL/input/RedKeyboard.h"

PblTime _frameUpdateTimer;

unsigned __int64 _prevTickCount;

unsigned __int64 _prevTickCountReal;

namespace FrameUpdate
{

void Create();
void Update();

unsigned __int64 tickFramePeriod;

unsigned __int64 tickFramePeriodReal;

float fOneOverTicksPerSecond;

void Create()
{
    const unsigned long long ticksPerSecond = PblTime::GetTicksPerSecond();
    tickFramePeriod = ticksPerSecond / (NetGame::IsEnabled() ? 15 : 30);
    tickFramePeriodReal = ticksPerSecond / 30;
    fOneOverTicksPerSecond = 1.0f / (float)ticksPerSecond;
}

}

void FrameUpdate::Update()
{
    const unsigned __int64 tickCount = PblTime::GetTickCount();

    const unsigned int elapsed = (unsigned int)(tickCount > _prevTickCount
        ? tickCount - _prevTickCount
        : tickCount - _prevTickCount - 1);
    const unsigned int elapsedReal = (unsigned int)(tickCount > _prevTickCountReal
        ? tickCount - _prevTickCountReal
        : tickCount - _prevTickCountReal - 1);

    char update = 0;
    if (elapsed > tickFramePeriod)
    {
        update |= 1;
    }
    if (elapsedReal > tickFramePeriodReal)
    {
        update |= 2;
    }

    if (update & 2)
    {
        _prevTickCountReal = tickCount;
        const float fDeltaTime = (float)elapsedReal * fOneOverTicksPerSecond;

        GameVoiceChat::Update(fDeltaTime);
        NetGame::Update();

        RedKeyboard* pKeyboard = FLInputManager::s_instance.GetPlayerJoystick(0)->GetKeyboard();
        if (pKeyboard)
        {
            pKeyboard->Update(fDeltaTime);
        }
    }

    if (update & 1)
    {
        _prevTickCount = tickCount;
    }
}

template void PblJournal::Record<float>(float& value, PblJournalType type);

RedColorValue gNormalizedMagentaColor(
    RedColor::MAGENTA.r * (1.0f / 255.0f),
    RedColor::MAGENTA.g * (1.0f / 255.0f),
    RedColor::MAGENTA.b * (1.0f / 255.0f),
    RedColor::MAGENTA.a * (1.0f / 255.0f));
