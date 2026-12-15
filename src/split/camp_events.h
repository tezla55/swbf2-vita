#pragma once

static std::vector<int> g_onCharacterSpawnRefs;
struct CampRegionCb { int ref; int region; bool enter; std::string objName; int team; };
static std::vector<CampRegionCb> g_campRegionCbs;
struct CampActiveRegion { int region; std::vector<void*> inside; };
static std::vector<CampActiveRegion> g_campActiveRegions;
static uint32_t g_campRegionFires = 0, g_campSpawnFires = 0;

static int CampRegionIndex(lua_State* L, int idx)
{
    if (lua_type(L, idx) == LUA_TLIGHTUSERDATA)
    {
        const size_t h = (size_t)(uintptr_t)lua_touserdata(L, idx);
        return (h >= 1 && h <= g_scriptRegions.size()) ? (int)(h - 1) : -1;
    }
    if (!lua_isstring(L, idx)) return -1;
    std::string lower = lua_tostring(L, idx);
    for (char& c : lower) c = (char)tolower((unsigned char)c);
    auto it = g_scriptRegionsByName.find(lower);
    return it == g_scriptRegionsByName.end() ? -1 : it->second;
}
static int Lua_OnCharacterSpawn(lua_State* L)
{
    if (!lua_isfunction(L, 1)) return 0;
    lua_pushvalue(L, 1);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    g_onCharacterSpawnRefs.push_back(ref);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
static int CampReleaseRef(lua_State* L, std::vector<int>& refs)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int ref = (int)lua_tonumber(L, 1);
    for (size_t i = 0; i < refs.size(); ++i)
        if (refs[i] == ref) { refs.erase(refs.begin() + (long)i); luaL_unref(L, LUA_REGISTRYINDEX, ref); break; }
    return 0;
}
static int Lua_ReleaseCharacterSpawn(lua_State* L) { return CampReleaseRef(L, g_onCharacterSpawnRefs); }
static int Lua_IsCharacterHuman(lua_State* L)
{
    void* c = ReadCharacter(L, 1);
    if (c == nullptr) return 0;
    lua_pushboolean(L, c == g_playerSoldierForScripts);
    return 1;
}
static int CampRegisterRegionCb(lua_State* L, bool enter, int filter)
{
    if (!lua_isfunction(L, 1)) return 0;
    CampRegionCb cb; cb.enter = enter; cb.team = -1;
    cb.region = CampRegionIndex(L, 2);
    if (filter == 1 && lua_isstring(L, 3)) cb.objName = lua_tostring(L, 3);
    if (filter == 2 && lua_isnumber(L, 3)) cb.team = (int)lua_tonumber(L, 3);
    lua_pushvalue(L, 1);
    cb.ref = luaL_ref(L, LUA_REGISTRYINDEX);
    if (cb.region < 0) checkpointf("CAMP1 On%sRegion: region \"%s\" not in this level", enter ? "Enter" : "Leave", lua_isstring(L, 2) ? lua_tostring(L, 2) : "?");
    g_campRegionCbs.push_back(cb);
    checkpointf("CAMP1 On%sRegion(\"%s\") registered: handle %d%s", enter ? "Enter" : "Leave",
                (cb.region >= 0) ? g_scriptRegions[(size_t)cb.region].name.c_str() : "?", cb.ref,
                cb.objName.empty() ? "" : " (object filter)");
    lua_pushnumber(L, (lua_Number)cb.ref);
    return 1;
}
static int Lua_OnEnterRegion(lua_State* L)     { return CampRegisterRegionCb(L, true, 0); }
static int Lua_OnLeaveRegion(lua_State* L)     { return CampRegisterRegionCb(L, false, 0); }
static int Lua_OnEnterRegionName(lua_State* L) { return CampRegisterRegionCb(L, true, 1); }
static int Lua_OnEnterRegionTeam(lua_State* L) { return CampRegisterRegionCb(L, true, 2); }
static int Lua_OnLeaveRegionName(lua_State* L) { return CampRegisterRegionCb(L, false, 1); }
static int Lua_OnLeaveRegionTeam(lua_State* L) { return CampRegisterRegionCb(L, false, 2); }
static int CampReleaseRegionCb(lua_State* L)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int ref = (int)lua_tonumber(L, 1);
    for (size_t i = 0; i < g_campRegionCbs.size(); ++i)
        if (g_campRegionCbs[i].ref == ref) { g_campRegionCbs.erase(g_campRegionCbs.begin() + (long)i); luaL_unref(L, LUA_REGISTRYINDEX, ref); break; }
    return 0;
}
struct CampCharPos { void* handle; Vector3 pos; int team; std::string name; };
static std::vector<CampCharPos> g_campChars;
static void CampInside(int ri, std::vector<void*>& out)
{
    out.clear();
    if (ri < 0 || (size_t)ri >= g_scriptRegions.size()) return;
    const DeathRegionInfo& r = g_scriptRegions[(size_t)ri];
    for (const CampCharPos& c : g_campChars)
        if (PointInRegion(r.pos, r.rot, r.size, r.type, c.pos)) out.push_back(c.handle);
}
static int Lua_ActivateRegion(lua_State* L)
{
    const int ri = CampRegionIndex(L, 1);
    if (ri < 0) { checkpointf("CAMP1 ActivateRegion(\"%s\"): no such region in this level", lua_isstring(L, 1) ? lua_tostring(L, 1) : "?"); return 0; }
    for (const CampActiveRegion& a : g_campActiveRegions) if (a.region == ri) return 0;
    CampActiveRegion a; a.region = ri; CampInside(ri, a.inside);
    g_campActiveRegions.push_back(a);
    checkpointf("CAMP1 ActivateRegion(\"%s\"): active (%u inside now)", g_scriptRegions[(size_t)ri].name.c_str(), (unsigned)a.inside.size());
    return 0;
}
static int Lua_DeactivateRegion(lua_State* L)
{
    const int ri = CampRegionIndex(L, 1);
    for (size_t i = 0; i < g_campActiveRegions.size(); ++i)
        if (g_campActiveRegions[i].region == ri)
        {
            checkpointf("CAMP1 DeactivateRegion(\"%s\"): removed", ri >= 0 ? g_scriptRegions[(size_t)ri].name.c_str() : "?");
            g_campActiveRegions.erase(g_campActiveRegions.begin() + (long)i); break;
        }
    return 0;
}
static int Lua_IsCharacterInRegion(lua_State* L)
{
    void* c = ReadCharacter(L, 1);
    const int ri = CampRegionIndex(L, 2);
    for (const CampActiveRegion& a : g_campActiveRegions)
        if (a.region == ri)
        {
            lua_pushboolean(L, std::find(a.inside.begin(), a.inside.end(), c) != a.inside.end());
            return 1;
        }
    lua_pushnil(L);
    return 1;
}
static void CampFireRegion(int ri, void* ch, bool enter)
{
    if (g_missionLuaState == nullptr) return;
    lua_State* L = g_missionLuaState;
    const CampCharPos* cp = nullptr;
    for (const CampCharPos& c : g_campChars) if (c.handle == ch) { cp = &c; break; }
    std::vector<CampRegionCb> cbs = g_campRegionCbs;
    {
        static std::set<int> s_said;
        if (enter && cp != nullptr && ch == g_playerSoldierForScripts && s_said.insert(ri).second)
            checkpointf("CAMP1 player ENTERED region \"%s\": %u callback(s), player object name \"%s\"", g_scriptRegions[(size_t)ri].name.c_str(),
                        (unsigned)cbs.size(), cp->name.c_str());
    }
    for (const CampRegionCb& cb : cbs)
    {
        if (cb.enter != enter || cb.region != ri) continue;
        if (enter && ch == g_playerSoldierForScripts && (!cb.objName.empty() || cb.team >= 0))
            checkpointf("CAMP1 filter check region \"%s\": cb objName \"%s\" vs player \"%s\" -> %d", g_scriptRegions[(size_t)ri].name.c_str(),
                        cb.objName.c_str(), (cp != nullptr) ? cp->name.c_str() : "?",
                        (int)(cb.objName.empty() || (cp != nullptr && strcasecmp(cp->name.c_str(), cb.objName.c_str()) == 0)));
        if (cb.team >= 0 && (cp == nullptr || cp->team != cb.team)) continue;
        if (!cb.objName.empty() && (cp == nullptr || strcasecmp(cp->name.c_str(), cb.objName.c_str()) != 0)) continue;
        lua_rawgeti(L, LUA_REGISTRYINDEX, cb.ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)ri + 1));
        PushCharacter(L, ch);
        ++g_campRegionFires;
        checkpointf("CAMP1 %s region \"%s\" by %s", enter ? "ENTER" : "LEAVE", g_scriptRegions[(size_t)ri].name.c_str(),
                    ch == g_playerSoldierForScripts ? "the player" : "an AI");
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            checkpointf("CAMP1 region callback error: %s", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
}
static void UpdateCampRegions()
{
    std::vector<void*> now;
    for (size_t i = 0; i < g_campActiveRegions.size(); ++i)
    {
        const int ri = g_campActiveRegions[i].region;
        CampInside(ri, now);
        const std::vector<void*> old = g_campActiveRegions[i].inside;
        g_campActiveRegions[i].inside = now;
        for (void* c : now) if (std::find(old.begin(), old.end(), c) == old.end()) CampFireRegion(ri, c, true);
        for (void* c : old) if (std::find(now.begin(), now.end(), c) == now.end()) CampFireRegion(ri, c, false);
        if (i >= g_campActiveRegions.size()) break;
    }
}
static void FireCharacterSpawnEvent(void* character)
{
    if (g_missionLuaState == nullptr || g_onCharacterSpawnRefs.empty() || character == nullptr) return;
    lua_State* L = g_missionLuaState;
    const std::vector<int> refs = g_onCharacterSpawnRefs;
    for (int ref : refs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        PushCharacter(L, character);
        ++g_campSpawnFires;
        if (lua_pcall(L, 1, 0, 0) != 0)
        {
            checkpointf("CAMP1 OnCharacterSpawn callback error: %s", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
}

static int g_gameRules = 0;
static bool CampDormantOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "campdormantold")) s = 1; } }
    return s == 1;
}
static int g_shellGameRules = 0;
static void CampLocPreloadDatabase();
static int Lua_ScriptCB_SetGameRules(lua_State* L)
{
    if (lua_gettop(L) != 1 || !lua_isstring(L, 1)) return 0;
    static const char* const kRules[4] = { "instantaction", "mp", "campaign", "metagame" };
    const char* r = lua_tostring(L, 1);
    for (int i = 0; i < 4; ++i) if (strcmp(r, kRules[i]) == 0) { g_gameRules = i; checkpointf("CAMP1 game rules \"%s\"", r); break; }
    if (g_gameRules == 2) CampLocPreloadDatabase();
    return 0;
}
static int Lua_IsCampaign(lua_State* L) { lua_pushboolean(L, g_gameRules == 2); return 1; }
static void ResetCampEvents()
{
    g_onCharacterSpawnRefs.clear(); g_campRegionCbs.clear(); g_campActiveRegions.clear(); g_campChars.clear();
    g_gameRules = g_shellGameRules;
    GcBattleLoad(g_map.mission);
    if (g_gcBattle.active) g_gameRules = 3;
    GcBonusResetHook();
}

static int   g_campSkipOn = -1;
static float g_campSkipEvery = 40.0f, g_campSkipT = 0.0f;
static int   g_campSkipWinTeam = 0;
static void CampSkipTick(float dt)
{
    if (g_campSkipOn < 0)
    {
        g_campSkipOn = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t nb = fread(b, 1, sizeof(b) - 1, f); b[nb] = 0; fclose(f); }
        if (const char* p = strstr(b, "campskip")) { g_campSkipOn = 1; if (p[8] == '=') g_campSkipEvery = (float)atof(p + 9); }
        if (const char* p = strstr(b, "gcwin=")) { g_campSkipOn = 2; g_campSkipEvery = 20.0f; g_campSkipWinTeam = atoi(p + 6); }
        checkpointf("CAMPSKIP test tooling: mode %d (gcwin team %d), every %.1f s", g_campSkipOn, g_campSkipWinTeam, g_campSkipEvery);
    }
    if (g_campSkipOn == 2 && g_missionLuaState)
    {
        g_campSkipT += dt;
        if (g_campSkipT >= g_campSkipEvery && g_campSkipWinTeam > 0)
        {
            char cmd[64]; snprintf(cmd, sizeof(cmd), "MissionVictory(%d)", g_campSkipWinTeam);
            lua_dostring(g_missionLuaState, cmd);
            checkpointf("GALCON4 test: %s", cmd);
            g_campSkipWinTeam = 0;
        }
        return;
    }
    if (g_campSkipOn != 1 || !g_missionLuaState) return;
    g_campSkipT += dt;
    if (g_campSkipT < g_campSkipEvery) return;
    g_campSkipT = 0.0f;
    static const char* kSkip =
        "local n = 0 "
        "for k, v in pairs(_G) do "
        "  if type(v) == 'table' and v.objectiveSets and v.activeSet and v.objectiveSets[v.activeSet] then "
        "    for _, o in ipairs(v.objectiveSets[v.activeSet]) do "
        "      if type(o) == 'table' and not o.isComplete and o.Complete then o:Complete(1) n = n + 1 end "
        "    end "
        "  end "
        "end "
        "__campSkipN = n";
    lua_dostring(g_missionLuaState, kSkip);
    lua_getglobal(g_missionLuaState, "__campSkipN");
    const int n = (int)lua_tonumber(g_missionLuaState, -1);
    lua_pop(g_missionLuaState, 1);
    checkpointf("CAMPSKIP completed %d open objective(s) for team 1", n);
}
