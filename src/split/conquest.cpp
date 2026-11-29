
#include "port_state.h"
#include "conquest.h"

int g_missionWinningTeam = 0;
bool g_missionOver = false;

float g_matchOverAutoRestartTimer = -1.0f;

HudTimerSlot g_hudTimerSlot;

bool g_noVictoryTimerDbg = getenv("SWBF2_NOVICTIMER") != nullptr;

std::vector<int> g_onFinishCaptureRefs;
std::vector<int> g_onFinishNeutralizeRefs;
static std::vector<int> g_onCommandPostRespawnRefs;
static std::vector<int> g_onCommandPostKillRefs;
std::vector<int> g_onCharacterDeathRefs;
std::vector<int> g_onTicketCountChangeRefs;

CommandPostState* FindCommandPostByName(const char* name)
{
    if (name == nullptr) return nullptr;
    std::string want(name);
    for (char& c : want) c = (char)tolower((unsigned char)c);
    for (CommandPostState& cp : g_commandPosts)
    {
        std::string have = cp.name;
        for (char& c : have) c = (char)tolower((unsigned char)c);
        if (have == want) return &cp;
    }
    return nullptr;
}

int Lua_GetCommandPostBleedValue(lua_State* L)
{
    int team = (int)lua_tonumber(L, 2);
    float value = 0.0f;
    if (team >= 0 && (size_t)team < g_teams.size())
    {
        auto it = g_cpBleedValueByFaction.find(g_teams[team].name);
        if (it != g_cpBleedValueByFaction.end()) value = it->second;
    }
    lua_pushnumber(L, value);
    return 1;
}

int Lua_GetObjectTeam(lua_State* L)
{
    { int t = 0; if (CampKillRecordTeam(L, 1, t)) { lua_pushnumber(L, (lua_Number)t); return 1; } }
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    CommandPostState* cp = FindCommandPostByName(name);
    if (cp != nullptr) { lua_pushnumber(L, (lua_Number)cp->team); return 1; }

    if (name != nullptr)
    {
        std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
        const int ci = CriticalSystemByName(l);
        if (ci >= 0) { lua_pushnumber(L, (lua_Number)g_criticalSystems[(size_t)ci].team); return 1; }
        auto st = g_scriptObjectTeam.find(l);
        if (st != g_scriptObjectTeam.end()) { lua_pushnumber(L, (lua_Number)st->second); return 1; }
        if (g_placedForScripts != nullptr)
            for (size_t i = 0; i < g_placedForScripts->size(); ++i)
                if (strcasecmp((*g_placedForScripts)[i].instName.c_str(), name) == 0)
                {
                    int vi = -1; for (size_t k = 0; k < g_vehicles.size(); ++k) if (g_vehicles[k].placedIndex == i) { vi = (int)k; break; }
                    const int team = (vi >= 0) ? g_vehicles[(size_t)vi].team : (*g_placedForScripts)[i].team;
                    lua_pushnumber(L, (lua_Number)(team > 0 ? team : 0));
                    return 1;
                }
    }
    lua_pushnumber(L, 0);
    return 1;
}

int Lua_IsObjectAlive(lua_State* L)
{
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    if (FindCommandPostByName(name) != nullptr) { lua_pushboolean(L, 1); return 1; }

    if (name != nullptr)
    {
        std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
        const int ci = CriticalSystemByName(l);
        if (ci >= 0) { lua_pushboolean(L, g_criticalSystems[(size_t)ci].alive ? 1 : 0); return 1; }
        if (g_scriptEntitiesByName.find(l) != g_scriptEntitiesByName.end() && g_killedObjectNames.find(l) == g_killedObjectNames.end())
        { lua_pushboolean(L, 1); return 1; }
    }
    lua_pushboolean(L, 0);
    return 1;
}

int Lua_GetReinforcementCount(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);
    lua_Number count = 0;
    if (team >= 0 && (size_t)team < g_teams.size()) count = (lua_Number)g_teams[team].reinforcementCount;
    lua_pushnumber(L, count);
    return 1;
}

int Lua_GetNumTeamMembersAlive(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);
    int alive = 0;
    const std::vector<PlacedInstance>& placedRef = (g_placedForScripts != nullptr) ? *g_placedForScripts : g_emptyPlaced;
    for (const PlacedInstance& pi : placedRef) if (pi.team == team && !pi.isVehicle) alive++;
    lua_pushnumber(L, (lua_Number)alive);
    return 1;
}

int Lua_GetEntityName(lua_State* L)
{
    if (lua_isstring(L, 1)) lua_pushstring(L, lua_tostring(L, 1));
    else if (lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {

        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size()) lua_pushstring(L, g_scriptEntities[idx - 1].name.c_str());
        else lua_pushstring(L, "");
    }
    else lua_pushstring(L, "");
    return 1;
}

int Lua_MissionVictory(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);

    if (lua_istable(L, 1))
    {
        unsigned mask = 0;
        const int n = luaL_getn(L, 1);
        for (int i = 1; i <= n; ++i)
        {
            lua_rawgeti(L, 1, i);
            if (lua_isnumber(L, -1)) mask |= 1u << (int)lua_tonumber(L, -1);
            lua_pop(L, 1);
        }
        const int p = g_playerTeamForScripts;
        team = (p >= 0 && p < 30 && (mask & (1u << p)) != 0) ? p : -1;
        if (team < 0) for (int t = 0; t < 30; ++t) if ((mask & (1u << t)) != 0) { team = t; break; }
        if (team < 0) team = 0;
        checkpointf("MILESTONE 62 - MissionVictory(table) mask 0x%x -> team %d (the player's team %d wins when listed)",
                    mask, team, p);
    }
    g_missionWinningTeam = team;
    g_missionOver = true;
    checkpointf("MILESTONE 62 - real MissionVictory(team=%d) - match won", team);
    { const int sc = (team >= 0 && (size_t)team < g_teams.size()) ? g_teams[(size_t)team].score : 0; MatchEndLog("victory", team, sc); }
    return 0;
}

int Lua_MissionDefeat(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);

    g_missionWinningTeam = (team == 1) ? 2 : 1;
    g_missionOver = true;
    checkpointf("MILESTONE 62 - real MissionDefeat(team=%d) - match lost by that team", team);
    { const int w = g_missionWinningTeam; const int sc = (w >= 0 && (size_t)w < g_teams.size()) ? g_teams[(size_t)w].score : 0; MatchEndLog("defeat", w, sc); }
    return 0;
}

static void HudTimerSlotSet(int timerIdx, int kind, int team)
{
    if (g_hudTimerSlot.timerIdx == timerIdx && g_hudTimerSlot.kind == kind && g_hudTimerSlot.team == team) return;
    g_hudTimerSlot.timerIdx = timerIdx; g_hudTimerSlot.kind = kind; g_hudTimerSlot.team = team;
    checkpointf("CAPTUREWIN slot <- timer=%d kind=%d team=%d", timerIdx, kind, team);
}
int Lua_SetDefeatTimer(lua_State* L)
{
    HudTimerSlotSet(lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1,
                    -1,
                    lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : 0);
    return 0;
}

int Lua_SetVictoryTimer(lua_State* L)
{
    HudTimerSlotSet(lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1,
                    1,
                    lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : 0);
    return 0;
}

int Lua_SetMissionTimer(lua_State* L)
{
    HudTimerSlotSet(lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1, 0, 0);
    return 0;
}

int HudTimerEvent(int viewerTeam, float& outSeconds, bool& outRunning)
{
    outSeconds = 0.0f; outRunning = false;
    const HudTimerSlot& s = g_hudTimerSlot;
    if (s.timerIdx < 0 || (size_t)s.timerIdx >= g_timers.size() || !g_timers[(size_t)s.timerIdx].inUse) return 0;
    const TimerState& t = g_timers[(size_t)s.timerIdx];
    outSeconds = t.value > 0.0f ? t.value : 0.0f;
    outRunning = t.running;
    if (s.kind == 0) return 0;

    const int relation = (viewerTeam == s.team) ? 1 : -1;
    return s.kind * relation;
}

static int RegisterLuaCallback(lua_State* L, std::vector<int>& into)
{
    if (!lua_isfunction(L, 1)) return 0;
    lua_pushvalue(L, 1);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    into.push_back(ref);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
int Lua_OnFinishCapture(lua_State* L)       { return RegisterLuaCallback(L, g_onFinishCaptureRefs); }
int Lua_OnFinishNeutralize(lua_State* L)    { return RegisterLuaCallback(L, g_onFinishNeutralizeRefs); }
int Lua_OnCommandPostRespawn(lua_State* L)  { return RegisterLuaCallback(L, g_onCommandPostRespawnRefs); }
int Lua_OnCommandPostKill(lua_State* L)     { return RegisterLuaCallback(L, g_onCommandPostKillRefs); }
int Lua_OnCharacterDeath(lua_State* L)      { return RegisterLuaCallback(L, g_onCharacterDeathRefs); }
int Lua_OnTicketCountChange(lua_State* L)   { return RegisterLuaCallback(L, g_onTicketCountChangeRefs); }

int Lua_ScriptCB_GetCONMaxTimeLimit(lua_State* L) { lua_pushnumber(L, 0); return 1; }

int Lua_ScriptCB_GetCONNumBots(lua_State* L)
{
    lua_pushnumber(L, (lua_Number)REAL_AI_ALIVE_CAP_DEFAULT);
    return 1;
}

int Lua_ScriptCB_SetNumBots(lua_State* L)
{
    if (lua_isnumber(L, 1)) g_aiAliveCap = (int)lua_tonumber(L, 1);
    checkpointf("M509 ScriptCB_SetNumBots(%d)", g_aiAliveCap);
    return 0;
}
