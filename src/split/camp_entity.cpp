#include "port_state.h"
#include "camp_entity.h"

static int  g_campAttackingTeam = 0;
static bool g_aiAutoBalanceEnabled = true;
static std::vector<std::string> g_campClassNames;
static CommandPostState* CampCommandPostByName(const char* name)
{
    if (name == nullptr) return nullptr;
    for (CommandPostState& cp : g_commandPosts) if (strcasecmp(cp.name.c_str(), name) == 0) return &cp;
    return nullptr;
}
static size_t CampPlacedByName(const char* name)
{
    if (name == nullptr || g_placedForScripts == nullptr) return SIZE_MAX;
    for (size_t i = 0; i < g_placedForScripts->size(); ++i)
        if (strcasecmp((*g_placedForScripts)[i].instName.c_str(), name) == 0) return i;
    return SIZE_MAX;
}
bool CampIsAIUnitPlaced(size_t placedIdx)
{
    for (const AIUnitState& u : g_aiUnits) if (u.placedIndex == placedIdx) return true;
    return false;
}
static void* CampCharHandle(int idx)
{
    if (idx == 0) return g_playerSoldierForScripts;
    const size_t ai = (size_t)(idx - 1);
    return (ai < g_aiUnits.size()) ? (void*)(uintptr_t)(ai + 1) : nullptr;
}
static int CampCharTeam(int idx)
{
    if (idx == 0) return g_playerTeam;
    const size_t ai = (size_t)(idx - 1);
    if (ai >= g_aiUnits.size()) return -1;
    return g_aiUnits[ai].homeTeam;
}
extern std::string g_playerClassName;
static std::string CampCharClass(int idx)
{
    if (idx == 0) return g_playerClassName;
    const size_t ai = (size_t)(idx - 1);
    if (ai >= g_aiUnits.size() || g_placedForScripts == nullptr) return std::string();
    if (g_aiUnits[ai].placedIndex >= g_placedForScripts->size()) return std::string();
    return (*g_placedForScripts)[g_aiUnits[ai].placedIndex].worldClass;
}

static int Lua_AICanCaptureCP(lua_State* L)
{
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    CommandPostState* cp = CampCommandPostByName(name);
    if (cp == nullptr) { checkpointf("CAMP3 AICanCaptureCP: no post \"%s\" in this level", name ? name : "?"); return 0; }
    const int team = lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : 0;
    const bool can = lua_toboolean(L, 3) != 0;
    if (team >= 0 && team <= 7)
    {
        const uint32_t bit = 1u << team;
        if (can) cp->aiCanCaptureMask |= bit; else cp->aiCanCaptureMask &= ~bit;
    }
    cp->captureTimer = 0.0f;
    checkpointf("CAMP3 AICanCaptureCP(\"%s\", team %d, %s) -> mask 0x%02x", cp->name.c_str(), team, can ? "true" : "false", cp->aiCanCaptureMask);
    return 0;
}

static int Lua_RespawnObject(lua_State* L)
{
    std::string name;
    if (lua_isstring(L, 1)) name = lua_tostring(L, 1);
    else if (lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size()) name = g_scriptEntities[idx - 1].name;
    }
    if (name.empty())
    {
        checkpointf("CAMP3 RespawnObject: unresolved object (arg type %d)", lua_type(L, 1));
        return 0;
    }
    const int ci = CriticalSystemByName(name);
    if (ci >= 0)
    {
        CriticalSystemState& s = g_criticalSystems[(size_t)ci];
        s.alive = true; s.sysHealth = s.sysMaxHealth; s.sysShield = s.sysMaxShield; s.hudFlash = 0.0f;
        if (s.placed != SIZE_MAX) g_rscWorld.SetObjectCollision((int32_t)s.placed, true);
        checkpointf("CAMP3 RespawnObject(\"%s\"): critical system back at %.0f hp", name.c_str(), s.sysHealth);
        CampFireObjectRespawn(name);
        return 0;
    }
    ResolvePlacedDestructibles();
    for (PlacedDestructibleState& s : g_placedDestructibles)
        if (strcasecmp(s.name.c_str(), name.c_str()) == 0)
        {
            s.alive = true; s.hp = s.maxHp;
            checkpointf("CAMP3 RespawnObject(\"%s\"): placed destructible back at %.0f hp", name.c_str(), s.hp);
            CampFireObjectRespawn(name);
            return 0;
        }
    if (RespawnKilledObject(name)) { CampFireObjectRespawn(name); return 0; }
    checkpointf("CAMP3 RespawnObject(\"%s\"): no damageable object of that name in this level", name.c_str());
    return 0;
}

static int Lua_SetAttackingTeam(lua_State* L)
{
    g_campAttackingTeam = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) - 1 : 0;
    checkpointf("CAMP3 SetAttackingTeam(%d) -> mAttackingTeam %d", g_campAttackingTeam + 1, g_campAttackingTeam);
    return 0;
}

static int Lua_DisableAIAutoBalance(lua_State*)
{
    g_aiAutoBalanceEnabled = false;
    AiAutoBalanceLuaOff() = true;
    checkpointf("CAMP3 DisableAIAutoBalance(): off (AIDifficulty::mAutoBalanceEnabled = false; the AUTOBAL term is 0)");
    return 0;
}

static int Lua_GetTeamMember(lua_State* L)
{
    const int team = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    const int want = lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : -1;
    int seen = 0;
    if (CampCharTeam(0) == team) { if (seen == want) { lua_pushnumber(L, 0); return 1; } ++seen; }
    for (size_t ai = 0; ai < g_aiUnits.size(); ++ai)
    {
        const int idx = (int)ai + 1;
        if (CampCharTeam(idx) != team) continue;
        if (seen == want) { lua_pushnumber(L, (lua_Number)idx); return 1; }
        ++seen;
    }
    lua_pushnil(L);
    return 1;
}

static int Lua_GetCharacterUnit(lua_State* L)
{
    const int idx = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    void* h = (idx >= 0) ? CampCharHandle(idx) : nullptr;
    if (idx >= 1 && (size_t)(idx - 1) < g_aiUnits.size() && g_aiUnits[(size_t)(idx - 1)].life != AI_LIFE_ALIVE) h = nullptr;
    if (h == nullptr) { lua_pushnil(L); return 1; }
    lua_pushlightuserdata(L, h);
    return 1;
}

static std::string CampEntityRosterList(int team)
{
    std::string out;
    if (team < 0 || (size_t)team >= g_teams.size()) return "(no team)";
    for (size_t i = 0; i < g_teams[(size_t)team].unitClasses.size(); ++i)
    {
        if (!out.empty()) out += ' ';
        out += g_teams[(size_t)team].unitClasses[i] + "=" + std::to_string(i);
    }
    return out.empty() ? "(empty)" : out;
}

static int Lua_GetCharacterClass(lua_State* L)
{
    const int idx = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    if (idx < 0) { lua_pushnil(L); return 1; }
    const std::string cls = CampCharClass(idx);
    const int team = CampCharTeam(idx);
    if (cls.empty())
    {
        lua_pushnumber(L, 0);
        return 1;
    }
    if (team >= 0 && (size_t)team < g_teams.size())
        for (size_t i = 0; i < g_teams[(size_t)team].unitClasses.size(); ++i)
            if (strcasecmp(g_teams[(size_t)team].unitClasses[i].c_str(), cls.c_str()) == 0)
            {
                checkpointf("CAMPFIX2 GetCharacterClass(%d): \"%s\" -> %u (team %d roster: %s)", idx, cls.c_str(),
                            (unsigned)i, team, CampEntityRosterList(team).c_str());
                lua_pushnumber(L, (lua_Number)i); return 1;
            }
    checkpointf("CAMPFIX2 GetCharacterClass(%d): class \"%s\" is NOT in team %d's roster - 0 (retail's mClassIndex always exists)",
                idx, cls.c_str(), team);
    lua_pushnumber(L, 0);
    return 1;
}

static int CampEntityClassHandle(lua_State* L)
{
    const size_t pi = lua_isstring(L, 1) ? CampPlacedByName(lua_tostring(L, 1)) : SIZE_MAX;
    if (pi == SIZE_MAX) { lua_pushnil(L); return 1; }
    const std::string cls = (*g_placedForScripts)[pi].worldClass;
    for (size_t i = 0; i < g_campClassNames.size(); ++i)
        if (strcasecmp(g_campClassNames[i].c_str(), cls.c_str()) == 0) { lua_pushlightuserdata(L, (void*)(uintptr_t)(i + 1)); return 1; }
    g_campClassNames.push_back(cls);
    lua_pushlightuserdata(L, (void*)(uintptr_t)g_campClassNames.size());
    return 1;
}

static int Lua_AllowAISpawn(lua_State* L)
{
    const int team = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    const bool allow = lua_toboolean(L, 2) != 0;
    if (team >= 0 && (size_t)team < g_teams.size()) g_teams[(size_t)team].allowAiSpawn = allow;
    checkpointf("CAMP3 AllowAISpawn(team %d, %s)", team, allow ? "true" : "false");
    return 0;
}

static int CampFlyerCall(lua_State* L, int state, const char* what)
{
    const size_t pi = lua_isstring(L, 1) ? CampPlacedByName(lua_tostring(L, 1)) : SIZE_MAX;
    if (pi == SIZE_MAX) { checkpointf("CAMP3 %s: no entity \"%s\"", what, lua_isstring(L, 1) ? lua_tostring(L, 1) : "?"); return 0; }
    for (VehicleState& v : g_vehicles)
        if (v.placedIndex == pi)
        {
            auto dit = g_vehicleClassDefs.find(v.cls);
            if (dit == g_vehicleClassDefs.end() || !dit->second.IsFlyer())
            {
                checkpointf("CAMP3 %s(\"%s\"): the instance is not a flyer class", what, (*g_placedForScripts)[pi].instName.c_str());
                return 0;
            }
            v.flyState = state; v.flyStateT = 0.0f;
            checkpointf("CAMP3 %s(\"%s\"): flyState -> %d", what, (*g_placedForScripts)[pi].instName.c_str(), state);
            return 0;
        }
    checkpointf("CAMP3 %s(\"%s\"): no live vehicle for that instance", what, (*g_placedForScripts)[pi].instName.c_str());
    return 0;
}
static int Lua_EntityFlyerInitAsLanded(lua_State* L) { return CampFlyerCall(L, 0, "EntityFlyerInitAsLanded"); }
static int Lua_EntityFlyerInitAsFlying(lua_State* L) { return CampFlyerCall(L, 2, "EntityFlyerInitAsFlying"); }
static int Lua_EntityFlyerTakeOff(lua_State* L)      { return CampFlyerCall(L, 1, "EntityFlyerTakeOff"); }
static int Lua_EntityFlyerLand(lua_State* L)         { return CampFlyerCall(L, 3, "EntityFlyerLand"); }

static int Lua_SetAIDifficulty(lua_State* L)
{
    const int n = lua_gettop(L);
    if (n != 2 && n != 3)
    {
        checkpointf("CAMPBOTS SetAIDifficulty: %d argument(s), retail wants 2 or 3 - ignored", n);
        return 0;
    }
    const int iPlayer = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : 0;
    const int iEnemy = lua_isnumber(L, 2) ? (int)lua_tonumber(L, 2) : 0;
    int first = 1, last = 3;
    const char* name = (n == 3 && lua_isstring(L, 3)) ? lua_tostring(L, 3) : nullptr;
    if (name != nullptr)
    {
        if (strcasecmp(name, "easy") == 0) first = last = 1;
        else if (strcasecmp(name, "medium") == 0) first = last = 2;
        else if (strcasecmp(name, "hard") == 0) first = last = 3;
    }
    for (int d = first; d <= last; ++d)
    {
        AiScriptPlayerModifier()[d - 1] = iPlayer;
        AiScriptEnemyModifier()[d - 1] = iEnemy;
    }
    checkpointf("CAMPBOTS SetAIDifficulty(%d, %d, \"%s\") -> modifier row %d..%d; at difficulty level %d skill player-side %d, enemy-side %d%s",
                iPlayer, iEnemy, name ? name : "-", first, last, AiDifficultyLevel(),
                AiIntSkill(true), AiIntSkill(false),
                AiScriptModifierOff() ? " (aidiffold: the delta is NOT used)" : "");
    return 0;
}

void CampInstallEntities(lua_State* L)
{
    g_campAttackingTeam = 0; g_aiAutoBalanceEnabled = true; g_campClassNames.clear();
    for (int i = 0; i < 3; ++i) { AiScriptPlayerModifier()[i] = 0; AiScriptEnemyModifier()[i] = 0; }
    AiAutoBalanceLuaOff() = false; AiAutoBalancePlayerMod() = 0; AiAutoBalanceEnemyMod() = 0;
    AiAutoBalanceLastMode() = 3;
    lua_register(L, "SetAIDifficulty", Lua_SetAIDifficulty);
    lua_register(L, "AICanCaptureCP", Lua_AICanCaptureCP);
    lua_register(L, "RespawnObject", Lua_RespawnObject);
    lua_register(L, "SetAttackingTeam", Lua_SetAttackingTeam);
    lua_register(L, "DisableAIAutoBalance", Lua_DisableAIAutoBalance);
    lua_register(L, "GetTeamMember", Lua_GetTeamMember);
    lua_register(L, "GetCharacterUnit", Lua_GetCharacterUnit);
    lua_register(L, "EntityFlyerInitAsLanded", Lua_EntityFlyerInitAsLanded);
    lua_register(L, "EntityFlyerTakeOff", Lua_EntityFlyerTakeOff);
    lua_register(L, "AllowAISpawn", Lua_AllowAISpawn);
    lua_register(L, "GetCharacterClass", Lua_GetCharacterClass);
    lua_register(L, "GetEntityClass", CampEntityClassHandle);
    lua_register(L, "GetEntityClassPtr", CampEntityClassHandle);
    lua_register(L, "EntityFlyerInitAsFlying", Lua_EntityFlyerInitAsFlying);
    lua_register(L, "EntityFlyerLand", Lua_EntityFlyerLand);
}
