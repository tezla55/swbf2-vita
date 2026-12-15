#pragma once

static bool g_gcsCursorVisible = false;
static bool g_gcsSceneEnabled = false;
static int  g_gcsHotController = -1;
static int  g_gcsQuitPlayer = 1;
static bool g_gcsSkipToPlayerList = false;
static bool g_gcsLoadDisplay = false;
static std::string g_gcsMissionSetup;
static std::vector<std::string> g_gcsMissionNames;
static int  g_gcsMetagameSide[2] = { 0, 0 };

struct GcsColor { float r = 0.0f, g = 0.0f, b = 0.0f; };
struct GcsDirLight { Vector3 dir; GcsColor color; };
struct GcsLighting { GcsColor top, bottom; GcsDirLight dir[2]; };
static GcsLighting g_gcsLighting;

static bool GcsStubOld(const char* call)
{
    static std::set<std::string> s_old;
    static bool s_loaded = false;
    if (!s_loaded)
    {
        s_loaded = true;
        char b[1024] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "rb"))
        {
            const size_t n = fread(b, 1, sizeof(b) - 1, f);
            b[n] = 0;
            fclose(f);
        }
        const std::string t(b);
        if (t.find("stuboldall") != std::string::npos) s_old.insert("*");
        size_t at = 0;
        while ((at = t.find("stubold:", at)) != std::string::npos)
        {
            at += 8;
            size_t e = at;
            while (e < t.size() && (isalnum((unsigned char)t[e]) || t[e] == '_')) ++e;
            if (e > at) s_old.insert(t.substr(at, e - at));
        }
    }
    return s_old.count("*") != 0 || s_old.count(call) != 0;
}

static bool GcsLuaNumber(lua_State* L, int i, double& out)
{
    if (lua_gettop(L) < i || !lua_isnumber(L, i)) return false;
    out = (double)lua_tonumber(L, i);
    return true;
}
static bool GcsLuaString(lua_State* L, int i, std::string& out)
{
    if (lua_gettop(L) < i || !lua_isstring(L, i)) return false;
    out = lua_tostring(L, i);
    return true;
}
static void GcsTableColor(lua_State* L, int table, const char* key, const GcsColor& c)
{
    lua_pushstring(L, key); lua_newtable(L);
    lua_pushstring(L, "red");   lua_pushnumber(L, c.r); lua_settable(L, -3);
    lua_pushstring(L, "green"); lua_pushnumber(L, c.g); lua_settable(L, -3);
    lua_pushstring(L, "blue");  lua_pushnumber(L, c.b); lua_settable(L, -3);
    lua_settable(L, table);
}
static GcsColor GcsReadColor(lua_State* L, int table, const char* key)
{
    GcsColor c;
    if (table <= 0 || !lua_istable(L, table)) return c;
    lua_pushstring(L, key); lua_gettable(L, table);
    if (lua_istable(L, -1))
    {
        auto read = [&](const char* k) -> float {
            lua_pushstring(L, k); lua_gettable(L, -2);
            const float v = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f;
            lua_pop(L, 1); return v; };
        c.r = read("red"); c.g = read("green"); c.b = read("blue");
    }
    lua_pop(L, 1);
    return c;
}

static int GcsLua_EnableCursor(lua_State* L)
{
    if (GcsStubOld("ScriptCB_EnableCursor")) return 0;
    double v = 0;
    g_gcsCursorVisible = GcsLuaNumber(L, 1, v) && v != 0.0;
    checkpointf("GCSTUBS ScriptCB_EnableCursor(%d): no mouse cursor on the Vita", g_gcsCursorVisible ? 1 : 0);
    return 0;
}

static int GcsLua_GetIFaceLighting(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetIFaceLighting")) return 0;
    lua_newtable(L);
    const int root = lua_gettop(L);
    lua_pushstring(L, "ambient"); lua_newtable(L);
    GcsTableColor(L, lua_gettop(L), "top", g_gcsLighting.top);
    GcsTableColor(L, lua_gettop(L), "bottom", g_gcsLighting.bottom);
    lua_settable(L, root);
    lua_pushstring(L, "directional"); lua_newtable(L);
    const int dirs = lua_gettop(L);
    for (int i = 0; i < 2; ++i)
    {
        lua_newtable(L);
        const int e = lua_gettop(L);
        lua_pushstring(L, "direction"); lua_newtable(L);
        lua_pushstring(L, "x"); lua_pushnumber(L, g_gcsLighting.dir[i].dir.m_X); lua_settable(L, -3);
        lua_pushstring(L, "y"); lua_pushnumber(L, g_gcsLighting.dir[i].dir.m_Y); lua_settable(L, -3);
        lua_pushstring(L, "z"); lua_pushnumber(L, g_gcsLighting.dir[i].dir.m_Z); lua_settable(L, -3);
        lua_settable(L, e);
        GcsTableColor(L, e, "color", g_gcsLighting.dir[i].color);
        lua_rawseti(L, dirs, i + 1);
    }
    lua_settable(L, root);
    checkpointf("GCSTUBS ScriptCB_GetIFaceLighting(): ambient top %.3f/%.3f/%.3f, 2 directional",
                g_gcsLighting.top.r, g_gcsLighting.top.g, g_gcsLighting.top.b);
    return 1;
}

static int GcsLua_SetIFaceLighting(lua_State* L)
{
    if (GcsStubOld("ScriptCB_SetIFaceLighting")) return 0;
    if (lua_gettop(L) < 1 || lua_isnil(L, 1) || !lua_istable(L, 1))
    {
        checkpoint("GCSTUBS ScriptCB_SetIFaceLighting(nil): nothing to set (retail returns)");
        return 0;
    }
    const int root = 1;
    lua_pushstring(L, "ambient"); lua_gettable(L, root);
    if (!lua_isnil(L, -1))
    {
        const int amb = lua_gettop(L);
        g_gcsLighting.top = GcsReadColor(L, amb, "top");
        g_gcsLighting.bottom = GcsReadColor(L, amb, "bottom");
    }
    lua_pop(L, 1);
    lua_pushstring(L, "directional"); lua_gettable(L, root);
    if (lua_istable(L, -1))
    {
        const int dirs = lua_gettop(L);
        for (int i = 0; i < 2; ++i)
        {
            lua_rawgeti(L, dirs, i + 1);
            if (lua_istable(L, -1))
            {
                const int e = lua_gettop(L);
                lua_pushstring(L, "direction"); lua_gettable(L, e);
                if (lua_istable(L, -1))
                {
                    lua_pushstring(L, "x"); lua_gettable(L, -2); g_gcsLighting.dir[i].dir.m_X = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f; lua_pop(L, 1);
                    lua_pushstring(L, "y"); lua_gettable(L, -2); g_gcsLighting.dir[i].dir.m_Y = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f; lua_pop(L, 1);
                    lua_pushstring(L, "z"); lua_gettable(L, -2); g_gcsLighting.dir[i].dir.m_Z = lua_isnumber(L, -1) ? (float)lua_tonumber(L, -1) : 0.0f; lua_pop(L, 1);
                }
                lua_pop(L, 1);
                g_gcsLighting.dir[i].color = GcsReadColor(L, e, "color");
            }
            lua_pop(L, 1);
        }
    }
    lua_pop(L, 1);
    checkpointf("GCSTUBS ScriptCB_SetIFaceLighting(): ambient top %.3f/%.3f/%.3f", g_gcsLighting.top.r, g_gcsLighting.top.g, g_gcsLighting.top.b);
    return 0;
}

static int GcsLua_ShowLoadDisplay(lua_State* L)
{
    if (GcsStubOld("ScriptCB_ShowLoadDisplay")) return 0;
    g_gcsLoadDisplay = lua_gettop(L) >= 1 && lua_toboolean(L, 1) != 0;
    checkpointf("GCSTUBS ScriptCB_ShowLoadDisplay(%d): recorded (the native load screen is the writer)", g_gcsLoadDisplay ? 1 : 0);
    return 0;
}

static int GcsLua_EnableScene(lua_State* L)
{
    if (GcsStubOld("ScriptCB_EnableScene")) return 0;
    g_gcsSceneEnabled = lua_gettop(L) >= 1 && lua_toboolean(L, 1) != 0;
    checkpointf("GCSTUBS ScriptCB_EnableScene(%d): recorded (GalLoad is the port's scene load)%s",
                g_gcsSceneEnabled ? 1 : 0, g_gcsSceneEnabled ? "; PS2 look check needed for the terrain half" : "");
    return 0;
}

static int GcsLua_PostLoadHack(lua_State* L)
{
    (void)L;
    if (GcsStubOld("ScriptCB_PostLoadHack")) return 0;
    checkpoint("GCSTUBS ScriptCB_PostLoadHack(): no load-time animator data is retained (runtime skeleton only)");
    return 0;
}

static int GcsLua_SetHotController(lua_State* L)
{
    if (GcsStubOld("ScriptCB_SetHotController")) return 0;
    const int oldPrimary = 0;
    double v = 0;
    g_gcsHotController = GcsLuaNumber(L, 1, v) ? (int)v - 1 : -1;
    lua_pushnumber(L, (lua_Number)(oldPrimary + 1));
    checkpointf("GCSTUBS ScriptCB_SetHotController(%d): hot controller %d, old primary returned %d", (int)v, g_gcsHotController, oldPrimary + 1);
    return 1;
}

static int GcsLua_ReadLeftstick(lua_State* L)
{
    if (GcsStubOld("ScriptCB_ReadLeftstick")) return 0;
    SceCtrlData pad = {};
    if (sceCtrlPeekBufferPositive(0, &pad, 1) < 0) { lua_pushnumber(L, 0.0); lua_pushnumber(L, 0.0); return 2; }
    const float x = ((float)pad.lx - 128.0f) / 128.0f;
    const float y = ((float)pad.ly - 128.0f) / 128.0f;
    lua_pushnumber(L, x);
    lua_pushnumber(L, y);
    checkpointf("GCSTUBS ScriptCB_ReadLeftstick(): %.3f %.3f (raw %u/%u)", x, y, (unsigned)pad.lx, (unsigned)pad.ly);
    return 2;
}

static int GcsLua_SetQuitPlayer(lua_State* L)
{
    if (GcsStubOld("ScriptCB_SetQuitPlayer")) return 0;
    double v = 0;
    if (GcsLuaNumber(L, 1, v)) g_gcsQuitPlayer = (int)v;
    checkpointf("GCSTUBS ScriptCB_SetQuitPlayer(%d)", g_gcsQuitPlayer);
    return 0;
}

static int GcsLua_SkipToPlayerList(lua_State* L)
{
    if (GcsStubOld("ScriptCB_SkipToPlayerList")) return 0;
    lua_pushboolean(L, g_gcsSkipToPlayerList);
    return 1;
}
static int GcsLua_ResetSkipToPlayerList(lua_State* L)
{
    if (GcsStubOld("ScriptCB_ResetSkipToPlayerList")) return 0;
    g_gcsSkipToPlayerList = false;
    checkpoint("GCSTUBS ScriptCB_ResetSkipToPlayerList(): cleared");
    return 0;
}

static int GcsLua_GetLastBattleVictory(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetLastBattleVictory")) return 0;
    const int winner = g_gcResult.show ? g_gcResult.winner : -1;
    lua_pushnumber(L, (lua_Number)winner);
    checkpointf("GCSTUBS ScriptCB_GetLastBattleVictory(): %d", winner);
    return 1;
}

static int GcsLua_MetagameSetSide(lua_State* L)
{
    if (GcsStubOld("ScriptCB_MetagameSetSide")) return 0;
    double idx = 0;
    std::string side;
    const int i = GcsLuaNumber(L, 1, idx) ? (int)idx : 0;
    if (!GcsLuaString(L, 2, side)) return 0;
    int team = 0;
    if (g_gc.valid)
        for (int t = 1; t <= 2; ++t) if (strcasecmp(g_gc.teamCode[t].c_str(), side.c_str()) == 0) team = t;
    if (i >= 0 && i < 2) g_gcsMetagameSide[i] = team;
    if (g_gc.valid && team != 0) g_gc.humanTeam = team;
    if (g_gcBattle.active) g_gcBattle.playerSide = side;
    checkpointf("GCSTUBS ScriptCB_MetagameSetSide(%d, \"%s\"): team %d", i, side.c_str(), team);
    return 0;
}

static int GcsLua_EnterMission(lua_State* L)
{
    if (GcsStubOld("ScriptCB_EnterMission")) return 0;
    if (lua_gettop(L) != 0) { checkpoint("GCSTUBS ScriptCB_EnterMission(): an argument was passed - retail returns"); return 0; }
    if (g_gc.pendingMission.empty() && g_gcsMissionNames.empty())
    {
        checkpoint("GCSTUBS ScriptCB_EnterMission(): no mission queued - retail stays in the shell");
        return 0;
    }
    if (g_gc.pendingMission.empty()) g_gc.pendingMission = g_gcsMissionNames.front();
    checkpointf("GCSTUBS ScriptCB_EnterMission(): launching \"%s\" (GcLaunchBattle)", g_gc.pendingMission.c_str());
    GcLaunchBattle();
    return 0;
}

static int GcsLua_LaunchDemo(lua_State* L)
{
    (void)L;
    if (GcsStubOld("ScriptCB_LaunchDemo")) return 0;
    checkpoint("GCSTUBS ScriptCB_LaunchDemo(): the attract demo is not modelled (soakMode test path)");
    return 0;
}

static int GcsLua_QuitToWindows(lua_State* L)
{
    (void)L;
    if (GcsStubOld("ScriptCB_QuitToWindows")) return 0;
#ifndef SWBF2_HEADLESS
    checkpoint("GCSTUBS ScriptCB_QuitToWindows(): exiting the app (retail closes its window)");
    sceKernelExitProcess(0);
    for (;;) sceKernelDelayThread(1000000);
#else
    checkpoint("GCSTUBS ScriptCB_QuitToWindows(): recorded (headless has no window to close)");
#endif
    return 0;
}

static int GcsLua_SetMissionNames(lua_State* L)
{
    if (GcsStubOld("ScriptCB_SetMissionNames")) return 0;
    if (lua_gettop(L) != 2) { checkpointf("GCSTUBS ScriptCB_SetMissionNames(): %d argument(s) - retail wants 2, returns", lua_gettop(L)); return 0; }
    g_gcsMissionNames.clear();
    if (lua_isstring(L, 1)) g_gcsMissionNames.push_back(lua_tostring(L, 1));
    else if (lua_istable(L, 1))
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, 1, i);
            if (!lua_isstring(L, -1)) { lua_pop(L, 1); break; }
            g_gcsMissionNames.push_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
    if (!g_gcsMissionNames.empty() && g_gc.valid) g_gc.pendingMission = g_gcsMissionNames.front();
    checkpointf("GCSTUBS ScriptCB_SetMissionNames(): %u entry(ies), first \"%s\"", (unsigned)g_gcsMissionNames.size(),
                g_gcsMissionNames.empty() ? "" : g_gcsMissionNames.front().c_str());
    return 0;
}

static int GcsLua_UnicodeStrCat(lua_State* L)
{
    if (GcsStubOld("ScriptCB_UnicodeStrCat")) return 0;
    const int top = lua_gettop(L);
    if (top < 1) return 0;
    std::vector<unsigned short> out;
    auto append = [&](const char* p, size_t bytes) {
        const size_t units = bytes / 2;
        for (size_t i = 0; i < units && out.size() < 256; ++i)
        {
            unsigned short u = 0;
            memcpy(&u, p + i * 2, 2);
            out.push_back(u);
        }
    };
    for (int i = 1; i <= top; ++i)
    {
        if (!lua_isstring(L, i)) continue;
        size_t n = 0;
        const char* p = luaL_checklstring(L, i, &n);
        append(p, n);
    }
    std::string s(out.size() * 2, '\0');
    if (!out.empty()) memcpy(&s[0], out.data(), out.size() * 2);
    lua_pushlstring(L, s.data(), s.size());
    checkpointf("GCSTUBS ScriptCB_UnicodeStrCat(): %d argument(s) -> %u UTF-16 unit(s)", top, (unsigned)out.size());
    return 1;
}

static int GcsLua_GetSavedMetagameList(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetSavedMetagameList")) return 0;
    lua_newtable(L);
    const int t = lua_gettop(L);
    int n = 0;
    for (int slot = 1; slot <= 8; ++slot)
    {
        const std::string path = GcSlotPath(slot);
        GcState s;
        if (!GcLoad(s, path.c_str())) continue;
        ++n;
        struct stat st = {};
        std::string date;
        if (stat(path.c_str(), &st) == 0 && st.st_mtime > 0)
        {
            char buf[64] = {};
            const time_t tt = (time_t)st.st_mtime;
            const struct tm* tmv = localtime(&tt);
            if (tmv != nullptr) strftime(buf, sizeof buf, "%Y-%m-%d %H:%M", tmv);
            date = buf;
        }
        const bool current = g_gc.valid && s.turn == g_gc.turn && s.activeTeam == g_gc.activeTeam
                          && s.resources[1] == g_gc.resources[1] && s.resources[2] == g_gc.resources[2]
                          && s.pendingPlanet == g_gc.pendingPlanet;
        lua_newtable(L);
        const int e = lua_gettop(L);
        lua_pushstring(L, "filename"); lua_pushstring(L, path.c_str()); lua_settable(L, e);
        lua_pushstring(L, "namestr"); lua_pushstring(L, GcSlotLabel(s).c_str()); lua_settable(L, e);
        lua_pushstring(L, "datestr"); lua_pushstring(L, date.c_str()); lua_settable(L, e);
        if (current) { lua_pushstring(L, "isCurrent"); lua_pushboolean(L, 1); lua_settable(L, e); }
        lua_rawseti(L, t, n);
    }
    checkpointf("GCSTUBS ScriptCB_GetSavedMetagameList(): %d saved game(s)", n);
    lua_pushnumber(L, 1024.0);
    return 2;
}

static int GcsLua_SaveMetagameState(lua_State* L)
{
    (void)L;
    if (GcsStubOld("ScriptCB_SaveMetagameState")) return 0;
    if (!g_gc.valid) { checkpoint("GCSTUBS ScriptCB_SaveMetagameState(): no game in play - nothing saved"); return 0; }
    const bool ok = GcSave(g_gc);
    checkpointf("GCSTUBS ScriptCB_SaveMetagameState(): GcSave %s (turn %d)", ok ? "ok" : "FAILED", g_gc.turn);
    return 0;
}

static int GcsLua_LoadMetagameState(lua_State* L)
{
    (void)L;
    if (GcsStubOld("ScriptCB_LoadMetagameState")) return 0;
    GcState s;
    if (!GcLoad(s))
    {
        checkpoint("GCSTUBS ScriptCB_LoadMetagameState(): no saved metagame state");
        return 0;
    }
    g_gc = s;
    checkpointf("GCSTUBS ScriptCB_LoadMetagameState(): restored turn %d, team %d to move", g_gc.turn, g_gc.activeTeam);
    return 0;
}

static int GcsLua_SaveMissionSetup(lua_State* L)
{
    if (GcsStubOld("ScriptCB_SaveMissionSetup")) return 0;
    g_gcsMissionSetup.clear();
    if (lua_isstring(L, 1)) g_gcsMissionSetup = lua_tostring(L, 1);
    else if (lua_istable(L, 1))
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, 1, i);
            if (!lua_isstring(L, -1)) { lua_pop(L, 1); break; }
            if (!g_gcsMissionSetup.empty()) g_gcsMissionSetup += " ";
            g_gcsMissionSetup += lua_tostring(L, -1);
            lua_pop(L, 1);
        }
    checkpointf("GCSTUBS ScriptCB_SaveMissionSetup(): \"%s\" recorded (GcLaunchBattle writes the record)",
                g_gcsMissionSetup.c_str());
    return 0;
}

static int GcsLua_GetAmHost(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetAmHost")) return 0;
    lua_pushboolean(L, 0);
    checkpoint("GCSTUBS ScriptCB_GetAmHost(): false (no net game)");
    return 1;
}
static int GcsLua_GetError(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetError")) return 0;
    lua_pushnumber(L, 0.0);
    lua_pushstring(L, "");
    return 2;
}
static int GcsLua_IsDedicated(lua_State* L)
{
    if (GcsStubOld("ScriptCB_IsDedicated")) return 0;
    lua_pushboolean(L, 0);
    return 1;
}
static int GcsLua_InNetGame(lua_State* L)
{
    if (GcsStubOld("ScriptCB_InNetGame")) return 0;
    lua_pushboolean(L, 0);
    return 1;
}
static int GcsLua_GetFriendListIcon(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetFriendListIcon")) return 0;
    lua_pushnumber(L, 0.0);
    return 1;
}

static int GcsLua_GetOnlineOpts(lua_State* L)
{
    if (GcsStubOld("ScriptCB_GetOnlineOpts")) return 0;
    lua_newtable(L);
    const int t = lua_gettop(L);
    auto b = [&](const char* k, int v) { lua_pushstring(L, k); lua_pushboolean(L, v != 0); lua_settable(L, t); };
    auto i = [&](const char* k, int v) { lua_pushstring(L, k); lua_pushnumber(L, (lua_Number)v); lua_settable(L, t); };
    b("bAppearOffline", 0); b("bVoiceMask", 0);
    i("iTVVoiceVol", 10); i("iVoiceRecordVol", 10); i("iVoicePlayVol", 10);
    i("iPlayersSupported", 0); i("iTurnsPerSecond", 20); i("iOnlineIcon", 0); b("bAllRegions", 0);
    checkpoint("GCSTUBS ScriptCB_GetOnlineOpts(): retail defaults (no online profile)");
    return 1;
}

static int GcsLua_XL_IsLoggedIn(lua_State* L)
{
    if (GcsStubOld("ScriptCB_XL_IsLoggedIn")) return 0;
    lua_pushboolean(L, 0);
    checkpoint("GCSTUBS ScriptCB_XL_IsLoggedIn(): false (no Xbox Live service in this port)");
    return 1;
}

static void GcStubsProbe(lua_State* L);

static void GcInstallStubs(lua_State* L)
{
    checkpoint("GCSTUBS: 29 calls registered (GCAUDIT section 4)");
    lua_register(L, "ScriptCB_EnableCursor", GcsLua_EnableCursor);
    lua_register(L, "ScriptCB_EnableScene", GcsLua_EnableScene);
    lua_register(L, "ScriptCB_EnterMission", GcsLua_EnterMission);
    lua_register(L, "ScriptCB_GetAmHost", GcsLua_GetAmHost);
    lua_register(L, "ScriptCB_GetError", GcsLua_GetError);
    lua_register(L, "ScriptCB_GetFriendListIcon", GcsLua_GetFriendListIcon);
    lua_register(L, "ScriptCB_GetIFaceLighting", GcsLua_GetIFaceLighting);
    lua_register(L, "ScriptCB_GetLastBattleVictory", GcsLua_GetLastBattleVictory);
    lua_register(L, "ScriptCB_GetOnlineOpts", GcsLua_GetOnlineOpts);
    lua_register(L, "ScriptCB_GetSavedMetagameList", GcsLua_GetSavedMetagameList);
    lua_register(L, "ScriptCB_InNetGame", GcsLua_InNetGame);
    lua_register(L, "ScriptCB_IsDedicated", GcsLua_IsDedicated);
    lua_register(L, "ScriptCB_LaunchDemo", GcsLua_LaunchDemo);
    lua_register(L, "ScriptCB_LoadMetagameState", GcsLua_LoadMetagameState);
    lua_register(L, "ScriptCB_MetagameSetSide", GcsLua_MetagameSetSide);
    lua_register(L, "ScriptCB_PostLoadHack", GcsLua_PostLoadHack);
    lua_register(L, "ScriptCB_QuitToWindows", GcsLua_QuitToWindows);
    lua_register(L, "ScriptCB_ReadLeftstick", GcsLua_ReadLeftstick);
    lua_register(L, "ScriptCB_ResetSkipToPlayerList", GcsLua_ResetSkipToPlayerList);
    lua_register(L, "ScriptCB_SaveMetagameState", GcsLua_SaveMetagameState);
    lua_register(L, "ScriptCB_SaveMissionSetup", GcsLua_SaveMissionSetup);
    lua_register(L, "ScriptCB_SetHotController", GcsLua_SetHotController);
    lua_register(L, "ScriptCB_SetIFaceLighting", GcsLua_SetIFaceLighting);
    lua_register(L, "ScriptCB_SetMissionNames", GcsLua_SetMissionNames);
    lua_register(L, "ScriptCB_SetQuitPlayer", GcsLua_SetQuitPlayer);
    lua_register(L, "ScriptCB_ShowLoadDisplay", GcsLua_ShowLoadDisplay);
    lua_register(L, "ScriptCB_SkipToPlayerList", GcsLua_SkipToPlayerList);
    lua_register(L, "ScriptCB_UnicodeStrCat", GcsLua_UnicodeStrCat);
    lua_register(L, "ScriptCB_XL_IsLoggedIn", GcsLua_XL_IsLoggedIn);
    char ab[1024] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "rb"))
    {
        const size_t n = fread(ab, 1, sizeof(ab) - 1, f);
        ab[n] = 0;
        fclose(f);
    }
    if (strstr(ab, "gcstubprobe")) GcStubsProbe(L);
}

static void GcsProbeSayf(const char* fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof buf, fmt, args);
    va_end(args);
    checkpoint(buf);
    if (g_log != nullptr) fflush(g_log);
    if (FILE* f = fopen("ux0:data/swbf2/gcstubs_probe.txt", "a"))
    {
        fprintf(f, "%s\n", buf);
        fflush(f);
        fclose(f);
    }
}

static int GcsProbeArgs(lua_State* L, const char* name)
{
    if (strcmp(name, "ScriptCB_MetagameSetSide") == 0)
    {
        lua_pushnumber(L, 0); lua_pushstring(L, "rep"); return 2;
    }
    if (strcmp(name, "ScriptCB_SetMissionNames") == 0)
    {
        lua_pushstring(L, "geo1c_con"); lua_pushnumber(L, 0); return 2;
    }
    if (strcmp(name, "ScriptCB_SaveMissionSetup") == 0) { lua_pushstring(L, "geo1c_con"); return 1; }
    if (strcmp(name, "ScriptCB_UnicodeStrCat") == 0)
    {
        const unsigned short u[] = { 'A', 'B', 0 };
        lua_pushlstring(L, (const char*)u, 4); return 1;
    }
    if (strcmp(name, "ScriptCB_SetIFaceLighting") == 0)
    {
        lua_newtable(L);
        const int rootIdx = lua_gettop(L);
        lua_pushstring(L, "ambient"); lua_newtable(L);
        const int ambIdx = lua_gettop(L);
        for (const char* key : { "top", "bottom" })
        {
            lua_pushstring(L, key); lua_newtable(L);
            const int colIdx = lua_gettop(L);
            lua_pushstring(L, "red");   lua_pushnumber(L, 0.5);  lua_settable(L, colIdx);
            lua_pushstring(L, "green"); lua_pushnumber(L, 0.25); lua_settable(L, colIdx);
            lua_pushstring(L, "blue");  lua_pushnumber(L, 0.0);  lua_settable(L, colIdx);
            lua_settable(L, ambIdx);
        }
        lua_settable(L, rootIdx);
        lua_pushstring(L, "directional"); lua_newtable(L);
        const int dirsIdx = lua_gettop(L);
        lua_newtable(L);
        const int elemIdx = lua_gettop(L);
        lua_pushstring(L, "direction"); lua_newtable(L);
        const int dirIdx = lua_gettop(L);
        lua_pushstring(L, "x"); lua_pushnumber(L, 0.0);   lua_settable(L, dirIdx);
        lua_pushstring(L, "y"); lua_pushnumber(L, 0.707); lua_settable(L, dirIdx);
        lua_pushstring(L, "z"); lua_pushnumber(L, 0.707); lua_settable(L, dirIdx);
        lua_settable(L, elemIdx);
        lua_pushstring(L, "color"); lua_newtable(L);
        const int colIdx = lua_gettop(L);
        lua_pushstring(L, "red");   lua_pushnumber(L, 1.0); lua_settable(L, colIdx);
        lua_pushstring(L, "green"); lua_pushnumber(L, 1.0); lua_settable(L, colIdx);
        lua_pushstring(L, "blue");  lua_pushnumber(L, 1.0); lua_settable(L, colIdx);
        lua_settable(L, elemIdx);
        lua_rawseti(L, dirsIdx, 1);
        lua_settable(L, rootIdx);
        return 1;
    }
    if (strcmp(name, "ScriptCB_SetHotController") == 0 || strcmp(name, "ScriptCB_SetQuitPlayer") == 0)
    {
        lua_pushnumber(L, 1); return 1;
    }
    return 0;
}

static void GcsProbeRow(lua_State* L, const char* name, bool invoke)
{
    const int before = lua_gettop(L);
    lua_getglobal(L, name);
    const bool fn = lua_isfunction(L, -1) != 0;
    int nres = 0;
    if (!fn)
        GcsProbeSayf("GCSTUBS probe CALL %s: UNBOUND - a defect", name);
    else if (!invoke)
        GcsProbeSayf("GCSTUBS probe CALL %s: registered (not invoked: destructive)%s", name,
                    GcsStubOld(name) ? " [stubold arm]" : "");
    else
    {
        const int nargs = GcsProbeArgs(L, name);
        const int base = before + 1;
        if (lua_pcall(L, nargs, LUA_MULTRET, 0) != 0)
            GcsProbeSayf("GCSTUBS probe CALL %s: ERROR %s", name, lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
        else
        {
            nres = lua_gettop(L) - base + 1;
            char out[256] = {};
            for (int r = 1; r <= nres; ++r)
            {
                char one[64];
                const int idx = base + r - 1;
                if (lua_isboolean(L, idx)) snprintf(one, sizeof one, "%s", lua_toboolean(L, idx) ? "true" : "false");
                else if (lua_isnumber(L, idx)) snprintf(one, sizeof one, "%.2f", (double)lua_tonumber(L, idx));
                else if (lua_isstring(L, idx)) snprintf(one, sizeof one, "\"%.40s\"", lua_tostring(L, idx));
                else if (lua_istable(L, idx)) snprintf(one, sizeof one, "table");
                else snprintf(one, sizeof one, "%s", lua_isnil(L, idx) ? "nil" : "?");
                if (one[0]) { if (out[0]) strncat(out, ", ", sizeof(out) - strlen(out) - 1); strncat(out, one, sizeof(out) - strlen(out) - 1); }
            }
            GcsProbeSayf("GCSTUBS probe CALL %s: %d value(s) %s%s", name, nres, out[0] ? out : "(none)",
                        GcsStubOld(name) ? " [stubold arm: nil]" : "");
        }
    }
    lua_settop(L, before);
}

static void GcStubsProbe(lua_State* L)
{
    GcsProbeSayf("GCSTUBS probe: 29 calls (token gcstubprobe)");
    const GcState saved = g_gc;
    GcsProbeRow(L, "ScriptCB_EnableCursor", true);
    GcsProbeRow(L, "ScriptCB_GetAmHost", true);
    GcsProbeRow(L, "ScriptCB_GetError", true);
    GcsProbeRow(L, "ScriptCB_GetFriendListIcon", true);
    GcsProbeRow(L, "ScriptCB_GetIFaceLighting", true);
    GcsProbeRow(L, "ScriptCB_GetLastBattleVictory", true);
    GcsProbeRow(L, "ScriptCB_GetOnlineOpts", true);
    GcsProbeRow(L, "ScriptCB_GetSavedMetagameList", true);
    GcsProbeRow(L, "ScriptCB_InNetGame", true);
    GcsProbeRow(L, "ScriptCB_IsDedicated", true);
    GcsProbeRow(L, "ScriptCB_LoadMetagameState", true);
    GcsProbeRow(L, "ScriptCB_MetagameSetSide", true);
    GcsProbeRow(L, "ScriptCB_PostLoadHack", true);
    GcsProbeRow(L, "ScriptCB_ReadLeftstick", true);
    GcsProbeRow(L, "ScriptCB_ResetSkipToPlayerList", true);
    GcsProbeRow(L, "ScriptCB_SaveMetagameState", true);
    GcsProbeRow(L, "ScriptCB_SaveMissionSetup", true);
    GcsProbeRow(L, "ScriptCB_SetHotController", true);
    GcsProbeRow(L, "ScriptCB_SetIFaceLighting", true);
    GcsProbeRow(L, "ScriptCB_SetMissionNames", true);
    GcsProbeRow(L, "ScriptCB_SetQuitPlayer", true);
    GcsProbeRow(L, "ScriptCB_SkipToPlayerList", true);
    GcsProbeRow(L, "ScriptCB_UnicodeStrCat", true);
    GcsProbeRow(L, "ScriptCB_XL_IsLoggedIn", true);
    GcsProbeRow(L, "ScriptCB_EnableScene", false);
    GcsProbeRow(L, "ScriptCB_EnterMission", false);
    GcsProbeRow(L, "ScriptCB_LaunchDemo", false);
    GcsProbeRow(L, "ScriptCB_QuitToWindows", false);
    GcsProbeRow(L, "ScriptCB_ShowLoadDisplay", false);
    g_gc = saved;
    GcsProbeSayf("GCSTUBS probe: done (state restored)");
}
