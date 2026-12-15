#pragma once

enum CampPlayKind
{
    CPLAY_REGION = 1,
    CPLAY_KILL_CLASS_AI,
    CPLAY_KILL_CLASS_VEH,
    CPLAY_KILL_NAME,
    CPLAY_KILL_TEAM_AI,
    CPLAY_CAPTURE,
    CPLAY_CLASS,
    CPLAY_REPAIR,
    CPLAY_VEHICLE,
    CPLAY_FLAG,
    CPLAY_LAND,
    CPLAY_KILL_CLASS_ANY,
    CPLAY_CAPTURE_LIST,
    CPLAY_HOLD,
    CPLAY_HOLD_CP,
    CPLAY_RIDE_REGION,
    CPLAY_KILL_TEAMS,
};
struct CampPlayRule { int obj; int kind; const char* arg; const char* arg2; const char* arg3; };

static const CampPlayRule kCampPlayGeo1[] = {
    { 1,  CPLAY_REGION,        "goto1", nullptr, nullptr },
    { 2,  CPLAY_KILL_CLASS_ANY, "cis_inf_rifleman", "3", nullptr },
    { 3,  CPLAY_KILL_CLASS_VEH, "cis_tread_hailfire", "1", "player fire" },
    { 4,  CPLAY_CAPTURE,       "c_cp3", nullptr, nullptr },
    { 5,  CPLAY_CLASS,         "engineer", nullptr, nullptr },
    { 6,  CPLAY_REPAIR,        "ammo_pad,health_pad", nullptr, nullptr },
    { 7,  CPLAY_VEHICLE,       "atte2", nullptr, nullptr },
    { 8,  CPLAY_KILL_CLASS_VEH, "cis_walk_spider", "1", "rep_weap_walk_atte_laser" },
    { 9,  CPLAY_CLASS,         "jet", nullptr, nullptr },
    { 10, CPLAY_FLAG,          "holocron", "holocron_capture", nullptr },
    { 11, CPLAY_CAPTURE,       "c_cp4", "c_cp4_capture", nullptr },
    { 12, CPLAY_CLASS,         "sniper", nullptr, nullptr },
    { 13, CPLAY_KILL_TEAM_AI,  nullptr, "3", "rep_weap_inf_sniper_rifle" },
    { 14, CPLAY_CLASS,         "rocket", nullptr, nullptr },
    { 15, CPLAY_KILL_CLASS_VEH, "cis_walk_spider", "1", "rep_weap_inf_rocket_launcher" },
    { 16, CPLAY_KILL_TEAM_AI,  nullptr, "10", "rep_weap_lightsaber" },
    { 17, CPLAY_CAPTURE,       "c_cp8", nullptr, nullptr },
};
static const CampPlayRule kCampPlayGeo1Old[] = {
    { 1,  CPLAY_REGION,        "goto1", nullptr, nullptr },
    { 2,  CPLAY_KILL_CLASS_AI, "cis_inf_rifleman", "3", nullptr },
    { 3,  CPLAY_KILL_CLASS_VEH, "cis_tread_hailfire", "1", "player fire" },
    { 4,  CPLAY_CAPTURE,       "c_cp3", nullptr, nullptr },
    { 5,  CPLAY_CLASS,         "engineer", nullptr, nullptr },
    { 6,  CPLAY_REPAIR,        "ammo_pad,health_pad", nullptr, nullptr },
    { 7,  CPLAY_VEHICLE,       "atte2", nullptr, nullptr },
    { 8,  CPLAY_KILL_CLASS_VEH, "cis_walk_spider", "1", "rep_weap_walk_atte_laser" },
    { 9,  CPLAY_CLASS,         "sniper", nullptr, nullptr },
    { 10, CPLAY_FLAG,          "holocron", "holocron_capture", nullptr },
    { 11, CPLAY_CAPTURE,       "c_cp4", "c_cp4_capture", nullptr },
    { 12, CPLAY_CLASS,         "jet", nullptr, nullptr },
    { 13, CPLAY_KILL_TEAM_AI,  nullptr, "3", "rep_weap_inf_sniper_rifle" },
    { 14, CPLAY_CLASS,         "rocket", nullptr, nullptr },
    { 15, CPLAY_KILL_CLASS_VEH, "cis_walk_spider", "1", "rep_weap_inf_rocket_launcher" },
    { 16, CPLAY_KILL_TEAM_AI,  nullptr, "10", "rep_weap_lightsaber" },
    { 17, CPLAY_CAPTURE,       "c_cp8", nullptr, nullptr },
};
static const CampPlayRule kCampPlaySpa2[] = {
    { 1, CPLAY_REGION,         "obj_1reg", nullptr, nullptr },
    { 2, CPLAY_KILL_CLASS_VEH, "cis_fly_droidfighter_sc", "5", "player fire" },
    { 3, CPLAY_KILL_NAME,      "fedmini01", nullptr, "player fire" },
    { 4, CPLAY_KILL_NAME,      "shield_cis", nullptr, "player fire" },
    { 5, CPLAY_KILL_NAME,      "comms_cis", nullptr, "player fire" },
    { 6, CPLAY_LAND,           "CP1Control", nullptr, nullptr },
    { 7, CPLAY_KILL_NAME,      "engine_cis", nullptr, "player fire" },
    { 8, CPLAY_KILL_NAME,      "cisbridge01", nullptr, "player fire" },
};
static const CampPlayRule kCampPlayMyg1[] = {
    { 1, CPLAY_CAPTURE,   "CP9OBJ", nullptr, nullptr },
    { 2, CPLAY_KILL_NAME, "autoturret1,autoturret2", nullptr, "player fire" },
    { 3, CPLAY_KILL_NAME, "generator_01", nullptr, "player fire" },
    { 4, CPLAY_CAPTURE,   "CP2", nullptr, nullptr },
    { 5, CPLAY_KILL_NAME, "core", nullptr, "player fire" },
    { 6, CPLAY_FLAG,      "crystal", "droppoint", nullptr },
};

static const CampPlayRule kCampPlayFel1[] = {
    { 1, CPLAY_REGION,         "goto1", nullptr, nullptr },
    { 2, CPLAY_KILL_CLASS_ANY, "geo_inf_acklay", "6", nullptr },
    { 3, CPLAY_HOLD,           nullptr, nullptr, nullptr },
    { 4, CPLAY_FLAG,           "powercell", "powercell_capture", nullptr },
    { 5, CPLAY_KILL_NAME,      "turret1,turret2,turret3,turret4,turret5", nullptr, "player fire" },
};
static const CampPlayRule kCampPlaySpa3[] = {
    { 1, CPLAY_KILL_NAME,  "cis_mini01,cis_mini02", nullptr, "player fire" },
    { 2, CPLAY_KILL_NAME,  "target_cis01,target_cis02", nullptr, "player fire" },
    { 3, CPLAY_RIDE_REGION, "rep04", "cp2control", nullptr },
    { 4, CPLAY_KILL_NAME,  "engine_cis,life_int_cis", nullptr, "player fire" },
    { 5, CPLAY_FLAG,       "plans", "plancap", nullptr },
};
static const CampPlayRule kCampPlayKas2[] = {
    { 1, CPLAY_CAPTURE,      "CP3", nullptr, nullptr },
    { 2, CPLAY_REGION,       "goto1", nullptr, nullptr },
    { 3, CPLAY_HOLD,         nullptr, nullptr, nullptr },
    { 4, CPLAY_CAPTURE_LIST, "CP2,CP3,CP5,CP6", nullptr, nullptr },
};

static const CampPlayRule kCampPlayUta1[] = {
    { 1, CPLAY_REGION,         "CAM_CP4Control", nullptr, nullptr },
    { 2, CPLAY_CAPTURE,        "CAM_CP4", nullptr, nullptr },
    { 3, CPLAY_CAPTURE,        "CAM_CP5", "CAM_CP5Control", nullptr },
    { 4, CPLAY_CAPTURE,        "CAM_CP3", nullptr, nullptr },
    { 5, CPLAY_KILL_CLASS_AI,  "cis_hero_grievous", "1", nullptr },
    { 6, CPLAY_KILL_NAME,      "uturr01,uturr02", nullptr, "player fire" },
    { 7, CPLAY_KILL_NAME,      "Power01", nullptr, "player fire" },
};
static const CampPlayRule kCampPlayCor1[] = {
    { 1, CPLAY_CAPTURE,     "Consul_CP", nullptr, nullptr },
    { 2, CPLAY_REGION,      "GotoEnd", nullptr, nullptr },
    { 3, CPLAY_HOLD,        nullptr, nullptr, nullptr },
    { 4, CPLAY_FLAG,        "holocron1", "Veranda_Flag_Cap", nullptr },
    { 5, CPLAY_FLAG,        "holocron2", "Veranda_Flag_Cap", nullptr },
    { 6, CPLAY_KILL_TEAMS,  "6:3", nullptr, nullptr },
};
static const CampPlayRule kCampPlayNab2[] = {
    { 1, CPLAY_CAPTURE,    "plaza1", nullptr, nullptr },
    { 2, CPLAY_CAPTURE,    "Plaza", nullptr, nullptr },
    { 3, CPLAY_CAPTURE,    "GuardPost", nullptr, nullptr },
    { 4, CPLAY_KILL_NAME,  "lconsole3", nullptr, "player fire" },
    { 5, CPLAY_KILL_TEAMS, "4:14,3:1", nullptr, nullptr },
};

static const CampPlayRule kCampPlaySpa4[] = {
    { 1, CPLAY_KILL_NAME,      "cis_gunship", nullptr, "player fire" },
    { 2, CPLAY_KILL_CLASS_VEH, "cis_fly_droidfighter_sc,cis_fly_tridroidfighter,cis_fly_greviousfighter", "8", "player fire" },
    { 3, CPLAY_KILL_NAME,      "shieldgenCIS", nullptr, "player fire" },
    { 4, CPLAY_LAND,           "CAM_cp1Control", "cis_fly_greviousfighter", nullptr },
};
static const CampPlayRule kCampPlayMus1[] = {
    { 1, CPLAY_CAPTURE,         "cam_cp3", nullptr, nullptr },
    { 2, CPLAY_CAPTURE,         "cam_cp6", nullptr, nullptr },
    { 3, CPLAY_CAPTURE,         "cam_cp2", nullptr, nullptr },
    { 4, CPLAY_KILL_NAME,       "Power02,Power03", nullptr, "player fire" },
    { 5, CPLAY_FLAG,            "bomb2", "arm_r", nullptr },
    { 6, CPLAY_REGION,          "geo", nullptr, nullptr },
    { 7, CPLAY_KILL_CLASS_ANY,  "geo_inf_agro_geonosian", "1", nullptr },
};
static const CampPlayRule kCampPlayKam1[] = {
    { 1, CPLAY_REGION,    "hack1", nullptr, nullptr },
    { 2, CPLAY_KILL_NAME, "hackhere1", nullptr, "player fire" },
    { 3, CPLAY_FLAG,      "dna1", "Region0", nullptr },
    { 4, CPLAY_CAPTURE,   "cp4", "cp4_capture", nullptr },
    { 5, CPLAY_KILL_NAME, "comp1,comp2,comp3,comp4,comp5", nullptr, "player fire" },
    { 6, CPLAY_KILL_NAME, "transport1,transport2", nullptr, "player fire" },
};

static const CampPlayRule kCampPlayDea1[] = {
    { 1, CPLAY_REGION,         "transreg", nullptr, nullptr },
    { 2, CPLAY_HOLD_CP,        "CAM_CP1", nullptr, nullptr },
    { 3, CPLAY_CAPTURE,        "CAM_CP2", nullptr, nullptr },
    { 4, CPLAY_FLAG,           "plans", "planreturn01", nullptr },
    { 5, CPLAY_CAPTURE,        "CAM_CP5", nullptr, nullptr },
    { 6, CPLAY_KILL_NAME,      "obj6_shuttle", nullptr, "player fire" },
    { 7, CPLAY_KILL_CLASS_ANY, "jed_knight_01", "1", nullptr },
};

static const CampPlayRule kCampPlayPol1[] = {
    { 1, CPLAY_CAPTURE,   "CP4Camp", nullptr, nullptr },
    { 2, CPLAY_FLAG,      "pol_icon_disk", "CP4CaptureCamp", nullptr },
    { 3, CPLAY_HOLD_CP,   "CP4Camp", nullptr, nullptr },
    { 4, CPLAY_KILL_NAME, "DataBank", nullptr, "player fire" },
    { 5, CPLAY_CAPTURE,   "CP3CAMP", nullptr, nullptr },
};

static const CampPlayRule kCampPlayTan1[] = {
    { 1, CPLAY_CAPTURE,        "CP2_OBJ", nullptr, nullptr },
    { 2, CPLAY_REGION,         "goto1", nullptr, nullptr },
    { 3, CPLAY_KILL_NAME,      "mainframe01,mainframe02,mainframe03,mainframe04,mainframe05,mainframe06,mainframe07,mainframe08", nullptr, "player fire" },
    { 4, CPLAY_FLAG,           "holodisk", "accesscode", nullptr },
    { 5, CPLAY_KILL_CLASS_ANY, "all_hero_leia", "1", nullptr },
};

static const CampPlayRule kCampPlaySpa1[] = {
    { 1, CPLAY_KILL_NAME,      "mini01,mini02,mini03,mini04,mini05", nullptr, "player fire" },
    { 2, CPLAY_KILL_NAME,      "cor01,cor02", nullptr, "player fire" },
    { 3, CPLAY_KILL_CLASS_VEH, "all_fly_xwing_sc,all_fly_awing,all_fly_ywing_sc", "10", "player fire" },
    { 4, CPLAY_KILL_NAME,      "All_Tur01,All_Tur02,All_Tur03,All_Tur04", nullptr, "player fire" },
    { 5, CPLAY_KILL_NAME,      "Engine_a01,Engine_a02,Engine_a03,Engine_a04,Engine_a05,Engine_a06", nullptr, "player fire" },
};

static const CampPlayRule kCampPlayYav1[] = {
    { 1, CPLAY_CAPTURE,    "BazaarCamp", nullptr, nullptr },
    { 2, CPLAY_CAPTURE,    "ViaDuctCamp", nullptr, nullptr },
    { 3, CPLAY_CAPTURE,    "ReflectingPoolCamp", nullptr, nullptr },
    { 4, CPLAY_HOLD_CP,    "ReflectingPoolCamp", nullptr, nullptr },
    { 5, CPLAY_FLAG,       "yav_flag_bomb", "temple_door_trigger", nullptr },
    { 6, CPLAY_KILL_TEAMS, "4:3", nullptr, nullptr },
};

static const CampPlayRule kCampPlayHot1[] = {
    { 1, CPLAY_CAPTURE,   "CP6", nullptr, nullptr },
    { 2, CPLAY_CAPTURE,   "CP3", nullptr, nullptr },
    { 3, CPLAY_KILL_NAME, "shield", nullptr, "player fire" },
    { 4, CPLAY_CAPTURE,   "CP5", nullptr, nullptr },
    { 5, CPLAY_KILL_NAME, "console", nullptr, "player fire" },
    { 6, CPLAY_CAPTURE,   "hangarcp", nullptr, nullptr },
    { 7, CPLAY_FLAG,      "holodisk", "dropoff", nullptr },
    { 8, CPLAY_HOLD,      "newbomb", nullptr, nullptr },
};

static bool CampRigOldToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "rb"))
        { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "campgeo1old") != nullptr) s = 1; }
    }
    return s == 1;
}
static const CampPlayRule* CampPlayRules(const std::string& mission, size_t& count)
{
    if (mission == "geo1c_c")
    {
        if (CampRigOldToken()) { count = sizeof(kCampPlayGeo1Old) / sizeof(kCampPlayGeo1Old[0]); return kCampPlayGeo1Old; }
        count = sizeof(kCampPlayGeo1) / sizeof(kCampPlayGeo1[0]); return kCampPlayGeo1;
    }
    if (mission == "spa2c_c") { count = sizeof(kCampPlaySpa2) / sizeof(kCampPlaySpa2[0]); return kCampPlaySpa2; }
    if (mission == "myg1c_c") { count = sizeof(kCampPlayMyg1) / sizeof(kCampPlayMyg1[0]); return kCampPlayMyg1; }
    if (mission == "fel1c_c") { count = sizeof(kCampPlayFel1) / sizeof(kCampPlayFel1[0]); return kCampPlayFel1; }
    if (mission == "spa3c_c") { count = sizeof(kCampPlaySpa3) / sizeof(kCampPlaySpa3[0]); return kCampPlaySpa3; }
    if (mission == "kas2c_c") { count = sizeof(kCampPlayKas2) / sizeof(kCampPlayKas2[0]); return kCampPlayKas2; }
    if (mission == "uta1c_c") { count = sizeof(kCampPlayUta1) / sizeof(kCampPlayUta1[0]); return kCampPlayUta1; }
    if (mission == "cor1c_c") { count = sizeof(kCampPlayCor1) / sizeof(kCampPlayCor1[0]); return kCampPlayCor1; }
    if (mission == "nab2g_c") { count = sizeof(kCampPlayNab2) / sizeof(kCampPlayNab2[0]); return kCampPlayNab2; }
    if (mission == "spa4g_c") { count = sizeof(kCampPlaySpa4) / sizeof(kCampPlaySpa4[0]); return kCampPlaySpa4; }
    if (mission == "mus1c_c") { count = sizeof(kCampPlayMus1) / sizeof(kCampPlayMus1[0]); return kCampPlayMus1; }
    if (mission == "kam1c_c") { count = sizeof(kCampPlayKam1) / sizeof(kCampPlayKam1[0]); return kCampPlayKam1; }
    if (mission == "dea1g_c") { count = sizeof(kCampPlayDea1) / sizeof(kCampPlayDea1[0]); return kCampPlayDea1; }
    if (mission == "pol1g_c") { count = sizeof(kCampPlayPol1) / sizeof(kCampPlayPol1[0]); return kCampPlayPol1; }
    if (mission == "tan1g_c") { count = sizeof(kCampPlayTan1) / sizeof(kCampPlayTan1[0]); return kCampPlayTan1; }
    if (mission == "spa1g_c") { count = sizeof(kCampPlaySpa1) / sizeof(kCampPlaySpa1[0]); return kCampPlaySpa1; }
    if (mission == "yav1g_c") { count = sizeof(kCampPlayYav1) / sizeof(kCampPlayYav1[0]); return kCampPlayYav1; }
    if (mission == "hot1g_c") { count = sizeof(kCampPlayHot1) / sizeof(kCampPlayHot1[0]); return kCampPlayHot1; }
    count = 0;
    return nullptr;
}

struct CampPlayState
{
    int mode = -1;
    std::string mission;
    const CampPlayRule* rules = nullptr;
    size_t ruleCount = 0;
    int failKind = 0;
    float probeT = 0.0f;
    int activeSet = -1, activeObj = -1;
    int setCompletedLogged = -1;
    int step = 0;
    float stepT = 0.0f;
    int actions = 0;
    float topUpT = 0.0f;
    int landVeh = -1;
    int capCp = -1;
    int flagStep = 0;
    int uiTries = 0;
    int killTeamsLeft[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
    bool killTeamsParsed = false;
    int failObjects = 0;
    bool flagSeen = false;
    float lastLog = -10.0f;
    std::vector<int> done;
};
static CampPlayState g_campPlay;
static bool g_campPlayKillPlayer = false;

static std::string CampPlayLower(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }

static int CampPlayRegionIndex(const char* name)
{
    if (name == nullptr) return -1;
    auto it = g_scriptRegionsByName.find(CampPlayLower(name));
    return it == g_scriptRegionsByName.end() ? -1 : it->second;
}

static int CampPlayProbe(int& setIdx, int& objIdx, int& openCount)
{
    setIdx = -1; objIdx = -1; openCount = 0;
    if (g_missionLuaState == nullptr) return 0;
    static const char* kProbe =
        "__cpSet = -1 __cpFirst = -1 __cpN = 0 "
        "for k, v in pairs(_G) do "
        "  if type(v) == 'table' and v.objectiveSets and v.activeSet and v.objectiveSets[v.activeSet] then "
        "    local set = v.objectiveSets[v.activeSet] "
        "    __cpSet = v.activeSet "
        "    for i, o in ipairs(set) do "
        "      if type(o) == 'table' and not o.isComplete then "
        "        __cpN = __cpN + 1 "
        "        if __cpFirst < 0 then __cpFirst = i end "
        "      end "
        "    end "
        "  end "
        "end";
    if (lua_dostring(g_missionLuaState, kProbe) != 0) { lua_pop(g_missionLuaState, 1); return 0; }
    lua_getglobal(g_missionLuaState, "__cpSet"); setIdx = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__cpFirst"); objIdx = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__cpN"); openCount = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    return setIdx >= 0 ? 1 : 0;
}

static bool CampPlayKillAi(size_t ai, const char* weapon)
{
    if (ai >= g_aiUnits.size()) return false;
    AIUnitState& au = g_aiUnits[ai];
    if (au.life != AI_LIFE_ALIVE || au.placedIndex >= g_placedForScripts->size()) return false;
    const bool pb = g_damageByPlayer; const int pa = g_damageByAi; const char* ps = g_damageSource;
    g_damageByPlayer = true; g_damageByAi = -2; g_damageSource = (weapon != nullptr && weapon[0] != 0) ? weapon : "player fire";
    ApplyDamageToAIUnit(ai, 1.0e6f, const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts));
    g_damageByPlayer = pb; g_damageByAi = pa; g_damageSource = ps;
    return true;
}
static bool CampPlayKillOneOfTeam(int team, const char* weapon)
{
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= g_placedForScripts->size()) continue;
        if ((*g_placedForScripts)[au.placedIndex].team != team) continue;
        if (au.vehicle >= 0) continue;
        return CampPlayKillAi(i, weapon);
    }
    return false;
}
static bool CampPlayKillVehicle(size_t vi, const char* weapon)
{
    if (vi >= g_vehicles.size() || !g_vehicles[vi].alive) return false;
    const int sh = g_vehicleShooter; const char* ps = g_damageSource;
    g_vehicleShooter = -1;
    g_damageSource = (weapon != nullptr && weapon[0] != 0) ? weapon : "player fire";
    ApplyDamageToVehicle(vi, 1.0e7f, const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts), g_damageSource);
    g_vehicleShooter = sh; g_damageSource = ps;
    return true;
}
static bool CampPlayKillSystem(size_t si, const char* weapon)
{
    if (si >= g_criticalSystems.size() || !g_criticalSystems[si].alive) return false;
    CriticalSystemState& s = g_criticalSystems[si];
    g_sysHitByPlayer = true;
    DamageCriticalSystemIndex(si, s.sysHealth + s.sysShield + 1.0e6f, 3 - s.team,
                              (weapon != nullptr && weapon[0] != 0) ? weapon : "player fire");
    g_sysHitByPlayer = false;
    return true;
}
static bool CampPlayKillBuilding(const std::string& lower, const char* weapon, bool byPlayer = true, int attackerTeam = 1)
{
    ResolvePlacedDestructibles();
    for (PlacedDestructibleState& d : g_placedDestructibles)
        if (d.alive && d.lower == lower)
            return ApplyPlacedDestructibleDamage(d.placed, d.maxHp + 1.0e6f, attackerTeam, (weapon != nullptr && weapon[0] != 0) ? weapon : "player fire",
                                                 nullptr, byPlayer);
    return false;
}
static bool CampPlayKillStation(const std::string& lower)
{
    for (size_t si = 0; si < g_stations.size(); ++si)
        if (g_stations[si].alive && strcasecmp(g_stations[si].name.c_str(), lower.c_str()) == 0)
        {
            ApplyDamageToStation(si, g_stations[si].maxHealth + 1.0e6f, const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts), "player fire");
            return true;
        }
    return false;
}
static bool CampPlayKillName(const std::string& name, const char* weapon)
{
    std::string lower = CampPlayLower(name);
    if (lower.empty()) return false;
    if (g_placedForScripts == nullptr) return false;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.spawn < 0 || (size_t)v.spawn >= g_vehicleSpawns.size()) continue;
        if (strcasecmp(g_vehicleSpawns[(size_t)v.spawn].name.c_str(), name.c_str()) == 0) return CampPlayKillVehicle(vi, weapon);
    }
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.placedIndex >= g_placedForScripts->size()) continue;
        if (strcasecmp((*g_placedForScripts)[v.placedIndex].instName.c_str(), name.c_str()) == 0) return CampPlayKillVehicle(vi, weapon);
    }
    const int ci = CriticalSystemByName(name.c_str());
    if (ci >= 0) return CampPlayKillSystem((size_t)ci, weapon);
    if (CampPlayKillBuilding(lower, weapon)) return true;
    if (CampPlayKillStation(lower)) return true;
    return false;
}
static int CampPlayTeamUnits(int team, const std::string& clsWanted, int* outFirst)
{
    int n = 0; if (outFirst != nullptr) *outFirst = -1;
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= g_placedForScripts->size()) continue;
        const PlacedInstance& pi = (*g_placedForScripts)[au.placedIndex];
        if (pi.team != team) continue;
        if (!clsWanted.empty() && strcasecmp(pi.unitClass.c_str(), clsWanted.c_str()) != 0) continue;
        if (n == 0 && outFirst != nullptr) *outFirst = (int)i;
        ++n;
    }
    return n;
}
static bool CampPlayNameInList(const char* list, const std::string& name)
{
    if (list == nullptr || list[0] == 0) return false;
    const std::string s = list;
    size_t at = 0;
    while (at <= s.size())
    {
        const size_t comma = s.find(',', at);
        const std::string one = s.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
        if (strcasecmp(one.c_str(), name.c_str()) == 0) return true;
        if (comma == std::string::npos) break;
        at = comma + 1;
    }
    return false;
}
static int CampPlayVehicleOfClass(const std::string& cls, int* outFirst)
{
    int n = 0; if (outFirst != nullptr) *outFirst = -1;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || !CampPlayNameInList(cls.c_str(), v.cls)) continue;
        if (n == 0 && outFirst != nullptr) *outFirst = (int)vi;
        ++n;
    }
    return n;
}
static int CampPlayPlayerTeam() { return g_playerTeamForScripts >= 1 ? g_playerTeamForScripts : 1; }
static int CampPlayEnemyTeam() { return 3 - CampPlayPlayerTeam(); }

static int CampPlayCpTargetSet(const std::string& m)
{
    return (m == "dea1g_c") ? 2 : (m == "pol1g_c") ? 3 : (m == "yav1g_c") ? 4 : 1;
}
static const char* CampPlayCpTargetPost(const std::string& m)
{
    if (m == "geo1c_c") return "c_cp8";
    if (m == "myg1c_c") return "CP9OBJ";
    if (m == "dea1g_c") return "CAM_CP1";
    if (m == "pol1g_c") return "CP4Camp";
    if (m == "yav1g_c") return "ReflectingPoolCamp";
    return nullptr;
}

static void CampPlayPut(PlayerSoldierState& soldier, const Vector3& p, const char* why)
{
    soldier.position = Vector3(p.m_X, p.m_Y + 0.1f, p.m_Z);
    ResetSoldierTransientState(soldier);
    checkpointf("CAMPPLAY player put at (%.1f,%.1f,%.1f) for %s", soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z, why);
}

static Vector3 CampPlayCpStandPoint(const CommandPostState& cp)
{
    const float lo = cp.captureRegionPos.m_Y - cp.captureRegionSize.m_Y + 0.2f;
    const float hi = cp.captureRegionPos.m_Y + cp.captureRegionSize.m_Y - 0.2f;
    float y = fmaxf(cp.captureRegionPos.m_Y, cp.position.m_Y) + 0.35f;
    if (hi > lo) y = fminf(fmaxf(y, lo), hi);
    return Vector3(cp.captureRegionPos.m_X, y, cp.captureRegionPos.m_Z);
}

static float CampPlayFloorY(float x, float z, float fromY)
{
    if (g_ctfTerrain == nullptr || g_uniqueModelsForAnim == nullptr || g_placedForScripts == nullptr) return fromY;
    float gy = fromY; Vector3 gn(0, 1, 0); uint32_t hint = 0;
    if (GetCombinedGroundHeightAt(*g_ctfTerrain, *g_uniqueModelsForAnim, *g_placedForScripts, x, fromY + 0.5f, z, hint, gy, gn))
        return gy;
    return fromY;
}

static float CampPlayRegionFloorY(const DeathRegionInfo& rg)
{
    const float top = rg.pos.m_Y + rg.size.m_Y;
    for (float sy = top - 0.25f; sy >= rg.pos.m_Y - rg.size.m_Y; sy -= 1.0f)
    {
        const float gy = CampPlayFloorY(rg.pos.m_X, rg.pos.m_Z, sy);
        if (gy > rg.pos.m_Y - rg.size.m_Y && gy < rg.pos.m_Y + rg.size.m_Y && gy <= top - 0.6f) return gy;
    }
    return rg.pos.m_Y;
}

static int CampPlayHoldSet()
{
    static int s = -2;
    if (s != -2) return s;
    s = -1;
    char b[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    const char* p = strstr(b, "camphold=");
    if (p != nullptr) s = atoi(p + 9);
    return s;
}

static bool CampPlayRealToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "rb"))
        { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "camprealfire") != nullptr) s = 1; }
    }
    return s == 1;
}
struct CampPlayEngage
{
    int ai = -1;
    int veh = -1;
    std::string named;
    std::string want;
    std::string label;
    float t = 0.0f, nextFire = 0.0f;
    bool begun = false;
};
static CampPlayEngage g_campEngage;
static void CampPlayRealBeginAi(int ai, const std::string& want)
{
    g_campEngage = CampPlayEngage();
    g_campEngage.ai = ai; g_campEngage.want = want;
    if ((size_t)ai < g_aiUnits.size() && g_aiUnits[(size_t)ai].placedIndex < g_placedForScripts->size())
        g_campEngage.label = (*g_placedForScripts)[g_aiUnits[(size_t)ai].placedIndex].unitClass;
}
static void CampPlayRealBeginVehicle(int vi, const std::string& want)
{
    g_campEngage = CampPlayEngage();
    g_campEngage.veh = vi; g_campEngage.want = want;
    if ((size_t)vi < g_vehicles.size()) g_campEngage.label = g_vehicles[(size_t)vi].cls;
}
static bool CampPlayEngageTick(PlayerSoldierState& soldier, SceCtrlData& pad, float deltaSec,
                               std::vector<PlacedInstance>& placedRef)
{
    if (g_campEngage.ai < 0 && g_campEngage.veh < 0) return false;
    g_campEngage.t += deltaSec;
    Vector3 tp(0, 0, 0);
    bool alive = false;
    if (g_campEngage.ai >= 0)
    {
        AIUnitState& au = g_aiUnits[(size_t)g_campEngage.ai];
        if (au.life == AI_LIFE_ALIVE && au.health > 0.0f && au.placedIndex < placedRef.size())
        { alive = true; tp = placedRef[au.placedIndex].position; }
    }
    else if ((size_t)g_campEngage.veh < g_vehicles.size())
    {
        const VehicleState& v = g_vehicles[(size_t)g_campEngage.veh];
        if (v.alive && v.placedIndex < placedRef.size()) { alive = true; tp = placedRef[v.placedIndex].position; }
    }
    const char* held = (g_playerWeaponValid) ? g_playerWeapon.name.c_str() : "?";
    if (!g_campEngage.begun)
    {
        g_campEngage.begun = true;
        checkpointf("CAMPREAL engage \"%s\" (%s) at %.1f m: the player holds \"%s\"%s",
                    g_campEngage.label.c_str(), g_campEngage.veh >= 0 ? "vehicle" : "soldier",
                    sqrtf((tp.m_X - soldier.position.m_X) * (tp.m_X - soldier.position.m_X) + (tp.m_Z - soldier.position.m_Z) * (tp.m_Z - soldier.position.m_Z)),
                    held, g_playerVehicle >= 0 ? " (in a vehicle)" : "");
    }
    if (!alive)
    {
        checkpointf("CAMPREAL KILLED \"%s\" with the real trigger after %.1f s (held \"%s\") - set %d step %d",
                    g_campEngage.label.c_str(), g_campEngage.t, held, (int)g_campPlay.activeSet, g_campPlay.step);
        ++g_campPlay.step; ++g_campPlay.actions;
        g_campEngage = CampPlayEngage();
        return false;
    }
    const float want = (g_campEngage.veh >= 0) ? 9.0f : 2.0f;
    float dx = soldier.position.m_X - tp.m_X, dz = soldier.position.m_Z - tp.m_Z;
    float d = sqrtf(dx * dx + dz * dz);
    if (d < 0.01f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
    soldier.yaw = atan2f(dx, dz);
    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
    {
        const float range = 30.0f;
        VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
        if (pv.placedIndex < placedRef.size())
        {
            placedRef[pv.placedIndex].position = Vector3(tp.m_X + dx / d * range, tp.m_Y, tp.m_Z + dz / d * range);
            soldier.position = placedRef[pv.placedIndex].position;
            pv.aimYawOff = 0.0f;
            pv.gunYaw[0] = 0.0f; pv.gunPitch[0] = 0.0f;
        }
    }
    else soldier.position = Vector3(tp.m_X + dx / d * want, tp.m_Y, tp.m_Z + dz / d * want);
    if (g_campEngage.t >= g_campEngage.nextFire)
    {
        pad.buttons |= SCE_CTRL_RTRIGGER;
        g_campEngage.nextFire = g_campEngage.t + 0.06f;
    }
    if (g_campEngage.t > 30.0f)
    {
        static int s_tries = 0;
        ++s_tries;
        checkpointf("CAMPREAL FAIL: \"%s\" still alive after 30 s of the real trigger (held \"%s\", %.1f m): attempt %d of 6",
                    g_campEngage.label.c_str(), held,
                    sqrtf((tp.m_X - soldier.position.m_X) * (tp.m_X - soldier.position.m_X) + (tp.m_Z - soldier.position.m_Z) * (tp.m_Z - soldier.position.m_Z)), s_tries);
        if (s_tries >= 6)
        {
            s_tries = 0;
            checkpointf("CAMPREAL GAVE UP on \"%s\" (set %d): the row is a FAIL", g_campEngage.label.c_str(), (int)g_campPlay.activeSet);
            g_campPlay.step = 40;
        }
        g_campEngage = CampPlayEngage();
        return false;
    }
    return true;
}

static void CampPlayTick(PlayerSoldierState& soldier, float deltaSec,
                         const std::vector<ModelData>& uniqueModels, SceCtrlData& pad)
{
    if (g_placedForScripts == nullptr) return;
    std::vector<PlacedInstance>& placed = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    if (g_campPlay.mode < 0)
    {
        g_campPlay.mode = 0;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        const char* p = strstr(b, "campplay=");
        const char* q = strstr(b, "campfail=");
        if (p != nullptr) g_campPlay.mode = 1;
        else if (q != nullptr) g_campPlay.mode = 2;
        if (g_campPlay.mode == 0) return;
        g_campPlay.mission = g_map.mission;
        g_campPlay.rules = CampPlayRules(g_campPlay.mission, g_campPlay.ruleCount);
        if (g_campPlay.mode == 2)
        {
            std::string k = CampPlayLower(std::string(q + 9, strcspn(q + 9, " \r\n")));
            g_campPlay.failKind = (k == "tickets") ? 1 : (k == "cp") ? 2 : (k == "timer") ? 3
                                : (k == "object") ? 4 : (k == "queen") ? 5 : 0;
            checkpointf("CAMPPLAY test tooling: campfail=%s (kind %d) on \"%s\"", k.c_str(), g_campPlay.failKind, g_campPlay.mission.c_str());
        }
        else if (g_campPlay.rules == nullptr)
            checkpointf("CAMPPLAY test tooling: no objective table for mission \"%s\" - nothing to drive", g_campPlay.mission.c_str());
        else
            checkpointf("CAMPPLAY test tooling: campplay on \"%s\" (%u objective set(s) in the table)",
                        g_campPlay.mission.c_str(), (unsigned)g_campPlay.ruleCount);
        if (g_campPlay.mode == 1 && g_campPlay.rules == nullptr) g_campPlay.mode = 0;
        if (g_campPlay.mode == 2 && g_campPlay.failKind == 0) g_campPlay.mode = 0;
        return;
    }
    if (g_campPlay.mode == 0 || g_missionLuaState == nullptr) return;
    if (soldier.dying) return;
    if (UiSpawnFlowActive())
    {
        const CampPlayRule* cur = nullptr;
        if (g_campPlay.mode == 1 && g_campPlay.rules != nullptr)
            for (size_t i = 0; i < g_campPlay.ruleCount; ++i)
                if (g_campPlay.rules[i].obj == g_campPlay.activeSet) cur = &g_campPlay.rules[i];
        if (cur == nullptr || cur->kind != CPLAY_CLASS || g_campPlay.step != 1) return;
    }

    g_campPlay.topUpT += deltaSec;
    if (g_campPlay.topUpT >= 2.0f)
    {
        g_campPlay.topUpT = 0.0f;
        if (soldier.health < PlayerMaxHealthFor(soldier.isDroideka) * 0.7f) RestorePlayerHealth(soldier);
    }

    if (g_campPlay.mode == 2)
    {
        g_campPlay.stepT += deltaSec;
        if (g_campPlay.failKind == 1)
        {
            if (g_campPlay.stepT >= 1.0f && g_campPlay.actions < 400)
            {
                g_campPlay.stepT = 0.0f;
                int first = -1;
                const int team = CampPlayPlayerTeam();
                if (CampPlayTeamUnits(team, std::string(), &first) > 0 && first >= 0)
                {
                    const bool pb = g_damageByPlayer; const int pa = g_damageByAi; const char* ps = g_damageSource;
                    g_damageByPlayer = false; g_damageByAi = -2; g_damageSource = "campfail tickets";
                    ApplyDamageToAIUnit((size_t)first, 1.0e6f, placed);
                    g_damageByPlayer = pb; g_damageByAi = pa; g_damageSource = ps;
                    ++g_campPlay.actions;
                    if (g_campPlay.actions <= 3 || g_campPlay.actions % 20 == 0)
                        checkpointf("CAMPFAIL tickets: killed a team %d unit (%d real death(s) so far)", team, g_campPlay.actions);
                }
                else
                {
                    if (!soldier.dying)
                    {
                        g_campPlayKillPlayer = true;
                        checkpointf("CAMPFAIL tickets: no live team %d unit left - asking for the player's own real death (retail's 1-ticket rule)", team);
                    }
                }
            }
            return;
        }
        if (g_campPlay.failKind == 2)
        {
            const int cpTargetSet = CampPlayCpTargetSet(g_campPlay.mission);
            if (g_campPlay.activeSet < 0)
            {
            }
            else if (g_campPlay.activeSet < cpTargetSet)
            {
            }
            else if (g_campPlay.capCp < 0)
            {
                const char* want = CampPlayCpTargetPost(g_campPlay.mission);
                if (want == nullptr) { checkpointf("CAMPFAIL cp: \"%s\" has no reversed Conquest objective to hand over", g_campPlay.mission.c_str()); g_campPlay.failKind = 0; return; }
                CommandPostState* cp = FindCommandPostByName(want);
                if (cp == nullptr || !cp->hasCaptureRegion) { checkpointf("CAMPFAIL cp: post \"%s\" not found / no capture region", want); return; }
                g_campPlay.capCp = (int)(cp - &g_commandPosts[0]);
                checkpointf("CAMPFAIL cp: moving team %d into \"%s\"'s capture region", CampPlayEnemyTeam(), want);
                return;
            }
            else
            {
                const CommandPostState& cp = g_commandPosts[(size_t)g_campPlay.capCp];
                static float s_put = 0.0f;
                s_put += deltaSec;
                if (s_put >= 1.0f && cp.team != CampPlayEnemyTeam())
                {
                    s_put = 0.0f;
                    int moved = 0;
                    for (size_t i = 0; i < g_aiUnits.size() && moved < 4; ++i)
                    {
                        AIUnitState& au = g_aiUnits[i];
                        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                        if (placed[au.placedIndex].team != CampPlayEnemyTeam()) continue;
                        const Vector3 sp = CampPlayCpStandPoint(cp);
                        placed[au.placedIndex].position = Vector3(sp.m_X + 0.4f * (float)moved, sp.m_Y, sp.m_Z + 0.3f * (float)moved);
                        ++moved;
                    }
                    checkpointf("CAMPFAIL cp: %d enemy unit(s) inside \"%s\" (owner %d, timer %.1f)", moved, cp.name.c_str(), cp.team, cp.captureTimer);
                }
                return;
            }
        }
        if (g_campPlay.failKind == 3)
        {
            const int timerPlayUntil = (g_campPlay.mission == "kam1c_c") ? 6 : (g_campPlay.mission == "dea1g_c") ? 6 : 0;
            if (timerPlayUntil > 0 && g_campPlay.activeSet < timerPlayUntil)
            {
            }
            else
            {
                static int s_logged = 0;
                if (!s_logged) { s_logged = 1; checkpointf("CAMPFAIL timer: waiting for the mission's own timeLimit (no action taken)"); }
                return;
            }
        }
        if (g_campPlay.failKind == 4)
        {
            const char* targets = (g_campPlay.mission == "cor1c_c") ? "libcase1,libcase2,libcase3,libcase4" : nullptr;
            if (targets == nullptr)
            {
                checkpointf("CAMPFAIL object: \"%s\" has no destroy-to-lose target in this rig", g_campPlay.mission.c_str());
                g_campPlay.failKind = 0;
                return;
            }
            if (g_campPlay.stepT >= 1.0f && g_campPlay.failObjects < 4)
            {
                g_campPlay.stepT = 0.0f;
                std::string list = targets;
                size_t at = 0; int idx = 0;
                while (at <= list.size())
                {
                    const size_t comma = list.find(',', at);
                    const std::string one = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                    if (idx == g_campPlay.failObjects)
                    {
                        const bool done = CampPlayKillBuilding(one, "campfail objects",  false, CampPlayEnemyTeam());
                        checkpointf("CAMPFAIL object: \"%s\" %s by team %d (a real object death through the damage path)",
                                    one.c_str(), done ? "destroyed" : "not a live destructible", CampPlayEnemyTeam());
                        if (done) ++g_campPlay.failObjects;
                        break;
                    }
                    ++idx;
                    if (comma == std::string::npos) break;
                    at = comma + 1;
                }
            }
            return;
        }
        if (g_campPlay.failKind == 5)
        {
            if (g_campPlay.mission != "nab2g_c")
            {
                checkpointf("CAMPFAIL queen: \"%s\" has no queen timeout in this rig", g_campPlay.mission.c_str());
                g_campPlay.failKind = 0;
                return;
            }
            if (g_campPlay.activeSet >= 5)
            {
            if (g_campPlay.stepT >= 1.5f && !g_campPlay.killTeamsParsed)
            {
                g_campPlay.stepT = 0.0f;
                int queen = -1;
                for (size_t i = 0; i < g_aiUnits.size() && queen < 0; ++i)
                {
                    const AIUnitState& au = g_aiUnits[i];
                    if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                    if (placed[au.placedIndex].team == 3) queen = (int)i;
                }
                if (queen >= 0)
                {
                    g_campPlay.killTeamsParsed = true;
                    checkpointf("CAMPFAIL queen: the queen is alive at (%.1f,%.1f,%.1f) - no further action; the script's own 180 s timeout must end the mission",
                                placed[g_aiUnits[(size_t)queen].placedIndex].position.m_X, placed[g_aiUnits[(size_t)queen].placedIndex].position.m_Y,
                                placed[g_aiUnits[(size_t)queen].placedIndex].position.m_Z);
                    return;
                }
                if (CampPlayKillOneOfTeam(4, "campfail queen"))
                {
                    ++g_campPlay.actions;
                    checkpointf("CAMPFAIL queen: killed a royal guard (team 4) to bring her out (%d dead so far)", g_campPlay.actions);
                }
                else if (g_campPlay.actions % 10 == 0)
                    checkpointf("CAMPFAIL queen: no live royal guard to kill right now (%d dead so far)", g_campPlay.actions);
            }
            if (g_campPlay.killTeamsParsed)
            {
                static float s_hold = 0.0f;
                s_hold += deltaSec;
                if (s_hold >= 0.5f)
                {
                    s_hold = 0.0f;
                    int held = 0;
                    for (AIUnitState& au : g_aiUnits)
                    {
                        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                        const int t2 = placed[au.placedIndex].team;
                        if (t2 != 3 && t2 != 4) continue;
                        au.health = au.maxHealth; ++held;
                    }
                    checkpointf("CAMPFAIL queen: holding %d royal unit(s) at full health so the mission's own timeout fires", held);
                }
            }
            return;
            }
        }
        if (g_campPlay.failKind != 5 && !(g_campPlay.failKind == 3 && (g_campPlay.mission == "kam1c_c" || g_campPlay.mission == "dea1g_c"))
            && !(g_campPlay.failKind == 2 && g_campPlay.activeSet < CampPlayCpTargetSet(g_campPlay.mission))) return;
    }

    g_campPlay.probeT += deltaSec;
    if (g_campPlay.probeT >= 0.25f)
    {
        g_campPlay.probeT = 0.0f;
        int set = -1, obj = -1, open = 0;
        if (CampPlayProbe(set, obj, open))
        {
            if (set != g_campPlay.activeSet)
            {
                g_campPlay.activeSet = set; g_campPlay.step = 0; g_campPlay.stepT = 0.0f;
                g_campPlay.uiTries = 0; g_campPlay.capCp = -1; g_campPlay.landVeh = -1; g_campPlay.flagStep = 0;
                g_campPlay.killTeamsParsed = false;
                g_campPlay.flagSeen = false;
                for (int i = 0; i < 8; ++i) g_campPlay.killTeamsLeft[i] = 0;
                const CampPlayRule* r = nullptr;
                for (size_t i = 0; i < g_campPlay.ruleCount; ++i) if (g_campPlay.rules[i].obj == set) r = &g_campPlay.rules[i];
                checkpointf("CAMPPLAY set %d open (%d objective(s)): %s", set, open, r != nullptr ? "a table action" : "NO TABLE ACTION");
            }
            g_campPlay.activeObj = obj;
        }
        else if (g_campPlay.activeSet >= 0 && g_campPlay.setCompletedLogged != g_campPlay.activeSet)
        {
            g_campPlay.setCompletedLogged = g_campPlay.activeSet;
            checkpointf("CAMPPLAY the container has no open objective set after %d", g_campPlay.activeSet);
        }
    }
    const int set = g_campPlay.activeSet;
    if (set < 0) return;
    const CampPlayRule* rule = nullptr;
    for (size_t i = 0; i < g_campPlay.ruleCount; ++i) if (g_campPlay.rules[i].obj == set) rule = &g_campPlay.rules[i];
    if (rule == nullptr) return;
    if (set == CampPlayHoldSet()) return;
    if (g_campPlay.mode == 2 && g_campPlay.failKind == 5 && set >= 5) return;
    const std::string W = (rule->arg3 != nullptr) ? rule->arg3 : "";
    g_campPlay.stepT += deltaSec;
    const float t = g_campPlay.stepT;
    if (CampPlayRealToken() && CampPlayEngageTick(soldier, pad, deltaSec, placed)) return;

    switch (rule->kind)
    {
    case CPLAY_REGION:
    {
        if (g_campPlay.step > 0) break;
        const int ri = CampPlayRegionIndex(rule->arg);
        if (ri < 0) { checkpointf("CAMPPLAY set %d: region \"%s\" not in the level", set, rule->arg); g_campPlay.step = 9; break; }
        CampPlayPut(soldier, g_scriptRegions[(size_t)ri].pos, "the region");
        g_campPlay.step = 1; ++g_campPlay.actions;
        checkpointf("CAMPPLAY set %d REGION \"%s\": the player is inside it (the region scan fires OnEnterRegion)", set, rule->arg);
        break;
    }
    case CPLAY_KILL_CLASS_AI:
    {
        if (t < 0.5f * (float)(g_campPlay.step + 1)) break;
        int first = -1;
        const int n = CampPlayTeamUnits(CampPlayEnemyTeam(), rule->arg != nullptr ? rule->arg : "", &first);
        if (n <= 0) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d: no live \"%s\" left (the objective's own count should be met)", set, rule->arg); g_campPlay.step = (g_campPlay.step < 40) ? 40 : g_campPlay.step; break; }
        if (first >= 0 && CampPlayRealToken()) { CampPlayRealBeginAi(first, W); break; }
        if (first >= 0 && CampPlayKillAi((size_t)first, W.c_str()))
        {
            ++g_campPlay.step; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d KILL AI \"%s\" (%d of %s)", set, rule->arg, g_campPlay.step, rule->arg2 != nullptr ? rule->arg2 : "?");
        }
        break;
    }
    case CPLAY_KILL_CLASS_VEH:
    {
        if (t < 0.6f * (float)(g_campPlay.step + 1)) break;
        int first = -1;
        const int n = CampPlayVehicleOfClass(rule->arg != nullptr ? rule->arg : "", &first);
        if (n <= 0) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d: no live vehicle \"%s\" left", set, rule->arg); g_campPlay.step = 40; break; }
        if (first >= 0 && CampPlayRealToken()) { CampPlayRealBeginVehicle(first, W); break; }
        if (first >= 0 && CampPlayKillVehicle((size_t)first, W.c_str()))
        {
            ++g_campPlay.step; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d KILL VEHICLE \"%s\" (%d of %s)", set, rule->arg, g_campPlay.step, rule->arg2 != nullptr ? rule->arg2 : "?");
        }
        break;
    }
    case CPLAY_KILL_NAME:
    {
        if (t < 0.6f * (float)(g_campPlay.step + 1)) break;
        std::string list = rule->arg != nullptr ? rule->arg : "";
        bool any = false;
        const int which = g_campPlay.step;
        std::string wanted;
        {
            size_t at = 0; int idx = 0; int n = 0;
            while (at <= list.size())
            {
                const size_t comma = list.find(',', at);
                if (comma != std::string::npos) ++n;
                if (comma == std::string::npos) { ++n; break; }
                at = comma + 1;
            }
            if (which >= n) { g_campPlay.step = 40; break; }
        }
        {
            size_t at = 0; int idx = 0;
            while (at <= list.size())
            {
                const size_t comma = list.find(',', at);
                std::string one = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                if (idx == which)
                {
                    wanted = one;
                    if (CampPlayKillName(one, W.c_str())) { any = true; checkpointf("CAMPPLAY set %d KILL \"%s\" (%s)", set, one.c_str(), W.c_str()); }
                    break;
                }
                ++idx;
                if (comma == std::string::npos) break;
                at = comma + 1;
            }
        }
        if (any) { ++g_campPlay.step; ++g_campPlay.actions; }
        else if (g_campPlay.step < 20)
        {
            checkpointf("CAMPPLAY set %d: \"%s\" (step %d, which %d, t %.1f) is not a live object of any kind the port has", set, wanted.empty() ? list.c_str() : wanted.c_str(), g_campPlay.step, which, t);
            int shown = 0;
            for (size_t vi = 0; vi < g_vehicles.size() && shown < 4; ++vi)
            {
                const VehicleState& v = g_vehicles[vi];
                const char* spName = (v.spawn >= 0 && (size_t)v.spawn < g_vehicleSpawns.size()) ? g_vehicleSpawns[(size_t)v.spawn].name.c_str() : "";
                const char* piName = (v.placedIndex < placed.size()) ? placed[v.placedIndex].instName.c_str() : "";
                if (wanted.empty() || (strcasecmp(spName, wanted.c_str()) != 0 && strcasecmp(piName, wanted.c_str()) != 0)) continue;
                checkpointf("CAMPPLAY set %d: vehicle #%u \"%s\" cls \"%s\" spawn \"%s\" placed \"%s\" alive %d hp %.0f",
                            set, (unsigned)vi, wanted.c_str(), v.cls.c_str(), spName, piName, (int)v.alive, v.hitPoints);
                ++shown;
            }
        }
        break;
    }
    case CPLAY_KILL_TEAM_AI:
    {
        if (t < 0.5f * (float)(g_campPlay.step + 1)) break;
        int first = -1;
        if (CampPlayTeamUnits(CampPlayEnemyTeam(), std::string(), &first) <= 0) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d: no live enemy soldier left", set); break; }
        if (first >= 0 && CampPlayRealToken()) { CampPlayRealBeginAi(first, W); break; }
        if (first >= 0 && CampPlayKillAi((size_t)first, W.c_str()))
        {
            ++g_campPlay.step; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d KILL enemy unit with \"%s\" (%d of %s)", set, W.c_str(), g_campPlay.step, rule->arg2 != nullptr ? rule->arg2 : "?");
        }
        break;
    }
    case CPLAY_CAPTURE:
    {
        CommandPostState* cp = FindCommandPostByName(rule->arg);
        if (cp == nullptr) { checkpointf("CAMPPLAY set %d: post \"%s\" not found", set, rule->arg); g_campPlay.step = 9; break; }
        if (rule->arg2 != nullptr && g_campPlay.step == 0)
        {
            const int ri = CampPlayRegionIndex(rule->arg2);
            if (ri >= 0) { CampPlayPut(soldier, g_scriptRegions[(size_t)ri].pos, "the arming region"); }
            else checkpointf("CAMPPLAY set %d: arming region \"%s\" not found", set, rule->arg2);
            g_campPlay.step = 1; g_campPlay.stepT = 0.0f;
            break;
        }
        if (rule->arg2 != nullptr && g_campPlay.step == 1 && t < 1.5f) break;
        if (!cp->hasCaptureRegion) { if (g_campPlay.step < 20) checkpointf("CAMPPLAY set %d: post \"%s\" has no capture region", set, rule->arg); break; }
        if (cp->team == CampPlayPlayerTeam()) break;
        soldier.position = CampPlayCpStandPoint(*cp);
        ResetSoldierTransientState(soldier);
        g_campPlay.step = 2;
        static float s_capKill = 0.0f;
        s_capKill += deltaSec;
        if (cp->captureTeam != CampPlayPlayerTeam() && s_capKill >= 4.0f)
        {
            s_capKill = 0.0f;
            int killed = 0;
            for (size_t i = 0; i < g_aiUnits.size() && killed < 2; ++i)
            {
                AIUnitState& au = g_aiUnits[i];
                if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                if (placed[au.placedIndex].team == soldier.team) continue;
                if (!PointInRegion(cp->captureRegionPos, cp->captureRegionRot, cp->captureRegionSize, cp->captureRegionType, placed[au.placedIndex].position)) continue;
                if (CampPlayKillAi(i, "rep_weap_inf_rifle")) { ++killed; ++g_campPlay.actions; }
            }
            if (killed > 0) checkpointf("CAMPPLAY set %d CAPTURE: cleared %d enemy unit(s) holding \"%s\" (majority was team %d)", set, killed, cp->name.c_str(), cp->captureTeam);
        }
        static float s_capLog = -100.0f;
        if (t - s_capLog >= 5.0f) { s_capLog = t; checkpointf("CAMPPLAY set %d CAPTURE \"%s\": player in the region, owner %d timer %.1f/%.1f", set, cp->name.c_str(), cp->team, cp->captureTimer, cp->captureTime); }
        static float s_capTimer0 = -1.0f, s_capStall = 0.0f;
        if (cp->captureTimer <= s_capTimer0 + 0.01f && cp->captureTimer > 0.0f) s_capStall += deltaSec; else s_capStall = 0.0f;
        s_capTimer0 = cp->captureTimer;
        if (s_capStall >= 3.0f)
        {
            s_capStall = 0.0f;
            int killed = 0;
            for (size_t i = 0; i < g_aiUnits.size() && killed < 2; ++i)
            {
                AIUnitState& au = g_aiUnits[i];
                if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                if (placed[au.placedIndex].team == soldier.team) continue;
                if (!PointInRegion(cp->captureRegionPos, cp->captureRegionRot, cp->captureRegionSize, cp->captureRegionType, placed[au.placedIndex].position)) continue;
                if (CampPlayKillAi(i, "rep_weap_inf_rifle")) { ++killed; ++g_campPlay.actions; }
            }
            if (killed > 0) checkpointf("CAMPPLAY set %d CAPTURE: cleared %d enemy unit(s) holding \"%s\"", set, killed, cp->name.c_str());
        }
        break;
    }
    case CPLAY_CLASS:
    {
        if (g_campPlay.step == 0)
        {
            if (t < 0.5f) break;
            {
                const std::string want = CampPlayLower(rule->arg);
                bool onRoster = false;
                if (soldier.team >= 0 && (size_t)soldier.team < g_teams.size())
                    for (const std::string& uc : g_teams[(size_t)soldier.team].unitClasses)
                        if (CampPlayLower(uc).find(want) != std::string::npos) { onRoster = true; break; }
                if (!onRoster && !CampRigOldToken())
                {
                    if (g_campPlay.step < 40 && t - g_campPlay.lastLog >= 2.0f)
                    { g_campPlay.lastLog = t;
                      checkpointf("CAMPPLAY set %d CLASS \"%s\": not on the team's roster yet (%u class(es)) - waiting for the script's AddUnitClass",
                                  set, rule->arg, (unsigned)(soldier.team >= 0 && (size_t)soldier.team < g_teams.size() ? g_teams[(size_t)soldier.team].unitClasses.size() : 0)); }
                    break;
                }
            }
            CommandPostState* best = nullptr;
            for (CommandPostState& cp : g_commandPosts)
                if (cp.team == soldier.team && cp.hasCaptureRegion) { best = &cp; break; }
            if (best == nullptr) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d CLASS \"%s\": no friendly post with a capture region", set, rule->arg); break; }
            const float dx = best->position.m_X - best->captureRegionPos.m_X, dz = best->position.m_Z - best->captureRegionPos.m_Z;
            soldier.position = best->captureRegionPos;
            if (dx * dx + dz * dz < 0.25f) soldier.position.m_X += 1.5f;
            const float fx = best->position.m_X - soldier.position.m_X, fz = best->position.m_Z - soldier.position.m_Z;
            soldier.yaw = atan2f(-fx, -fz); soldier.pitch = 0.0f;
            ResetSoldierTransientState(soldier);
            g_autoTriPress = true; g_campPlay.step = 1; g_campPlay.stepT = 0.0f; ++g_campPlay.uiTries;
            checkpointf("CAMPPLAY set %d CLASS \"%s\": Use pressed at post \"%s\" (class now \"%s\")", set, rule->arg, best->name.c_str(), g_playerLoadoutClass.c_str());
            break;
        }
        if (g_campPlay.step == 1)
        {
            bool onUnit = false;
            if (!g_uiStack.empty() && g_uiStack.back().id == UI_SCREEN_UNIT)
            {
                onUnit = true;
                for (size_t ri = 0; ri < g_uiUnitRoster.size(); ++ri)
                    if (CampPlayLower(g_uiUnitRoster[ri]).find(rule->arg) != std::string::npos) { g_uiStack.back().cursor = (int)ri; break; }
            }
            {
                static float s_dbg = 0.0f; s_dbg += deltaSec;
                if (s_dbg >= 5.0f) { s_dbg = 0.0f;
                    checkpointf("CAMPPLAY set %d CLASS probe: ui stack %u, top id %d, roster %u, cursor %d, class \"%s\"",
                                set, (unsigned)g_uiStack.size(), g_uiStack.empty() ? -1 : g_uiStack.back().id,
                                (unsigned)g_uiUnitRoster.size(), g_uiStack.empty() ? -1 : g_uiStack.back().cursor, g_playerLoadoutClass.c_str()); }
            }
            if (CampPlayLower(g_playerLoadoutClass).find(rule->arg) != std::string::npos)
            {
                g_campPlay.step = 2; ++g_campPlay.actions;
                checkpointf("CAMPPLAY set %d CLASS reached: the player is \"%s\"", set, g_playerLoadoutClass.c_str());
            }
            else if (t > 8.0f && g_campPlay.uiTries < 4)
            {
                g_campPlay.step = 0; g_campPlay.stepT = 0.0f;
                checkpointf("CAMPPLAY set %d CLASS: no unit screen after 8 s (ui %d) - pressing Use again", set, (int)onUnit);
            }
            else if (t > 30.0f)
            {
                g_campPlay.step = 9;
                checkpointf("CAMPPLAY set %d CLASS FAIL: \"%s\" not reachable in the roster after %d Use press(es)", set, rule->arg, g_campPlay.uiTries);
            }
            break;
        }
        break;
    }
    case CPLAY_REPAIR:
    {
        if (t < 0.6f * (float)(g_campPlay.step + 1)) break;
        std::string list = rule->arg != nullptr ? rule->arg : "";
        size_t at = 0; int idx = 0; bool any = false;
        const int which = g_campPlay.step;
        while (at <= list.size())
        {
            const size_t comma = list.find(',', at);
            std::string one = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            if (idx == which)
            {
                for (size_t si = 0; si < g_stations.size(); ++si)
                {
                    PowerupStationState& st = g_stations[si];
                    if (strcasecmp(st.name.c_str(), one.c_str()) != 0) continue;
                    if (st.alive && st.hitPoints >= st.maxHealth) { checkpointf("CAMPPLAY set %d REPAIR \"%s\": already whole (%.0f/%.0f)", set, one.c_str(), st.hitPoints, st.maxHealth); any = true; }
                    else
                    {
                        const bool worked = RepairStation(si, st.maxHealth + 1.0f, st.maxHealth + 1.0f, placed);
                        checkpointf("CAMPPLAY set %d REPAIR \"%s\": the cutter's RepairStation -> %s (%.0f/%.0f)", set, one.c_str(),
                                    worked ? "worked" : "no change", st.alive ? st.hitPoints : st.rebuild, st.maxHealth);
                        any = worked;
                    }
                    soldier.position = Vector3(st.position.m_X + 1.2f, st.position.m_Y + 0.1f, st.position.m_Z);
                    ResetSoldierTransientState(soldier);
                    break;
                }
                if (!any) checkpointf("CAMPPLAY set %d REPAIR: \"%s\" is not a registered droid station", set, one.c_str());
                break;
            }
            ++idx;
            if (comma == std::string::npos) break;
            at = comma + 1;
        }
        if (any || idx < 0) { ++g_campPlay.step; ++g_campPlay.actions; }
        else ++g_campPlay.step;
        break;
    }
    case CPLAY_VEHICLE:
    {
        if (g_playerVehicle >= 0)
        {
            if (g_campPlay.step < 2) { g_campPlay.step = 2; ++g_campPlay.actions; checkpointf("CAMPPLAY set %d VEHICLE: the player is in vehicle #%d", set, g_playerVehicle); }
            break;
        }
        if (t < 0.5f * (float)(g_campPlay.step + 1)) break;
        int best = -1;
        for (size_t vi = 0; vi < g_vehicles.size() && best < 0; ++vi)
        {
            const VehicleState& v = g_vehicles[vi];
            if (!v.alive || v.placedIndex >= placed.size()) continue;
            const std::string& nm = placed[v.placedIndex].instName;
            if (strcasecmp(nm.c_str(), rule->arg) != 0) continue;
            best = (int)vi;
        }
        if (best < 0) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d VEHICLE: no live vehicle named \"%s\"", set, rule->arg); break; }
        if (g_campPlay.step == 0)
        {
            const VehicleState& v = g_vehicles[(size_t)best];
            const Vector3 at = placed[v.placedIndex].position;
            soldier.position = Vector3(at.m_X, at.m_Y + 1.0f, at.m_Z);
            soldier.yaw = atan2f(-(at.m_X - soldier.position.m_X), -(at.m_Z - soldier.position.m_Z));
            ResetSoldierTransientState(soldier);
            g_campPlay.step = 1; g_campPlay.stepT = 0.0f;
            checkpointf("CAMPPLAY set %d VEHICLE \"%s\" (#%d %s) at (%.1f,%.1f,%.1f): standing at the hull", set, rule->arg, best, v.cls.c_str(), at.m_X, at.m_Y, at.m_Z);
            break;
        }
        g_autoTriPress = true;
        if (g_campPlay.step == 1 && t > 6.0f) { g_campPlay.step = 0; checkpointf("CAMPPLAY set %d VEHICLE: Use did not board \"%s\" - retrying from the hull", set, rule->arg); }
        break;
    }
    case CPLAY_FLAG:
    {
        CtfFlagState* flag = nullptr;
        for (CtfFlagState& f : g_ctfFlags) if (strcasecmp(f.name.c_str(), rule->arg) == 0) { flag = &f; break; }
        if (flag == nullptr) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d FLAG: \"%s\" does not exist yet", set, rule->arg); break; }
        if (flag->carrier != nullptr && flag->carrier != g_playerSoldierForScripts)
        {
            const size_t ci = (size_t)(uintptr_t)flag->carrier;
            if (ci > 0 && ci - 1 < g_aiUnits.size())
            {
                const int team = g_aiUnits[ci - 1].homeTeam;
                if (CampPlayKillAi(ci - 1, "player fire"))
                {
                    ++g_campPlay.actions;
                    checkpointf("CAMPPLAY set %d FLAG \"%s\": killed its AI carrier (team %d) - the flag drops and the player takes it", set, rule->arg, team);
                }
            }
            else if (g_campPlay.step < 20) checkpointf("CAMPPLAY set %d FLAG \"%s\": carried by a character the rig cannot name", set, rule->arg);
            break;
        }
        if (flag->freePos.m_Y < -10000.0f)
        {
            if (g_campPlay.flagSeen) break;
            if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d FLAG FAIL: \"%s\" sits at (%.0f,%.0f,%.0f) - outside the world",
                                                  set, rule->arg, flag->freePos.m_X, flag->freePos.m_Y, flag->freePos.m_Z);
            g_campPlay.step = 40;
            break;
        }
        g_campPlay.flagSeen = true;
        if (flag->carrier == nullptr)
        {
            g_campPlay.flagStep = 0;
            if (t < 0.5f * (float)(g_campPlay.step + 1)) break;
            if (flag->allowAiPickup)
            {
                flag->allowAiPickup = false;
                checkpointf("CAMPPLAY set %d FLAG \"%s\": AI pickup held off (the script's own OnDrop sets AllowAIPickUp 0)", set, rule->arg);
            }
            const Vector3 fc = CtfFlagSphereCentre(*flag);
            soldier.position = Vector3(fc.m_X + 0.3f, fc.m_Y, fc.m_Z);
            ResetSoldierTransientState(soldier);
            ++g_campPlay.step;
            checkpointf("CAMPPLAY set %d FLAG \"%s\": player at the item (%.1f,%.1f,%.1f)", set, rule->arg, fc.m_X, fc.m_Y, fc.m_Z);
            break;
        }
        if (flag->carrier == g_playerSoldierForScripts)
        {
            const int ri = CampPlayRegionIndex(rule->arg2);
            if (ri < 0) { checkpointf("CAMPPLAY set %d FLAG: capture region \"%s\" not found", set, rule->arg2); g_campPlay.step = 40; break; }
            const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
            if (g_campPlay.flagStep == 0)
            {
                g_campPlay.flagStep = 1;
                const float ox = rg.pos.m_X + rg.size.m_X + 3.0f;
                const float oz = rg.pos.m_Z;
                const float oy = CampPlayFloorY(ox, oz, soldier.position.m_Y + 0.5f);
                soldier.position = Vector3(ox, oy + 0.1f, oz);
                ResetSoldierTransientState(soldier);
                g_campPlay.stepT = 0.0f;
                checkpointf("CAMPPLAY set %d FLAG: picked \"%s\" up - the PLAYER is the carrier, stepping out of \"%s\" to walk in (%.1f,%.1f,%.1f)", set, rule->arg, rule->arg2, ox, oy + 0.1f, oz);
                break;
            }
            if (g_campPlay.flagStep == 1 && t >= 1.0f)
            {
                g_campPlay.flagStep = 2; g_campPlay.stepT = 0.0f;
                checkpointf("CAMPPLAY set %d FLAG: the carrier walks into \"%s\"", set, rule->arg2);
            }
            if (g_campPlay.flagStep == 1) break;
            {
                const float iy = CampPlayRegionFloorY(rg);
                const Vector3 before = soldier.position;
                soldier.position = Vector3(rg.pos.m_X, iy + 0.1f, rg.pos.m_Z);
                if (t - g_campPlay.lastLog >= 4.0f) { g_campPlay.lastLog = t;
                    checkpointf("CAMPPLAY set %d FLAG: carrier in \"%s\" at (%.1f,%.1f,%.1f) inside %d (region y %.1f..%.1f); the game's own position last frame (%.1f,%.1f,%.1f) inside %d; floors: top-scan %.1f, centre-scan %.1f",
                        set, rule->arg2, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                        (int)PointInRegion(rg.pos, rg.rot, rg.size, rg.type, soldier.position), rg.pos.m_Y - rg.size.m_Y, rg.pos.m_Y + rg.size.m_Y,
                        before.m_X, before.m_Y, before.m_Z, (int)PointInRegion(rg.pos, rg.rot, rg.size, rg.type, before),
                        CampPlayRegionFloorY(rg), CampPlayFloorY(rg.pos.m_X, rg.pos.m_Z, rg.pos.m_Y + 0.5f)); }
            }
            ResetSoldierTransientState(soldier);
            ++g_campPlay.actions;
        }
        break;
    }
    case CPLAY_KILL_CLASS_ANY:
    {
        if (t < 0.5f * (float)(g_campPlay.step + 1)) break;
        int first = -1, n = 0;
        for (size_t i = 0; i < g_aiUnits.size(); ++i)
        {
            const AIUnitState& au = g_aiUnits[i];
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
            if (au.vehicle >= 0) continue;
            if (strcasecmp(placed[au.placedIndex].unitClass.c_str(), rule->arg != nullptr ? rule->arg : "") != 0) continue;
            if (first < 0) first = (int)i;
            ++n;
        }
        if (n <= 0)
        {
            if (t >= 60.0f)
            {
                if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d: no live \"%s\" on any team after %.0f s (the objective's own count should be met)", set, rule->arg, t);
                g_campPlay.step = 40;
            }
            else if (t - g_campPlay.lastLog >= 5.0f)
            {
                g_campPlay.lastLog = t;
                checkpointf("CAMPPLAY set %d: waiting for the Ambush wave (\"%s\" not alive yet, %.0f s in, %d killed)", set, rule->arg, t, g_campPlay.actions);
            }
            break;
        }
        if (first >= 0 && CampPlayKillAi((size_t)first, W.c_str()))
        {
            ++g_campPlay.step; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d KILL AI \"%s\" any team (%d of %s)", set, rule->arg, g_campPlay.step, rule->arg2 != nullptr ? rule->arg2 : "?");
        }
        break;
    }
    case CPLAY_KILL_TEAMS:
    {
        if (!g_campPlay.killTeamsParsed)
        {
            g_campPlay.killTeamsParsed = true;
            std::string list = rule->arg != nullptr ? rule->arg : "";
            size_t at = 0;
            while (at < list.size())
            {
                const size_t comma = list.find(',', at);
                const std::string one = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
                const size_t colon = one.find(':');
                if (colon != std::string::npos)
                {
                    const int tm = atoi(one.c_str());
                    const int n = atoi(one.c_str() + colon + 1);
                    if (tm >= 0 && tm < 8 && n > 0) g_campPlay.killTeamsLeft[tm] = n;
                }
                if (comma == std::string::npos) break;
                at = comma + 1;
            }
            checkpointf("CAMPPLAY set %d KILL TEAMS \"%s\": %d team(s) with a count", set, list.c_str(),
                        (g_campPlay.killTeamsLeft[3] > 0) + (g_campPlay.killTeamsLeft[4] > 0) + (g_campPlay.killTeamsLeft[5] > 0) + (g_campPlay.killTeamsLeft[6] > 0));
        }
        if (t < 0.5f * (float)(g_campPlay.step + 1)) break;
        {
            bool any = false;
            for (int tm = 0; tm < 8 && !any; ++tm)
            {
                if (g_campPlay.killTeamsLeft[tm] <= 0) continue;
                if (!CampPlayKillOneOfTeam(tm, W.c_str())) continue;
                --g_campPlay.killTeamsLeft[tm];
                ++g_campPlay.step; ++g_campPlay.actions;
                any = true;
                checkpointf("CAMPPLAY set %d KILL team %d unit (%d left on that team, %d kill(s) made)", set, tm,
                            g_campPlay.killTeamsLeft[tm], g_campPlay.actions);
            }
            if (!any && t - g_campPlay.lastLog >= 5.0f)
            {
                g_campPlay.lastLog = t;
                checkpointf("CAMPPLAY set %d KILL TEAMS: waiting for the next wave (no live unit of a listed team yet, %.0f s in)", set, t);
            }
        }
        break;
    }
    case CPLAY_CAPTURE_LIST:
    {
        std::string list = rule->arg != nullptr ? rule->arg : "";
        std::string one; int idx = 0;
        { size_t at = 0; while (at <= list.size()) { const size_t comma = list.find(',', at);
            const std::string piece = list.substr(at, comma == std::string::npos ? std::string::npos : comma - at);
            if (idx == g_campPlay.step) { one = piece; break; }
            ++idx; if (comma == std::string::npos) break; at = comma + 1; } }
        if (one.empty()) break;
        CommandPostState* cp = FindCommandPostByName(one.c_str());
        if (cp == nullptr) { checkpointf("CAMPPLAY set %d: post \"%s\" not found", set, one.c_str()); g_campPlay.step = 40; break; }
        if (!cp->hasCaptureRegion) { if (g_campPlay.step < 20) checkpointf("CAMPPLAY set %d: post \"%s\" has no capture region", set, one.c_str()); break; }
        if (cp->team == CampPlayPlayerTeam())
        {
            ++g_campPlay.step; g_campPlay.stepT = 0.0f;
            checkpointf("CAMPPLAY set %d CAPTURE \"%s\" is team %d (that post is done)", set, cp->name.c_str(), cp->team);
            break;
        }
        soldier.position = CampPlayCpStandPoint(*cp);
        ResetSoldierTransientState(soldier);
        static float s_listKill = 0.0f;
        s_listKill += deltaSec;
        if (cp->captureTeam != CampPlayPlayerTeam() && s_listKill >= 4.0f)
        {
            s_listKill = 0.0f;
            int killed = 0;
            for (size_t i = 0; i < g_aiUnits.size() && killed < 2; ++i)
            {
                AIUnitState& au = g_aiUnits[i];
                if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                if (placed[au.placedIndex].team == soldier.team) continue;
                if (!PointInRegion(cp->captureRegionPos, cp->captureRegionRot, cp->captureRegionSize, cp->captureRegionType, placed[au.placedIndex].position)) continue;
                if (CampPlayKillAi(i, "rep_weap_inf_rifle")) { ++killed; ++g_campPlay.actions; }
            }
            if (killed > 0) checkpointf("CAMPPLAY set %d CAPTURE: cleared %d enemy unit(s) holding \"%s\" (majority was team %d)", set, killed, cp->name.c_str(), cp->captureTeam);
        }
        static float s_listLog = -100.0f;
        if (t - s_listLog >= 5.0f) { s_listLog = t; checkpointf("CAMPPLAY set %d CAPTURE \"%s\": player in the region, owner %d timer %.1f/%.1f (%d of the list)", set, cp->name.c_str(), cp->team, cp->captureTimer, cp->captureTime, g_campPlay.step + 1); }
        static float s_listTimer0 = -1.0f, s_listStall = 0.0f;
        if (cp->captureTimer <= s_listTimer0 + 0.01f && cp->captureTimer > 0.0f) s_listStall += deltaSec; else s_listStall = 0.0f;
        s_listTimer0 = cp->captureTimer;
        if (s_listStall >= 3.0f)
        {
            s_listStall = 0.0f;
            int killed = 0;
            for (size_t i = 0; i < g_aiUnits.size() && killed < 2; ++i)
            {
                AIUnitState& au = g_aiUnits[i];
                if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                if (placed[au.placedIndex].team == soldier.team) continue;
                if (!PointInRegion(cp->captureRegionPos, cp->captureRegionRot, cp->captureRegionSize, cp->captureRegionType, placed[au.placedIndex].position)) continue;
                if (CampPlayKillAi(i, "rep_weap_inf_rifle")) { ++killed; ++g_campPlay.actions; }
            }
            if (killed > 0) checkpointf("CAMPPLAY set %d CAPTURE: cleared %d enemy unit(s) holding \"%s\"", set, killed, cp->name.c_str());
        }
        break;
    }
    case CPLAY_HOLD_CP:
    {
        CommandPostState* cp = FindCommandPostByName(rule->arg);
        if (cp == nullptr) { checkpointf("CAMPPLAY set %d: post \"%s\" not found", set, rule->arg); g_campPlay.step = 9; break; }
        if (!cp->hasCaptureRegion) { if (g_campPlay.step < 20) checkpointf("CAMPPLAY set %d: post \"%s\" has no capture region", set, rule->arg); break; }
        soldier.position = CampPlayCpStandPoint(*cp);
        ResetSoldierTransientState(soldier);
        {
            static float s_holdTop = 0.0f;
            s_holdTop += deltaSec;
            if (s_holdTop >= 0.4f) { s_holdTop = 0.0f; if (soldier.health < PlayerMaxHealthFor(soldier.isDroideka)) RestorePlayerHealth(soldier); }
        }
        static float s_holdKill = 0.0f;
        s_holdKill += deltaSec;
        if (s_holdKill >= 1.0f)
        {
            s_holdKill = 0.0f;
            int killed = 0;
            for (size_t i = 0; i < g_aiUnits.size() && killed < 3; ++i)
            {
                AIUnitState& au = g_aiUnits[i];
                if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                if (placed[au.placedIndex].team == soldier.team) continue;
                if (!PointInRegion(cp->captureRegionPos, cp->captureRegionRot, cp->captureRegionSize, cp->captureRegionType, placed[au.placedIndex].position)) continue;
                if (CampPlayKillAi(i, "rep_weap_inf_rifle")) { ++killed; ++g_campPlay.actions; }
            }
            if (killed > 0) checkpointf("CAMPPLAY set %d DEFEND \"%s\": cleared %d attacker(s) in the region", set, cp->name.c_str(), killed);
        }
        static float s_holdLog = -100.0f;
        if (t - s_holdLog >= 5.0f) { s_holdLog = t; checkpointf("CAMPPLAY set %d DEFEND \"%s\": player at (%.1f,%.1f,%.1f) inside %d, owner %d captureTeam %d count %d disputed %d timer %.1f/%.1f", set, cp->name.c_str(),
            soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
            (int)PointInRegion(cp->captureRegionPos, cp->captureRegionRot, cp->captureRegionSize, cp->captureRegionType, soldier.position),
            cp->team, cp->captureTeam, cp->captureCount, cp->captureDisputed, cp->captureTimer, cp->captureTime); }
        break;
    }
    case CPLAY_HOLD:
    {
        if (g_campPlay.step == 0)
        {
            g_campPlay.step = 1; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d HOLD: the player takes no action - the objective's own clock is the completion", set);
        }
        break;
    }
    case CPLAY_RIDE_REGION:
    {
        const int ri = CampPlayRegionIndex(rule->arg2);
        if (ri < 0) { checkpointf("CAMPPLAY set %d RIDE: region \"%s\" not found", set, rule->arg2); g_campPlay.step = 9; break; }
        const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
        if (g_campPlay.step == 0 || g_campPlay.step == 10)
        {
            int best = -1;
            for (size_t vi = 0; vi < g_vehicles.size() && best < 0; ++vi)
            {
                const VehicleState& v = g_vehicles[vi];
                if (!v.alive || v.placedIndex >= placed.size()) continue;
                if (strcasecmp(placed[v.placedIndex].instName.c_str(), rule->arg) != 0) continue;
                best = (int)vi;
            }
            if (best < 0) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d RIDE: no live vehicle named \"%s\"", set, rule->arg); break; }
            if (g_campPlay.step == 0)
            {
                const VehicleState& v = g_vehicles[(size_t)best];
                const Vector3 at = placed[v.placedIndex].position;
                soldier.position = Vector3(at.m_X, at.m_Y + 1.0f, at.m_Z);
                soldier.yaw = atan2f(-(at.m_X - soldier.position.m_X), -(at.m_Z - soldier.position.m_Z));
                ResetSoldierTransientState(soldier);
                g_autoTriPress = true;
                g_campPlay.step = 10; g_campPlay.stepT = 0.0f;
                checkpointf("CAMPPLAY set %d RIDE: at the hull of #%d \"%s\" (%s), pressing Use", set, best, rule->arg, v.cls.c_str());
                break;
            }
            if (g_playerVehicle >= 0)
            {
                g_campPlay.step = 1; g_campPlay.stepT = 0.0f;
                checkpointf("CAMPPLAY set %d RIDE: the real Use press boarded #%d \"%s\"", set, g_playerVehicle, g_vehicles[(size_t)g_playerVehicle].cls.c_str());
                break;
            }
            if (t > 6.0f) { g_campPlay.step = 0; g_campPlay.stepT = 0.0f; checkpointf("CAMPPLAY set %d RIDE: Use did not board \"%s\" - retrying from the hull", set, rule->arg); }
            break;
        }
        if (g_campPlay.step == 1)
        {
            if (g_playerVehicle < 0) { g_campPlay.step = 0; break; }
            VehicleState& v = g_vehicles[(size_t)g_playerVehicle];
            if (v.placedIndex >= placed.size()) { g_campPlay.step = 0; break; }
            placed[v.placedIndex].position = Vector3(rg.pos.m_X, rg.pos.m_Y + 2.0f, rg.pos.m_Z);
            soldier.position = placed[v.placedIndex].position;
            if (t >= 2.0f)
            {
                g_campPlay.step = 2; g_campPlay.stepT = 0.0f; ++g_campPlay.actions;
                checkpointf("CAMPPLAY set %d RIDE: the shuttle is inside \"%s\" with the player aboard (playerVehicle %d, player name \"%s\")", set, rule->arg2,
                            g_playerVehicle, (g_playerVehicle >= 0 && g_vehicles[(size_t)g_playerVehicle].placedIndex < placed.size())
                                ? placed[g_vehicles[(size_t)g_playerVehicle].placedIndex].instName.c_str() : "");
            }
            break;
        }
        if (g_campPlay.step == 2)
        {
            g_playerVehicle = -1; g_playerSeat = 0;
            soldier.position = Vector3(rg.pos.m_X + rg.size.m_X + 3.0f, rg.pos.m_Y + 0.1f, rg.pos.m_Z);
            ResetSoldierTransientState(soldier);
            g_campPlay.step = 3; g_campPlay.stepT = 0.0f;
            checkpointf("CAMPPLAY set %d RIDE: the player stepped out of the shuttle, %s \"%s\"", set,
                        (g_playerVehicle >= 0) ? "inside" : "outside", rule->arg2);
            break;
        }
        if (g_campPlay.step == 3 && t >= 1.0f)
        {
            soldier.position = Vector3(rg.pos.m_X, rg.pos.m_Y + 0.1f, rg.pos.m_Z);
            ResetSoldierTransientState(soldier);
            g_campPlay.step = 4; g_campPlay.stepT = 0.0f; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d RIDE: the player entered \"%s\" on foot (inside now %d, player alive-for-AI %d)", set, rule->arg2,
                        (int)PointInRegion(rg.pos, rg.rot, rg.size, rg.type, soldier.position), (int)g_playerAliveForAI);
        }
        break;
    }
    case CPLAY_LAND:
    {
        const int ri = CampPlayRegionIndex(rule->arg);
        if (ri < 0) { checkpointf("CAMPPLAY set %d LAND: region \"%s\" not found", set, rule->arg); g_campPlay.step = 9; break; }
        const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
        if (g_playerVehicle < 0 && g_campPlay.landVeh < 0)
        {
            if (t < 1.0f) break;
            int best = -1;
            for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
            {
                const VehicleState& v = g_vehicles[vi];
                auto dit = g_vehicleClassDefs.find(v.cls);
                if (!v.alive || dit == g_vehicleClassDefs.end() || !dit->second.IsFlyer()) continue;
                if (v.placedIndex >= placed.size()) continue;
                if (rule->arg2 != nullptr)
                {
                    if (!CampPlayNameInList(rule->arg2, v.cls) &&
                        strcasecmp(placed[v.placedIndex].instName.c_str(), rule->arg2) != 0) continue;
                }
                else if (v.team != soldier.team) continue;
                best = (int)vi; break;
            }
            if (best < 0) { if (g_campPlay.step < 40) checkpointf("CAMPPLAY set %d LAND: no friendly flyer to seat the player in", set); break; }
            VehicleState& fv = g_vehicles[(size_t)best];
            if (fv.pilot >= 0 && (size_t)fv.pilot < g_aiUnits.size())
            {
                AIUnitState& oau = g_aiUnits[(size_t)fv.pilot];
                oau.vehicle = -1; oau.vehicleThinkSec = 15.0f; oau.vehPath.clear();
                if (oau.placedIndex < placed.size()) placed[oau.placedIndex].inVehicle = false;
            }
            fv.pilot = -2; fv.awake = true; fv.flying = true; fv.team = soldier.team;
            g_playerVehicle = best; g_playerSeat = 0; g_campPlay.landVeh = best;
            checkpointf("CAMPPLAY set %d LAND: seated in #%d \"%s\"", set, best, fv.cls.c_str());
            g_campPlay.step = 1; g_campPlay.stepT = 0.0f;
            break;
        }
        if (g_playerVehicle < 0) { checkpointf("CAMPPLAY set %d LAND: the player left the flyer before it set down", set); g_campPlay.step = 0; g_campPlay.landVeh = -1; break; }
        VehicleState& fv = g_vehicles[(size_t)g_playerVehicle];
        if (g_campPlay.step == 1 && t >= 1.0f)
        {
            PlacedInstance& pi = placed[fv.placedIndex];
            pi.position = Vector3(rg.pos.m_X, rg.pos.m_Y + 4.0f, rg.pos.m_Z);
            fv.flyState = 3; fv.flyFrac = 1.0f; fv.flying = true; fv.flyBasisOk = true;
            fv.flyF = Vector3(0, 0, -1); fv.flyU = Vector3(0, 1, 0); fv.flyR = Vector3(1, 0, 0);
            fv.flyVel = Vector3(0, 0, 0); fv.flyW = Vector3(0, 0, 0); fv.flyCmdSpeed = 0.0f;
            fv.flyTiltP = fv.flyTiltR = 0.0f;
            pi.rotation = QuatFromRows(fv.flyR, fv.flyU, fv.flyF);
            soldier.position = pi.position;
            checkpointf("CAMPPLAY set %d LAND: hull placed inside \"%s\" (%.1f,%.1f,%.1f) in LANDING state", set, rule->arg,
                        pi.position.m_X, pi.position.m_Y, pi.position.m_Z);
            g_campPlay.step = 2; g_campPlay.stepT = 0.0f;
            break;
        }
        if (g_campPlay.step == 2 && fv.flyState == 0)
        {
            g_campPlay.step = 3; ++g_campPlay.actions;
            checkpointf("CAMPPLAY set %d LAND: touchdown inside \"%s\" - OnCharacterLandedFlyer fired", set, rule->arg);
        }
        break;
    }
    }
    (void)uniqueModels;
}
