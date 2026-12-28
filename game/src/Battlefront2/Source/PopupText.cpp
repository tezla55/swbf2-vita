#include <string.h>
#include "FLJoystick.h"
#include "FLInputManager.h"
#include "GameSoundEngine.h"
#include "PauseMenu.h"
#include "LuaHelper.h"
#include "Trigger.h"
#include "GameLoop.h"
#include "HUDElementMap.h"
#include "HUDGameEvents.h"
#include "HUDEvent.h"
#include "NetGame.h"
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "SoundFL/source/sndbus.h"

namespace PopupText
{
    extern void DisablePopup();
}
namespace PopupText
{
    void __fastcall ShowPopup(int iType, unsigned int uTextId);
}
namespace HUD
{
namespace GameEvents
{
extern void DisableAllForObjectiveDisplay(int iViewport, bool bInit);
}
}

bool GUIInputs::IsLeftPressed() const
{
    return mProcessedGUIInputs[eGUIINPUT_Left] >= 0.125f ||
           mProcessedGUIInputs[eGUIINPUT_xAxis] <= -0.5f;
}

bool GUIInputs::IsRightPressed() const
{
    return mProcessedGUIInputs[eGUIINPUT_Right] >= 0.125f ||
           mProcessedGUIInputs[eGUIINPUT_xAxis] >= 0.5f;
}

namespace PopupText
{

enum PopupType { DISABLED = 0, HINT = 1, OBJECTIVE = 2, SELECTION = 3, MAX_POPUP_TYPES = 4 };

bool gMapEnabled[1];

bool gSpawnDisplayEnabled[1];

int gNumHints;

int gCurHint;

bool gDirectionPressedLastUpdate;

bool gAcceptReleased;

bool gPopupShownLatch;

unsigned int gLastObjectiveTextID;

PopupType gType;

unsigned int gHints[64];

bool gPreventJump;

Trigger gButtonTrigger;

void Init();
bool IsEnabled();
bool GetPreventJump();
void SetPreventJump(bool bPrevent);
void Update(float fDeltaTime);
void ShowPopup(PopupType eType, unsigned int uTextId);
}

void __fastcall PopupText::ShowPopup(int iType, unsigned int uTextId)
{
    using namespace PopupText;
    if (GameLoop::mNumCameras != 1 || (iType == HINT && gHints[gCurHint] == 0))
    {
        return;
    }

    if (IsEnabled())
    {
        PopupText::DisablePopup();
    }
    else
    {
        Snd::Bus* pBus = Snd::Bus::FindByHashID(0xB38617C5  );
        if (pBus)
        {
            pBus->Fade(0.5f, 0.0f, -1.0f);
        }
        HUD::ElementMap* pMap = HUD::ElementMap::FindByPlayerIndex(0);
        gMapEnabled[0] = pMap && ((RedInterfaceElement*)(RedGroupElement*)pMap)->IsEnabled();
        HUD::GameEvents::DisableAllForObjectiveDisplay(0, true);
        SpawnDisplay* pSpawn = SpawnDisplay::Instance(0);
        if (pSpawn->mVisible && pSpawn->mMode == SpawnDisplay::eCHANGECLASS)
        {
            gSpawnDisplayEnabled[0] = true;
            pSpawn->Hide(NetGame::GetLocalPlayer(NetGame::GetLocalIndex(0)));
        }
        else
        {
            gSpawnDisplayEnabled[0] = false;
        }
    }

    if (!NetGame::IsEnabled())
    {
        GameLoop::Pause();
    }
    gType = (PopupType)iType;
    gButtonTrigger.Clear();

    switch (iType)
    {
    case SELECTION:
        if (uTextId)
        {
            gLastObjectiveTextID = 0;
            HUD::Event evSelection(HUD::GameEvents::gObjectiveEvents.selectionPopup, uTextId);
            evSelection.Send();
        }
        break;
    case OBJECTIVE:
        if (uTextId)
        {
            gLastObjectiveTextID = uTextId;
            HUD::Event evObjective(HUD::GameEvents::gObjectiveEvents.objectivePopup, uTextId);
            evObjective.Send();
        }
        break;
    case HINT:
    {
        HUD::Event evHint(HUD::GameEvents::gObjectiveEvents.hintPopup, gHints[gCurHint]);
        evHint.Send();
        unsigned short page[16];
        PblUnicode::usnprintf(page, 16, "%d/%d", gCurHint + 1, gNumHints);
        HUD::Event evPage(HUD::GameEvents::gObjectiveEvents.hintPopupPageNumber,
                          (const wchar_t*)page);
        evPage.Send();
        break;
    }
    }

    HUD::Event evPressSelect(HUD::GameEvents::gPlayerEvents[0].pressSelectToReturnDisable, true);
    evPressSelect.Send();
    HUD::Event evObjectiveDetails(HUD::GameEvents::gPlayerEvents[0].objectiveDetailsDisable, true);
    evObjectiveDetails.Send();
    HUD::Event evHintsAvailable(HUD::GameEvents::gPlayerEvents[0].hintsAvailableDisable, true);
    evHintsAvailable.Send();
    gPreventJump = true;
    gPopupShownLatch = true;
    gAcceptReleased = false;
}

void PopupText::ShowPopup(PopupType eType, unsigned int uTextId)
{
    PopupText::ShowPopup((int)eType, uTextId);
}

void PopupText::SetPreventJump(bool bPrevent)
{
    gPreventJump = bPrevent;
}

namespace PopupText
{

void Update(float fDeltaTime)
{
    GameSoundEngine::Update(fDeltaTime);
    if (PauseMenu::GetPaused(PauseMenu::GetPausingViewport()) || FLInputManager::s_instance.AnyMissing())
    {
        return;
    }

    ProcessedInputs* pInput = FLInputManager::s_instance.GetPlayerInputs(0);
    GUIInputs* pGui = FLInputManager::s_instance.GetPlayerGuiInputs(0);
    const bool bAcceptDown = pGui->mProcessedGUIInputs[eGUIINPUT_Accept] >= 0.125f;
    if (!bAcceptDown)
    {
        gAcceptReleased = true;
    }

    switch (gType)
    {
    case SELECTION:
        if (pInput)
        {
            gButtonTrigger.Update(fDeltaTime, pInput->IsAcceptHeroPressed());
            if (gButtonTrigger.IsPressed())
            {
                LuaHelper::CallGlobalProc("SetFlyerControllerConfig", 1.0f);
                DisablePopup();
                return;
            }
            gButtonTrigger.Update(fDeltaTime, pInput->IsDeclineHeroPressed());
            if (gButtonTrigger.IsPressed())
            {
                LuaHelper::CallGlobalProc("SetFlyerControllerConfig", 2.0f);
                DisablePopup();
            }
        }
        break;
    case OBJECTIVE:
        if (gAcceptReleased && bAcceptDown)
        {
            DisablePopup();
        }
        break;
    case HINT:
        if (gAcceptReleased && bAcceptDown)
        {
            DisablePopup();
        }
        else if (pGui->IsLeftPressed() && !gDirectionPressedLastUpdate)
        {
            if (--gCurHint < 0)
            {
                gCurHint = gNumHints - 1;
            }
            ShowPopup((int)HINT, 0);
        }
        else if (pGui->IsRightPressed() && !gDirectionPressedLastUpdate)
        {
            if (++gCurHint >= gNumHints)
            {
                gCurHint = 0;
            }
            ShowPopup((int)HINT, 0);
        }
        gDirectionPressedLastUpdate = pGui->IsRightPressed() || pGui->IsLeftPressed();
        break;
    }
}
}

void PopupText::Init()
{
    gType = DISABLED;
    memset(gHints, 0, sizeof(gHints));
    gCurHint = 0;
    gNumHints = 0;
    gLastObjectiveTextID = 0;
    gDirectionPressedLastUpdate = false;
    gMapEnabled[0] = false;
    gSpawnDisplayEnabled[0] = false;
}

bool PopupText::IsEnabled()
{
    return gType != DISABLED;
}

bool PopupText::GetPreventJump()
{
    return gPreventJump;
}

namespace PopupText
{
    int GetNumHints();
}

int PopupText::GetNumHints()
{
    return PopupText::gNumHints;
}
