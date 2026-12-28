#include "LuaCallbacks_Options.h"
#include "LuaCallbacks_Options.h"
#include "LuaHelper.h"
#include <string.h>

extern "C" void Stage2Log(const char* fmt, ...);
#include "LuaFL/include/lauxlib.h"
#include "FLInputManager.h"
#include "GameLoop.h"
#include "ShellLoop.h"
#include "GameState.h"
#include "GameVoiceChat.h"
#include "HUDElement.h"
#include "NetGame.h"
#include "NetComm.h"
#include "NetSetup.h"
#include "VoiceChatTransport.h"
#include "PauseMenu.h"
#include "PlayerProfile.h"
#include "ToolTips.h"
#include "PebbleFL/Common/PblHashTable.h"

static unsigned __int64 ShaRotate(unsigned __int64 value, unsigned int bits)
{
    return (value >> bits) | (value << (64 - bits));
}

namespace Lua_Callbacks
{

int gNumBots[4] = { -1, -1, 16, 16 };

}

extern bool netTeamDamage;
extern bool netAutoAssignTeams;
extern int netNumBots;
extern bool netHeroesEnabled;
extern int netHeroRuleUnlockVal;
extern int netHeroRuleRespawn;
extern int netHeroRuleRespawnVal;
namespace PblBuildType
{
    extern bool gDemoBuild;
}
extern int hostVoteThreshold;
extern int netHostedPlayerLimit;
extern int netDedicatedPlayerLimit;
extern int netPlayerLimit;
extern int gGlobalNumBots;
extern bool netAutoAim;
extern bool netShowNames;
namespace PblBuildType
{
    extern bool gDemoAutoAssign;
}
extern bool netAutoAssignTeamsOriginalSetting;
extern int netMinPlayersToAutoLaunchDedicated;
extern int netThrottle;
extern int netHeroRuleUnlock;
extern int netHeroRulePlayer;
extern int netHeroRuleTeam;
namespace Lua_Callbacks
{
    extern int gTeamSetReinforcementMult;
}
extern int netRequestedCameraCount;
extern bool g_SpectatorEnabled[1];

bool GetNetAwardsEnabled();
void SetNetAwardsEnabled(int);

namespace Lua_Callbacks
{

int gUberScoreLimit = 400;

eGAME_RULES gCurRules = eGAMERULES_MAX;

int gDMReinforcementMult[5] = { 100, 100, 100, 100, 100 };

int gCONReinforcementMult[5] = { 100, 100, 100, 100, 100 };

int gCONNumBots[4] = { -1, -1, -1, -1 };

int gCTFNumBots[4] = { -1, -1, -1, -1 };

int gELINumBots[4] = { -1, -1, -1, -1 };

int gASSNumBots[4] = { -1, -1, -1, -1 };

int gSpaceAssaultScoreLimit[5] = { 180, 180, 180, 180, 180 };

int gCTFScore[5] = { 5, 5, 5, 5, 5 };

int gHuntScoreLimit[5] = { 50, 50, 50, 50, 50 };

int gHuntMaxTimeLimit[5] = { 5, 5, 5, 5, 5 };

int gCTFMaxTimeLimit[5];

int gCONMaxTimeLimit[5];

bool gRandomizePlaylist;

bool gIsDedicated;

static const int netPlayersSupported[9] = { 3, 6, 9, 12, 19, 25, 38, 76, 153 };

}

const char* const gGameRulesNames[Lua_Callbacks::eGAMERULES_MAX] =
{
    "instantaction", "mp", "campaign", "metagame"
};

unsigned int gGameRulesNameHashes[Lua_Callbacks::eGAMERULES_MAX];

static const int sLuaFunctionToEnum[5][21] = {
    { -1, 2, 4, 3, 0, 1, 13, 15, 8, 5, 7, 9, 10, 11, 12, -1, 6, -1, -1, -1, -1 },
    { -1, 2, -1, 3, 0, 1, 13, -1, 8, 5, 7, 9, 10, 11, 12, -1, 6, -1, -1, -1, -1 },
    { -1, 2, 4, 3, 0, 1, 13, -1, 8, 5, 7, 9, 10, 11, 12, -1, 6, -1, -1, -1, -1 },
    { -1, 2, 4, 3, 0, 1, 13, 15, 8, 5, 7, 9, 10, 11, 12, -1, 6, -1, -1, -1, -1 },
    { -1, -1, -1, 3, 0, 1, 13, -1, 8, 5, 7, 9, 10, 11, 12, -1, 6, -1, -1, -1, -1 }
};

int RawControllerInputs::GetFunctionForAnalog(int, int) { return 0; }

void GameLoop::SetFunctionIdForButtonId(int iButton, int iFunction)
{
    RawControllerInputs* pInputs = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    if (pInputs)
    {
        pInputs->mCurBindings[pInputs->GetInputMode()][iButton].mDest = iFunction;
    }
}

int GameLoop::GetFunctionIdForButtonId(int iButton)
{
    RawControllerInputs* pInputs = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    if (pInputs)
    {
        return pInputs->mCurBindings[pInputs->GetInputMode()][iButton].mDest;
    }
    return -1;
}

int GameLoop::GetFunctionIdForAnalog(int analogStick, int mode)
{
    if (RawControllerInputs* pInputs = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport()))
    {
        return pInputs->GetFunctionForAnalog(analogStick, mode);
    }
    return 0;
}

int LuaButtonIndexToEnum(int iButton) { return iButton; }

int LuaFunctionIndexToEnum(unsigned int iFunction, unsigned int iMode)
{
    if (iFunction > 20 || iMode > 4)
    {
        return -1;
    }
    return sLuaFunctionToEnum[iMode][iFunction];
}

int EnumToLuaFunctionIndex(int iEnum, int iMode)
{
    for (int i = 0; i < 21; ++i)
    {
        if (iEnum == sLuaFunctionToEnum[iMode][i])
        {
            return i;
        }
    }
    return 0;
}

namespace Lua_Callbacks
{

void _SetGameRules(eGAME_RULES eRules);

int ScriptCB_SetSplitscreen(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_isnumber(LuaHelper::mState, 1))
    {
        int iNumCameras = (int)luaL_checknumber(LuaHelper::mState, 1);
        iNumCameras = iNumCameras < 1 ? 1 : iNumCameras;
        iNumCameras = iNumCameras > 1 ? 1 : iNumCameras;
        GameLoop::SetNumCameras(iNumCameras);
    }
    else
    {
        GameLoop::SetNumCameras(1);
    }
    return 0;
}

int ScriptCB_GetNumCameras(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, (float)(int)GameLoop::GetNumCameras());
    return 1;
}

int ScriptCB_IsSplitscreen(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, GameLoop::GetNumCameras() > 1);
    return 1;
}

int ScriptCB_SetDifficulty(lua_State* L)
{
    int NumArgs = LuaHelper::GetTop();
    if ((NumArgs == 1 || NumArgs == 2) && LuaHelper::IsNumber(1))
    {
        int val = LuaHelper::GetInt(1);
        if (val < eDIFFICULTY_EASY || val >= eDIFFICULTY_LAST)
        {
            val = eDIFFICULTY_MEDIUM;
        }
        eGAME_DIFFICULTY eDiff = (eGAME_DIFFICULTY)val;
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            pProfile->mGameOptions.mCurDiffLevel = eDiff;
            if (NumArgs == 2 && LuaHelper::IsBool(2) && LuaHelper::GetBool(2))
            {
                bool bAssist = eDiff <= eDIFFICULTY_MEDIUM;
                pProfile->mGameOptions.mbAimAssist = bAssist;
                pProfile->mGameOptions.mbStickyReticule = bAssist;
                pProfile->mGameOptions.mbTargetAutoTracking = bAssist;
            }
            pProfile->UpdateProfCRC();
        }
    }
    return 0;
}

int ScriptCB_GetDifficulty(lua_State* L)
{
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    int iDifficulty = pProfile ? pProfile->mGameOptions.mCurDiffLevel : PlayerPrefs::mAllUserPrefs[0].mDifficulty;
    if (iDifficulty < eDIFFICULTY_EASY || iDifficulty > eDIFFICULTY_HARD)
    {
        iDifficulty = eDIFFICULTY_MEDIUM;
    }
    lua_pushnumber(LuaHelper::mState, (float)iDifficulty);
    return 1;
}

int ScriptCB_GetHuntScoreLimit(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, (float)gHuntScoreLimit[gCurRules]);
    return 1;
}

extern int gHuntShowScoreLimit;

int ScriptCB_ShowHuntScoreLimit(lua_State* L)
{
    gHuntShowScoreLimit = (int)luaL_checknumber(LuaHelper::mState, 1);
    return 0;
}

int ScriptCB_GetUberScoreLimit(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, (float)gUberScoreLimit);
    return 1;
}

int ScriptCB_SetUberScoreLimit(lua_State* L)
{
    gUberScoreLimit = (int)luaL_checknumber(LuaHelper::mState, 1);
    return 0;
}

int ScriptCB_GetCONMaxTimeLimit(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, (float)(gCONMaxTimeLimit[gCurRules] * 60));
    return 1;
}

int ScriptCB_GetCONNumBots(lua_State* L)
{
    int v = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        v = gCONNumBots[gCurRules];
    }
    LuaHelper::PushInt(v);
    return 1;
}

int ScriptCB_GetGameRules(lua_State* L)
{
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        LuaHelper::PushString(gGameRulesNames[gCurRules]);
    }
    else
    {
        LuaHelper::PushString("");
    }
    return 1;
}

int ScriptCB_SetGameRules(lua_State* L)
{
    int NumArgs = LuaHelper::GetTop();
    if (NumArgs == 1 && LuaHelper::IsString(1))
    {
        if (!gGameRulesNameHashes[0])
        {
            for (int i = 0; i < eGAMERULES_MAX; ++i)
            {
                gGameRulesNameHashes[i] = PblHash(gGameRulesNames[i]);
            }
        }

        const char* pInStr = LuaHelper::GetString(1);
        unsigned int NewHash = PblHash(pInStr);
        int i = 0;
        while (i < eGAMERULES_MAX && NewHash != gGameRulesNameHashes[i])
        {
            ++i;
        }
        if (i < eGAMERULES_MAX)
        {
            _SetGameRules((eGAME_RULES)i);
        }
    }
    return 0;
}

int ScriptCB_GetYAxisFlip(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, (float)GameLoop::GetJoystickYFlip());
    return 1;
}

int ScriptCB_SetYAxisFlip(lua_State* L)
{
    int NumArgs = LuaHelper::GetTop();
    if (NumArgs == 1 && LuaHelper::IsNumber(1))
    {
        int state = LuaHelper::GetInt(1);
        GameLoop::SetJoystickYFlip(state);
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            pProfile->NoteBindingChange();
            pProfile->UpdateProfCRC();
        }
    }
    return 0;
}

int ScriptCB_GetMouseTurnAssist(lua_State* L)
{
    RawControllerInputs* pJoystick = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
    LuaHelper::PushInt(pJoystick->GetMouseAssist());
    return 1;
}

int ScriptCB_SetControlScale(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 2 && lua_isnumber(LuaHelper::mState, 1) &&
        lua_isnumber(LuaHelper::mState, 2))
    {
        int iAxis = (int)luaL_checknumber(LuaHelper::mState, 1);
        int iScale = (int)luaL_checknumber(LuaHelper::mState, 2);
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            int iMode = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport())->GetInputMode();
            pProfile->mGameOptions.mControllerScale[iAxis][iMode] = (unsigned char)iScale;
            pProfile->ApplySettings();
            pProfile->UpdateProfCRC();
        }
    }
    return 0;
}

int ScriptCB_ResetGameOptionsToDefault(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (pProfile)
    {
        pProfile->mGameOptions.ResetToDefault();
        pProfile->mToolTipOptions.ResetToDefault();
        pProfile->ApplySettings();
        pProfile->UpdateProfCRC();
    }
    return 0;
}

int ScriptCB_ResetSoundToDefault(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (pProfile)
    {
        pProfile->mSoundOptions.ResetToDefault();
        pProfile->ApplySettings();
        pProfile->UpdateProfCRC();
    }
    return 0;
}

int ScriptCB_ResetOnlineOptionsToDefault(lua_State* L)
{
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (pProfile)
    {
        pProfile->mOnlineOptions.ResetToDefault();
        pProfile->ApplySettings();
        pProfile->UpdateProfCRC();
    }
    return 0;
}

int ScriptCB_ResetControlsToDefault(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (pProfile)
    {
        pProfile->mGameOptions.ResetBindings(FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport())->GetInputMode());
        pProfile->ApplySettings();
        pProfile->UpdateProfCRC();
    }
    return 0;
}

int ScriptCB_GetGeneralOptions(lua_State* L)
{
    int iNumArgs = lua_gettop(LuaHelper::mState);
    lua_newtable(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (iNumArgs == 0 && pProfile)
    {
        PlayerProfile::tGameOpt& rGame = pProfile->mGameOptions;
        PlayerProfile::tToolTipOpt& rTips = pProfile->mToolTipOptions;
        LuaHelper::TableWriteVal("bFirstPerson", rGame.mCockpitCam);
        LuaHelper::TableWriteVal("bFirstPersonFlyer", rGame.mCockpitCamFlyer);
        LuaHelper::TableWriteVal("bRumble", rGame.mbRumble);
        LuaHelper::TableWriteVal("bAutoAim", rGame.mbTargetAutoTracking);
        LuaHelper::TableWriteVal("iFriendlyFire", (int)rGame.mFriendlyFire);
        LuaHelper::TableWriteVal("bHeroes", rGame.mbHerosEnabled);
        LuaHelper::TableWriteVal("iDifficulty", (int)rGame.mCurDiffLevel);
        LuaHelper::TableWriteVal("bToolTips", rTips.mOn);
        LuaHelper::TableWriteVal("bToolTipAuto", !rTips.mOn && !rTips.mOff);
        LuaHelper::TableWriteVal("bAimAssist", rGame.mbAimAssist);
        LuaHelper::TableWriteVal("bStickyReticule", rGame.mbStickyReticule);
        LuaHelper::TableWriteVal("bFlyerRolling", rGame.mbFlyerRolling);
        LuaHelper::TableWriteVal("bObjectiveDetails", rGame.mbObjectiveDetails);
        LuaHelper::TableWriteVal("bMovieSubtitles", rGame.mu8MovieSubtitles != 0);
        LuaHelper::TableWriteVal("bSoldierHints", rGame.mbSoldierHints);
        LuaHelper::TableWriteVal("iReticuleAlpha", rGame.mReticuleAlpha);
        Stage2Log("R0OPT general get cockpit=%d flyer=%d autoaim=%d aimassist=%d sticky=%d heroes=%d diff=%d ff=%d",
                  (int)rGame.mCockpitCam, (int)rGame.mCockpitCamFlyer, (int)rGame.mbTargetAutoTracking,
                  (int)rGame.mbAimAssist, (int)rGame.mbStickyReticule, (int)rGame.mbHerosEnabled,
                  (int)rGame.mCurDiffLevel, (int)rGame.mFriendlyFire);
    }
    return 1;
}

int ScriptCB_SetGeneralOptions(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) != 1 || !lua_istable(LuaHelper::mState, 1))
    {
        return 0;
    }

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (!pProfile)
    {
        return 0;
    }

    PlayerProfile::tGameOpt& rGame = pProfile->mGameOptions;
    bool bVal;
    LuaHelper::TableReadVal("bFirstPerson", bVal);
    rGame.mCockpitCam = bVal;
    LuaHelper::TableReadVal("bFirstPersonFlyer", bVal);
    rGame.mCockpitCamFlyer = bVal;
    LuaHelper::TableReadVal("bRumble", bVal);
    rGame.mbRumble = bVal;
    LuaHelper::TableReadVal("bAutoAim", bVal);
    rGame.mbTargetAutoTracking = bVal;

    {
        int iFriendlyFire = 100;
        LuaHelper::TableReadVal("iFriendlyFire", iFriendlyFire, false);
        if (iFriendlyFire != 0 && iFriendlyFire != 100)
        {
            iFriendlyFire = 0;
        }
        rGame.mFriendlyFire = (unsigned char)iFriendlyFire;
    }

    LuaHelper::TableReadVal("bHeroes", bVal);
    rGame.mbHerosEnabled = bVal;
    LuaHelper::TableReadVal("bAimAssist", bVal);
    rGame.mbAimAssist = bVal;
    LuaHelper::TableReadVal("bStickyReticule", bVal);
    rGame.mbStickyReticule = bVal;
    LuaHelper::TableReadVal("bFlyerRolling", bVal);
    rGame.mbFlyerRolling = bVal;
    LuaHelper::TableReadVal("bObjectiveDetails", bVal);
    rGame.mbObjectiveDetails = bVal;
    LuaHelper::TableReadVal("bMovieSubtitles", bVal);
    rGame.mu8MovieSubtitles = bVal != 0;
    LuaHelper::TableReadVal("bSoldierHints", bVal);
    rGame.mbSoldierHints = bVal != 0;

    {
        float fReticuleAlpha = 1.0f;
        LuaHelper::TableReadVal("iReticuleAlpha", fReticuleAlpha, false);
        rGame.mReticuleAlpha = fReticuleAlpha;
    }

    {
        int iDifficulty = eDIFFICULTY_MEDIUM;
        LuaHelper::TableReadVal("iDifficulty", iDifficulty, false);
        if (iDifficulty < eDIFFICULTY_EASY || iDifficulty >= eDIFFICULTY_LAST)
        {
            iDifficulty = eDIFFICULTY_MEDIUM;
        }
        if (rGame.mCurDiffLevel != iDifficulty || PlayerPrefs::mAllUserPrefs[0].mDifficulty != iDifficulty)
        {
            PlayerPrefs::mAllUserPrefs[0].mDifficulty = (eGAME_DIFFICULTY)iDifficulty;
            rGame.mCurDiffLevel = (eGAME_DIFFICULTY)iDifficulty;
        }
    }

    pProfile->ApplySettings();
    pProfile->UpdateProfCRC();
    Stage2Log("R0OPT general set cockpit=%d flyer=%d autoaim=%d aimassist=%d sticky=%d heroes=%d diff=%d ff=%d",
              (int)rGame.mCockpitCam, (int)rGame.mCockpitCamFlyer, (int)rGame.mbTargetAutoTracking,
              (int)rGame.mbAimAssist, (int)rGame.mbStickyReticule, (int)rGame.mbHerosEnabled,
              (int)rGame.mCurDiffLevel, (int)rGame.mFriendlyFire);
    return 0;
}

int ScriptCB_IsHorizontalSplitScreen(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, false);
    return 1;
}

int ScriptCB_SetHorizontalSplitScreen(lua_State* L)
{
    if (GameState::GetState() != 0x8ff60339   && lua_gettop(LuaHelper::mState) == 1)
    {
        lua_toboolean(LuaHelper::mState, 1);
    }
    return 0;
}

int ScriptCB_SetHUDScale(lua_State* L)
{
    HUD::Element::SetRuntimeScaleAll((float)luaL_checknumber(LuaHelper::mState, 1));
    return 0;
}

int ScriptCB_GetHUDScale(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState, HUD::Element::GetRuntimeScaleAll());
    return 1;
}

int ScriptCB_NextToolTipState(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 0)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            PlayerProfile::tToolTipOpt& rTips = pProfile->mToolTipOptions;
            if (rTips.mOn)
            {
                rTips.mOn = false;
                rTips.mOff = false;
                if (ToolTipsDisplay::sInstance)
                {
                    ToolTipsDisplay::sInstance->SetAuto();
                }
            }
            else if (rTips.mOff)
            {
                rTips.mOn = true;
                rTips.mOff = false;
                if (ToolTipsDisplay::sInstance)
                {
                    ToolTipsDisplay::sInstance->SetAlwaysOn();
                }
            }
            else
            {
                ToolTipsDisplay* pDisplay = ToolTipsDisplay::sInstance;
                rTips.mOn = false;
                rTips.mOff = true;
                if (pDisplay)
                {
                    pDisplay->SetAlwaysOff();
                }
            }
            pProfile->UpdateProfCRC();
        }
    }
    return 1;
}

int ScriptCB_PrevToolTipState(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 0)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            PlayerProfile::tToolTipOpt& rTips = pProfile->mToolTipOptions;
            if (rTips.mOn)
            {
                ToolTipsDisplay* pDisplay = ToolTipsDisplay::sInstance;
                rTips.mOn = false;
                rTips.mOff = true;
                if (pDisplay)
                {
                    pDisplay->SetAlwaysOff();
                }
            }
            else if (rTips.mOff)
            {
                rTips.mOn = false;
                rTips.mOff = false;
                if (ToolTipsDisplay::sInstance)
                {
                    ToolTipsDisplay::sInstance->SetAuto();
                }
            }
            else
            {
                rTips.mOn = true;
                rTips.mOff = false;
                if (ToolTipsDisplay::sInstance)
                {
                    ToolTipsDisplay::sInstance->SetAlwaysOn();
                }
            }
            pProfile->UpdateProfCRC();
        }
    }
    return 1;
}

int ScriptCB_SetToolTipState(lua_State* L)
{
    PlayerProfile::tProfile* pProfile = 0;
    if (lua_gettop(LuaHelper::mState) == 1)
    {
        pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    }

    int iState = 0;
    if (pProfile)
    {
        PlayerProfile::tToolTipOpt& rTips = pProfile->mToolTipOptions;
        int iRequested = (int)luaL_checknumber(LuaHelper::mState, 1);
        if (iRequested == 1)
        {
            rTips.mOn = false;
            rTips.mOff = true;
            if (ToolTipsDisplay::sInstance)
            {
                ToolTipsDisplay::sInstance->SetAlwaysOff();
            }
            iState = 1;
        }
        else if (iRequested == 2)
        {
            rTips.mOn = false;
            rTips.mOff = false;
            if (ToolTipsDisplay::sInstance)
            {
                ToolTipsDisplay::sInstance->SetAuto();
            }
            iState = 2;
        }
        else
        {
            rTips.mOn = true;
            rTips.mOff = false;
            if (ToolTipsDisplay::sInstance)
            {
                ToolTipsDisplay::sInstance->SetAlwaysOn();
            }
            iState = 3;
        }
        pProfile->UpdateProfCRC();
    }
    lua_pushnumber(LuaHelper::mState, (float)iState);
    return 1;
}

int ScriptCB_ResetToolTips(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 0)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            memset(pProfile->mToolTipOptions.mToolTipCount, 0,
                   sizeof(pProfile->mToolTipOptions.mToolTipCount));
            pProfile->UpdateProfCRC();
            pProfile->ApplySettings();
        }
    }
    return 1;
}

int ScriptCB_SetControlMode(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_isnumber(LuaHelper::mState, 1))
    {
        int iMode = (int)luaL_checknumber(LuaHelper::mState, 1);
        FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport())->SetInputMode(iMode);
    }
    return 0;
}

int ScriptCB_GetControlMode(lua_State* L)
{
    lua_pushnumber(LuaHelper::mState,
                   (float)(int)FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport())->GetInputMode());
    return 1;
}

int ScriptCB_GetSideSelectButtonSetting(lua_State* L)
{
    int iFirst = 2;
    int iSecond = 2;
    int iFourth = 2;
    if (NetGame::IsEnabled() && netAutoAssignTeams)
    {
        iFirst = 1;
        iSecond = 1;
    }
    if (!NetGame::IsEnabled())
    {
        iFourth = 0;
    }

    LuaHelper::PushInt(iFirst);
    LuaHelper::PushInt(iSecond);
    LuaHelper::PushInt(2);
    LuaHelper::PushInt(iFourth);
    return 4;
}

int ScriptCB_SetOnlineOpts(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) != 1 || !lua_istable(LuaHelper::mState, 1))
    {
        return 0;
    }

    bool bAppearOffline = false;
    bool bVoiceMask = false;
    int iTVVoiceVol = 10;
    int iVoiceRecordVol = 10;
    int iVoicePlayVol = 10;
    int iPlayersSupported = 3;
    int iTurnsPerSecond = 20;
    int iOnlineIcon = 0;
    bool bAllRegions = false;
    LuaHelper::TableReadVal("bAppearOffline", bAppearOffline);
    LuaHelper::TableReadVal("bVoiceMask", bVoiceMask);
    LuaHelper::TableReadVal("iTVVoiceVol", iTVVoiceVol, false);
    LuaHelper::TableReadVal("iVoiceRecordVol", iVoiceRecordVol, false);
    LuaHelper::TableReadVal("iVoicePlayVol", iVoicePlayVol, false);
    LuaHelper::TableReadVal("iPlayersSupported", iPlayersSupported, false);
    LuaHelper::TableReadVal("iTurnsPerSecond", iTurnsPerSecond, false);
    LuaHelper::TableReadVal("iOnlineIcon", iOnlineIcon, false);
    LuaHelper::TableReadVal("bAllRegions", bAllRegions);

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile)
    {
        PlayerProfile::tOnlineOpt& rOnline = pProfile->mOnlineOptions;
        rOnline.mu8AppearOffline = bAppearOffline;
        rOnline.mu8VoiceMask = bVoiceMask;
        rOnline.mu8VoiceToTVVol = (unsigned char)iTVVoiceVol;
        rOnline.mu8VoiceRecordVol = (unsigned char)iVoiceRecordVol;
        rOnline.mu8VoicePlayVol = (unsigned char)iVoicePlayVol;
        rOnline.mu8PlayersSupported = (unsigned char)iPlayersSupported;
        rOnline.mu8TurnsPerSecond = (unsigned char)iTurnsPerSecond;
        rOnline.mOnlineIcon = (unsigned char)iOnlineIcon;
        rOnline.mShowAllRegions = bAllRegions;
        pProfile->ApplySettings();
        pProfile->UpdateProfCRC();
    }
    return 0;
}

int ScriptCB_GetOnlineOpts(lua_State* L)
{
    bool bAppearOffline = false;
    bool bVoiceMask = false;
    int iTVVoiceVol = 10;
    int iVoiceRecordVol = 10;
    int iVoicePlayVol = 10;
    int iPlayersSupported = 0;
    int iTurnsPerSecond = 0;
    int iOnlineIcon = 0;
    bool bAllRegions = false;

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile)
    {
        PlayerProfile::tOnlineOpt& rOnline = pProfile->mOnlineOptions;
        bAppearOffline = rOnline.mu8AppearOffline != 0;
        bVoiceMask = rOnline.mu8VoiceMask != 0;
        iTVVoiceVol = rOnline.mu8VoiceToTVVol;
        iVoiceRecordVol = rOnline.mu8VoiceRecordVol;
        iVoicePlayVol = rOnline.mu8VoicePlayVol;
        iPlayersSupported = rOnline.mu8PlayersSupported;
        iTurnsPerSecond = rOnline.mu8TurnsPerSecond;
        iOnlineIcon = rOnline.mOnlineIcon;
        bAllRegions = rOnline.mShowAllRegions != 0;
        if (iPlayersSupported >= 9)
        {
            iPlayersSupported = 8;
        }
    }
    if (iTurnsPerSecond == 0)
    {
        iTurnsPerSecond = 20;
    }

    lua_newtable(LuaHelper::mState);
    LuaHelper::TableWriteVal("bAppearOffline", bAppearOffline);
    LuaHelper::TableWriteVal("bVoiceMask", bVoiceMask);
    LuaHelper::TableWriteVal("iTVVoiceVol", iTVVoiceVol);
    LuaHelper::TableWriteVal("iVoiceRecordVol", iVoiceRecordVol);
    LuaHelper::TableWriteVal("iVoicePlayVol", iVoicePlayVol);
    LuaHelper::TableWriteVal("iPlayersSupported", iPlayersSupported);
    LuaHelper::TableWriteVal("iTurnsPerSecond", iTurnsPerSecond);
    LuaHelper::TableWriteVal("iOnlineIcon", iOnlineIcon);
    LuaHelper::TableWriteVal("bAllRegions", bAllRegions);
    return 1;
}

int ScriptCB_GetNetGameDefaults(lua_State* L)
{
    int iWarmUp = NetGame::GetMaxPreGameTime();
    int iVote = hostVoteThreshold;
    int iMaxPlayers = netHostedPlayerLimit;
    int iMaxDedicatedPlayers = netDedicatedPlayerLimit;
    int iNumPlayers = netPlayerLimit;
    int iNumBots = gGlobalNumBots;
    int iTeamDmg = netTeamDamage ? 100 : 0;
    int iAutoAim = netAutoAim ? 100 : 0;
    bool bShowNames = netShowNames;
    bool bIsPrivate = NetSetup::mPrivateGame;

    bool bAutoAssignTeams;
    if (PblBuildType::gDemoBuild && PblBuildType::gDemoAutoAssign)
    {
        bAutoAssignTeams = true;
    }
    else
    {
        bAutoAssignTeams = netAutoAssignTeams;
        netAutoAssignTeamsOriginalSetting = netAutoAssignTeams;
    }

    int iStartCnt = netMinPlayersToAutoLaunchDedicated;
    if (*NetSetup::GetAutoNetScript())
    {
        iStartCnt = NetSetup::GetAutoNetPlayerCount();
    }
    bool bHeroesEnabled = netHeroesEnabled;

    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    int iDifficulty = eDIFFICULTY_HARD;
    if (pProfile)
    {
        iDifficulty = pProfile->mGameOptions.mCurDiffLevel;
    }
    if (netDifficulty)
    {
        iDifficulty = netDifficulty;
    }
    if (iDifficulty < eDIFFICULTY_EASY)
    {
        iDifficulty = eDIFFICULTY_EASY;
    }
    else if (iDifficulty > eDIFFICULTY_HARD)
    {
        iDifficulty = eDIFFICULTY_HARD;
    }

    if (NetGame::IsHost())
    {
        PlayerProfile::tProfile* pCur = PlayerProfile::GetCurProfile();
        if (pCur && !NetComm::IsLAN())
        {
            int iSupported = pCur->mOnlineOptions.mu8PlayersSupported;
            if (iSupported >= 9)
            {
                iSupported = 8;
            }
            int iLimit = Lua_Callbacks::netPlayersSupported[iSupported];
            if (netThrottle)
            {
                iLimit = 64;
            }
            if (iLimit < iMaxDedicatedPlayers)
            {
                iMaxDedicatedPlayers = iLimit;
            }
            if (iLimit + 1 < iMaxPlayers)
            {
                iMaxPlayers = iLimit + 1;
            }
        }
        if (iNumPlayers > iMaxPlayers)
        {
            iNumPlayers = iMaxPlayers;
        }
    }
    else if (iMaxDedicatedPlayers > iMaxPlayers)
    {
        iMaxPlayers = iMaxDedicatedPlayers;
    }

    lua_newtable(LuaHelper::mState);
    LuaHelper::TableWriteVal("iNumPlayers", iNumPlayers);
    LuaHelper::TableWriteVal("iMaxPlayers", iMaxPlayers);
    LuaHelper::TableWriteVal("iWarmUp", iWarmUp);
    LuaHelper::TableWriteVal("iVote", iVote);
    LuaHelper::TableWriteVal("iNumBots", iNumBots);
    LuaHelper::TableWriteVal("iMaxBots", 32);
    LuaHelper::TableWriteVal("iTeamDmg", iTeamDmg);
    LuaHelper::TableWriteVal("iAutoAim", iAutoAim);
    LuaHelper::TableWriteVal("bShowNames", bShowNames);
    LuaHelper::TableWriteVal("bIsPrivate", bIsPrivate);
    LuaHelper::TableWriteVal("bAutoAssignTeams", bAutoAssignTeams);
    LuaHelper::TableWriteVal("iStartCnt", iStartCnt);
    LuaHelper::TableWriteVal("bHeroesEnabled", bHeroesEnabled);
    LuaHelper::TableWriteVal("iDifficulty", iDifficulty);
    LuaHelper::TableWriteVal("iMaxDedicatedPlayers", iMaxDedicatedPlayers);
    LuaHelper::TableWriteVal("iMaxDedicatedBots", 32);
    LuaHelper::TableWriteVal("iVoiceMode", ((VoiceChat::Transport*)GameVoiceChat::GetTransport())->GetMethod().GetType());
    LuaHelper::TableWriteVal("iVoiceModeMin", 1);
    LuaHelper::TableWriteVal("iVoiceModeMax", 4);
    LuaHelper::TableWriteVal("iVoiceModeDedicatedMax", 4);
    LuaHelper::TableWriteVal("iDMMult", gDMReinforcementMult[gCurRules]);
    LuaHelper::TableWriteVal("iCONMult", gCONReinforcementMult[gCurRules]);

    int iBots = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        iBots = gCONNumBots[gCurRules];
    }
    LuaHelper::TableWriteVal("iCONNumBots", iBots < 32 ? iBots : 32);
    iBots = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        iBots = gCTFNumBots[gCurRules];
    }
    LuaHelper::TableWriteVal("iCTFNumBots", iBots < 32 ? iBots : 32);
    iBots = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        iBots = gELINumBots[gCurRules];
    }
    LuaHelper::TableWriteVal("iELINumBots", iBots < 32 ? iBots : 32);
    iBots = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        iBots = gASSNumBots[gCurRules];
    }
    LuaHelper::TableWriteVal("iASSNumBots", iBots < 32 ? iBots : 32);

    LuaHelper::TableWriteVal("iASSScoreLimit", gSpaceAssaultScoreLimit[gCurRules]);
    LuaHelper::TableWriteVal("iCTFScore", gCTFScore[gCurRules]);
    LuaHelper::TableWriteVal("iHUNTScoreLimit", gHuntScoreLimit[gCurRules]);
    LuaHelper::TableWriteVal("iHUNTimer", gHuntMaxTimeLimit[gCurRules]);
    LuaHelper::TableWriteVal("iCTFTimer", gCTFMaxTimeLimit[gCurRules]);
    LuaHelper::TableWriteVal("iCONTimer", gCONMaxTimeLimit[gCurRules]);
    LuaHelper::TableWriteVal("bRandomizePlaylist", gRandomizePlaylist);
    LuaHelper::TableWriteVal("bIsDedicated", gIsDedicated);
    LuaHelper::TableWriteVal("bIsPlayerAwardsEnabled", GetNetAwardsEnabled());
    return 1;
}

int ScriptCB_SetNetGameDefaults(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_istable(LuaHelper::mState, 1))
    {
        int iNumPlayers, iWarmUp, iVote, iNumBots, iTeamDmg, iAutoAim;
        LuaHelper::TableReadVal("iNumPlayers", iNumPlayers, false);
        LuaHelper::TableReadVal("iWarmUp", iWarmUp, false);
        LuaHelper::TableReadVal("iVote", iVote, false);
        LuaHelper::TableReadVal("iNumBots", iNumBots, false);
        LuaHelper::TableReadVal("iTeamDmg", iTeamDmg, false);
        LuaHelper::TableReadVal("iAutoAim", iAutoAim, false);

        bool bIsPrivate, bShowNames, bAutoAssignTeams;
        LuaHelper::TableReadVal("bIsPrivate", bIsPrivate);
        LuaHelper::TableReadVal("bShowNames", bShowNames);
        LuaHelper::TableReadVal("bAutoAssignTeams", bAutoAssignTeams);
        bool bCanSwitchSides;
        if (NetGame::IsEnabled())
        {
            bCanSwitchSides = !bAutoAssignTeams;
        }
        else
        {
            bCanSwitchSides = true;
        }
        GameLoop::SetCanSwitchSides(bCanSwitchSides);

        int iStartCnt;
        LuaHelper::TableReadVal("iStartCnt", iStartCnt, false);
        bool bHeroesEnabled;
        LuaHelper::TableReadVal("bHeroesEnabled", bHeroesEnabled);
        int iDifficulty;
        LuaHelper::TableReadVal("iDifficulty", iDifficulty, false);

        char acPassword[128];
        LuaHelper::TableReadVal("PasswordStr", acPassword, sizeof(acPassword), true);
        NetSetup::SetPassword(acPassword);

        {
            int iVoiceMode;
            LuaHelper::TableReadVal("iVoiceMode", iVoiceMode, false);
            void* pTransport = GameVoiceChat::GetTransport();
            VoiceChat::Transport::Method cMethod((VoiceChat::Transport::Method::Type)iVoiceMode,
                ((VoiceChat::Transport*)pTransport)->GetMethod().GetNumRelayNodes());
            ((VoiceChat::Transport*)pTransport)->SetMethod(cMethod, true);
        }

        NetGame::SetMaxPreGameTime(iWarmUp);
        hostVoteThreshold = iVote;
        netPlayerLimit = iNumPlayers > 63 ? 63 : iNumPlayers;
        if (!g_bNoRender)
        {
            netNumBots = iNumBots;
        }
        netAutoAssignTeams = bAutoAssignTeams;
        netHeroesEnabled = bHeroesEnabled;
        netShowNames = bShowNames;
        netMinPlayersToAutoLaunchDedicated = iStartCnt;
        netAutoAssignTeamsOriginalSetting = bAutoAssignTeams;
        if (iDifficulty < eDIFFICULTY_EASY || iDifficulty >= eDIFFICULTY_LAST)
        {
            iDifficulty = eDIFFICULTY_MEDIUM;
        }
        PlayerPrefs::mAllUserPrefs[0].mDifficulty = (eGAME_DIFFICULTY)iDifficulty;
        netTeamDamage = iTeamDmg > 0;
        netDifficulty = iDifficulty;
        netAutoAim = iAutoAim > 0;
        NetSetup::mPrivateGame = bIsPrivate;
        gGlobalNumBots = iNumBots;
        if (netRequestedCameraCount > 0)
        {
            GameLoop::mNumCameras = netRequestedCameraCount;
        }

        LuaHelper::TableReadVal("iDMMult", gDMReinforcementMult[gCurRules], false);
        LuaHelper::TableReadVal("iCONMult", gCONReinforcementMult[gCurRules], false);
        {
            int iValue;
            LuaHelper::TableReadVal("iCONNumBots", iValue, false);
            if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
            {
                gCONNumBots[gCurRules] = iValue;
            }
            LuaHelper::TableReadVal("iCTFNumBots", iValue, false);
            if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
            {
                gCTFNumBots[gCurRules] = iValue;
            }
            LuaHelper::TableReadVal("iELINumBots", iValue, false);
            if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
            {
                gELINumBots[gCurRules] = iValue;
            }
            LuaHelper::TableReadVal("iASSNumBots", iValue, false);
            if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
            {
                gASSNumBots[gCurRules] = iValue;
            }
        }
        LuaHelper::TableReadVal("iASSScoreLimit", gSpaceAssaultScoreLimit[gCurRules], false);
        LuaHelper::TableReadVal("iCTFScore", gCTFScore[gCurRules], false);
        LuaHelper::TableReadVal("iHUNTScoreLimit", gHuntScoreLimit[gCurRules], false);
        LuaHelper::TableReadVal("iHUNTimer", gHuntMaxTimeLimit[gCurRules], false);
        LuaHelper::TableReadVal("iCTFTimer", gCTFMaxTimeLimit[gCurRules], false);
        LuaHelper::TableReadVal("iCONTimer", gCONMaxTimeLimit[gCurRules], false);
        LuaHelper::TableReadVal("bRandomizePlaylist", gRandomizePlaylist);
        LuaHelper::TableReadVal("bIsDedicated", gIsDedicated);
        Lua_Callbacks::gTeamSetReinforcementMult = 0;

        {
            bool bAwards = true;
            LuaHelper::TableReadVal("bIsPlayerAwardsEnabled", bAwards);
            SetNetAwardsEnabled(bAwards);
        }
        if (gIsDedicated)
        {
            NetSetup::SetAsDedicated(true);
        }
    }
    return 0;
}

int ScriptCB_GetNetHeroDefaults(lua_State* L)
{
    int iHeroUnlock = netHeroRuleUnlock;
    if (iHeroUnlock != 3)
    {
        iHeroUnlock = 5;
    }
    int iHeroUnlockVal = netHeroRuleUnlockVal;
    int iHeroPlayer;
    if (netHeroRulePlayer < 4)
    {
        iHeroPlayer = 1;
    }
    else
    {
        iHeroPlayer = (netHeroRulePlayer < 7) ? 4 : 7;
    }
    int iHeroTeam = netHeroRuleTeam;
    int iHeroRespawn = netHeroRuleRespawn;
    int iHeroRespawnVal = netHeroRuleRespawnVal;

    lua_newtable(LuaHelper::mState);
    LuaHelper::TableWriteVal("iHeroUnlock", iHeroUnlock);
    LuaHelper::TableWriteVal("iHeroUnlockVal", iHeroUnlockVal);
    LuaHelper::TableWriteVal("iHeroPlayer", iHeroPlayer);
    LuaHelper::TableWriteVal("iHeroRespawn", iHeroRespawn);
    LuaHelper::TableWriteVal("iHeroRespawnVal", iHeroRespawnVal);
    LuaHelper::TableWriteVal("iHeroTeam", iHeroTeam);
    return 1;
}

int ScriptCB_SetNetHeroDefaults(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_istable(LuaHelper::mState, 1))
    {
        int iValue;
        LuaHelper::TableReadVal("iHeroUnlock", iValue, false);
        netHeroRuleUnlock = iValue;
        LuaHelper::TableReadVal("iHeroUnlockVal", iValue, false);
        netHeroRuleUnlockVal = iValue;
        LuaHelper::TableReadVal("iHeroPlayer", iValue, false);
        netHeroRulePlayer = iValue;
        LuaHelper::TableReadVal("iHeroRespawn", iValue, false);
        netHeroRuleRespawn = iValue;
        LuaHelper::TableReadVal("iHeroRespawnVal", iValue, false);
        netHeroRuleRespawnVal = iValue;
        LuaHelper::TableReadVal("iHeroTeam", iValue, false);
        netHeroRuleTeam = iValue;
        netHeroRuleRespawn = (netHeroRuleRespawnVal >= 0) ? 2 : 1;
    }
    return 0;
}

int ScriptCB_WasSplitscreen(lua_State*)
{
    int NumCameras = ShellLoop::mLastGameNumCameras;
    if (NumCameras < 2)
    {
        LuaHelper::PushNil();
    }
    else
    {
        LuaHelper::PushInt(NumCameras);
    }
    return 1;
}

int ScriptCB_GetCTFCaptureLimit(lua_State*)
{
    lua_pushnumber(LuaHelper::mState, (float)gCTFScore[gCurRules]);
    return 1;
}

int ScriptCB_GetHuntMaxTimeLimit(lua_State*)
{
    lua_pushnumber(LuaHelper::mState, (float)(60 * gHuntMaxTimeLimit[gCurRules]));
    return 1;
}

int ScriptCB_GetCTFMaxTimeLimit(lua_State*)
{
    lua_pushnumber(LuaHelper::mState, (float)(60 * gCTFMaxTimeLimit[gCurRules]));
    return 1;
}

int ScriptCB_GetAssaultScoreLimit(lua_State*)
{
    lua_pushnumber(LuaHelper::mState, (float)gSpaceAssaultScoreLimit[gCurRules]);
    return 1;
}

int ScriptCB_GetCTFNumBots(lua_State*)
{
    int v = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        v = gCTFNumBots[gCurRules];
    }
    LuaHelper::PushInt(v);
    return 1;
}

int ScriptCB_GetASSNumBots(lua_State*)
{
    int v = netNumBots;
    if ((unsigned int)gCurRules <= eGAMERULES_METAGAME)
    {
        v = gASSNumBots[gCurRules];
    }
    LuaHelper::PushInt(v);
    return 1;
}

static int ScriptCB_SetNumBots(lua_State*)
{
    if (lua_isnumber(LuaHelper::mState, 1))
    {
        netNumBots = (int)luaL_checknumber(LuaHelper::mState, 1);
    }
    return 0;
}

int ScriptCB_SetAIDifficulty(lua_State*)
{
    return 0;
}

int ScriptCB_SetSpectatorMode(lua_State*)
{
    int iGuest = LuaHelper::GetInt(1);
    bool bEnabled = LuaHelper::GetBool(2);
    g_SpectatorEnabled[iGuest] = bEnabled;
    int id = NetGame::GetLocalIndex(iGuest);
    if (bEnabled)
    {
        NetGame::SetSpectator(id, 0);
    }
    else
    {
        NetGame::SetSpectator(id, -1);
    }
    return 0;
}

int ScriptCB_GetSpectatorMode(lua_State*)
{
    int iLocal = (int)luaL_checknumber(LuaHelper::mState, 1);
    lua_pushnumber(LuaHelper::mState, (float)g_SpectatorEnabled[iLocal]);
    return 1;
}

int ScriptCB_SetCanSwitchSides(lua_State*)
{
    GameLoop::SetCanSwitchSides(lua_toboolean(LuaHelper::mState, 1) != 0);
    return 0;
}

int ScriptCB_IsMetaAllMapsOn(lua_State*)
{
    int NumArgs = LuaHelper::GetTop();
    PlayerProfile::tProfile* pProfile;
    LuaHelper::PushBool(NumArgs == 0 && (pProfile = PlayerProfile::GetCurProfile()) &&
                        pProfile->mGameOptions.mbMetaAllMaps);
    return 1;
}

int ScriptCB_SetMetaAllMapsOn(lua_State*)
{
    int iArgs = lua_gettop(LuaHelper::mState);
    bool bEnabled = lua_toboolean(LuaHelper::mState, 1) != 0;
    if (iArgs == 1)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
        if (pProfile)
        {
            if (pProfile->mGameOptions.mbMetaAllMaps != bEnabled)
            {
                pProfile->mGameOptions.mbMetaAllMaps = bEnabled;
                pProfile->UpdateProfCRC();
            }
            pProfile->ApplySettings();
        }
    }
    return 0;
}

int ScriptCB_GetFunctionIdForAnalogId(lua_State*)
{
    if (lua_gettop(LuaHelper::mState) != 2 ||
        !lua_isnumber(LuaHelper::mState, 1) || !lua_isnumber(LuaHelper::mState, 2))
    {
        return 0;
    }
    int analogStick = (int)luaL_checknumber(LuaHelper::mState, 1);
    int controlMode = (int)luaL_checknumber(LuaHelper::mState, 2);
    lua_pushnumber(LuaHelper::mState, (float)GameLoop::GetFunctionIdForAnalog(analogStick, controlMode));
    return 1;
}

int ScriptCB_SetFunctionIdForAnalogId(lua_State*)
{
    int NumArgs = LuaHelper::GetTop();
    if (NumArgs == 3 && LuaHelper::IsNumber(1) &&
        LuaHelper::IsNumber(2) && LuaHelper::IsNumber(3))
    {
        int analogStick = LuaHelper::GetInt(1);
        int functionId = LuaHelper::GetInt(2);
        int controlMode = LuaHelper::GetInt(3);
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            pProfile->NoteBindingChange();
            pProfile->UpdateProfCRC();
        }
    }
    return 0;
}

int ScriptCB_GetFunctionIdForButtonId(lua_State*)
{
    if (lua_gettop(LuaHelper::mState) != 2 ||
        !lua_isnumber(LuaHelper::mState, 1) || !lua_isnumber(LuaHelper::mState, 2))
    {
        return 0;
    }
    int iButton = (int)luaL_checknumber(LuaHelper::mState, 1) - 1;
    int iMode = (int)luaL_checknumber(LuaHelper::mState, 2);
    int iEnum = GameLoop::GetFunctionIdForButtonId(LuaButtonIndexToEnum(iButton));
    lua_pushnumber(LuaHelper::mState, (float)EnumToLuaFunctionIndex(iEnum, iMode));
    return 1;
}

int ScriptCB_SetFunctionIdForButtonId(lua_State*)
{
    if (lua_gettop(LuaHelper::mState) == 3 && lua_isnumber(LuaHelper::mState, 1))
    {
        int iButton = (int)luaL_checknumber(LuaHelper::mState, 1) - 1;
        int iFunction;
        if (lua_isnumber(LuaHelper::mState, 2) && lua_isnumber(LuaHelper::mState, 3))
        {
            int iFunctionIndex = (int)luaL_checknumber(LuaHelper::mState, 2);
            int iMode = (int)luaL_checknumber(LuaHelper::mState, 3);
            iFunction = LuaFunctionIndexToEnum(iFunctionIndex, iMode);
        }
        else
        {
            iFunction = -1;
        }
        GameLoop::SetFunctionIdForButtonId(LuaButtonIndexToEnum(iButton), iFunction);
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            pProfile->NoteBindingChange();
            pProfile->UpdateProfCRC();
        }
    }
    return 0;
}

int ScriptCB_SetPlayerSide(lua_State*)
{
    int NumArgs = LuaHelper::GetTop();
    if (NumArgs >= 1 && NumArgs <= 2 && lua_isnumber(LuaHelper::mState, 1))
    {
        int TheirTeam = LuaHelper::GetInt(1);
        if (TheirTeam >= 1 && TheirTeam <= 2)
        {
            unsigned int Viewport = 0;
            if (NumArgs == 2)
            {
                if (!LuaHelper::IsNumber(NumArgs))
                {
                    return 0;
                }
                Viewport = LuaHelper::GetInt(NumArgs);
            }
            if (Viewport < sizeof(PlayerPrefs::mAllUserPrefs) / sizeof(PlayerPrefs::mAllUserPrefs[0]))
            {
                PlayerPrefs::mAllUserPrefs[Viewport].mTeamNum = TheirTeam;
            }
        }
    }
    return 0;
}

int ScriptCB_SetMouseTurnAssist(lua_State*)
{
    if (LuaHelper::GetTop() == 1 && LuaHelper::IsNumber(1))
    {
        int bAssist = LuaHelper::GetInt(1);
        RawControllerInputs* pJoystick = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
        pJoystick->SetMouseAssist(bAssist == 1, pJoystick->GetInputMode());
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
        if (pProfile)
        {
            pProfile->NoteBindingChange();
            pProfile->UpdateProfCRC();
        }
    }
    return 0;
}

int ScriptCB_GetControlScale(lua_State*)
{
    lua_gettop(LuaHelper::mState);
    int iScale = 0;
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(PauseMenu::GetPausingJoystick());
    if (pProfile)
    {
        int iAxis = (int)luaL_checknumber(LuaHelper::mState, 1);
        RawControllerInputs* pJoystick = FLInputManager::s_instance.GetPlayerJoystick(PauseMenu::GetPausingViewport());
        iScale = pProfile->mGameOptions.mControllerScale[iAxis][pJoystick->GetInputMode()];
    }
    lua_pushnumber(LuaHelper::mState, (float)iScale);
    return 1;
}

static const CallbackEntryT sOptionsCallbacks[61] =
{
    { "ScriptCB_SetSplitscreen", ScriptCB_SetSplitscreen },
    { "ScriptCB_GetNumCameras", ScriptCB_GetNumCameras },
    { "ScriptCB_IsSplitscreen", ScriptCB_IsSplitscreen },
    { "ScriptCB_WasSplitscreen", ScriptCB_WasSplitscreen },
    { "ScriptCB_SetPlayerSide", ScriptCB_SetPlayerSide },
    { "ScriptCB_SetDifficulty", ScriptCB_SetDifficulty },
    { "ScriptCB_GetDifficulty", ScriptCB_GetDifficulty },
    { "ScriptCB_GetCTFCaptureLimit", ScriptCB_GetCTFCaptureLimit },
    { "ScriptCB_GetHuntMaxTimeLimit", ScriptCB_GetHuntMaxTimeLimit },
    { "ScriptCB_GetHuntScoreLimit", ScriptCB_GetHuntScoreLimit },
    { "ScriptCB_ShowHuntScoreLimit", ScriptCB_ShowHuntScoreLimit },
    { "ScriptCB_GetAssaultScoreLimit", ScriptCB_GetAssaultScoreLimit },
    { "ScriptCB_GetUberScoreLimit", ScriptCB_GetUberScoreLimit },
    { "ScriptCB_SetUberScoreLimit", ScriptCB_SetUberScoreLimit },
    { "ScriptCB_GetCTFMaxTimeLimit", ScriptCB_GetCTFMaxTimeLimit },
    { "ScriptCB_GetCONMaxTimeLimit", ScriptCB_GetCONMaxTimeLimit },
    { "ScriptCB_GetCONNumBots", ScriptCB_GetCONNumBots },
    { "ScriptCB_GetCTFNumBots", ScriptCB_GetCTFNumBots },
    { "ScriptCB_GetASSNumBots", ScriptCB_GetASSNumBots },
    { "ScriptCB_SetNumBots", ScriptCB_SetNumBots },
    { "ScriptCB_GetFunctionIdForButtonId", ScriptCB_GetFunctionIdForButtonId },
    { "ScriptCB_SetFunctionIdForButtonId", ScriptCB_SetFunctionIdForButtonId },
    { "ScriptCB_GetFunctionIdForAnalogId", ScriptCB_GetFunctionIdForAnalogId },
    { "ScriptCB_SetFunctionIdForAnalogId", ScriptCB_SetFunctionIdForAnalogId },
    { "ScriptCB_GetYAxisFlip", ScriptCB_GetYAxisFlip },
    { "ScriptCB_SetYAxisFlip", ScriptCB_SetYAxisFlip },
    { "ScriptCB_GetMouseTurnAssist", ScriptCB_GetMouseTurnAssist },
    { "ScriptCB_SetMouseTurnAssist", ScriptCB_SetMouseTurnAssist },
    { "ScriptCB_GetControlScale", ScriptCB_GetControlScale },
    { "ScriptCB_SetControlScale", ScriptCB_SetControlScale },
    { "ScriptCB_ResetControlsToDefault", ScriptCB_ResetControlsToDefault },
    { "ScriptCB_ResetGameOptionsToDefault", ScriptCB_ResetGameOptionsToDefault },
    { "ScriptCB_ResetSoundToDefault", ScriptCB_ResetSoundToDefault },
    { "ScriptCB_ResetOnlineOptionsToDefault", ScriptCB_ResetOnlineOptionsToDefault },
    { "ScriptCB_GetGeneralOptions", ScriptCB_GetGeneralOptions },
    { "ScriptCB_SetGeneralOptions", ScriptCB_SetGeneralOptions },
    { "ScriptCB_IsHorizontalSplitScreen", ScriptCB_IsHorizontalSplitScreen },
    { "ScriptCB_SetHorizontalSplitScreen", ScriptCB_SetHorizontalSplitScreen },
    { "ScriptCB_SetHUDScale", ScriptCB_SetHUDScale },
    { "ScriptCB_GetHUDScale", ScriptCB_GetHUDScale },
    { "ScriptCB_NextToolTipState", ScriptCB_NextToolTipState },
    { "ScriptCB_PrevToolTipState", ScriptCB_PrevToolTipState },
    { "ScriptCB_SetToolTipState", ScriptCB_SetToolTipState },
    { "ScriptCB_ResetToolTips", ScriptCB_ResetToolTips },
    { "ScriptCB_SetControlMode", ScriptCB_SetControlMode },
    { "ScriptCB_GetControlMode", ScriptCB_GetControlMode },
    { "ScriptCB_IsMetaAllMapsOn", ScriptCB_IsMetaAllMapsOn },
    { "ScriptCB_SetMetaAllMapsOn", ScriptCB_SetMetaAllMapsOn },
    { "ScriptCB_SetCanSwitchSides", ScriptCB_SetCanSwitchSides },
    { "ScriptCB_SetGameRules", ScriptCB_SetGameRules },
    { "ScriptCB_GetGameRules", ScriptCB_GetGameRules },
    { "ScriptCB_SetAIDifficulty", ScriptCB_SetAIDifficulty },
    { "ScriptCB_SetSpectatorMode", ScriptCB_SetSpectatorMode },
    { "ScriptCB_GetSpectatorMode", ScriptCB_GetSpectatorMode },
    { "ScriptCB_GetSideSelectButtonSetting", ScriptCB_GetSideSelectButtonSetting },
    { "ScriptCB_SetOnlineOpts", ScriptCB_SetOnlineOpts },
    { "ScriptCB_GetOnlineOpts", ScriptCB_GetOnlineOpts },
    { "ScriptCB_GetNetGameDefaults", ScriptCB_GetNetGameDefaults },
    { "ScriptCB_SetNetGameDefaults", ScriptCB_SetNetGameDefaults },
    { "ScriptCB_GetNetHeroDefaults", ScriptCB_GetNetHeroDefaults },
    { "ScriptCB_SetNetHeroDefaults", ScriptCB_SetNetHeroDefaults },
};

void InitOptions()
{
    for (unsigned int i = 0; i < 61; ++i)
    {
        LuaHelper::Register(sOptionsCallbacks[i].pcName, sOptionsCallbacks[i].pfnCallback, 0);
    }
}

}

namespace Lua_Callbacks
{

void _SetGameRules(eGAME_RULES eRules)
{
    for (int i = 0; i < eGAMERULES_MAX; ++i)
    {
        if (gNumBots[i] < 0)
        {
            gNumBots[i] = netNumBots;
        }
        if (gCONNumBots[i] < 0)
        {
            gCONNumBots[i] = netNumBots;
        }
        if (gCTFNumBots[i] < 0)
        {
            gCTFNumBots[i] = netNumBots;
        }
        if (gELINumBots[i] < 0)
        {
            gELINumBots[i] = netNumBots;
        }
        if (gASSNumBots[i] < 0)
        {
            gASSNumBots[i] = netNumBots;
        }
    }

    if (gCurRules < eGAMERULES_CAMPAIGN)
    {
        gHeroesEnabled[gCurRules] = netHeroesEnabled;
        gHeroRuleUnlock[gCurRules] = netHeroRuleUnlock;
        gHeroRuleUnlockVal[gCurRules] = netHeroRuleUnlockVal;
        gHeroRuleTeam[gCurRules] = netHeroRuleTeam;
        gHeroRulePlayer[gCurRules] = netHeroRulePlayer;
        gHeroRuleRespawn[gCurRules] = netHeroRuleRespawn;
        gNumBots[gCurRules] = netNumBots;
        gHeroRuleRespawnVal[gCurRules] = netHeroRuleRespawnVal;
    }

    netNumBots = gNumBots[eRules];
    netHeroesEnabled = gHeroesEnabled[eRules];
    netHeroRuleUnlock = gHeroRuleUnlock[eRules];
    netHeroRuleUnlockVal = gHeroRuleUnlockVal[eRules];
    netHeroRuleTeam = gHeroRuleTeam[eRules];
    netHeroRulePlayer = gHeroRulePlayer[eRules];
    netHeroRuleRespawn = gHeroRuleRespawn[eRules];
    netHeroRuleRespawnVal = gHeroRuleRespawnVal[eRules];
    gCurRules = eRules;

    switch (eRules)
    {
    case eGAMERULES_INSTANTACTION:
        GameLoop::SetCanSwitchSides(true);
        GameLoop::mbHistoricalRules = false;
        GameLoop::mbMetagameRules = false;
        break;
    case eGAMERULES_MULTIPLAYER:
        GameLoop::mbHistoricalRules = false;
        GameLoop::mbMetagameRules = false;
        break;
    case eGAMERULES_CAMPAIGN:
        GameLoop::mbHistoricalRules = true;
        GameLoop::mbMetagameRules = false;
        GameLoop::SetCanSwitchSides(false);
        break;
    case eGAMERULES_METAGAME:
        GameLoop::mbHistoricalRules = false;
        GameLoop::SetMetagameRulesOn(true);
        GameLoop::SetCanSwitchSides(false);
        break;
    }
}
}

namespace Lua_Callbacks
{

bool gHeroesEnabled[4] = { true, true, true, false };
}

namespace Lua_Callbacks
{

int gHeroRuleUnlock[4] = { 3, 3, 7, 1 };
}

namespace Lua_Callbacks
{

int gHeroRuleUnlockVal[4] = { 10, 10, 1, 1 };
}

namespace Lua_Callbacks
{

int gHeroRuleTeam[4] = { 3, 3, 3, 3 };
}

namespace Lua_Callbacks
{

int gHeroRulePlayer[4] = { 1, 1, 1, 1 };
}

namespace Lua_Callbacks
{

int gHeroRuleRespawn[4] = { 2, 2, 1, 1 };
}

namespace Lua_Callbacks
{

int gHeroRuleRespawnVal[4] = { 90, 90, -1, -1 };
}

namespace Lua_Callbacks
{

int gHuntShowScoreLimit;
}

static const unsigned char kBase64Alphabet[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

int Base64Encode(unsigned char* dst, unsigned int capacity, unsigned int* length,
               const unsigned char* src, unsigned int size)
{
    unsigned int i, n;
    int c1, c2, c3;
    unsigned char* out;

    if (!size)
    {
        *length = 0;
        return 0;
    }

    n = size / 3 + (size % 3 != 0);
    if (n > 0x3fffffff)
    {
        *length = ~0u;
        return -42;
    }

    n *= 4;
    if (capacity < n + 1)
    {
        *length = n + 1;
        return -42;
    }

    n = size / 3 * 3;
    for (i = 0, out = dst; i < n; i += 3)
    {
        c1 = *src++;
        c2 = *src++;
        c3 = *src++;
        *out++ = kBase64Alphabet[(c1 >> 2) & 63];
        *out++ = kBase64Alphabet[(((c1 & 3) << 4) + (c2 >> 4)) & 63];
        *out++ = kBase64Alphabet[(((c2 & 15) << 2) + (c3 >> 6)) & 63];
        *out++ = kBase64Alphabet[c3 & 63];
    }
    if (i < size)
    {
        c1 = *src++;
        c2 = i + 1 < size ? *src++ : 0;
        *out++ = kBase64Alphabet[(c1 >> 2) & 63];
        *out++ = kBase64Alphabet[(((c1 & 3) << 4) + (c2 >> 4)) & 63];
        if (i + 1 < size)
        {
            *out++ = kBase64Alphabet[((c2 & 15) << 2) & 63];
        }
        else
        {
            *out++ = '=';
        }
        *out++ = '=';
    }
    *length = out - dst;
    *out = 0;
    return 0;
}

void Sha512WipeContext(Sha512Context* ctx)
{
    volatile unsigned char* volatile p = reinterpret_cast<volatile unsigned char*>(ctx);
    for (unsigned int i = 0; i < sizeof(*ctx); ++i)
    {
        *p++ = 0;
    }
}

void Sha512ClearContext(Sha512Context* ctx)
{
    memset(ctx, 0, sizeof(*ctx));
}

void Sha512WipeContextIfPresent(Sha512Context* ctx)
{
    if (ctx)
    {
        Sha512WipeContext(ctx);
    }
}

void Sha512InitContext(Sha512Context* ctx, int mode)
{
    ctx->total[0] = 0;
    ctx->total[1] = 0;
    ctx->mode = mode;
    if (!mode)
    {
        ctx->state[0] = 0x6a09e667f3bcc908ULL;
        ctx->state[1] = 0xbb67ae8584caa73bULL;
        ctx->state[2] = 0x3c6ef372fe94f82bULL;
        ctx->state[3] = 0xa54ff53a5f1d36f1ULL;
        ctx->state[4] = 0x510e527fade682d1ULL;
        ctx->state[5] = 0x9b05688c2b3e6c1fULL;
        ctx->state[6] = 0x1f83d9abfb41bd6bULL;
        ctx->state[7] = 0x5be0cd19137e2179ULL;
    }
    else
    {
        ctx->state[0] = 0xcbbb9d5dc1059ed8ULL;
        ctx->state[1] = 0x629a292a367cd507ULL;
        ctx->state[2] = 0x9159015a3070dd17ULL;
        ctx->state[3] = 0x152fecd8f70e5939ULL;
        ctx->state[4] = 0x67332667ffc00b31ULL;
        ctx->state[5] = 0x8eb44a8768581511ULL;
        ctx->state[6] = 0xdb0c2e0d64f98fa7ULL;
        ctx->state[7] = 0x47b5481dbefa4fa4ULL;
    }
}

static const unsigned __int64 kSha512RoundConstants[80] = {
    0x428a2f98d728ae22ULL, 0x7137449123ef65cdULL, 0xb5c0fbcfec4d3b2fULL, 0xe9b5dba58189dbbcULL,
    0x3956c25bf348b538ULL, 0x59f111f1b605d019ULL, 0x923f82a4af194f9bULL, 0xab1c5ed5da6d8118ULL,
    0xd807aa98a3030242ULL, 0x12835b0145706fbeULL, 0x243185be4ee4b28cULL, 0x550c7dc3d5ffb4e2ULL,
    0x72be5d74f27b896fULL, 0x80deb1fe3b1696b1ULL, 0x9bdc06a725c71235ULL, 0xc19bf174cf692694ULL,
    0xe49b69c19ef14ad2ULL, 0xefbe4786384f25e3ULL, 0x0fc19dc68b8cd5b5ULL, 0x240ca1cc77ac9c65ULL,
    0x2de92c6f592b0275ULL, 0x4a7484aa6ea6e483ULL, 0x5cb0a9dcbd41fbd4ULL, 0x76f988da831153b5ULL,
    0x983e5152ee66dfabULL, 0xa831c66d2db43210ULL, 0xb00327c898fb213fULL, 0xbf597fc7beef0ee4ULL,
    0xc6e00bf33da88fc2ULL, 0xd5a79147930aa725ULL, 0x06ca6351e003826fULL, 0x142929670a0e6e70ULL,
    0x27b70a8546d22ffcULL, 0x2e1b21385c26c926ULL, 0x4d2c6dfc5ac42aedULL, 0x53380d139d95b3dfULL,
    0x650a73548baf63deULL, 0x766a0abb3c77b2a8ULL, 0x81c2c92e47edaee6ULL, 0x92722c851482353bULL,
    0xa2bfe8a14cf10364ULL, 0xa81a664bbc423001ULL, 0xc24b8b70d0f89791ULL, 0xc76c51a30654be30ULL,
    0xd192e819d6ef5218ULL, 0xd69906245565a910ULL, 0xf40e35855771202aULL, 0x106aa07032bbd1b8ULL,
    0x19a4c116b8d2d0c8ULL, 0x1e376c085141ab53ULL, 0x2748774cdf8eeb99ULL, 0x34b0bcb5e19b48a8ULL,
    0x391c0cb3c5c95a63ULL, 0x4ed8aa4ae3418acbULL, 0x5b9cca4f7763e373ULL, 0x682e6ff3d6b2b8a3ULL,
    0x748f82ee5defb2fcULL, 0x78a5636f43172f60ULL, 0x84c87814a1f0ab72ULL, 0x8cc702081a6439ecULL,
    0x90befffa23631e28ULL, 0xa4506cebde82bde9ULL, 0xbef9a3f7b2c67915ULL, 0xc67178f2e372532bULL,
    0xca273eceea26619cULL, 0xd186b8c721c0c207ULL, 0xeada7dd6cde0eb1eULL, 0xf57d4f7fee6ed178ULL,
    0x06f067aa72176fbaULL, 0x0a637dc5a2c898a6ULL, 0x113f9804bef90daeULL, 0x1b710b35131c471bULL,
    0x28db77f523047d84ULL, 0x32caab7b40c72493ULL, 0x3c9ebe0a15c9bebcULL, 0x431d67c49c100d4cULL,
    0x4cc5d4becb3e42b6ULL, 0x597f299cfc657e2aULL, 0x5fcb6fab3ad6faecULL, 0x6c44198c4a475817ULL
};

#define SHA512_SHR(x, n) ((x) >> (n))
#define SHA512_ROTR(x, n) (SHA512_SHR(x, n) | ((x) << (64 - (n))))
#define SHA512_S0(x) (SHA512_ROTR(x, 1) ^ SHA512_ROTR(x, 8) ^ SHA512_SHR(x, 7))
#define SHA512_S1(x) (SHA512_ROTR(x, 19) ^ SHA512_ROTR(x, 61) ^ SHA512_SHR(x, 6))
#define SHA512_S2(x) (SHA512_ROTR(x, 28) ^ SHA512_ROTR(x, 34) ^ SHA512_ROTR(x, 39))
#define SHA512_S3(x) (SHA512_ROTR(x, 14) ^ SHA512_ROTR(x, 18) ^ SHA512_ROTR(x, 41))
#define SHA512_F0(x, y, z) (((x) & (y)) | ((z) & ((x) | (y))))
#define SHA512_F1(x, y, z) ((z) ^ ((x) & ((y) ^ (z))))
#define SHA512_ROUND(a, b, c, d, e, f, g, h, x, k) \
    (temp1 = h + SHA512_S3(e) + SHA512_F1(e, f, g) + k + x, \
     temp2 = SHA512_S2(a) + SHA512_F0(a, b, c), \
     d += temp1, \
     h = temp1 + temp2)

void Sha512TransformBlock(Sha512Context* ctx, const unsigned char* block)
{
    unsigned __int64 temp1, temp2, w[80];
    unsigned __int64 a, b, c, d, e, f, g, h;
    int i;

    for (i = 0; i < 16; ++i)
    {
        unsigned __int64 word = 0;
        for (int j = 0; j < 8; ++j)
        {
            word = (word << 8) | block[i * 8 + j];
        }
        w[i] = word;
    }
    for (; i < 80; ++i)
    {
        w[i] = SHA512_S1(w[i - 2]) + w[i - 7] + SHA512_S0(w[i - 15]) + w[i - 16];
    }

    a = ctx->state[0]; b = ctx->state[1]; c = ctx->state[2]; d = ctx->state[3];
    e = ctx->state[4]; f = ctx->state[5]; g = ctx->state[6]; h = ctx->state[7];

    i = 0;
    do
    {
        SHA512_ROUND(a, b, c, d, e, f, g, h, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(h, a, b, c, d, e, f, g, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(g, h, a, b, c, d, e, f, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(f, g, h, a, b, c, d, e, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(e, f, g, h, a, b, c, d, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(d, e, f, g, h, a, b, c, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(c, d, e, f, g, h, a, b, w[i], kSha512RoundConstants[i]); i++;
        SHA512_ROUND(b, c, d, e, f, g, h, a, w[i], kSha512RoundConstants[i]); i++;
    } while (i < 80);

    ctx->state[0] += a; ctx->state[1] += b; ctx->state[2] += c; ctx->state[3] += d;
    ctx->state[4] += e; ctx->state[5] += f; ctx->state[6] += g; ctx->state[7] += h;
}

void Sha512Update(Sha512Context* ctx, const unsigned char* input, unsigned int size)
{
    if (!size)
    {
        return;
    }
    unsigned int left = (unsigned int)ctx->total[0] & 127;
    unsigned int fill = 128 - left;
    ctx->total[0] += size;
    if (ctx->total[0] < size)
    {
        ++ctx->total[1];
    }
    if (left && size >= fill)
    {
        memcpy(ctx->buffer + left, input, fill);
        Sha512TransformBlock(ctx, ctx->buffer);
        input += fill;
        size -= fill;
        left = 0;
    }
    while (size >= 128)
    {
        Sha512TransformBlock(ctx, input);
        input += 128;
        size -= 128;
    }
    if (size)
    {
        memcpy(ctx->buffer + left, input, size);
    }
}

static const unsigned char kSha512Padding[128] = { 0x80 };

void Sha512Finish(Sha512Context* ctx, unsigned char* output)
{
    unsigned __int64 high = (ctx->total[1] << 3) | (ctx->total[0] >> 61);
    unsigned __int64 low = ctx->total[0] << 3;
    unsigned char length[16];
    length[0] = (unsigned char)(high >> 56);
    length[1] = (unsigned char)(high >> 48);
    length[2] = (unsigned char)(high >> 40);
    length[3] = (unsigned char)(high >> 32);
    length[4] = (unsigned char)(high >> 24);
    length[5] = (unsigned char)(high >> 16);
    length[6] = (unsigned char)(high >> 8);
    length[7] = (unsigned char)(high >> 0);
    length[8] = (unsigned char)(low >> 56);
    length[9] = (unsigned char)(low >> 48);
    length[10] = (unsigned char)(low >> 40);
    length[11] = (unsigned char)(low >> 32);
    length[12] = (unsigned char)(low >> 24);
    length[13] = (unsigned char)(low >> 16);
    length[14] = (unsigned char)(low >> 8);
    length[15] = (unsigned char)(low >> 0);

    unsigned int last = (unsigned int)ctx->total[0] & 127;
    unsigned int padn = (last < 112) ? (112 - last) : (240 - last);
    Sha512Update(ctx, kSha512Padding, padn);
    Sha512Update(ctx, length, 16);

    output[0] = (unsigned char)(ctx->state[0] >> 56);
    output[1] = (unsigned char)(ctx->state[0] >> 48);
    output[2] = (unsigned char)(ctx->state[0] >> 40);
    output[3] = (unsigned char)(ctx->state[0] >> 32);
    output[4] = (unsigned char)(ctx->state[0] >> 24);
    output[5] = (unsigned char)(ctx->state[0] >> 16);
    output[6] = (unsigned char)(ctx->state[0] >> 8);
    output[7] = (unsigned char)(ctx->state[0] >> 0);
    output[8] = (unsigned char)(ctx->state[1] >> 56);
    output[9] = (unsigned char)(ctx->state[1] >> 48);
    output[10] = (unsigned char)(ctx->state[1] >> 40);
    output[11] = (unsigned char)(ctx->state[1] >> 32);
    output[12] = (unsigned char)(ctx->state[1] >> 24);
    output[13] = (unsigned char)(ctx->state[1] >> 16);
    output[14] = (unsigned char)(ctx->state[1] >> 8);
    output[15] = (unsigned char)(ctx->state[1] >> 0);
    output[16] = (unsigned char)(ctx->state[2] >> 56);
    output[17] = (unsigned char)(ctx->state[2] >> 48);
    output[18] = (unsigned char)(ctx->state[2] >> 40);
    output[19] = (unsigned char)(ctx->state[2] >> 32);
    output[20] = (unsigned char)(ctx->state[2] >> 24);
    output[21] = (unsigned char)(ctx->state[2] >> 16);
    output[22] = (unsigned char)(ctx->state[2] >> 8);
    output[23] = (unsigned char)(ctx->state[2] >> 0);
    output[24] = (unsigned char)(ctx->state[3] >> 56);
    output[25] = (unsigned char)(ctx->state[3] >> 48);
    output[26] = (unsigned char)(ctx->state[3] >> 40);
    output[27] = (unsigned char)(ctx->state[3] >> 32);
    output[28] = (unsigned char)(ctx->state[3] >> 24);
    output[29] = (unsigned char)(ctx->state[3] >> 16);
    output[30] = (unsigned char)(ctx->state[3] >> 8);
    output[31] = (unsigned char)(ctx->state[3] >> 0);
    output[32] = (unsigned char)(ctx->state[4] >> 56);
    output[33] = (unsigned char)(ctx->state[4] >> 48);
    output[34] = (unsigned char)(ctx->state[4] >> 40);
    output[35] = (unsigned char)(ctx->state[4] >> 32);
    output[36] = (unsigned char)(ctx->state[4] >> 24);
    output[37] = (unsigned char)(ctx->state[4] >> 16);
    output[38] = (unsigned char)(ctx->state[4] >> 8);
    output[39] = (unsigned char)(ctx->state[4] >> 0);
    output[40] = (unsigned char)(ctx->state[5] >> 56);
    output[41] = (unsigned char)(ctx->state[5] >> 48);
    output[42] = (unsigned char)(ctx->state[5] >> 40);
    output[43] = (unsigned char)(ctx->state[5] >> 32);
    output[44] = (unsigned char)(ctx->state[5] >> 24);
    output[45] = (unsigned char)(ctx->state[5] >> 16);
    output[46] = (unsigned char)(ctx->state[5] >> 8);
    output[47] = (unsigned char)(ctx->state[5] >> 0);

    if (ctx->mode == 0)
    {
        output[48] = (unsigned char)(ctx->state[6] >> 56);
        output[49] = (unsigned char)(ctx->state[6] >> 48);
        output[50] = (unsigned char)(ctx->state[6] >> 40);
        output[51] = (unsigned char)(ctx->state[6] >> 32);
        output[52] = (unsigned char)(ctx->state[6] >> 24);
        output[53] = (unsigned char)(ctx->state[6] >> 16);
        output[54] = (unsigned char)(ctx->state[6] >> 8);
        output[55] = (unsigned char)(ctx->state[6] >> 0);
        output[56] = (unsigned char)(ctx->state[7] >> 56);
        output[57] = (unsigned char)(ctx->state[7] >> 48);
        output[58] = (unsigned char)(ctx->state[7] >> 40);
        output[59] = (unsigned char)(ctx->state[7] >> 32);
        output[60] = (unsigned char)(ctx->state[7] >> 24);
        output[61] = (unsigned char)(ctx->state[7] >> 16);
        output[62] = (unsigned char)(ctx->state[7] >> 8);
        output[63] = (unsigned char)(ctx->state[7] >> 0);
    }
}

void Sha512Hash(const unsigned char* input, unsigned int size, unsigned char* output, int mode)
{
    Sha512Context ctx;
    Sha512ClearContext(&ctx);
    Sha512InitContext(&ctx, mode);
    Sha512Update(&ctx, input, size);
    Sha512Finish(&ctx, output);
    Sha512WipeContextIfPresent(&ctx);
}

namespace Lua_Callbacks
{

void CleanupOptions()
{
    _SetGameRules(gCurRules);
    Lua_Callbacks::gTeamSetReinforcementMult = 0;
    gHuntShowScoreLimit = 0;
}
}

int gGlobalNumBots = netNumBots;
