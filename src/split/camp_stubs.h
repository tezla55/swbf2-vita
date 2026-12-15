#pragma once

static std::map<std::string, int> g_campPoolCount;
static int  g_campWalkerCount = 0, g_campWalkerLegPairs = 0, g_campWalkerBlends = 0, g_campWalkerBlendUnits = 0, g_campDroidekaCount = 0;
static float g_campArtistHeapStolen = 0.0f;
static int  g_campWorldExtents = 0;
static float g_campMaxCollisionDistance = 0.0f;
static float g_campParticleLODBias = 0.0f;
static bool g_campDenseEnvironment = false, g_campDenseEnvironmentSet = false;
static std::map<int, float> g_campTeamAggressiveness;
static bool g_campAllowBlindJetJumps = true;
static bool g_campGroundFlyerMap = false;
static int  g_campNumBirdTypes = 0, g_campNumFishTypes = 0;
struct CampParticleType { float size = 0.0f; std::string texture; };
static CampParticleType g_campBirdTypes[3], g_campFishTypes[3];
static std::map<std::string, std::string> g_campSoundEffects;
struct CampSoundScale { std::string group, parameter; float scale = 1.0f; };
static std::vector<CampSoundScale> g_campSoundScales;
static float g_campDopplerFactor = 1.0f;
static float g_campSpawnDisplayGain = -1.0f, g_campSpawnDisplayFade = -1.0f;
static bool g_campFlyerShadowsDisabled = false;
static int  g_campScriptControlMode = 0;
static std::map<int, int> g_campButtonFunction;
static std::map<uintptr_t, float> g_campAIDamageThresholdHandle;

struct CampAsteroidField
{
    std::string kind;
    std::string regionPath;
    std::string cls;
    int count = 0;
    float density = 0.0f;
    float minX = 0.0f, minY = 0.0f, minZ = 0.0f, maxX = 0.0f, maxY = 0.0f, maxZ = 0.0f;
};
static std::vector<CampAsteroidField> g_campAsteroidFields;

static bool CampStubOld(const char* call)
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

static bool CampLuaNumber(lua_State* L, int i, double& out)
{
    if (lua_gettop(L) < i || !lua_isnumber(L, i)) return false;
    out = (double)lua_tonumber(L, i);
    return true;
}
static bool CampLuaString(lua_State* L, int i, std::string& out)
{
    if (lua_gettop(L) < i || !lua_isstring(L, i)) return false;
    out = lua_tostring(L, i);
    return true;
}

static int CampLua_SetPS2ModelMemory(lua_State* L)
{
    if (CampStubOld("SetPS2ModelMemory")) return 0;
    double v = 0;
    if (CampLuaNumber(L, 1, v)) checkpointf("CAMPSTUBS SetPS2ModelMemory(%.0f): retail reads and ignores it (pool sized at boot)", v);
    return 0;
}
static int CampLua_SetWorldExtents(lua_State* L)
{
    if (CampStubOld("SetWorldExtents")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    if ((int)v > 0) g_campWorldExtents = (int)v;
    checkpointf("CAMPSTUBS SetWorldExtents(%d): recorded (the port's bounds come from the loaded terrain)", g_campWorldExtents);
    return 0;
}
static int CampLua_StealArtistHeap(lua_State* L)
{
    if (CampStubOld("StealArtistHeap")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campArtistHeapStolen += (float)v;
    checkpointf("CAMPSTUBS StealArtistHeap(%.0f): recorded (this port has one fixed heap)", v);
    return 0;
}
static int CampLua_SetTeamAggressiveness(lua_State* L)
{
    if (CampStubOld("SetTeamAggressiveness")) return 0;
    double team = 0, f = 0;
    if (!CampLuaNumber(L, 1, team) || !CampLuaNumber(L, 2, f)) return 0;
    g_campTeamAggressiveness[(int)team] = (float)f;
    checkpointf("CAMPSTUBS SetTeamAggressiveness(%d, %.2f): stored (retail reads it nowhere else)", (int)team, (float)f);
    return 0;
}
static int CampLua_SetAllowBlindJetJumps(lua_State* L)
{
    if (CampStubOld("SetAllowBlindJetJumps")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campAllowBlindJetJumps = v != 0.0;
    checkpointf("CAMPSTUBS SetAllowBlindJetJumps(%d): stored (the port's AI has no blind jet-jump path)", g_campAllowBlindJetJumps ? 1 : 0);
    return 0;
}
static int CampLua_SetDenseEnvironment(lua_State* L)
{
    if (CampStubOld("SetDenseEnvironment")) return 0;
    bool dense = false;
    if (lua_gettop(L) >= 1 && lua_isstring(L, 1))
    {
        const std::string s = lua_tostring(L, 1);
        if (strcasecmp(s.c_str(), "true") == 0) dense = true;
        else if (strcasecmp(s.c_str(), "false") == 0) dense = false;
        else dense = lua_toboolean(L, 1) != 0;
    }
    else dense = lua_gettop(L) >= 1 && lua_toboolean(L, 1) != 0;
    g_campDenseEnvironment = dense; g_campDenseEnvironmentSet = true;
    checkpointf("CAMPSTUBS SetDenseEnvironment(%s): stored (the port has no dense-environment attack-pattern switch)", dense ? "true" : "false");
    return 0;
}
static int CampLua_SetDefenderSnipeRange(lua_State* L)
{
    (void)L;
    return 0;
}
static int CampLua_SetMemoryPoolSize(lua_State* L)
{
    if (CampStubOld("SetMemoryPoolSize")) return 0;
    std::string name;
    double count = 0;
    if (!CampLuaString(L, 1, name) || !CampLuaNumber(L, 2, count)) return 0;
    const int args = lua_gettop(L);
    int n = (int)count;
    if (args >= 3) { double c2 = 0; if (CampLuaNumber(L, 3, c2)) n = (int)c2; }
    else if (strcasecmp(name.c_str(), "EntityLight") == 0) n += 60;
    g_campPoolCount[name] = n;
    if (strcasecmp(name.c_str(), "Weapon") == 0)
    {
        if (g_campPoolCount["AmmoCounter"] < n) g_campPoolCount["AmmoCounter"] = n;
        if (g_campPoolCount["EnergyBar"] < n) g_campPoolCount["EnergyBar"] = n;
    }
    checkpointf("CAMPSTUBS SetMemoryPoolSize(\"%s\", %d): recorded (the Vita's pools are fixed at build time)", name.c_str(), n);
    return 0;
}
static int CampLua_ClearWalkers(lua_State* L)
{
    (void)L;
    if (CampStubOld("ClearWalkers")) return 0;
    g_campWalkerCount = g_campWalkerLegPairs = g_campWalkerBlends = g_campWalkerBlendUnits = g_campDroidekaCount = 0;
    checkpointf("CAMPSTUBS ClearWalkers(): the five walker pools recorded at 0");
    return 0;
}
static int CampLua_AddWalkerType(lua_State* L)
{
    if (CampStubOld("AddWalkerType")) return 0;
    double legPairs = 0, count = 0;
    if (!CampLuaNumber(L, 1, legPairs) || !CampLuaNumber(L, 2, count)) return 0;
    const int lp = (int)legPairs, c = (int)count;
    const int blends = (lp + 1) * c;
    if (lp > 0)
    {
        g_campWalkerCount += c; g_campWalkerLegPairs += c * lp;
        g_campWalkerBlends += blends; g_campWalkerBlendUnits += blends * 3;
    }
    else g_campDroidekaCount += c;
    checkpointf("CAMPSTUBS AddWalkerType(%d, %d): walker %d legPair %d blend %d blendUnit %d droideka %d (recorded)",
        lp, c, g_campWalkerCount, g_campWalkerLegPairs, g_campWalkerBlends, g_campWalkerBlendUnits, g_campDroidekaCount);
    return 0;
}
static int CampLua_SetGroundFlyerMap(lua_State* L)
{
    if (CampStubOld("SetGroundFlyerMap")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campGroundFlyerMap = v != 0.0;
    checkpointf("CAMPSTUBS SetGroundFlyerMap(%d): stored (the port's flyer AI has no ground-flyer-map branch)", g_campGroundFlyerMap ? 1 : 0);
    return 0;
}
static int CampLua_SetNumFishTypes(lua_State* L)
{
    if (CampStubOld("SetNumFishTypes")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    int n = (int)v;
    if (n > 3) n = 3; else if (n < 0) n = 0;
    g_campNumFishTypes = n;
    checkpointf("CAMPSTUBS SetNumFishTypes(%d): recorded (this port draws no fish)", n);
    return 0;
}
static int CampLua_SetFishType(lua_State* L)
{
    if (CampStubOld("SetFishType")) return 0;
    double i = 0, size = 0; std::string tex;
    if (!CampLuaNumber(L, 1, i) || !CampLuaNumber(L, 2, size) || !CampLuaString(L, 3, tex)) return 0;
    if ((int)i >= 0 && (int)i < g_campNumFishTypes)
    {
        g_campFishTypes[(int)i].size = (float)size;
        g_campFishTypes[(int)i].texture = tex;
    }
    checkpointf("CAMPSTUBS SetFishType(%d, %.2f, \"%s\"): recorded (this port draws no fish)", (int)i, (float)size, tex.c_str());
    return 0;
}
static int CampLua_SetMaxCollisionDistance(lua_State* L)
{
    if (CampStubOld("SetMaxCollisionDistance")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campMaxCollisionDistance = (float)v;
    checkpointf("CAMPSTUBS SetMaxCollisionDistance(%.2f): recorded (the port's collision has no distance cap)", (float)v);
    return 0;
}
static int CampLua_SetParticleLODBias(lua_State* L)
{
    if (CampStubOld("SetParticleLODBias")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campParticleLODBias = (float)v;
    checkpointf("CAMPSTUBS SetParticleLODBias(%.2f): recorded (the port's particle pass has no distance bias)", (float)v);
    return 0;
}
static int CampLua_SetNumBirdTypes(lua_State* L)
{
    if (CampStubOld("SetNumBirdTypes")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    int n = (int)v;
    if (n > 3) n = 3; else if (n < 0) n = 0;
    g_campNumBirdTypes = n;
    checkpointf("CAMPSTUBS SetNumBirdTypes(%d): recorded (this port draws no birds)", n);
    return 0;
}
static int CampLua_SetBirdType(lua_State* L)
{
    if (CampStubOld("SetBirdType")) return 0;
    double i = 0, size = 0; std::string tex;
    if (!CampLuaNumber(L, 1, i) || !CampLuaNumber(L, 2, size) || !CampLuaString(L, 3, tex)) return 0;
    if ((int)i >= 0 && (int)i < g_campNumBirdTypes)
    {
        g_campBirdTypes[(int)i].size = (float)size;
        g_campBirdTypes[(int)i].texture = tex;
    }
    checkpointf("CAMPSTUBS SetBirdType(%d, %.2f, \"%s\"): recorded (this port draws no birds)", (int)i, (float)size, tex.c_str());
    return 0;
}
static int CampLua_FillAsteroidRegion(lua_State* L)
{
    if (CampStubOld("FillAsteroidRegion")) return 0;
    std::string region, cls;
    double count = 0, x = 0, y = 0, z = 0, X = 0, Y = 0, Z = 0;
    if (!CampLuaString(L, 1, region) || !CampLuaString(L, 2, cls) || !CampLuaNumber(L, 3, count) ||
        !CampLuaNumber(L, 4, x) || !CampLuaNumber(L, 5, y) || !CampLuaNumber(L, 6, z) ||
        !CampLuaNumber(L, 7, X) || !CampLuaNumber(L, 8, Y) || !CampLuaNumber(L, 9, Z)) return 0;
    CampAsteroidField f; f.kind = "region"; f.regionPath = region; f.cls = cls; f.count = (int)count;
    f.minX = (float)x; f.minY = (float)y; f.minZ = (float)z; f.maxX = (float)X; f.maxY = (float)Y; f.maxZ = (float)Z;
    g_campAsteroidFields.push_back(f);
    checkpointf("CAMPSTUBS FillAsteroidRegion(\"%s\", \"%s\", %d, %.1f %.1f %.1f .. %.1f %.1f %.1f): recorded (the port has no Asteroid entity class; PS2 look check needed)",
        region.c_str(), cls.c_str(), (int)count, x, y, z, X, Y, Z);
    return 0;
}
static int CampLua_FillAsteroidPath(lua_State* L)
{
    if (CampStubOld("FillAsteroidPath")) return 0;
    std::string path, cls;
    double density = 0, count = 0, x = 0, y = 0, z = 0, X = 0, Y = 0, Z = 0;
    if (!CampLuaString(L, 1, path) || !CampLuaNumber(L, 2, density) || !CampLuaString(L, 3, cls) || !CampLuaNumber(L, 4, count) ||
        !CampLuaNumber(L, 5, x) || !CampLuaNumber(L, 6, y) || !CampLuaNumber(L, 7, z) ||
        !CampLuaNumber(L, 8, X) || !CampLuaNumber(L, 9, Y) || !CampLuaNumber(L, 10, Z)) return 0;
    CampAsteroidField f; f.kind = "path"; f.regionPath = path; f.cls = cls; f.count = (int)count; f.density = (float)density;
    f.minX = (float)x; f.minY = (float)y; f.minZ = (float)z; f.maxX = (float)X; f.maxY = (float)Y; f.maxZ = (float)Z;
    g_campAsteroidFields.push_back(f);
    checkpointf("CAMPSTUBS FillAsteroidPath(\"%s\", density %.2f, \"%s\", %d, %.1f %.1f %.1f .. %.1f %.1f %.1f): recorded (the port has no Asteroid entity class; PS2 look check needed)",
        path.c_str(), (float)density, cls.c_str(), (int)count, x, y, z, X, Y, Z);
    return 0;
}
static int CampLua_SetAIDamageThreshold(lua_State* L)
{
    if (CampStubOld("SetAIDamageThreshold"))
    {
        std::string oldName;
        if (CampLuaString(L, 1, oldName))
        {
            std::string l = oldName; for (char& c : l) c = (char)tolower((unsigned char)c);
            g_aiDamageThreshold[l] = (float)lua_tonumber(L, 2);
        }
        return 0;
    }
    double f = 0;
    if (!CampLuaNumber(L, 2, f)) return 0;
    if (lua_gettop(L) >= 1 && lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const uintptr_t h = (uintptr_t)lua_touserdata(L, 1);
        g_campAIDamageThresholdHandle[h] = (float)f;
        checkpointf("AIDMGFLOOR SetAIDamageThreshold(handle %p, %.2f): recorded (a character/unit handle; only name-keyed space-system thresholds have a consumer)", (void*)h, (float)f);
        return 0;
    }
    if (lua_gettop(L) >= 1 && lua_type(L, 1) == LUA_TNUMBER)
    {
        const uintptr_t h = (uintptr_t)(int)lua_tonumber(L, 1);
        g_campAIDamageThresholdHandle[h] = (float)f;
        checkpointf("AIDMGFLOOR SetAIDamageThreshold(handle %u, %.2f): recorded (a character/unit handle; only name-keyed space-system thresholds have a consumer)", (unsigned)h, (float)f);
        return 0;
    }
    std::string name;
    if (!CampLuaString(L, 1, name)) return 0;
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    g_aiDamageThreshold[l] = (float)f;
    checkpointf("AIDMGFLOOR SetAIDamageThreshold(\"%s\", %.2f)", name.c_str(), (float)f);
    return 0;
}
static bool CampObjectHealthByName(const std::string& name, float& cur, float& maxHp, float& addHp)
{
    ResolvePlacedDestructibles();
    std::string lower = name; for (char& c : lower) c = (char)tolower((unsigned char)c);
    for (const PlacedDestructibleState& d : g_placedDestructibles)
        if (d.lower == lower) { cur = d.hp; maxHp = d.maxHp; addHp = 0.0f; return true; }
    for (const PowerupStationState& st : g_stations)
        if (strcasecmp(st.name.c_str(), name.c_str()) == 0) { cur = st.hitPoints; maxHp = st.maxHealth; addHp = 0.0f; return true; }
    for (const VehicleState& v : g_vehicles)
    {
        if (v.spawn < 0 || (size_t)v.spawn >= g_vehicleSpawns.size()) continue;
        if (strcasecmp(g_vehicleSpawns[(size_t)v.spawn].name.c_str(), name.c_str()) != 0) continue;
        cur = v.hitPoints; maxHp = v.maxHpOverride > 0.0f ? v.maxHpOverride : v.hitPoints; addHp = 0.0f; return true;
    }
    auto it = g_instanceProps.find(lower);
    if (it != g_instanceProps.end())
    {
        bool any = false;
        auto get = [&](const char* k, float& out) {
            auto p = it->second.find(k);
            if (p != it->second.end() && p->second.numeric) { out = (float)atof(p->second.value.c_str()); any = true; }
        };
        cur = maxHp = addHp = 0.0f;
        get("CurHealth", cur); get("MaxHealth", maxHp); get("AddHealth", addHp);
        if (any) return true;
    }
    cur = maxHp = addHp = 0.0f;
    return false;
}
static int CampLua_GetObjectHealth(lua_State* L)
{
    if (CampStubOld("GetObjectHealth")) { lua_pushnumber(L, 100.0); return 1; }
    if (lua_gettop(L) < 1) { lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0); return 3; }
    std::string name;
    if (lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size()) name = g_scriptEntities[idx - 1].name;
    }
    else if (lua_type(L, 1) == LUA_TSTRING) name = lua_tostring(L, 1);
    float cur = 0, maxHp = 0, addHp = 0;
    const bool found = !name.empty() && CampObjectHealthByName(name, cur, maxHp, addHp);
    lua_pushnumber(L, cur); lua_pushnumber(L, maxHp); lua_pushnumber(L, addHp);
    checkpointf("CAMPSTUBS GetObjectHealth(\"%s\") -> %.0f/%.0f (+%.0f)%s", name.empty() ? "?" : name.c_str(), cur, maxHp, addHp,
        found ? "" : " (not a live object: retail's 0,0,0)");
    return 3;
}

static int CampLua_SetSpawnDisplayGain(lua_State* L)
{
    if (CampStubOld("ScriptCB_SetSpawnDisplayGain")) return 0;
    double g = 0, f = 0;
    if (CampLuaNumber(L, 1, g)) g_campSpawnDisplayGain = (float)g;
    if (CampLuaNumber(L, 2, f)) g_campSpawnDisplayFade = (float)f;
    checkpointf("CAMPSTUBS ScriptCB_SetSpawnDisplayGain(%.2f, %.2f): recorded (the port's spawn display has no music bus)",
        g_campSpawnDisplayGain, g_campSpawnDisplayFade);
    return 0;
}
static int CampLua_ScaleSoundParameter(lua_State* L)
{
    if (CampStubOld("ScaleSoundParameter")) return 0;
    std::string group, param; double scale = 0;
    if (!CampLuaString(L, 1, group) || !CampLuaString(L, 2, param) || !CampLuaNumber(L, 3, scale)) return 0;
    g_campSoundScales.push_back(CampSoundScale{group, param, (float)scale});
    checkpointf("CAMPSTUBS ScaleSoundParameter(\"%s\", \"%s\", %.2f): recorded (the port's mixer has no parameterised groups)",
        group.c_str(), param.c_str(), (float)scale);
    return 0;
}
static int CampLua_SetSoundEffect(lua_State* L)
{
    if (CampStubOld("SetSoundEffect")) return 0;
    std::string effect, sound;
    if (!CampLuaString(L, 1, effect) || !CampLuaString(L, 2, sound)) return 0;
    g_campSoundEffects[effect] = sound;
    checkpointf("CAMPSTUBS SetSoundEffect(\"%s\", \"%s\"): recorded (the port's UI cue table is the owner-set MILESTONE 275/276 one)",
        effect.c_str(), sound.c_str());
    return 0;
}
static int CampLua_SetDopplerFactor(lua_State* L)
{
    if (CampStubOld("ScriptCB_SetDopplerFactor")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campDopplerFactor = (float)v;
    checkpointf("CAMPSTUBS ScriptCB_SetDopplerFactor(%.2f): recorded (the port's mixer has no doppler)", (float)v);
    return 0;
}

static int CampLua_ScriptCB_GetYAxisFlip(lua_State* L)
{
    if (CampStubOld("ScriptCB_GetYAxisFlip")) return 0;
    const int m = (g_campScriptControlMode >= 0 && g_campScriptControlMode < CTRL_MODE_COUNT) ? g_campScriptControlMode : 0;
    lua_pushnumber(L, g_optFlipY[m] ? 1.0 : 0.0);
    checkpointf("CAMPSTUBS ScriptCB_GetYAxisFlip() -> %d (mode %s)", g_optFlipY[m] ? 1 : 0, kCtrlModeName[m]);
    return 1;
}
static int CampLua_ScriptCB_SetYAxisFlip(lua_State* L)
{
    if (CampStubOld("ScriptCB_SetYAxisFlip")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    const int m = (g_campScriptControlMode >= 0 && g_campScriptControlMode < CTRL_MODE_COUNT) ? g_campScriptControlMode : 0;
    g_optFlipY[m] = v != 0.0;
    checkpointf("CAMPSTUBS ScriptCB_SetYAxisFlip(%d) -> mode %s flip %d", (int)v, kCtrlModeName[m], g_optFlipY[m] ? 1 : 0);
    return 0;
}
static int CampLua_ScriptCB_SetControlMode(lua_State* L)
{
    if (CampStubOld("ScriptCB_SetControlMode")) return 0;
    double v = 0;
    if (!CampLuaNumber(L, 1, v)) return 0;
    g_campScriptControlMode = (int)v;
    if (g_campScriptControlMode < 0 || g_campScriptControlMode >= CTRL_MODE_COUNT) g_campScriptControlMode = 0;
    checkpointf("CAMPSTUBS ScriptCB_SetControlMode(%d): the script's current mode is now %s",
        (int)v, kCtrlModeName[g_campScriptControlMode]);
    return 0;
}
static int CampLua_ScriptCB_GetControlMode(lua_State* L)
{
    if (CampStubOld("ScriptCB_GetControlMode")) return 0;
    lua_pushnumber(L, (lua_Number)g_campScriptControlMode);
    checkpointf("CAMPSTUBS ScriptCB_GetControlMode() -> %d (%s)", g_campScriptControlMode, kCtrlModeName[g_campScriptControlMode]);
    return 1;
}
static int CampLua_ScriptCB_SetFunctionIdForAnalogId(lua_State* L)
{
    if (CampStubOld("ScriptCB_SetFunctionIdForAnalogId")) return 0;
    double a = 0, f = 0, m = 0;
    if (CampLuaNumber(L, 1, a) && CampLuaNumber(L, 2, f) && CampLuaNumber(L, 3, m))
        checkpointf("CAMPSTUBS ScriptCB_SetFunctionIdForAnalogId(%d, %d, %d): retail stores nothing here (only the profile CRC)", (int)a, (int)f, (int)m);
    return 0;
}
static int CampLua_ScriptCB_SetFunctionIdForButtonId(lua_State* L)
{
    if (CampStubOld("ScriptCB_SetFunctionIdForButtonId")) return 0;
    double button = 0, fn = 0, mode = 0;
    if (!CampLuaNumber(L, 1, button)) return 0;
    int f = -1;
    if (CampLuaNumber(L, 2, fn) && CampLuaNumber(L, 3, mode)) f = (int)fn;
    g_campButtonFunction[(int)button - 1] = f;
    checkpointf("CAMPSTUBS ScriptCB_SetFunctionIdForButtonId(%d, %d, %d): recorded (the port's pad map is fixed)", (int)button, f, (int)mode);
    return 0;
}

static int CampLua_ScriptCB_DisableFlyerShadows(lua_State* L)
{
    (void)L;
    if (CampStubOld("ScriptCB_DisableFlyerShadows")) return 0;
    g_campFlyerShadowsDisabled = true;
    checkpointf("CAMPSTUBS ScriptCB_DisableFlyerShadows(): recorded (the port draws no flyer shadows)");
    return 0;
}

static void CampInstallStubs(lua_State* L)
{
    lua_register(L, "SetPS2ModelMemory", CampLua_SetPS2ModelMemory);
    lua_register(L, "SetWorldExtents", CampLua_SetWorldExtents);
    lua_register(L, "StealArtistHeap", CampLua_StealArtistHeap);
    lua_register(L, "SetTeamAggressiveness", CampLua_SetTeamAggressiveness);
    lua_register(L, "SetAllowBlindJetJumps", CampLua_SetAllowBlindJetJumps);
    lua_register(L, "SetDenseEnvironment", CampLua_SetDenseEnvironment);
    lua_register(L, "SetDefenderSnipeRange", CampLua_SetDefenderSnipeRange);
    lua_register(L, "SetMemoryPoolSize", CampLua_SetMemoryPoolSize);
    lua_register(L, "ClearWalkers", CampLua_ClearWalkers);
    lua_register(L, "AddWalkerType", CampLua_AddWalkerType);
    lua_register(L, "SetGroundFlyerMap", CampLua_SetGroundFlyerMap);
    lua_register(L, "SetNumFishTypes", CampLua_SetNumFishTypes);
    lua_register(L, "SetFishType", CampLua_SetFishType);
    lua_register(L, "SetMaxCollisionDistance", CampLua_SetMaxCollisionDistance);
    lua_register(L, "SetParticleLODBias", CampLua_SetParticleLODBias);
    lua_register(L, "SetNumBirdTypes", CampLua_SetNumBirdTypes);
    lua_register(L, "SetBirdType", CampLua_SetBirdType);
    lua_register(L, "FillAsteroidRegion", CampLua_FillAsteroidRegion);
    lua_register(L, "FillAsteroidPath", CampLua_FillAsteroidPath);
    lua_register(L, "GetObjectHealth", CampLua_GetObjectHealth);
    lua_register(L, "SetAIDamageThreshold", CampLua_SetAIDamageThreshold);
    lua_register(L, "ScriptCB_SetSpawnDisplayGain", CampLua_SetSpawnDisplayGain);
    lua_register(L, "ScaleSoundParameter", CampLua_ScaleSoundParameter);
    lua_register(L, "SetSoundEffect", CampLua_SetSoundEffect);
    lua_register(L, "ScriptCB_SetDopplerFactor", CampLua_SetDopplerFactor);
    lua_register(L, "ScriptCB_GetYAxisFlip", CampLua_ScriptCB_GetYAxisFlip);
    lua_register(L, "ScriptCB_SetYAxisFlip", CampLua_ScriptCB_SetYAxisFlip);
    lua_register(L, "ScriptCB_SetControlMode", CampLua_ScriptCB_SetControlMode);
    lua_register(L, "ScriptCB_GetControlMode", CampLua_ScriptCB_GetControlMode);
    lua_register(L, "ScriptCB_SetFunctionIdForAnalogId", CampLua_ScriptCB_SetFunctionIdForAnalogId);
    lua_register(L, "ScriptCB_SetFunctionIdForButtonId", CampLua_ScriptCB_SetFunctionIdForButtonId);
    lua_register(L, "ScriptCB_DisableFlyerShadows", CampLua_ScriptCB_DisableFlyerShadows);
}
