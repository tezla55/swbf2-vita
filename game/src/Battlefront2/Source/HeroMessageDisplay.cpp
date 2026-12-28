#include <stdio.h>
#include <string.h>

#include "HeroMessageDisplay.h"

#include "CameraManager.h"
#include "Character.h"
#include "Controllable.h"
#include "EntitySoldier.h"
#include "GameLoop.h"
#include "GameObject.h"
#include "GameSound.h"
#include "HUDEvent.h"
#include "HUDGameEvents.h"
#include "MessageDisplay.h"
#include "NetGame.h"
#include "Team.h"
#include "PebbleFL/Common/PblMatrix.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Util/RedLocalizeDB.h"

class Controllable;
class PblVector3;

extern int netHeroNextPlayerID[3];
extern int netHeroPlayerID[3];
extern int netHeroAIID[3];
extern float netSecondsPerTurn;
extern bool netHeroesEnabled;
extern unsigned int netHeroSelectedTurn[3];
extern float spHeroSelectedTime[3];

namespace PblUnicode
{
    unsigned int ustrncnv(unsigned short* pDest, const unsigned char* pSrc, unsigned int uiCount);
}

HeroMessageDisplay* HeroMessageDisplay::sInstance[1];

GameSound* HeroMessageDisplay::mHeroesUnlocked;

GameSound* HeroMessageDisplay::mHeroUnlocked[3];

GameSound* HeroMessageDisplay::mHeroSelectable[3];

GameSound* HeroMessageDisplay::mHeroSpawned[3];

GameSound* HeroMessageDisplay::mHeroDefeated[3];

GameSound* HeroMessageDisplay::mYouKilledHero[3];

bool sFirstUpdate = true;

namespace
{

const PblVector3* GetUnitPosition(Controllable* pUnit)
{
    return (const PblVector3*)&pUnit->GetMatrix().m[3][0];
}

Character* GetHeroCharacter(int iTeam)
{
    if (netHeroPlayerID[iTeam] == -1)
    {
        return Character::GetPtr(netHeroAIID[iTeam]);
    }
    return Character::FindPlayer(netHeroPlayerID[iTeam]);
}

}

void HeroMessageDisplay::PlayHeroSoundUnlock(int iTeam)
{
    if (iTeam == -1)
    {
        mHeroesUnlocked->Play(0, 0, iTeam != 0, true);
    }
    else if ((unsigned int)iTeam <= 2)
    {
        mHeroUnlocked[iTeam]->Play(0, 0, iTeam != 0, true);
    }
}

void HeroMessageDisplay::PlayHeroSoundSpawn(int iTeam)
{
    if ((unsigned int)iTeam > 2)
    {
        return;
    }

    Character* pHero;
    if (netHeroPlayerID[iTeam] != -1)
    {
        pHero = Character::FindPlayer(netHeroPlayerID[iTeam]);
    }
    else
    {
        pHero = Character::GetPtr(netHeroAIID[iTeam]);
    }
    if (!pHero)
    {
        return;
    }

    if (pHero->mUnit)
    {
        const PblVector3* pPos = (const PblVector3*)&pHero->mUnit->GetMatrix().m[3][0];
        mHeroSpawned[iTeam]->Play(pPos, 0, false, true);
    }

    const unsigned short* pFormat = RedLocalizeDB::Find(0x0F669681  , false);
    Team* pTeam = Team::sTeams[iTeam];
    if (!pTeam)
    {
        return;
    }

    unsigned short heroName[64];
    heroName[0] = 0;
    const GameObjectClass* pHeroClass = pTeam->GetHeroClass();
    if (pHeroClass)
    {
        PblUnicode::ustrlcpy(heroName, pHeroClass->mLabel, 63);
    }

    if (netHeroPlayerID[iTeam] < 0 && netHeroAIID[iTeam] < 0)
    {
        return;
    }

    unsigned short playerName[64];
    if (NetGame::IsEnabled())
    {
        PblUnicode::ustrncnv(playerName, (const unsigned char*)NetGame::GetPlayerName(netHeroPlayerID[iTeam]), 64);
    }
    else
    {
        PblUnicode::ustrncpy(playerName, pHero->GetRegularName(), 64);
    }

    unsigned short message[256];
    PblUnicode::usnprintf(message, 256, pFormat, playerName, heroName);

    int iNumViewports = CameraManager::sInstance->m_iNumCam;
    for (int i = 0; i < iNumViewports; ++i)
    {
        MessageDisplay* pDisplay = MessageDisplay::Instance(i, MessageDisplay::DISPLAY_SYSTEM_MSG);
        if (!pDisplay)
        {
            continue;
        }
        Character* pLocal = NetGame::GetLocalPlayer(i);
        if (pLocal && pLocal->mTeamPtr)
        {
            pDisplay->AddMessage(message, pLocal->mTeamPtr->GetColor(iTeam));
        }
    }
}

void HeroMessageDisplay::PlayHeroSoundDefeat(int iTeam)
{
    if ((unsigned int)iTeam > 2)
    {
        return;
    }

    Character* pHero;
    if (netHeroPlayerID[iTeam] != -1)
    {
        pHero = Character::FindPlayer(netHeroPlayerID[iTeam]);
    }
    else
    {
        pHero = Character::GetPtr(netHeroAIID[iTeam]);
    }
    if (pHero && pHero->mUnit)
    {
        const PblVector3* pPos = (const PblVector3*)&pHero->mUnit->GetMatrix().m[3][0];
        mHeroDefeated[iTeam]->Play(pPos, 0, false, true);
    }
}

void HeroMessageDisplay::Create()
{
    mHeroesUnlocked = new GameSound;

    for (unsigned int i = 0; i < 3; ++i)
    {
        mHeroUnlocked[i] = new GameSound;
        mHeroSelectable[i] = new GameSound;
        mHeroSpawned[i] = new GameSound;
        mHeroDefeated[i] = new GameSound;
        mYouKilledHero[i] = new GameSound;

        char name[32];
        _snprintf(name, sizeof(name), "HeroUnlocked%d", i);
        _snprintf(name, sizeof(name), "HeroSelectable%d", i);
        _snprintf(name, sizeof(name), "HeroSpawned%d", i);
        _snprintf(name, sizeof(name), "HeroDefeated%d", i);
        _snprintf(name, sizeof(name), "YouKilledHero%d", i);
    }

    sInstance[0] = new HeroMessageDisplay;
}

void HeroMessageDisplay::Destroy()
{
    delete mHeroesUnlocked;
    mHeroesUnlocked = 0;

    for (unsigned int i = 0; i < 3; ++i)
    {
        delete mHeroUnlocked[i];
        mHeroUnlocked[i] = 0;
        delete mHeroSelectable[i];
        mHeroSelectable[i] = 0;
        delete mHeroSpawned[i];
        mHeroSpawned[i] = 0;
        delete mHeroDefeated[i];
        mHeroDefeated[i] = 0;
        delete mYouKilledHero[i];
        mYouKilledHero[i] = 0;
    }

    if (sInstance[0])
    {
        delete sInstance[0];
        sInstance[0] = 0;
    }
}

HeroMessageDisplay::HeroMessageDisplay()
    : mCanRender(true), mLobbyMode(false), mIsInHeroSelecting(false)
{
}

HeroMessageDisplay::~HeroMessageDisplay()
{
}

void HeroMessageDisplay::Init()
{
    sFirstUpdate = true;
    Hide();
}

void HeroMessageDisplay::Bind(unsigned int uJoystick)
{
    mJoystickIndex = uJoystick;
    mViewport = CameraManager::sInstance->m_hView[uJoystick];
    if (NetGame::IsEnabled())
    {
        ActivateThread(-101, PER_LOCAL_TURN);
    }
    else
    {
        ActivateThread(-1, PER_LOCAL_TURN);
    }
}

void HeroMessageDisplay::Show(Character* pOwner)
{
    if (!mOwner)
    {
        mOwner = pOwner;
        mVisible = true;
    }
}

void HeroMessageDisplay::Hide(Character* pOwner)
{
    if (pOwner == mOwner)
    {
        Hide();
    }
}

void HeroMessageDisplay::Hide()
{
    mOwner = 0;
    mVisible = false;
    if ((unsigned int)mViewport < CameraManager::sInstance->m_iNumCam)
    {
        HUD::Event event(HUD::GameEvents::gPlayerEvents[mViewport].heroSelectDisable, true);
        event.Send();
    }
}

void HeroMessageDisplay::SetSpawnMode(bool bSpawnMode)
{
    if (mSpawnMode != bSpawnMode)
    {
        mSpawnMode = bSpawnMode;
    }
}

void HeroMessageDisplay::UpdateHeroSelect(float fDeltaTime, int iTeam, float& fTotalTime,
                                          float& fTimeLeft, Character* pCharacter)
{
    fTotalTime = 30.0f;
    if (NetGame::IsEnabled())
    {
        fTimeLeft = fTotalTime - (float)(NetGame::GetTurnNumber() - netHeroSelectedTurn[iTeam]) * netSecondsPerTurn;
    }
    else
    {
        fTimeLeft = fTotalTime - (NetGame::GetLocalTime() - spHeroSelectedTime[iTeam]);
    }

    if (!(fTimeLeft > 0.0f))
    {
        return;
    }

    const unsigned short* pFormat = RedLocalizeDB::Find(0xADD5467C  , false);

    int iTeamNumber = 1;
    if (netHeroNextPlayerID[iTeam] >= 0)
    {
        iTeamNumber = NetGame::GetStartTeam(netHeroNextPlayerID[iTeam]);
    }
    if (!NetGame::IsEnabled())
    {
        iTeamNumber = pCharacter->mTeamNumber;
    }

    Team* pTeam = Team::sTeams[iTeamNumber];
    if (!pTeam)
    {
        return;
    }

    unsigned short heroName[64];
    heroName[0] = 0;
    int iClassCount = pTeam->GetClassCount();
    for (int i = 0; i < iClassCount; ++i)
    {
        GameObjectClass* pClass = pTeam->GetClassPtr(i);
        if (pClass && pClass->mHeroFlag)
        {
            if (pClass->mLabel)
            {
                memcpy(heroName, pClass->mLabel, sizeof(heroName));
            }
            break;
        }
    }

    unsigned short message[256];
    PblUnicode::usnprintf(message, 256, pFormat, heroName);

    if ((unsigned int)mViewport < CameraManager::sInstance->m_iNumCam)
    {
        HUD::GameEvents::PlayerEvents& events = HUD::GameEvents::gPlayerEvents[mViewport];
        HUD::Event timerEvent(events.heroSelectTimer, fTimeLeft);
        timerEvent.Send();
        HUD::Event fractionEvent(events.heroSelectTimerFraction, fTimeLeft / fTotalTime);
        fractionEvent.Send();
        HUD::Event messageEvent(events.heroSelectMessage, reinterpret_cast<const wchar_t*>(message));
        messageEvent.Send();
    }
}

extern "C" void R0HeroOfferOn(void);

bool HeroMessageDisplay::Update(float fDeltaTime)
{
    if (sFirstUpdate)
    {
        sFirstUpdate = false;
        for (int iTeam = 0; iTeam < 3; ++iTeam)
        {
            Team* pTeam = Team::sTeams[iTeam];
            if (!pTeam)
            {
                continue;
            }
            for (int i = 0; i < pTeam->GetClassCount(); ++i)
            {
                GameObjectClass* pClass = pTeam->GetClassPtr(i);
                if (pClass && pClass->mHeroFlag &&
                    pClass->IsRtti(EntitySoldierClass::rttiHashEntitySoldierClass))
                {
                    EntitySoldierClass* pSoldier = (EntitySoldierClass*)pClass;
                    mHeroSelectable[iTeam]->SetID(pSoldier->GetSndHeroSelectable(), false, false);
                    mHeroSpawned[iTeam]->SetID(pSoldier->GetSndHeroSpawned(), false, false);
                    mHeroDefeated[iTeam]->SetID(pSoldier->GetSndHeroDefeated(), false, false);
                    mYouKilledHero[iTeam]->SetID(pSoldier->GetSndForHeroKiller(), false, false);
                    break;
                }
            }
        }
    }

    mIsInHeroSelecting = false;
    HUD::Event disableEvent(HUD::GameEvents::gPlayerEvents[mViewport].heroSelectDisable, true);
    disableEvent.Send();

    int iLocalIndex = NetGame::GetLocalIndex(mJoystickIndex);
    Character* pCharacter = (Character::sCharacters && iLocalIndex >= 0 && iLocalIndex < Character::sCharacterLimit &&
                             Character::sCharacters[iLocalIndex].mPlayerId == iLocalIndex)
                                ? &Character::sCharacters[iLocalIndex]
                                : 0;
    if (!pCharacter)
    {
        Hide();
    }
    else if (pCharacter->mUnit)
    {
        if (!mVisible)
        {
            Show(pCharacter);
        }
    }
    else if (mVisible)
    {
        Hide(pCharacter);
    }

    if (mCanRender && fDeltaTime != 0.0f && !GameLoop::IsGameOver() && mVisible && netHeroesEnabled)
    {
        for (int i = 0; i < 3; ++i)
        {
            float fTotalTime = 5.0f;
            float fTimeLeft = 0.0f;
            if (netHeroNextPlayerID[i] >= 0 && netHeroSelectedTurn[i] > 0 &&
                NetGame::GetLocalIndex(mJoystickIndex) == netHeroNextPlayerID[i] &&
                netHeroPlayerID[i] == -1)
            {
                mIsInHeroSelecting = true;
                R0HeroOfferOn();
                UpdateHeroSelect(fDeltaTime, i, fTotalTime, fTimeLeft, pCharacter);
            }
        }
    }
    return true;
}

void HeroMessageDisplay::EnableViewport(int iViewport, bool bEnable)
{
    HeroMessageDisplay* pDisplay = sInstance[0];
    if (pDisplay && pDisplay->mViewport == iViewport)
    {
        pDisplay->mCanRender = bEnable;
        if (!bEnable)
        {
            pDisplay->Hide();
        }
    }
}

void HeroMessageDisplay::PlayHeroSoundSelectable(int iTeam)
{
    if ((unsigned int)iTeam <= 2)
    {
        HeroMessageDisplay::mHeroSelectable[iTeam]->Play(0, 0, iTeam, true);
    }
}
