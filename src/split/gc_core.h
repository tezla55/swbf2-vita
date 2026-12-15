
struct GcPlanetValue { int victory = 0, defeat = 0, turn = 0; };
enum GcVictoryRule { GC_VICTORY_PLANETS = 0, GC_VICTORY_BASE, GC_VICTORY_RESOURCES, GC_VICTORY_TURNS };
struct GcState
{
    bool valid = false;
    std::string scenario;
    std::map<std::string, std::vector<std::string>> dest;
    std::map<std::string, GcPlanetValue> value;
    GcPlanetValue space;
    std::map<std::string, std::vector<std::string>> spaceMission;
    std::map<std::string, std::map<std::string, std::string>> planetMission;
    std::map<std::string, int> planetTeam;
    std::map<std::string, int> planetFleet;
    std::string planetBase[3];
    std::string teamCode[3], fleetClass[3];
    std::set<std::string> deletedEntities;
    int resources[3] = { 0, 100, 100 };
    int turn = 1, activeTeam = 1;
    std::string lastFleet[3];
    GcVictoryRule victoryRule = GC_VICTORY_PLANETS;
    int victoryLimit = -1;
    int winner = 0;
    std::set<std::string> unitsOwned[3];
    int techUsing[3][3] = { { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0 } };
    std::string activeBonus[3];
    std::vector<std::string> recentPlanets;
    int humanTeam = 1;
    std::string pendingPlanet, pendingMission, pendingMode;
    int pendingAttacker = 0;
};
struct GcTech { std::string name, bonus, mesh; int costBuy = 0, costUse = 0; std::vector<std::pair<std::string, int>> hints; };
struct GcCatalog
{
    std::vector<std::string> unitTypes;
    std::map<std::string, int> unitCost;
    std::vector<GcTech> techs;
    std::map<int, int> fleetCost;
    std::map<std::string, std::string> unitName;
    struct UnitLook { std::string info, body, weapon, unselUpper, unselLower, selStart, loopUpper, loopLower; std::vector<std::string> banks; bool oneshot = false; };
    std::map<std::string, UnitLook> unitLook;
    std::map<std::string, std::string> sideFile;
};
static GcCatalog g_gcCatalog;
static GcState g_gc;

static GcState* s_gcLoading = nullptr;
static int GcLua_NoOp(lua_State*) { return 0; }
static int GcLua_Zero(lua_State* L) { lua_pushnumber(L, 0); return 1; }
static int GcLua_One(lua_State* L) { lua_pushnumber(L, 1); return 1; }
static int GcLua_True(lua_State* L) { lua_pushboolean(L, 1); return 1; }
static int GcLua_DeleteEntity(lua_State* L)
{
    if (s_gcLoading && lua_isstring(L, 1)) s_gcLoading->deletedEntities.insert(lua_tostring(L, 1));
    return 0;
}
static int GcLua_SetVictory(lua_State* L, GcVictoryRule r)
{
    if (s_gcLoading) { s_gcLoading->victoryRule = r; s_gcLoading->victoryLimit = lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : -1; }
    return 0;
}
static int GcLua_VicPlanets(lua_State* L) { return GcLua_SetVictory(L, GC_VICTORY_PLANETS); }
static int GcLua_VicBase(lua_State* L) { return GcLua_SetVictory(L, GC_VICTORY_BASE); }
static int GcLua_VicRes(lua_State* L) { return GcLua_SetVictory(L, GC_VICTORY_RESOURCES); }
static int GcLua_VicTurns(lua_State* L) { return GcLua_SetVictory(L, GC_VICTORY_TURNS); }

static std::string GcField(lua_State* L, int t, const char* k)
{
    lua_pushstring(L, k); lua_gettable(L, t);
    std::string s = lua_isstring(L, -1) ? lua_tostring(L, -1) : std::string();
    lua_pop(L, 1); return s;
}
static int GcNum(lua_State* L, int t, const char* k, int def)
{
    lua_pushstring(L, k); lua_gettable(L, t);
    const int v = lua_isnumber(L, -1) ? (int)lua_tonumber(L, -1) : def;
    lua_pop(L, 1); return v;
}
static int GcPushTable(lua_State* L, int self, const char* name)
{
    lua_pushstring(L, name); lua_gettable(L, self);
    if (lua_istable(L, -1)) return lua_gettop(L);
    lua_pop(L, 1); return 0;
}
static bool GcRunChunk(lua_State* L, Level* shell, const char* name)
{
    const Script* sc = shell ? shell->GetScript(String(name)) : nullptr;
    const uint8_t* data = nullptr; size_t size = 0;
    if (sc == nullptr || !sc->GetData(data, size) || data == nullptr || size == 0) { checkpointf("GALCON: script \"%s\" not in shell.lvl", name); return false; }
    if (luaL_loadbuffer(L, (const char*)data, size, name) != 0 || lua_pcall(L, 0, 0, 0) != 0)
    {
        checkpointf("GALCON: script \"%s\" failed: %s", name, lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
        lua_pop(L, 1); return false;
    }
    return true;
}
static bool GcCallMethod(lua_State* L, int self, const char* method)
{
    lua_pushstring(L, method); lua_gettable(L, self);
    if (!lua_isfunction(L, -1)) { lua_pop(L, 1); return false; }
    lua_pushvalue(L, self);
    if (lua_pcall(L, 1, 0, 0) != 0) { checkpointf("GALCON: this:%s() failed: %s", method, lua_isstring(L, -1) ? lua_tostring(L, -1) : "?"); lua_pop(L, 1); return false; }
    return true;
}

static const char* const kGcSinkLua =
    "local sink = {}\n"
    "local mt = {}\n"
    "mt.__index = function() return sink end\n"
    "mt.__call = function() return sink end\n"
    "mt.__newindex = function() end\n"
    "mt.__add = function() return 0 end mt.__sub = mt.__add mt.__mul = mt.__add mt.__div = mt.__add mt.__unm = mt.__add mt.__pow = mt.__add\n"
    "mt.__concat = function() return '' end\n"
    "mt.__lt = function() return false end mt.__le = mt.__lt\n"
    "setmetatable(sink, mt)\n"
    "setmetatable(_G, { __index = function(t, k) return sink end })\n";
static bool GcLoadCatalog(Level* shell)
{
    GcCatalog cat;
    lua_State* L = lua_open();
    if (L == nullptr) return false;
    luaopen_base(L); luaopen_table(L); luaopen_string(L); luaopen_math(L);
    lua_pushstring(L, "gPlatformStr"); lua_pushstring(L, "XBox"); lua_settable(L, LUA_GLOBALSINDEX);
    if (luaL_loadbuffer(L, kGcSinkLua, strlen(kGcSinkLua), "gcsink") != 0 || lua_pcall(L, 0, 0, 0) != 0) { lua_close(L); return false; }
    const bool ok = GcRunChunk(L, shell, "ifs_freeform_purchase_unit") & GcRunChunk(L, shell, "ifs_freeform_purchase_tech")
                  & GcRunChunk(L, shell, "ifs_freeform_fleet");
    auto global = [&](const char* n) -> int { lua_pushstring(L, n); lua_rawget(L, LUA_GLOBALSINDEX); if (lua_istable(L, -1)) return lua_gettop(L); lua_pop(L, 1); return 0; };
    if (int t = global("ifs_purchase_unit_types"))
    { for (int i = 1; ; ++i) { lua_rawgeti(L, t, i); if (!lua_isstring(L, -1)) { lua_pop(L, 1); break; } cat.unitTypes.push_back(lua_tostring(L, -1)); lua_pop(L, 1); } lua_pop(L, 1); }
    if (int t = global("ifs_purchase_unit_cost"))
    { lua_pushnil(L); while (lua_next(L, t) != 0) { if (lua_type(L, -2) == LUA_TSTRING && lua_isnumber(L, -1)) cat.unitCost[lua_tostring(L, -2)] = (int)lua_tonumber(L, -1); lua_pop(L, 1); } lua_pop(L, 1); }
    if (int t = global("ifs_purchase_team_table"))
    {
        lua_pushnil(L);
        while (lua_next(L, t) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1))
            {
                const std::string side = lua_tostring(L, -2);
                cat.sideFile[side] = GcField(L, lua_gettop(L), "file");
                lua_pushstring(L, "classes"); lua_gettable(L, -2);
                if (lua_istable(L, -1))
                {
                    const int c = lua_gettop(L);
                    lua_pushnil(L);
                    while (lua_next(L, c) != 0)
                    {
                        if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1))
                        {
                            const int e = lua_gettop(L);
                            const std::string key = side + "." + lua_tostring(L, -2);
                            const std::string n = GcField(L, e, "name"); if (!n.empty()) cat.unitName[key] = n;
                            GcCatalog::UnitLook lk; lk.info = GcField(L, e, "info"); lk.body = GcField(L, e, "body"); lk.weapon = GcField(L, e, "weapon");
                            lua_pushstring(L, "anim_set"); lua_gettable(L, e);
                            if (lua_istable(L, -1))
                            {
                                const int a = lua_gettop(L);
                                auto clip = [&](const char* k, std::string& up, std::string& lo) {
                                    lua_pushstring(L, k); lua_gettable(L, a);
                                    if (lua_isstring(L, -1)) up = lo = lua_tostring(L, -1);
                                    else if (lua_istable(L, -1)) { up = GcField(L, lua_gettop(L), "upper"); lo = GcField(L, lua_gettop(L), "lower"); }
                                    lua_pop(L, 1); };
                                std::string d;
                                clip("unselected", lk.unselUpper, lk.unselLower);
                                clip("select_start", lk.selStart, d);
                                clip("select_loop", lk.loopUpper, lk.loopLower);
                                lk.oneshot = GcNum(L, a, "unselected_oneshot", 0) != 0;
                                lua_pushstring(L, "animbanks"); lua_gettable(L, a);
                                if (lua_istable(L, -1))
                                    for (int i = 1; ; ++i) { lua_rawgeti(L, -1, i); if (!lua_isstring(L, -1)) { lua_pop(L, 1); break; } lk.banks.push_back(lua_tostring(L, -1)); lua_pop(L, 1); }
                                lua_pop(L, 1);
                            }
                            lua_pop(L, 1);
                            cat.unitLook[key] = lk;
                        }
                        lua_pop(L, 1);
                    }
                }
                lua_pop(L, 1);
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    if (int t = global("ifs_freeform_fleet_cost"))
    { lua_pushnil(L); while (lua_next(L, t) != 0) { if (lua_isnumber(L, -2) && lua_isnumber(L, -1)) cat.fleetCost[(int)lua_tonumber(L, -2)] = (int)lua_tonumber(L, -1); lua_pop(L, 1); } lua_pop(L, 1); }
    if (int t = global("ifs_purchase_tech_table_freeform"))
    {
        for (int i = 1; ; ++i)
        {
            lua_rawgeti(L, t, i);
            if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
            const int e = lua_gettop(L);
            GcTech tc; tc.name = GcField(L, e, "name"); tc.bonus = GcField(L, e, "bonus"); tc.mesh = GcField(L, e, "mesh");
            lua_pushstring(L, "cost"); lua_gettable(L, e);
            if (lua_istable(L, -1))
            {
                const int c = lua_gettop(L);
                lua_pushboolean(L, 0); lua_gettable(L, c); tc.costBuy = lua_isnumber(L, -1) ? (int)lua_tonumber(L, -1) : 0; lua_pop(L, 1);
                lua_pushboolean(L, 1); lua_gettable(L, c); tc.costUse = lua_isnumber(L, -1) ? (int)lua_tonumber(L, -1) : 0; lua_pop(L, 1);
            }
            lua_pop(L, 1);
            lua_pushstring(L, "hints"); lua_gettable(L, e);
            if (lua_istable(L, -1))
            {
                const int h = lua_gettop(L);
                for (int k = 1; ; ++k)
                {
                    lua_rawgeti(L, h, k); if (!lua_istable(L, -1)) { lua_pop(L, 1); break; }
                    const int hh = lua_gettop(L);
                    lua_rawgeti(L, hh, 1); lua_rawgeti(L, hh, 2);
                    if (lua_isstring(L, -2) && lua_isnumber(L, -1)) tc.hints.push_back({ lua_tostring(L, -2), (int)lua_tonumber(L, -1) });
                    lua_pop(L, 3);
                }
            }
            lua_pop(L, 1);
            cat.techs.push_back(tc);
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    lua_close(L);
    checkpointf("GALCON catalog: %u unit types, %u techs, %u fleet prices%s", (unsigned)cat.unitTypes.size(), (unsigned)cat.techs.size(),
                (unsigned)cat.fleetCost.size(), ok ? "" : " (a purchase script did not finish - see above)");
    if (cat.unitTypes.empty() || cat.techs.empty() || cat.fleetCost.empty()) return false;
    g_gcCatalog = cat;
    return true;
}

static bool GcNewGame(Level* shell, const std::string& scenario, unsigned seed)
{
    GcState st; st.scenario = scenario;
    lua_State* L = lua_open();
    if (L == nullptr) return false;
    luaopen_base(L); luaopen_table(L); luaopen_string(L); luaopen_math(L);
    lua_pushstring(L, "gPlatformStr"); lua_pushstring(L, "XBox"); lua_settable(L, LUA_GLOBALSINDEX);
    lua_register(L, "DeleteEntity", GcLua_DeleteEntity);
    lua_register(L, "ScriptCB_GetMaxControllers", GcLua_One);
    lua_register(L, "ScriptCB_IsControllerBound", GcLua_True);
    lua_register(L, "ScriptCB_GetPrimaryController", GcLua_Zero);
    lua_register(L, "ScriptCB_GetSecondaryController", GcLua_NoOp);
    for (const char* n : { "ScriptCB_ClearMetagameState", "ScriptCB_ClearCampaignState", "ScriptCB_ClearMissionSetup",
                           "ScriptCB_SetLastBattleVictoryValid", "print" })
        lua_register(L, n, GcLua_NoOp);
    lua_pushstring(L, "math"); lua_gettable(L, LUA_GLOBALSINDEX);
    lua_pushstring(L, "randomseed"); lua_gettable(L, -2);
    lua_pushnumber(L, (lua_Number)(seed % 2147483647u)); lua_pcall(L, 1, 0, 0);
    lua_pop(L, 1);
    bool ok = GcRunChunk(L, shell, "ifs_freeform_init_common")
           && GcRunChunk(L, shell, scenario == "gcw" || scenario == "imp" || scenario == "all" ? "ifs_freeform_init_gcw" : "ifs_freeform_init_cw")
           && GcRunChunk(L, shell, ("ifs_freeform_start_" + scenario).c_str());
    if (!ok) { lua_close(L); return false; }
    lua_newtable(L); const int self = lua_gettop(L);
    struct { const char* n; lua_CFunction f; } kMethods[] = {
        { "SetVictoryPlanetLimit", GcLua_VicPlanets }, { "SetVictoryBaseCapture", GcLua_VicBase },
        { "SetVictoryResourceLimit", GcLua_VicRes }, { "SetVictoryTurnLimit", GcLua_VicTurns } };
    for (auto& m : kMethods) { lua_pushstring(L, m.n); lua_pushcfunction(L, m.f); lua_settable(L, self); }
    s_gcLoading = &st;
    const std::string startFn = "ifs_freeform_start_" + scenario;
    lua_pushstring(L, startFn.c_str()); lua_gettable(L, LUA_GLOBALSINDEX);
    lua_pushvalue(L, self);
    if (lua_pcall(L, 1, 0, 0) != 0) { checkpointf("GALCON: %s failed: %s", startFn.c_str(), lua_isstring(L, -1) ? lua_tostring(L, -1) : "?"); s_gcLoading = nullptr; lua_close(L); return false; }
    GcCallMethod(L, self, "Setup");
    GcCallMethod(L, self, "Start");
    s_gcLoading = nullptr;

    auto strList = [&](int t, std::vector<std::string>& out) {
        for (int i = 1; ; ++i) { lua_rawgeti(L, t, i); if (!lua_isstring(L, -1)) { lua_pop(L, 1); break; } out.push_back(lua_tostring(L, -1)); lua_pop(L, 1); }
    };
    if (int t = GcPushTable(L, self, "planetDestination"))
    {
        lua_pushnil(L);
        while (lua_next(L, t) != 0) { if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1)) strList(lua_gettop(L), st.dest[lua_tostring(L, -2)]); lua_pop(L, 1); }
        lua_pop(L, 1);
    }
    if (int t = GcPushTable(L, self, "planetValue"))
    {
        lua_pushnil(L);
        while (lua_next(L, t) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1))
            { const int v = lua_gettop(L); GcPlanetValue pv; pv.victory = GcNum(L, v, "victory", 0); pv.defeat = GcNum(L, v, "defeat", 0); pv.turn = GcNum(L, v, "turn", 0); st.value[lua_tostring(L, -2)] = pv; }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    if (int t = GcPushTable(L, self, "spaceValue")) { st.space.victory = GcNum(L, t, "victory", 0); st.space.defeat = GcNum(L, t, "defeat", 0); lua_pop(L, 1); }
    if (int t = GcPushTable(L, self, "spaceMission"))
    {
        lua_pushnil(L);
        while (lua_next(L, t) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1)) strList(lua_gettop(L), st.spaceMission[lua_tostring(L, -2)]);
            else if (lua_type(L, -2) == LUA_TSTRING && lua_isstring(L, -1)) st.spaceMission[lua_tostring(L, -2)].push_back(lua_tostring(L, -1));
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    if (int t = GcPushTable(L, self, "planetMission"))
    {
        lua_pushnil(L);
        while (lua_next(L, t) != 0)
        {
            if (lua_type(L, -2) == LUA_TSTRING && lua_istable(L, -1))
            {
                const std::string planet = lua_tostring(L, -2);
                const int pt = lua_gettop(L);
                lua_pushnil(L);
                while (lua_next(L, pt) != 0)
                {
                    if (lua_type(L, -2) == LUA_TSTRING && lua_isstring(L, -1)) st.planetMission[planet][lua_tostring(L, -2)] = lua_tostring(L, -1);
                    lua_pop(L, 1);
                }
            }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    auto teamMap = [&](const char* name, std::map<std::string, int>& out) {
        if (int t = GcPushTable(L, self, name))
        {
            lua_pushnil(L);
            while (lua_next(L, t) != 0) { if (lua_type(L, -2) == LUA_TSTRING && lua_isnumber(L, -1)) out[lua_tostring(L, -2)] = (int)lua_tonumber(L, -1); lua_pop(L, 1); }
            lua_pop(L, 1);
        }
    };
    teamMap("planetTeam", st.planetTeam);
    teamMap("planetFleet", st.planetFleet);
    auto teamStr = [&](const char* name, std::string* out) {
        if (int t = GcPushTable(L, self, name))
        { for (int k = 1; k <= 2; ++k) { lua_rawgeti(L, t, k); if (lua_isstring(L, -1)) out[k] = lua_tostring(L, -1); lua_pop(L, 1); } lua_pop(L, 1); }
    };
    teamStr("planetBase", st.planetBase);
    {
        static int s_rand = -1;
        if (s_rand < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s_rand = strstr(b, "gcrandomstart") ? 1 : 0; }
        if (!s_rand && !st.planetBase[1].empty() && !st.planetBase[2].empty())
        {
            st.planetFleet.clear();
            st.planetFleet[st.planetBase[1]] = 1;
            st.planetFleet[st.planetBase[2]] = 2;
        }
    }
    teamStr("teamCode", st.teamCode);
    teamStr("fleetClass", st.fleetClass);
    if (int t = GcPushTable(L, self, "teamResources"))
    { for (int k = 1; k <= 2; ++k) { lua_rawgeti(L, t, k); if (lua_isnumber(L, -1)) st.resources[k] = (int)lua_tonumber(L, -1); lua_pop(L, 1); } lua_pop(L, 1); }
    st.turn = GcNum(L, self, "turnNumber", 1);
    if (int t = GcPushTable(L, self, "controllerTeam")) { lua_rawgeti(L, t, 0); if (lua_isnumber(L, -1)) st.humanTeam = (int)lua_tonumber(L, -1); lua_pop(L, 2); }
    lua_close(L);
    st.activeTeam = st.humanTeam;
    for (int t = 1; t <= 2; ++t) { st.unitsOwned[t] = { "soldier", "pilot" }; }
    st.valid = !st.dest.empty() && !st.planetTeam.empty();
    unsigned modes = 0, spaceModes = 0;
    for (const auto& kv : st.planetMission) modes += (unsigned)kv.second.size();
    for (const auto& kv : st.spaceMission) spaceModes += (unsigned)kv.second.size();
    checkpointf("GALCON new game \"%s\": %u nodes, %u planets owned, %u fleets, missions %u planets in %u rows + %u space in %u rows, victory rule %d (limit %d), "
                "bases %s/%s, teams %s/%s, %u entities hidden", scenario.c_str(), (unsigned)st.dest.size(), (unsigned)st.planetTeam.size(),
                (unsigned)st.planetFleet.size(), (unsigned)st.planetMission.size(), modes, (unsigned)st.spaceMission.size(), spaceModes, (int)st.victoryRule,
                st.victoryLimit, st.planetBase[1].c_str(), st.planetBase[2].c_str(), st.teamCode[1].c_str(), st.teamCode[2].c_str(),
                (unsigned)st.deletedEntities.size());
    if (!st.valid) return false;
    g_gc = st;
    return true;
}

static bool GcHasFleet(const GcState& s, int team, const std::string& p)
{
    auto it = s.planetFleet.find(p);
    return it != s.planetFleet.end() && (it->second == team || it->second == 0);
}
static void GcCreateFleet(GcState& s, int team, const std::string& p)
{
    auto it = s.planetFleet.find(p);
    if (it == s.planetFleet.end()) s.planetFleet[p] = team;
    else if (it->second == 3 - team) it->second = 0;
    s.lastFleet[team] = p;
}
static void GcDestroyFleet(GcState& s, int team, const std::string& p)
{
    auto it = s.planetFleet.find(p);
    if (it == s.planetFleet.end()) return;
    if (it->second == 0) it->second = 3 - team;
    else if (it->second == team) s.planetFleet.erase(it);
}
static bool GcCanMove(const GcState& s, int team, const std::string& from, const std::string& to)
{
    if (!GcHasFleet(s, team, from)) return false;
    auto d = s.dest.find(from);
    return d != s.dest.end() && std::find(d->second.begin(), d->second.end(), to) != d->second.end();
}
static void GcMoveFleet(GcState& s, int team, const std::string& from, const std::string& to)
{
    GcDestroyFleet(s, team, from);
    auto it = s.planetFleet.find(to);
    if (it == s.planetFleet.end()) s.planetFleet[to] = team;
    else if (it->second == 3 - team) it->second = 0;
    s.lastFleet[team] = to;
}
static const char* const kGcModeOrder[] = { "con", "ctf", "1flag", "tdm", "obj" };
static bool GcFleetBattle(const GcState& s, const std::string& p)
{
    auto f = s.planetFleet.find(p);
    return f != s.planetFleet.end() && f->second == 0;
}
static std::vector<std::string> GcBattleModes(const GcState& s, const std::string& p)
{
    std::vector<std::string> out;
    const std::map<std::string, std::string>* pm = nullptr;
    const std::map<std::string, std::vector<std::string>>* sm = nullptr;
    if (GcFleetBattle(s, p) || s.planetMission.find(p) == s.planetMission.end()) sm = &s.spaceMission;
    else pm = &s.planetMission.at(p);
    for (const char* m : kGcModeOrder)
    {
        if (pm && pm->count(m)) out.push_back(m);
        if (sm && sm->count(m)) out.push_back(m);
    }
    return out;
}
static bool GcMapPickLog()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0; char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "gcmappick")) s = 1; }
    }
    return s == 1;
}
static std::string GcBattleMission(const GcState& s, const std::string& p, unsigned rnd, const std::string& mode)
{
    const bool fleetBattle = GcFleetBattle(s, p);
    if (!fleetBattle && s.planetMission.find(p) != s.planetMission.end())
    {
        const auto& modes = s.planetMission.at(p);
        auto it = mode.empty() ? modes.find("con") : modes.find(mode);
        if (it == modes.end()) it = modes.begin();
        return it == modes.end() ? std::string() : it->second;
    }
    auto it = s.spaceMission.find(mode.empty() ? "con" : mode);
    if (it == s.spaceMission.end()) it = s.spaceMission.begin();
    if (it == s.spaceMission.end() || it->second.empty()) return std::string();
    if (GcMapPickLog())
    {
        std::string list; for (const std::string& m : it->second) list += " " + m;
        checkpointf("GCMAPPICK space battle at %s: the script's spaceMission[%s] =%s; draw %u mod %u -> %s",
                    p.c_str(), it->first.c_str(), list.c_str(), rnd, (unsigned)it->second.size(), it->second[rnd % it->second.size()].c_str());
    }
    return it->second[rnd % it->second.size()];
}
static std::string GcBattleMission(const GcState& s, const std::string& p, unsigned rnd) { return GcBattleMission(s, p, rnd, "con"); }
static bool GcBattlePending(const GcState& s, const std::string& p)
{
    auto f = s.planetFleet.find(p);
    if (f == s.planetFleet.end()) return false;
    if (f->second == 0) return true;
    auto t = s.planetTeam.find(p);
    return t != s.planetTeam.end() && t->second > 0 && t->second != f->second;
}
static int g_gcLastBattleRes[3] = { 0, 0, 0 }, g_gcLastPlanetRes[3] = { 0, 0, 0 };
static void GcApplyBattleResult(GcState& s, const std::string& p, int winner)
{
    const int loser = 3 - winner;
    auto f = s.planetFleet.find(p);
    const bool fleetBattle = (f != s.planetFleet.end() && f->second == 0);
    int battleRes[3] = { 0, 0, 0 }, planetRes[3] = { 0, 0, 0 };
    if (fleetBattle) { battleRes[winner] = s.space.victory; battleRes[loser] = s.space.defeat; }
    else
    {
        s.planetTeam[p] = (p == s.planetBase[loser]) ? 0 : winner;
        const GcPlanetValue pv = s.value.count(p) ? s.value.at(p) : GcPlanetValue{};
        battleRes[winner] = pv.victory; battleRes[loser] = pv.defeat;
        for (const auto& kv : s.planetTeam)
            if (kv.second > 0 && s.value.count(kv.first)) planetRes[kv.second] += s.value.at(kv.first).turn;
    }
    for (int t = 0; t < 3; ++t) { g_gcLastBattleRes[t] = battleRes[t]; g_gcLastPlanetRes[t] = planetRes[t]; }
    s.resources[winner] += battleRes[winner] + planetRes[winner];
    s.resources[loser] += battleRes[loser] + planetRes[loser];
    GcDestroyFleet(s, loser, p);
    if (s.planetTeam.count(p) && s.planetTeam.at(p) > 0)
    {
        if (s.recentPlanets.size() >= 3) s.recentPlanets.resize(2);
        s.recentPlanets.insert(s.recentPlanets.begin(), p);
    }
    s.activeBonus[1].clear(); s.activeBonus[2].clear();
    checkpointf("GALCON battle at %s (%s): team %d won, +%d/+%d credits (now %d/%d)", p.c_str(), fleetBattle ? "space" : "planet",
                winner, battleRes[winner] + planetRes[winner], battleRes[loser] + planetRes[loser], s.resources[1], s.resources[2]);
}
static int GcCheckVictory(const GcState& s)
{
    auto planetLimit = [&](int limit) -> int {
        bool checkFleets = false;
        if (limit < 0) { limit = 0; for (const auto& kv : s.planetTeam) if (kv.second > 0) ++limit; checkFleets = true; }
        int counts[3] = { 0, 0, 0 };
        for (const auto& kv : s.planetTeam)
        {
            if (kv.second <= 0) continue;
            if (++counts[kv.second] >= limit)
            {
                if (checkFleets) for (const auto& f : s.planetFleet) if (f.second == 3 - kv.second || f.second == 0) return 0;
                return kv.second;
            }
        }
        return 0;
    };
    switch (s.victoryRule)
    {
        case GC_VICTORY_BASE:
            if (s.planetTeam.count(s.planetBase[1]) && s.planetTeam.at(s.planetBase[1]) != 1) return 2;
            if (s.planetTeam.count(s.planetBase[2]) && s.planetTeam.at(s.planetBase[2]) != 2) return 1;
            return 0;
        case GC_VICTORY_RESOURCES:
        {
            const int lim = s.victoryLimit < 0 ? 1000 : s.victoryLimit;
            for (int t = 1; t <= 2; ++t) if (s.resources[t] >= lim) return t;
            return planetLimit(-1);
        }
        case GC_VICTORY_TURNS:
        {
            const int lim = s.victoryLimit < 0 ? 10 : s.victoryLimit;
            if (s.turn >= lim * 2)
            {
                int c[3] = { 0, 0, 0 };
                for (const auto& kv : s.planetTeam) if (kv.second > 0) ++c[kv.second];
                if (c[1] != c[2]) return c[1] > c[2] ? 1 : 2;
                if (s.resources[1] != s.resources[2]) return s.resources[1] > s.resources[2] ? 1 : 2;
            }
            return planetLimit(-1);
        }
        default: return planetLimit(s.victoryLimit);
    }
}
static void GcNextTurn(GcState& s)
{
    s.winner = GcCheckVictory(s);
    if (s.winner) { checkpointf("GALCON victory: team %d (turn %d)", s.winner, s.turn); return; }
    ++s.turn;
    s.activeTeam = 3 - s.activeTeam;
    s.activeBonus[1].clear(); s.activeBonus[2].clear();
}

static bool GcSpend(GcState& s, int team, int amount)
{
    if (amount < 0 || s.resources[team] < amount) return false;
    s.resources[team] -= amount; return true;
}
static int GcFleetCount(const GcState& s, int team)
{
    int n = 0; for (const auto& kv : s.planetFleet) if (kv.second == team) ++n; return n;
}
static int GcFleetCost(const GcState& s, int team)
{
    auto it = g_gcCatalog.fleetCost.find(GcFleetCount(s, team));
    return it == g_gcCatalog.fleetCost.end() ? -1 : it->second;
}
static bool GcBuildFleet(GcState& s, int team, const std::string& p)
{
    const int cost = GcFleetCost(s, team);
    if (cost < 0) return false;
    auto it = s.planetTeam.find(p);
    if (it == s.planetTeam.end() || it->second != team || !GcSpend(s, team, cost)) return false;
    GcCreateFleet(s, team, p);
    checkpointf("GALCON team %d built a fleet at %s for %d", team, p.c_str(), cost);
    return true;
}
static bool GcBuyUnit(GcState& s, int team, const std::string& unit)
{
    auto c = g_gcCatalog.unitCost.find(unit);
    if (c == g_gcCatalog.unitCost.end() || s.unitsOwned[team].count(unit) || !GcSpend(s, team, c->second)) return false;
    s.unitsOwned[team].insert(unit);
    checkpointf("GALCON team %d bought the %s for %d", team, unit.c_str(), c->second);
    return true;
}
static bool GcBuyTech(GcState& s, int team, int index  )
{
    if (index < 1 || (size_t)index > g_gcCatalog.techs.size()) return false;
    int slot = -1; for (int k = 0; k < 3; ++k) if (s.techUsing[team][k] == 0) { slot = k; break; }
    if (slot < 0 || !GcSpend(s, team, g_gcCatalog.techs[(size_t)index - 1].costUse)) return false;
    s.techUsing[team][slot] = index;
    checkpointf("GALCON team %d slotted the %s bonus (slot %d) for %d", team, g_gcCatalog.techs[(size_t)index - 1].name.c_str(), slot + 1,
                g_gcCatalog.techs[(size_t)index - 1].costUse);
    return true;
}
static bool GcHintMatch(const std::string& mission, const std::string& pat)
{
    if (pat == ".*") return true;
    const bool a = !pat.empty() && pat[0] == '^', z = !pat.empty() && pat.back() == '$';
    const std::string core = pat.substr(a ? 1 : 0, pat.size() - (a ? 1 : 0) - (z ? 1 : 0));
    if (a && z) return mission == core;
    if (a) return mission.compare(0, core.size(), core) == 0;
    if (z) return mission.size() >= core.size() && mission.compare(mission.size() - core.size(), core.size(), core) == 0;
    return mission.find(core) != std::string::npos;
}
static float GcRand01(unsigned& r) { r = r * 1664525u + 1013904223u; return (float)((r >> 8) & 0xffffff) / 16777216.0f; }
static void GcAiPickBonus(GcState& s, int team, const std::string& mission, unsigned& rnd)
{
    float total = 2.0f; std::vector<std::pair<int, float>> items;
    for (int k = 0; k < 3; ++k)
    {
        const int idx = s.techUsing[team][k];
        if (idx <= 0) continue;
        float w = 0.0f;
        for (const auto& h : g_gcCatalog.techs[(size_t)idx - 1].hints) if (GcHintMatch(mission, h.first)) { w = (float)h.second; break; }
        items.push_back({ k, w }); total += w;
    }
    float r = GcRand01(rnd) * total;
    for (const auto& it : items)
    {
        r -= it.second;
        if (r <= 0.0f)
        {
            const GcTech& tc = g_gcCatalog.techs[(size_t)s.techUsing[team][it.first] - 1];
            s.activeBonus[team] = tc.bonus; s.techUsing[team][it.first] = 0;
            checkpointf("GALCON team %d plays the %s bonus (team_bonus_%s) on %s", team, tc.name.c_str(), tc.bonus.c_str(), mission.c_str());
            return;
        }
    }
}

static const float GC_AI_TURNCOUNT = 5.0f, GC_AI_FLEETSCORE = 15.0f, GC_AI_ENEMYVALUESCALE = 0.5f, GC_AI_THREATSCALE = 0.5f, GC_AI_AGGRESSION = 1.0f;
static std::map<std::string, float> GcSpread(const GcState& s, const std::string& start, float w0)
{
    std::map<std::string, float> closed; std::deque<std::pair<std::string, float>> q; q.push_back({ start, w0 });
    while (!q.empty())
    {
        auto n = q.front(); q.pop_front();
        auto c = closed.find(n.first);
        if (c == closed.end() || n.second > c->second)
        {
            closed[n.first] = n.second;
            const float w = n.second / 2.0f;
            auto d = s.dest.find(n.first);
            if (d != s.dest.end())
                for (const std::string& to : d->second) { auto cc = closed.find(to); if (cc == closed.end() || w > cc->second) q.push_back({ to, w }); }
        }
    }
    return closed;
}
static std::map<std::string, float> GcAiWeights(const GcState& s, int myteam)
{
    std::map<std::string, float> defense[2];
    for (const auto& kv : s.dest) { defense[0][kv.first] = 0.0f; defense[1][kv.first] = 0.0f; }
    for (const auto& kv : s.planetTeam)
    {
        const std::string& planet = kv.first; const int team = kv.second;
        float weight = 0.0f; bool def = false;
        if (team > 0)
        {
            def = (team == myteam);
            const GcPlanetValue v = s.value.count(planet) ? s.value.at(planet) : GcPlanetValue{};
            const float planetwin = 0.5f;
            const float winvalue = (float)v.victory + (float)v.turn * GC_AI_TURNCOUNT;
            const float losevalue = (float)v.defeat - GC_AI_FLEETSCORE;
            weight = planetwin * winvalue + (1.0f - planetwin) * losevalue;
        }
        auto f = s.planetFleet.find(planet);
        if (f != s.planetFleet.end())
        {
            def = (f->second == myteam);
            const float fleetwin = 0.5f;
            const float winvalue = (float)s.space.victory + GC_AI_FLEETSCORE * GC_AI_ENEMYVALUESCALE + weight;
            const float losevalue = (float)s.space.defeat - GC_AI_FLEETSCORE;
            weight = fleetwin * winvalue + (1.0f - fleetwin) * losevalue;
        }
        for (size_t i = 0; i < s.recentPlanets.size(); ++i)
            if (s.recentPlanets[i] == planet) { weight *= powf(2.0f, (float)(i + 1) - 4.0f); break; }
        if (weight > 0.0f) for (const auto& sp : GcSpread(s, planet, 1.0f)) defense[def ? 1 : 0][sp.first] += weight * sp.second;
    }
    std::vector<std::pair<std::string, std::pair<bool, float>>> threats;
    for (const auto& f : s.planetFleet)
    {
        const bool def = (f.second == myteam);
        threats.push_back({ f.first, { def, GC_AI_THREATSCALE * defense[def ? 0 : 1][f.first] } });
    }
    for (const auto& t : threats)
        for (const auto& sp : GcSpread(s, t.first, 1.0f)) defense[t.second.first ? 1 : 0][sp.first] += t.second.second * sp.second;
    std::map<std::string, float> value;
    for (const auto& kv : s.dest) value[kv.first] = defense[0][kv.first] * GC_AI_AGGRESSION + defense[1][kv.first] * (1.0f - GC_AI_AGGRESSION);
    return value;
}
static std::string GcAiTurn(GcState& s, unsigned& rnd)
{
    const int myteam = s.activeTeam;
    const std::map<std::string, float> pv = GcAiWeights(s, myteam);
    {
        const int funds = s.resources[myteam];
        struct Item { int kind; std::string unit; int tech; float w; };
        std::vector<Item> items; float total = 0.0f;
        float enemyUnits = 100.0f;
        for (const std::string& u : s.unitsOwned[3 - myteam]) if (g_gcCatalog.unitCost.count(u)) enemyUnits += (float)g_gcCatalog.unitCost.at(u);
        for (const std::string& u : g_gcCatalog.unitTypes)
        {
            if (s.unitsOwned[myteam].count(u) || !g_gcCatalog.unitCost.count(u) || g_gcCatalog.unitCost.at(u) > funds) continue;
            const float w = enemyUnits / (float)std::max(1, g_gcCatalog.unitCost.at(u));
            items.push_back({ 0, u, 0, w }); total += w;
        }
        bool freeSlot = false; for (int k = 0; k < 3; ++k) if (s.techUsing[myteam][k] == 0) freeSlot = true;
        if (freeSlot)
        {
            float enemyTech = 40.0f;
            for (int k = 0; k < 3; ++k) if (s.techUsing[3 - myteam][k] > 0) enemyTech += (float)g_gcCatalog.techs[(size_t)s.techUsing[3 - myteam][k] - 1].costUse;
            for (size_t i = 0; i < g_gcCatalog.techs.size(); ++i)
                if (g_gcCatalog.techs[i].costUse <= funds) items.push_back({ 1, std::string(), (int)i + 1, enemyTech / (float)std::max(1, g_gcCatalog.techs[i].costUse) });
        }
        for (size_t i = items.size(); i > 1; --i) std::swap(items[i - 1], items[(size_t)(GcRand01(rnd) * (float)i) % i]);
        float r = GcRand01(rnd) * total;
        for (const Item& it : items)
        {
            r -= it.w;
            if (r <= 0.0f) { if (it.kind == 0) GcBuyUnit(s, myteam, it.unit); else GcBuyTech(s, myteam, it.tech); break; }
        }
    }
    {
        const int funds = s.resources[myteam], cost = GcFleetCost(s, myteam);
        if (cost >= 0 && funds >= cost)
        {
            std::map<std::string, float> fw;
            for (const auto& kv : s.planetTeam) if (kv.second == myteam && !s.planetFleet.count(kv.first)) fw[kv.first] = 1.0f;
            for (const auto& f : s.planetFleet)
            {
                const float w = (f.second == myteam) ? -1.0f : 1.0f;
                for (const auto& sp : GcSpread(s, f.first, 1.0f)) { auto it = fw.find(sp.first); if (it != fw.end()) it->second += w * sp.second; }
            }
            float total = 0.0f;
            for (auto& kv : fw) { kv.second = powf(2.0f, 0.2f * (pv.count(kv.first) ? pv.at(kv.first) : 0.0f) + 2.0f * kv.second); total += kv.second; }
            const float scaled = (cost == 0) ? total : total * (float)funds / ((float)funds - (float)cost * 0.75f);
            float r = GcRand01(rnd) * scaled;
            for (const auto& kv : fw) { r -= kv.second; if (r <= 0.0f) { GcBuildFleet(s, myteam, kv.first); break; } }
        }
    }
    {
        std::vector<std::pair<std::pair<std::string, std::string>, float>> moves; float total = 0.0f;
        for (const auto& f : s.planetFleet)
        {
            if (f.second != myteam) continue;
            const float ref = pv.count(f.first) ? pv.at(f.first) : 0.0f;
            auto d = s.dest.find(f.first);
            if (d == s.dest.end()) continue;
            for (const std::string& to : d->second)
            {
                auto tf = s.planetFleet.find(to);
                if (tf != s.planetFleet.end() && tf->second == myteam) continue;
                const float w = powf(2.0f, 0.2f * ((pv.count(to) ? pv.at(to) : 0.0f) - ref));
                moves.push_back({ { f.first, to }, w }); total += w;
            }
        }
        float r = GcRand01(rnd) * total;
        for (const auto& m : moves)
        {
            r -= m.second;
            if (r <= 0.0f)
            {
                GcMoveFleet(s, myteam, m.first.first, m.first.second);
                checkpointf("GALCON AI team %d moves %s -> %s", myteam, m.first.first.c_str(), m.first.second.c_str());
                return m.first.second;
            }
        }
    }
    return std::string();
}

static const char* const GC_SAVE_PATH = "ux0:data/swbf2/galactic.txt";
static std::string GcResumePath() { return ProfileFile("galactic.txt", GC_SAVE_PATH); }
static std::string GcSlotPath(int n) { const std::string d = ProfileDir(); return (d.empty() ? std::string("ux0:data/swbf2") : d) + "/gcsave" + std::to_string(n) + ".txt"; }
static bool GcEndOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gcendold") ? 1 : 0; }
    return s == 1;
}
static void GcClearMetagame(const char* path = nullptr)
{
    const std::string rp = path ? std::string(path) : GcResumePath();
    std::remove(rp.c_str());
}
static bool GcSave(const GcState& s, const char* path = nullptr)
{
    const std::string rp = path ? std::string(path) : GcResumePath();
    if (s.winner && path == nullptr && !GcEndOld())
    {
        GcClearMetagame();
        checkpointf("GCSAVE: game over (winner %d) - metagame cleared, not saved (T1d ScriptCB_ClearMetagameState 0x0058a1e0)", s.winner);
        return false;
    }
    FILE* f = fopen(rp.c_str(), "wb");
    if (f == nullptr) return false;
    fprintf(f, "scenario %s\nturn %d\nactive %d\nres %d %d\nwinner %d\nvictory %d %d\n", s.scenario.c_str(), s.turn, s.activeTeam,
            s.resources[1], s.resources[2], s.winner, (int)s.victoryRule, s.victoryLimit);
    for (int t = 1; t <= 2; ++t) fprintf(f, "team %d %s %s %s\n", t, s.teamCode[t].c_str(), s.planetBase[t].c_str(), s.fleetClass[t].c_str());
    for (const auto& kv : s.planetTeam) fprintf(f, "own %s %d\n", kv.first.c_str(), kv.second);
    for (const auto& kv : s.planetFleet) fprintf(f, "fleet %s %d\n", kv.first.c_str(), kv.second);
    for (const auto& kv : s.value) fprintf(f, "value %s %d %d %d\n", kv.first.c_str(), kv.second.victory, kv.second.defeat, kv.second.turn);
    fprintf(f, "space %d %d\n", s.space.victory, s.space.defeat);
    for (const auto& kv : s.dest) { fprintf(f, "dest %s", kv.first.c_str()); for (const std::string& d : kv.second) fprintf(f, " %s", d.c_str()); fprintf(f, "\n"); }
    for (const auto& kv : s.planetMission) for (const auto& mm : kv.second) fprintf(f, "mission %s %s %s\n", kv.first.c_str(), mm.first.c_str(), mm.second.c_str());
    for (const auto& kv : s.spaceMission) for (const std::string& m : kv.second) fprintf(f, "spacemission %s %s\n", kv.first.c_str(), m.c_str());
    for (const std::string& e : s.deletedEntities) fprintf(f, "hidden %s\n", e.c_str());
    for (int t = 1; t <= 2; ++t)
    {
        for (const std::string& u : s.unitsOwned[t]) fprintf(f, "unit %d %s\n", t, u.c_str());
        fprintf(f, "tech %d %d %d %d\n", t, s.techUsing[t][0], s.techUsing[t][1], s.techUsing[t][2]);
        if (!s.activeBonus[t].empty()) fprintf(f, "bonus %d %s\n", t, s.activeBonus[t].c_str());
    }
    for (const std::string& p : s.recentPlanets) fprintf(f, "recent %s\n", p.c_str());
    fprintf(f, "human %d\n", s.humanTeam);
    if (!s.pendingPlanet.empty()) fprintf(f, "pending %s %s %d\n", s.pendingPlanet.c_str(), s.pendingMission.c_str(), s.pendingAttacker);
    if (!s.pendingMode.empty()) fprintf(f, "pendingmode %s\n", s.pendingMode.c_str());
    fclose(f);
    return true;
}
static bool GcLoad(GcState& s, const char* path = nullptr)
{
    const std::string rp = path ? std::string(path) : GcResumePath();
    FILE* f = fopen(rp.c_str(), "rb");
    if (f == nullptr) return false;
    GcState n; char line[1024];
    while (fgets(line, sizeof(line), f))
    {
        char k[32] = {}, a[128] = {}, b[128] = {}, c[128] = {}; int i0 = 0, i1 = 0, i2 = 0;
        if (sscanf(line, "%31s", k) != 1) continue;
        const std::string key = k;
        if (key == "scenario" && sscanf(line, "%*s %127s", a) == 1) n.scenario = a;
        else if (key == "turn") sscanf(line, "%*s %d", &n.turn);
        else if (key == "active") sscanf(line, "%*s %d", &n.activeTeam);
        else if (key == "res") sscanf(line, "%*s %d %d", &n.resources[1], &n.resources[2]);
        else if (key == "winner") sscanf(line, "%*s %d", &n.winner);
        else if (key == "victory" && sscanf(line, "%*s %d %d", &i0, &i1) == 2) { n.victoryRule = (GcVictoryRule)i0; n.victoryLimit = i1; }
        else if (key == "team" && sscanf(line, "%*s %d %127s %127s %127s", &i0, a, b, c) >= 3 && i0 >= 1 && i0 <= 2) { n.teamCode[i0] = a; n.planetBase[i0] = b; n.fleetClass[i0] = c; }
        else if (key == "own" && sscanf(line, "%*s %127s %d", a, &i0) == 2) n.planetTeam[a] = i0;
        else if (key == "fleet" && sscanf(line, "%*s %127s %d", a, &i0) == 2) n.planetFleet[a] = i0;
        else if (key == "value" && sscanf(line, "%*s %127s %d %d %d", a, &i0, &i1, &i2) == 4) n.value[a] = GcPlanetValue{ i0, i1, i2 };
        else if (key == "space") sscanf(line, "%*s %d %d", &n.space.victory, &n.space.defeat);
        else if (key == "mission")
        {
            const int nf = sscanf(line, "%*s %127s %127s %127s", a, b, c);
            if (nf == 3) n.planetMission[a][b] = c;
            else if (nf == 2) n.planetMission[a]["con"] = b;
        }
        else if (key == "spacemission")
        {
            const int nf = sscanf(line, "%*s %127s %127s", a, b);
            if (nf == 2) n.spaceMission[a].push_back(b);
            else if (nf == 1) n.spaceMission["con"].push_back(a);
        }
        else if (key == "hidden" && sscanf(line, "%*s %127s", a) == 1) n.deletedEntities.insert(a);
        else if (key == "unit" && sscanf(line, "%*s %d %127s", &i0, a) == 2 && i0 >= 1 && i0 <= 2) n.unitsOwned[i0].insert(a);
        else if (key == "tech" && sscanf(line, "%*s %d %d %d %d", &i0, &i1, &i2, &n.techUsing[0][0]) >= 3 && i0 >= 1 && i0 <= 2)
        { int t3 = 0; sscanf(line, "%*s %*d %d %d %d", &n.techUsing[i0][0], &n.techUsing[i0][1], &t3); n.techUsing[i0][2] = t3; n.techUsing[0][0] = 0; }
        else if (key == "bonus" && sscanf(line, "%*s %d %127s", &i0, a) == 2 && i0 >= 1 && i0 <= 2) n.activeBonus[i0] = a;
        else if (key == "recent" && sscanf(line, "%*s %127s", a) == 1) n.recentPlanets.push_back(a);
        else if (key == "human") sscanf(line, "%*s %d", &n.humanTeam);
        else if (key == "pending" && sscanf(line, "%*s %127s %127s %d", a, b, &i0) == 3) { n.pendingPlanet = a; n.pendingMission = b; n.pendingAttacker = i0; }
        else if (key == "pendingmode" && sscanf(line, "%*s %127s", a) == 1) n.pendingMode = a;
        else if (key == "dest")
        {
            char* p = line + 4; std::vector<std::string> toks; char tok[128];
            int used = 0;
            while (sscanf(p, "%127s%n", tok, &used) == 1) { toks.push_back(tok); p += used; }
            if (!toks.empty()) { const std::string from = toks[0]; toks.erase(toks.begin()); n.dest[from] = toks; }
        }
    }
    fclose(f);
    n.valid = !n.dest.empty() && !n.planetTeam.empty();
    if (n.valid) s = n;
    return n.valid;
}
