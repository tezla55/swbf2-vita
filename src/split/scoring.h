
static void FireTeamPointsChange(int team, int points);
static int HudScoreLimit();
void MatchEndLog(const char* what, int team, int score);
static bool CampStubOld(const char* call);
static bool AssaultLimitOldRule()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char tb[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r"))
        {
            const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f);
            if (strstr(tb, "asslimitold")) s = 1;
        }
    }
    return s == 1;
}
static int AssaultScoreLimitValue() { return AssaultLimitOldRule() ? 100 : g_assaultScoreLimit; }
static int Lua_SetTeamPoints(lua_State* L)
{
    const int t = (int)lua_tonumber(L, 1), v = (int)lua_tonumber(L, 2);
    GetOrAddTeam(t).score = v;
    g_teamScoreActive = true;
    checkpointf("HEROES score: team %d set to %d", t, v);
    FireTeamPointsChange(t, GetOrAddTeam(t).score);
    MatchEndLog("score", t, GetOrAddTeam(t).score);
    return 0;
}
static int Lua_AddTeamPoints(lua_State* L)
{
    const int t = (int)lua_tonumber(L, 1), v = (int)lua_tonumber(L, 2);
    TeamInfo& team = GetOrAddTeam(t);
    team.score += v;
    g_teamScoreActive = true;
    checkpointf("HEROES score: team %d +%d -> %d", t, v, team.score);
    FireTeamPointsChange(t, team.score);
    MatchEndLog("score", t, team.score);
    return 0;
}
static int Lua_GetTeamPoints(lua_State* L)
{
    const int t = (int)lua_tonumber(L, 1);
    int v = 0;
    if (t >= 0 && (size_t)t < g_teams.size()) v = g_teams[(size_t)t].score;
    lua_pushnumber(L, (lua_Number)v);
    return 1;
}
static int Lua_GetAssaultScoreLimit(lua_State* L) { lua_pushnumber(L, (lua_Number)AssaultScoreLimitValue()); return 1; }
static int Lua_GetASSNumBots(lua_State* L)
{
    if (CampStubOld("ScriptCB_GetASSNumBots"))
    {
        checkpoint("MODEAUDIT2 ScriptCB_GetASSNumBots: the old STUB answered NOTHING (nil) - ScriptCB_SetNumBots is a no-op");
        return 0;
    }
    checkpointf("HUNTAUDIT ScriptCB_GetASSNumBots() = %d (the shell's bot count; T1d 0x00597090)", REAL_AI_ALIVE_CAP_DEFAULT);
    lua_pushnumber(L, (lua_Number)REAL_AI_ALIVE_CAP_DEFAULT);
    return 1;
}
struct HuntShellOptions { int limit; int minutes; };
static const HuntShellOptions& HuntOptions()
{
    static HuntShellOptions o = { -1, -1 };
    if (o.limit < 0)
    {
        o.limit = 50; o.minutes = 5;
        char tb[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); }
        if (const char* p = strstr(tb, "huntlimit=")) { const int v = atoi(p + 10); if (v >= 50 && v <= 150) o.limit = v; }
        if (const char* p = strstr(tb, "huntminutes=")) { const int v = atoi(p + 12); if (v >= 0 && v <= 60) o.minutes = v; }
        g_huntScoreLimit = o.limit;
    }
    return o;
}
static int Lua_GetHuntScoreLimit(lua_State* L)    { HuntOptions(); lua_pushnumber(L, (lua_Number)(HuntOldRule() ? 100 : g_huntScoreLimit)); return 1; }
static int Lua_GetHuntMaxTimeLimit(lua_State* L)  { lua_pushnumber(L, HuntOldRule() ? 0.0 : 60.0 * (double)HuntOptions().minutes); return 1; }
static int Lua_ShowHuntScoreLimit(lua_State* L)
{
    g_huntShowScoreLimit = (int)lua_tonumber(L, 1);
    checkpointf("HUNTAUDIT ScriptCB_ShowHuntScoreLimit(%d) -> the HUD paints %d", g_huntShowScoreLimit, HudScoreLimit());
    return 0;
}
static int Lua_GetUberScoreLimit(lua_State* L)    { lua_pushnumber(L, (lua_Number)g_uberScoreLimit); return 1; }
static int Lua_SetAssaultScoreLimit(lua_State* L) { g_assaultScoreLimit = (int)lua_tonumber(L, 1); return 0; }
static int Lua_SetHuntScoreLimit(lua_State* L)    { g_huntScoreLimit = (int)lua_tonumber(L, 1); return 0; }
static int Lua_SetUberScoreLimit(lua_State* L)    { g_uberScoreLimit = (int)lua_tonumber(L, 1); return 0; }

static int Lua_SetHeroClass(lua_State* L)
{
    int teamIdx = (int)lua_tonumber(L, 1);
    const char* className = lua_tostring(L, 2);
    {
        std::string hn = className != nullptr ? className : "";
        for (char& ch : hn) ch = (char)tolower((unsigned char)ch);
        GetOrAddTeam(teamIdx).heroClass = hn;
    }
    logf("Lua: SetHeroClass(%d, \"%s\")\n", teamIdx, className != nullptr ? className : "");
    checkpoint(("checkpoint: MILESTONE 28 - SetHeroClass(" + std::to_string(teamIdx) + ", \"" + std::string(className ? className : "") + "\")").c_str());
    return 0;
}

static int Lua_SetTeamIcon(lua_State* L)
{
    int nargs = lua_gettop(L);
    int teamIdx = (int)lua_tonumber(L, 1);
    const char* iconName = lua_tostring(L, 2);
    if (nargs >= 4)
    {
        logf("Lua: SetTeamIcon(%d, \"%s\", ...) - 4-arg overload, real no-op (UI only)\n", teamIdx, iconName ? iconName : "");
        return 0;
    }
    GetOrAddTeam(teamIdx).icon = iconName != nullptr ? iconName : "";
    logf("Lua: SetTeamIcon(%d, \"%s\")\n", teamIdx, iconName != nullptr ? iconName : "");
    checkpoint(("checkpoint: MILESTONE 28 - SetTeamIcon(" + std::to_string(teamIdx) + ", \"" + std::string(iconName ? iconName : "") + "\")").c_str());
    return 0;
}

static float g_teamBleedRateDisplay[8] = {0};

static int Lua_SetBleedRate(lua_State* L)
{
    int team = (int)lua_tonumber(L, 1);
    float rate = (float)lua_tonumber(L, 2);
    if (team >= 0 && team < 8) g_teamBleedRateDisplay[team] = rate;
    checkpointf("MILESTONE 70 - real SetBleedRate(team=%d, rate=%.4f)", team, rate);
    return 0;
}

struct GcBattleRecord { bool active = false; std::string mission, planet, playerSide; std::map<std::string, std::set<std::string>> units; std::map<std::string, std::string> bonus; };
static GcBattleRecord g_gcBattle;
static const char* const GC_RESULT_PATH = "ux0:data/swbf2/gc_result.txt";
static void GcBattleLoad(const std::string& mission)
{
    FILE* f = fopen(GC_BATTLE_PATH, "rb");
    if (f == nullptr)
    {
        std::string m0 = mission; for (char& c : m0) c = (char)tolower((unsigned char)c);
        if (!(g_gcBattle.active && strcasecmp(g_gcBattle.mission.c_str(), m0.c_str()) == 0)) g_gcBattle = GcBattleRecord{};
        return;
    }
    g_gcBattle = GcBattleRecord{};
    char line[512];
    while (fgets(line, sizeof(line), f))
    {
        char k[32] = {}, a[128] = {}, b[128] = {};
        if (sscanf(line, "%31s %127s %127s", k, a, b) < 2) continue;
        const std::string key = k;
        if (key == "mission") g_gcBattle.mission = a;
        else if (key == "planet") g_gcBattle.planet = a;
        else if (key == "player") g_gcBattle.playerSide = a;
        else if (key == "bonus" && b[0]) g_gcBattle.bonus[a] = b;
        else if (key == "units")
        {
            char* p = line; int n = 0; char tok[128]; int idx = 0;
            while (sscanf(p, "%127s%n", tok, &n) == 1) { if (idx >= 2) g_gcBattle.units[a].insert(tok); p += n; ++idx; }
        }
    }
    fclose(f);
    sceIoRemove(GC_BATTLE_PATH);
    std::string m = mission; for (char& c : m) c = (char)tolower((unsigned char)c);
    g_gcBattle.active = !g_gcBattle.mission.empty() && strcasecmp(g_gcBattle.mission.c_str(), m.c_str()) == 0;
    checkpointf("GALCON3 battle record: mission \"%s\" (this mission \"%s\") %s, player side \"%s\", planet \"%s\"", g_gcBattle.mission.c_str(),
                mission.c_str(), g_gcBattle.active ? "ACTIVE" : "not this mission", g_gcBattle.playerSide.c_str(), g_gcBattle.planet.c_str());
    for (const auto& side : g_gcBattle.units)
    {
        std::string types;
        for (const std::string& t : side.second) types += (types.empty() ? "" : ",") + t;
        checkpointf("GALCON3 record units: %s = %s", side.first.c_str(), types.empty() ? "(none)" : types.c_str());
    }
    for (const auto& b : g_gcBattle.bonus) checkpointf("GALCON3 record bonus: %s = %s", b.first.c_str(), b.second.c_str());
}
static void GcBattleWriteRecord()
{
    if (!g_gcBattle.active) return;
    FILE* f = fopen(GC_BATTLE_PATH, "wb");
    if (f == nullptr) { checkpoint("GALCON3 restart: could not re-write the battle record"); return; }
    fprintf(f, "mission %s\n", g_gcBattle.mission.c_str());
    fprintf(f, "planet %s\n", g_gcBattle.planet.c_str());
    fprintf(f, "player %s\n", g_gcBattle.playerSide.c_str());
    for (const auto& u : g_gcBattle.units)
    {
        fprintf(f, "units %s", u.first.c_str());
        for (const std::string& t : u.second) fprintf(f, " %s", t.c_str());
        fprintf(f, "\n");
    }
    for (const auto& b : g_gcBattle.bonus) fprintf(f, "bonus %s %s\n", b.first.c_str(), b.second.c_str());
    fclose(f);
    std::string bonus;
    for (const auto& b : g_gcBattle.bonus) bonus += (bonus.empty() ? "" : ",") + b.first + "=" + b.second;
    checkpointf("GALCON3 restart: battle record kept for the reload: mission \"%s\", player side \"%s\", planet \"%s\", bonus \"%s\"",
                g_gcBattle.mission.c_str(), g_gcBattle.playerSide.c_str(), g_gcBattle.planet.c_str(), bonus.c_str());
}
static bool GcRestartOldToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0; char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "gcrestartold")) s = 1; }
    }
    return s == 1;
}
static int Lua_ScriptCB_IsMissionSetupSaved(lua_State* L)
{
    lua_pushboolean(L, g_gcBattle.active ? 1 : 0);
    return 1;
}
static int Lua_ScriptCB_LoadMissionSetup(lua_State* L)
{
    if (!g_gcBattle.active) { lua_pushnil(L); return 1; }
    lua_newtable(L); const int t = lua_gettop(L);
    lua_pushstring(L, "units"); lua_newtable(L); const int u = lua_gettop(L);
    for (const auto& side : g_gcBattle.units)
    {
        lua_pushstring(L, side.first.c_str()); lua_newtable(L); const int s2 = lua_gettop(L);
        for (const std::string& type : side.second) { lua_pushstring(L, type.c_str()); lua_pushboolean(L, 1); lua_settable(L, s2); }
        lua_settable(L, u);
    }
    lua_settable(L, t);
    lua_pushstring(L, "world"); lua_pushstring(L, g_gcBattle.planet.empty() ? "spa" : g_gcBattle.planet.c_str()); lua_settable(L, t);
    return 1;
}

static int Lua_ReadDataFile(lua_State* L)
{
    int nargs = lua_gettop(L);
    if (nargs < 1) return 0;
    const char* lvlFile = lua_tostring(L, 1);
    DataFileRequest req;
    req.lvlFile = (lvlFile != nullptr) ? lvlFile : "";

    size_t semi = req.lvlFile.find(';');
    if (semi != std::string::npos)
    {
        std::string embeddedSub = req.lvlFile.substr(semi + 1);
        req.lvlFile = req.lvlFile.substr(0, semi);
        if (!embeddedSub.empty()) req.subResources.push_back(embeddedSub);
    }

    for (int i = 2; i <= nargs; ++i)
    {
        const char* sub = lua_tostring(L, i);
        if (sub != nullptr) req.subResources.push_back(sub);
    }
    g_dataFileManifest.push_back(req);
    logf("Lua: ReadDataFile(\"%s\", %u real sub-resource(s)) - real file-manifest entry #%u\n",
        req.lvlFile.c_str(), (unsigned)req.subResources.size(), (unsigned)g_dataFileManifest.size());
    return 0;
}

static int Lua_OpenAudioStream(lua_State* L)
{
    int nargs = lua_gettop(L);
    const char* lvlFile = (nargs >= 1) ? lua_tostring(L, 1) : nullptr;
    const char* streamName = (nargs >= 2) ? lua_tostring(L, 2) : nullptr;
    DataFileRequest req;
    req.lvlFile = (lvlFile != nullptr) ? lvlFile : "";
    if (streamName != nullptr) req.subResources.push_back(streamName);
    g_audioManifest.push_back(req);
    logf("Lua: OpenAudioStream(\"%s\", \"%s\") - real audio-manifest entry #%u\n",
        req.lvlFile.c_str(), streamName != nullptr ? streamName : "", (unsigned)g_audioManifest.size());
    return 0;
}

static int Lua_AudioStreamAppendSegments(lua_State* L)
{
    int nargs = lua_gettop(L);
    const char* lvlFile = (nargs >= 1) ? lua_tostring(L, 1) : nullptr;
    DataFileRequest req;
    req.lvlFile = (lvlFile != nullptr) ? lvlFile : "";
    for (int i = 2; i <= nargs; ++i)
    {
        if (lua_type(L, i) != LUA_TSTRING) continue;
        const char* seg = lua_tostring(L, i);
        if (seg != nullptr) req.subResources.push_back(seg);
    }
    g_audioManifest.push_back(req);
    logf("Lua: AudioStreamAppendSegments(\"%s\", %u real segment(s)) - real audio-manifest entry #%u\n",
        req.lvlFile.c_str(), (unsigned)req.subResources.size(), (unsigned)g_audioManifest.size());
    return 0;
}

static void InstallRealDataFileManifestAPI(lua_State* L)
{
    lua_register(L, "ReadDataFile", Lua_ReadDataFile);
    lua_register(L, "OpenAudioStream", Lua_OpenAudioStream);
    lua_register(L, "AudioStreamAppendSegments", Lua_AudioStreamAppendSegments);
}

static void DumpDataFileManifest()
{
    logf("=== REAL DATA FILE MANIFEST (%u model/class request(s)) ===\n", (unsigned)g_dataFileManifest.size());
    for (const DataFileRequest& req : g_dataFileManifest)
    {
        if (req.subResources.empty())
        {
            logf("  %s (whole file)\n", req.lvlFile.c_str());
            continue;
        }
        std::string joined;
        for (size_t i = 0; i < req.subResources.size(); ++i)
        {
            if (i > 0) joined += ", ";
            joined += req.subResources[i];
        }
        logf("  %s: %s\n", req.lvlFile.c_str(), joined.c_str());
    }
    logf("=== REAL AUDIO MANIFEST (%u stream/segment request(s)) ===\n", (unsigned)g_audioManifest.size());
    for (const DataFileRequest& req : g_audioManifest)
    {
        std::string joined;
        for (size_t i = 0; i < req.subResources.size(); ++i)
        {
            if (i > 0) joined += ", ";
            joined += req.subResources[i];
        }
        logf("  %s: %s\n", req.lvlFile.c_str(), joined.c_str());
    }
    logf("=== END REAL MANIFEST ===\n");
}

static void InstallRealTeamAPI(lua_State* L)
{
    lua_register(L, "SetTeamName", Lua_SetTeamName);
    lua_register(L, "AddCameraShot", Lua_AddCameraShot);
    lua_register(L, "SetTeamAsEnemy", Lua_SetTeamAsEnemy);
    lua_register(L, "SetTeamAsFriend", Lua_SetTeamAsFriend);
    lua_register(L, "SetUnitCount", Lua_SetUnitCount);
    lua_register(L, "AddUnitClass", Lua_AddUnitClass);
    lua_register(L, "SetAIViewMultiplier", Lua_SetAIViewMultiplier);
    lua_register(L, "ScriptCB_GetAutoAssignTeams", Lua_ScriptCB_GetAutoAssignTeams);
    lua_register(L, "SetReinforcementCount", Lua_SetReinforcementCount);
    lua_register(L, "AddReinforcements", Lua_AddReinforcements);
    lua_register(L, "SetHeroClass", Lua_SetHeroClass);
    lua_register(L, "SetTeamIcon", Lua_SetTeamIcon);
    lua_register(L, "SetBleedRate", Lua_SetBleedRate);
    lua_register(L, "ScriptCB_IsMissionSetupSaved", Lua_ScriptCB_IsMissionSetupSaved);
    lua_register(L, "ScriptCB_LoadMissionSetup", Lua_ScriptCB_LoadMissionSetup);
}

static const char* LuaBufferReader(lua_State* L, void* ud, size_t* sz)
{
    (void)L;
    LuaBufferReaderState* rs = (LuaBufferReaderState*)ud;
    if (rs->done) { *sz = 0; return nullptr; }
    rs->done = true;
    *sz = rs->size;
    return rs->data;
}

static void TestLuaVM(const std::string& lvlPath, const char* scriptName)
{
    checkpoint(("checkpoint: MILESTONE 15 - about to load script \"" + std::string(scriptName) + "\" from " + lvlPath).c_str());

    if (!FileExists(lvlPath.c_str()))
    {
        logf("Lua VM test: \"%s\" not found - skipping\n", lvlPath.c_str());
        return;
    }

    Level* scriptLvl = nullptr;
    try
    {
        scriptLvl = TimedLevelFromFile(lvlPath.c_str());
    }
    catch (const std::exception& e)
    {
        checkpoint(("checkpoint: MILESTONE 15 - Level::FromFile THREW: " + std::string(e.what())).c_str());
        logf("Lua VM test: \"%s\" threw an exception while loading (%s) - skipping\n", lvlPath.c_str(), e.what());
        return;
    }
    if (scriptLvl == nullptr)
    {
        logf("Lua VM test: \"%s\" Level::FromFile returned null - skipping\n", lvlPath.c_str());
        return;
    }

    const Script* script = scriptLvl->GetScript(String(scriptName));
    if (script == nullptr)
    {
        logf("Lua VM test: script \"%s\" not found in %s - skipping\n", scriptName, lvlPath.c_str());
        return;
    }

    const uint8_t* data = nullptr;
    size_t size = 0;
    if (!script->GetData(data, size) || data == nullptr || size == 0)
    {
        logf("Lua VM test: script \"%s\" has no data - skipping\n", scriptName);
        return;
    }
    logf("Lua VM test: real script \"%s\" is %u bytes, first 4 = %02x %02x %02x %02x (expect 1b 4c 75 61, the Lua bytecode signature)\n",
        scriptName, (unsigned)size, data[0], data[1], data[2], data[3]);

    checkpoint("checkpoint: MILESTONE 15 - about to lua_open()");
    lua_State* L = lua_open();
    if (L == nullptr)
    {
        logf("Lua VM test: lua_open() returned null - VM init failed\n");
        return;
    }
    checkpoint("checkpoint: MILESTONE 15 - lua_open() succeeded");

    luaopen_base(L);
    luaopen_table(L);
    luaopen_string(L);
    luaopen_math(L);
    checkpoint("checkpoint: MILESTONE 15 - standard libraries opened");

    InstallGenericAPIStubs(L);
    checkpoint("checkpoint: MILESTONE 16 - generic API stub catch-all installed");

    InstallRealTeamAPI(L);
    checkpoint("checkpoint: MILESTONE 17 - real team-setup API bound");

    {
        lua_getglobal(L, "SetTeamName");
        lua_pushnumber(L, 0);
        lua_pushstring(L, "Republic");
        lua_pcall(L, 2, 0, 0);

        lua_getglobal(L, "SetTeamName");
        lua_pushnumber(L, 1);
        lua_pushstring(L, "CIS");
        lua_pcall(L, 2, 0, 0);

        lua_getglobal(L, "SetUnitCount");
        lua_pushnumber(L, 0);
        lua_pushnumber(L, 100);
        lua_pcall(L, 2, 0, 0);
        checkpoint("checkpoint: MILESTONE 17 - overlay self-test: called SetTeamName/SetUnitCount directly");
    }

    {
        lua_getglobal(L, "ScriptCB_SetPlayerStatsPoints");
        int t = lua_type(L, -1);
        checkpoint(("checkpoint: MILESTONE 16 - self-test lua_getglobal(ScriptCB_SetPlayerStatsPoints) type=" + std::to_string(t) + " (6=function expected)").c_str());
        if (t == LUA_TFUNCTION)
        {
            lua_pushnumber(L, 42.0);
            int selfCallResult = lua_pcall(L, 1, 0, 0);
            checkpoint(("checkpoint: MILESTONE 16 - self-test manual call result=" + std::to_string(selfCallResult)).c_str());
        }
        else
        {
            lua_pop(L, 1);
        }
    }

    LuaBufferReaderState rs;
    rs.data = (const char*)data;
    rs.size = size;
    rs.done = false;

    checkpoint("checkpoint: MILESTONE 15 - about to lua_load() real game bytecode");
    int loadResult = lua_load(L, LuaBufferReader, &rs, scriptName);
    if (loadResult != 0)
    {
        const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
        checkpoint(("checkpoint: MILESTONE 15 - lua_load() FAILED: " + std::string(err)).c_str());
        logf("Lua VM test: lua_load() FAILED (code %d): %s\n", loadResult, err);
        lua_close(L);
        return;
    }
    checkpoint("checkpoint: MILESTONE 15 - lua_load() SUCCEEDED - real SWBF2 bytecode parsed correctly");
    logf("Lua VM test: lua_load() succeeded - real game bytecode parsed into a callable Lua function\n");

    checkpoint("checkpoint: MILESTONE 15 - about to lua_pcall() it");
    int callResult = lua_pcall(L, 0, 0, 0);
    if (callResult != 0)
    {
        const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
        checkpoint(("checkpoint: MILESTONE 15 - lua_pcall() returned an error (expected at this stage): " + std::string(err)).c_str());
        logf("Lua VM test: lua_pcall() returned an error (code %d, EXPECTED - no API bound yet): %s\n", callResult, err);
    }
    else
    {
        checkpoint("checkpoint: MILESTONE 15 - lua_pcall() completed with NO error");
        logf("Lua VM test: lua_pcall() completed with no error (script needed no unbound API calls)\n");

        logf("Lua VM test: enumerating global functions defined by \"%s\":\n", scriptName);
        std::vector<std::string> definedFunctions;
        lua_pushnil(L);
        while (lua_next(L, LUA_GLOBALSINDEX) != 0)
        {
            if (lua_type(L, -1) == LUA_TFUNCTION && lua_type(L, -2) == LUA_TSTRING)
            {
                const char* fname = lua_tostring(L, -2);
                if (fname != nullptr) definedFunctions.push_back(fname);
            }
            lua_pop(L, 1);
        }
        for (const std::string& fname : definedFunctions)
        {
            logf("  global function defined: %s\n", fname.c_str());
        }
        checkpoint(("checkpoint: MILESTONE 17 - found " + std::to_string(definedFunctions.size()) +
            " global function(s) after running " + scriptName).c_str());

        static const std::set<std::string> knownNonScriptGlobals = {
            "print", "type", "tostring", "tonumber", "pairs", "ipairs", "next",
            "assert", "error", "pcall", "xpcall", "unpack", "select", "rawget",
            "rawset", "rawequal", "setmetatable", "getmetatable", "loadstring",
            "dofile", "gcinfo", "collectgarbage", "newproxy", "loadfile", "load",
            "require", "_ALERT",
            "SetTeamName", "SetTeamAsEnemy", "SetTeamAsFriend", "SetUnitCount",
            "AddUnitClass", "ScriptCB_GetAutoAssignTeams",
            "SetReinforcementCount", "AddReinforcements", "SetHeroClass",
            "SetTeamIcon", "SetBleedRate", "ScriptCB_IsMissionSetupSaved",
            "ScriptCB_LoadMissionSetup",
        };
        for (const std::string& fname : definedFunctions)
        {
            if (knownNonScriptGlobals.count(fname) > 0) continue;
            checkpoint(("checkpoint: MILESTONE 17 - about to explicitly call \"" + fname + "\"()").c_str());
            lua_getglobal(L, fname.c_str());
            int explicitResult = lua_pcall(L, 0, 0, 0);
            if (explicitResult != 0)
            {
                const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
                logf("Lua VM test: calling \"%s\"() returned an error: %s\n", fname.c_str(), err);
                checkpoint(("checkpoint: MILESTONE 17 - calling \"" + fname + "\"() returned an error: " + std::string(err)).c_str());
                lua_pop(L, 1);
            }
            else
            {
                logf("Lua VM test: calling \"%s\"() completed with no error\n", fname.c_str());
                checkpoint(("checkpoint: MILESTONE 17 - calling \"" + fname + "\"() completed with no error").c_str());
            }
        }
    }

    lua_close(L);
    checkpoint("checkpoint: MILESTONE 15 - lua_close() done, test complete");
}

static int RunScriptChunkAndCallbacks(lua_State* L, Level* lvl, const char* scriptName,
    std::set<std::string>& alreadyHandled)
{
    const Script* script = lvl->GetScript(String(scriptName));
    if (script == nullptr)
    {
        logf("RunRealMissionScripts: script \"%s\" not found - skipping\n", scriptName);
        return 0;
    }
    const uint8_t* data = nullptr;
    size_t size = 0;
    if (!script->GetData(data, size) || data == nullptr || size == 0)
    {
        logf("RunRealMissionScripts: script \"%s\" has no data - skipping\n", scriptName);
        return 0;
    }
    logf("RunRealMissionScripts: loading real script \"%s\" (%u bytes)\n", scriptName, (unsigned)size);
    checkpoint(("checkpoint: MILESTONE 26 - about to load+run \"" + std::string(scriptName) + "\"").c_str());

    LuaBufferReaderState rs;
    rs.data = (const char*)data;
    rs.size = size;
    rs.done = false;

    int topBeforeLoad = lua_gettop(L);

    if (lua_load(L, LuaBufferReader, &rs, scriptName) != 0)
    {
        const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
        logf("RunRealMissionScripts: lua_load(\"%s\") FAILED: %s\n", scriptName, err);
        lua_pop(L, 1);
        return 0;
    }

    int nret = 0;
    if (lua_pcall(L, 0, LUA_MULTRET, 0) != 0)
    {
        const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
        logf("RunRealMissionScripts: running \"%s\"'s top-level chunk returned an error: %s\n", scriptName, err);
        checkpoint(("checkpoint: MILESTONE 26 - \"" + std::string(scriptName) + "\" top-level error: " + std::string(err)).c_str());
        lua_pop(L, 1);
    }
    else
    {
        nret = lua_gettop(L) - topBeforeLoad;
    }

    std::vector<std::string> definedFunctions;
    lua_pushnil(L);
    while (lua_next(L, LUA_GLOBALSINDEX) != 0)
    {
        if (lua_type(L, -1) == LUA_TFUNCTION && lua_type(L, -2) == LUA_TSTRING)
        {
            const char* fname = lua_tostring(L, -2);
            if (fname != nullptr) definedFunctions.push_back(fname);
        }
        lua_pop(L, 1);
    }

    bool calledSomethingThisRound = true;
    while (calledSomethingThisRound)
    {
        calledSomethingThisRound = false;
        for (const std::string& fname : definedFunctions)
        {
            if (alreadyHandled.count(fname) > 0) continue;

            if (fname == "ScriptInit" || fname == "ScriptPostLoad") continue;

            lua_getglobal(L, fname.c_str());
            if (lua_iscfunction(L, -1))
            {
                lua_pop(L, 1);
                alreadyHandled.insert(fname);
                continue;
            }
            if (g_timerCallbackPointers.count(lua_topointer(L, -1)) > 0)
            {
                lua_pop(L, 1);
                continue;
            }
            alreadyHandled.insert(fname);
            lua_pop(L, 1);
            continue;
            calledSomethingThisRound = true;

            checkpoint(("checkpoint: MILESTONE 26 - about to call \"" + fname + "\"() from \"" + scriptName + "\"").c_str());
            int result = lua_pcall(L, 0, 0, 0);
            if (result != 0)
            {
                const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
                logf("RunRealMissionScripts: \"%s\"'s \"%s\"() returned an error: %s\n", scriptName, fname.c_str(), err);
                lua_pop(L, 1);
            }
            else
            {
                logf("RunRealMissionScripts: \"%s\"'s \"%s\"() completed with no error\n", scriptName, fname.c_str());
            }
        }
    }
    for (const std::string& fname : definedFunctions)
    {
        if (alreadyHandled.count(fname) == 0)
            logf("RunRealMissionScripts: \"%s\"'s \"%s\"() is a real registered timer callback - not auto-calling it directly, only its real timer will\n", scriptName, fname.c_str());
    }

    return nret;
}

static void CacheDoFileResult(lua_State* L, const char* name, int nret)
{
    if (nret <= 0)
    {
        g_doFileCachedRef[name] = LUA_NOREF;
        return;
    }
    if (nret > 1) lua_pop(L, nret - 1);
    g_doFileCachedRef[name] = luaL_ref(L, LUA_REGISTRYINDEX);
}

static void DumpGlobalTableKeys(lua_State* L, const char* globalName)
{
    lua_getglobal(L, globalName);
    int t = lua_type(L, -1);
    logf("MILESTONE 43: global \"%s\" has type %d (5=table, 0=nil)\n", globalName, t);
    if (t != LUA_TTABLE) { lua_pop(L, 1); return; }

    lua_pushnil(L);
    while (lua_next(L, -2) != 0)
    {
        const char* keyStr = (lua_type(L, -2) == LUA_TSTRING) ? lua_tostring(L, -2) : "(non-string key)";
        int valType = lua_type(L, -1);
        logf("MILESTONE 43: \"%s\".\"%s\" = type %d\n", globalName, keyStr, valType);
        lua_pop(L, 1);
    }
    lua_pop(L, 1);
}

static int Lua_ScriptCB_DoFile(lua_State* L)
{
    const char* name = lua_tostring(L, 1);
    if (name == nullptr)
    {
        logf("Lua: ScriptCB_DoFile() called with no/non-string script name argument - skipping\n");
        return 0;
    }

    auto cached = g_doFileCachedRef.find(name);
    if (cached != g_doFileCachedRef.end())
    {
        logf("Lua: ScriptCB_DoFile(\"%s\") - already loaded this session, returning its real cached value (real DoFile/module-cache idempotency)\n", name);
        if (cached->second == LUA_NOREF) return 0;
        lua_rawgeti(L, LUA_REGISTRYINDEX, cached->second);
        return 1;
    }
    if (g_doFileLvl == nullptr || g_doFileL == nullptr || g_doFileAlreadyHandled == nullptr)
    {
        logf("Lua: ScriptCB_DoFile(\"%s\") called outside RunRealMissionScripts() - no mission Level to load it from, skipping\n", name);
        return 0;
    }
    logf("Lua: ScriptCB_DoFile(\"%s\") - real recursive script load\n", name);
    checkpoint(("checkpoint: MILESTONE 27 - ScriptCB_DoFile(\"" + std::string(name) + "\") - real recursive load").c_str());
    int nret = RunScriptChunkAndCallbacks(g_doFileL, g_doFileLvl, name, *g_doFileAlreadyHandled);
    logf("Lua: ScriptCB_DoFile(\"%s\") - real top-level chunk returned %d value(s)\n", name, nret);
    CacheDoFileResult(L, name, nret);

    auto justCached = g_doFileCachedRef.find(name);
    if (justCached->second == LUA_NOREF) return 0;
    lua_rawgeti(L, LUA_REGISTRYINDEX, justCached->second);
    return 1;
}

static void InstallRealDoFileAPI(lua_State* L)
{
    lua_register(L, "ScriptCB_DoFile", Lua_ScriptCB_DoFile);
}

std::vector<TimerState> g_timers;
static std::map<std::string, size_t> g_timerNameToIndex;
static size_t g_timersAtSnapshot = 0;

static int Lua_CreateTimer(lua_State* L)
{
    const char* name = lua_tostring(L, 1);
    if (name == nullptr) { lua_pushnil(L); return 1; }
    if (g_timerNameToIndex.find(name) != g_timerNameToIndex.end())
    {
        checkpointf("Lua: CreateTimer(\"%s\") - a timer with this real name already exists, returning nil (real Phoenix/PhxTimerDB behavior)", name);
        lua_pushnil(L);
        return 1;
    }
    TimerState t;
    t.name = name;
    size_t idx = g_timers.size();
    g_timers.push_back(t);
    g_timerNameToIndex[name] = idx;
    checkpointf("Lua: CreateTimer(\"%s\") -> real handle %u", name, (unsigned)idx);
    lua_pushnumber(L, (lua_Number)idx);
    return 1;
}

static bool CheckTimerHandle(lua_State* L, int argIdx, size_t& outIdx)
{
    if (!lua_isnumber(L, argIdx)) return false;
    lua_Number n = lua_tonumber(L, argIdx);
    if (n < 0 || (size_t)n >= g_timers.size()) return false;
    outIdx = (size_t)n;
    return g_timers[outIdx].inUse;
}

static int Lua_OnTimerElapse(lua_State* L)
{
    size_t idx;
    if (!lua_isfunction(L, 1) || !CheckTimerHandle(L, 2, idx))
    {
        checkpointf("Lua: OnTimerElapse() called with a bad callback/handle - ignoring");
        return 0;
    }
    g_timerCallbackPointers.insert(lua_topointer(L, 1));

    lua_pushvalue(L, 1);
    if (g_timers[idx].callbackRef != LUA_NOREF)
    {
        luaL_unref(L, LUA_REGISTRYINDEX, g_timers[idx].callbackRef);
        g_timers[idx].callbackRef = LUA_NOREF;
    }
    g_timers[idx].callbackRef = luaL_ref(L, LUA_REGISTRYINDEX);
    checkpointf("Lua: OnTimerElapse(callback, \"%s\"/%u) - real callback registered (ref=%d)", g_timers[idx].name.c_str(), (unsigned)idx, g_timers[idx].callbackRef);
    lua_pushnumber(L, (lua_Number)g_timers[idx].callbackRef);
    return 1;
}

static int Lua_SetTimerValue(lua_State* L)
{
    size_t idx;
    if (!CheckTimerHandle(L, 1, idx) || !lua_isnumber(L, 2)) return 0;
    g_timers[idx].value = (float)lua_tonumber(L, 2);
    checkpointf("Lua: SetTimerValue(\"%s\"/%u, %.2f)", g_timers[idx].name.c_str(), (unsigned)idx, g_timers[idx].value);
    return 0;
}

static int Lua_StartTimer(lua_State* L)
{
    size_t idx;
    if (!CheckTimerHandle(L, 1, idx)) return 0;
    g_timers[idx].running = true;
    checkpointf("Lua: StartTimer(\"%s\"/%u) - value=%.2f rate=%.2f", g_timers[idx].name.c_str(), (unsigned)idx, g_timers[idx].value, g_timers[idx].rate);
    return 0;
}

static int Lua_StopTimer(lua_State* L)
{
    size_t idx;
    if (!CheckTimerHandle(L, 1, idx)) return 0;
    g_timers[idx].running = false;
    checkpointf("Lua: StopTimer(\"%s\"/%u) - real value at stop=%.2f", g_timers[idx].name.c_str(), (unsigned)idx, g_timers[idx].value);
    return 0;
}

static int Lua_SetTimerRate(lua_State* L)
{
    size_t idx;
    if (!CheckTimerHandle(L, 1, idx) || !lua_isnumber(L, 2)) return 0;
    g_timers[idx].rate = (float)lua_tonumber(L, 2);
    checkpointf("Lua: SetTimerRate(\"%s\"/%u, %.2f)", g_timers[idx].name.c_str(), (unsigned)idx, g_timers[idx].rate);
    return 0;
}

static int Lua_DestroyTimer(lua_State* L)
{
    size_t idx;
    if (!CheckTimerHandle(L, 1, idx)) return 0;
    checkpointf("Lua: DestroyTimer(\"%s\"/%u) - real value at destroy=%.2f running=%d", g_timers[idx].name.c_str(), (unsigned)idx, g_timers[idx].value, (int)g_timers[idx].running);
    if (g_timers[idx].callbackRef != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, g_timers[idx].callbackRef);
    g_timers[idx].callbackRef = LUA_NOREF;
    g_timerNameToIndex.erase(g_timers[idx].name);
    g_timers[idx].inUse = false;
    g_timers[idx].running = false;
    return 0;
}

static int Lua_FindTimer(lua_State* L)
{
    const char* name = lua_tostring(L, 1);
    if (name != nullptr)
    {
        auto it = g_timerNameToIndex.find(name);
        if (it != g_timerNameToIndex.end()) { lua_pushnumber(L, (lua_Number)it->second); return 1; }
    }
    lua_pushnil(L);
    return 1;
}

static int Lua_GetTimerValue(lua_State* L)
{
    int idx = (int)lua_tonumber(L, 1);
    lua_Number v = 0;
    if (idx >= 0 && (size_t)idx < g_timers.size() && g_timers[idx].inUse) v = (lua_Number)g_timers[idx].value;
    lua_pushnumber(L, v);
    return 1;
}
void HudObjectiveTimerSet(int timerIdx);
extern bool g_showTimerOldDbg;
int Lua_ShowTimer(lua_State* L)
{
    if (g_showTimerOldDbg) return 0;
    size_t idx;
    HudObjectiveTimerSet(CheckTimerHandle(L, 1, idx) ? (int)idx : -1);
    return 0;
}
static int Lua_ReleaseTimerElapse(lua_State* L)
{
    if (!lua_isnumber(L, 1)) return 0;
    const int handle = (int)lua_tonumber(L, 1);
    unsigned cleared = 0;
    for (size_t i = 0; i < g_timers.size(); ++i)
    {
        if (g_timers[i].callbackRef == handle) { g_timers[i].callbackRef = LUA_NOREF; ++cleared; }
    }
    if (cleared == 0)
    {
        checkpointf("Lua: ReleaseTimerElapse(ref=%d) - no timer owns this handle (destroyed or already released), ignored", handle);
        return 0;
    }
    luaL_unref(L, LUA_REGISTRYINDEX, handle);
    checkpointf("Lua: ReleaseTimerElapse(ref=%d) - released (%u timer(s) now have no handler)", handle, cleared);
    return 0;
}

const std::vector<PlacedInstance>* g_placedForScripts = nullptr;
std::vector<ScriptEntityInfo> g_scriptEntities;
std::map<std::string, int> g_scriptEntitiesByName;

static const std::vector<ModelData>* g_uniqueModelsForSpawn = nullptr;
static std::vector<ModelData>* g_uniqueModelsForAnim = nullptr;
const std::vector<PlacedInstance> g_emptyPlaced;

std::vector<CriticalSystemState> g_criticalSystems;
bool g_spaceAssaultOn = false;
static bool g_spaceBoardDbg = false;
static bool g_spaceBoardOld = false;
static bool g_spaceKillHullDbg = false;
static bool g_sysPtsOldDbg = false;
static bool g_spaceBombDbg = false;
static bool g_lifeFxDbg = false;
static bool g_shieldTubeDbg = false;
static bool g_shieldPropOldDbg = false;
static bool g_lifeSupDbg = false;
static bool g_hudNameDbg = false;
static bool g_hudPickDbg = false;
static bool g_hudPickOldDbg = false;
static int  g_hudPickSubject = -1;
static int  g_lifeSupView = -1;

std::vector<PlacedDestructibleState> g_placedDestructibles;
static std::unordered_map<int, int> g_placedDestructibleByIndex;
static std::unordered_map<std::string, size_t> g_placedDestructibleDeadModel;
static std::unordered_map<std::string, std::string> g_classDeadGeometry;
static std::unordered_set<std::string> g_classDestructibleNoDead;
static bool g_placedDestructiblesResolved = false;
static int DestructibleIndexForPlaced(size_t placedIdx)
{
    auto it = g_placedDestructibleByIndex.find((int)placedIdx);
    return (it == g_placedDestructibleByIndex.end()) ? -1 : it->second;
}
static bool g_sysDamageOldDbg = false;
static std::map<int, int> g_instAuthoredTeam;
static std::string g_mapWorldName, g_mapTerrainName;
static bool g_bldgTeamOldDbg = false;
static bool g_sysDamageDbg = false;
static bool g_shieldHitDbg = false;
static bool g_turretHpDbg = false;
static int   g_thpDbgHudVeh  = -1;
static int   g_thpDbgHudKind = 0;
static float g_thpDbgHudFrac = -1.0f;
static float g_thpDbgHudMaxHp = 0.0f, g_thpDbgHudHp = 0.0f;
static bool g_targetHoldOldDbg = false;
static bool g_turbarLiveOldDbg = false;
static bool g_playerFireHeld = false;
static bool g_turretHpOldDbg = false;
static inline float VehicleHitScale(const VehicleState& v, const WeaponStats& w)
{
    if (g_turretHpOldDbg) return w.ordVehicleScale;
    return v.isTurret ? w.ordBuildingScale : w.ordVehicleScale;
}
static void ScriptSetVehicleTeam(const std::string& lowerName, int team);
static bool g_sprintOldDbg = false;
static bool g_matchEndDbg = false;
static bool g_hudLimitOldDbg = false;
static bool g_hudHuntOldDbg = false;
void MatchEndLog(const char* what, int team, int score);
static float g_spaceAssaultScoreLimit = 180.0f;
static float g_spaceAssaultClock = 0.0f, g_spaceAssaultNextDamage = 0.0f, g_spaceAssaultNextKill = 0.0f;
static float g_spaceCheatBias = -1.0f;
static std::vector<int> g_onTeamPointsChangeRefs;
static std::vector<int> g_releasedTeamPointsRefs;
struct NamedKillCallback { std::string lower; int ref; };
static std::vector<NamedKillCallback> g_onObjectKillNameRefs;
static std::vector<NamedKillCallback> g_onObjectDamageNameRefs;
static std::unordered_map<std::string, float> g_classMaxHealth;

static std::string g_spaceHudShip[3], g_spaceHudShield[3], g_spaceHudCrit[3];
static std::set<std::string> g_spaceLockOnNames;
static bool g_smallMapDisabled = false;
static float g_spaceShieldFlash[3] = { 0.0f, 0.0f, 0.0f };
static float g_spaceLastShield[3] = { -1.0f, -1.0f, -1.0f };
static float g_spaceShieldFrac[3] = { 0.0f, 0.0f, 0.0f };

static float SpaceAssaultRand01() { return (float)rand() / (float)RAND_MAX; }
static void TickSpaceAssault(float dt);
static bool g_spaceTickOldDbg = false;
static bool g_spaceExchangeOldDbg = false;
static bool g_sysCheatOldDbg = false;
static bool g_sysVisionOldDbg = false;
static uint32_t g_sysVisPicked = 0, g_sysVisBlocked = 0;
static bool g_sysCheatDbg = false;
static float g_camFrustumPlanes[6][4] = {}; static bool g_camFrustumValid = false;
static void ResolveCriticalSystemPlaced()
{
    if (g_placedForScripts == nullptr) return;
    for (CriticalSystemState& s : g_criticalSystems)
    {
        if (s.placed != SIZE_MAX || s.placedSearched) continue;
        s.placedSearched = true;
        for (size_t i = 0; i < g_placedForScripts->size(); ++i)
            if (strcasecmp((*g_placedForScripts)[i].instName.c_str(), s.name.c_str()) == 0)
            {
                s.placed = i; s.pos = (*g_placedForScripts)[i].position;
                if (g_uniqueModelsForSpawn != nullptr && (*g_placedForScripts)[i].modelIndex < g_uniqueModelsForSpawn->size())
                {
                    const ModelData& pmd = (*g_uniqueModelsForSpawn)[(*g_placedForScripts)[i].modelIndex];
                    s.sysRadius = fmaxf(10.0f, pmd.boundRadius);
                    const PlacedInstance& ppi = (*g_placedForScripts)[i];
                    const Vector3 bc = QuatRotateVector(ppi.rotation, pmd.boundCenter);
                    s.colCenter = Vector3(ppi.position.m_X + bc.m_X, ppi.position.m_Y + bc.m_Y, ppi.position.m_Z + bc.m_Z);
                    s.colRadius = pmd.boundRadius;
                }
                for (size_t t = 0; t < g_rscWorld.triObj.size(); ++t)
                    if (g_rscWorld.triObj[t] == (int32_t)i) s.triIdx.push_back((uint32_t)t);
                if (!s.triIdx.empty())
                {
                    rsc::V3 c(0, 0, 0); size_t nv = 0;
                    for (uint32_t t : s.triIdx)
                        for (int k = 0; k < 3; ++k) { c = c + g_rscWorld.tri[(size_t)t * 3 + k]; ++nv; }
                    c = c * (1.0f / (float)nv);
                    float r2 = 0.0f;
                    for (uint32_t t : s.triIdx)
                        for (int k = 0; k < 3; ++k) { const rsc::V3 d = g_rscWorld.tri[(size_t)t * 3 + k] - c; r2 = fmaxf(r2, rsc::Dot(d, d)); }
                    s.aimPos = Vector3(c.x, c.y, c.z); s.geomRadius = sqrtf(r2);
                }
                else { s.aimPos = s.pos; s.geomRadius = s.sysRadius; }
                if (s.colRadius <= 0.0f) { s.colCenter = s.aimPos; s.colRadius = 10.0f; }
                checkpointf("SPACE system \"%s\" -> placed #%u (\"%s\") origin (%.1f,%.1f,%.1f) radius %.0f | %u tri(s), geometry centre (%.1f,%.1f,%.1f) r %.0f",
                            s.name.c_str(), (unsigned)i, (*g_placedForScripts)[i].instName.c_str(), s.pos.m_X, s.pos.m_Y, s.pos.m_Z, s.sysRadius,
                            (unsigned)s.triIdx.size(), s.aimPos.m_X, s.aimPos.m_Y, s.aimPos.m_Z, s.geomRadius);
                break;
            }
        if (s.placed == SIZE_MAX) checkpointf("SPACE system \"%s\": no placed instance with that name (damage by name only)", s.name.c_str());
    }
}
static void ResetShieldObjsForRestart();
static void ResetSpaceAssaultForRestart()
{
    for (CriticalSystemState& s : g_criticalSystems)
    {
        s.alive = true; s.sysHealth = s.sysMaxHealth; s.sysShield = s.sysMaxShield;
        s.lastHudHealth = -1.0f; s.hudFlash = 0.0f;
        if (s.placed != SIZE_MAX) g_rscWorld.SetObjectCollision((int32_t)s.placed, true);
    }
    g_spaceAssaultClock = 0.0f; g_spaceAssaultNextDamage = g_spaceAssaultNextKill = 0.0f; g_spaceCheatBias = -1.0f;
    ResetShieldObjsForRestart();
    if (!g_criticalSystems.empty()) checkpointf("SPACE restart: %u critical system(s) restored", (unsigned)g_criticalSystems.size());
}
int CriticalSystemByName(const std::string& name)
{
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    for (size_t i = 0; i < g_criticalSystems.size(); ++i) if (g_criticalSystems[i].lower == l) return (int)i;
    return -1;
}

struct ShieldObjState
{
    std::string name;
    std::string lower;
    std::string cls;
    size_t placed = SIZE_MAX;
    bool placedSearched = false;
    int team = 0;
    float cur = 0.0f, max = 0.0f, add = 0.0f;
};
static std::vector<ShieldObjState> g_shieldObjs;
static std::map<int, int> g_shieldObjByPlaced;
static bool g_shieldPoolOldDbg = false;
static float g_sysHitShieldDamage = -1.0f;
static bool g_shieldScaleOldDbg = false;
struct SysShieldDamageScope
{
    explicit SysShieldDamageScope(float shieldDamage) { g_sysHitShieldDamage = g_shieldScaleOldDbg ? -1.0f : shieldDamage; }
    ~SysShieldDamageScope() { g_sysHitShieldDamage = -1.0f; }
};
static float ShieldAbsorbRetail(float cur, float healthDamage, float& healthFrac)
{
    const float sh = (g_sysHitShieldDamage >= 0.0f) ? g_sysHitShieldDamage : healthDamage;
    if (sh <= 0.0f) { healthFrac = 1.0f; return 0.0f; }
    if (sh > cur) { healthFrac = 1.0f - cur / sh; return cur; }
    healthFrac = 0.0f; return sh;
}
static int CriticalTeamFromClass(const std::string& cls, const std::string& name);
static int CriticalTeamFromClassTokens(const std::string& text);

static int ShieldObjByName(const std::string& name)
{
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    for (size_t i = 0; i < g_shieldObjs.size(); ++i) if (g_shieldObjs[i].lower == l) return (int)i;
    return -1;
}
static void ResolveShieldObjs()
{
    if (g_placedForScripts == nullptr) return;
    for (ShieldObjState& s : g_shieldObjs)
    {
        if (s.placed != SIZE_MAX || s.placedSearched) continue;
        s.placedSearched = true;
        for (size_t i = 0; i < g_placedForScripts->size(); ++i)
            if (strcasecmp((*g_placedForScripts)[i].instName.c_str(), s.name.c_str()) == 0)
            {
                s.placed = i; s.team = (*g_placedForScripts)[i].team;
                s.cls = (*g_placedForScripts)[i].worldClass;
                if (s.team < 1) s.team = CriticalTeamFromClass(s.cls, s.name);
                {   const auto at = g_instAuthoredTeam.find((int)i);
                    if (at != g_instAuthoredTeam.end() && at->second >= 1 && !g_bldgTeamOldDbg) s.team = at->second; }
                g_shieldObjByPlaced[(int)i] = (int)(&s - &g_shieldObjs[0]);
                checkpointf("SHIELDS2 \"%s\" (%s, placed #%d, team %d) carries its own shield pool %.0f/%.0f +%.0f/s (T1d Damageable; LinkedShields lists it)",
                            s.name.c_str(), s.cls.c_str(), (int)i, s.team, s.cur, s.max, s.add);
                break;
            }
    }
}
void ShieldObjSetProp(const char* name, const char* propLower, float value)
{
    if (name == nullptr || propLower == nullptr) return;
    if (g_shieldPoolOldDbg) return;
    int i = ShieldObjByName(name);
    if (i < 0)
    {
        ShieldObjState s; s.name = name; s.lower = name;
        for (char& c : s.lower) c = (char)tolower((unsigned char)c);
        g_shieldObjs.push_back(s);
        i = (int)g_shieldObjs.size() - 1;
    }
    ShieldObjState& s = g_shieldObjs[(size_t)i];
    if (strcmp(propLower, "curshield") == 0) s.cur = value;
    else if (strcmp(propLower, "maxshield") == 0) s.max = value;
    else if (strcmp(propLower, "addshield") == 0) s.add = value;
}
bool ShieldObjGet(const std::string& name, float& cur, float& max, float& add)
{
    const int i = ShieldObjByName(name);
    if (i < 0) return false;
    cur = g_shieldObjs[(size_t)i].cur; max = g_shieldObjs[(size_t)i].max; add = g_shieldObjs[(size_t)i].add;
    return true;
}
static void ShieldObjsRegen(float dt)
{
    for (ShieldObjState& s : g_shieldObjs)
        if (s.max > 0.0f && s.cur < s.max && s.add > 0.0f) s.cur = fminf(s.max, s.cur + s.add * dt);
}
static void ResetShieldObjsForRestart()
{
    for (ShieldObjState& s : g_shieldObjs) s.cur = s.max;
}
static bool SystemClosestSurface(int idx, const Vector3& p, Vector3& out, float& dist)
{
    if (idx < 0 || (size_t)idx >= g_criticalSystems.size()) return false;
    const CriticalSystemState& s = g_criticalSystems[(size_t)idx];
    if (s.triIdx.empty()) return false;
    const rsc::V3 q0(p.m_X, p.m_Y, p.m_Z);
    float best = 1.0e30f; rsc::V3 bestPt;
    for (uint32_t t : s.triIdx)
    {
        const rsc::V3& a = g_rscWorld.tri[(size_t)t * 3 + 0];
        const rsc::V3& b = g_rscWorld.tri[(size_t)t * 3 + 1];
        const rsc::V3& c = g_rscWorld.tri[(size_t)t * 3 + 2];
        const rsc::V3 q = rsc::ClosestOnTri(q0, a, b, c);
        const rsc::V3 d = q0 - q;
        const float d2 = rsc::Dot(d, d);
        if (d2 < best) { best = d2; bestPt = q; }
    }
    if (best >= 1.0e29f) return false;
    out = Vector3(bestPt.x, bestPt.y, bestPt.z); dist = sqrtf(best);
    return true;
}
static float CriticalHealthFraction(int idx)
{
    float cur = 0.0f, max = 0.0f;
    for (int i = idx; i >= 0 && (size_t)i < g_criticalSystems.size(); i = g_criticalSystems[(size_t)i].linkedNext)
    {
        const CriticalSystemState& s = g_criticalSystems[(size_t)i];
        cur += fmaxf(0.0f, s.alive ? s.sysHealth : 0.0f);
        max += s.sysMaxHealth;
        if (g_criticalSystems[(size_t)i].linkedNext == i) break;
    }
    if (max <= 0.0f) return 0.0f;
    const float f = cur / max; return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
}
static float CriticalShieldFraction(int team)
{
    for (const CriticalSystemState& s : g_criticalSystems)
        if (s.team == team && s.sysMaxShield > 0.0f)
        {
            const float f = s.sysShield / s.sysMaxShield;
            return f < 0.0f ? 0.0f : (f > 1.0f ? 1.0f : f);
        }
    return 0.0f;
}
static float VisionMaxVisibleDist(bool seerIsFlyer, float targetRadius, bool targetIsPlayer)
{
    float f = targetRadius * 20.0f + 30.0f;
    if (targetIsPlayer) f *= 2.0f;
    if (seerIsFlyer) f *= 2.0f;
    return f;
}
static bool SpaceNearestEnemySystem(const Vector3& from, int team, Vector3& out, int& outIdx, int unit,
                                    float gatherRange = 0.0f, bool retailVision = false)
{
    float best = 1.0e30f; outIdx = -1;
    for (size_t i = 0; i < g_criticalSystems.size(); ++i)
    {
        const CriticalSystemState& s = g_criticalSystems[i];
        if (!s.alive || s.team < 1 || s.team > 2 || !IsHostile(team, s.team)) continue;
        if (strcasecmp(s.className.c_str(), "spa_prop_console") == 0 ||
            strcasecmp(s.className.c_str(), "spa_prop_engine_tank") == 0) continue;
        const float dx = s.aimPos.m_X - from.m_X, dy = s.aimPos.m_Y - from.m_Y, dz = s.aimPos.m_Z - from.m_Z;
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (retailVision)
        {
            if (gatherRange > 0.0f && d >= gatherRange) continue;
            if (d >= VisionMaxVisibleDist(true, s.colRadius, false)) continue;
        }
        const uint32_t h = (uint32_t)unit * 2654435761u + (uint32_t)i * 40503u;
        const float bias = 0.85f + 0.30f * (float)((h >> 8) & 255u) / 255.0f;
        const float score = d * bias;
        if (score < best) { best = score; outIdx = (int)i; }
    }
    if (outIdx < 0) return false;
    out = g_criticalSystems[(size_t)outIdx].aimPos;
    return true;
}
static bool g_teamNameFirstOld = false;
static int CriticalTeamFromClass(const std::string& cls, const std::string& name)
{
    if (!g_teamNameFirstOld)
    {
        const int byName = CriticalTeamFromClassTokens(name);
        if (byName != 0) return byName;
        return CriticalTeamFromClassTokens(cls);
    }
    return CriticalTeamFromClassTokens(cls + " " + name);
}
static int CriticalTeamFromClassTokens(const std::string& text)
{
    std::string l = text;
    for (char& c : l) c = (char)tolower((unsigned char)c);
    auto hasToken = [&](const char* t) {
        const size_t n = strlen(t);
        for (size_t p = l.find(t); p != std::string::npos; p = l.find(t, p + n))
        {
            const bool left = (p == 0) || !isalnum((unsigned char)l[p - 1]);
            const bool right = (p + n >= l.size()) || !isalnum((unsigned char)l[p + n]);
            if (left && right) return true;
        }
        return false;
    };
    if (hasToken("cis") || hasToken("all")) return 2;
    if (hasToken("rep") || hasToken("imp")) return 1;
    return 0;
}
static void FireTeamPointsChange(int team, int points)
{
    if (g_missionLuaState == nullptr || g_onTeamPointsChangeRefs.empty()) return;
    lua_State* L = g_missionLuaState;
    for (int ref : g_onTeamPointsChangeRefs)
    {
        lua_rawgeti(L, LUA_REGISTRYINDEX, ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        lua_pushnumber(L, (lua_Number)team); lua_pushnumber(L, (lua_Number)points);
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            checkpointf("SPACE OnTeamPointsChange callback error: %s", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
}
static void FireObjectKillName(const std::string& name, int killerChar = -1)
{
    if (g_missionLuaState == nullptr || g_onObjectKillNameRefs.empty()) return;
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    lua_State* L = g_missionLuaState;
    for (const NamedKillCallback& cb : g_onObjectKillNameRefs)
    {
        if (cb.lower != l) continue;
        lua_rawgeti(L, LUA_REGISTRYINDEX, cb.ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        auto it = g_scriptEntitiesByName.find(l);
        if (it != g_scriptEntitiesByName.end()) lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)it->second + 1));
        else lua_pushnil(L);
        if (killerChar < 0) lua_pushnil(L); else lua_pushnumber(L, (lua_Number)killerChar);
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            checkpointf("SPACE OnObjectKillName(\"%s\") callback error: %s", name.c_str(), lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
}
void FireObjectKillNameExternal(const std::string& name, int killerChar) { FireObjectKillName(name, killerChar); }
static void FireObjectDamageName(const std::string& name, float damage)
{
    if (g_missionLuaState == nullptr || g_onObjectDamageNameRefs.empty()) return;
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    lua_State* L = g_missionLuaState;
    for (const NamedKillCallback& cb : g_onObjectDamageNameRefs)
    {
        if (cb.lower != l) continue;
        lua_rawgeti(L, LUA_REGISTRYINDEX, cb.ref);
        if (!lua_isfunction(L, -1)) { lua_pop(L, 1); continue; }
        auto it = g_scriptEntitiesByName.find(l);
        if (it != g_scriptEntitiesByName.end()) lua_pushlightuserdata(L, (void*)(uintptr_t)((size_t)it->second + 1));
        else lua_pushnil(L);
        lua_pushnumber(L, (lua_Number)damage);
        if (lua_pcall(L, 2, 0, 0) != 0)
        {
            checkpointf("SPACE OnObjectDamageName(\"%s\") callback error: %s", name.c_str(), lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
            lua_pop(L, 1);
        }
    }
}
bool ApplyPlacedShieldDamage(size_t placedIdx, float damage, int attackerTeam, const char* source)
{
    if (!g_spaceAssaultOn || g_shieldPoolOldDbg || placedIdx == SIZE_MAX || (damage <= 0.0f && g_sysHitShieldDamage <= 0.0f)) return false;
    ResolveShieldObjs();
    auto it = g_shieldObjByPlaced.find((int)placedIdx);
    if (it == g_shieldObjByPlaced.end()) return false;
    ShieldObjState& s = g_shieldObjs[(size_t)it->second];
    if (s.max <= 0.0f) return false;
    if (attackerTeam >= 1 && s.team == attackerTeam) return true;
    if (s.cur <= 0.0f) return false;
    float healthFrac = 0.0f;
    const float absorbed = ShieldAbsorbRetail(s.cur, damage, healthFrac);
    if (absorbed <= 0.0f) return true;
    s.cur -= absorbed;
    FireObjectDamageName(s.name, absorbed);
    static uint32_t s_shLog = 0;
    if (s_shLog++ < 40)
        checkpointf("SHIELDS2 \"%s\" (%s) absorbs %.0f from team %d (%s): pool %.0f/%.0f left", s.name.c_str(), s.cls.c_str(),
                    absorbed, attackerTeam, source, s.cur, s.max);
    return true;
}

int ShieldCarrierTeamForPlaced(size_t placedIdx, int fallback)
{
    ResolveShieldObjs();
    auto it = g_shieldObjByPlaced.find((int)placedIdx);
    if (it != g_shieldObjByPlaced.end() && g_shieldObjs[(size_t)it->second].team >= 1) return g_shieldObjs[(size_t)it->second].team;
    return fallback;
}
static bool SpaceLimitOldRule()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char tb[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r"))
        {
            const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f);
            if (strstr(tb, "spacelimitold")) s = 1;
        }
        if (s == 1) checkpoint("MODEAUDIT spacelimitold: the space score limit is the smaller side's system total (the old rule; retail is the shell option, 180 on every map - T1d LuaCallbacks_Options.cpp gSpaceAssaultScoreLimit[5])");
    }
    return s == 1;
}
static void RecomputeSpaceScoreLimit()
{
    if (SpaceLimitOldRule())
    {
        float total[3] = { 0.0f, 0.0f, 0.0f };
        for (const CriticalSystemState& s : g_criticalSystems) if (s.team >= 1 && s.team <= 2) total[s.team] += s.points;
        if (total[1] > 0.0f && total[2] > 0.0f) g_spaceAssaultScoreLimit = fminf(total[1], total[2]);
    }
    else g_spaceAssaultScoreLimit = 180.0f;
    if (const char* e = getenv("SWBF2_SPACELIMIT")) g_spaceAssaultScoreLimit = (float)atoi(e);
}
static int HudScoreLimit()
{
    if (g_spaceAssaultOn && !g_hudLimitOldDbg) return (int)g_spaceAssaultScoreLimit;
    if (!g_hudLimitOldDbg && !g_hudHuntOldDbg)
    {
        if (g_huntShowScoreLimit == 1) { HuntOptions(); return HuntOldRule() ? 100 : g_huntScoreLimit; }
        if (g_huntShowScoreLimit == 2) return AssaultScoreLimitValue();
        if (g_huntShowScoreLimit == 3) return g_uberScoreLimit;
        return 0;
    }
    return g_assaultScoreLimit;
}
static bool g_sysDmgRateDbg = false;
extern float g_aiClock;
static bool g_sysAttribDbg = true;
static int g_sdPath = 0;
struct SysDmgRec { uint32_t hits = 0; uint32_t pathHits[3] = { 0, 0, 0 }; double dmg = 0.0, pathDmg[3] = { 0.0, 0.0, 0.0 }; };
static std::map<std::string, SysDmgRec> g_sdBySource, g_sdBySys;
static std::map<std::string, float> g_sdFirstHit, g_sdKillT;
static double g_sdFriendly[3] = { 0.0, 0.0, 0.0 };
static std::string g_sdKillOrder;
static void SysDmgRecord(const CriticalSystemState& s, float dmg, int attackerTeam, const char* source, int path)
{
    const std::string src = (source != nullptr) ? source : "?";
    SysDmgRec& a = g_sdBySource[src]; a.hits++; a.dmg += dmg; a.pathHits[path]++; a.pathDmg[path] += dmg;
    SysDmgRec& b = g_sdBySys[s.lower]; b.hits++; b.dmg += dmg; b.pathHits[path]++; b.pathDmg[path] += dmg;
    if (g_sdFirstHit.find(s.lower) == g_sdFirstHit.end()) g_sdFirstHit[s.lower] = g_aiClock;
    if (attackerTeam < 1) ++g_sdFriendly[2];
}
static void KillCriticalSystem(size_t idx, int attackerTeam, const char* how)
{
    if (g_sysDmgRateDbg && idx < g_criticalSystems.size() && g_sdKillT.find(g_criticalSystems[idx].lower) == g_sdKillT.end())
    {
        g_sdKillT[g_criticalSystems[idx].lower] = g_aiClock;
        char buf[160]; snprintf(buf, sizeof(buf), "%.1f \"%s\" team %d by %s (%s) | ", g_aiClock,
                                g_criticalSystems[idx].name.c_str(), g_criticalSystems[idx].team, how,
                                (int)attackerTeam >= 1 ? "known team" : "NO TEAM");
        g_sdKillOrder += buf;
    }
    if (idx >= g_criticalSystems.size()) return;
    CriticalSystemState& s = g_criticalSystems[idx];
    if (!s.alive) return;
    if (g_sysCheatDbg) checkpointf("SYSATTACK system destroyed t=%.1f \"%s\" owner team %d by team %d (%s)", g_spaceAssaultClock, s.name.c_str(), s.team, attackerTeam, how);
    s.alive = false; s.sysHealth = 0.0f;
    if (g_spaceBoardDbg) checkpointf("SPACEBOARD system destroyed t=%.1f \"%s\" owner team %d by team %d (%s)", g_aiClock, s.name.c_str(), s.team, attackerTeam, how ? how : "?");
    if (s.placed != SIZE_MAX && g_placedForScripts != nullptr)
    {
        std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
        if (s.placed < pl.size())
        {
            if (g_spaceKillHullDbg) pl[s.placed].position.m_Y -= 100000.0f;
            else pl[s.placed].modelIndex = (s.deadModel != SIZE_MAX) ? s.deadModel : MODEL_LOAD_FAILED;
            g_rscWorld.SetObjectCollision((int32_t)s.placed, false);
            checkpointf("SPACE system \"%s\" model -> %s (%s)", s.name.c_str(),
                        g_spaceKillHullDbg ? "moved 100 km down (killhull)" :
                        (s.deadModel != SIZE_MAX ? "its DestroyedGeometryName" : "removed (no DestroyedGeometryName)"),
                        s.deadGeometry.empty() ? "-" : s.deadGeometry.c_str());
        }
    }
    const int att = (attackerTeam >= 1) ? attackerTeam
                  : (g_sysPtsOldDbg ? (s.team == 1 ? 2 : 1) : s.lastDamageTeam);
    const int pts = (int)s.points;
    if (att >= 1 && pts > 0)
    {
        SpacePtsCredit(att, pts, SPTS_SYSTEM, how);
        checkpointf("SPACE score: team %d +%d -> %d (limit %d)", att, pts, GetOrAddTeam(att).score, (int)g_spaceAssaultScoreLimit);
        MatchEndLog("score", att, GetOrAddTeam(att).score);
    }
    checkpointf("SPACE critical system \"%s\" destroyed by team %d (%s) - %d point(s)", s.name.c_str(), att, how, pts);
    FireObjectKillName(s.name);
}
static std::map<std::string, float> g_aiDamageThreshold;
static bool g_sysHitByPlayer = false;
static bool g_shieldRateDbg = false;
static double g_srShield[3][3] = {}, g_srHealth[3][3] = {};
static bool g_srCheatHit = false;
static int SrSource() { return g_sysHitByPlayer ? 0 : (g_srCheatHit ? 2 : 1); }
static void DamageCriticalSystemIndex(size_t i, float damage, int attackerTeam, const char* source)
{
    if (i >= g_criticalSystems.size() || (damage <= 0.0f && g_sysHitShieldDamage <= 0.0f)) return;
    CriticalSystemState& s = g_criticalSystems[(size_t)i];
    if (!s.alive) return;
    if (attackerTeam >= 1 && s.team == attackerTeam)
    {
        if (g_sysDmgRateDbg) ++g_sdFriendly[0];
        return;
    }
    float dmg = damage;
    if (s.sysMaxShield > 0.0f && s.sysShield > 0.0f)
    {
        float healthFrac = 0.0f;
        const float absorbed = ShieldAbsorbRetail(s.sysShield, dmg, healthFrac);
        s.sysShield -= absorbed; dmg *= healthFrac;
        if (g_shieldRateDbg && s.team >= 1 && s.team <= 2) g_srShield[s.team][SrSource()] += absorbed;
        if (absorbed > 0.0f) FireObjectDamageName(s.name, absorbed);
        static uint32_t s_shieldLog = 0;
        if (s_shieldLog++ < 40)
            checkpointf("SPACE shield \"%s\" absorbs %.0f: %.0f/%.0f left (hit %.0f)", s.name.c_str(), absorbed,
                        s.sysShield, s.sysMaxShield, damage);
    }
    if (dmg <= 0.0f) return;
    if (g_sysDmgRateDbg) SysDmgRecord(s, dmg, attackerTeam, source, g_sdPath);
    {
        auto th = g_aiDamageThreshold.find(s.lower);
        const float floorHp = (th != g_aiDamageThreshold.end()) ? th->second * s.sysMaxHealth : 0.0f;
        static int s_old = -1;
        if (s_old < 0) { s_old = 0; char tb[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "aidmgold")) s_old = 1; } }
        if (!g_sysHitByPlayer && s_old == 0 && floorHp > 0.0f && s.sysHealth - dmg < floorHp)
        {
            if (s.sysHealth > floorHp) { dmg = s.sysHealth - floorHp; }
            else { static uint32_t s_fl = 0; if (s_fl++ < 8) checkpointf("AIDMGFLOOR \"%s\": AI hit for %.0f held at the floor %.0f (%.0f %% of %.0f)", s.name.c_str(), dmg, floorHp, th->second * 100.0f, s.sysMaxHealth); return; }
        }
    }
    if (g_shieldRateDbg && s.team >= 1 && s.team <= 2) g_srHealth[s.team][SrSource()] += dmg;
    s.sysHealth -= dmg;
    if (attackerTeam >= 1 && attackerTeam != s.team) s.lastDamageTeam = attackerTeam;
    static uint32_t s_hitLog = 0;
    if (s_hitLog++ < 40)
        checkpointf("SPACE system \"%s\" hit for %.0f by team %d (%s): %.0f/%.0f", s.name.c_str(), dmg, attackerTeam, source, s.sysHealth, s.sysMaxHealth);
    if (s.sysHealth <= 0.0f) KillCriticalSystem(i, attackerTeam, source);
    g_sdPath = 0;
}
static void SysDmgReport(const char* when)
{
    if (!g_sysDmgRateDbg) return;
    unsigned alive = 0, dead = 0;
    for (const CriticalSystemState& s : g_criticalSystems) { if (s.alive) ++alive; else ++dead; }
    double tot = 0.0; uint32_t hits = 0;
    for (auto& kv : g_sdBySource) { tot += kv.second.dmg; hits += kv.second.hits; }
    checkpointf("SYSDMGRATE t=%.1f %s: %u system(s) alive, %u destroyed, %.0f damage in %u hit(s) | same-team hits refused %u, team-unknown hits LANDED %u",
                g_aiClock, when, alive, dead, tot, hits, (unsigned)g_sdFriendly[0], (unsigned)g_sdFriendly[2]);
    for (auto& kv : g_criticalSystems)
    {
        const CriticalSystemState& s = kv;
        auto it = g_sdBySys.find(s.lower);
        const SysDmgRec r = (it != g_sdBySys.end()) ? it->second : SysDmgRec();
        const float first = (g_sdFirstHit.count(s.lower) != 0) ? g_sdFirstHit[s.lower] : -1.0f;
        const float kill = (g_sdKillT.count(s.lower) != 0) ? g_sdKillT[s.lower] : -1.0f;
        if (r.hits == 0) continue;
        checkpointf("SYSDMGRATE t=%.1f system \"%s\" team %d %s %.0f/%.0f dmg %.0f in %u hit(s) | own-collision %.0f/%u, 12m-attrib %.0f/%u, blast %.0f/%u | first %.1f s, destroyed %s%.1f",
                    g_aiClock, s.name.c_str(), s.team, s.alive ? "alive" : "DEAD", s.sysHealth, s.sysMaxHealth, r.dmg, r.hits,
                    r.pathDmg[1], r.pathHits[1], r.pathDmg[2], r.pathHits[2], r.pathDmg[0], r.pathHits[0],
                    first, kill < 0.0f ? "never (seen at " : "", kill < 0.0f ? -1.0f : kill);
    }
    for (auto& kv : g_sdBySource)
        checkpointf("SYSDMGRATE t=%.1f source \"%s\": %.0f dmg in %u hit(s) | own-collision %.0f/%u, 12m-attrib %.0f/%u, blast %.0f/%u",
                    g_aiClock, kv.first.c_str(), kv.second.dmg, kv.second.hits,
                    kv.second.pathDmg[1], kv.second.pathHits[1], kv.second.pathDmg[2], kv.second.pathHits[2],
                    kv.second.pathDmg[0], kv.second.pathHits[0]);
}
bool SpaceHitFxOldToken();
int VehicleIndexForPlaced(size_t placedIdx);
static bool ApplyCriticalSystemDamage(size_t placedIdx, float damage, int attackerTeam, const char* source,
                                      const Vector3* hitPoint = nullptr, int* outTeam = nullptr)
{
    if (!g_spaceAssaultOn || placedIdx == SIZE_MAX || (damage <= 0.0f && g_sysHitShieldDamage <= 0.0f)) return false;
    if (VehicleIndexForPlaced(placedIdx) >= 0 && !g_turretHpOldDbg) return false;
    ResolveCriticalSystemPlaced();
    int target = -1;
    for (size_t i = 0; i < g_criticalSystems.size(); ++i)
        if (g_criticalSystems[i].alive && g_criticalSystems[i].placed == placedIdx) { target = (int)i; break; }
    g_sdPath = (target >= 0) ? 1 : 0;
    if (target < 0 && attackerTeam >= 1 && g_placedForScripts != nullptr && g_sysAttribDbg)
    {
        const Vector3 hp = hitPoint ? *hitPoint : (*g_placedForScripts)[placedIdx].position;
        float best = 1.0e30f; int bestSys = -1;
        for (size_t i = 0; i < g_criticalSystems.size(); ++i)
        {
            const CriticalSystemState& s = g_criticalSystems[i];
            if (!s.alive || s.team < 1 || !IsHostile(attackerTeam, s.team) || s.triIdx.empty()) continue;
            const float bx = s.aimPos.m_X - hp.m_X, by = s.aimPos.m_Y - hp.m_Y, bz = s.aimPos.m_Z - hp.m_Z;
            if (bx * bx + by * by + bz * bz > (s.geomRadius + 30.0f) * (s.geomRadius + 30.0f)) continue;
            Vector3 cp; float d = 0.0f;
            if (!SystemClosestSurface((int)i, hp, cp, d)) continue;
            if (d < best) { best = d; bestSys = (int)i; }
        }
        static uint32_t s_attrLog = 0;
        if (bestSys >= 0 && best <= 12.0f)
        {
            target = bestSys;
            g_sdPath = 2;
            if (s_attrLog++ < 40)
                checkpointf("SPACE attribution: hit placed #%d \"%s\" -> system \"%s\" (surface %.1f m)",
                            (int)placedIdx, (*g_placedForScripts)[placedIdx].instName.c_str(), g_criticalSystems[(size_t)target].name.c_str(), best);
        }
        else if (bestSys >= 0 && s_attrLog++ < 40)
            checkpointf("SPACE attribution: hit placed #%d \"%s\" - nearest system \"%s\" is %.1f m away (not attributed)",
                        (int)placedIdx, (*g_placedForScripts)[placedIdx].instName.c_str(), g_criticalSystems[(size_t)bestSys].name.c_str(), best);
    }
    if (target < 0) return false;
    if (outTeam != nullptr && !SpaceHitFxOldToken()) *outTeam = g_criticalSystems[(size_t)target].team;
    DamageCriticalSystemIndex((size_t)target, damage, attackerTeam, source);
    return true;
}
static void SpaceAssaultRandomSystemDamage()
{
    std::vector<size_t> live;
    for (size_t i = 0; i < g_criticalSystems.size(); ++i) if (g_criticalSystems[i].alive) live.push_back(i);
    if (live.empty()) return;
    const size_t pick = live[(size_t)rand() % live.size()];
    CriticalSystemState& s = g_criticalSystems[pick];
    const int att = (s.team == 1) ? 2 : 1;
    const float dmg = fmaxf(1.0f, s.sysMaxHealth * 0.25f);
    checkpointf("SPACE AI exchange damages \"%s\" (team %d) for %.0f", s.name.c_str(), s.team, dmg);
    DamageCriticalSystemIndex(pick, dmg, att, "AI exchange");
}

static int Lua_SpaceAssaultEnable(lua_State* L)
{
    g_spaceAssaultOn = lua_toboolean(L, 1) != 0;
    if (g_spaceAssaultOn) { g_teamScoreActive = true; GetOrAddTeam(1).score = 0; GetOrAddTeam(2).score = 0; }
    checkpointf("SPACE SpaceAssaultEnable(%d)", (int)g_spaceAssaultOn);
    return 0;
}
static int Lua_DisableSmallMapMiniMap(lua_State* L)
{
    (void)L; g_smallMapDisabled = true;
    checkpointf("SPACE DisableSmallMapMiniMap() - minimap off");
    return 0;
}
static int Lua_SpaceAssaultSetupBitmaps(lua_State* L)
{
    auto str = [&](int i) -> std::string { return (lua_isstring(L, i)) ? lua_tostring(L, i) : ""; };
    g_spaceHudShip[1] = str(1); g_spaceHudShip[2] = str(2);
    g_spaceHudShield[1] = str(3); g_spaceHudShield[2] = str(4);
    g_spaceHudCrit[1] = str(5); g_spaceHudCrit[2] = str(6);
    checkpointf("SPACE HUD bitmaps: ship ATT \"%s\" DEF \"%s\"; shield ATT \"%s\" DEF \"%s\"; crit ATT \"%s\" DEF \"%s\"",
                g_spaceHudShip[1].c_str(), g_spaceHudShip[2].c_str(), g_spaceHudShield[1].c_str(), g_spaceHudShield[2].c_str(),
                g_spaceHudCrit[1].c_str(), g_spaceHudCrit[2].c_str());
    return 0;
}
static int Lua_SpaceAssaultAddCriticalSystem(lua_State* L)
{
    const char* name = luaL_checkstring(L, 1);
    const float points = (float)luaL_checknumber(L, 2);
    const float u = (float)luaL_checknumber(L, 3), v = (float)luaL_checknumber(L, 4);
    const bool show = (lua_gettop(L) < 5 || lua_isnil(L, 5)) ? true : (lua_toboolean(L, 5) != 0);
    if (name == nullptr || CriticalSystemByName(name) >= 0) return 0;
    CriticalSystemState s;
    s.name = name; s.lower = name; for (char& c : s.lower) c = (char)tolower((unsigned char)c);
    s.points = points; s.hudX = u; s.hudY = v; s.showMarker = show;
    auto sit = g_scriptEntitiesByName.find(s.lower);
    if (sit != g_scriptEntitiesByName.end())
    {
        const ScriptEntityInfo& e = g_scriptEntities[(size_t)sit->second];
        s.className = e.className; s.pos = e.position;
    }
    if (g_placedForScripts != nullptr)
        for (size_t i = 0; i < g_placedForScripts->size(); ++i)
            if (strcasecmp((*g_placedForScripts)[i].instName.c_str(), name) == 0) { s.placed = i; s.pos = (*g_placedForScripts)[i].position; break; }
    s.team = CriticalTeamFromClass(s.className, s.name);
    float mh = 0.0f;
    auto mhit = g_classMaxHealth.find(s.className);
    if (mhit != g_classMaxHealth.end()) mh = mhit->second;
    s.sysMaxHealth = (mh > 1.0f) ? mh : 3000.0f;
    s.sysHealth = s.sysMaxHealth;
    g_criticalSystems.push_back(s);
    RecomputeSpaceScoreLimit();
    checkpointf("SPACE critical system \"%s\": class \"%s\" team %d pts %.0f health %.0f (%s) placed %d hud %.2f,%.2f marker %d | limit now %d",
                s.name.c_str(), s.className.c_str(), s.team, s.points, s.sysMaxHealth, mh > 1.0f ? "class MaxHealth" : "OURS 3000 (replace: class MaxHealth)",
                s.placed == SIZE_MAX ? -1 : (int)s.placed, s.hudX, s.hudY, (int)s.showMarker, (int)g_spaceAssaultScoreLimit);
    return 0;
}
static int Lua_SpaceAssaultLinkCriticalSystems(lua_State* L)
{
    std::vector<int> chain;
    if (lua_type(L, 1) == LUA_TTABLE)
    {
        lua_pushnil(L);
        while (lua_next(L, 1) != 0)
        {
            if (lua_isstring(L, -1)) { const int idx = CriticalSystemByName(lua_tostring(L, -1)); if (idx >= 0) chain.push_back(idx); }
            lua_pop(L, 1);
        }
    }
    for (size_t k = 0; k < chain.size(); ++k)
    {
        CriticalSystemState& s = g_criticalSystems[(size_t)chain[k]];
        s.linkedNext = (k + 1 < chain.size()) ? chain[k + 1] : -1;
        if (k > 0) s.markerSuppressed = true;
    }
    checkpointf("SPACE linked %u critical system(s) (HUD group; first keeps the marker)", (unsigned)chain.size());
    return 0;
}
static int Lua_GetObjectShield(lua_State* L)
{
    std::string name;
    if (lua_isstring(L, 1)) name = lua_tostring(L, 1);
    else if (lua_type(L, 1) == LUA_TLIGHTUSERDATA)
    {
        const size_t idx = (size_t)(uintptr_t)lua_touserdata(L, 1);
        if (idx > 0 && idx <= g_scriptEntities.size()) name = g_scriptEntities[idx - 1].name;
    }
    const int i = name.empty() ? -1 : CriticalSystemByName(name);
    if (i < 0)
    {
        float cur = 0.0f, max = 0.0f, add = 0.0f;
        if (!name.empty() && ShieldObjGet(name, cur, max, add))
        {
            lua_pushnumber(L, (lua_Number)cur);
            lua_pushnumber(L, (lua_Number)max);
            lua_pushnumber(L, (lua_Number)add);
            return 3;
        }
        lua_pushnumber(L, 0); lua_pushnumber(L, 0); lua_pushnumber(L, 0);
        return 3;
    }
    const CriticalSystemState& s = g_criticalSystems[(size_t)i];
    lua_pushnumber(L, (lua_Number)s.sysShield);
    lua_pushnumber(L, (lua_Number)s.sysMaxShield);
    lua_pushnumber(L, (lua_Number)s.sysAddShield);
    return 3;
}
static int Lua_EnableBuildingLockOn(lua_State* L)
{
    const char* name = lua_isstring(L, 1) ? lua_tostring(L, 1) : nullptr;
    if (name == nullptr) return 0;
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    if (lua_gettop(L) < 2 || lua_toboolean(L, 2)) g_spaceLockOnNames.insert(l);
    else g_spaceLockOnNames.erase(l);
    return 0;
}
static int Lua_OnObjectDamageName(lua_State* L)
{
    if (!lua_isfunction(L, 1) || !lua_isstring(L, 2)) return 0;
    lua_pushvalue(L, 1);
    const int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    NamedKillCallback cb; cb.lower = lua_tostring(L, 2);
    for (char& c : cb.lower) c = (char)tolower((unsigned char)c);
    cb.ref = ref;
    g_onObjectDamageNameRefs.push_back(cb);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
static int Lua_SpaceAssaultGetScoreLimit(lua_State* L)
{
    lua_pushnumber(L, (lua_Number)g_spaceAssaultScoreLimit);
    return 1;
}
static int Lua_AddSpaceAssaultDestroyPoints(lua_State* L) { (void)L; return 0; }
static int Lua_OnObjectKillName(lua_State* L)
{
    if (!lua_isfunction(L, 1) || !lua_isstring(L, 2)) return 0;
    lua_pushvalue(L, 1);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    NamedKillCallback cb; cb.lower = lua_tostring(L, 2);
    for (char& c : cb.lower) c = (char)tolower((unsigned char)c);
    cb.ref = ref;
    g_onObjectKillNameRefs.push_back(cb);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
static int Lua_OnTeamPointsChange(lua_State* L)
{
    if (!lua_isfunction(L, 1)) return 0;
    lua_pushvalue(L, 1);
    int ref = luaL_ref(L, LUA_REGISTRYINDEX);
    g_onTeamPointsChangeRefs.push_back(ref);
    lua_pushnumber(L, (lua_Number)ref);
    return 1;
}
static int Lua_ReleaseTeamPointsChange(lua_State* L)
{
    const int ref = (int)lua_tonumber(L, 1);
    for (size_t i = 0; i < g_onTeamPointsChangeRefs.size(); ++i)
        if (g_onTeamPointsChangeRefs[i] == ref)
        {
            g_onTeamPointsChangeRefs.erase(g_onTeamPointsChangeRefs.begin() + (long)i);
            g_releasedTeamPointsRefs.push_back(ref);
            return 0;
        }
    if (g_missionLuaState != nullptr) luaL_unref(g_missionLuaState, LUA_REGISTRYINDEX, ref);
    return 0;
}

void* g_playerSoldierForScripts = nullptr;
int g_playerTeamForScripts = -1;

static void InstallRealTimerAPI(lua_State* L)
{
    lua_register(L, "CreateTimer", Lua_CreateTimer);
    lua_register(L, "OnTimerElapse", Lua_OnTimerElapse);
    lua_register(L, "SetTimerValue", Lua_SetTimerValue);
    lua_register(L, "StartTimer", Lua_StartTimer);
    lua_register(L, "StopTimer", Lua_StopTimer);
    lua_register(L, "SetTimerRate", Lua_SetTimerRate);
    lua_register(L, "DestroyTimer", Lua_DestroyTimer);
    lua_register(L, "FindTimer", Lua_FindTimer);
    lua_register(L, "GetTimerValue", Lua_GetTimerValue);
    lua_register(L, "ShowTimer", Lua_ShowTimer);
    lua_register(L, "ReleaseTimerElapse", Lua_ReleaseTimerElapse);
}

int Lua_GetCommandPostBleedValue(lua_State* L);
int Lua_GetObjectTeam(lua_State* L);
int Lua_IsObjectAlive(lua_State* L);
int Lua_GetReinforcementCount(lua_State* L);
int Lua_GetNumTeamMembersAlive(lua_State* L);
int Lua_GetEntityName(lua_State* L);
static int Lua_GetCharacterTeam(lua_State* L);
int Lua_MissionVictory(lua_State* L);
int Lua_MissionDefeat(lua_State* L);
int Lua_SetDefeatTimer(lua_State* L);
int Lua_SetVictoryTimer(lua_State* L);
int Lua_SetMissionTimer(lua_State* L);
int Lua_OnFinishCapture(lua_State* L);
int Lua_OnFinishNeutralize(lua_State* L);
int Lua_OnCommandPostRespawn(lua_State* L);
int Lua_OnCommandPostKill(lua_State* L);
int Lua_OnCharacterDeath(lua_State* L);
int Lua_OnTicketCountChange(lua_State* L);
int Lua_ScriptCB_GetCONMaxTimeLimit(lua_State* L);
SpawnClock g_spawnClock[8];
int  g_aiAliveCap = REAL_AI_ALIVE_CAP_DEFAULT;
static bool g_uberMode = false;
static int  g_aiAliveNow[8] = {};
static uint32_t g_waveSpawns = 0, g_capWaits = 0;
uint32_t g_spawnRefuse[8][4] = {};
bool g_playerAliveForAI = true;
static bool g_reinfTrace = false;
static uint32_t g_ticketWaits[8] = {};
static void ResetSpawnClocks()
{
    for (SpawnClock& c : g_spawnClock) c = SpawnClock();
    for (int t = 1; t <= 2; ++t) { g_spawnClock[t].cycleDelay = 15.0f; g_spawnClock[t].slotDelay = 0.5f; }
    g_aiAliveCap = REAL_AI_ALIVE_CAP_DEFAULT; g_uberMode = false;
}
static void TickSpawnClocks(float dt)
{
    for (SpawnClock& c : g_spawnClock)
    {
        c.cycleTimer -= dt;
        if (c.cycleTimer <= 0.0f) { c.cycleTimer += c.cycleDelay; c.cycleIndex++; c.slotTimer = c.slotDelay; }
        c.slotTimer -= dt;
    }
}

int Lua_ScriptCB_GetCONNumBots(lua_State* L);
int Lua_ScriptCB_SetNumBots(lua_State* L);
static int Lua_SetUberMode(lua_State* L);
static int Lua_SetSpawnDelay(lua_State* L);
static int Lua_SetSpawnDelayTeam(lua_State* L);
static int Lua_ActivateObjective(lua_State* L);
static int Lua_CompleteObjective(lua_State* L);
static int Lua_AddMissionObjective(lua_State* L);
static int Lua_AddAIGoal(lua_State* L);
static int Lua_ClearAIGoals(lua_State* L);
static int Lua_DeleteAIGoal(lua_State* L);
static int Lua_NoOp(lua_State* L);
static int Lua_GetObjectPtr(lua_State* L);
static int Lua_GetRegion(lua_State* L);
static int Lua_ScriptCB_GetCTFNumBots(lua_State* L);
static int Lua_ScriptCB_GetCTFCaptureLimit(lua_State* L);
static int Lua_ScriptCB_GetCTFMaxTimeLimit(lua_State* L);
static void InstallCtfFlagAPI(lua_State* L);
static int Lua_GetMissionTime(lua_State* L);
static int Lua_ShowTeamPoints(lua_State* L)
{
    const int team = lua_isnumber(L, 1) ? (int)lua_tonumber(L, 1) : -1;
    const bool show = lua_toboolean(L, 2) != 0;
    if (team >= 0 && team < 16) GetOrAddTeam(team).showPoints = show;
    checkpointf("CTFHUDPTS ShowTeamPoints(%d, %d)", team, (int)show);
    return 0;
}
static int Lua_SetProperty(lua_State* L);
static int Lua_SetBleedingVoiceOver(lua_State* L);
static int Lua_SetBleedingRepeatTime(lua_State* L);
static int Lua_SetLowReinforcementsVoiceOver(lua_State* L);
static int Lua_SetOutOfBoundsVoiceOver(lua_State* L);
static int Lua_AddDeathRegion(lua_State* L);
static int Lua_AddLandingRegion(lua_State* L);
static int Lua_KillObject(lua_State* L);
static int Lua_SetObjectTeam(lua_State* L);
static int Lua_SetAIDamageThreshold(lua_State* L);
static int Lua_BroadcastVoiceOver(lua_State* L);
static int Lua_SetMapNorthAngle(lua_State* L);
static int Lua_GetObjectHealth(lua_State* L);
static int Lua_PlayAnimation(lua_State* L);
static int Lua_GetTeamSize(lua_State* L); static int Lua_GetPathPoint(lua_State* L); static int Lua_SpawnCharacter(lua_State* L);
static void CampInstallClassNatives(lua_State* L);
static int Lua_PauseAnimation(lua_State* L);
static int Lua_PlayAnimationFromTo(lua_State* L);
static int Lua_DeleteEntity(lua_State* L);
static int Lua_RewindAnimation(lua_State* L);
static int Lua_SetAnimationStartPoint(lua_State* L);
static int Lua_BlockPlanningGraphArcs(lua_State* L);
static int Lua_UnblockPlanningGraphArcs(lua_State* L);
static int Lua_RemoveRegion(lua_State* L);
static std::set<std::string> g_disabledBarrierNames;
static int Lua_DisableBarriers(lua_State* L);
static int Lua_EnableBarriers(lua_State* L);

float g_maxFlyHeight = 50.0f;
static int Lua_SetMaxFlyHeight(lua_State* L)
{
    if (lua_gettop(L) >= 1 && lua_isnumber(L, 1)) g_maxFlyHeight = (float)lua_tonumber(L, 1);
    logf("Lua: SetMaxFlyHeight(%.1f) - real, the flyer ceiling\n", g_maxFlyHeight);
    return 0;
}
static float g_minFlyHeight = -200.0f, g_minPlayerFlyHeight = -200.0f, g_maxPlayerFlyHeight = 200.0f;
static int Lua_SetFlyBand(lua_State* L, float& dst, const char* name)
{
    if (lua_gettop(L) >= 1 && lua_isnumber(L, 1)) dst = (float)lua_tonumber(L, 1);
    logf("Lua: %s(%.1f) - real, a flyer height band\n", name, dst);
    return 0;
}
static int Lua_SetMinFlyHeight(lua_State* L) { return Lua_SetFlyBand(L, g_minFlyHeight, "SetMinFlyHeight"); }
static int Lua_SetMinPlayerFlyHeight(lua_State* L) { return Lua_SetFlyBand(L, g_minPlayerFlyHeight, "SetMinPlayerFlyHeight"); }
static int Lua_SetMaxPlayerFlyHeight(lua_State* L) { return Lua_SetFlyBand(L, g_maxPlayerFlyHeight, "SetMaxPlayerFlyHeight"); }
static float g_aiVehicleNotifyRadius = 0.0f;
static int Lua_SetAIVehicleNotifyRadius(lua_State* L)
{
    if (lua_gettop(L) >= 1 && lua_isnumber(L, 1)) g_aiVehicleNotifyRadius = (float)lua_tonumber(L, 1);
    logf("Lua: SetAIVehicleNotifyRadius(%.1f) - real, the AI vehicle offer reach\n", g_aiVehicleNotifyRadius);
    return 0;
}
struct LandingRegionInfo
{
    std::string name;
    Vector3 pos;
    Vector4 rot;
    Vector3 size;
    std::string type;
};
static std::vector<std::string> g_landingRegionNames;
static std::vector<LandingRegionInfo> g_landingRegions;
static bool g_landingRegionsExist = false;
static bool g_landingOldDbg = false;
static bool g_landingGateDbg = false;
static bool g_landingAnywhereDbg = false;
static bool g_spaceCapDbg = false;

static int Lua_OnCharacterSpawn(lua_State* L);
static int Lua_ReleaseCharacterSpawn(lua_State* L);
static int Lua_IsCharacterHuman(lua_State* L);
static int Lua_ActivateRegion(lua_State* L);
static int Lua_DeactivateRegion(lua_State* L);
static int Lua_IsCharacterInRegion(lua_State* L);
static int Lua_OnEnterRegion(lua_State* L);
static int Lua_OnLeaveRegion(lua_State* L);
static int Lua_OnEnterRegionName(lua_State* L);
static int Lua_OnEnterRegionTeam(lua_State* L);
static int Lua_OnLeaveRegionName(lua_State* L);
static int Lua_OnLeaveRegionTeam(lua_State* L);
static int CampReleaseRegionCb(lua_State* L);
static int Lua_ScriptCB_SetGameRules(lua_State* L);
static void CampInstallKillEvents(lua_State* L);
static int Lua_IsCampaign(lua_State* L);
static void ResetCampEvents();
static void CampInstallMessagesAndMarkers(lua_State* L);
void CampInstallEntities(lua_State* L);
static void CampInstallAudioVisual(lua_State* L);
static void CampInstallStubs(lua_State* L);
static void ResetCampMessages();
static void CampLocPreloadDatabase();

static bool AudioStreamOldDbg()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "rb")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "audiostreamold")) s = 1; }
    }
    return s == 1;
}
static int Lua_AudioStreamComplete(lua_State* L)
{
    if (lua_gettop(L) >= 1 && lua_type(L, 1) == LUA_TNUMBER)
    {
        checkpointf("CAMPFIX1 AudioStreamComplete(%.0f) -> nil (numbered stream slots are not opened by this port's OpenAudioStream) at t=%.1f s",
            lua_tonumber(L, 1), MissionClockSec());
        return 0;
    }
    if (lua_gettop(L) < 1 || lua_type(L, 1) != LUA_TSTRING) return 0;
    const std::string name = lua_tostring(L, 1);
    bool known = false;
    const bool complete = VoiceStreamComplete(name, known);
    if (!known)
    {
        checkpointf("CAMPFIX1 AudioStreamComplete(\"%s\") -> nil (no stream of that name in the VO stream table) at t=%.1f s",
            name.c_str(), MissionClockSec());
        return 0;
    }
    lua_pushnumber(L, complete ? 1.0 : 0.0);
    checkpointf("CAMPFIX1 AudioStreamComplete(\"%s\") -> %d (%s) at t=%.1f s",
        name.c_str(), complete ? 1 : 0, complete ? "stream stopped: no VO line playing on it" : "stream playing: its VO line is in the voice slot",
        MissionClockSec());
    return 1;
}

static void InstallRealConquestAPI(lua_State* L)
{
    lua_register(L, "SetMaxFlyHeight", Lua_SetMaxFlyHeight);
    g_minFlyHeight = g_minPlayerFlyHeight = -200.0f; g_maxPlayerFlyHeight = 200.0f;
    g_landingRegionNames.clear(); g_landingRegions.clear(); g_landingRegionsExist = false;

    lua_register(L, "SetMinFlyHeight", Lua_SetMinFlyHeight);
    lua_register(L, "SetMinPlayerFlyHeight", Lua_SetMinPlayerFlyHeight);
    lua_register(L, "SetMaxPlayerFlyHeight", Lua_SetMaxPlayerFlyHeight);
    lua_register(L, "SetAIVehicleNotifyRadius", Lua_SetAIVehicleNotifyRadius);
    lua_register(L, "GetCommandPostBleedValue", Lua_GetCommandPostBleedValue);
    lua_register(L, "GetObjectTeam", Lua_GetObjectTeam);
    lua_register(L, "GetCommandPostTeam", Lua_GetObjectTeam);
    lua_register(L, "IsObjectAlive", Lua_IsObjectAlive);
    lua_register(L, "GetReinforcementCount", Lua_GetReinforcementCount);
    lua_register(L, "GetNumTeamMembersAlive", Lua_GetNumTeamMembersAlive);
    lua_register(L, "GetEntityName", Lua_GetEntityName);
    lua_register(L, "GetCharacterTeam", Lua_GetCharacterTeam);

    lua_register(L, "MissionVictory", Lua_MissionVictory);
    lua_register(L, "MissionDefeat", Lua_MissionDefeat);
    lua_register(L, "SetDefeatTimer", Lua_SetDefeatTimer);
    lua_register(L, "SetVictoryTimer", Lua_SetVictoryTimer);
    lua_register(L, "SetMissionTimer", Lua_SetMissionTimer);

    lua_register(L, "OnFinishCapture", Lua_OnFinishCapture);
    lua_register(L, "OnFinishNeutralize", Lua_OnFinishNeutralize);
    lua_register(L, "OnCommandPostRespawn", Lua_OnCommandPostRespawn);
    lua_register(L, "OnCommandPostKill", Lua_OnCommandPostKill);
    lua_register(L, "OnCharacterDeath", Lua_OnCharacterDeath);
    ResetCampEvents();
    ResetCampMessages();
    CampLocPreloadDatabase();
    lua_register(L, "OnCharacterSpawn", Lua_OnCharacterSpawn);
    lua_register(L, "GetTeamSize", Lua_GetTeamSize);
    lua_register(L, "GetPathPoint", Lua_GetPathPoint);
    lua_register(L, "SpawnCharacter", Lua_SpawnCharacter);
    CampInstallClassNatives(L);
    lua_register(L, "ReleaseCharacterSpawn", Lua_ReleaseCharacterSpawn);
    lua_register(L, "IsCharacterHuman", Lua_IsCharacterHuman);
    lua_register(L, "ActivateRegion", Lua_ActivateRegion);
    lua_register(L, "DeactivateRegion", Lua_DeactivateRegion);
    lua_register(L, "IsCharacterInRegion", Lua_IsCharacterInRegion);
    lua_register(L, "OnEnterRegion", Lua_OnEnterRegion);
    lua_register(L, "OnLeaveRegion", Lua_OnLeaveRegion);
    lua_register(L, "OnEnterRegionName", Lua_OnEnterRegionName);
    lua_register(L, "OnEnterRegionTeam", Lua_OnEnterRegionTeam);
    lua_register(L, "OnLeaveRegionName", Lua_OnLeaveRegionName);
    lua_register(L, "OnLeaveRegionTeam", Lua_OnLeaveRegionTeam);
    lua_register(L, "ReleaseEnterRegion", CampReleaseRegionCb);
    lua_register(L, "ReleaseLeaveRegion", CampReleaseRegionCb);
    lua_register(L, "ScriptCB_SetGameRules", Lua_ScriptCB_SetGameRules);
    lua_register(L, "IsCampaign", Lua_IsCampaign);
    lua_register(L, "OnTicketCountChange", Lua_OnTicketCountChange);

    lua_register(L, "ScriptCB_GetCONMaxTimeLimit", Lua_ScriptCB_GetCONMaxTimeLimit);
    lua_register(L, "ScriptCB_GetCONNumBots", Lua_ScriptCB_GetCONNumBots);
    lua_register(L, "ScriptCB_GetCTFNumBots", Lua_ScriptCB_GetCTFNumBots);
    lua_register(L, "ScriptCB_GetCTFCaptureLimit", Lua_ScriptCB_GetCTFCaptureLimit);
    lua_register(L, "ScriptCB_GetCTFMaxTimeLimit", Lua_ScriptCB_GetCTFMaxTimeLimit);
    lua_register(L, "GetMissionTime", Lua_GetMissionTime);
    lua_register(L, "ScriptCB_GetMissionTime", Lua_GetMissionTime);
    lua_register(L, "GetObjectPtr", Lua_GetObjectPtr);
    lua_register(L, "GetRegion", Lua_GetRegion);

    lua_register(L, "ActivateObjective", Lua_ActivateObjective);
    lua_register(L, "CompleteObjective", Lua_CompleteObjective);
    lua_register(L, "AddMissionObjective", Lua_AddMissionObjective);
    lua_register(L, "AddAIGoal", Lua_AddAIGoal);
    lua_register(L, "ClearAIGoals", Lua_ClearAIGoals);
    lua_register(L, "DeleteAIGoal", Lua_DeleteAIGoal);

    lua_register(L, "SetBleedingVoiceOver", Lua_SetBleedingVoiceOver);
    lua_register(L, "SetBleedingRepeatTime", Lua_SetBleedingRepeatTime);
    lua_register(L, "SetLowReinforcementsVoiceOver", Lua_SetLowReinforcementsVoiceOver);
    lua_register(L, "SetOutOfBoundsVoiceOver", Lua_SetOutOfBoundsVoiceOver);
    if (!AudioStreamOldDbg()) lua_register(L, "AudioStreamComplete", Lua_AudioStreamComplete);
    lua_register(L, "AddDeathRegion", Lua_AddDeathRegion);
    lua_register(L, "AddLandingRegion", Lua_AddLandingRegion);
    lua_register(L, "KillObject", Lua_KillObject);
    lua_register(L, "SetObjectTeam", Lua_SetObjectTeam);
    lua_register(L, "SetAIDamageThreshold", Lua_SetAIDamageThreshold);
    lua_register(L, "SetMapNorthAngle", Lua_SetMapNorthAngle);
    lua_register(L, "GetObjectHealth", Lua_GetObjectHealth);
    lua_register(L, "PlayAnimation", Lua_PlayAnimation);
    lua_register(L, "PauseAnimation", Lua_PauseAnimation);
    lua_register(L, "PlayAnimationFromTo", Lua_PlayAnimationFromTo);
    lua_register(L, "DeleteEntity", Lua_DeleteEntity);
    lua_register(L, "RewindAnimation", Lua_RewindAnimation);
    lua_register(L, "SetAnimationStartPoint", Lua_SetAnimationStartPoint);
    lua_register(L, "RemoveRegion", Lua_RemoveRegion);
    lua_register(L, "BlockPlanningGraphArcs", Lua_BlockPlanningGraphArcs);
    lua_register(L, "UnblockPlanningGraphArcs", Lua_UnblockPlanningGraphArcs);
    g_disabledBarrierNames.clear();
    ResetSpawnClocks();
    lua_register(L, "SetSpawnDelay", Lua_SetSpawnDelay);
    lua_register(L, "SetSpawnDelayTeam", Lua_SetSpawnDelayTeam);
    lua_register(L, "ScriptCB_SetNumBots", Lua_ScriptCB_SetNumBots);
    lua_register(L, "ScriptCB_GetASSNumBots", Lua_GetASSNumBots);
    lua_register(L, "SetUberMode", Lua_SetUberMode);
    lua_register(L, "DisableBarriers", Lua_DisableBarriers);
    lua_register(L, "EnableBarriers", Lua_EnableBarriers);

    lua_register(L, "SetTeamPoints", Lua_SetTeamPoints);
    lua_register(L, "AddTeamPoints", Lua_AddTeamPoints);
    lua_register(L, "GetTeamPoints", Lua_GetTeamPoints);
    lua_register(L, "ScriptCB_GetAssaultScoreLimit", Lua_GetAssaultScoreLimit);
    lua_register(L, "ScriptCB_GetHuntScoreLimit", Lua_GetHuntScoreLimit);
    lua_register(L, "ScriptCB_GetHuntMaxTimeLimit", Lua_GetHuntMaxTimeLimit);
    lua_register(L, "ScriptCB_GetUberScoreLimit", Lua_GetUberScoreLimit);
    lua_register(L, "ScriptCB_SetAssaultScoreLimit", Lua_SetAssaultScoreLimit);
    lua_register(L, "ScriptCB_SetHuntScoreLimit", Lua_SetHuntScoreLimit);
    lua_register(L, "ScriptCB_SetUberScoreLimit", Lua_SetUberScoreLimit);
    g_criticalSystems.clear(); g_spaceAssaultOn = false; g_spaceAssaultClock = 0.0f;
    g_spaceAssaultNextDamage = g_spaceAssaultNextKill = 0.0f; g_spaceCheatBias = -1.0f; g_spaceAssaultScoreLimit = 180.0f;
    g_onTeamPointsChangeRefs.clear(); g_releasedTeamPointsRefs.clear(); g_onObjectKillNameRefs.clear(); g_onObjectDamageNameRefs.clear();
    for (int t = 1; t <= 2; ++t)
    {
        g_spaceHudShip[t].clear(); g_spaceHudShield[t].clear(); g_spaceHudCrit[t].clear();
        g_spaceShieldFlash[t] = 0.0f; g_spaceLastShield[t] = -1.0f; g_spaceShieldFrac[t] = 0.0f;
    }
    g_spaceLockOnNames.clear();
    g_smallMapDisabled = false;
    lua_register(L, "DisableSmallMapMiniMap", Lua_DisableSmallMapMiniMap);
    lua_register(L, "EnableBuildingLockOn", Lua_EnableBuildingLockOn);
    lua_register(L, "SpaceAssaultEnable", Lua_SpaceAssaultEnable);
    lua_register(L, "SpaceAssaultSetupBitmaps", Lua_SpaceAssaultSetupBitmaps);
    lua_register(L, "SpaceAssaultAddCriticalSystem", Lua_SpaceAssaultAddCriticalSystem);
    lua_register(L, "SpaceAssaultLinkCriticalSystems", Lua_SpaceAssaultLinkCriticalSystems);
    lua_register(L, "SpaceAssaultGetScoreLimit", Lua_SpaceAssaultGetScoreLimit);
    lua_register(L, "AddSpaceAssaultDestroyPoints", Lua_AddSpaceAssaultDestroyPoints);
    lua_register(L, "OnObjectKillName", Lua_OnObjectKillName);
    lua_register(L, "OnObjectDamageName", Lua_OnObjectDamageName);
    lua_register(L, "GetObjectShield", Lua_GetObjectShield);
    lua_register(L, "OnTeamPointsChange", Lua_OnTeamPointsChange);
    lua_register(L, "ReleaseTeamPointsChange", Lua_ReleaseTeamPointsChange);
    const char* realNoOps[] = {
        "SetFlagGameplayType", "MapHideCommandPosts",
        "MapAddRegionMarker", "MapRemoveRegionMarker", "MapAddClassMarker", "MapRemoveClassMarker",
        "ShowSelectionTextPopup", "AddMissionHint",
    };
    for (const char* n : realNoOps) lua_register(L, n, Lua_NoOp);
    CampInstallMessagesAndMarkers(L);
    lua_register(L, "ShowTeamPoints", Lua_ShowTeamPoints);
    CampInstallEntities(L);
    CampInstallAudioVisual(L);
    CampInstallStubs(L);
    CampInstallKillEvents(L);
    lua_register(L, "SetProperty", Lua_SetProperty);
    lua_register(L, "BroadcastVoiceOver", Lua_BroadcastVoiceOver);
    lua_register(L, "ScriptCB_ShowHuntScoreLimit", Lua_ShowHuntScoreLimit);
}

static void TickMissionTimers(float deltaSec)
{
    if (g_missionLuaState == nullptr) return;
    for (size_t i = 0; i < g_timers.size(); ++i)
    {
        TimerState& t = g_timers[i];
        if (!t.inUse || !t.running) continue;
        const std::string tname = t.name;
        t.value -= t.rate * deltaSec;
        if (t.value <= 0.0f)
        {
            t.value = 0.0f;
            t.running = false;
            if (t.callbackRef != LUA_NOREF)
            {
                checkpoint(("checkpoint: MILESTONE 45 - timer \"" + tname + "\" elapsed - calling its real registered callback").c_str());
                lua_rawgeti(g_missionLuaState, LUA_REGISTRYINDEX, t.callbackRef);
                if (lua_type(g_missionLuaState, -1) != LUA_TFUNCTION)
                {
                    checkpointf("checkpoint: MILESTONE 45 - timer \"%s\" callbackRef=%d holds no function (type %d) - skipped",
                                t.name.c_str(), t.callbackRef, lua_type(g_missionLuaState, -1));
                    lua_pop(g_missionLuaState, 1);
                    continue;
                }
                lua_pushnumber(g_missionLuaState, (lua_Number)i);
                if (lua_pcall(g_missionLuaState, 1, 0, 0) != 0)
                {
                    const char* err = lua_isstring(g_missionLuaState, -1) ? lua_tostring(g_missionLuaState, -1) : "(no error message)";
                    checkpoint(("checkpoint: MILESTONE 45 - timer \"" + tname + "\" callback returned an error: " + std::string(err)).c_str());
                    lua_pop(g_missionLuaState, 1);
                }
                else
                {
                    checkpoint(("checkpoint: MILESTONE 45 - timer \"" + tname + "\" callback completed with no error").c_str());
                }
            }
        }
    }
}

static Level* s_missionLvl = nullptr;
static std::set<std::string> s_missionAlreadyHandled;
static void RunMissionScriptInit()
{
    checkpointf("checkpoint: MILESTONE 26/479 - about to run mission script \"%s\" (map %s, era %c, mode %s)",
        g_map.mission.c_str(), g_map.code.c_str(), g_map.era, g_map.mode.c_str());

    if (!FileExists(MISSION_LVL_PATH.c_str()))
    {
        logf("RunRealMissionScripts: %s not found - skipping\n", MISSION_LVL_PATH.c_str());
        return;
    }
    Level* missionLvl = nullptr;
    try { missionLvl = TimedLevelFromFile(MISSION_LVL_PATH.c_str()); }
    catch (const std::exception& e)
    {
        logf("RunRealMissionScripts: Level::FromFile threw: %s\n", e.what());
        return;
    }
    if (missionLvl == nullptr)
    {
        logf("RunRealMissionScripts: Level::FromFile returned null\n");
        return;
    }

    logLoadTiming("M532 mission.lvl opened");
    lua_State* L = lua_open();
    if (L == nullptr) { logf("RunRealMissionScripts: lua_open() failed\n"); return; }

    luaopen_base(L);
    luaopen_table(L);
    luaopen_string(L);
    luaopen_math(L);
    InstallGenericAPIStubs(L);
    InstallRealTeamAPI(L);
    InstallRealDoFileAPI(L);
    InstallRealDataFileManifestAPI(L);
    InstallRealTimerAPI(L);
    InstallRealConquestAPI(L);
    InstallCtfFlagAPI(L);
    checkpoint("checkpoint: MILESTONE 26 - VM + stubs + real API ready, running real scripts");

    s_missionAlreadyHandled = {
        "print", "type", "tostring", "tonumber", "pairs", "ipairs", "next",
        "assert", "error", "pcall", "xpcall", "unpack", "select", "rawget",
        "rawset", "rawequal", "setmetatable", "getmetatable", "loadstring",
        "dofile", "gcinfo", "collectgarbage", "newproxy", "loadfile", "load",
        "require", "_ALERT",
        "SetTeamName", "SetTeamAsEnemy", "SetTeamAsFriend", "SetUnitCount",
        "AddUnitClass", "ScriptCB_GetAutoAssignTeams", "ScriptCB_DoFile",
        "SetReinforcementCount", "AddReinforcements", "SetHeroClass",
        "SetTeamIcon", "SetBleedRate", "ScriptCB_IsMissionSetupSaved",
        "ScriptCB_LoadMissionSetup",
        "ReadDataFile", "OpenAudioStream", "AudioStreamAppendSegments", "SetMaxFlyHeight",
        "CreateTimer", "OnTimerElapse", "SetTimerValue", "StartTimer",
        "StopTimer", "SetTimerRate", "DestroyTimer", "FindTimer",
    };
    std::set<std::string>& alreadyHandled = s_missionAlreadyHandled;

    g_doFileLvl = missionLvl;
    g_doFileL = L;
    g_doFileAlreadyHandled = &alreadyHandled;
    g_doFileCachedRef.clear();

    {
        int nret = RunScriptChunkAndCallbacks(L, missionLvl, "setup_teams", alreadyHandled);
        CacheDoFileResult(L, "setup_teams", nret);
    }

    {
        int nret = RunScriptChunkAndCallbacks(L, missionLvl, "gametype_capture", alreadyHandled);
        CacheDoFileResult(L, "gametype_capture", nret);
    }
    {
        int nret = RunScriptChunkAndCallbacks(L, missionLvl, "gametype_conquest", alreadyHandled);
        CacheDoFileResult(L, "gametype_conquest", nret);
    }

    const std::string campaignScript = g_map.code + g_map.era + "_c";
    const bool runCampaignFirst = false;
    if (runCampaignFirst && campaignScript != g_map.mission && missionLvl->GetScript(String(campaignScript.c_str())) != nullptr)
    {
        int nret = RunScriptChunkAndCallbacks(L, missionLvl, campaignScript.c_str(), alreadyHandled);
        if (nret > 0) lua_pop(L, nret);
    }
    if (missionLvl->GetScript(String(g_map.mission.c_str())) == nullptr)
        FailForever(("mission script \"" + g_map.mission + "\" is not in mission.lvl").c_str());
    {
        int nret = RunScriptChunkAndCallbacks(L, missionLvl, g_map.mission.c_str(), alreadyHandled);
        if (nret > 0) lua_pop(L, nret);
    }

    s_missionLvl = missionLvl;
    logLoadTiming("M532 mission scripts loaded into Lua");
    g_missionLuaState = L;
    for (const char* entryPoint : { "ScriptInit" })
    {
        lua_getglobal(L, entryPoint);
        if (!lua_isfunction(L, -1))
        {
            lua_pop(L, 1);
            logf("RunRealMissionScripts: real entry point \"%s\" is not defined - skipping\n", entryPoint);
            continue;
        }
        checkpoint((std::string("checkpoint: MILESTONE 61 - calling real deferred entry point \"") + entryPoint + "\"()").c_str());
        if (lua_pcall(L, 0, 0, 0) != 0)
        {
            const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
            logf("RunRealMissionScripts: real entry point \"%s\"() returned an error: %s\n", entryPoint, err);
            lua_pop(L, 1);
        }
        else
        {
            logf("RunRealMissionScripts: real entry point \"%s\"() completed with no error\n", entryPoint);
        }
    }

    ResolveMapFromScript();
    checkpointf("M479 map: mission %s -> world %s (%s) sub-LVL(s) %u%s%s | sound %s stream \"%s\"",
        g_map.mission.c_str(), g_map.worldLvl.c_str(), g_map.fromScript ? "from ReadDataFile" : "FALLBACK - the script named no world file",
        (unsigned)g_map.worldSubs.size(), g_map.worldSubs.empty() ? "" : " first=", g_map.worldSubs.empty() ? "" : g_map.worldSubs[0].c_str(),
        g_map.soundLvl.empty() ? "(none)" : g_map.soundLvl.c_str(), g_map.soundStream.c_str());
}

static void RunMissionScriptPostLoad()
{
    lua_State* L = g_missionLuaState;
    Level* missionLvl = s_missionLvl;
    if (L == nullptr || missionLvl == nullptr) return;
    g_doFileLvl = missionLvl;
    g_doFileL = L;
    g_doFileAlreadyHandled = &s_missionAlreadyHandled;
    for (const char* entryPoint : { "ScriptPostLoad" })
    {
        lua_getglobal(L, entryPoint);
        if (!lua_isfunction(L, -1))
        {
            lua_pop(L, 1);
            logf("RunRealMissionScripts: real entry point \"%s\" is not defined - skipping\n", entryPoint);
            continue;
        }
        checkpoint((std::string("checkpoint: MILESTONE 61 - calling real deferred entry point \"") + entryPoint + "\"()").c_str());
        if (lua_pcall(L, 0, 0, 0) != 0)
        {
            const char* err = lua_isstring(L, -1) ? lua_tostring(L, -1) : "(no error message)";
            logf("RunRealMissionScripts: real entry point \"%s\"() returned an error: %s\n", entryPoint, err);
            lua_pop(L, 1);
        }
        else
        {
            logf("RunRealMissionScripts: real entry point \"%s\"() completed with no error\n", entryPoint);
        }
    }

    if (g_map.code == "pol1" && getenv("SWBF2_POLBARRIERS") == nullptr)
    {
        lua_dostring(L, "DisableBarriers(\"Barrier485\") DisableBarriers(\"Barrier486\") DisableBarriers(\"Barrier487\")");
        logf("C11: pol1 Barrier485/486/487 disabled (open Dynamic arcs Connection264/Connection110; pol1g_c.lua:72-74)\n");
    }
    g_doFileLvl = nullptr;
    g_doFileL = nullptr;
    g_doFileAlreadyHandled = nullptr;

    g_missionLuaState = L;

    ReleaseLevel(missionLvl);
    s_missionLvl = nullptr;
    checkpoint("checkpoint: MILESTONE 26 - real mission script run complete (missionLvl destroyed)");
    DumpDataFileManifest();
}

