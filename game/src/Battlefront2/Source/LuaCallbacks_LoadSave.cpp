#include "LuaCallbacks_LoadSave.h"
#include "FLInputManager.h"
#include "LuaHelper.h"
#include "NetSetup.h"

#include <ctype.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

extern "C" void Stage2Log(const char* fmt, ...);

#include "LuaFL/include/lauxlib.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "RedEngineFL/Graphics/PC/pcRedAutoSettings.h"
#include "Battlefront2/Platform/Pc/pcSaveFile.h"
#include "PlayerProfile.h"
#include "RedEngineFL/Memory/RedMemory.h"
#include "ZlibFL/zlib.h"
#include "FLGuiManager.h"
#include "GameState.h"
#include "LuaCallbacks_IFace.h"
#include "LuaCallbacks_Net.h"
#include "NetComm.h"
#include "NetGame.h"
#include "PauseMenu.h"
#include "Team.h"

namespace SaveGameManager
{
void StartInitialMemcardCheck(void (*pfnDone)());
void StartPreOp(void (*pfnDone)(), bool bAllowFormat, unsigned int uiCheckFreeBytes,
                unsigned int uiCheckFreeFiles, unsigned short const* pusFailOpStr, bool bSilentFail,
                bool bNoFileList, bool bUseIMCMsg, bool bIsPreLoad);
bool GetSuccess();
bool InMemoryMode();
void SetMemoryMode(bool bMemoryMode);
bool CheckIfOkToExitMemoryMode();
void StartQueue();
void QueueLoad(unsigned short const* pusFilename, unsigned int uiType, void* pDest, unsigned int uiSize);
void QueueSave(unsigned short const* pusFilename, unsigned int uiType, void* pSrc, unsigned int uiSize);
void QueueDelete(unsigned short const* pusFilename, unsigned int uiType, bool bSilent);
void FinishQueue(void (*pfnDone)());
void MarkMemoryCard();
bool CheckMemoryCardMark();
bool IsMemoryCardUnformatted();
bool IsMemoryCardInsertted();
bool IsUniqueFilename(unsigned short const* pusFilename, int iType);

int GetUniqueFilename(unsigned short* pusFilename, int iFileType, int iStart, unsigned int uiFilenameLen);
void ResetFileList();
unsigned short const* GetNextFileName(int iType, int* piArg);
bool CanCreateNewFile(int iType);
bool Input_Accept(int iAnswer);
}

namespace PblUnicode
{

int __cdecl ustrcmp(unsigned short const* pusA, unsigned short const* pusB);
unsigned int __cdecl ustrlcpy(unsigned short* pusDest, unsigned short const* pusSource,
                              unsigned int uiSize);
}

namespace PblBuildType
{
extern bool gCreateMemoryProfile;
}
extern bool gInTrainingMission;

namespace RedLocalizeDB
{
const unsigned short* Find(unsigned int uiHash, bool bNullIfMissing);
}

namespace Lua_Callbacks
{
extern unsigned short sTempReturnString16[256];
}

int s_doInitialMemcardCheck = 1;

unsigned char gProfilesLoaded;

PlayerProfile::tProfile sSavedPlayerOne;

int savedWhich;

unsigned int sCampaignBufferSize;

unsigned int sMetagameBufferSize;

unsigned int sMissionBufferSize;

unsigned short sMetagameFilename[128];

unsigned char sMetagameBuffer[512];

unsigned short sCampaignFilename[128];

unsigned char sCampaignBuffer[256];

unsigned char sMissionBuffer[256];

namespace Lua_Callbacks
{
static unsigned int SaveLuaItems(lua_State* L, unsigned char* pBuffer, unsigned int iCapacity);
}
namespace Lua_Callbacks
{
static int LoadLuaItems(lua_State* L, unsigned char* pBuffer, unsigned int iSize);
}

struct OneSavegame
{
    unsigned short mFilename[128];
    unsigned short mGamename[128];
    unsigned short mGamedate[128];
    bool mIsCurrent;
};

struct R0SavegameArray
{
    OneSavegame* p;
    R0SavegameArray() : p((OneSavegame*)malloc(sizeof(OneSavegame) * 0x800)) {}
    ~R0SavegameArray() { free(p); }
};

namespace Lua_Callbacks
{

int ScriptCB_GetLoginList(lua_State* L)
{
    int iNumArgs = lua_gettop(LuaHelper::mState);
    if (!lua_isstring(LuaHelper::mState, 1))
    {
        return 0;
    }

    const char* pcTableName = luaL_checklstring(LuaHelper::mState, 1, 0);
    bool bShowMemory = false;
    if (iNumArgs == 2)
    {
        bShowMemory = lua_toboolean(LuaHelper::mState, 2) != 0;
    }

    lua_newtable(LuaHelper::mState);
    int iCount = 0;

    if (PblBuildType::gCreateMemoryProfile)
    {
        PlayerProfile::SetNumMemoryProfiles(1);
        unsigned short ausName[64];
        const unsigned short* pusTemplate = RedLocalizeDB::Find(0x3802F15B  , false);
        PblUnicode::usnprintf(ausName, 64, pusTemplate, 1);
        PlayerProfile::GetProfile(0)->InitProfile(ausName);
    }

    if (bShowMemory || PblBuildType::gCreateMemoryProfile)
    {
        int iNumFiles = 0;
        SaveGameManager::ResetFileList();
        while (SaveGameManager::GetNextFileName(1, 0))
        {
            ++iNumFiles;
        }

        PlayerProfile::tProfile* pCur = PlayerProfile::GetCurProfile();
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
        if (pProfile && !pProfile->mbFakeProfile &&
            SaveGameManager::IsUniqueFilename(pProfile->mName, 1))
        {
            lua_newtable(LuaHelper::mState);
            LuaHelper::TableWriteVal("showstr", pProfile->mName);
            LuaHelper::TableWriteVal("memslot", 1);
            lua_rawseti(LuaHelper::mState, -2, 1);
            iCount = 1;
        }

        int iUnique = 0;
        if (iCount + iNumFiles < 1 && FLInputManager::Instance()->GetPrimaryPort())
        {
            if (pCur)
            {
                memcpy(pProfile, pCur, sizeof(PlayerProfile::tProfile));
            }

            unsigned short* pusName = pProfile->mName;
            bool bClash;
            do
            {
                pProfile->SetTrueProfileName(RedLocalizeDB::Find(0x3802F15B  , false));
                iUnique = SaveGameManager::GetUniqueFilename(pusName, 1, iUnique + 1, 16);
                bClash = false;
                for (int i = 0; i < 1; ++i)
                {
                    if (i && !PblUnicode::ustrcmp(pusName, PlayerProfile::GetProfile(i)->mName))
                    {
                        bClash = true;
                        break;
                    }
                }
            } while (bClash);

            pProfile->mbFakeProfile = true;
            pProfile->UpdateProfCRC();
            pProfile->mIsDirty = false;

            lua_newtable(LuaHelper::mState);
            LuaHelper::TableWriteVal("showstr", pusName);
            LuaHelper::TableWriteVal("memslot", 2);
            lua_rawseti(LuaHelper::mState, -2, ++iCount);
        }
    }

    SaveGameManager::ResetFileList();
    int iArg;
    const unsigned short* pusFile;
    while ((pusFile = SaveGameManager::GetNextFileName(1, &iArg)) != 0)
    {
        lua_newtable(LuaHelper::mState);
        LuaHelper::TableWriteVal("showstr", pusFile);
        LuaHelper::TableWriteVal("memslot", 0);
        lua_rawseti(LuaHelper::mState, -2, iCount + 1);
        ++iCount;
    }

    lua_setglobal(LuaHelper::mState, pcTableName);
    DoPeriodicLuaGC(false);
    int iBlockSize = 1024;
    if (SaveGameManager::InMemoryMode() == 1)
    {
        iBlockSize = 1;
    }
    lua_pushnumber(LuaHelper::mState, (float)iBlockSize);
    return 1;
}

int ScriptCB_IsCurProfileDirty(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    bool bArg = lua_toboolean(LuaHelper::mState, 1) != 0;
    if (PlayerProfile::GetDefaultProfileIdx() == 0)
    {
        PlayerProfile::BackupDefaultProfile();
    }
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    bool bDirty = pProfile && pProfile->IsDirty(bArg);
    lua_pushboolean(LuaHelper::mState, bDirty);
    return 1;
}

int ScriptCB_IsProfileDirty(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    bool bArg = lua_toboolean(LuaHelper::mState, 2) != 0;
    if (PlayerProfile::GetDefaultProfileIdx() == 0)
    {
        PlayerProfile::BackupDefaultProfile();
    }
    int iIndex = (int)luaL_checknumber(LuaHelper::mState, 1) - 1;
    if (iIndex >= 0 && iIndex < 1)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex);
        bool bDirty = pProfile && pProfile->IsDirty(bArg) && !pProfile->mbFakeProfile;
        lua_pushboolean(LuaHelper::mState, bDirty);
        return 1;
    }
    return 0;
}

int ScriptCB_SetProfileNotDirty(lua_State* L)
{
    LuaHelper::GetTop();
    int iIndex = LuaHelper::GetInt(1) - 1;
    if (iIndex < 0 || iIndex >= 1)
    {
        return 0;
    }
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex - 1);
    if (pProfile)
    {
        pProfile->UpdateProfCRC();
        pProfile->mIsDirty = false;
    }
    return 0;
}

int ScriptCB_LoadSavePopupResult(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) == 1 && lua_isnumber(LuaHelper::mState, 1))
    {
        int iAnswer = (int)luaL_checknumber(LuaHelper::mState, 1);
        if (iAnswer >= 1 && iAnswer <= 3)
        {
            SaveGameManager::Input_Accept(iAnswer);
        }
    }
    return 0;
}

int ScriptCB_DoInitialMemcardCheck(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, s_doInitialMemcardCheck != 0);
    s_doInitialMemcardCheck = 0;
    return 1;
}

}

static void InitialMemcardCheckDone()
{
    LuaHelper::CallGlobalProc("ifs_saveop_InitialMemcardCheckDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartInitialMemcardCheck(lua_State* L)
{
    SaveGameManager::StartInitialMemcardCheck(InitialMemcardCheckDone);
    return 0;
}

}

static void PreOpDone()
{
    LuaHelper::CallGlobalProc("ifs_saveop_PreOpDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartPreOp(lua_State* L)
{
    bool bIsLoad = lua_toboolean(LuaHelper::mState, 1) != 0;
    const char* pcFailOp = luaL_checklstring(LuaHelper::mState, 2, 0);
    bool bSilentFail = lua_toboolean(LuaHelper::mState, 3) != 0;
    bool bNoFileList = lua_toboolean(LuaHelper::mState, 4) != 0;
    bool bNoFreeCheck = lua_toboolean(LuaHelper::mState, 5) != 0;
    bool bUseIMCMsg = lua_toboolean(LuaHelper::mState, 6) != 0;
    bool bIsPreLoad = lua_toboolean(LuaHelper::mState, 7) != 0;

    bool bAllowFormat = false;
    unsigned int uiCheckFreeBytes = 0;
    unsigned int uiCheckFreeFiles = 0;
    if (!bIsLoad)
    {
        bAllowFormat = true;
        uiCheckFreeBytes = 2048;
        uiCheckFreeFiles = 1;
    }
    if (bNoFreeCheck)
    {
        uiCheckFreeBytes = 0;
    }

    SaveGameManager::StartPreOp(PreOpDone, bAllowFormat, uiCheckFreeBytes, uiCheckFreeFiles,
                                (unsigned short const*)pcFailOp, bSilentFail, bNoFileList,
                                bUseIMCMsg, bIsPreLoad);
    return 0;
}

int ScriptCB_IsPlayerLoggedIn(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile && pProfile->mName[0])
    {
        lua_pushnumber(LuaHelper::mState, (float)PlayerProfile::GetCurProfileIndex() + 1.0f);
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}

int ScriptCB_GetCurrentProfileName(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile && pProfile->mName[0])
    {
        LuaHelper::PushString(pProfile->mName);
        return 1;
    }
    lua_pushstring(LuaHelper::mState, "");
    return 1;
}

int ScriptCB_GetProfileName(lua_State* L)
{
    LuaHelper::GetTop();
    int iIndex = LuaHelper::GetInt(1) - 1;
    if (iIndex < 0 || iIndex >= 1)
    {
        return 0;
    }
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex);
    if (pProfile)
    {
        const unsigned short* pName = pProfile->GetTrueProfileName();
        if (pName[0])
        {
            LuaHelper::PushString(pName);
            return 1;
        }
    }
    LuaHelper::PushNil();
    return 1;
}

int ScriptCB_GetCurrentProfileNetName(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    if (pProfile && pProfile->mName[0])
    {
        LuaHelper::PushString(pProfile->GetName());
        return 1;
    }
    lua_pushnil(LuaHelper::mState);
    return 1;
}

#ifdef VITA
const char* R0ProfileNetName()
{
    static char acName[32];
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    const unsigned short* pName = pProfile ? pProfile->mName : 0;
    int n = 0;
    for (; pName && pName[n] && n < 31; ++n) acName[n] = pName[n] < 0x80 ? (char)pName[n] : '?';
    acName[n] = 0;
    return n ? acName : "Vita";
}
#endif

int ScriptCB_GetCurrentPCTitleVersion(lua_State* L)
{
    char acBuffer[256];
    sprintf(acBuffer, "Star Wars Battlefront II v. %s", NetSetup::GetGameVersion());
    lua_pushstring(LuaHelper::mState, acBuffer);
    return 1;
}

int ScriptCB_AddProfile(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    if (!lua_isstring(LuaHelper::mState, 1))
    {
        lua_pushnil(LuaHelper::mState);
        return 1;
    }
    if (!SaveGameManager::CanCreateNewFile(1))
    {
        lua_pushnil(LuaHelper::mState);
        return 1;
    }

    const char* pcName = luaL_checklstring(LuaHelper::mState, 1, 0);
    int iNum = PlayerProfile::GetNumMemoryProfiles();
    if (SaveGameManager::InMemoryMode() == 1)
    {
        if (iNum > 0)
        {
            memcpy(PlayerProfile::GetProfile(iNum), PlayerProfile::GetProfile(0),
                   sizeof(PlayerProfile::tProfile));
        }
        PlayerProfile::SetNumMemoryProfiles(iNum + 1);
    }

    int iViewport = FLInputManager::Instance()->GetPrimaryPort();
    PlayerProfile::SetCurProfile(iViewport);
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    pProfile->ResetProfile();
    pProfile->InitProfile((unsigned short const*)pcName);
    pProfile->mPCOptions.renderOptions = RedAutoSettings::GetRenderOptions();
    pProfile->UpdateProfCRC();

    PlayerProfile::SetCurProfile(iViewport);
    PlayerPrefs::mAllUserPrefs[0].pProfile = PlayerProfile::GetCurProfile();
    PlayerProfile::SetCurProfile(iViewport);

    char acName[130];
    PblUnicode::ustrncnv(acName, (unsigned short const*)pcName, sizeof(acName));
    NetSetup::SetLoginName(iViewport, acName);
    lua_pushnumber(LuaHelper::mState, 1.0f);
    return 1;
}

int ScriptCB_SwapActiveProfileSlots(lua_State* L)
{
    PlayerProfile::tProfile tmp;
    PlayerProfile::tProfile* pSecond = PlayerProfile::GetProfile(1);
    memcpy(&tmp, pSecond, sizeof(PlayerProfile::tProfile));
    PlayerProfile::tProfile* pFirst = PlayerProfile::GetProfile(0);
    memcpy(pSecond, pFirst, sizeof(PlayerProfile::tProfile));
    memcpy(pFirst, &tmp, sizeof(PlayerProfile::tProfile));
    return 0;
}

}

static void LoadProfileDoneCallback()
{
    bool bSuccess = SaveGameManager::GetSuccess();
    if (bSuccess)
    {
        if (gProfilesLoaded & 1)
        {
            PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
            pProfile->mIsDirty = false;
            pProfile->mbFakeProfile = false;
            pProfile->SanityCheck();
        }
    }
    else
    {
        unsigned int uiCur = PlayerProfile::GetCurProfileIndex();
        int iViewport = FLInputManager::Instance()->GetPrimaryPort();
        PlayerProfile::ResetAllProfiles();
        PlayerProfile::DuplicateDefaultProfile(iViewport, PlayerProfile::GetDefaultProfileName());
        PlayerProfile::SetCurProfile(uiCur);
        gProfilesLoaded = 0;
    }

    int iViewport = FLInputManager::Instance()->GetPrimaryPort();
    if (gProfilesLoaded & 1)
    {
        PlayerProfile::SetCurProfile(0);
        PlayerPrefs::mAllUserPrefs[0].pProfile = PlayerProfile::GetCurProfile();
        PlayerProfile::SetCurProfile(0);

        if (NetComm::IsLAN())
        {
            PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
            if (pProfile)
            {
                unsigned short* pusName = pProfile->GetTrueProfileName();
                if (pusName && pusName[0])
                {
                    char acName[66];
                    PblUnicode::ustrncnv(acName, pusName, sizeof(acName));
                    NetSetup::SetLoginName(0, acName);
                }
            }
        }
    }
    PlayerProfile::SetCurProfile(iViewport);
    LuaHelper::CallGlobalProc("ifs_saveop_LoadProfileDone", bSuccess);
}

namespace Lua_Callbacks
{

int ScriptCB_StartLoadProfile(lua_State* L)
{
    gProfilesLoaded = 0;
    const char* pcName = 0;
    if (lua_isstring(LuaHelper::mState, 1))
    {
        pcName = luaL_checklstring(LuaHelper::mState, 1, 0);
        gProfilesLoaded |= 1;
    }
    else
    {
        lua_type(LuaHelper::mState, 1);
    }

    if (!SaveGameManager::InMemoryMode())
    {
        SaveGameManager::StartQueue();
        if (pcName)
        {
            SaveGameManager::QueueLoad((unsigned short const*)pcName, 1, PlayerProfile::GetProfile(0),
                                       sizeof(PlayerProfile::tProfile));
        }
        SaveGameManager::FinishQueue(LoadProfileDoneCallback);
    }
    else
    {
        if (pcName)
        {
            PblUnicode::ustrcmp((unsigned short const*)pcName, PlayerProfile::GetProfile(0)->mName);
        }
        gProfilesLoaded = 1;
        PlayerProfile::SetCurProfile(0);
        PlayerPrefs::mAllUserPrefs[0].pProfile = PlayerProfile::GetCurProfile();
        PlayerProfile::SetCurProfile(0);
        LoadProfileDoneCallback();
    }

    if (pcName)
    {
        char acName[130];
        PblUnicode::ustrncnv(acName, (unsigned short const*)pcName, sizeof(acName));
        NetSetup::SetLoginName(FLInputManager::Instance()->GetPrimaryPort(), acName);
    }
    return 0;
}

}

static void Make1FakeProfile(int iIndex, unsigned short const* pusName)
{
    if (iIndex >= 1)
    {
        return;
    }

    unsigned int uiCur = PlayerProfile::GetCurProfileIndex();
    PlayerProfile::DuplicateDefaultProfile(iIndex, pusName);
    PlayerProfile::SetCurProfile(iIndex);

    PlayerPrefs::mAllUserPrefs[iIndex].pProfile = PlayerProfile::GetCurProfile();
    PlayerProfile::SetCurProfile(iIndex);

    if (iIndex != FLInputManager::Instance()->GetPrimaryPort())
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex);
        pProfile->mAccumPoints.ResetToDefault();
        memset(pProfile->mGameOptions.mMedalsGathered, 0, sizeof(pProfile->mGameOptions.mMedalsGathered));
        pProfile->mbFakeProfile = true;
        pProfile->UpdateProfCRC();
        pProfile->mIsDirty = false;
    }

    char acName[66];
    PblUnicode::ustrncnv(acName, pusName, sizeof(acName));
    NetSetup::SetLoginName(iIndex, acName);
    PlayerProfile::SetCurProfile(uiCur);
}

namespace Lua_Callbacks
{

int ScriptCB_MakeFakeProfiles(lua_State* L)
{
    int iViewport = FLInputManager::Instance()->GetPrimaryPort();
    if (lua_isstring(LuaHelper::mState, 1))
    {
        Make1FakeProfile(0, (unsigned short const*)luaL_checklstring(LuaHelper::mState, 1, 0));
        return 0;
    }
    if (lua_isnoneornil(LuaHelper::mState, 1) && iViewport)
    {
        PlayerProfile::GetProfile(0)->InitProfile(0);
    }
    return 0;
}

int ScriptCB_SetProfileAsDefault(lua_State* L)
{
    PlayerProfile::BackupDefaultProfile();
    return 0;
}

int ScriptCB_RestoreDefaultProfile(lua_State* L)
{
    int iViewport = FLInputManager::Instance()->GetPrimaryPort();
    PlayerProfile::DuplicateDefaultProfile(iViewport, 0);
    PlayerProfile::SetCurProfile(iViewport);
    PlayerPrefs::mAllUserPrefs[0].pProfile = PlayerProfile::GetCurProfile();
    PlayerProfile::SetCurProfile(iViewport);
    return 0;
}

int ScriptCB_MarkCurrentProfile(lua_State* L)
{
    memcpy(&sSavedPlayerOne, PlayerProfile::GetProfile(0), sizeof(PlayerProfile::tProfile));
    return 0;
}

int ScriptCB_ReloadMarkedProfile(lua_State* L)
{
    int iViewport = FLInputManager::Instance()->GetPrimaryPort();
    memcpy(PlayerProfile::GetProfile(iViewport), &sSavedPlayerOne, sizeof(PlayerProfile::tProfile));
    PlayerProfile::SetCurProfile(iViewport);
    PlayerPrefs::mAllUserPrefs[0].pProfile = PlayerProfile::GetCurProfile();
    PlayerProfile::SetCurProfile(iViewport);
    return 0;
}

int ScriptCB_HasProfileChanged(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState,
                    memcmp(PlayerProfile::GetProfile(0), &sSavedPlayerOne, sizeof(PlayerProfile::tProfile)) != 0);
    return 1;
}

}

static void DeleteProfileDoneCallback()
{
    LuaHelper::CallGlobalProc("ifs_saveop_DeleteProfileDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartDeleteProfile(lua_State* L)
{
    if (!lua_isstring(LuaHelper::mState, 1))
    {
        return 0;
    }

    const unsigned short* pusName = (unsigned short const*)luaL_checklstring(LuaHelper::mState, 1, 0);
    if (!SaveGameManager::InMemoryMode())
    {
        SaveGameManager::StartQueue();
        SaveGameManager::QueueDelete(pusName, 1, false);
        SaveGameManager::FinishQueue(DeleteProfileDoneCallback);
        return 0;
    }

    int iFound = PlayerProfile::FindByName(pusName);
    if (iFound >= 0)
    {
        int iNum = PlayerProfile::GetNumMemoryProfiles();
        if (iFound < iNum - 1)
        {
            memmove(PlayerProfile::GetProfile(iFound), PlayerProfile::GetProfile(iFound + 1),
                    (iNum - iFound - 1) * sizeof(PlayerProfile::tProfile));
        }
        PlayerProfile::SetNumMemoryProfiles(iNum - 1);
    }
    LuaHelper::CallGlobalProc("ifs_saveop_DeleteProfileDone", true);
    return 0;
}

}

static void SaveProfileDoneCallback()
{
    bool bSuccess = SaveGameManager::GetSuccess();
    if (bSuccess == true)
    {
        PlayerProfile::SetNumMemoryProfiles(0);
        SaveGameManager::SetMemoryMode(false);
        PlayerProfile::GetProfile(savedWhich)->mIsDirty = false;
    }
    LuaHelper::CallGlobalProc("ifs_saveop_SaveProfileDone", bSuccess);
}

namespace Lua_Callbacks
{

int ScriptCB_StartSaveProfile(lua_State* L)
{
    int iNumArgs = LuaHelper::GetTop();
    if (iNumArgs != 1)
    {
        LuaHelper::PushNil();
        return 1;
    }
    int iIndex = LuaHelper::GetInt(1) - 1;
    if (iIndex >= 0 && iIndex < 1)
    {
        savedWhich = iIndex;
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex);
        if (pProfile->mIsDirty)
        {
            SaveGameManager::StartQueue();
            SaveGameManager::QueueSave(pProfile->GetTrueProfileName(), 1, pProfile, sizeof(PlayerProfile::tProfile));
            SaveGameManager::FinishQueue(SaveProfileDoneCallback);
        }
    }
    return 0;
}

void LoadMetagameDoneCallback()
{
    bool bSuccess = SaveGameManager::GetSuccess();
    sMetagameBufferSize = bSuccess ? sizeof(sMetagameBuffer) : 0;
    LuaHelper::CallGlobalProc("ifs_saveop_LoadMetagameDone", bSuccess);
}

int ScriptCB_StartLoadMetagame(lua_State* L)
{
    const unsigned short* pusName = (unsigned short const*)luaL_checklstring(LuaHelper::mState, 1, 0);
    SaveGameManager::StartQueue();
    SaveGameManager::QueueLoad(pusName, 2, sMetagameBuffer, sizeof(sMetagameBuffer));
    SaveGameManager::FinishQueue(LoadMetagameDoneCallback);
    PblUnicode::ustrlcpy(sMetagameFilename, pusName, sizeof(sMetagameFilename));
    return 0;
}

}

static void SaveMetagameDoneCallback()
{
    LuaHelper::CallGlobalProc("ifs_saveop_SaveMetagameDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartSaveMetagame(lua_State* L)
{
    const unsigned short* pusOld = (unsigned short const*)luaL_optlstring(LuaHelper::mState, 1, 0, 0);
    const unsigned short* pusName = (unsigned short const*)luaL_optlstring(LuaHelper::mState, 2, 0, 0);
    unsigned short ausFilename[128];
    if (pusName)
    {
        PblUnicode::ustrlcpy(ausFilename, pusName, 128);
    }
    else
    {
        PblUnicode::ustrlcpy(ausFilename, PlayerProfile::GetProfile(FLInputManager::Instance()->GetPrimaryPort())->mName, 128);
    }
    SaveFile::MakeMetagameFilename(ausFilename, ausFilename, 128);
    SaveGameManager::StartQueue();
    SaveGameManager::QueueSave(ausFilename, 2, sMetagameBuffer, sizeof(sMetagameBuffer));
    if (pusOld)
    {
        SaveGameManager::QueueDelete(pusOld, 2, true);
    }
    SaveGameManager::FinishQueue(SaveMetagameDoneCallback);
    return 0;
}

}

static void DeleteMetagameDoneCallback()
{
    LuaHelper::CallGlobalProc("ifs_saveop_DeleteMetagameDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartDeleteMetagame(lua_State* L)
{
    const unsigned short* pusName = (unsigned short const*)luaL_optlstring(LuaHelper::mState, 1, 0, 0);
    SaveGameManager::StartQueue();
    SaveGameManager::QueueDelete(pusName, 2, false);
    SaveGameManager::FinishQueue(DeleteMetagameDoneCallback);
    return 0;
}

int ScriptCB_IsCurrentMetagame(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, sMetagameFilename[0] != 0);
    return 1;
}

void LoadCampaignDoneCallback()
{
    bool bSuccess = SaveGameManager::GetSuccess();
    sCampaignBufferSize = bSuccess ? sizeof(sCampaignBuffer) : 0;
    LuaHelper::CallGlobalProc("ifs_saveop_LoadCampaignDone", bSuccess);
}

int ScriptCB_StartLoadCampaign(lua_State* L)
{
    const unsigned short* pusName = (unsigned short const*)luaL_checklstring(LuaHelper::mState, 1, 0);
    SaveGameManager::StartQueue();
    SaveGameManager::QueueLoad(pusName, 3, sCampaignBuffer, sizeof(sCampaignBuffer));
    SaveGameManager::FinishQueue(LoadCampaignDoneCallback);
    PblUnicode::ustrlcpy(sCampaignFilename, pusName, sizeof(sCampaignFilename));
    return 0;
}

}

static void SaveCampaignDoneCallback()
{
    LuaHelper::CallGlobalProc("ifs_saveop_SaveCampaignDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartSaveCampaign(lua_State* L)
{
    const unsigned short* pusOld = (unsigned short const*)luaL_optlstring(LuaHelper::mState, 1, 0, 0);
    const unsigned short* pusName = (unsigned short const*)luaL_optlstring(LuaHelper::mState, 2, 0, 0);
    unsigned short ausFilename[128];
    if (pusName)
    {
        PblUnicode::ustrlcpy(ausFilename, pusName, 128);
    }
    else
    {
        PblUnicode::ustrlcpy(ausFilename, PlayerProfile::GetProfile(FLInputManager::Instance()->GetPrimaryPort())->mName, 128);
    }
    SaveFile::MakeMetagameFilename(ausFilename, ausFilename, 128);
    SaveGameManager::StartQueue();
    SaveGameManager::QueueSave(ausFilename, 3, sCampaignBuffer, sizeof(sCampaignBuffer));
    if (pusOld)
    {
        SaveGameManager::QueueDelete(pusOld, 3, true);
    }
    SaveGameManager::FinishQueue(SaveCampaignDoneCallback);
    return 0;
}

}

static void DeleteCampaignDoneCallback()
{
    LuaHelper::CallGlobalProc("ifs_saveop_DeleteCampaignDone", SaveGameManager::GetSuccess());
}

namespace Lua_Callbacks
{

int ScriptCB_StartDeleteCampaign(lua_State* L)
{
    const unsigned short* pusName = (unsigned short const*)luaL_optlstring(LuaHelper::mState, 1, 0, 0);
    SaveGameManager::StartQueue();
    SaveGameManager::QueueDelete(pusName, 3, false);
    SaveGameManager::FinishQueue(DeleteCampaignDoneCallback);
    return 0;
}

int ScriptCB_IsCurrentCampaign(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, sCampaignFilename[0] != 0);
    return 1;
}

int ScriptCB_TrimLoginName(lua_State* L)
{
    char acName[100];
    char* pcName = acName;
    if (lua_gettop(LuaHelper::mState) == 1 && lua_isstring(LuaHelper::mState, 1))
    {
        const char* pcLogin = luaL_checklstring(LuaHelper::mState, 1, 0);
        strlcpy(acName, pcLogin, sizeof(acName));

        while (*pcName && isspace(*pcName))
        {
            ++pcName;
        }
        for (int i = (int)strlen(pcName) - 1; i >= 0 && isspace(pcName[i]); --i)
        {
            pcName[i] = 0;
        }

        if (strlen(pcName))
        {
            lua_pushstring(LuaHelper::mState, pcName);
            return 1;
        }
    }
    lua_pushboolean(LuaHelper::mState, false);
    return 1;
}

int ScriptCB_GetUniqueLoginName(lua_State* L)
{
    lua_gettop(LuaHelper::mState);
    const unsigned short* pusBase = RedLocalizeDB::Find(0x3802F15B  , false);
    if (!pusBase)
    {
        lua_pushstring(LuaHelper::mState, "");
        return 1;
    }

    PblUnicode::ustrncpy(Lua_Callbacks::sTempReturnString16, pusBase, 256);
    if (!SaveGameManager::InMemoryMode())
    {
        SaveGameManager::GetUniqueFilename(Lua_Callbacks::sTempReturnString16, 1, 1, 16);
        LuaHelper::PushString(Lua_Callbacks::sTempReturnString16);
        return 1;
    }

    unsigned int uiTry = 0;
    do
    {
        ++uiTry;
        PblUnicode::usnprintf(Lua_Callbacks::sTempReturnString16, 512, pusBase, uiTry);
        bool bUnique = true;
        for (int i = 0; i < PlayerProfile::GetNumMemoryProfiles(); ++i)
        {
            if (!PblUnicode::ustrcmp(PlayerProfile::GetProfile(i)->mName, Lua_Callbacks::sTempReturnString16))
            {
                bUnique = false;
                break;
            }
        }
        if (bUnique)
        {
            LuaHelper::PushString(Lua_Callbacks::sTempReturnString16);
            return 1;
        }
    } while (uiTry < 2);
    LuaHelper::PushString(Lua_Callbacks::sTempReturnString16);
    return 1;
}

int ScriptCB_IsUniqueLoginName(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState) != 1 || !lua_isstring(LuaHelper::mState, 1))
    {
        lua_pushnil(LuaHelper::mState);
        return 1;
    }

    const unsigned short* pusName = (unsigned short const*)luaL_checklstring(LuaHelper::mState, 1, 0);
    bool bUnique;
    if (!SaveGameManager::InMemoryMode())
    {
        bUnique = SaveGameManager::IsUniqueFilename(pusName, 1);
    }
    else
    {
        bUnique = true;
        for (int i = 0; i < PlayerProfile::GetNumMemoryProfiles(); ++i)
        {
            if (!PblUnicode::ustrcmp(PlayerProfile::GetProfile(i)->mName, pusName))
            {
                bUnique = false;
                break;
            }
        }
    }
    lua_pushboolean(LuaHelper::mState, bUnique);
    return 1;
}

int ScriptCB_MarkMemoryCard(lua_State* L)
{
    SaveGameManager::MarkMemoryCard();
    return 0;
}

int ScriptCB_CheckMemoryCardMark(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, SaveGameManager::CheckMemoryCardMark());
    return 1;
}

int ScriptCB_IsMemoryCardUnformatted(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, SaveGameManager::IsMemoryCardUnformatted());
    return 1;
}

int ScriptCB_IsMemoryCardInsertted(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, SaveGameManager::IsMemoryCardInsertted());
    return 1;
}

int ScriptCB_DoesProfileExistOnCard(lua_State* L)
{
    int iIndex = LuaHelper::GetInt(1) - 1;
    if (iIndex < 0 || iIndex >= 1)
    {
        return 0;
    }
    bool bExists = false;
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(iIndex);
    if (pProfile && !SaveGameManager::IsUniqueFilename(pProfile->mName, 1))
    {
        bExists = true;
    }
    LuaHelper::PushBool(bExists);
    return 1;
}

int ScriptCB_InMemoryProfileMode(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, SaveGameManager::InMemoryMode());
    return 1;
}

int ScriptCB_SetMemoryProfileMode(lua_State* L)
{
    SaveGameManager::SetMemoryMode(lua_toboolean(LuaHelper::mState, 1) != 0);
    return 0;
}

int ScriptCB_CheckIfOkToExitMemoryMode(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, SaveGameManager::CheckIfOkToExitMemoryMode());
    return 1;
}

}

static int SavegameSortCallback(const void* pA, const void* pB)
{
    const OneSavegame* pSaveA = (const OneSavegame*)pA;
    const OneSavegame* pSaveB = (const OneSavegame*)pB;
    if (pSaveA->mIsCurrent)
    {
        return -1;
    }
    if (pSaveB->mIsCurrent)
    {
        return 1;
    }
    return -PblUnicode::ustrcmp(pSaveA->mGamedate, pSaveB->mGamedate);
}

static void SortSavegames(OneSavegame* pSavegames, int iCount)
{
    qsort(pSavegames, iCount, sizeof(OneSavegame), SavegameSortCallback);
}

namespace Lua_Callbacks
{

int ScriptCB_GetSavedMetagameList(lua_State* L)
{
    R0SavegameArray r0Savegames;
    OneSavegame* aSavegames = r0Savegames.p;

    lua_gettop(LuaHelper::mState);
    lua_toboolean(LuaHelper::mState, 1);
    lua_newtable(LuaHelper::mState);

    SaveGameManager::ResetFileList();
    int iNumFiles = 0;
    while (SaveGameManager::GetNextFileName(2, 0))
    {
        ++iNumFiles;
    }

    if (iNumFiles >= 0x800)
    {
        unsigned short ausName[128];
        unsigned short ausDate[128];
        int iArg;
        const unsigned short* pusFile;
        SaveGameManager::ResetFileList();
        for (int iIndex = 1; (pusFile = SaveGameManager::GetNextFileName(2, &iArg)) != 0; ++iIndex)
        {
            lua_newtable(LuaHelper::mState);
            LuaHelper::TableWriteVal("filename", pusFile);
            SaveFile::SplitMetagameFilename(pusFile, ausName, ausDate, 0, 128, 0);
            LuaHelper::TableWriteVal("namestr", ausName);
            LuaHelper::TableWriteVal("datestr", ausDate);
            if (sMetagameFilename[0] && !PblUnicode::ustrcmp(sMetagameFilename, pusFile))
            {
                LuaHelper::TableWriteVal("isCurrent", true);
            }
            lua_rawseti(LuaHelper::mState, -2, iIndex);
        }
    }
    else
    {
        unsigned short ausName[128];
        unsigned short ausDate[128];
        int iArg;
        const unsigned short* pusFile;
        int iCount = 0;
        SaveGameManager::ResetFileList();
        while ((pusFile = SaveGameManager::GetNextFileName(2, &iArg)) != 0)
        {
            SaveFile::SplitMetagameFilename(pusFile, ausName, ausDate, 0, 128, 0);
            memcpy(aSavegames[iCount].mFilename, pusFile, sizeof(aSavegames[iCount].mFilename));
            memcpy(aSavegames[iCount].mGamename, ausName, sizeof(aSavegames[iCount].mGamename));
            memcpy(aSavegames[iCount].mGamedate, ausDate, sizeof(aSavegames[iCount].mGamedate));
            aSavegames[iCount].mIsCurrent = sCampaignFilename[0] && !PblUnicode::ustrcmp(sCampaignFilename, pusFile);
            ++iCount;
        }

        SortSavegames(aSavegames, iCount);
        for (int i = 0; i < iNumFiles; ++i)
        {
            lua_newtable(LuaHelper::mState);
            LuaHelper::TableWriteVal("filename", aSavegames[i].mFilename);
            LuaHelper::TableWriteVal("namestr", aSavegames[i].mGamename);
            LuaHelper::TableWriteVal("datestr", aSavegames[i].mGamedate);
            if (aSavegames[i].mIsCurrent)
            {
                LuaHelper::TableWriteVal("isCurrent", true);
            }
            lua_rawseti(LuaHelper::mState, -2, i + 1);
        }
    }

    DoPeriodicLuaGC(false);
    lua_pushnumber(LuaHelper::mState, 1024.0f);
    return 2;
}

int ScriptCB_GetSavedCampaignList(lua_State*)
{
    R0SavegameArray r0Savegames;
    OneSavegame* aSavegames = r0Savegames.p;

    lua_gettop(LuaHelper::mState);
    lua_toboolean(LuaHelper::mState, 1);
    lua_newtable(LuaHelper::mState);

    SaveGameManager::ResetFileList();
    int iNumFiles = 0;
    while (SaveGameManager::GetNextFileName(3, 0))
    {
        ++iNumFiles;
    }

    if (iNumFiles >= 0x800)
    {
        unsigned short ausDate[128];
        unsigned short ausName[128];
        int iArg;
        const unsigned short* pusFile;
        SaveGameManager::ResetFileList();
        for (int iIndex = 1; (pusFile = SaveGameManager::GetNextFileName(3, &iArg)) != 0; ++iIndex)
        {
            lua_newtable(LuaHelper::mState);
            LuaHelper::TableWriteVal("filename", pusFile);
            SaveFile::SplitMetagameFilename(pusFile, ausName, ausDate, 0, 128, 0);
            LuaHelper::TableWriteVal("namestr", ausName);
            LuaHelper::TableWriteVal("datestr", ausDate);
            if (sCampaignFilename[0] && !PblUnicode::ustrcmp(sCampaignFilename, pusFile))
            {
                LuaHelper::TableWriteVal("isCurrent", true);
            }
            lua_rawseti(LuaHelper::mState, -2, iIndex);
        }
    }
    else
    {
        unsigned short ausDate[128];
        unsigned short ausName[128];
        int iArg;
        const unsigned short* pusFile;
        int iCount = 0;
        SaveGameManager::ResetFileList();
        while ((pusFile = SaveGameManager::GetNextFileName(3, &iArg)) != 0)
        {
            SaveFile::SplitMetagameFilename(pusFile, ausName, ausDate, 0, 128, 0);
            memcpy(aSavegames[iCount].mFilename, pusFile, sizeof(aSavegames[iCount].mFilename));
            memcpy(aSavegames[iCount].mGamename, ausName, sizeof(aSavegames[iCount].mGamename));
            memcpy(aSavegames[iCount].mGamedate, ausDate, sizeof(aSavegames[iCount].mGamedate));
            aSavegames[iCount].mIsCurrent = sCampaignFilename[0] && !PblUnicode::ustrcmp(sCampaignFilename, pusFile);
            ++iCount;
        }

        SortSavegames(aSavegames, iCount);
        for (int i = 0; i < iNumFiles; ++i)
        {
            lua_newtable(LuaHelper::mState);
            LuaHelper::TableWriteVal("filename", aSavegames[i].mFilename);
            LuaHelper::TableWriteVal("namestr", aSavegames[i].mGamename);
            LuaHelper::TableWriteVal("datestr", aSavegames[i].mGamedate);
            if (aSavegames[i].mIsCurrent)
            {
                LuaHelper::TableWriteVal("isCurrent", true);
            }
            lua_rawseti(LuaHelper::mState, -2, i + 1);
        }
    }

    DoPeriodicLuaGC(false);
    lua_pushnumber(LuaHelper::mState, 1024.0f);
    return 2;
}

int ScriptCB_Logout(lua_State* L)
{
    unsigned int uiNumArgs = lua_gettop(LuaHelper::mState);
    if (uiNumArgs <= 1)
    {
        PlayerProfile::tProfile* pProfile = PlayerProfile::GetProfile(0);
        if (pProfile)
        {
            pProfile->UpdateProfCRC();
            pProfile->mIsDirty = false;
        }
        PlayerProfile::SetCurProfile((unsigned int)-1);
    }
    return 0;
}

int ScriptCB_IsMetagameStateSaved(lua_State* L)
{
    Stage2Log("R0OPT Q MetaSaved=%d", (int)(sMetagameBufferSize > 0));
    lua_pushboolean(LuaHelper::mState, sMetagameBufferSize > 0);
    return 1;
}

int ScriptCB_IsCampaignStateSaved(lua_State* L)
{
    Stage2Log("R0OPT Q CampaignSaved=%d", (int)(sCampaignBufferSize > 0));
    lua_pushboolean(LuaHelper::mState, sCampaignBufferSize > 0);
    return 1;
}

int ScriptCB_GetInTrainingMission(lua_State* L)
{
    if (lua_gettop(LuaHelper::mState))
    {
        return 0;
    }
    Stage2Log("R0OPT Q InTrainingMission=%d", (int)gInTrainingMission);
    lua_pushboolean(LuaHelper::mState, gInTrainingMission);
    return 1;
}

int ScriptCB_IsMissionSetupSaved(lua_State* L)
{
    lua_pushboolean(LuaHelper::mState, sMissionBufferSize > 0);
    return 1;
}

int ScriptCB_StartNewMetagame(lua_State*)
{
    memset(sMetagameFilename, 0, sizeof(sMetagameFilename));
    return 0;
}

int ScriptCB_DoesMetagameExistOnCard(lua_State*)
{
    if (!lua_isstring(LuaHelper::mState, 1))
    {
        lua_pushnil(LuaHelper::mState);
        return 1;
    }
    const unsigned short* pusName = reinterpret_cast<const unsigned short*>(luaL_checklstring(LuaHelper::mState, 1, 0));
    bool bExists = !SaveGameManager::IsUniqueFilename(pusName, 2);
    lua_pushboolean(LuaHelper::mState, bExists);
    return 1;
}

int ScriptCB_StartNewCampaign(lua_State*)
{
    memset(sCampaignFilename, 0, sizeof(sCampaignFilename));
    return 0;
}

int ScriptCB_DoesCampaignExistOnCard(lua_State*)
{
    if (!lua_isstring(LuaHelper::mState, 1))
    {
        lua_pushnil(LuaHelper::mState);
        return 1;
    }
    const unsigned short* pusName = reinterpret_cast<const unsigned short*>(luaL_checklstring(LuaHelper::mState, 1, 0));
    bool bExists = !SaveGameManager::IsUniqueFilename(pusName, 3);
    lua_pushboolean(LuaHelper::mState, bExists);
    return 1;
}

int ScriptCB_SaveMetagameState(lua_State* L)
{
    sMetagameBufferSize = Lua_Callbacks::SaveLuaItems(L, sMetagameBuffer, sizeof(sMetagameBuffer));
    return 0;
}

int ScriptCB_LoadMetagameState(lua_State* L)
{
    return Lua_Callbacks::LoadLuaItems(L, sMetagameBuffer, sMetagameBufferSize);
}

int ScriptCB_ClearMetagameState(lua_State*)
{
    sMetagameBufferSize = 0;
    return 0;
}

int ScriptCB_SaveCampaignState(lua_State* L)
{
    sCampaignBufferSize = Lua_Callbacks::SaveLuaItems(L, sCampaignBuffer, sizeof(sCampaignBuffer));
    return 0;
}

int ScriptCB_LoadCampaignState(lua_State* L)
{
    return Lua_Callbacks::LoadLuaItems(L, sCampaignBuffer, sCampaignBufferSize);
}

int ScriptCB_ClearCampaignState(lua_State*)
{
    sCampaignBufferSize = 0;
    return 0;
}

int ScriptCB_SetInTrainingMission(lua_State*)
{
    if (lua_gettop(LuaHelper::mState) == 1)
    {
        gInTrainingMission = lua_toboolean(LuaHelper::mState, 1) != 0;
        Stage2Log("R0OPT S InTrainingMission=%d", (int)gInTrainingMission);
    }
    return 0;
}

int ScriptCB_SaveMissionSetup(lua_State* L)
{
    sMissionBufferSize = Lua_Callbacks::SaveLuaItems(L, sMissionBuffer, sizeof(sMissionBuffer));
    return 0;
}

int ScriptCB_LoadMissionSetup(lua_State* L)
{
    return Lua_Callbacks::LoadLuaItems(L, sMissionBuffer, sMissionBufferSize);
}

int ScriptCB_ClearMissionSetup(lua_State*)
{
    sMissionBufferSize = 0;
    return 0;
}

static int FindLuaGlobal(void const* pValue)
{
    lua_pushnil(LuaHelper::mState);
    while (lua_next(LuaHelper::mState, LUA_GLOBALSINDEX))
    {
        if (lua_topointer(LuaHelper::mState, -1) == pValue)
        {
            lua_settop(LuaHelper::mState, -2);
            return 1;
        }
        lua_settop(LuaHelper::mState, -2);
    }
    return 0;
}

static const CallbackEntryT sLoadSaveCallbacks[64] =
{
    { "ScriptCB_IsCurProfileDirty", ScriptCB_IsCurProfileDirty },
    { "ScriptCB_IsProfileDirty", ScriptCB_IsProfileDirty },
    { "ScriptCB_SetProfileNotDirty", ScriptCB_SetProfileNotDirty },
    { "ScriptCB_LoadSavePopupResult", ScriptCB_LoadSavePopupResult },
    { "ScriptCB_DoInitialMemcardCheck", ScriptCB_DoInitialMemcardCheck },
    { "ScriptCB_StartInitialMemcardCheck", ScriptCB_StartInitialMemcardCheck },
    { "ScriptCB_StartPreOp", ScriptCB_StartPreOp },
    { "ScriptCB_StartLoadProfile", ScriptCB_StartLoadProfile },
    { "ScriptCB_MakeFakeProfiles", ScriptCB_MakeFakeProfiles },
    { "ScriptCB_SetProfileAsDefault", ScriptCB_SetProfileAsDefault },
    { "ScriptCB_RestoreDefaultProfile", ScriptCB_RestoreDefaultProfile },
    { "ScriptCB_MarkCurrentProfile", ScriptCB_MarkCurrentProfile },
    { "ScriptCB_ReloadMarkedProfile", ScriptCB_ReloadMarkedProfile },
    { "ScriptCB_HasProfileChanged", ScriptCB_HasProfileChanged },
    { "ScriptCB_StartDeleteProfile", ScriptCB_StartDeleteProfile },
    { "ScriptCB_StartSaveProfile", ScriptCB_StartSaveProfile },
    { "ScriptCB_StartLoadMetagame", ScriptCB_StartLoadMetagame },
    { "ScriptCB_StartSaveMetagame", ScriptCB_StartSaveMetagame },
    { "ScriptCB_IsCurrentMetagame", ScriptCB_IsCurrentMetagame },
    { "ScriptCB_StartDeleteMetagame", ScriptCB_StartDeleteMetagame },
    { "ScriptCB_StartLoadCampaign", ScriptCB_StartLoadCampaign },
    { "ScriptCB_StartSaveCampaign", ScriptCB_StartSaveCampaign },
    { "ScriptCB_IsCurrentCampaign", ScriptCB_IsCurrentCampaign },
    { "ScriptCB_StartDeleteCampaign", ScriptCB_StartDeleteCampaign },
    { "ScriptCB_MarkMemoryCard", ScriptCB_MarkMemoryCard },
    { "ScriptCB_CheckMemoryCardMark", ScriptCB_CheckMemoryCardMark },
    { "ScriptCB_IsMemoryCardUnformatted", ScriptCB_IsMemoryCardUnformatted },
    { "ScriptCB_IsMemoryCardInsertted", ScriptCB_IsMemoryCardInsertted },
    { "ScriptCB_DoesProfileExistOnCard", ScriptCB_DoesProfileExistOnCard },
    { "ScriptCB_InMemoryProfileMode", ScriptCB_InMemoryProfileMode },
    { "ScriptCB_SetMemoryProfileMode", ScriptCB_SetMemoryProfileMode },
    { "ScriptCB_CheckIfOkToExitMemoryMode", ScriptCB_CheckIfOkToExitMemoryMode },
    { "ScriptCB_GetLoginList", ScriptCB_GetLoginList },
    { "ScriptCB_AddProfile", ScriptCB_AddProfile },
    { "ScriptCB_SwapActiveProfileSlots", ScriptCB_SwapActiveProfileSlots },
    { "ScriptCB_IsPlayerLoggedIn", ScriptCB_IsPlayerLoggedIn },
    { "ScriptCB_GetCurrentProfileNetName", ScriptCB_GetCurrentProfileNetName },
    { "ScriptCB_GetCurrentProfileName", ScriptCB_GetCurrentProfileName },
    { "ScriptCB_GetProfileName", ScriptCB_GetProfileName },
    { "ScriptCB_GetCurrentPCTitleVersion", ScriptCB_GetCurrentPCTitleVersion },
    { "ScriptCB_Logout", ScriptCB_Logout },
    { "ScriptCB_TrimLoginName", ScriptCB_TrimLoginName },
    { "ScriptCB_GetUniqueLoginName", ScriptCB_GetUniqueLoginName },
    { "ScriptCB_IsUniqueLoginName", ScriptCB_IsUniqueLoginName },
    { "ScriptCB_SaveMetagameState", ScriptCB_SaveMetagameState },
    { "ScriptCB_LoadMetagameState", ScriptCB_LoadMetagameState },
    { "ScriptCB_ClearMetagameState", ScriptCB_ClearMetagameState },
    { "ScriptCB_IsMetagameStateSaved", ScriptCB_IsMetagameStateSaved },
    { "ScriptCB_SaveCampaignState", ScriptCB_SaveCampaignState },
    { "ScriptCB_LoadCampaignState", ScriptCB_LoadCampaignState },
    { "ScriptCB_ClearCampaignState", ScriptCB_ClearCampaignState },
    { "ScriptCB_IsCampaignStateSaved", ScriptCB_IsCampaignStateSaved },
    { "ScriptCB_SetInTrainingMission", ScriptCB_SetInTrainingMission },
    { "ScriptCB_GetInTrainingMission", ScriptCB_GetInTrainingMission },
    { "ScriptCB_SaveMissionSetup", ScriptCB_SaveMissionSetup },
    { "ScriptCB_LoadMissionSetup", ScriptCB_LoadMissionSetup },
    { "ScriptCB_ClearMissionSetup", ScriptCB_ClearMissionSetup },
    { "ScriptCB_IsMissionSetupSaved", ScriptCB_IsMissionSetupSaved },
    { "ScriptCB_GetSavedMetagameList", ScriptCB_GetSavedMetagameList },
    { "ScriptCB_StartNewMetagame", ScriptCB_StartNewMetagame },
    { "ScriptCB_DoesMetagameExistOnCard", ScriptCB_DoesMetagameExistOnCard },
    { "ScriptCB_GetSavedCampaignList", ScriptCB_GetSavedCampaignList },
    { "ScriptCB_StartNewCampaign", ScriptCB_StartNewCampaign },
    { "ScriptCB_DoesCampaignExistOnCard", ScriptCB_DoesCampaignExistOnCard },
};

void InitLoadSave()
{
    for (unsigned int i = 0; i < 64; ++i)
    {
        LuaHelper::Register(sLoadSaveCallbacks[i].pcName, sLoadSaveCallbacks[i].pfnCallback, 0);
    }
}

}

void SaveFile::TimeToString(unsigned short* pusDest, int iYear, int iMonth, int iDay,
                       int iHour, int iMinute, int iSecond, unsigned int uiOutLen)
{
    const unsigned int uStamp = iSecond + 60 * (iMinute + 60 *
        (iHour + 24 * (iDay % 32 + 32 *
        (iMonth + 13 * (iYear + iMonth / -13 - 100 * (iYear / 100))) - iHour / 24)
        - iMinute / 60) - iSecond / 60);
    char acStamp[12];
    _snprintf(acStamp, 9, "%08x", uStamp);
    PblUnicode::ustrncnv(pusDest, acStamp, uiOutLen);
}

namespace Lua_Callbacks
{

static int WriteLuaItem(unsigned char* pOut, int iIndex, int iDepth, bool bArg)
{
    (void)bArg;
    lua_pushvalue(LuaHelper::mState, iIndex);
    const int iType = lua_type(LuaHelper::mState, -1);
    *pOut = (unsigned char)iType;
    unsigned char* pWrite = pOut + 1;
    switch (iType)
    {
    case LUA_TBOOLEAN:
        *pWrite++ = lua_toboolean(LuaHelper::mState, -1) != 0;
        break;
    case LUA_TLIGHTUSERDATA:
    {
        void const* pValue = lua_topointer(LuaHelper::mState, -1);
        memcpy(pWrite, &pValue, sizeof(pValue));
        pWrite += sizeof(pValue);
        break;
    }
    case LUA_TNUMBER:
    {
        float fValue = (float)luaL_checknumber(LuaHelper::mState, -1);
        memcpy(pWrite, &fValue, sizeof(fValue));
        pWrite += sizeof(fValue);
        break;
    }
    case LUA_TSTRING:
    {
        const char* pcValue = luaL_checklstring(LuaHelper::mState, -1, 0);
        const unsigned int uLength = strlen(pcValue) + 1;
        memcpy(pWrite, pcValue, uLength);
        pWrite += uLength;
        break;
    }
    case LUA_TTABLE:
        lua_pushnil(LuaHelper::mState);
        while (lua_next(LuaHelper::mState, -2))
        {
            pWrite += WriteLuaItem(pWrite, -2, iDepth + 1, false);
            pWrite += WriteLuaItem(pWrite, -1, iDepth + 1, false);
            lua_settop(LuaHelper::mState, -2);
        }
        *pWrite++ = 0;
        break;
    case LUA_TFUNCTION:
    {
        void const* pValue = lua_topointer(LuaHelper::mState, -1);
        if (Lua_Callbacks::FindLuaGlobal(pValue))
        {
            const char* pcName = luaL_checklstring(LuaHelper::mState, -1, 0);
            const unsigned int uLength = strlen(pcName) + 1;
            memcpy(pWrite, pcName, uLength);
            pWrite += uLength;
            lua_settop(LuaHelper::mState, -2);
        }
        else
        {
            *pWrite++ = 0;
        }
        break;
    }
    default:
        break;
    }
    lua_settop(LuaHelper::mState, -2);
    return (int)(pWrite - pOut);
}
}

namespace Lua_Callbacks
{

static int ReadLuaItem(unsigned char* pData, int iDepth, bool bArg)
{
    (void)bArg;
    unsigned char* pRead = pData + 1;
    switch (*pData)
    {
    case LUA_TNONE:
        break;
    case LUA_TBOOLEAN:
    {
        bool bValue = *pRead++ != 0;
        lua_pushboolean(LuaHelper::mState, bValue);
        break;
    }
    case LUA_TLIGHTUSERDATA:
    {
        void* pValue;
        memcpy(&pValue, pRead, sizeof(pValue));
        pRead += sizeof(pValue);
        lua_pushlightuserdata(LuaHelper::mState, pValue);
        break;
    }
    case LUA_TNUMBER:
    {
        float fValue;
        memcpy(&fValue, pRead, sizeof(fValue));
        pRead += sizeof(fValue);
        lua_pushnumber(LuaHelper::mState, fValue);
        break;
    }
    case LUA_TSTRING:
    {
        const char* pcValue = reinterpret_cast<const char*>(pRead);
        const unsigned int uSize = strlen(pcValue) + 1;
        pRead += uSize;
        lua_pushlstring(LuaHelper::mState, pcValue, uSize - 1);
        break;
    }
    case LUA_TTABLE:
        lua_newtable(LuaHelper::mState);
        while (*pRead)
        {
            pRead += ReadLuaItem(pRead, iDepth + 1, false);
            pRead += ReadLuaItem(pRead, iDepth + 1, false);
            lua_rawset(LuaHelper::mState, -3);
        }
        ++pRead;
        break;
    case LUA_TFUNCTION:
    {
        const char* pcName = reinterpret_cast<const char*>(pRead);
        pRead += strlen(pcName) + 1;
        LuaHelper::GetGlobal(pcName);
        break;
    }
    case LUA_TUSERDATA:
    case LUA_TTHREAD:
        lua_pushnil(LuaHelper::mState);
        break;
    default:
        lua_pushnil(LuaHelper::mState);
        break;
    }
    return (int)(pRead - pData);
}
}

static void* __cdecl _zlibAlloc(void*, unsigned int uCount, unsigned int uSize)
{
    const unsigned int uBytes = uCount * uSize;
    void* pResult = RedAllocFromHeap(__RedCurrHeap, uBytes, 0);
    if (pResult)
    {
        memset(pResult, 0, uBytes);
    }
    return pResult;
}

static void __cdecl _zlibFree(void*, void* pBlock)
{
    RedFreeToHeap(__RedCurrHeap, pBlock, 0);
}

static unsigned int _zlibcompress(unsigned char* pDest, int iCapacity, unsigned char* pSource, int iSize)
{
    z_stream stream;
    stream.zalloc = _zlibAlloc;
    stream.zfree = _zlibFree;
    stream.opaque = 0;
    int ret = deflateInit(&stream, 9);
    if (ret != Z_OK)
    {
        return 0;
    }
    stream.next_in = pSource;
    stream.avail_in = iSize;
    stream.total_in = 0;
    stream.next_out = pDest;
    stream.avail_out = iCapacity;
    stream.total_out = 0;
    deflate(&stream, Z_FINISH);
    deflateEnd(&stream);
    return stream.total_out;
}

static unsigned int _zlibuncompress(unsigned char* pDest, int iCapacity, unsigned char* pSource, int iSize)
{
    z_stream stream;
    stream.zalloc = _zlibAlloc;
    stream.zfree = _zlibFree;
    stream.opaque = 0;
    int ret = inflateInit_(&stream, ZLIB_VERSION, sizeof(stream));
    if (ret != Z_OK)
    {
        return 0;
    }
    stream.next_in = pSource;
    stream.avail_in = iSize;
    stream.total_in = 0;
    stream.next_out = pDest;
    stream.avail_out = iCapacity;
    stream.total_out = 0;
    inflate(&stream, Z_FINISH);
    inflateEnd(&stream);
    return stream.total_out;
}

namespace Lua_Callbacks
{

static unsigned int SaveLuaItems(lua_State* L, unsigned char* pBuffer, unsigned int iCapacity)
{
    (void)L;
    unsigned char aSerialized[0x10000];
    const int iNumArgs = lua_gettop(LuaHelper::mState);
    if (iNumArgs <= 0)
    {
        return 0;
    }
    aSerialized[0] = (unsigned char)iNumArgs;
    int iWritten = 1;
    for (int i = 1; i <= iNumArgs; ++i)
    {
        iWritten += Lua_Callbacks::WriteLuaItem(aSerialized + iWritten, i, 0, false);
    }
    return _zlibcompress(pBuffer, iCapacity, aSerialized, iWritten);
}
}

namespace Lua_Callbacks
{

static int LoadLuaItems(lua_State* L, unsigned char* pBuffer, unsigned int iSize)
{
    (void)L;
    if (!iSize)
    {
        return 0;
    }
    unsigned char aSerialized[0x10000];
    _zlibuncompress(aSerialized, 0x10000, pBuffer, iSize);
    const int uCount = aSerialized[0];
    unsigned int uRead = 1;
    for (int i = 1; i <= uCount; ++i)
    {
        uRead += Lua_Callbacks::ReadLuaItem(aSerialized + uRead, 0, false);
    }
    return uCount;
}
}

namespace Lua_Callbacks
{

void __fastcall GetMissionWorld(char* pcWorld, int)
{
    Lua_Callbacks::ScriptCB_LoadMissionSetup(LuaHelper::mState);
    *pcWorld = 0;
    LuaHelper::TableReadVal("world", pcWorld, 4, true);
    lua_settop(LuaHelper::mState, -2);
}
}

namespace Lua_Callbacks
{

bool IsMetaGameStateSaved()
{
    return sMetagameBufferSize > 0;
}
}

bool gInTrainingMission;

namespace Lua_Callbacks
{

bool IsTrainingMission()
{
    return gInTrainingMission;
}
}
