
#ifndef SWBF2_HEADLESS
#include <psp2/ime_dialog.h>
#include <psp2/sysmodule.h>
#endif

struct IfProfileState
{
    std::vector<std::string> names;
    int current = -1;
    bool loaded = false;
    int preOps = 0, loadOps = 0, saveOps = 0, deleteOps = 0;
    int imeCalls = 0, imeTyped = 0;
};
static IfProfileState g_ifProfile;
static const char* const IF_PROFILE_PATH = "ux0:data/swbf2/profiles.txt";

static std::string IfProfileTrim(const std::string& in)
{
    size_t a = 0, b = in.size();
    while (a < b && isspace((unsigned char)in[a])) ++a;
    while (b > a && isspace((unsigned char)in[b - 1])) --b;
    return in.substr(a, b - a);
}

static void IfProfileLoadList()
{
    if (g_ifProfile.loaded) return;
    g_ifProfile.loaded = true;
    FILE* f = fopen(IF_PROFILE_PATH, "r");
    if (f == nullptr)
    {
        IfUiLog("PROFILE1 list: %s absent - no profile (the shell's create mode)", IF_PROFILE_PATH);
        return;
    }
    char line[128];
    while (fgets(line, sizeof line, f) != nullptr)
    {
        const std::string n = IfProfileTrim(line);
        if (!n.empty()) g_ifProfile.names.push_back(n);
    }
    fclose(f);
    std::string all;
    for (size_t i = 0; i < g_ifProfile.names.size(); ++i) { if (i) all += ", "; all += "\"" + g_ifProfile.names[i] + "\""; }
    IfUiLog("PROFILE1 list: %u profile(s) from %s%s%s", (unsigned)g_ifProfile.names.size(), IF_PROFILE_PATH,
            g_ifProfile.names.empty() ? "" : ": ", all.c_str());
}

static void IfProfileStoreList()
{
    FILE* f = fopen(IF_PROFILE_PATH, "w");
    if (f == nullptr) { IfUiLog("PROFILE1 store: %s could not be written", IF_PROFILE_PATH); return; }
    for (size_t i = 0; i < g_ifProfile.names.size(); ++i) fprintf(f, "%s\n", g_ifProfile.names[i].c_str());
    fclose(f);
    IfUiLog("PROFILE1 store: %u profile(s) -> %s", (unsigned)g_ifProfile.names.size(), IF_PROFILE_PATH);
}

static int IfProfileIndexOf(const std::string& name)
{
    for (size_t i = 0; i < g_ifProfile.names.size(); ++i) if (g_ifProfile.names[i] == name) return (int)i;
    return -1;
}

static std::string IfProfileDefaultName()
{
    std::string tmpl = IfUiLocString("ifs.Profile.nametemplate");
    if (tmpl.empty()) tmpl = "Player %d";

    for (int n = 1; n <= 999; ++n)
    {
        char buf[128];
        snprintf(buf, sizeof buf, tmpl.c_str(), n);
        if (IfProfileIndexOf(buf) < 0) return buf;
    }
    return "Player";
}

static const std::string* IfProfileCurrent()
{
    if (g_ifProfile.current < 0 || (size_t)g_ifProfile.current >= g_ifProfile.names.size()) return nullptr;
    return &g_ifProfile.names[(size_t)g_ifProfile.current];
}

static void IfProfileStateLine()
{
    IfProfileLoadList();
    std::string all;
    for (size_t i = 0; i < g_ifProfile.names.size(); ++i)
    { if (i) all += ", "; all += "\"" + g_ifProfile.names[i] + "\""; }
    IfUiLog("PROFILE1 state: %u profile(s) [%s], current index %d \"%s\", saveops pre=%d load=%d save=%d delete=%d, "
            "ime calls=%d typed=%d, list file %s",
            (unsigned)g_ifProfile.names.size(), all.c_str(), g_ifProfile.current,
            IfProfileCurrent() ? IfProfileCurrent()->c_str() : "", g_ifProfile.preOps, g_ifProfile.loadOps,
            g_ifProfile.saveOps, g_ifProfile.deleteOps, g_ifProfile.imeCalls, g_ifProfile.imeTyped, IF_PROFILE_PATH);
}

static int IfProfileLuaGetLoginList(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    if (!lua_isstring(L, 1)) return 0;
    IfProfileLoadList();
    const char* table = lua_tostring(L, 1);
    lua_newtable(L);
    for (size_t i = 0; i < g_ifProfile.names.size(); ++i)
    {
        lua_newtable(L);
        lua_pushstring(L, "showstr"); lua_pushstring(L, g_ifProfile.names[i].c_str()); lua_settable(L, -3);
        lua_pushstring(L, "memslot"); lua_pushnumber(L, 0); lua_settable(L, -3);
        lua_rawseti(L, -2, (int)i + 1);
    }
    lua_setglobal(L, table);
    IfUiLog("PROFILE1 GetLoginList(\"%s\"): %u row(s)", table, (unsigned)g_ifProfile.names.size());
    lua_pushnumber(L, 1024);
    return 1;
}

static int IfProfileLuaAddProfile(lua_State* L)
{
    if (g_ifProfileOldDbg) { lua_pushnil(L); return 1; }
    IfProfileLoadList();
    if (!lua_isstring(L, 1)) { lua_pushnil(L); return 1; }
    std::string name = IfProfileTrim(lua_tostring(L, 1));
    if (name.empty() || IfProfileIndexOf(name) >= 0) { lua_pushnil(L); return 1; }
    g_ifProfile.names.push_back(name);
    g_ifProfile.current = (int)g_ifProfile.names.size() - 1;
    IfProfileStoreList();
    IfUiLog("PROFILE1 create: \"%s\" (list %u, current index %d)", name.c_str(),
            (unsigned)g_ifProfile.names.size(), g_ifProfile.current);
    lua_pushnumber(L, 1.0);
    return 1;
}

static int IfProfileLuaIsUnique(lua_State* L)
{
    if (g_ifProfileOldDbg) { lua_pushnil(L); return 1; }
    if (lua_gettop(L) != 1 || !lua_isstring(L, 1)) { lua_pushnil(L); return 1; }
    IfProfileLoadList();
    const std::string name = IfProfileTrim(lua_tostring(L, 1));
    const bool unique = !name.empty() && IfProfileIndexOf(name) < 0;
    IfUiLog("PROFILE1 IsUniqueLoginName(\"%s\") = %s", name.c_str(), unique ? "true" : "false");
    lua_pushboolean(L, unique);
    return 1;
}

static int IfProfileLuaUniqueName(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    IfProfileLoadList();
    const std::string n = IfProfileDefaultName();
    lua_pushstring(L, n.c_str());
    return 1;
}

static int IfProfileLuaTrim(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    if (lua_gettop(L) == 1 && lua_isstring(L, 1))
    {
        const std::string n = IfProfileTrim(lua_tostring(L, 1));
        if (!n.empty()) { lua_pushstring(L, n.c_str()); return 1; }
    }
    lua_pushboolean(L, false);
    return 1;
}

static int IfProfileLuaLoggedIn(lua_State* L)
{
    if (g_ifProfileOldDbg) { lua_pushnil(L); return 1; }
    if (IfProfileCurrent() == nullptr) { lua_pushnil(L); return 1; }
    lua_pushnumber(L, (lua_Number)(g_ifProfile.current + 1));
    return 1;
}

static int IfProfileLuaCurrentName(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    const std::string* cur = IfProfileCurrent();
    lua_pushstring(L, cur != nullptr ? cur->c_str() : "");
    return 1;
}

static int IfProfileLuaProfileName(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    IfProfileLoadList();
    int idx = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) - 1 : -1;
    if (idx < 0 || idx >= 1) return 0;
    if (g_ifProfile.names.empty()) { lua_pushnil(L); return 1; }
    lua_pushstring(L, g_ifProfile.names[0].c_str());
    return 1;
}

static int IfProfileLuaLogout(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    if (lua_gettop(L) <= 1)
    {
        IfUiLog("PROFILE1 logout: current was \"%s\"", IfProfileCurrent() ? IfProfileCurrent()->c_str() : "");
        g_ifProfile.current = -1;
    }
    return 0;
}

static int IfProfileLuaNoCmdline(lua_State* L) { lua_pushnil(L); lua_pushnil(L); lua_pushnil(L); return 3; }

static int IfProfileLuaMixConfig(lua_State* L) { lua_pushnumber(L, 0); return 1; }
static int IfProfileLuaMixChanged(lua_State* L) { lua_pushboolean(L, false); return 1; }
static int IfProfileLuaEffects(lua_State* L) { lua_pushboolean(L, true); return 1; }

static int IfProfileLuaNotDirty(lua_State* L) { lua_pushboolean(L, false); return 1; }
static int IfProfileLuaNotOnCard(lua_State* L) { lua_pushboolean(L, false); return 1; }
static int IfProfileLuaYes(lua_State* L) { lua_pushboolean(L, true); return 1; }
static int IfProfileLuaNo(lua_State* L) { lua_pushboolean(L, false); return 1; }
static int IfProfileLuaNoop(lua_State*) { return 0; }

static void IfProfileOpDone(const char* global) { IfUiCallGlobalBool(global, true); }

static int IfProfileLuaStartPreOp(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    ++g_ifProfile.preOps;
    IfUiLog("PROFILE1 saveop: PreOp #%d -> ifs_saveop_PreOpDone(true)", g_ifProfile.preOps);
    IfProfileOpDone("ifs_saveop_PreOpDone");
    return 0;
}

static int IfProfileLuaStartMemcardCheck(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    IfUiLog("PROFILE1 saveop: InitialMemcardCheck -> ifs_saveop_InitialMemcardCheckDone(true)");
    IfProfileOpDone("ifs_saveop_InitialMemcardCheckDone");
    return 0;
}

static int IfProfileLuaStartLoadProfile(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    IfProfileLoadList();
    ++g_ifProfile.loadOps;
    if (lua_isstring(L, 1))
    {
        const std::string name = IfProfileTrim(lua_tostring(L, 1));
        const int idx = IfProfileIndexOf(name);
        if (idx >= 0) g_ifProfile.current = idx;
        IfUiLog("PROFILE1 saveop: LoadProfile \"%s\" -> index %d (current \"%s\")", name.c_str(), g_ifProfile.current,
                IfProfileCurrent() ? IfProfileCurrent()->c_str() : "");
    }
    else IfUiLog("PROFILE1 saveop: LoadProfile(nil) -> current \"%s\"",
                 IfProfileCurrent() ? IfProfileCurrent()->c_str() : "");
    IfProfileOpDone("ifs_saveop_LoadProfileDone");
    return 0;
}

static int IfProfileLuaStartSaveProfile(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    IfProfileLoadList();
    ++g_ifProfile.saveOps;
    const std::string* cur = IfProfileCurrent();
    if (cur == nullptr && lua_isnumber(L, 1) && (int)lua_tonumber(L, 1) == 1 && !g_ifProfile.names.empty())
        g_ifProfile.current = 0;
    IfProfileStoreList();
    IfUiLog("PROFILE1 saveop: SaveProfile #%d \"%s\" -> ifs_saveop_SaveProfileDone(true)", g_ifProfile.saveOps,
            IfProfileCurrent() ? IfProfileCurrent()->c_str() : "");
    IfProfileOpDone("ifs_saveop_SaveProfileDone");
    return 0;
}

static int IfProfileLuaStartDeleteProfile(lua_State* L)
{
    if (g_ifProfileOldDbg) return 0;
    IfProfileLoadList();
    ++g_ifProfile.deleteOps;
    if (lua_isstring(L, 1))
    {
        const std::string name = IfProfileTrim(lua_tostring(L, 1));
        const int idx = IfProfileIndexOf(name);
        if (idx >= 0)
        {
            g_ifProfile.names.erase(g_ifProfile.names.begin() + idx);
            if (g_ifProfile.current == idx) g_ifProfile.current = -1;
            else if (g_ifProfile.current > idx) --g_ifProfile.current;
            IfProfileStoreList();
            IfUiLog("PROFILE1 delete: \"%s\" (list %u left)", name.c_str(), (unsigned)g_ifProfile.names.size());
        }
        else IfUiLog("PROFILE1 delete: \"%s\" is not in the list", name.c_str());
    }
    IfProfileOpDone("ifs_saveop_DeleteProfileDone");
    return 0;
}

static void IfProfileSetScopeField(const char* field, const char* value)
{
    if (g_iface0L == nullptr || g_ifUiScope.empty()) return;
    lua_getglobal(g_iface0L, g_ifUiScope.c_str());
    if (!lua_istable(g_iface0L, -1)) { lua_pop(g_iface0L, 1); return; }
    lua_pushstring(g_iface0L, field);
    lua_pushstring(g_iface0L, value);
    lua_settable(g_iface0L, -3);
    lua_pop(g_iface0L, 1);
}

static bool IfProfileEditboxFocused()
{
    if (g_iface0L == nullptr) return false;
    lua_getglobal(g_iface0L, "gCurEditbox");
    const bool isTable = lua_istable(g_iface0L, -1);
    lua_pop(g_iface0L, 1);
    return isTable;
}

static void IfProfilePutEditboxText(const std::string& text)
{
    if (g_iface0L == nullptr) return;
    lua_getglobal(g_iface0L, "IFEditbox_fnSetString");
    if (!lua_isfunction(g_iface0L, -1)) { lua_pop(g_iface0L, 1); IfUiLog("PROFILE1 ime: IFEditbox_fnSetString missing"); return; }
    lua_getglobal(g_iface0L, "gCurEditbox");
    lua_pushstring(g_iface0L, text.c_str());
    const int rc = lua_pcall(g_iface0L, 2, 0, 0);
    if (rc != 0)
    {
        IfUiLog("PROFILE1 ime: IFEditbox_fnSetString error: %s",
                lua_isstring(g_iface0L, -1) ? lua_tostring(g_iface0L, -1) : "(no message)");
        lua_pop(g_iface0L, 1);
    }
}

#if defined(SWBF2_HEADLESS)
static bool IfProfileImePrompt(const std::string&, std::string&) { return false; }
#else
static bool IfProfileImePrompt(const std::string& initial, std::string& out)
{
    static bool s_moduleTried = false;
    static bool s_moduleOk = false;
    if (!s_moduleTried) { s_moduleTried = true; s_moduleOk = sceSysmoduleLoadModule(SCE_SYSMODULE_IME) >= 0; }
    if (!s_moduleOk) { IfUiLog("PROFILE1 ime: SCE_SYSMODULE_IME did not load - the box's default name is used"); return false; }

    static SceWChar16 title[32];
    const char* t = "Profile name";
    size_t ti = 0;
    for (; t[ti] != 0 && ti < 31; ++ti) title[ti] = (SceWChar16)(unsigned char)t[ti];
    title[ti] = 0;

    static SceWChar16 buffer[64];
    size_t bi = 0;
    for (; bi < initial.size() && bi < 63; ++bi) buffer[bi] = (SceWChar16)(unsigned char)initial[bi];
    for (; bi < 64; ++bi) buffer[bi] = 0;

    SceImeDialogParam param;
    sceImeDialogParamInit(&param);
    param.supportedLanguages = SCE_IME_LANGUAGE_ENGLISH;
    param.languagesForced = SCE_TRUE;
    param.type = SCE_IME_TYPE_BASIC_LATIN;
    param.dialogMode = SCE_IME_DIALOG_DIALOG_MODE_WITH_CANCEL;
    param.title = title;
    param.maxTextLength = 15;
    param.initialText = buffer;
    param.inputTextBuffer = buffer;
    param.enterLabel = 0;
    const int rc = sceImeDialogInit(&param);
    ++g_ifProfile.imeCalls;
    if (rc < 0)
    {
        IfUiLog("PROFILE1 ime: sceImeDialogInit failed 0x%08x - the box's default name is used", (unsigned)rc);
        return false;
    }
    const uint64_t start = PerfRealUs();
    for (;;)
    {
        const SceCommonDialogStatus st = sceImeDialogGetStatus();
        if (st == SCE_COMMON_DIALOG_STATUS_FINISHED) break;
        if (st < 0) { IfUiLog("PROFILE1 ime: status 0x%08x - cancelled", (unsigned)st); sceImeDialogTerm(); return false; }
        if (PerfRealUs() - start > 60000000ULL)
        {
            IfUiLog("PROFILE1 ime: no answer in 60 s - cancelled");
            sceImeDialogAbort();
            sceImeDialogTerm();
            return false;
        }
        sceKernelDelayThread(50000);
    }
    SceImeDialogResult res;
    memset(&res, 0, sizeof res);
    sceImeDialogGetResult(&res);
    sceImeDialogTerm();
    if (res.result != SCE_COMMON_DIALOG_RESULT_OK || res.button != SCE_IME_DIALOG_BUTTON_ENTER)
    {
        IfUiLog("PROFILE1 ime: cancelled (result 0x%08x, button %d)", (unsigned)res.result, (int)res.button);
        return false;
    }
    std::string utf8;
    for (size_t i = 0; i < 64 && buffer[i] != 0; ++i)
    {
        const unsigned int c = buffer[i];
        if (c < 0x80) utf8 += (char)c;
        else if (c < 0x800) { utf8 += (char)(0xC0 | (c >> 6)); utf8 += (char)(0x80 | (c & 0x3F)); }
        else { utf8 += (char)(0xE0 | (c >> 12)); utf8 += (char)(0x80 | ((c >> 6) & 0x3F)); utf8 += (char)(0x80 | (c & 0x3F)); }
    }
    out = IfProfileTrim(utf8);
    ++g_ifProfile.imeTyped;
    IfUiLog("PROFILE1 ime: typed \"%s\" (%u byte(s))", out.c_str(), (unsigned)out.size());
    return !out.empty();
}
#endif

static void IfProfileKeyboardForAccept(bool prompt)
{
    if (g_ifProfileOldDbg) return;
    if (g_ifUiScope != "ifs_login" || !IfProfileEditboxFocused()) return;
    std::string typed;
    if (prompt && IfProfileImePrompt(IfProfileDefaultName(), typed)) IfProfilePutEditboxText(typed);
    else IfUiLog("PROFILE1 keyboard: no dialog on this press - the shipped default name is submitted");

    if (IfFindScreen("ifs_kb") != nullptr)
    {
        lua_getglobal(g_iface0L, "ScriptCB_PushScreen");
        if (lua_isfunction(g_iface0L, -1)) { lua_pushstring(g_iface0L, "ifs_kb"); lua_pcall(g_iface0L, 1, 0, 0); }
        else lua_pop(g_iface0L, 1);
        IfUiLog("PROFILE1 keyboard: ifs_kb pushed (the screen the PC script pops back from)");
    }
    IfProfileSetScopeField("CurButton", "_accept");
}

static void IfProfileBindings(lua_State* L)
{
    if (L == nullptr) return;
    lua_register(L, "ScriptCB_GetLoginList", IfProfileLuaGetLoginList);
    lua_register(L, "ScriptCB_AddProfile", IfProfileLuaAddProfile);
    lua_register(L, "ScriptCB_IsUniqueLoginName", IfProfileLuaIsUnique);
    lua_register(L, "ScriptCB_GetUniqueLoginName", IfProfileLuaUniqueName);
    lua_register(L, "ScriptCB_TrimLoginName", IfProfileLuaTrim);
    lua_register(L, "ScriptCB_IsPlayerLoggedIn", IfProfileLuaLoggedIn);
    lua_register(L, "ScriptCB_GetCurrentProfileName", IfProfileLuaCurrentName);
    lua_register(L, "ScriptCB_GetProfileName", IfProfileLuaProfileName);
    lua_register(L, "ScriptCB_Logout", IfProfileLuaLogout);
    lua_register(L, "ScriptCB_GetCmdlineLogin", IfProfileLuaNoCmdline);
    lua_register(L, "ScriptCB_GetMixConfig", IfProfileLuaMixConfig);
    lua_register(L, "ScriptCB_GetMixConfigChanged", IfProfileLuaMixChanged);
    lua_register(L, "ScriptCB_EffectsEnabled", IfProfileLuaEffects);
    lua_register(L, "ScriptCB_IsProfileDirty", IfProfileLuaNotDirty);
    lua_register(L, "ScriptCB_SetProfileDirty", IfProfileLuaNoop);
    lua_register(L, "ScriptCB_DoesProfileExistOnCard", IfProfileLuaNotOnCard);
    lua_register(L, "ScriptCB_CheckMemoryCardMark", IfProfileLuaYes);
    lua_register(L, "ScriptCB_MarkMemoryCard", IfProfileLuaNoop);
    lua_register(L, "ScriptCB_IsMemoryCardInsertted", IfProfileLuaYes);
    lua_register(L, "ScriptCB_IsMemoryCardUnformatted", IfProfileLuaNo);
    lua_register(L, "ScriptCB_InMemoryProfileMode", IfProfileLuaYes);
    lua_register(L, "ScriptCB_SetMemoryProfileMode", IfProfileLuaNoop);
    lua_register(L, "ScriptCB_CheckIfOkToExitMemoryMode", IfProfileLuaYes);
    lua_register(L, "ScriptCB_StartPreOp", IfProfileLuaStartPreOp);
    lua_register(L, "ScriptCB_StartInitialMemcardCheck", IfProfileLuaStartMemcardCheck);
    lua_register(L, "ScriptCB_StartLoadProfile", IfProfileLuaStartLoadProfile);
    lua_register(L, "ScriptCB_StartSaveProfile", IfProfileLuaStartSaveProfile);
    lua_register(L, "ScriptCB_StartDeleteProfile", IfProfileLuaStartDeleteProfile);
    IfUiLog("PROFILE1 bindings: %s profile layer (%d callback(s)), list %s", g_ifProfileOldDbg ? "the OLD (unbound)" : "the retail",
            29, IF_PROFILE_PATH);
}
