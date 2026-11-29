
struct CampKillHook { int ref; int kind; std::string lowerClass; int team; };
static std::vector<CampKillHook> g_campKillHooks;
struct CampKillRec { std::string cls, name, weapon; int team; };
static std::vector<CampKillRec> g_campKillRecs;
static const uintptr_t CAMP_KILLREC_TAG = 0x40000000u;

static void CampKillReset() { g_campKillHooks.clear(); g_campKillRecs.clear(); }

static int CampKillRegister(lua_State* L, int kind)
{
    if (!lua_isfunction(L, 1)) return 0;
    CampKillHook h; h.kind = kind; h.team = -1;
    if (kind == 1) { if (!lua_isstring(L, 2)) return 0; h.lowerClass = lua_tostring(L, 2); for (char& c : h.lowerClass) c = (char)tolower((unsigned char)c); }
    if (kind == 2) { if (!lua_isnumber(L, 2)) return 0; h.team = (int)lua_tonumber(L, 2); }
    lua_pushvalue(L, 1);
    h.ref = luaL_ref(L, LUA_REGISTRYINDEX);
    g_campKillHooks.push_back(h);
    checkpointf("CAMPKILL OnObjectKill%s registered (ref %d%s%s)", kind == 1 ? "Class" : kind == 2 ? "Team" : "", h.ref,
                kind == 1 ? ", class " : kind == 2 ? ", team " : "", kind == 1 ? h.lowerClass.c_str() : kind == 2 ? std::to_string(h.team).c_str() : "");
    lua_pushnumber(L, (lua_Number)h.ref);
    return 1;
}
static int Lua_OnObjectKill(lua_State* L)      { return CampKillRegister(L, 0); }
static int Lua_OnObjectKillClass(lua_State* L) { return CampKillRegister(L, 1); }
static int Lua_OnObjectKillTeam(lua_State* L)  { return CampKillRegister(L, 2); }

static int Lua_ReleaseObjectKill(lua_State* L)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int ref = (int)lua_tonumber(L, 1);
    for (size_t i = 0; i < g_campKillHooks.size(); ++i)
        if (g_campKillHooks[i].ref == ref) { luaL_unref(L, LUA_REGISTRYINDEX, ref); g_campKillHooks.erase(g_campKillHooks.begin() + (long)i); return 0; }
    for (size_t i = 0; i < g_onObjectKillNameRefs.size(); ++i)
        if (g_onObjectKillNameRefs[i].ref == ref) { luaL_unref(L, LUA_REGISTRYINDEX, ref); g_onObjectKillNameRefs.erase(g_onObjectKillNameRefs.begin() + (long)i); return 0; }
    return 0;
}

static const CampKillRec* CampKillRecFromLua(lua_State* L, int i)
{
    if (lua_type(L, i) != LUA_TLIGHTUSERDATA) return nullptr;
    const uintptr_t v = (uintptr_t)lua_touserdata(L, i);
    if ((v & 0xF0000000u) != CAMP_KILLREC_TAG) return nullptr;
    const size_t idx = (size_t)(v & 0x0FFFFFFFu);
    return idx < g_campKillRecs.size() ? &g_campKillRecs[idx] : nullptr;
}
bool CampKillRecordTeam(lua_State* L, int i, int& team)
{
    const CampKillRec* r = CampKillRecFromLua(L, i);
    if (r == nullptr) return false;
    team = r->team;
    return true;
}
static int Lua_GetObjectLastHitWeaponClass(lua_State* L)
{
    const CampKillRec* r = CampKillRecFromLua(L, 1);
    if (r == nullptr || r->weapon.empty()) return 0;
    lua_pushstring(L, r->weapon.c_str());
    return 1;
}

void CampFireObjectKill(const std::string& cls, const std::string& name, int team, int killerChar, const char* weapon)
{
    if (g_missionLuaState == nullptr || g_campKillHooks.empty()) return;
    std::string lc = cls; for (char& c : lc) c = (char)tolower((unsigned char)c);

    std::string wpn;
    if (weapon != nullptr && strchr(weapon, ' ') == nullptr) wpn = weapon;
    const std::vector<CampKillHook> hooks = g_campKillHooks;
    size_t rec = SIZE_MAX;
    for (const CampKillHook& h : hooks)
    {
        if (h.kind == 1 && h.lowerClass != lc) continue;
        if (h.kind == 2 && h.team != team) continue;
        bool live = false; for (const CampKillHook& c : g_campKillHooks) if (c.ref == h.ref) { live = true; break; }
        if (!live) continue;
        if (rec == SIZE_MAX)
        {
            if (g_campKillRecs.size() >= 0x0FFFFFF0u) g_campKillRecs.clear();
            rec = g_campKillRecs.size();
            g_campKillRecs.push_back(CampKillRec{ cls, name, wpn, team });
        }
        lua_State* L = g_missionLuaState;
        lua_rawgeti(L, LUA_REGISTRYINDEX, h.ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        lua_pushlightuserdata(L, (void*)(CAMP_KILLREC_TAG | (uintptr_t)rec));
        if (killerChar >= 0) lua_pushnumber(L, (lua_Number)killerChar); else lua_pushnil(L);
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            checkpointf("CAMPKILL callback error: %s", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
    if (rec != SIZE_MAX)
        checkpointf("CAMPKILL \"%s\" (%s) team %d killed by character %d with \"%s\" -> handlers ran",
                    name.c_str(), cls.c_str(), team, killerChar, wpn.c_str());
}

static void CampInstallObjectEvents(lua_State* L);
static void CampInstallKillEvents(lua_State* L)
{
    CampKillReset();
    lua_register(L, "OnObjectKill", Lua_OnObjectKill);
    lua_register(L, "OnObjectKillClass", Lua_OnObjectKillClass);
    lua_register(L, "OnObjectKillTeam", Lua_OnObjectKillTeam);
    lua_register(L, "ReleaseObjectKill", Lua_ReleaseObjectKill);
    lua_register(L, "GetObjectLastHitWeaponClass", Lua_GetObjectLastHitWeaponClass);
    CampInstallObjectEvents(L);
}

struct CampNamedHook { int ref; std::string lower; };
static std::vector<int> g_campChangeClassRefs, g_campEnterVehRefs, g_campLandedFlyerRefs;
static std::vector<CampNamedHook> g_campRepairHooks, g_campFinishCapHooks, g_campRespawnHooks, g_campInitHooks;

static int CampRegNamed(lua_State* L, std::vector<CampNamedHook>& into, const char* what)
{
    if (!lua_isfunction(L, 1)) return 0;
    CampNamedHook h;
    if (lua_isstring(L, 2)) { h.lower = lua_tostring(L, 2); for (char& c : h.lower) c = (char)tolower((unsigned char)c); }
    lua_pushvalue(L, 1);
    h.ref = luaL_ref(L, LUA_REGISTRYINDEX);
    into.push_back(h);
    checkpointf("CAMPEVT %s registered (ref %d, name \"%s\")", what, h.ref, h.lower.c_str());
    lua_pushnumber(L, (lua_Number)h.ref);
    return 1;
}
static int CampRelNamed(lua_State* L, std::vector<CampNamedHook>& from)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int ref = (int)lua_tonumber(L, 1);
    for (size_t i = 0; i < from.size(); ++i)
        if (from[i].ref == ref) { luaL_unref(L, LUA_REGISTRYINDEX, ref); from.erase(from.begin() + (long)i); break; }
    return 0;
}
static int CampRegPlain(lua_State* L, std::vector<int>& into, const char* what)
{
    if (!lua_isfunction(L, 1)) return 0;
    lua_pushvalue(L, 1);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    into.push_back(ref);
    checkpointf("CAMPEVT %s registered (ref %d)", what, ref);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
static int Lua_OnCharacterChangeClass(lua_State* L)        { return CampRegPlain(L, g_campChangeClassRefs, "OnCharacterChangeClass"); }
static int Lua_ReleaseCharacterChangeClass(lua_State* L)   { return CampReleaseRef(L, g_campChangeClassRefs); }
static int Lua_OnCharacterEnterVehicle(lua_State* L)       { return CampRegPlain(L, g_campEnterVehRefs, "OnCharacterEnterVehicle"); }
static int Lua_ReleaseCharacterEnterVehicle(lua_State* L)  { return CampReleaseRef(L, g_campEnterVehRefs); }
static int Lua_OnCharacterLandedFlyer(lua_State* L)        { return CampRegPlain(L, g_campLandedFlyerRefs, "OnCharacterLandedFlyer"); }
static int Lua_ReleaseCharacterLandedFlyer(lua_State* L)   { return CampReleaseRef(L, g_campLandedFlyerRefs); }
static int Lua_OnObjectRepairName(lua_State* L)            { return CampRegNamed(L, g_campRepairHooks, "OnObjectRepairName"); }
static int Lua_ReleaseObjectRepair(lua_State* L)           { return CampRelNamed(L, g_campRepairHooks); }
static int Lua_OnFinishCaptureName(lua_State* L)           { return CampRegNamed(L, g_campFinishCapHooks, "OnFinishCaptureName"); }
static int Lua_ReleaseFinishCapture(lua_State* L)          { CampRelNamed(L, g_campFinishCapHooks); return CampReleaseRef(L, g_onFinishCaptureRefs); }
static int Lua_OnObjectRespawnName(lua_State* L)           { return CampRegNamed(L, g_campRespawnHooks, "OnObjectRespawnName"); }
static int Lua_ReleaseObjectRespawn(lua_State* L)          { return CampRelNamed(L, g_campRespawnHooks); }
static int Lua_OnObjectInitName(lua_State* L)              { return CampRegNamed(L, g_campInitHooks, "OnObjectInitName"); }
static int Lua_ReleaseObjectInit(lua_State* L)             { return CampRelNamed(L, g_campInitHooks); }

static void CampPushObjectByName(lua_State* L, const std::string& name)
{
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    auto it = g_scriptEntitiesByName.find(l);
    if (it != g_scriptEntitiesByName.end()) lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)it->second + 1));
    else lua_pushstring(L, name.c_str());
}
static void CampCallRefs(const std::vector<int>& refsIn, const char* what, const std::function<int(lua_State*)>& push)
{
    if (g_missionLuaState == nullptr || refsIn.empty()) return;
    const std::vector<int> refs = refsIn;
    lua_State* L = g_missionLuaState;
    for (int ref : refs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        const int n = push(L);
        if (lua_pcall(L, n, 0, 0) != 0)
        {
            checkpointf("CAMPEVT %s callback error: %s", what, lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
}
static void CampCallNamed(const std::vector<CampNamedHook>& hooks, const std::string& name, const char* what,
                          const std::function<int(lua_State*)>& push)
{
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    std::vector<int> refs;
    for (const CampNamedHook& h : hooks) if (h.lower.empty() || h.lower == l) refs.push_back(h.ref);
    if (!refs.empty()) checkpointf("CAMPEVT %s \"%s\" -> %u handler(s)", what, name.c_str(), (unsigned)refs.size());
    CampCallRefs(refs, what, push);
}

void CampFireChangeClass(void* character)
{
    checkpointf("CAMPEVT OnCharacterChangeClass: character %s, %u handler(s)", character == g_playerSoldierForScripts ? "player" : "AI",
                (unsigned)g_campChangeClassRefs.size());
    CampCallRefs(g_campChangeClassRefs, "OnCharacterChangeClass", [&](lua_State* L) { PushCharacter(L, character); return 1; });
}
void CampFireEnterVehicle(void* character, const std::string& vehicleName)
{
    if (g_campEnterVehRefs.empty()) return;
    checkpointf("CAMPEVT OnCharacterEnterVehicle: \"%s\", %u handler(s)", vehicleName.c_str(), (unsigned)g_campEnterVehRefs.size());
    CampCallRefs(g_campEnterVehRefs, "OnCharacterEnterVehicle", [&](lua_State* L) { PushCharacter(L, character); CampPushObjectByName(L, vehicleName); return 2; });
}
void CampFireObjectRepair(const std::string& name, int characterIdx)
{
    CampCallNamed(g_campRepairHooks, name, "OnObjectRepairName", [&](lua_State* L) {
        CampPushObjectByName(L, name);
        if (characterIdx >= 0) lua_pushnumber(L, (lua_Number)characterIdx); else lua_pushnil(L);
        return 2; });
}
void CampFireFinishCaptureName(const char* cpName)
{
    if (cpName == nullptr || g_campFinishCapHooks.empty()) return;
    CampCallNamed(g_campFinishCapHooks, cpName, "OnFinishCaptureName", [&](lua_State* L) { lua_pushstring(L, cpName); return 1; });
}

void CampFireLandedFlyer(void* character, const std::string& flyerName)
{
    if (g_campLandedFlyerRefs.empty()) return;
    checkpointf("CAMPEVT OnCharacterLandedFlyer: \"%s\", %u handler(s)", flyerName.c_str(), (unsigned)g_campLandedFlyerRefs.size());
    CampCallRefs(g_campLandedFlyerRefs, "OnCharacterLandedFlyer", [&](lua_State* L) { PushCharacter(L, character); CampPushObjectByName(L, flyerName); return 2; });
}

void CampFireObjectInit(const std::string& name)
{
    CampCallNamed(g_campInitHooks, name, "OnObjectInitName", [&](lua_State* L) { CampPushObjectByName(L, name); return 1; });
}
void CampFireObjectRespawn(const std::string& name)
{
    CampCallNamed(g_campRespawnHooks, name, "OnObjectRespawnName", [&](lua_State* L) { CampPushObjectByName(L, name); return 1; });
}

static void CampInstallObjectEvents(lua_State* L)
{
    g_campChangeClassRefs.clear(); g_campEnterVehRefs.clear(); g_campLandedFlyerRefs.clear();
    g_campRepairHooks.clear(); g_campFinishCapHooks.clear(); g_campRespawnHooks.clear(); g_campInitHooks.clear();
    lua_register(L, "OnCharacterChangeClass", Lua_OnCharacterChangeClass);
    lua_register(L, "ReleaseCharacterChangeClass", Lua_ReleaseCharacterChangeClass);
    lua_register(L, "OnCharacterEnterVehicle", Lua_OnCharacterEnterVehicle);
    lua_register(L, "ReleaseCharacterEnterVehicle", Lua_ReleaseCharacterEnterVehicle);
    lua_register(L, "OnCharacterLandedFlyer", Lua_OnCharacterLandedFlyer);
    lua_register(L, "ReleaseCharacterLandedFlyer", Lua_ReleaseCharacterLandedFlyer);
    lua_register(L, "OnObjectRepairName", Lua_OnObjectRepairName);
    lua_register(L, "ReleaseObjectRepair", Lua_ReleaseObjectRepair);
    lua_register(L, "OnFinishCaptureName", Lua_OnFinishCaptureName);
    lua_register(L, "ReleaseFinishCapture", Lua_ReleaseFinishCapture);
    lua_register(L, "OnObjectRespawnName", Lua_OnObjectRespawnName);
    lua_register(L, "ReleaseObjectRespawn", Lua_ReleaseObjectRespawn);
    lua_register(L, "OnObjectInitName", Lua_OnObjectInitName);
    lua_register(L, "ReleaseObjectInit", Lua_ReleaseObjectInit);
}
