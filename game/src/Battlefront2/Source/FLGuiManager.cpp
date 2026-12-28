extern "C" {
void Stage2Log(const char* fmt, ...);
double Stage2NowMs(void);
void Stage4Boot(const char* stage, int line);
unsigned R0FrameNo(void);
}
extern "C" int R0ShellPadOn(void);
extern "C" int R0VitaCtlOn(void);
int R0ConScreen(struct lua_State* L, const char* pcScreen);
#include "FLGuiManager.h"
#include "Battlefront2/Source/NetGame.h"

#include <stdio.h>
#include <string.h>

#include "FLInputManager.h"
#include "FLJoystick.h"
#include "GameLoop.h"
#include "PauseMenu.h"
#include "PlayerProfile.h"
#include "GameMemory.h"
#include "GameState.h"
#include "LuaHelper.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Interface/RedIFScreen.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/Memory/RedMemory.h"

namespace FLRenderer
{
void EnableCursor(bool bEnable);
}

static const float kINITIAL_REPEAT_DELAY = 0.65f;
static const float kEXTRA_REPEAT_DELAY = 0.15f;

static char* ERROR_POPUP_NAME = "Popup_Error";

bool g_InputRepeatEnable = true;

MemoryPool GuiManager::Event::sMemoryPool("GuiManager::Event", sizeof(GuiManager::Event));

static GuiManager sInstances[1];

GuiManager* GuiManager::mInstances = sInstances;

GuiManager::InputEventFunction GuiManager::EventToLuaFunction[eEventType_Num] = {
    {eEventType_Input, "Input_"},
    {eEventType_LifeCycle_Init, "Init"},
    {eEventType_LifeCycle_Exit, "Exit"},
    {eEventType_LifeCycle_Enter, "Enter"},
    {eEventType_LifeCycle_Cleanup, "Cleanup"},
    {eEventType_Update, "Update"},
};

GuiManager::InputCodeFunctionExt GuiManager::InputCodeToLuaFunctionExt[eInputCode_Num] = {
    {eInputCode_Accept, "Accept"},
    {eInputCode_Back, "Back"},
    {eInputCode_Misc, "Misc"},
    {eInputCode_Misc2, "Misc2"},
    {eInputCode_Select, "Select"},
    {eInputCode_Start, "Start"},
    {eInputCode_Action1, "Action1"},
    {eInputCode_Action2, "Action2"},
    {eInputCode_Action3, "Action3"},
    {eInputCode_Action4, "Action4"},
    {eInputCode_LTrigger, "LTrigger"},
    {eInputCode_RTrigger, "RTrigger"},
    {eInputCode_LTrigger2, "LTrigger2"},
    {eInputCode_RTrigger2, "RTrigger2"},
    {eInputCode_LTrigger3, "LTrigger3"},
    {eInputCode_RTrigger3, "RTrigger3"},
    {eInputCode_LAJoyUp, "LAJoyUp"},
    {eInputCode_LAJoyRight, "LAJoyRight"},
    {eInputCode_LAJoyDown, "LAJoyDown"},
    {eInputCode_LAJoyLeft, "LAJoyLeft"},
    {eInputCode_RAJoyUp, "RAJoyUp"},
    {eInputCode_RAJoyRight, "RAJoyRight"},
    {eInputCode_RAJoyDown, "RAJoyDown"},
    {eInputCode_RAJoyLeft, "RAJoyLeft"},
    {eInputCode_DPadUp, "DPadUp"},
    {eInputCode_DPadRight, "DPadRight"},
    {eInputCode_DPadDown, "DPadDown"},
    {eInputCode_DPadLeft, "DPadLeft"},
    {eInputCode_GeneralUp, "GeneralUp"},
    {eInputCode_GeneralRight, "GeneralRight"},
    {eInputCode_GeneralDown, "GeneralDown"},
    {eInputCode_GeneralLeft, "GeneralLeft"},
    {eInputCode_Key, "KeyDown"},
};

int GuiManager::mMouseX;

int GuiManager::mMouseY;

unsigned int GuiManager::mCurViewport;

int GuiManager::sStartupDelay;

bool GuiManager::m_InputTriggered[1][26];

KeyGrabber sKeygrabber;

void KeyGrabber::KeyboardEvent(RedInputEventType, RedKeyboard*, unsigned char ucKey,
                               unsigned char ucAscii, unsigned short usFlags)
{
    mStroke.key = ucKey;
    mStroke.ascii = ucAscii;
    mStroke.flags = usFlags;
}

GuiManager::GuiManager() : mEventQueue(64)
{
    Reset();
}

GuiManager::~GuiManager()
{
}

void GuiManager::InitAll()
{
    Event::sMemoryPool.Setup(0x40, Event::sMemoryPool.mSize,
                             Event::sMemoryPool.mGrow);

    GuiManager* pGui = mInstances;
    pGui->mbInitalized = true;
    pGui->mViewport = 0;
    pGui->mJoystickIndex = 0;
}

void GuiManager::ResetAll()
{
    mInstances->Reset();
}

void GuiManager::Reset()
{
    mCurrentGuiLifeCycle = eLifeCycle_Void;
    mJoystickIndex = 0;
    memset(mCurrentScope, 0, sizeof(mCurrentScope));
    memset(mCurrentPopup, 0, sizeof(mCurrentPopup));
    memset(mCurrentError, 0, sizeof(mCurrentError));
    memset(mErrorLevelInfo, 0, sizeof(mErrorLevelInfo));
    ClearScreenStack();
    sStartupDelay = 5;

    mInstances->m_fNextUpTrigger = kINITIAL_REPEAT_DELAY;
    mInstances->m_fNextDownTrigger = kINITIAL_REPEAT_DELAY;
    mInstances->m_fNextLeftTrigger = kINITIAL_REPEAT_DELAY;
    mInstances->m_fNextRightTrigger = kINITIAL_REPEAT_DELAY;

    while (mEventQueue.GetList().GetCount())
    {
        mEventQueue.RemoveFirst();
    }

    mErrorLevel = ERROR_NONE;
    mfnIsErrorResolved = 0;
    mfnOnErrorBoxOk = 0;
    mbInitalized = false;
}

void GuiManager::UpdateAll(float fElapsed)
{
    if (sStartupDelay > 0)
    {
        --sStartupDelay;
    }
    else
    {
        unsigned int uiState = GameState::GetState();
        bool bSplitScreen = uiState == 0x8ff60339   && GameLoop::sShowStats && GameLoop::GetNumCameras() > 1;
        bool bShell = uiState == 0x11e1fc01  ;
        FLInputManager* pInput = FLInputManager::Instance();
        bool bReadAll = pInput->mReadAllControllers;
        bool bBindMultiple = pInput->mAllowBindMultiple;
        int iPrimary = pInput->GetPrimaryPort();

        if (!FLInputManager::s_instance.AnyMissing())
        {
            GuiManager* pGui = mInstances;
            if (pGui->mCurrentError[0] && pGui->mfnIsErrorResolved && pGui->mfnIsErrorResolved())
            {
                mInstances->CloseError(false, false);
            }

            int iController = mInstances->mJoystickIndex;
            GUIInputs* pInputs = 0;
            bool bUseInputs = true;
            if (bSplitScreen)
            {
                if (PlayerPrefs::mAllUserPrefs[0].mJoystick == iPrimary)
                {
                    iController = 0;
                }
            }
            else if (!bShell)
            {
                iController = 0;
            }
            else if (bReadAll)
            {
                if (bBindMultiple)
                {
                    iController = pInput->GetHWPort(0);
                    bUseInputs = iController >= 0;
                }
                else
                {
                    bUseInputs = pInput->IsControllerBound(iController);
                }
            }
            else
            {
                bUseInputs = iPrimary <= 0;
            }
            if (bUseInputs)
            {
                pInputs = pInput->GetPlayerGuiInputs(iController);
            }

            if (bReadAll || bShell || mInstances->mCurrentScope[0] || mInstances->mCurrentError[0])
            {
                mInstances->CollectInputs(0, pInputs, iController, fElapsed);
            }
        }
    }
    mInstances->Update(fElapsed);
}

void GuiManager::_ExitScreen(const char*, bool bArg)
{
    IFScreen* pScreen = IFScreen::Find(mCurrentScope);
    if (pScreen)
    {
        strlcpy(mCurrentScope, pScreen->GetNameStr(), sizeof(mCurrentScope));
        Stage2Log("BOOT t=%.0f SCREEN exit %s", Stage2NowMs(), mCurrentScope);
        if (bArg)
        {
            CallLuaFunctionOfScope(EventToLuaFunction[eEventType_LifeCycle_Exit].luaCallbackFunction, 1.0f, false);
        }
        else
        {
            CallLuaFunctionOfScope(EventToLuaFunction[eEventType_LifeCycle_Exit].luaCallbackFunction, false);
        }
        pScreen->RemoveFromRedScreen();
    }
    mCurrentGuiLifeCycle = eLifeCycle_Exited;
    FLRenderer::EnableCursor(false);
}

static void R0ShellPadTabs(const char* pcScreen);

static void R0ShellPadEnter(const char* pcScreen);

void GuiManager::_EnterScreen(const char* pScreenName, bool bArg)
{
    IFScreen* pScreen = IFScreen::Find(pScreenName);
    if (pScreen)
    {
        strlcpy(mCurrentScope, pScreen->GetNameStr(), sizeof(mCurrentScope));
        Stage2Log("BOOT t=%.0f SCREEN enter %s", Stage2NowMs(), mCurrentScope);
        mScreenStack[mScreenStackPos] = pScreen;
        if (bArg)
        {
            CallLuaFunctionOfScope(EventToLuaFunction[eEventType_LifeCycle_Enter].luaCallbackFunction, 1.0f, false);
        }
        else
        {
            CallLuaFunctionOfScope(EventToLuaFunction[eEventType_LifeCycle_Enter].luaCallbackFunction, false);
        }
        pScreen->AddToRedScreen();
        IFScreen::SetCurScreen(mViewport, pScreen);
        mCurrentGuiLifeCycle = eLifeCycle_Entered;
        FLRenderer::EnableCursor(true);

        if (!R0ConScreen(LuaHelper::mState, mCurrentScope))
        {
        R0ShellPadTabs(mCurrentScope);

        R0ShellPadEnter(mCurrentScope);
        }
    }
    else
    {
        memset(mCurrentScope, 0, sizeof(mCurrentScope));
        mCurrentGuiLifeCycle = eLifeCycle_Void;
    }
    mMouseX = -999;
    mMouseY = -999;
    FLInputManager::Instance()->StopAllRumble();
}

void GuiManager::SetCurrentScreen(const char* pScreen, bool bExitArg, bool bEnterArg)
{
    if (Event::sMemoryPool.mUsed + 2 <= Event::sMemoryPool.GetCount())
    {
        mEventQueue.AddLast(new Event(eEventType_LifeCycle_Exit, bExitArg, 0, mJoystickIndex));
        mEventQueue.AddLast(new Event(eEventType_LifeCycle_Enter, bEnterArg, pScreen, mJoystickIndex));
    }
}

void GuiManager::ChangeToScreen(const char* pScreen, bool, bool bExitArg)
{
    if (mCurrentPopup[0])
    {
        ClosePopup(true);
    }
    if (bExitArg)
    {
        SetCurrentScreen(pScreen, true, true);
    }
    else
    {
        SetCurrentScreen(pScreen, false, true);
    }
}

void GuiManager::PushScreen(const char* pScreen, int iJoystick, int)
{
    if (iJoystick >= 0)
    {
        mJoystickIndex = iJoystick;
    }
    if (mScreenStackPos < 32)
    {
        if (mCurrentPopup[0])
        {
            ClosePopup(true);
        }
        ++mScreenStackPos;
        IFScreen* pIFScreen = IFScreen::Find(pScreen);
        if (pIFScreen)
        {
            mScreenStack[mScreenStackPos] = pIFScreen;
        }
        SetCurrentScreen(pScreen, true, true);
    }
}

void GuiManager::PopScreen(const char* pScreen)
{
    if (mScreenStackPos < 0)
    {
        return;
    }
    if (mCurrentPopup[0])
    {
        ClosePopup(true);
    }

    if (!pScreen)
    {
        --mScreenStackPos;
        if (mScreenStackPos >= 0 && mScreenStack[mScreenStackPos])
        {
            SetCurrentScreen(mScreenStack[mScreenStackPos]->GetNameStr(), false, false);
        }
        else
        {
            SetCurrentScreen("", false, false);
        }
    }
    else
    {
        for (int i = mScreenStackPos; i >= 0; --i)
        {
            if (!_stricmp(mScreenStack[i]->GetNameStr(), pScreen))
            {
                mScreenStackPos = i;
                SetCurrentScreen(mScreenStack[i]->GetNameStr(), false, false);
                return;
            }
        }
    }
}

void GuiManager::ClearScreenStack()
{
    memset(mScreenStack, 0, sizeof(mScreenStack));
    mScreenStackPos = -1;
}

bool GuiManager::IsScreenInStack(const char* pScreen)
{
    for (int i = mScreenStackPos; i >= 0; --i)
    {
        if (!_stricmp(mScreenStack[i]->GetNameStr(), pScreen))
        {
            return true;
        }
    }
    return false;
}

void GuiManager::OpenPopup(const char* pPopup)
{
    if (!mCurrentPopup[0])
    {
        strncpy(mCurrentPopup, pPopup, sizeof(mCurrentPopup));
        RedScreenGroupElement* pGroup = (RedScreenGroupElement*)RedInterfaceElement::Find(mCurrentPopup);
        if (pGroup->IsScreenGroup())
        {
            pGroup->Visible(false);
            pGroup->Visible(true);
            pGroup->AddToRedScreen();
        }
    }
    mMouseX = -999;
    mMouseY = -999;
}

void GuiManager::ClosePopup(bool bClearLua)
{
    if (mCurrentPopup[0])
    {
        if (bClearLua)
        {
            lua_getglobal(LuaHelper::mState, mCurrentPopup);
            if (lua_istable(LuaHelper::mState, -1))
            {
                LuaHelper::TableWriteNil("Open");
            }
            lua_pop(LuaHelper::mState, 1);
            lua_pushnil(LuaHelper::mState);
            lua_setglobal(LuaHelper::mState, "gCurPopup");
        }
        RedScreenGroupElement* pGroup = (RedScreenGroupElement*)RedInterfaceElement::Find(mCurrentPopup);
        if (pGroup->IsScreenGroup())
        {
            pGroup->RemoveFromRedScreen();
            pGroup->Visible(true);
            pGroup->Visible(false);
        }
        memset(mCurrentPopup, 0, sizeof(mCurrentPopup));
    }
    mMouseX = -999;
    mMouseY = -999;
    CallLuaFunctionOfScope("Reactivate", true);
}

bool GuiManager::OpenError(eErrorSeverity eSeverity, const unsigned short* pMessage,
                           bool (*pfnIsResolved)(), void (*pfnErrorBoxOk)(bool))
{
    if (eSeverity >= ERROR_LEAVE_SESSION && eSeverity < mErrorLevel)
    {
        unsigned int uiSize = 2 * PblUnicode::ustrlen(pMessage) + 2;
        unsigned short* pCopy = (unsigned short*)RedAllocFromHeap(GameMemory::RunTimeHeap, uiSize, 0);
        if (pCopy)
        {
            memcpy(pCopy, pMessage, uiSize);
            mErrorLevelInfo[eSeverity].pfnIsResolved = pfnIsResolved;
            mErrorLevelInfo[eSeverity].pMessage = pCopy;
            mErrorLevelInfo[eSeverity].pfnErrorBoxOk = pfnErrorBoxOk;
        }
        return true;
    }

    if (eSeverity == ERROR_NONE || eSeverity < mErrorLevel)
    {
        return false;
    }

    RedScreenGroupElement* pGroup = (RedScreenGroupElement*)RedInterfaceElement::Find(ERROR_POPUP_NAME);
    if (!pGroup || !pGroup->IsScreenGroup())
    {
        return false;
    }

    pGroup->Visible(false);
    pGroup->Visible(true);
    pGroup->AddToRedScreen();
    mMouseX = -999;
    mMouseY = -999;
    strncpy(mCurrentError, ERROR_POPUP_NAME, sizeof(mCurrentError));
    mfnIsErrorResolved = pfnIsResolved;
    mfnOnErrorBoxOk = pfnErrorBoxOk;
    mErrorLevel = eSeverity;

    if (mErrorLevelInfo[eSeverity].pMessage != pMessage)
    {
        if (mErrorLevelInfo[mErrorLevel].pMessage)
        {
            RedFreeToHeap(GameMemory::RunTimeHeap, mErrorLevelInfo[mErrorLevel].pMessage, 0);
            mErrorLevelInfo[mErrorLevel].pMessage = 0;
        }
        unsigned int uiSize = 2 * PblUnicode::ustrlen(pMessage) + 2;
        unsigned short* pCopy = (unsigned short*)RedAllocFromHeap(GameMemory::RunTimeHeap, uiSize, 0);
        if (pCopy)
        {
            memcpy(pCopy, pMessage, uiSize);
            mErrorLevelInfo[eSeverity].pMessage = pCopy;
        }
    }
    mErrorLevelInfo[mErrorLevel].pfnIsResolved = pfnIsResolved;
    mErrorLevelInfo[mErrorLevel].pfnErrorBoxOk = pfnErrorBoxOk;

    CallLuaFunctionOfScope("fnActivate", (float)eSeverity, true);
    CallLuaFunctionOfScope("fnSetTitle", mErrorLevelInfo[eSeverity].pMessage, true);
    FLRenderer::EnableCursor(true);
    return true;
}

void GuiManager::CloseError(bool bOk, bool)
{
    if (!mCurrentError[0])
    {
        return;
    }

    mMouseX = -999;
    mMouseY = -999;
    RedScreenGroupElement* pGroup = (RedScreenGroupElement*)RedInterfaceElement::Find(mCurrentError);
    if (pGroup->IsScreenGroup())
    {
        pGroup->RemoveFromRedScreen();
        pGroup->Visible(true);
        pGroup->Visible(false);
    }
    memset(mCurrentError, 0, sizeof(mCurrentError));

    if (mErrorLevelInfo[mErrorLevel].pMessage)
    {
        RedFreeToHeap(GameMemory::RunTimeHeap, mErrorLevelInfo[mErrorLevel].pMessage, 0);
        mErrorLevelInfo[mErrorLevel].pMessage = 0;
    }
    memset(&mErrorLevelInfo[mErrorLevel], 0, sizeof(ErrorLevelInfo));

    void (*pfnErrorBoxOk)(bool) = mfnOnErrorBoxOk;
    int iLevel = mErrorLevel;
    mErrorLevel = ERROR_NONE;
    mfnIsErrorResolved = 0;
    if (pfnErrorBoxOk)
    {
        mfnOnErrorBoxOk = 0;
        pfnErrorBoxOk(bOk);
    }

    for (; iLevel > 0; --iLevel)
    {
        if (mErrorLevelInfo[iLevel].pMessage)
        {
            OpenError((eErrorSeverity)iLevel, mErrorLevelInfo[iLevel].pMessage,
                      mErrorLevelInfo[iLevel].pfnIsResolved, mErrorLevelInfo[iLevel].pfnErrorBoxOk);
            return;
        }
    }
    CallLuaFunctionOfScope("Reactivate", true);
}

void GuiManager::Update(float fElapsed)
{
    unsigned int uiViewport = mCurViewport;
    mCurViewport = mViewport;
    Event* pEvent = new Event;
    if (pEvent)
    {
        pEvent->type = eEventType_Update;
        pEvent->val.f32 = fElapsed;
        mEventQueue.AddLast(pEvent);
    }
    HandleEvents();
    mCurViewport = uiViewport;
}

const char* GuiManager::GetCurrentFocus() const
{
    if (mCurrentError[0])
    {
        return mCurrentError;
    }
    if (mCurrentPopup[0])
    {
        return mCurrentPopup;
    }
    return mCurrentScope;
}

bool GuiManager::CallLuaFunctionOfScope(const char* pcFunc, bool bPopupOnly)
{
    bool bResult;
    if (mCurrentError[0])
    {
        bResult = LuaHelper::CallTableProcWThis(mCurrentError, pcFunc);
    }
    else
    {
        bool bPopup = mCurrentPopup[0] != 0;
        if (bPopup && bPopupOnly)
        {
            bResult = LuaHelper::CallTableProcWThis(mCurrentPopup, pcFunc);
        }
        else
        {
            if (bPopup)
            {
                LuaHelper::CallTableProcWThis(mCurrentPopup, pcFunc);
            }
            bResult = LuaHelper::CallTableProcWThis(mCurrentScope, pcFunc);
        }
    }
    return bResult;
}

bool GuiManager::CallLuaFunctionOfScope(const char* pcFunc, float fArg, bool bPopupOnly)
{
    if (mCurrentError[0])
    {
        if (strcmp(pcFunc, "Enter"))
        {
            return LuaHelper::CallTableProcWThis(mCurrentError, pcFunc, fArg);
        }
        LuaHelper::CallTableProcWThis(mCurrentError, pcFunc, fArg);
    }
    if (!mCurrentScope[0])
    {
        return false;
    }
    bool bPopup = mCurrentPopup[0] != 0;
    if (bPopup && bPopupOnly)
    {
        return LuaHelper::CallTableProcWThis(mCurrentPopup, pcFunc, fArg);
    }
    if (bPopup)
    {
        LuaHelper::CallTableProcWThis(mCurrentPopup, pcFunc, fArg);
    }
    return LuaHelper::CallTableProcWThis(mCurrentScope, pcFunc, fArg);
}

bool GuiManager::CallLuaFunctionOfScope(const char* pcFunc, const unsigned short* pusArg, bool bPopupOnly)
{
    if (mCurrentError[0])
    {
        if (strcmp(pcFunc, "Enter"))
        {
            return LuaHelper::CallTableProcWThis(mCurrentError, pcFunc, pusArg);
        }
        LuaHelper::CallTableProcWThis(mCurrentError, pcFunc, pusArg);
    }
    if (!mCurrentScope[0])
    {
        return false;
    }
    bool bResult;
    bool bPopup = mCurrentPopup[0] != 0;
    if (bPopup && bPopupOnly)
    {
        bResult = LuaHelper::CallTableProcWThis(mCurrentPopup, pcFunc, pusArg);
    }
    else
    {
        if (bPopup)
        {
            LuaHelper::CallTableProcWThis(mCurrentPopup, pcFunc, pusArg);
        }
        bResult = LuaHelper::CallTableProcWThis(mCurrentScope, pcFunc, pusArg);
    }
    return bResult;
}

static void R0ShellPadField(lua_State* L, const char* pcKey)
{
    lua_pushstring(L, pcKey);
    lua_gettable(L, -2);
}

static void R0ShellPadTabRow(lua_State* L, const char* pcScreen, const char* pcRow)
{
    const int top = lua_gettop(L);
    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    R0ShellPadField(L, pcRow);
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    lua_pushnil(L);
    while (lua_next(L, -2))
    {
        if (lua_istable(L, -1))
        {
            const char* pcTag = "?";
            float fX = 0, fY = 0, fW = 0, fH = 0;
            lua_pushstring(L, "tag"); lua_gettable(L, -2);
            if (lua_isstring(L, -1)) pcTag = lua_tostring(L, -1);
            lua_pop(L, 1);
            lua_pushstring(L, "x"); lua_gettable(L, -2);
            if (lua_isnumber(L, -1)) fX = (float)lua_tonumber(L, -1);
            lua_pop(L, 1);
            lua_pushstring(L, "y"); lua_gettable(L, -2);
            if (lua_isnumber(L, -1)) fY = (float)lua_tonumber(L, -1);
            lua_pop(L, 1);
            lua_pushstring(L, "btnw"); lua_gettable(L, -2);
            if (lua_isnumber(L, -1)) fW = (float)lua_tonumber(L, -1);
            lua_pop(L, 1);
            lua_pushstring(L, "btnh"); lua_gettable(L, -2);
            if (lua_isnumber(L, -1)) fH = (float)lua_tonumber(L, -1);
            lua_pop(L, 1);
            Stage2Log("R0SHELLPAD tab screen=%s row=%s tag=%s x=%.1f y=%.1f w=%.1f h=%.1f",
                      pcScreen, pcRow, pcTag, fX, fY, fW, fH);
        }
        lua_pop(L, 1);
    }
    lua_settop(L, top);
}
static void R0ShellPadTabs(const char* pcScreen)
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    R0ShellPadTabRow(L, pcScreen, "_Tabs");
    R0ShellPadTabRow(L, pcScreen, "_Tabs1");
    R0ShellPadTabRow(L, pcScreen, "_Tabs2");
    R0ShellPadTabRow(L, pcScreen, "_Tabs3");
    lua_settop(L, top);
}

static void R0ShellPadListLog(void);

static void R0ShellPadSnap()
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);

    lua_getglobal(L, "gCurPopup");
    const bool bPopup = !lua_isnil(L, -1);
    lua_settop(L, top);
    if (bPopup)
    {
        return;
    }

    lua_getglobal(L, "gMouseListBox");
    const bool bListFocused = !lua_isnil(L, -1);
    lua_settop(L, top);
    if (bListFocused)
    {
        R0ShellPadListLog();
        return;
    }

    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    R0ShellPadField(L, "CurButton");
    const bool bHasFocus = lua_type(L, -1) == LUA_TSTRING;
    lua_settop(L, top);
    if (bHasFocus)
    {
        return;
    }

    lua_getglobal(L, "gCurScreenTable");
    R0ShellPadField(L, "listbox");
    if (lua_istable(L, -1))
    {
        lua_pushvalue(L, -1);
        lua_setglobal(L, "gMouseListBox");
    }
    lua_settop(L, top);

    char acScreen[128] = "";
    lua_getglobal(L, "gCurScreenTable");
    R0ShellPadField(L, "buttons");
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    R0ShellPadField(L, "TagOfFirst");
    if (!lua_isstring(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    strlcpy(acScreen, lua_tostring(L, -1), sizeof(acScreen));
    {
        lua_settop(L, top);
        lua_getglobal(L, "gCurScreenTable");
        R0ShellPadField(L, "buttons");
        const int btab = lua_gettop(L);
        lua_pushstring(L, acScreen);
        lua_gettable(L, btab);
        bool bad = false;
        if (lua_istable(L, -1))
        {
            lua_pushstring(L, "bDimmed"); lua_gettable(L, -2); bad = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
            lua_pushstring(L, "hidden"); lua_gettable(L, -2); bad = bad || lua_toboolean(L, -1) != 0; lua_pop(L, 1);
        }
        lua_pop(L, 1);
        if (bad)
        {
            char best[128] = ""; float bestY = 1e30f;
            lua_pushnil(L);
            while (lua_next(L, btab) != 0)
            {
                if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1))
                {
                    lua_pushstring(L, "bDimmed"); lua_gettable(L, -2); const bool dim = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
                    lua_pushstring(L, "hidden"); lua_gettable(L, -2); const bool hid = lua_toboolean(L, -1) != 0; lua_pop(L, 1);
                    lua_pushstring(L, "tag"); lua_gettable(L, -2); const bool isBtn = lua_isstring(L, -1) != 0; lua_pop(L, 1);
                    lua_pushstring(L, "y"); lua_gettable(L, -2); const float y = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 1e29f; lua_pop(L, 1);
                    if (isBtn && !dim && !hid && y < bestY) { bestY = y; strlcpy(best, lua_tostring(L, -2), sizeof(best)); }
                }
                lua_pop(L, 1);
            }
            Stage2Log("R0SHELLPAD snap skips dimmed %s -> %s", acScreen, best[0] ? best : "(none)");
            if (!best[0]) { lua_settop(L, top); return; }
            strlcpy(acScreen, best, sizeof(acScreen));
        }
        lua_settop(L, top);
    }
    lua_getglobal(L, "SetCurButton");
    if (lua_isfunction(L, -1))
    {
        lua_pushstring(L, acScreen);
        if (lua_pcall(L, 1, 0, 0) == 0)
        {
            Stage2Log("R0SHELLPAD focus snap tag=%s", acScreen);
        }
        else
        {
            Stage2Log("R0SHELLPAD focus snap FAILED (%s)", lua_tostring(L, -1));
        }
    }
    lua_settop(L, top);
}

static int s_r0TabRow = -1;

static int R0ShellPadTabRowCount(lua_State* L, const char* pcRow, float* pfY)
{
    const int top = lua_gettop(L);
    int n = 0;
    if (pfY)
    {
        *pfY = 0.0f;
    }
    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return 0;
    }
    R0ShellPadField(L, pcRow);
    if (lua_istable(L, -1))
    {
        lua_pushnil(L);
        while (lua_next(L, -2))
        {
            if (lua_istable(L, -1))
            {
                if (n == 0 && pfY)
                {
                    lua_pushstring(L, "y");
                    lua_gettable(L, -2);
                    if (lua_isnumber(L, -1))
                    {
                        *pfY = (float)lua_tonumber(L, -1);
                    }
                    lua_pop(L, 1);
                }
                ++n;
            }
            lua_pop(L, 1);
        }
    }
    lua_settop(L, top);
    return n;
}

static void R0ShellPadTabRowNext(void)
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    lua_State* L = LuaHelper::mState;
    static const char* kRows[4] = { "_Tabs", "_Tabs1", "_Tabs2", "_Tabs3" };
    int aiRows[4];
    int nRows = 0;
    for (int r = 0; r < 4; ++r)
    {
        float fY = 0.0f;
        if (R0ShellPadTabRowCount(L, kRows[r], &fY) >= 2 && fY <= 60.0f)
        {
            aiRows[nRows++] = r;
        }
    }
    if (nRows < 1)
    {
        return;
    }
    int iCur = 0;
    for (int i = 0; i < nRows; ++i)
    {
        if (aiRows[i] == s_r0TabRow)
        {
            iCur = i;
        }
    }
    iCur = (s_r0TabRow < 0) ? 0 : (iCur + 1) % nRows;
    s_r0TabRow = aiRows[iCur];
    Stage2Log("R0SHELLPAD tab row=%s rowindex=%d of=%d", kRows[s_r0TabRow], iCur + 1, nRows);
}

static bool R0ShellPadGetFieldTable(lua_State* L, int iTable, const char* pcKey);
static bool R0ShellPadFieldString(lua_State* L, int iTable, const char* pcKey, char* pcOut, size_t n);
static bool R0ShellPadFieldNumber(lua_State* L, int iTable, const char* pcKey, double* pd);

static void R0ShellPadRowInfo(lua_State* L, const char* pcRow, int* pn, float* pfY, bool* pbSingle,
                              bool* pbMiniQuitOnly)
{
    const int top = lua_gettop(L);
    int n = 0;
    float fY = 0.0f;
    bool bSingle = false, bOnly = true;
    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1) || !R0ShellPadGetFieldTable(L, -1, pcRow))
    {
        lua_settop(L, top);
        *pn = 0; *pfY = 0.0f; *pbSingle = false; *pbMiniQuitOnly = true;
        return;
    }
    const int iRow = lua_gettop(L);
    lua_pushnil(L);
    while (lua_next(L, iRow))
    {
        if (lua_istable(L, -1))
        {
            char acTag[48] = "";
            if (R0ShellPadFieldString(L, -1, "tag", acTag, sizeof(acTag)))
            {
                if (n == 0)
                {
                    double dY = 0.0;
                    if (R0ShellPadFieldNumber(L, -1, "y", &dY))
                    {
                        fY = (float)dY;
                    }
                }
                if (!strcmp(acTag, "_tab_single"))
                {
                    bSingle = true;
                }
                if (strcmp(acTag, "_tab_mini") && strcmp(acTag, "_tab_quit"))
                {
                    bOnly = false;
                }
            }
            ++n;
        }
        lua_pop(L, 1);
    }
    lua_settop(L, top);
    *pn = n;
    *pfY = fY;
    *pbSingle = bSingle;
    *pbMiniQuitOnly = (n > 0) && bOnly;
}

static int R0ShellPadPickRow(lua_State* L)
{
    static const char* kRows[4] = { "_Tabs", "_Tabs1", "_Tabs2", "_Tabs3" };
    int aiN[4];
    float afY[4];
    bool abSingle[4], abOnly[4];
    for (int r = 0; r < 4; ++r)
    {
        R0ShellPadRowInfo(L, kRows[r], &aiN[r], &afY[r], &abSingle[r], &abOnly[r]);
    }
    for (int r = 0; r < 4; ++r)
    {
        if (aiN[r] >= 2 && !abOnly[r] && !abSingle[r] && afY[r] > 30.0f)
        {
            return r;
        }
    }
    for (int r = 0; r < 4; ++r)
    {
        if (aiN[r] >= 2 && !abOnly[r] && !abSingle[r])
        {
            return r;
        }
    }
    for (int r = 0; r < 4; ++r)
    {
        if (aiN[r] >= 2)
        {
            return r;
        }
    }
    return -1;
}

static void R0ShellPadTabSwitch(int iDir)
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }

    static unsigned s_lastFrame = 0xFFFFFFFFu;
    if (s_lastFrame == R0FrameNo())
    {
        return;
    }
    s_lastFrame = R0FrameNo();
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    static const char* kRows[4] = { "_Tabs", "_Tabs1", "_Tabs2", "_Tabs3" };

    int iRow = -1;
    if (s_r0TabRow >= 0 && s_r0TabRow < 4 && R0ShellPadTabRowCount(L, kRows[s_r0TabRow], 0) >= 2)
    {
        iRow = s_r0TabRow;
    }
    if (iRow < 0)
    {
        iRow = R0ShellPadPickRow(L);
    }
    if (iRow < 0)
    {
        return;
    }

    char acTag[12][64];
    char acScr[12][64];
    float afX[12];
    float afY[12];
    int iN = 0;
    for (int i = 0; i < 12; ++i) { acTag[i][0] = 0; acScr[i][0] = 0; }
    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    R0ShellPadField(L, kRows[iRow]);
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    lua_pushnil(L);
    while (lua_next(L, -2) && iN < 12)
    {
        if (lua_istable(L, -1))
        {
            lua_pushstring(L, "tag"); lua_gettable(L, -2);
            if (lua_isstring(L, -1)) strlcpy(acTag[iN], lua_tostring(L, -1), sizeof(acTag[iN]));
            lua_pop(L, 1);
            lua_pushstring(L, "screen"); lua_gettable(L, -2);
            if (lua_isstring(L, -1)) strlcpy(acScr[iN], lua_tostring(L, -1), sizeof(acScr[iN]));
            lua_pop(L, 1);
            lua_pushstring(L, "x"); lua_gettable(L, -2);
            afX[iN] = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f;
            lua_pop(L, 1);
            lua_pushstring(L, "y"); lua_gettable(L, -2);
            afY[iN] = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f;
            lua_pop(L, 1);
            ++iN;
        }
        lua_pop(L, 1);
    }
    lua_settop(L, top);
    if (iN < 2)
    {
        return;
    }

    for (int i = 1; i < iN; ++i)
        for (int j = i; j > 0 && afX[j - 1] > afX[j]; --j)
        {
            float fx = afX[j - 1]; afX[j - 1] = afX[j]; afX[j] = fx;
            float fy = afY[j - 1]; afY[j - 1] = afY[j]; afY[j] = fy;
            char t[64]; memcpy(t, acTag[j - 1], sizeof(t)); memcpy(acTag[j - 1], acTag[j], sizeof(t)); memcpy(acTag[j], t, sizeof(t));
            memcpy(t, acScr[j - 1], sizeof(t)); memcpy(acScr[j - 1], acScr[j], sizeof(t)); memcpy(acScr[j], t, sizeof(t));
        }

    int iCur = 0;
    bool bHaveStatic = false;
    static char s_rowKey[256];
    static int s_rowIdx = -1;
    char acKey[256] = "";
    for (int i = 0; i < iN; ++i) { strlcat(acKey, acTag[i], sizeof(acKey)); strlcat(acKey, "|", sizeof(acKey)); }

    if (s_rowIdx >= 0 && s_rowIdx < iN && !strcmp(acKey, s_rowKey))
    {
        iCur = s_rowIdx;
        bHaveStatic = true;
    }
    char acCur[64] = "";
    const char* pcScope = GuiManager::Instance()->GetCurrentFocus();
    lua_getglobal(L, "gCurScreenTable");
    if (lua_istable(L, -1))
    {
        R0ShellPadField(L, "CurButton");
        if (lua_isstring(L, -1)) strlcpy(acCur, lua_tostring(L, -1), sizeof(acCur));
    }
    lua_settop(L, top);
    if (!bHaveStatic)
    {
        for (int i = 0; i < iN; ++i)
            if (pcScope && acScr[i][0] && !strcmp(acScr[i], pcScope)) { iCur = i; break; }
        for (int i = 0; i < iN; ++i)
            if (!strcmp(acTag[i], acCur)) { iCur = i; break; }
    }
    const int iNext = (iCur + iDir + iN) % iN;
    s_rowIdx = iNext;
    strlcpy(s_rowKey, acKey, sizeof(s_rowKey));

    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1))
    {
        lua_settop(L, top);
        return;
    }
    lua_pushstring(L, "CurButton");
    lua_pushstring(L, acTag[iNext]);
    lua_settable(L, -3);
    lua_settop(L, top);
    Stage2Log("R0SHELLPAD tab trigger dir=%d row=%s from=%s to=%s", iDir, kRows[iRow], acCur, acTag[iNext]);
    LuaHelper::CallTableProcWThis(GuiManager::Instance()->GetCurrentFocus(), "Input_Accept");
    lua_settop(L, top);
}

static const char* kR0ListFields[] = {
    "MapListbox", "PlayListbox", "ModeListbox", "EraListbox", "listbox",
    "listboxL", "listboxR", "LeftList", "mode_listbox", "diff_listbox",
    "LeaderboardList", "OptionListbox",
};

static int R0ShellPadAbs(lua_State* L, int iTable)
{
    return (iTable < 0) ? lua_gettop(L) + iTable + 1 : iTable;
}

static bool R0ShellPadGetFieldTable(lua_State* L, int iTable, const char* pcKey)
{
    iTable = R0ShellPadAbs(L, iTable);
    lua_pushstring(L, pcKey);
    lua_gettable(L, iTable);
    if (lua_istable(L, -1))
    {
        return true;
    }
    lua_pop(L, 1);
    return false;
}

static bool R0ShellPadFieldString(lua_State* L, int iTable, const char* pcKey, char* pcOut, size_t n)
{
    iTable = R0ShellPadAbs(L, iTable);
    lua_pushstring(L, pcKey);
    lua_gettable(L, iTable);
    const bool b = lua_isstring(L, -1) != 0;
    if (b)
    {
        strlcpy(pcOut, lua_tostring(L, -1), n);
    }
    lua_pop(L, 1);
    return b;
}

static bool R0ShellPadFieldNumber(lua_State* L, int iTable, const char* pcKey, double* pd)
{
    iTable = R0ShellPadAbs(L, iTable);
    lua_pushstring(L, pcKey);
    lua_gettable(L, iTable);
    const bool b = lua_isnumber(L, -1) != 0;
    if (b)
    {
        *pd = lua_tonumber(L, -1);
    }
    lua_pop(L, 1);
    return b;
}

static const char* R0ShellPadFindList(lua_State* L)
{
    const int top = lua_gettop(L);
    for (unsigned i = 0; i < sizeof(kR0ListFields) / sizeof(kR0ListFields[0]); ++i)
    {
        lua_settop(L, top);
        lua_getglobal(L, "gCurScreenTable");
        if (!lua_istable(L, -1))
        {
            lua_settop(L, top);
            return 0;
        }
        if (R0ShellPadGetFieldTable(L, -1, kR0ListFields[i]))
        {
            const int iList = lua_gettop(L);
            if (R0ShellPadGetFieldTable(L, iList, "Contents") &&
                R0ShellPadGetFieldTable(L, iList, "Layout"))
            {
                lua_settop(L, top);
                return kR0ListFields[i];
            }
        }
    }
    lua_settop(L, top);
    return 0;
}

static void R0ShellPadListApply(const char* pcScreen, const char* pcField)
{
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1) || !R0ShellPadGetFieldTable(L, -1, pcField))
    {
        lua_settop(L, top);
        return;
    }
    const int iList = lua_gettop(L);
    if (!R0ShellPadGetFieldTable(L, iList, "Contents") ||
        !R0ShellPadGetFieldTable(L, iList, "Layout"))
    {
        lua_settop(L, top);
        return;
    }
    const int iContents = lua_gettop(L) - 1;
    const int iLayout = lua_gettop(L);

    int n = 0;
    while (1)
    {
        lua_rawgeti(L, iContents, n + 1);
        const bool bNil = lua_isnil(L, -1) != 0;
        lua_pop(L, 1);
        if (bNil)
        {
            break;
        }
        ++n;
    }

    double dSel = 0.0, dCur = 0.0;
    const bool bSel = R0ShellPadFieldNumber(L, iLayout, "SelectedIdx", &dSel);
    const bool bCur = R0ShellPadFieldNumber(L, iLayout, "CursorIdx", &dCur);
    int iSel = (bSel && dSel >= 1.0) ? (int)dSel : 1;
    if (iSel > n && n > 0)
    {
        iSel = n;
    }
    int iCur = (bCur && dCur >= 1.0) ? (int)dCur : iSel;

    lua_pushstring(L, "CursorIdx");
    lua_pushnumber(L, iCur);
    lua_settable(L, iLayout);

    lua_pushvalue(L, iList);
    lua_setglobal(L, "gMouseListBox");

    lua_getglobal(L, "ListManager_fnFillContents");
    if (lua_isfunction(L, -1))
    {
        lua_pushvalue(L, iList);
        lua_pushvalue(L, iContents);
        lua_pushvalue(L, iLayout);
        if (lua_pcall(L, 3, 0, 0) != 0)
        {
            Stage2Log("R0SHELLPAD list fill FAILED (%s)", lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    }
    else
    {
        lua_pop(L, 1);
    }

    char acName[96] = "";
    lua_rawgeti(L, iContents, iCur);
    if (lua_istable(L, -1))
    {
        if (!R0ShellPadFieldString(L, -1, "mapluafile", acName, sizeof(acName)) &&
            !R0ShellPadFieldString(L, -1, "Map", acName, sizeof(acName)) &&
            !R0ShellPadFieldString(L, -1, "name", acName, sizeof(acName)) &&
            !R0ShellPadFieldString(L, -1, "map", acName, sizeof(acName)))
        {
            acName[0] = 0;
        }
    }
    const char* pcScreenSafe = pcScreen ? pcScreen : "?";

    {
        static char s_dumpScreen[128] = "";
        static char s_dumpField[64] = "";
        if (strcmp(s_dumpScreen, pcScreenSafe) || strcmp(s_dumpField, pcField))
        {
            strlcpy(s_dumpScreen, pcScreenSafe, sizeof(s_dumpScreen));
            strlcpy(s_dumpField, pcField, sizeof(s_dumpField));
            for (int i = 1; i <= n && i <= 24; ++i)
            {
                char acItem[96] = "";
                lua_rawgeti(L, iContents, i);
                if (lua_istable(L, -1))
                {
                    if (!R0ShellPadFieldString(L, -1, "mapluafile", acItem, sizeof(acItem)) &&
                        !R0ShellPadFieldString(L, -1, "Map", acItem, sizeof(acItem)) &&
                        !R0ShellPadFieldString(L, -1, "name", acItem, sizeof(acItem)) &&
                        !R0ShellPadFieldString(L, -1, "map", acItem, sizeof(acItem)))
                    {
                        acItem[0] = 0;
                    }
                }
                lua_pop(L, 1);
                Stage2Log("R0SHELLPAD listitem i=%d name=\"%s\"", i, acItem);
            }
        }
    }
    lua_settop(L, top);
    Stage2Log("R0SHELLPAD list screen=%s field=%s rows=%d sel=%d cur=%d row=\"%s\"",
              pcScreenSafe, pcField, n, iSel, iCur, acName);
}

static void R0ShellPadListLog(void)
{
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    const char* pcField = R0ShellPadFindList(L);
    if (!pcField)
    {
        return;
    }
    lua_getglobal(L, "gCurScreenTable");
    if (!lua_istable(L, -1) || !R0ShellPadGetFieldTable(L, -1, pcField))
    {
        lua_settop(L, top);
        return;
    }
    const int iList = lua_gettop(L);
    if (!R0ShellPadGetFieldTable(L, iList, "Contents") ||
        !R0ShellPadGetFieldTable(L, iList, "Layout"))
    {
        lua_settop(L, top);
        return;
    }
    const int iContents = lua_gettop(L) - 1;
    const int iLayout = lua_gettop(L);
    double dSel = 0.0;
    R0ShellPadFieldNumber(L, iLayout, "SelectedIdx", &dSel);
    const int iSel = (int)dSel;

    lua_pushstring(L, "CursorIdx");
    lua_pushnumber(L, iSel);
    lua_settable(L, iLayout);
    lua_getglobal(L, "ListManager_fnFillContents");
    if (lua_isfunction(L, -1))
    {
        lua_pushvalue(L, iList);
        lua_pushvalue(L, iContents);
        lua_pushvalue(L, iLayout);
        if (lua_pcall(L, 3, 0, 0) != 0)
        {
            lua_pop(L, 1);
        }
    }
    else
    {
        lua_pop(L, 1);
    }
    char acName[96] = "";
    lua_rawgeti(L, iContents, iSel);
    if (lua_istable(L, -1))
    {
        if (!R0ShellPadFieldString(L, -1, "mapluafile", acName, sizeof(acName)) &&
            !R0ShellPadFieldString(L, -1, "Map", acName, sizeof(acName)) &&
            !R0ShellPadFieldString(L, -1, "name", acName, sizeof(acName)) &&
            !R0ShellPadFieldString(L, -1, "map", acName, sizeof(acName)))
        {
            acName[0] = 0;
        }
    }
    lua_settop(L, top);
    static char s_lastField[64] = "";
    static int s_lastSel = -1;
    if (s_lastSel == iSel && !strcmp(s_lastField, pcField))
    {
        return;
    }
    strlcpy(s_lastField, pcField, sizeof(s_lastField));
    s_lastSel = iSel;
    Stage2Log("R0SHELLPAD list row=%d field=%s name=\"%s\"", iSel, pcField, acName);
}

static void R0ShellPadListSeed(const char* pcScreen, bool bForce){
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    static char s_screen[128];
    if (!bForce && !strcmp(s_screen, pcScreen ? pcScreen : ""))
    {
        return;
    }
    strlcpy(s_screen, pcScreen ? pcScreen : "", sizeof(s_screen));
    lua_State* L = LuaHelper::mState;
    const char* pcField = R0ShellPadFindList(L);
    if (!pcField)
    {
        return;
    }
    R0ShellPadListApply(pcScreen, pcField);
}

static const char* kR0ButtonContainers[] = { "map_buttons", "buttons", "option_buttons", "AddDelContainer" };

struct R0RingItem
{
    char acTag[48];
    float fX, fY;
};

static int R0ShellPadRingCollect(lua_State* L, R0RingItem* pItems, int nMax)
{
    int n = 0;
    const int top = lua_gettop(L);
    for (unsigned c = 0; c < sizeof(kR0ButtonContainers) / sizeof(kR0ButtonContainers[0]); ++c)
    {
        lua_settop(L, top);
        lua_getglobal(L, "gCurScreenTable");
        if (!lua_istable(L, -1) || !R0ShellPadGetFieldTable(L, -1, kR0ButtonContainers[c]))
        {
            continue;
        }
        const int iCont = lua_gettop(L);
        double dCX = 0.0, dCY = 0.0;
        R0ShellPadFieldNumber(L, iCont, "x", &dCX);
        R0ShellPadFieldNumber(L, iCont, "y", &dCY);
        lua_pushnil(L);
        while (lua_next(L, iCont) && n < nMax)
        {
            if (lua_istable(L, -1))
            {
                R0RingItem it;
                it.acTag[0] = 0;
                double dX = 0.0, dY = 0.0;
                if (R0ShellPadFieldString(L, -1, "tag", it.acTag, sizeof(it.acTag)) && it.acTag[0])
                {
                    double dHidden = 0.0;
                    const bool bHidden1 = R0ShellPadFieldNumber(L, -1, "bHidden", &dHidden) && dHidden != 0.0;
                    const bool bHidden2 = R0ShellPadFieldNumber(L, -1, "hidden", &dHidden) && dHidden != 0.0;
                    if (!bHidden1 && !bHidden2)
                    {
                        R0ShellPadFieldNumber(L, -1, "x", &dX);
                        R0ShellPadFieldNumber(L, -1, "y", &dY);
                        it.fX = (float)(dCX + dX);
                        it.fY = (float)(dCY + dY);
                        pItems[n++] = it;
                    }
                }
            }
            lua_pop(L, 1);
        }
    }
    lua_settop(L, top);

    for (int i = 1; i < n; ++i)
    {
        for (int j = i; j > 0; --j)
        {
            const bool bSwap = (pItems[j - 1].fY > pItems[j].fY + 0.5f) ||
                               (pItems[j - 1].fY > pItems[j].fY - 0.5f && pItems[j - 1].fX > pItems[j].fX);
            if (!bSwap)
            {
                break;
            }
            R0RingItem t = pItems[j - 1];
            pItems[j - 1] = pItems[j];
            pItems[j] = t;
        }
    }
    return n;
}

static bool R0ShellPadPushButton(lua_State* L, const char* pcTag)
{
    const int top = lua_gettop(L);
    for (unsigned c = 0; c < sizeof(kR0ButtonContainers) / sizeof(kR0ButtonContainers[0]); ++c)
    {
        lua_settop(L, top);
        lua_getglobal(L, "gCurScreenTable");
        if (!lua_istable(L, -1) || !R0ShellPadGetFieldTable(L, -1, kR0ButtonContainers[c]))
        {
            continue;
        }
        const int iCont = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, iCont))
        {
            if (lua_istable(L, -1))
            {
                char acTag[48] = "";
                if (R0ShellPadFieldString(L, -1, "tag", acTag, sizeof(acTag)) && !strcmp(acTag, pcTag))
                {
                    lua_pushvalue(L, -1);
                    lua_replace(L, top + 1);
                    lua_settop(L, top + 1);
                    return true;
                }
            }
            lua_pop(L, 1);
        }
    }
    lua_settop(L, top);
    return false;
}

static void R0ShellPadRingFocus(const char* pcScreen, const char* pcTag)
{
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    bool bOk = false;
    if (R0ShellPadPushButton(L, pcTag))
    {
        lua_getglobal(L, "SetCurButtonTable");
        if (lua_isfunction(L, -1))
        {
            lua_pushvalue(L, -2);
            if (lua_pcall(L, 1, 0, 0) == 0)
            {
                bOk = true;
            }
            else
            {
                Stage2Log("R0SHELLPAD ring focus FAILED (%s)", lua_tostring(L, -1));
                lua_pop(L, 1);
            }
        }
    }
    lua_settop(L, top);

    lua_pushnil(L);
    lua_setglobal(L, "gMouseListBox");
    Stage2Log("R0SHELLPAD ring screen=%s tag=%s ok=%d", pcScreen ? pcScreen : "?", pcTag, bOk ? 1 : 0);
}

static void R0ShellPadRing(int iDir)
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    lua_State* L = LuaHelper::mState;
    const char* pcScreen = GuiManager::Instance()->GetCurrentFocus();
    static char s_screen[128];
    static int s_idx = -1;
    if (!pcScreen)
    {
        pcScreen = "?";
    }
    if (strcmp(s_screen, pcScreen))
    {
        strlcpy(s_screen, pcScreen, sizeof(s_screen));
        s_idx = -1;
    }

    R0RingItem aItems[48];
    const int n = R0ShellPadRingCollect(L, aItems, 48);
    if (n <= 0)
    {
        return;
    }
    {
        static char s_dumpScreen[128] = "";
        if (strcmp(s_dumpScreen, pcScreen))
        {
            strlcpy(s_dumpScreen, pcScreen, sizeof(s_dumpScreen));
            for (int i = 0; i < n; ++i)
            {
                Stage2Log("R0SHELLPAD ringitem screen=%s i=%d tag=%s x=%.1f y=%.1f", pcScreen, i,
                          aItems[i].acTag, aItems[i].fX, aItems[i].fY);
            }
        }
    }

    lua_getglobal(L, "gMouseListBox");
    const bool bListFocused = !lua_isnil(L, -1);
    lua_pop(L, 1);

    const char* pcField = R0ShellPadFindList(L);
    const int iCycle = n + (pcField ? 1 : 0);

    if (bListFocused && iDir > 0)
    {

        int iStart = 0;
        for (int i = 0; i < n; ++i)
        {
            if (!strcmp(aItems[i].acTag, "_map_add"))
            {
                iStart = i;
                break;
            }
        }
        s_idx = iStart;
    }
    else
    {
        s_idx = (s_idx + iDir + iCycle) % iCycle;
    }

    if (s_idx >= n)
    {

        if (pcField)
        {
            R0ShellPadListApply(pcScreen, pcField);
        }
        return;
    }
    R0ShellPadRingFocus(pcScreen, aItems[s_idx].acTag);
}

static bool R0ShellPadTagIsTab(lua_State* L, const char* pcTag)
{
    static const char* kRows[4] = { "_Tabs", "_Tabs1", "_Tabs2", "_Tabs3" };
    const int top = lua_gettop(L);
    for (int r = 0; r < 4; ++r)
    {
        lua_settop(L, top);
        lua_getglobal(L, "gCurScreenTable");
        if (!lua_istable(L, -1) || !R0ShellPadGetFieldTable(L, -1, kRows[r]))
        {
            continue;
        }
        const int iRow = lua_gettop(L);
        lua_pushnil(L);
        while (lua_next(L, iRow))
        {
            if (lua_istable(L, -1))
            {
                char acTag[48] = "";
                if (R0ShellPadFieldString(L, -1, "tag", acTag, sizeof(acTag)) && !strcmp(acTag, pcTag))
                {
                    lua_settop(L, top);
                    return true;
                }
            }
            lua_pop(L, 1);
        }
    }
    lua_settop(L, top);
    return false;
}

static void R0ShellPadEnter(const char* pcScreen)
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);

    char acCur[64] = "";
    lua_getglobal(L, "gCurScreenTable");
    if (lua_istable(L, -1))
    {
        R0ShellPadFieldString(L, -1, "CurButton", acCur, sizeof(acCur));
    }
    lua_settop(L, top);
    if (!acCur[0] || !R0ShellPadTagIsTab(L, acCur))
    {
        lua_getglobal(L, "gCurScreenTable");
        if (lua_istable(L, -1))
        {
            lua_pushstring(L, "CurButton");
            lua_pushnil(L);
            lua_settable(L, -3);
        }
        lua_settop(L, top);
    }
    lua_pushnil(L);
    lua_setglobal(L, "gMouseListBox");
    s_r0TabRow = -1;
    Stage2Log("R0SHELLPAD enter screen=%s", pcScreen ? pcScreen : "?");
}

static void R0ShellPadFocus(int iCode)
{
    if (!(R0ShellPadOn() || R0VitaCtlOn()) || !LuaHelper::mState)
    {
        return;
    }
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    lua_getglobal(L, "gMouseListBox");
    const bool bListFocused = !lua_isnil(L, -1);
    lua_settop(L, top);
    if (bListFocused)
    {
        R0ShellPadListLog();
        return;
    }

    char acSnap[64] = "";
    lua_getglobal(L, "gCurScreenTable");
    if (lua_istable(L, -1) && R0ShellPadGetFieldTable(L, -1, "buttons"))
    {
        R0ShellPadFieldString(L, -1, "TagOfFirst", acSnap, sizeof(acSnap));
    }
    lua_settop(L, top);

    const char* pcScreen = GuiManager::Instance()->GetCurrentFocus();
    const char* pcField = R0ShellPadFindList(L);
    if (iCode != 0)
    {

        if (pcField)
        {
            R0ShellPadListApply(pcScreen ? pcScreen : "?", pcField);
            return;
        }
        R0ShellPadSnap();
        return;
    }

    if (acSnap[0])
    {
        R0ShellPadSnap();
    }
}

extern "C" void R0PadFocusFirst(void) { R0ShellPadSnap(); }
extern "C" int R0ConMenuOn(void);
extern "C" int R0TouchAbs(int* x, int* y);

static bool R0ResultsPad(const char* pcScreen, int iCode, bool* pbResults)
{
    const bool bTeam = !strcmp(pcScreen, "ifs_teamstats");
    const bool bPersonal = !strcmp(pcScreen, "ifs_personalstats");
    *pbResults = GameLoop::sShowStats && (bTeam || bPersonal || !strcmp(pcScreen, "ifs_careerstats"));
    int iX, iY;
    if (!*pbResults || !LuaHelper::mState || !(R0ShellPadOn() || R0VitaCtlOn()) || R0TouchAbs(&iX, &iY))
    {
        return false;
    }
    if (iCode == GuiManager::eInputCode_Misc)
    {

        if (NetGame::IsEnabled() && NetGame::IsClient() && !NetGameP::HasHostCycled())
        {
            Stage2Log("R0RESULTS pad: done, the host is still on the results");
            return true;
        }
        Stage2Log("R0RESULTS pad: done, from %s", pcScreen);
        lua_dostring(LuaHelper::mState, "ScriptCB_SndPlaySound('shell_menu_exit')");
        PauseMenu::SetStatsDone();
        return true;
    }
    if (bTeam && iCode == GuiManager::eInputCode_Back)
    {
        return true;
    }
    lua_State* L = LuaHelper::mState;
    const int top = lua_gettop(L);
    lua_pushnil(L);
    lua_setglobal(L, "gMouseListBox");
    if ((bTeam || bPersonal) && iCode == GuiManager::eInputCode_Accept)
    {
        lua_getglobal(L, pcScreen);
        if (lua_istable(L, -1))
        {
            lua_pushstring(L, "CurButton");
            lua_pushstring(L, bTeam ? "details" : "nextPage");
            lua_settable(L, -3);
        }
        Stage2Log("R0RESULTS pad: %s on %s", bTeam ? "details" : "career", pcScreen);
    }
    lua_settop(L, top);
    return false;
}

void GuiManager::UpdateCursor()
{
    int iTouchX, iTouchY;
    if (R0ConMenuOn() && !R0TouchAbs(&iTouchX, &iTouchY)) return;
    float fX = (float)mMouseX;
    float fY = (float)mMouseY;
    LuaHelper::CallTableProcWThis(Instance()->GetCurrentFocus(), "HandleMouse", fX, fY);
}

void GuiManager::HandleEvents()
{
    while (mEventQueue.GetList().GetCount())
    {
        PblList<Event*>::Itor it(mEventQueue.GetList().GetFirst());
        Event* pEvent = *it;
        mEventQueue.RemoveFirst();

        switch (pEvent->type)
        {
        case eEventType_Input:
            if (pEvent->val.i32 == eInputCode_Coords)
            {
                const char* pcScope = Instance()->mCurrentScope;
                if (pcScope && pcScope[0])
                {
                    UpdateCursor();
                }
            }
            else
            {
                char acFunc[128];
                _snprintf(acFunc, sizeof(acFunc) - 1, "%s%s",
                          EventToLuaFunction[eEventType_Input].luaCallbackFunction,
                          InputCodeToLuaFunctionExt[pEvent->val.i32].luaCallbackFunctionExt);
                acFunc[sizeof(acFunc) - 1] = 0;
                bool bResults = false;
                if (!mCurrentPopup[0] && R0ResultsPad(mCurrentScope, pEvent->val.i32, &bResults))
                {
                    break;
                }
                if (bResults)
                {
                    Stage2Log("R0GUI f=%u results screen=%s fn=%s c=%d", R0FrameNo(), mCurrentScope, acFunc, pEvent->mController);
                }
                else if ((R0ShellPadOn() || R0VitaCtlOn()) && R0ConScreen(LuaHelper::mState, mCurrentScope))
                {

                    Stage2Log("R0GUI f=%u con screen=%s popup=%s fn=%s c=%d", R0FrameNo(), mCurrentScope, mCurrentPopup, acFunc,
                              pEvent->mController);
                }
                else if ((R0ShellPadOn() || R0VitaCtlOn()))
                {

                    if (pEvent->val.i32 == eInputCode_Accept)
                    {
                        R0ShellPadFocus(0);
                    }
                    else if (pEvent->val.i32 == eInputCode_GeneralUp)
                    {
                        R0ShellPadFocus(1);
                    }
                    else if (pEvent->val.i32 == eInputCode_GeneralDown)
                    {
                        R0ShellPadFocus(2);
                    }

                    if (pEvent->val.i32 == eInputCode_Select)
                    {
                        R0ShellPadRing(1);
                    }
                    if (pEvent->val.i32 == eInputCode_Start)
                    {
                        R0ShellPadTabRowNext();
                    }

                    if (pEvent->val.i32 == eInputCode_LTrigger || pEvent->val.i32 == eInputCode_RTrigger)
                    {
                        R0ShellPadTabSwitch(pEvent->val.i32 == eInputCode_RTrigger ? 1 : -1);
                    }
                    Stage2Log("R0GUI f=%u screen=%s fn=%s c=%d", R0FrameNo(), mCurrentScope, acFunc,
                              pEvent->mController);
                }
                if (pEvent->val.i32 == eInputCode_Key)
                {
                    CallLuaFunctionOfScope(acFunc, (float)pEvent->mController, true);
                }
                else if (pEvent->mController < 0)
                {
                    CallLuaFunctionOfScope(acFunc, true);
                }
                else
                {
                    CallLuaFunctionOfScope(acFunc, (float)pEvent->mController, true);
                }
            }
            break;
        case eEventType_LifeCycle_Exit:
            _ExitScreen(pEvent->pName, pEvent->val.i32 != 0);
            break;
        case eEventType_LifeCycle_Enter:
            _EnterScreen(pEvent->pName, pEvent->val.i32 != 0);
            break;
        case eEventType_Update:
            if (mCurrentGuiLifeCycle == eLifeCycle_Entered)
            {
                CallLuaFunctionOfScope(EventToLuaFunction[eEventType_Update].luaCallbackFunction,
                                       pEvent->val.f32, false);
            }
            break;
        }
        delete pEvent;
    }
}

void GuiManager::CreateInputEvent(int iCode, int iController)
{
    Event* pEvent = new Event;
    if (pEvent)
    {
        pEvent->type = eEventType_Input;
        pEvent->val.i32 = iCode;
        pEvent->mController = iController;
        mEventQueue.AddLast(pEvent);
    }
}

void GuiManager::CreateKeyInputEvent(int, int iKey)
{
    Event* pEvent = new Event;
    if (pEvent)
    {
        pEvent->type = eEventType_Input;
        pEvent->val.i32 = eInputCode_Key;
        pEvent->mController = iKey;
        mEventQueue.AddLast(pEvent);
    }
}

void GuiManager::CollectInputs(int iJoystick, GUIInputs* pInputs, int iController, float fElapsed)
{
    bool bEventCreated = false;
    bool bTriggered[eGUIINPUT_MAX];
    memset(bTriggered, 0, sizeof(bTriggered));

    if (!pInputs || iController < 0)
    {
        memcpy(m_InputTriggered[iJoystick], bTriggered, sizeof(bTriggered));
        return;
    }

    if (pInputs->mProcessedGUIInputs[eGUIINPUT_Start] >= 0.125f &&
        pInputs->mLastGUIInputs[eGUIINPUT_Start] < 0.125f)
    {
        bTriggered[eGUIINPUT_Start] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Start])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_Start, iController);
        }
    }
    if (!bEventCreated && pInputs->mProcessedGUIInputs[eGUIINPUT_Accept] >= 0.125f)
    {
        bTriggered[eGUIINPUT_Accept] = true;
        LuaHelper::GetGlobal("gbWantMousedownEvents");
        if (lua_type(LuaHelper::mState, -1) != LUA_TNIL)
        {
            m_InputTriggered[iJoystick][eGUIINPUT_Accept] = false;
        }
        lua_pop(LuaHelper::mState, 1);
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Accept])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_Accept, iController);
        }
    }
    if (!bEventCreated && pInputs->mProcessedGUIInputs[eGUIINPUT_Select] >= 0.125f)
    {
        bTriggered[eGUIINPUT_Select] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Select])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_Select, iController);
        }
    }
    if (!bEventCreated && pInputs->mProcessedGUIInputs[eGUIINPUT_Back] >= 0.125f)
    {
        bTriggered[eGUIINPUT_Back] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Back])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_Back, iController);
        }
    }

    if (mInstances->mJoystickIndex == iController &&
        (mMouseX != pInputs->mMouseCoords.mPosX || mMouseY != pInputs->mMouseCoords.mPosY))
    {
        mMouseX = pInputs->mMouseCoords.mPosX;
        mMouseY = pInputs->mMouseCoords.mPosY;
        CreateInputEvent(eInputCode_Coords, iController);
    }

    if (!bEventCreated && pInputs->IsLeftTriggerPressed())
    {
        bTriggered[eGUIINPUT_LeftTrigger] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_LeftTrigger])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_LTrigger, iController);
        }
    }
    if (!bEventCreated && pInputs->IsLeftTrigger2Pressed())
    {
        bTriggered[eGUIINPUT_LeftTrigger2] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_LeftTrigger2])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_LTrigger2, iController);
        }
    }
    if (!bEventCreated && pInputs->IsLeftTrigger3Pressed())
    {
        bTriggered[eGUIINPUT_LeftTrigger3] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_LeftTrigger3])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_LTrigger3, iController);
        }
    }
    if (!bEventCreated && pInputs->IsRightTriggerPressed())
    {
        bTriggered[eGUIINPUT_RightTrigger] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_RightTrigger])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_RTrigger, iController);
        }
    }
    if (!bEventCreated && pInputs->IsRightTrigger2Pressed())
    {
        bTriggered[eGUIINPUT_RightTrigger2] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_RightTrigger2])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_RTrigger2, iController);
        }
    }
    if (!bEventCreated && pInputs->IsRightTrigger3Pressed())
    {
        bTriggered[eGUIINPUT_RightTrigger3] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_RightTrigger3])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_RTrigger3, iController);
        }
    }
    if (!bEventCreated && pInputs->IsMisc1Pressed())
    {
        bTriggered[eGUIINPUT_Misc1] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Misc1])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_Misc, iController);
        }
    }
    if (!bEventCreated && pInputs->IsMisc2Pressed())
    {
        bTriggered[eGUIINPUT_Misc2] = true;
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Misc2])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_Misc2, iController);
        }
    }

    if (!bEventCreated && (pInputs->IsDPadUpPressed() || pInputs->mProcessedGUIInputs[eGUIINPUT_yAxis] >= 0.5f))
    {
        bTriggered[eGUIINPUT_Up] = true;
        m_fNextUpTrigger -= fElapsed;
        if (m_fNextUpTrigger < 0.0f)
        {
            m_fNextUpTrigger = kEXTRA_REPEAT_DELAY;
            m_InputTriggered[iJoystick][eGUIINPUT_Up] = false;
        }
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Up])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_GeneralUp, iController);
            if (pInputs->IsDPadUpPressed())
            {
                CreateInputEvent(eInputCode_DPadUp, iController);
            }
        }
    }
    else
    {
        m_fNextUpTrigger = kINITIAL_REPEAT_DELAY;
    }

    if (!bEventCreated && (pInputs->IsDPadDownPressed() || pInputs->mProcessedGUIInputs[eGUIINPUT_yAxis] <= -0.5f))
    {
        bTriggered[eGUIINPUT_Down] = true;
        m_fNextDownTrigger -= fElapsed;
        if (m_fNextDownTrigger < 0.0f)
        {
            m_fNextDownTrigger = kEXTRA_REPEAT_DELAY;
            m_InputTriggered[iJoystick][eGUIINPUT_Down] = false;
        }
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Down])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_GeneralDown, iController);
            if (pInputs->IsDPadDownPressed())
            {
                CreateInputEvent(eInputCode_DPadDown, iController);
            }
        }
    }
    else
    {
        m_fNextDownTrigger = kINITIAL_REPEAT_DELAY;
    }

    if (!bEventCreated && (pInputs->mProcessedGUIInputs[eGUIINPUT_Left] >= 0.125f ||
                           pInputs->mProcessedGUIInputs[eGUIINPUT_xAxis] <= -0.5f))
    {
        bTriggered[eGUIINPUT_Left] = true;
        if (!g_InputRepeatEnable)
        {
            m_fNextLeftTrigger = kINITIAL_REPEAT_DELAY;
        }
        m_fNextLeftTrigger -= fElapsed;
        if (m_fNextLeftTrigger < 0.0f)
        {
            m_fNextLeftTrigger = kEXTRA_REPEAT_DELAY;
            m_InputTriggered[iJoystick][eGUIINPUT_Left] = false;
        }
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Left])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_GeneralLeft, iController);
            if (pInputs->mProcessedGUIInputs[eGUIINPUT_Left] >= 0.125f)
            {
                CreateInputEvent(eInputCode_DPadLeft, iController);
            }
        }
    }
    else
    {
        m_fNextLeftTrigger = kINITIAL_REPEAT_DELAY;
    }

    if (!bEventCreated && (pInputs->mProcessedGUIInputs[eGUIINPUT_Right] >= 0.125f ||
                           pInputs->mProcessedGUIInputs[eGUIINPUT_xAxis] >= 0.5f))
    {
        bTriggered[eGUIINPUT_Right] = true;
        if (!g_InputRepeatEnable)
        {
            m_fNextRightTrigger = kINITIAL_REPEAT_DELAY;
        }
        m_fNextRightTrigger -= fElapsed;
        if (m_fNextRightTrigger < 0.0f)
        {
            m_fNextRightTrigger = kEXTRA_REPEAT_DELAY;
            m_InputTriggered[iJoystick][eGUIINPUT_Right] = false;
        }
        if (!m_InputTriggered[iJoystick][eGUIINPUT_Right])
        {
            bEventCreated = true;
            CreateInputEvent(eInputCode_GeneralRight, iController);
            if (pInputs->mProcessedGUIInputs[eGUIINPUT_Right] >= 0.125f)
            {
                CreateInputEvent(eInputCode_DPadRight, iController);
            }
        }
    }
    else
    {
        m_fNextRightTrigger = kINITIAL_REPEAT_DELAY;
    }

    memcpy(m_InputTriggered[iJoystick], bTriggered, sizeof(bTriggered));

    if (!sKeygrabber.IsInited())
    {
        sKeygrabber.Init();
    }
    KeyStroke stroke = sKeygrabber.GetStroke();
    if (stroke.key)
    {
        if (stroke.ascii)
        {
            CreateKeyInputEvent(iController, stroke.ascii);
        }
        else
        {
            CreateKeyInputEvent(iController, -(int)stroke.key);
        }
    }
}

void GuiManager::DebounceOneJoystick(int iJoystick)
{
    memset(m_InputTriggered[iJoystick], true, sizeof(m_InputTriggered[iJoystick]));
}

void GuiManager::DebounceJoystick(int)
{
    DebounceOneJoystick(0);
}

int GuiManager::GetJoystickFromViewport(unsigned int uViewport)
{
    return uViewport < 1 ? mInstances[uViewport].mJoystickIndex : -1;
}

void GuiManager::SetInputRepeat(bool bRepeat)
{
    g_InputRepeatEnable = bRepeat;
}
