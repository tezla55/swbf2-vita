
static int Lua_ScriptCB_GetCTFNumBots(lua_State* L)
{
    lua_pushnumber(L, (lua_Number)REAL_AI_ALIVE_CAP_DEFAULT);
    return 1;
}
static int CtfOptionIntToken(const char* key, int def, int lo, int hi)
{
    static char s_buf[2048] = {};
    static bool s_read = false;
    if (!s_read)
    {
        s_read = true;
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(s_buf, 1, sizeof(s_buf) - 1, f); s_buf[n] = 0; fclose(f); }
    }
    const char* p = strstr(s_buf, key);
    if (p == nullptr) return def;
    p += strlen(key);
    char* end = nullptr;
    const long v = strtol(p, &end, 10);
    if (end == p) return def;
    if (v < lo) return lo;
    if (v > hi) return hi;
    return (int)v;
}
static int CtfOptionCaptureLimit() { return CtfOptionIntToken("ctfcapture=", 5, 1, 15); }
static int CtfOptionClockMinutes() { return CtfOptionIntToken("ctfminutes=", 60, 0, 60); }
static int Lua_ScriptCB_GetCTFCaptureLimit(lua_State* L)
{
    lua_pushnumber(L, (lua_Number)CtfOptionCaptureLimit());
    return 1;
}
static int Lua_ScriptCB_GetCTFMaxTimeLimit(lua_State* L)
{
    lua_pushnumber(L, 60.0 * (lua_Number)CtfOptionClockMinutes());
    return 1;
}

static int Lua_GetObjectPtr(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TLIGHTUSERDATA) { lua_pushvalue(L, 1); return 1; }
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    if (name != nullptr)
    {
        std::string lower = name;
        for (char& c : lower) c = (char)tolower((unsigned char)c);
        auto it = g_scriptEntitiesByName.find(lower);
        if (it != g_scriptEntitiesByName.end())
        {
            const ScriptEntityInfo& e = g_scriptEntities[(size_t)it->second];
            lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)it->second + 1));
            checkpointf("AIGOALS GetObjectPtr(\"%s\") -> entity %d \"%s\" (%s) at (%.1f, %.1f, %.1f)", name, it->second,
                        e.name.c_str(), e.className.c_str(), e.position.m_X, e.position.m_Y, e.position.m_Z);
            return 1;
        }
    }
    lua_pushnil(L);
    checkpointf("AIGOALS GetObjectPtr(\"%s\") -> nil: Entity \"%s\" not found", name ? name : "?", name ? name : "?");
    return 1;
}

static int Lua_GetRegion(lua_State* L)
{
    if (lua_type(L, 1) == LUA_TLIGHTUSERDATA) { lua_pushvalue(L, 1); return 1; }
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    if (name != nullptr)
    {
        std::string lower = name;
        for (char& c : lower) c = (char)tolower((unsigned char)c);
        auto it = g_scriptRegionsByName.find(lower);
        if (it != g_scriptRegionsByName.end())
        {
            const DeathRegionInfo& r = g_scriptRegions[(size_t)it->second];
            lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)it->second + 1));
            checkpointf("AIGOALS GetRegion(\"%s\") -> region %d \"%s\" (%s) at (%.1f, %.1f, %.1f)", name, it->second,
                        r.name.c_str(), r.type.c_str(), r.pos.m_X, r.pos.m_Y, r.pos.m_Z);
            return 1;
        }
    }
    lua_pushnil(L);
    checkpointf("AIGOALS GetRegion(\"%s\") -> nil: Region \"%s\" not found", name ? name : "?", name ? name : "?");
    return 1;
}

struct InstanceProp { std::string name; std::string value; bool numeric; };
static std::map<std::string, std::map<std::string, InstanceProp>> g_instanceProps;
static void ScriptSetPostTeam(const std::string& lowerName, int team);
static bool ScriptSetPostCaptureRegion(const std::string& lowerName, const char* region);
static int Lua_SetProperty(lua_State* L)
{
    const int nargs = lua_gettop(L);
    const char* target = nullptr;
    std::string targetKey;
    if (lua_isstring(L, 1))
    {
        target = lua_tostring(L, 1);
        targetKey = target;
    }
    else if (lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size())
        {
            target = g_scriptEntities[idx - 1].name.c_str();
            targetKey = target;
        }
    }
    for (char& c : targetKey) c = (char)tolower((unsigned char)c);
    const char* prop = (nargs >= 2 && lua_isstring(L, 2)) ? lua_tostring(L, 2) : nullptr;
    if (target == nullptr || prop == nullptr)
    {
        checkpointf("AIGOALS SetProperty: unresolved instance (arg1 type %d) or property - dropped", lua_type(L, 1));
        return 0;
    }
    char val[64];
    bool numeric = false;
    const int t = (nargs >= 3) ? lua_type(L, 3) : LUA_TNIL;
    if (t == LUA_TNUMBER) { snprintf(val, sizeof(val), "%.6g", (double)lua_tonumber(L, 3)); numeric = true; }
    else if (t == LUA_TSTRING) snprintf(val, sizeof(val), "%s", lua_tostring(L, 3));
    else if (t == LUA_TBOOLEAN) snprintf(val, sizeof(val), "%d", lua_toboolean(L, 3) ? 1 : 0);
    else snprintf(val, sizeof(val), "-");
    if (strcasecmp(prop, "CurHealth") == 0 || strcasecmp(prop, "MaxHealth") == 0)
    {
        ResolvePlacedDestructibles();
        const float f = (float)atof(val);
        for (PlacedDestructibleState& d : g_placedDestructibles)
            if (d.lower == targetKey && d.alive)
            {
                if (strcasecmp(prop, "CurHealth") == 0) d.hp = f; else d.maxHp = f;
                checkpointf("GROUNDDMG SetProperty(\"%s\", %s, %.0f): building now %.0f/%.0f", target, prop, f, d.hp, d.maxHp);
                break;
            }
        for (PowerupStationState& st : g_stations)
            if (strcasecmp(st.name.c_str(), target) == 0 && st.alive)
            {
                if (strcasecmp(prop, "CurHealth") == 0) st.hitPoints = f; else st.maxHealth = f;
                checkpointf("CAMPOBJ1 SetProperty(\"%s\", %s, %.0f): droid now %.0f/%.0f", target, prop, f, st.hitPoints, st.maxHealth);
                break;
            }
    }
    if (!g_vehDisableOld && (strcasecmp(prop, "CurHealth") == 0 || strcasecmp(prop, "MaxHealth") == 0 || strcasecmp(prop, "DisableTime") == 0))
    {
        for (VehicleState& v : g_vehicles)
        {
            if (!v.alive || v.spawn < 0 || (size_t)v.spawn >= g_vehicleSpawns.size()) continue;
            if (strcasecmp(g_vehicleSpawns[(size_t)v.spawn].name.c_str(), target) != 0) continue;
            const float f = (float)atof(val);
            if (strcasecmp(prop, "CurHealth") == 0) v.hitPoints = f;
            else if (strcasecmp(prop, "MaxHealth") == 0) v.maxHpOverride = f;
            else v.disableTime = f;
            checkpointf("CAMPGEO1 SetProperty(\"%s\", %s, %g): vehicle \"%s\" hp %.0f disable %g", target, prop, (double)f, v.cls.c_str(), v.hitPoints, (double)v.disableTime);
        }
    }
    {
        static int s_ptOld = -1;
        if (s_ptOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_ptOld = strstr(ab, "postteamold") ? 1 : 0; }
        if (!s_ptOld && strcasecmp(prop, "Team") == 0)
        {
            ScriptSetPostTeam(targetKey, atoi(val));
            checkpointf("POSTTEAM SetProperty(\"%s\", Team, %d) -> the post's owner", target, atoi(val));
        }
        static int s_crOld = -1;
        if (s_crOld < 0) { char cb[512] = {}; if (FILE* cf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t cn = fread(cb, 1, sizeof(cb) - 1, cf); cb[cn] = 0; fclose(cf); } s_crOld = strstr(cb, "capregionold") ? 1 : 0; }
        if (!s_crOld && strcasecmp(prop, "CaptureRegion") == 0 && val != nullptr) ScriptSetPostCaptureRegion(targetKey, val);
    }
    g_instanceProps[targetKey][prop] = InstanceProp{ prop, val, numeric };
    {
        const int ci = CriticalSystemByName(target);
        std::string p = prop;
        while (!p.empty() && (p.back() == ' ' || p.back() == '\t')) p.pop_back();
        for (char& c : p) c = (char)tolower((unsigned char)c);
        const float fv = (float)atof(val);
        if (ci >= 0)
        {
            CriticalSystemState& s = g_criticalSystems[(size_t)ci];
            float old = 0.0f; bool have = false;
            if (p == "curshield") { old = s.sysShield; have = true; s.sysShield = fv; }
            else if (p == "maxshield") s.sysMaxShield = fv;
            else if (p == "addshield") s.sysAddShield = fv;
            if (have && !g_shieldPropOldDbg && old != fv) FireObjectDamageName(target, old - fv);
        }
        else if (p == "curshield" || p == "maxshield" || p == "addshield")
        {
            float oc = 0.0f, om = 0.0f, oa = 0.0f;
            const bool have = (p == "curshield") && ShieldObjGet(target, oc, om, oa);
            ShieldObjSetProp(target, p.c_str(), fv);
            if (have && !g_shieldPropOldDbg && oc != fv) FireObjectDamageName(target, oc - fv);
        }
    }
    checkpointf("AIGOALS SetProperty(\"%s\", \"%s\", \"%s\")", target, prop, val);
    return 0;
}

static int Lua_SetUberMode(lua_State* L) { g_uberMode = lua_isnumber(L, 1) && lua_tonumber(L, 1) != 0.0; return 0; }
static int Lua_SetSpawnDelay(lua_State* L)
{
    const float d = (float)luaL_checknumber(L, 1), v = (float)luaL_checknumber(L, 2);
    for (int t = 1; t < 3; ++t) { g_spawnClock[t].cycleDelay = d; g_spawnClock[t].slotDelay = v; }
    checkpointf("M509 SetSpawnDelay(%.2f, %.2f)", d, v);
    return 0;
}
static int Lua_SetSpawnDelayTeam(lua_State* L)
{
    const float d = (float)luaL_checknumber(L, 1), v = (float)luaL_checknumber(L, 2);
    const int t = (int)luaL_checknumber(L, 3);
    if (t >= 0 && t < 8) { g_spawnClock[t].cycleDelay = d; g_spawnClock[t].slotDelay = v; }
    return 0;
}

struct CampObjective { std::string text, popup; int team = 0; int state = 0; };
static std::vector<CampObjective> g_campObjectives;
static float g_campObjUpdatedOn = -1.0f, g_campObjUpdatedOff = -1.0f;
static void CampObjSetState(const char* text, int state)
{
    if (text == nullptr) return;
    for (CampObjective& o : g_campObjectives)
        if (o.text == text)
        {
            if (state == 1 && o.state != 1)
            {
                const bool inWorld = g_playerAliveForAI && !UiSpawnFlowActive() && MissionClockSec() > 0.0f;
                if (inWorld) { g_campObjUpdatedOn = MissionClockSec() + 0.25f; g_campObjUpdatedOff = MissionClockSec() + 6.0f; }
                checkpointf("CAMPOBJ \"%s\" active at %.1f s - reminder %s", text, MissionClockSec(), inWorld ? "shown (in the world)" : "not shown (map not small)");
            }
            o.state = state;
            return;
        }
}
static int Lua_ActivateObjective(lua_State* L)
{
    checkpointf("MILESTONE 62 - real ActivateObjective(\"%s\")", lua_isstring(L, 1) ? lua_tostring(L, 1) : "?");
    CampObjSetState(lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr, 1);
    return 0;
}
static int Lua_CompleteObjective(lua_State* L)
{
    checkpointf("MILESTONE 62 - real CompleteObjective(\"%s\")", lua_isstring(L, 1) ? lua_tostring(L, 1) : "?");
    CampObjSetState(lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr, 2);
    return 0;
}
static int Lua_AddMissionObjective(lua_State* L)
{
    checkpointf("MILESTONE 62 - real AddMissionObjective(team=%d, \"%s\")",
        (int)lua_tonumber(L, 1), lua_isstring(L, 2) ? lua_tostring(L, 2) : "?");
    static lua_State* s_forState = nullptr;
    if (L != s_forState) { s_forState = L; g_campObjectives.clear(); g_campObjUpdatedOn = g_campObjUpdatedOff = -1.0f; }
    if (lua_isstring(L, 2))
    {
        const std::string t = lua_tostring(L, 2);
        bool dup = false; for (const CampObjective& o : g_campObjectives) if (o.text == t) dup = true;
        if (!dup) { CampObjective o; o.text = t; o.popup = lua_isstring(L, 3) ? lua_tostring(L, 3) : ""; o.team = (int)lua_tonumber(L, 1); g_campObjectives.push_back(o); }
    }
    return 0;
}
static int Lua_NoOp(lua_State* L) { (void)L; return 0; }

struct AIGoalEntry
{
    int handle;
    std::string type;
    float weight;
    std::string target;
    int targetHandle = 0;
    int targetHandle2 = 0;
};
static std::map<int, std::vector<AIGoalEntry>> g_aiGoalsByTeam;
static int g_nextAIGoalHandle = 1;
static int g_aiGoalsVersion = 0;

static int Lua_AddAIGoal(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);
    const char* goalType = lua_isstring(L, 2) ? lua_tostring(L, 2) : "?";
    float weight = lua_isnumber(L, 3) ? (float)lua_tonumber(L, 3) : 1.0f;
    std::string target;
    if (lua_gettop(L) >= 4 && lua_isstring(L, 4)) target = lua_tostring(L, 4);
    int th1 = 0, th2 = 0;
    for (int a = 4; a <= 5 && a <= lua_gettop(L); ++a)
    {
        if (lua_type(L, a) != LUA_TLIGHTUSERDATA) continue;
        const int h = (int)(uintptr_t)lua_touserdata(L, a);
        if (a == 4) th1 = h; else th2 = h;
    }
    int handle = g_nextAIGoalHandle++;
    g_aiGoalsByTeam[team].push_back(AIGoalEntry{ handle, goalType, weight, target, th1, th2 });
    ++g_aiGoalsVersion;
    checkpointf("MILESTONE 63 - real AddAIGoal(team=%d, \"%s\", weight=%.1f, target=\"%s\", object=%d/%d) -> handle %d",
        team, goalType, weight, target.c_str(), th1, th2, handle);
    lua_pushnumber(L, (lua_Number)handle);
    return 1;
}

static int Lua_ClearAIGoals(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);
    g_aiGoalsByTeam[team].clear();
    ++g_aiGoalsVersion;
    checkpointf("MILESTONE 63 - real ClearAIGoals(team=%d)", team);
    return 0;
}

static int Lua_DeleteAIGoal(lua_State* L)
{
    int handle = (int)lua_tonumber(L, 1);
    for (auto& kv : g_aiGoalsByTeam)
    {
        std::vector<AIGoalEntry>& goals = kv.second;
        for (size_t i = 0; i < goals.size(); ++i)
        {
            if (goals[i].handle == handle) { goals.erase(goals.begin() + (long)i); ++g_aiGoalsVersion; break; }
        }
    }
    checkpointf("MILESTONE 63 - real DeleteAIGoal(handle=%d)", handle);
    return 0;
}

static void FireCommandPostEvent(const std::vector<int>& refs, const char* cpName)
{
    if (&refs == &g_onFinishCaptureRefs) CampFireFinishCaptureName(cpName);
    if (g_missionLuaState == nullptr || refs.empty()) return;
    lua_State* L = g_missionLuaState;
    for (int ref : refs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        lua_pushstring(L, cpName);
        if (lua_pcall(L, 1, 0, 0) != 0)
        {
            const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
            checkpointf("MILESTONE 62 - real command-post event callback error: %s", err);
            lua_pop(L, 1);
        }
    }
}

static int GetAIUnitTeamByHandle(void* handle);

static int Lua_GetCharacterTeam(lua_State* L)
{
    void* handle = ReadCharacter(L, 1);
    int team = -1;
    if (handle != nullptr && handle == g_playerSoldierForScripts) team = g_playerTeamForScripts;
    else if (handle != nullptr) team = GetAIUnitTeamByHandle(handle);
    lua_pushnumber(L, (lua_Number)team);
    return 1;
}

static void FireCharacterDeathEvent(const std::vector<int>& refs, void* character, void* killer = nullptr)
{
    if (g_missionLuaState == nullptr || refs.empty()) return;
    lua_State* L = g_missionLuaState;
    for (int ref : refs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        PushCharacter(L, character);
        if (killer != nullptr) PushCharacter(L, killer);
        else lua_pushnil(L);
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
            checkpointf("MILESTONE 63 - real OnCharacterDeath callback error: %s", err);
            lua_pop(L, 1);
        }
    }
}

static void FireTicketCountChangeEvent(int team, int newCount)
{
    if (g_missionLuaState == nullptr || g_onTicketCountChangeRefs.empty()) return;
    lua_State* L = g_missionLuaState;
    for (int ref : g_onTicketCountChangeRefs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        lua_pushnumber(L, (lua_Number)team);
        lua_pushnumber(L, (lua_Number)newCount);
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
            checkpointf("MILESTONE 63 - real OnTicketCountChange callback error: %s", err);
            lua_pop(L, 1);
        }
    }
}

static float g_soldierMaxHealth = 400.0f;
static const float REAL_DROIDEKA_MAX_HEALTH = 550.0f;
static const float REAL_DROIDEKA_WALK_SPEED = 2.5f;
static const float REAL_DROIDEKA_BALL_MOVE_SPEED    = 6.0f;
static const float REAL_DROIDEKA_BALL_SPRINT_BOOST  = 2.0f;
static const float REAL_DROIDEKA_ROLL_SPEED = REAL_DROIDEKA_BALL_MOVE_SPEED * REAL_DROIDEKA_BALL_SPRINT_BOOST;
static const float REAL_DROIDEKA_FOLD_TIME = 31.0f / 30.0f;
static const float REAL_DROIDEKA_UNFOLD_TIME = 101.0f / 30.0f;
static const float REAL_DROIDEKA_MAX_TURN          = 1.25f;
static const float REAL_DROIDEKA_BALL_TURN         = 2.0f;
static const float REAL_DROIDEKA_BALL_STOPPED_TURN = 2.5f;
static const float REAL_DROIDEKA_BALL_SPRINT_TURN  = 1.0f;
static const float REAL_DROIDEKA_ACCEL             = 20.0f;
static const float REAL_DROIDEKA_BALL_ACCEL        = 100.0f;
static const float REAL_DROIDEKA_ENERGY_BAR        = 100.0f;
static const float REAL_DROIDEKA_ENERGY_RESTORE    = 10.0f;
static const float REAL_DROIDEKA_ENERGY_RESTORE_IDLE = 15.0f;
static const float REAL_DROIDEKA_ENERGY_DRAIN_SPRINT = 30.0f;
static const float REAL_DROIDEKA_ENERGY_MIN_SPRINT = 30.0f;
static const float DROIDEKA_ROLL_TIME   = 0.50f;
static const float DROIDEKA_UNROLL_TIME = 1.66f;
static float g_playerHeroMaxHealth = 0.0f;
static float g_playerClassMaxHealth = 0.0f;
static bool PlayerHpOldDbg()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0;
        char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "playerhpold")) s_old = 1; }
    }
    return s_old != 0;
}
static bool PlayerHpDbg()
{
    static int s_on = -1;
    if (s_on < 0)
    {
        s_on = 0;
        char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "playerhp")) s_on = 1; }
    }
    return s_on != 0;
}
static float PlayerMaxHealthFor(bool droideka)
{
    if (g_playerHeroMaxHealth > 0.0f) return g_playerHeroMaxHealth;
    if (!PlayerHpOldDbg() && g_playerClassMaxHealth > 0.0f) return g_playerClassMaxHealth;
    return droideka ? REAL_DROIDEKA_MAX_HEALTH : g_soldierMaxHealth;
}
static void LogPlayerMaxHealth(const char* where, const std::string& cls, bool droideka)
{
    if (!PlayerHpDbg()) return;
    float cm = 0.0f;
    auto it = g_unitClassLoadout.find(cls);
    if (it != g_unitClassLoadout.end()) cm = it->second.classMaxHealth;
    checkpointf("PLAYERHP %s class \"%s\" classMaxHealth %.0f shared %.0f -> player max %.0f%s%s",
                where, cls.c_str(), cm, g_soldierMaxHealth, PlayerMaxHealthFor(droideka),
                PlayerHpOldDbg() ? " [playerhpold]" : "", droideka ? " (droideka)" : "");
}
static float g_soldierMaxSpeed = 7.0f;
static float g_soldierMaxStrafeSpeed = 5.25f;
static float g_soldierJumpForwardSpeedFactor = 1.3f;
static float g_soldierJumpStrafeSpeedFactor  = 1.0f;
static float g_soldierMaxTurnSpeed = 5.0f;
static float g_soldierMaxPitchSpeed = 1.0f;
static float g_soldierAcceleration = 70.0f;
static float g_soldierJumpHeight = 1.78f;

static float BlasterBonus(const WeaponStats& w, float d)
{
    if (!(g_bonusDmgTeam > 0 && GcTeamBonus(g_bonusDmgTeam, GCB_BLASTERS))) return d;
    static int s_n = 0;
    if (s_n < 6 && w.ordBonusAmplification > 0.0f) { ++s_n; checkpointf("GALCON5 advanced_blasters: team %d %s %.1f -> %.1f (BonusAmplification %.2f)", g_bonusDmgTeam, w.name.c_str(), d, d + w.ordBonusAmplification * d, w.ordBonusAmplification); }
    return d + w.ordBonusAmplification * d;
}
static float RealChargedMaxDamage(const WeaponStats& w, float chargeStrength)
{
    if (!w.hasNextCharge || w.nextChargeDamage <= 0.0f || chargeStrength <= 0.0f)
        return BlasterBonus(w, w.maxDamage);
    const float t = (w.nextChargeLevel > 0.0001f)
                  ? fminf(1.0f, chargeStrength / w.nextChargeLevel) : 1.0f;
    return BlasterBonus(w, w.maxDamage + (w.nextChargeDamage - w.maxDamage) * t);
}

static float RealDamageAtFlightTime(const WeaponStats& w, float flightSec)
{
    if (w.finalDamage < 0.0f) return BlasterBonus(w, w.maxDamage);
    if (w.damageTransitionDelay < 0.0f) return BlasterBonus(w, w.maxDamage);
    if (flightSec <= w.damageTransitionDelay) return BlasterBonus(w, w.maxDamage);
    if (w.damageTransitionPeriod <= 0.0001f) return BlasterBonus(w, w.finalDamage);
    float t = (flightSec - w.damageTransitionDelay) / w.damageTransitionPeriod;
    if (t > 1.0f) t = 1.0f;
    return BlasterBonus(w, w.maxDamage + (w.finalDamage - w.maxDamage) * t);
}

static float g_soldierSprintAccelerateTime = 0.35f;

static float g_soldierEnergyBar = 120.0f;
static float g_soldierEnergyRestore = 10.0f;
static float g_soldierEnergyRestoreIdle = 15.0f;
static float g_playerHeroEnergyBar = 0.0f, g_playerHeroEnergyRestore = 0.0f, g_playerHeroEnergyRestoreIdle = 0.0f;
static float g_playerHeroEnergyDrainSprint = 0.0f, g_playerHeroEnergyMinSprint = 0.0f;
static float g_playerHeroMaxSpeed = 0.0f, g_playerHeroMaxStrafe = 0.0f, g_playerHeroMaxTurn = 0.0f, g_playerHeroJumpHeight = 0.0f;
static float PlayerMaxSpeed() { return g_playerHeroMaxSpeed > 0.0f ? g_playerHeroMaxSpeed : g_soldierMaxSpeed; }
static float PlayerMaxStrafeSpeed() { return g_playerHeroMaxStrafe > 0.0f ? g_playerHeroMaxStrafe : g_soldierMaxStrafeSpeed; }
static float PlayerMaxTurnSpeed() { return g_playerHeroMaxTurn > 0.0f ? g_playerHeroMaxTurn : g_soldierMaxTurnSpeed; }
static float PlayerJumpHeight() { return g_playerHeroJumpHeight > 0.0f ? g_playerHeroJumpHeight : g_soldierJumpHeight; }
static float PlayerEnergyBarFor(bool droideka)
{
    if (g_playerHeroEnergyBar > 0.0f) return g_playerHeroEnergyBar;
    return droideka ? REAL_DROIDEKA_ENERGY_BAR : g_soldierEnergyBar;
}
static float g_soldierEnergyDrainSprint = 20.0f;
static float g_soldierEnergyMinSprint = 20.0f;
static float g_soldierEnergyCostRoll = 25.0f;
static float g_soldierRollSpeedFactor = 1.5f;
static float g_soldierEnergyCostJump = 0.0f;

WeaponStats g_playerWeapon;
bool g_playerWeaponValid = false;
static WeaponStats g_baseWeaponDefaults;
static bool g_playerChargedShot = false;
static const WeaponStats& PlayerWeapon()
{
    if (g_playerChargedShot && g_playerWeaponValid && g_playerWeapon.charged) return *g_playerWeapon.charged;
    return g_playerWeaponValid ? g_playerWeapon : g_baseWeaponDefaults;
}
static bool g_boltRangeOld = false;
static float PlayerShotReach()
{
    const WeaponStats& w = PlayerWeapon();
    if (g_boltRangeOld || w.ordLifeSpan <= 0.0001f || w.boltVelocity <= 0.1f) return w.maxRange;
    const float fly = w.ordLifeSpan * w.boltVelocity;
    return fly > w.maxRange ? fly : w.maxRange;
}

static float PlayerClipSize()
{
    return PlayerWeapon().roundsPerClip;
}
static bool PlayerWeaponIsUnlimited() { return PlayerWeapon().roundsPerClip <= 0.0f; }
static float PlayerReloadTime()
{
    const float t = PlayerWeapon().reloadTime;
    return (t > 0.0f) ? t : g_baseWeaponDefaults.reloadTime;
}

static float g_weaponSpreadPerShot = 0.75f;
static float g_weaponSpreadRecoverRate = 2.0f;
static float g_weaponSpreadThreshold = 3.0f;
static float g_weaponSpreadLimit = 1.25f;

struct ControlSpeedRow { std::string name; float thrust, strafe, turn; };
static std::vector<ControlSpeedRow> g_soldierControlSpeed = {
    {"stand", 1.00f, 1.00f, 1.00f}, {"crouch", 0.70f, 0.60f, 1.00f},
    {"prone", 0.30f, 0.20f, 0.50f}, {"sprint", 1.50f, 0.50f, 0.35f},
    {"jet", 0.30f, 0.30f, 1.00f}, {"jump", 0.03f, 0.03f, 0.35f},
    {"roll", 0.02f, 0.02f, 0.35f}, {"tumble", 0.00f, 0.00f, 0.10f},
};
static const ControlSpeedRow& GetControlSpeedRow(const char* name)
{
    for (const ControlSpeedRow& r : g_soldierControlSpeed) if (r.name == name) return r;
    return g_soldierControlSpeed[0];
}
static std::vector<ControlSpeedRow> g_playerControlSpeed;
static const ControlSpeedRow& PlayerControlSpeedRow(const char* name)
{
    if (!g_sprintOldDbg)
        for (const ControlSpeedRow& r : g_playerControlSpeed) if (r.name == name) return r;
    return GetControlSpeedRow(name);
}
static float PlayerSprintThrust() { return PlayerControlSpeedRow("sprint").thrust; }
static void PlayerBuildControlSpeed(const UnitLoadout& lo, const std::string& cls)
{
    g_playerControlSpeed.clear();
    for (size_t i = 0; i < lo.classControlSpeed.size(); ++i)
    {
        char nameBuf[64]; float t = 0.0f, s = 0.0f, tu = 0.0f;
        if (sscanf(lo.classControlSpeed[i].c_str(), "%63s %f %f %f", nameBuf, &t, &s, &tu) != 4) continue;
        bool replaced = false;
        for (ControlSpeedRow& r : g_playerControlSpeed)
            if (r.name == nameBuf) { r.thrust = t; r.strafe = s; r.turn = tu; replaced = true; break; }
        if (!replaced) g_playerControlSpeed.push_back({ std::string(nameBuf), t, s, tu });
    }
    checkpointf("HEROSPRINT class \"%s\": %u ControlSpeed row(s) - sprint %.2f/%.2f/%.2f, stand %.2f (com_inf_default sprint %.2f)",
                cls.c_str(), (unsigned)g_playerControlSpeed.size(), PlayerSprintThrust(), PlayerControlSpeedRow("sprint").strafe,
                PlayerControlSpeedRow("sprint").turn, PlayerControlSpeedRow("stand").thrust, GetControlSpeedRow("sprint").thrust);
}

static const CRCChecksum ANIM_IDLE = 4218981781u;
static const CRCChecksum ANIM_WALK_FWD = 0x9ae2abbdu;
static const CRCChecksum ANIM_RUN_FWD = 0x0f0f4e11u;
static const CRCChecksum ANIM_RUN_BWD = 0x152339e0u;
static const CRCChecksum ANIM_SPRINT = 0x2a9a0de0u;
static const CRCChecksum ANIM_JUMP = 0x1e0246c2u;
static const CRCChecksum ANIM_FALL = 0x2af16969u;
static const CRCChecksum ANIM_DEATH_FORWARD  = 0xba4de121u;
static const CRCChecksum ANIM_DEATH_BACKWARD = 0xfd77eff5u;
static const CRCChecksum ANIM_DEATH_LEFT     = 0x06bebc40u;
static const CRCChecksum ANIM_DEATH_RIGHT    = 0xcd52e231u;

static const float REAL_SPAWN_DELAY_BASE    = 10.0f;
static const float REAL_SPAWN_DELAY_STAGGER = 0.25f;

static const CRCChecksum ANIM_LANDHARD = 0x696769e5u;
static const CRCChecksum ANIM_LANDSOFT = 0x149c80c2u;

static const CRCChecksum ANIM_SHOOT = 0x484c0f7bu;
static const CRCChecksum ANIM_RELOAD = 0xb6471d57u;

static const CRCChecksum ANIM_CROUCH_IDLE      = CRC::CalcLowerCRC("human_rifle_crouch_idle_emote_full");
static const CRCChecksum ANIM_CROUCH_WALK_FWD  = CRC::CalcLowerCRC("human_rifle_crouch_walkforward");
static const CRCChecksum ANIM_CROUCH_WALK_BWD  = CRC::CalcLowerCRC("human_rifle_crouch_walkbackward");
static const CRCChecksum ANIM_CROUCH_SHOOT     = CRC::CalcLowerCRC("human_rifle_crouch_shoot_full");
static const CRCChecksum ANIM_CROUCH_RELOAD    = CRC::CalcLowerCRC("human_rifle_crouch_reload_full");
static const CRCChecksum ANIM_DIVE_FORWARD     = CRC::CalcLowerCRC("human_rifle_diveforward");

static const CRCChecksum ANIM_WALK_FWD_ALERT = CRC::CalcLowerCRC("human_rifle_standalert_walkforward");
static const CRCChecksum ANIM_RUN_FWD_ALERT = CRC::CalcLowerCRC("human_rifle_standalert_runforward");

static float GetAnimBlendTime(CRCChecksum anim)
{
    if (anim == ANIM_JUMP) return 0.4f;
    if (anim == ANIM_FALL) return 0.8f;
    if (anim == ANIM_LANDHARD || anim == ANIM_LANDSOFT) return 0.05f;
    if (anim == ANIM_SHOOT) return 0.02f;
    if (anim == ANIM_RELOAD) return 0.5f;
    return 0.15f;
}

enum SoldierAimType { AIMTYPE_HEAD, AIMTYPE_TORSO };

static SoldierAimType AimTypeForAnim(CRCChecksum anim)
{
    if (anim == ANIM_WALK_FWD_ALERT || anim == ANIM_RUN_FWD_ALERT) return AIMTYPE_TORSO;
    return AIMTYPE_HEAD;
}

static Vector3 MuzzleWorldPos(const Vector3& instPos, const Vector4& instRot,
                              const ModelData& md, float fallbackHeight)
{
    if (!md.hpWeaponsValid)
    {
        Vector3 p = instPos; p.m_Y += fallbackHeight; return p;
    }
    const Vector3 off = QuatRotateVector(instRot, md.hpWeapons.position);
    return Vector3(instPos.m_X + off.m_X, instPos.m_Y + off.m_Y, instPos.m_Z + off.m_Z);
}

static Vector3 WeaponFireWorldPos(const Vector3& instPos, const Vector4& instRot,
                                  const ModelData& bodyMd, const ModelData* weaponMd,
                                  float fallbackHeight)
{
    const Vector3 grip = MuzzleWorldPos(instPos, instRot, bodyMd, fallbackHeight);
    if (!bodyMd.hpWeaponsValid || weaponMd == nullptr || !weaponMd->hpFireValid) return grip;
    const Vector4 weaponRot = QuatMultiply(instRot, bodyMd.hpWeapons.rotation);
    const Vector3 tip = QuatRotateVector(weaponRot, weaponMd->hpFire);
    return Vector3(grip.m_X + tip.m_X, grip.m_Y + tip.m_Y, grip.m_Z + tip.m_Z);
}

Vector4 ModelQuatFromFacingYaw(float facingYaw)
{
    const float modelYaw = facingYaw + 3.14159265f;
    const float h = modelYaw * 0.5f;
    return Vector4(0.0f, sinf(h), 0.0f, cosf(h));
}

static bool AnimLoops(CRCChecksum anim)
{
    return anim != ANIM_JUMP && anim != ANIM_LANDHARD && anim != ANIM_LANDSOFT
        && anim != ANIM_DIVE_FORWARD
        && anim != ANIM_DEATH_FORWARD && anim != ANIM_DEATH_BACKWARD
        && anim != ANIM_DEATH_LEFT && anim != ANIM_DEATH_RIGHT;
}

static const CRCChecksum HP_WEAPONS_BONE_CRC = CRC::CalcLowerCRC("hp_weapons");
static const CRCChecksum L_HAND_BONE_CRC = CRC::CalcLowerCRC("bone_l_hand");

static const AnimationBank* g_soldierAnimBank0 = nullptr;
static const AnimationBank* g_soldierAnimBank1 = nullptr;
static const AnimationBank* g_humanBank4 = nullptr;
extern const CRCChecksum ANIM_MINIGUN_9POSE = CRC::CalcLowerCRC("human_minigun_9pose");
CRCChecksum g_riderClipByPlaced[4096];
static const AnimationBank* g_droidekaAnimBank = nullptr;
static const CRCChecksum ANIM_DROIDEKA_IDLE      = CRC::CalcLowerCRC("idle");
static const CRCChecksum ANIM_DROIDEKA_DEATH     = CRC::CalcLowerCRC("death01");
static const CRCChecksum ANIM_DROIDEKA_ROLL      = CRC::CalcLowerCRC("roll");
static const CRCChecksum ANIM_DROIDEKA_FOLD      = CRC::CalcLowerCRC("fold");
static const CRCChecksum ANIM_DROIDEKA_UNFOLD    = CRC::CalcLowerCRC("unfold");
static const CRCChecksum ANIM_DROIDEKA_WALK      = CRC::CalcLowerCRC("walk_leftfoot_rightfoot");
static const CRCChecksum ANIM_DROIDEKA_TURNLEFT  = CRC::CalcLowerCRC("turnl");
static const CRCChecksum ANIM_DROIDEKA_TURNRIGHT = CRC::CalcLowerCRC("turnr");
static const CRCChecksum ANIM_DROIDEKA_WALK_R_L   = CRC::CalcLowerCRC("walk_rightfoot_leftfoot");
static const CRCChecksum ANIM_DROIDEKA_IDLE_TO_L  = CRC::CalcLowerCRC("idle_to_leftfoot");
static const CRCChecksum ANIM_DROIDEKA_L_TO_IDLE  = CRC::CalcLowerCRC("leftfoot_to_idle");
static const CRCChecksum ANIM_DROIDEKA_R_TO_IDLE  = CRC::CalcLowerCRC("rightfoot_to_idle");
static float DekaTableClipRate(CRCChecksum a)
{
    return (a == ANIM_DROIDEKA_IDLE_TO_L || a == ANIM_DROIDEKA_WALK
            || a == ANIM_DROIDEKA_WALK_R_L || a == ANIM_DROIDEKA_L_TO_IDLE || a == ANIM_DROIDEKA_R_TO_IDLE) ? kDekaTableClipRate : 1.0f;
}
static bool PlayerAnimLoops(CRCChecksum anim)
{
    if (anim == ANIM_DROIDEKA_DEATH || anim == ANIM_DROIDEKA_FOLD || anim == ANIM_DROIDEKA_UNFOLD) return false;
    if (anim == ANIM_DROIDEKA_WALK || anim == ANIM_DROIDEKA_WALK_R_L || anim == ANIM_DROIDEKA_IDLE_TO_L
        || anim == ANIM_DROIDEKA_L_TO_IDLE || anim == ANIM_DROIDEKA_R_TO_IDLE) return false;
    return AnimLoops(anim);
}
static const AnimationBank* g_soldierAnimBank2 = nullptr;
