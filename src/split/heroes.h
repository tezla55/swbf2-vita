
enum PointStat { PS_KILL_AI = 0, PS_KILL_HUMAN = 1, PS_SUICIDE = 3, PS_TEAMMATE = 4, PS_KILL_HERO = 20,
                 PS_CON_CAPTURE = 21, PS_CON_ASSIST = 22, PS_COUNT = 35 };
static int g_pointGain[PS_COUNT] = { 1, 2, 1, -1, -2, 3, 2, 1, 1, 1, 1, 1, 10, 1, 1, 1, 1, 1, 1, 1, 5,
                                     5, 2, 2, 2, 1, 1, 2, 10, 2, 2, -12, 10, 2, 2 };
static int g_playerPoints = 0, g_playerHeroPoints = 0;
static int UiUnlockCostOf(const std::string& cls)
{
    if (g_unlockOffDbg) return 0;
    auto it = g_classUnlockCost.find(cls);
    return (it != g_classUnlockCost.end()) ? it->second : 0;
}
static bool UiUnitClassLocked(const std::string& cls)
{
    const int cost = UiUnlockCostOf(cls);
    return cost > 0 && g_playerPoints < cost;
}
static int UiUnitClassLockedPointsLeft(const std::string& cls)
{
    const int cost = UiUnlockCostOf(cls);
    return (cost > g_playerPoints) ? cost - g_playerPoints : 0;
}
static int UiPlayerPoints() { return g_playerPoints; }
struct ScorePopup
{
    float t = 1e9f;
    int   dPoints = 0;
    int   dKills = 0;
    int   lastPoints = 0, lastKills = 0;
};
static ScorePopup g_scorePopup;
static bool g_scorePopupOldDbg = false;
static bool g_scorePopupSampleDbg = false;
static bool g_scoreTfDbg = false;
static int g_playerKills = 0, g_playerTeamKills = 0;
static int PlayerScoreTotal() { return g_playerPoints + g_playerHeroPoints; }
static int PlayerKillsTotal() { return g_playerKills - 2 * g_playerTeamKills; }
struct HeroTeamState
{
    bool unlocked = false;
    bool available = false;
    bool offered = false;
    bool playerDeclined = false;
    float offerSec = 0.0f;
    float sinceDeath = -1.0f;
};
static HeroTeamState g_heroTeam[8];
static const int   kHeroUnlockPoints = 10;
static const float kHeroOfferSec = 30.0f;
static const float kHeroRespawnSec = 90.0f;
static const float kHeroDrainPerSec = 10.0f;
static const float kHeroKillHealFrac = 0.10f;
static int g_heroKillHeals = 0;
static float g_heroKillHealHp = 0.0f;
static int g_playerHeroKillsSpawn = 0;
static bool g_heroProofDbg = false;
static bool g_heroServeOldDbg = false;
static float HeroKillHealFor(int killsBefore) { return killsBefore >= 30 ? 50.0f : killsBefore >= 15 ? 100.0f : 150.0f; }
static bool HeroHealOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "herohealold") ? 1 : 0; }
    return s == 1;
}
static bool UnitClassIsHero(const std::string& cls, int team)
{
    const std::string* h = HeroClassForTeam(team);
    return h != nullptr && *h == cls;
}

static int ScriptSetPlayerStatsPoints(lua_State* L)
{
    if (!lua_istable(L, 1)) return 0;
    int n = 0;
    for (int i = 0; i < PS_COUNT; ++i)
    {
        lua_rawgeti(L, 1, i + 1);
        if (lua_istable(L, -1))
        {
            lua_pushstring(L, "point_gain"); lua_gettable(L, -2);
            if (lua_isnumber(L, -1)) { g_pointGain[i] = (int)lua_tonumber(L, -1); ++n; }
            lua_pop(L, 1);
        }
        lua_pop(L, 1);
    }
    checkpointf("HEROES points: %d gains from points.lua (kill AI %d, human %d, hero %d, capture %d)", n,
        g_pointGain[PS_KILL_AI], g_pointGain[PS_KILL_HUMAN], g_pointGain[PS_KILL_HERO], g_pointGain[PS_CON_CAPTURE]);
    return 0;
}
static void LoadRealPointGains()
{
    static bool done = false;
    if (done) return;
    done = true;
    Level* src = nullptr;
    GetEntityClassAnyLevel(nullptr, "com_inf_default", src);
    const Script* script = g_commonItemsLvl ? g_commonItemsLvl->GetScript(String("points")) : nullptr;
    const uint8_t* data = nullptr; size_t size = 0;
    if (script == nullptr || !script->GetData(data, size) || data == nullptr || size == 0)
    { checkpoint("HEROES points: no \"points\" script in ingame.lvl - the built-in copy of its table stands"); return; }
    lua_State* L = lua_open();
    if (L == nullptr) return;
    lua_register(L, "ScriptCB_SetPlayerStatsPoints", ScriptSetPlayerStatsPoints);
    LuaBufferReaderState rs; rs.data = (const char*)data; rs.size = size; rs.done = false;
    if (lua_load(L, LuaBufferReader, &rs, "points") != 0 || lua_pcall(L, 0, 0, 0) != 0)
        checkpointf("HEROES points: the script failed (%s)", lua_isstring(L, -1) ? lua_tostring(L, -1) : "?");
    lua_close(L);
}

static bool g_killPtsOldDbg = false;
static const char* const kSpacePtsSrcName[SPTS_SRC_COUNT] = { "system", "vehicle", "infantry", "script", "other" };
static bool g_spacePtsDbg = false;
static int  g_spacePtsLedger[3][SPTS_SRC_COUNT] = {};
static unsigned g_spacePtsEvents[3] = {};
static int  g_spacePtsSrcOfStat(int stat)
{
    if (stat >= 5 && stat <= 13) return SPTS_VEHICLE;
    if (stat == PS_KILL_AI || stat == PS_KILL_HUMAN || stat == PS_KILL_HERO) return SPTS_INFANTRY;
    if (stat == 32) return SPTS_SYSTEM;
    return SPTS_OTHER;
}
void SpacePtsCredit(int team, int pts, int src, const char* who)
{
    if (team < 1 || team > 7 || pts == 0) return;
    TeamInfo& t = GetOrAddTeam(team);
    t.score += pts; g_teamScoreActive = true;
    if (team <= 2)
    {
        g_spacePtsLedger[team][(src >= 0 && src < SPTS_SRC_COUNT) ? src : SPTS_OTHER] += pts;
        ++g_spacePtsEvents[team];
    }
    FireTeamPointsChange(team, t.score);
    if (g_spacePtsDbg)
        checkpointf("SPACEPTS t=%.2f team %d %+d (%s: %s) -> %d | REP sys %d veh %d inf %d scr %d oth %d (%u) "
                    "| CIS sys %d veh %d inf %d scr %d oth %d (%u)",
                    g_aiClock, team, pts, kSpacePtsSrcName[(src >= 0 && src < SPTS_SRC_COUNT) ? src : SPTS_OTHER],
                    (who != nullptr && *who != 0) ? who : "-", t.score,
                    g_spacePtsLedger[1][SPTS_SYSTEM], g_spacePtsLedger[1][SPTS_VEHICLE], g_spacePtsLedger[1][SPTS_INFANTRY],
                    g_spacePtsLedger[1][SPTS_SCRIPT], g_spacePtsLedger[1][SPTS_OTHER], g_spacePtsEvents[1],
                    g_spacePtsLedger[2][SPTS_SYSTEM], g_spacePtsLedger[2][SPTS_VEHICLE], g_spacePtsLedger[2][SPTS_INFANTRY],
                    g_spacePtsLedger[2][SPTS_SCRIPT], g_spacePtsLedger[2][SPTS_OTHER], g_spacePtsEvents[2]);
}
void SpacePtsReport(const char* when)
{
    if (!g_spacePtsDbg) return;
    checkpointf("SPACEPTS ledger (%s) t=%.1f: REP %d = sys %d + veh %d + inf %d + scr %d + oth %d (%u credits) | "
                "CIS %d = sys %d + veh %d + inf %d + scr %d + oth %d (%u credits)",
                when, g_aiClock,
                GetOrAddTeam(1).score, g_spacePtsLedger[1][SPTS_SYSTEM], g_spacePtsLedger[1][SPTS_VEHICLE],
                g_spacePtsLedger[1][SPTS_INFANTRY], g_spacePtsLedger[1][SPTS_SCRIPT], g_spacePtsLedger[1][SPTS_OTHER], g_spacePtsEvents[1],
                GetOrAddTeam(2).score, g_spacePtsLedger[2][SPTS_SYSTEM], g_spacePtsLedger[2][SPTS_VEHICLE],
                g_spacePtsLedger[2][SPTS_INFANTRY], g_spacePtsLedger[2][SPTS_SCRIPT], g_spacePtsLedger[2][SPTS_OTHER], g_spacePtsEvents[2]);
}
static void AwardPoints(int who, int stat)
{
    if (stat < 0 || stat >= PS_COUNT) return;
    const int g = g_pointGain[stat];
    if (g_spaceAssaultOn && g != 0 && !g_spacePointsOld && (who == -1 || g > 0))
    {
        int team = -1;
        if (who == -1) team = g_playerTeamForScripts;
        else if (who >= 0 && (size_t)who < g_aiUnits.size() && g_placedForScripts != nullptr
                 && g_aiUnits[(size_t)who].placedIndex < g_placedForScripts->size())
            team = (*g_placedForScripts)[g_aiUnits[(size_t)who].placedIndex].team;
        if (team >= 1 && !g_missionOver)
        {
            SpacePtsCredit(team, g, g_spacePtsSrcOfStat(stat), who == -1 ? "player" : "ai");
            static unsigned s_n = 0; if ((++s_n & 31) == 0) checkpointf("MATCHLEN award #%u: team %d %+d -> %d (stat %d)", s_n, team, g, GetOrAddTeam(team).score, stat);
        }
    }
    if (who == -1)
    {
        const int before = PlayerScoreTotal();
        (g_playerIsHero ? g_playerHeroPoints : g_playerPoints) += g;
        g_scorePopup.t = 0.0f;
        if (g_scorePopupOldDbg) g_scorePopup.dPoints += PlayerScoreTotal() - before;
        checkpointf("HEROES points: player %+d (stat %d) -> %d (hero %d)", g, stat, g_playerPoints, g_playerHeroPoints);
    }
    else if (who >= 0 && (size_t)who < g_aiUnits.size()) g_aiUnits[(size_t)who].points += g;
}
static int RetailVehicleTypeOf(const std::string& cls)
{
    auto it = g_vehicleClassDefs.find(cls);
    if (it == g_vehicleClassDefs.end()) return 0;
    const std::string& t = it->second.vehicleType;
    if (strcasecmp(t.c_str(), "light") == 0) return 1;
    if (strcasecmp(t.c_str(), "medium") == 0) return 2;
    if (strcasecmp(t.c_str(), "heavy") == 0) return 3;
    if (strcasecmp(t.c_str(), "fighter") == 0) return 4;
    if (strcasecmp(t.c_str(), "transport") == 0) return 5;
    if (strcasecmp(t.c_str(), "atat") == 0) return 8;
    return 0;
}
void AwardVehicleKill(const VehicleState& v, bool empty)
{
    if (g_spacePointsOld) return;
    const int killer = v.lastHitBy;
    if (killer == -2 || killer > -1 && (size_t)killer >= g_aiUnits.size())
    {
        if (g_spacePtsDbg) checkpointf("SPACEPTS vehicle kill \"%s\" team %d: NO POINTS - %s", v.cls.c_str(), v.team,
                                       killer == -2 ? "no damage owner (last hit by -2)" : "owner index out of range");
        return;
    }
    int killerTeam = -1, myType = 0;
    if (killer == -1) { killerTeam = g_playerTeamForScripts; if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()) myType = RetailVehicleTypeOf(g_vehicles[(size_t)g_playerVehicle].cls); }
    else if (killer >= 0) { const AIUnitState& a = g_aiUnits[(size_t)killer]; killerTeam = a.homeTeam; if (a.vehicle >= 0 && (size_t)a.vehicle < g_vehicles.size()) myType = RetailVehicleTypeOf(g_vehicles[(size_t)a.vehicle].cls); }
    else if (killer <= -100) killerTeam = -killer - 100;
    if (killerTeam < 1 || killerTeam == v.team)
    {
        if (g_spacePtsDbg) checkpointf("SPACEPTS vehicle kill \"%s\" team %d: NO POINTS - %s (killer %d team %d)", v.cls.c_str(), v.team,
                                       killerTeam < 1 ? "the owner has no team" : "own-team kill (retail pays nothing)", killer, killerTeam);
        return;
    }
    const int victimType = RetailVehicleTypeOf(v.cls);
    int stat;
    if (empty) stat = 13;
    else if (victimType == 8) stat = 12;
    else if (myType < 1 || myType > 3) stat = 5;
    else if (myType > victimType) stat = 9;
    else stat = 6;
    if (killer > -100) AwardPoints(killer, stat);
    else if (g_spaceAssaultOn && !g_missionOver && g_pointGain[stat] > 0)
        SpacePtsCredit(killerTeam, g_pointGain[stat], SPTS_VEHICLE, "turret");
    if (g_spacePtsDbg)
        checkpointf("SPACEPTS vehicle kill \"%s\" team %d: killer %d (team %d) type %d victim type %d empty %d -> stat %d %+d%s",
                    v.cls.c_str(), v.team, killer, killerTeam, myType, victimType, (int)empty, stat, g_pointGain[stat],
                    (killerTeam == v.team) ? " (own team - retail pays nothing)" : "");
    static unsigned s_n = 0; if ((++s_n & 7) == 0) checkpointf("MATCHLEN vehicle kill #%u: \"%s\" by %d (team %d) stat %d %+d", s_n, v.cls.c_str(), killer, killerTeam, stat, g_pointGain[stat]);
}
static void AwardKill(int killer, int killerTeam, int victim, int victimTeam, bool victimHero)
{
    if (killerTeam >= 0 && victimTeam >= 0)
        ++g_killPairs[std::to_string(killerTeam) + "->" + std::to_string(victimTeam) + (IsHostile(killerTeam, victimTeam) ? "" : "F")];
    if (killer == -1)
    {
        const int before = PlayerKillsTotal();
        ++g_playerKills;
        if (!IsHostile(killerTeam, victimTeam)) ++g_playerTeamKills;
        g_scorePopup.t = 0.0f;
        if (g_scorePopupOldDbg) g_scorePopup.dKills += PlayerKillsTotal() - before;
        if (IsHostile(killerTeam, victimTeam))
        {
            static bool s_medalEarned[9] = {};
            struct { int idx; const char* key; int threshold; } kCum[] = {
                { 6, "endurance", 12 }, { 7, "guardian", 24 }, { 8, "warhero", 36 },
            };
            for (const auto& m : kCum)
                if (!s_medalEarned[m.idx] && g_playerKills >= m.threshold)
                {
                    s_medalEarned[m.idx] = true;
                    g_awardToast = LocString(std::string("game.awards.medal.") + m.key, m.key);
                    for (char& ch : g_awardToast) ch = (char)toupper((unsigned char)ch);
                    g_awardToastT = 0.0f;
                    checkpointf("SCORE medal: %s at %d kills", m.key, g_playerKills);
                }
        }
    }
    if (killer <= -100)
    {
        const int tteam = -killer - 100;
        const int g = g_pointGain[victimHero ? PS_KILL_HERO : (victim == -1 ? PS_KILL_HUMAN : PS_KILL_AI)];
        if (g_spaceAssaultOn && !g_spacePointsOld && IsHostile(tteam, victimTeam) && g > 0 && !g_missionOver)
        { SpacePtsCredit(tteam, g, SPTS_INFANTRY, "turret");
          static unsigned s_n = 0; if ((++s_n & 7) == 0) checkpointf("MATCHLEN turret-team kill #%u: team %d %+d -> %d", s_n, tteam, g, GetOrAddTeam(tteam).score); }
        return;
    }
    if (killer == -2 || killer == victim) { AwardPoints(victim, PS_SUICIDE); return; }
    if (!IsHostile(killerTeam, victimTeam)) { AwardPoints(killer, PS_TEAMMATE); return; }
    AwardPoints(killer, victimHero ? PS_KILL_HERO : (victim == -1 ? PS_KILL_HUMAN : PS_KILL_AI));
    if (g_spaceAssaultOn && !g_killPtsOldDbg && g_spacePointsOld && killerTeam >= 1 && killerTeam <= 2)
    {
        const int stat = victimHero ? PS_KILL_HERO : (victim == -1 ? PS_KILL_HUMAN : PS_KILL_AI);
        const int pts = g_pointGain[stat];
        if (pts > 0)
        {
            SpacePtsCredit(killerTeam, pts, SPTS_INFANTRY, "kill");
            MatchEndLog("score", killerTeam, GetOrAddTeam(killerTeam).score);
        }
    }
    if (killer == -1 && g_playerIsHero)
    {
        ++g_heroKillHeals;
        if (!HeroHealOld() && g_playerVehicle < 0) { g_heroKillHealHp += HeroKillHealFor(g_playerHeroKillsSpawn); checkpointf("HEROHEAL player hero kill #%d: +%.0f HP", g_playerHeroKillsSpawn + 1, HeroKillHealFor(g_playerHeroKillsSpawn)); }
        else if (!HeroHealOld() && g_heroProofDbg)
            checkpointf("HEROPROOF kill #%d: hero in vehicle %d -> NO heal (T1d PlayerStats::AddKill's pilot gate)", g_playerHeroKillsSpawn + 1, g_playerVehicle);
        ++g_playerHeroKillsSpawn;
    }
    if (!HeroHealOld() && killer >= 0 && (size_t)killer < g_aiUnits.size() && g_placedForScripts != nullptr)
    {
        AIUnitState& ka = g_aiUnits[(size_t)killer];
        if (ka.placedIndex < g_placedForScripts->size() && ka.life == AI_LIFE_ALIVE)
        {
            const PlacedInstance& kp = (*g_placedForScripts)[ka.placedIndex];
            if (UnitClassIsHero(kp.unitClass, killerTeam) && !kp.inVehicle)
            {
                const float add = HeroKillHealFor(ka.heroKillsSpawn);
                ka.health = fminf(ka.maxHealth, ka.health + add);
                checkpointf("HEROHEAL AI hero %d \"%s\" kill #%d: +%.0f HP -> %.0f", killer, kp.unitClass.c_str(), ka.heroKillsSpawn + 1, add, ka.health);
            }
            ++ka.heroKillsSpawn;
        }
    }
}
static void ResetHeroesAndPoints()
{
    g_playerPoints = g_playerHeroPoints = 0; g_heroKillHeals = 0;
    g_classPoints.clear(); g_awardUnlocked.clear(); g_awardToast.clear(); g_awardToastT = 1e9f;
    g_scorePopup = ScorePopup(); g_playerKills = g_playerTeamKills = 0;
    g_remoteDroid = RemoteDroidState();
    g_guided = GuidedRocketState();
    g_playerIsHero = false; g_heroSwapHidden = false; g_playerHeroMaxHealth = 0.0f;
    for (int t = 0; t < 8; ++t) g_playerHeroOwned[t] = false;
    checkpointf("HEROOWN reset (match restart): owned t1 %d t2 %d", (int)g_playerHeroOwned[1], (int)g_playerHeroOwned[2]);
    g_playerHeroEnergyBar = g_playerHeroEnergyRestore = g_playerHeroEnergyRestoreIdle = 0.0f;
    g_playerHeroEnergyDrainSprint = g_playerHeroEnergyMinSprint = 0.0f;
    g_playerHeroMaxSpeed = g_playerHeroMaxStrafe = g_playerHeroMaxTurn = g_playerHeroJumpHeight = 0.0f;
    for (HeroTeamState& h : g_heroTeam) h = HeroTeamState();
    for (AIUnitState& au : g_aiUnits) au.points = 0;
}
static void CampUnlockTeamHero(int team)
{
    if (team < 0 || team >= 8) return;
    const std::string* cls = HeroClassForTeam(team);
    if (cls == nullptr)
    {
        checkpointf("CAMP4 hero: team %d has no hero class in this mission - unlock ignored", team);
        return;
    }
    HeroTeamState& h = g_heroTeam[team];
    h.unlocked = h.available = true;
    checkpointf("CAMP4 hero: team %d \"%s\" unlocked by the script (the normal offer follows)", team, cls->c_str());
}

static void TickHeroManager(float dt, int playerTeam, const std::vector<PlacedInstance>& placedRef, bool playerAlive)
{
    if (!(g_gcHeroOverride >= 0 ? g_gcHeroOverride != 0 : g_heroesEnabled))
    {
        static bool s_logged = false;
        if (!s_logged) { s_logged = true; checkpoint("HEROES: manager OFF (beta default; Debug Options > Heroes turns it on)"); }
        return;
    }
    for (int t = 1; t < 8; ++t)
    {
        if (HeroClassForTeam(t) == nullptr) continue;
        HeroTeamState& h = g_heroTeam[t];
        if (h.sinceDeath >= 0.0f) h.sinceDeath += dt;
        if (!h.unlocked)
        {
            if (g_campHeroRules.enabled && g_campHeroRules.unlockRule == 7) continue;
            int pts = 0;
            if (t == playerTeam) pts = g_playerPoints;
            else for (const AIUnitState& au : g_aiUnits)
                if (au.placedIndex < placedRef.size() && au.homeTeam == t) pts += au.points;
            if (pts >= kHeroUnlockPoints)
            {
                h.unlocked = h.available = true;
                checkpointf("HEROES team %d unlocked its hero \"%s\" (%d points)", t, HeroClassForTeam(t)->c_str(), pts);
            }
            continue;
        }
        if (t == playerTeam && g_playerIsHero) continue;
        if (h.offered)
        {
            h.offerSec += dt;
            if (h.offerSec > kHeroOfferSec)
            {
                h.offered = false; h.playerDeclined = true;
                checkpointf("HEROES team %d: the offer ran out (%.0f s) - declined", t, kHeroOfferSec);
            }
            continue;
        }
        const float respawnSec = (g_campHeroRules.enabled && g_campHeroRules.respawnRule == 2 && g_campHeroRules.respawnVal > 0) ? (float)g_campHeroRules.respawnVal : kHeroRespawnSec;
        if (!(h.available || h.sinceDeath > respawnSec)) continue;
        if (t == playerTeam && !playerAlive && !g_spawnSelOldDbg) continue;
        if (!(t == playerTeam && !h.playerDeclined))
        {
            h.available = false; h.sinceDeath = 0.0f; h.playerDeclined = false;
            checkpointf("HEROES team %d: no candidate - next offer in %.0f s", t, respawnSec);
            continue;
        }
        h.offered = true; h.offerSec = 0.0f;
        checkpointf("HEROES team %d: offered \"%s\" to the player", t, HeroClassForTeam(t)->c_str());
    }
}

static bool g_spawnDistDbg = false;
float g_aiClock = 0.0f;
float MissionClockSec() { return g_aiClock; }
void MatchEndLog(const char* what, int team, int score)
{
    if (!g_matchEndDbg) return;
    const unsigned f = (unsigned)(g_aiClock * 30.0f);
    checkpointf("MATCHEND %s t=%.2f f=%u team=%d score=%d spaceAssault=%d limit=%d hud=\"%d/%d\" showPoints=%d over=%d",
                what, g_aiClock, f, team, score, (int)g_spaceAssaultOn, HudScoreLimit(),
                score, HudScoreLimit(), (int)g_teamScoreActive, (int)g_missionOver);
}

static float SpaceCheatSkill01()
{
    return AiFloatSkill(false);
}
static float SpaceCheatRand(float a, float b) { if (b < a) b = a; return a + (b - a) * SpaceAssaultRand01(); }
static float SpaceCheatFlyerKillTime() { const float s = SpaceCheatSkill01(); return SpaceCheatRand(45.0f + (15.0f - 45.0f) * s, 100.0f + (60.0f - 100.0f) * s); }
static float SpaceCheatCritSysTime() { const float s = SpaceCheatSkill01(); return SpaceCheatRand(25.0f + (10.0f - 25.0f) * s, 45.0f + (12.0f - 45.0f) * s); }
static int SpaceCheatRandomFlyer(int team, bool ally)
{
    const std::vector<PlacedInstance>& pl = *g_placedForScripts;
    for (size_t k = g_vehicles.size(); k-- > 0;)
    {
        const VehicleState& v = g_vehicles[k];
        if (!v.alive || v.pilot < 0 || v.isTurret || (int)k == g_playerVehicle || v.placedIndex >= pl.size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || !dit->second.IsFlyer()) continue;
        if (ally ? (v.team != team) : !IsHostile(team, v.team)) continue;
        if (g_camFrustumValid)
        {
            const Vector3& p = pl[v.placedIndex].position; bool inside = true;
            for (int i = 0; i < 6 && inside; ++i)
                if (g_camFrustumPlanes[i][0] * p.m_X + g_camFrustumPlanes[i][1] * p.m_Y + g_camFrustumPlanes[i][2] * p.m_Z + g_camFrustumPlanes[i][3] < -100.0f) inside = false;
            if (inside) continue;
        }
        return (int)k;
    }
    return -1;
}
static void SpaceCheatRandomCritSysDamage(int team)
{
    const int fl = SpaceCheatRandomFlyer(team, false);
    if (fl < 0) return;
    int count = 0;
    auto ok = [&](const CriticalSystemState& s) { return s.team == team && s.showMarker && s.alive && s.sysHealth > 0.0f; };
    for (const CriticalSystemState& s : g_criticalSystems) if (ok(s)) ++count;
    if (count == 0) return;
    float r = SpaceAssaultRand01(); r = fmodf(r * r + g_spaceCheatBias, 1.0f);
    int pick = (int)(r * (float)count), target = -1;
    for (size_t i = 0; i < g_criticalSystems.size(); ++i) if (ok(g_criticalSystems[i]) && --pick < 0) { target = (int)i; break; }
    if (target < 0) return;
    CriticalSystemState& cs = g_criticalSystems[(size_t)target];
    const VehicleState& fv = g_vehicles[(size_t)fl];
    const VehicleClassDef& d = g_vehicleClassDefs[fv.cls];
    float best = 0.0f; const WeaponStats* bestW = nullptr;
    for (const auto& sec : d.weapons)
    {
        if (sec.weaponIdx < 0 || (size_t)sec.weaponIdx >= g_weaponTable.size()) continue;
        const WeaponStats& w = g_weaponTable[(size_t)sec.weaponIdx];
        const float eff = RealExplosionFalloff(2.0f - cs.colRadius * 0.5f * cs.radiusDamageSizeScale, w.explRadiusInner, w.explRadiusOuter);
        const float hit = w.maxDamage * w.ordBuildingScale + w.explDamage * eff * w.explBuildingScale;
        const float sps = (float)(w.shotsPerSalvo > 0 ? w.shotsPerSalvo : 1);
        const float delay = fmaxf(w.shotDelay, 0.001f);
        float dps = (w.reloadTime <= 0.0f || w.roundsPerClip <= 0.0f) ? sps * hit / delay
                  : w.roundsPerClip * hit / (floorf(w.roundsPerClip / sps) * delay + w.reloadTime);
        if (dps < hit * 2.0f) dps = hit * 2.0f;
        if (dps > best) { best = dps; bestW = &w; }
    }
    if (bestW == nullptr) return;
    const float dps1 = best;
    if (cs.sysShield > 0.0f) best = fminf(fminf(15000.0f, best * 5.0f), cs.sysShield);
    const float sh0 = cs.sysShield, hp0 = cs.sysHealth;
    {
        const SysShieldDamageScope shieldScope(best);
        g_srCheatHit = true;
        DamageCriticalSystemIndex((size_t)target, best, fv.team, bestW->name.c_str());
        g_srCheatHit = false;
    }
    if (g_sysCheatDbg)
        checkpointf("SYSCHEAT t %.1f crit: team %d flyer #%d \"%s\" best \"%s\" %.0f -> \"%s\" takes %.0f | shield %.0f -> %.0f health %.0f -> %.0f alive %d",
                    g_spaceAssaultClock, fv.team, fl, fv.cls.c_str(), bestW->name.c_str(), dps1, cs.name.c_str(), best, sh0, cs.sysShield, hp0, cs.sysHealth, (int)cs.alive);
}
static void SpaceCheatRandomFlyerKill(int team)
{
    const int victim = SpaceCheatRandomFlyer(team, true);
    if (victim < 0) return;
    const int killer = SpaceCheatRandomFlyer(team, false);
    if (killer < 0) return;
    std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
    if (g_sysCheatDbg)
        checkpointf("SYSCHEAT t %.1f flyer kill: team %d #%d \"%s\" by team %d #%d \"%s\"", g_spaceAssaultClock, g_vehicles[(size_t)victim].team, victim,
                    g_vehicles[(size_t)victim].cls.c_str(), g_vehicles[(size_t)killer].team, killer, g_vehicles[(size_t)killer].cls.c_str());
    g_vehicleShooter = g_vehicles[(size_t)killer].pilot;
    ApplyDamageToVehicle((size_t)victim, g_vehicles[(size_t)victim].hitPoints + 1.0f, pl, "space AI exchange");
    g_vehicleShooter = -2;
}
static void SpaceAssaultCheatRetail(float now)
{
    if (g_spaceCheatBias < 0.0f)
    {
        g_spaceAssaultNextKill = SpaceCheatFlyerKillTime();
        g_spaceAssaultNextDamage = SpaceCheatCritSysTime();
        g_spaceCheatBias = SpaceAssaultRand01();
    }
    const bool p1 = g_playerTeamForScripts == 1;
    if (now > g_spaceAssaultNextKill)
    {
        g_spaceAssaultNextKill = now + SpaceCheatFlyerKillTime();
        const bool roll = (float)(int)(SpaceAssaultRand01() * 100.999f) > 0.4f * 100.0f;
        SpaceCheatRandomFlyerKill((p1 != roll) ? 2 : 1);
    }
    if (now > g_spaceAssaultNextDamage)
    {
        g_spaceAssaultNextDamage = now + SpaceCheatCritSysTime();
        const float p = 0.4f + (0.25f - 0.4f) * SpaceCheatSkill01();
        const bool roll = (float)(int)(SpaceAssaultRand01() * 100.999f) > p * 100.0f;
        SpaceCheatRandomCritSysDamage((p1 != roll) ? 2 : 1);
    }
}
static void TickSpaceAssault(float dt)
{
    if (!g_spaceAssaultOn || g_placedForScripts == nullptr || g_missionOver) return;
    ResolveCriticalSystemPlaced();
    g_spaceAssaultClock += dt;
    for (CriticalSystemState& s : g_criticalSystems)
        if (s.alive && s.sysMaxShield > 0.0f && s.sysShield < s.sysMaxShield && s.sysAddShield > 0.0f)
            s.sysShield = fminf(s.sysMaxShield, s.sysShield + s.sysAddShield * dt);
    ShieldObjsRegen(dt);
    for (int t = 1; t <= 2; ++t)
    {
        const float frac = CriticalShieldFraction(t);
        if (g_spaceLastShield[t] >= 0.0f && frac < g_spaceLastShield[t] - 0.0001f) g_spaceShieldFlash[t] = 1.0f;
        g_spaceLastShield[t] = frac; g_spaceShieldFrac[t] = frac;
        if (g_spaceShieldFlash[t] > 0.0f) g_spaceShieldFlash[t] = fmaxf(0.0f, g_spaceShieldFlash[t] - dt);
    }
    for (size_t i = 0; i < g_criticalSystems.size(); ++i)
    {
        CriticalSystemState& s = g_criticalSystems[i];
        const float hf = CriticalHealthFraction((int)i);
        if (s.lastHudHealth >= 0.0f && hf < s.lastHudHealth - 0.0001f) s.hudFlash = 1.0f;
        s.lastHudHealth = hf;
        if (s.hudFlash > 0.0f) s.hudFlash = fmaxf(0.0f, s.hudFlash - dt);
    }
    const float now = g_spaceAssaultClock;
    if (g_sysCheatDbg)
    {
        static float s_visLog = 0.0f; s_visLog += dt;
        if (s_visLog >= 60.0f)
        {
            s_visLog = 0.0f; checkpointf("SYSATTACK vision: picked %u blocked %u (t %.0f)", (unsigned)g_sysVisPicked, (unsigned)g_sysVisBlocked, now);
            float low[3] = { 1.0f, 1.0f, 1.0f };
            for (const CriticalSystemState& cs : g_criticalSystems)
                if (cs.team >= 1 && cs.team <= 2 && cs.sysMaxHealth > 0.0f) low[cs.team] = fminf(low[cs.team], cs.alive ? cs.sysHealth / cs.sysMaxHealth : 0.0f);
            checkpointf("SYSATTACK status t=%.0f: shield REP %.0f CIS %.0f | lowest health REP %.1f CIS %.1f", now,
                        CriticalShieldFraction(1) * 100.0f, CriticalShieldFraction(2) * 100.0f, low[1] * 100.0f, low[2] * 100.0f);
        }
    }
    if (now < 30.0f) return;
    if (g_sysCheatOldDbg) return;
    if (!g_spaceExchangeOldDbg) { SpaceAssaultCheatRetail(now); return; }
    if (g_spaceAssaultNextDamage <= 0.0f) g_spaceAssaultNextDamage = now + 10.0f + SpaceAssaultRand01() * 20.0f;
    if (now >= g_spaceAssaultNextDamage)
    {
        g_spaceAssaultNextDamage = now + 10.0f + SpaceAssaultRand01() * 35.0f;
        SpaceAssaultRandomSystemDamage();
    }
    if (g_spaceAssaultNextKill <= 0.0f) g_spaceAssaultNextKill = now + 15.0f + SpaceAssaultRand01() * 85.0f;
    if (now >= g_spaceAssaultNextKill)
    {
        g_spaceAssaultNextKill = now + 15.0f + SpaceAssaultRand01() * 85.0f;
        std::vector<size_t> flyers;
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& v = g_vehicles[vi];
            if (!v.alive || v.pilot < 0 || v.isTurret || (int)vi == g_playerVehicle) continue;
            if (v.placedIndex >= g_placedForScripts->size()) continue;
            flyers.push_back(vi);
        }
        if (!flyers.empty())
        {
            const size_t vi = flyers[(size_t)rand() % flyers.size()];
            std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
            checkpointf("SPACE AI exchange kills flyer \"%s\" (unit %d)", g_vehicles[vi].cls.c_str(), g_vehicles[vi].pilot);
            ApplyDamageToVehicle(vi, g_vehicles[vi].hitPoints + 1.0f, pl, "space AI exchange");
        }
    }
}
static void LogSpawnSafety(const char* who, int idx, int team, const Vector3& pos,
                           const std::vector<PlacedInstance>& placedRef);
static uint32_t g_dropItemCount = 0;
static void DropItemOnDeath(const std::string& unitClass, const Vector3& pos, const Vector4& rot, uint32_t salt)
{
    if (g_dropItemOld) return;
    auto lit = g_unitClassLoadout.find(unitClass);
    if (lit == g_unitClassLoadout.end() || lit->second.dropItems.empty()) return;
    uint32_t h = salt * 2654435761u ^ (uint32_t)(MissionClockSec() * 1000.0f) * 2246822519u; h ^= h >> 15; h *= 2654435761u; h ^= h >> 13;
    float r = (float)(h & 0xffffff) / 16777216.0f;
    for (const auto& d : lit->second.dropItems)
    {
        r -= d.second;
        if (r >= 0.0f) continue;
        if (d.first < 0) return;
        const Vector3 side = QuatRotateVector(rot, Vector3(1.0f, 0.0f, 0.0f));
        const Vector3 at(pos.m_X, pos.m_Y + 1.0f, pos.m_Z);
        SpawnRealOrdnance(at, side, d.first,  false, SIZE_MAX, 0.0f);
        ++g_dropItemCount;
        if (g_dropItemCount <= 12 || g_dropItemCount % 50 == 0)
            checkpointf("DROPITEM #%u: \"%s\" dropped \"%s\" at (%.1f,%.1f,%.1f)", g_dropItemCount, unitClass.c_str(),
                        g_weaponTable[(size_t)d.first].name.c_str(), at.m_X, at.m_Y, at.m_Z);
        return;
    }
}
static bool g_playerHeroFlee = false; static float g_playerHeroFleeKeep = 1.0f;
static bool HeroDeathOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "herodeathold")) s = 1; } }
    return s == 1;
}
static bool SeatDeathOldToken()
{
    static int s = -1;
    if (s < 0) s = AutotestHas("seatdeathold") ? 1 : 0;
    return s == 1;
}
static void ReleaseAISeatOnDeath(size_t aiUnitIndex, std::vector<PlacedInstance>& placedRef)
{
    AIUnitState& au = g_aiUnits[aiUnitIndex];
    int vi = au.vehicle;
    const bool placedRidden = (au.placedIndex < placedRef.size()) && placedRef[au.placedIndex].inVehicle;
    if (vi < 0 && !placedRidden) return;
    int cleared = 0;
    if (vi >= 0 && (size_t)vi < g_vehicles.size())
    {
        VehicleState& v = g_vehicles[(size_t)vi];
        if (v.pilot == (int)aiUnitIndex) { v.pilot = -1; ++cleared; }
        for (int g = 0; g < MAX_GUN_SEATS; ++g)
            if (v.gunner[g] == (int)aiUnitIndex) { v.gunner[g] = -1; v.gunPitch[g] = 0.0f; v.gunYaw[g] = 0.0f; ++cleared; }
    }
    if (au.placedIndex < placedRef.size())
    {
        placedRef[au.placedIndex].inVehicle = false;
        placedRef[au.placedIndex].riderVisible = false;
        placedRef[au.placedIndex].riderExposed = false;
    }
    au.vehicle = -1;
    au.vehicleSeat = 0;
    checkpointf("SEATDEATH AI %u released vehicle %d (%d seat slot(s) cleared)", (unsigned)aiUnitIndex, vi, cleared);
}
void HandleAIUnitDeath(size_t aiUnitIndex, std::vector<PlacedInstance>& placedRef)
{
    AIUnitState& au = g_aiUnits[aiUnitIndex];
    if (au.placedIndex >= placedRef.size()) return;
    PlacedInstance& pi = placedRef[au.placedIndex];
    if (pi.team < 0) return;
    if (!SeatDeathOldToken()) ReleaseAISeatOnDeath(aiUnitIndex, placedRef);
    pi.corpse = true;
    DropItemOnDeath(pi.unitClass, pi.position, pi.rotation, (uint32_t)aiUnitIndex * 7919u + au.lifeGen);

    checkpointf("MILESTONE 71 - AI unit died (team=%d droideka=%d) - firing real OnCharacterDeath", pi.team, (int)pi.isDroideka);
    checkpointf("SPACEVEH death: team %d \"%s\" at (%.1f,%.1f,%.1f) cause \"%s\" killer ai %d player %d",
                pi.team, pi.unitClass.c_str(), pi.position.m_X, pi.position.m_Y, pi.position.m_Z,
                g_damageSource ? g_damageSource : "unattributed", g_damageByAi, (int)g_damageByPlayer);
    if (pi.inVehicle || au.vehicle >= 0)
        checkpointf("SEATDEATH AI %u \"%s\" team %d dies while SEATED: placed.inVehicle %d au.vehicle %d seat %d | vehicle alive %d pilot %d gunner0 %d%s",
                    (unsigned)aiUnitIndex, pi.unitClass.c_str(), pi.team, (int)pi.inVehicle, au.vehicle, au.vehicleSeat,
                    (au.vehicle >= 0 && (size_t)au.vehicle < g_vehicles.size()) ? (int)g_vehicles[(size_t)au.vehicle].alive : -1,
                    (au.vehicle >= 0 && (size_t)au.vehicle < g_vehicles.size()) ? g_vehicles[(size_t)au.vehicle].pilot : -9,
                    (au.vehicle >= 0 && (size_t)au.vehicle < g_vehicles.size()) ? g_vehicles[(size_t)au.vehicle].gunner[0] : -9,
                    (au.vehicle >= 0 && (size_t)au.vehicle < g_vehicles.size()) ? "" : " (STALE VEHICLE INDEX)");
    if (g_spawnDistDbg) checkpointf("SPAWNDEATH t=%.2f ai %u team=%d", g_aiClock, (unsigned)aiUnitIndex, pi.team);
    g_deathTally[std::string(pi.team == 1 ? "rep:" : "cis:") + (g_damageSource ? g_damageSource : "infantry/other")]++;
    ++g_teamLodDeaths;
    {
        const bool byPlayer = g_damageByPlayer || (g_damageSource != nullptr && strncmp(g_damageSource, "player", 6) == 0);
        const int killer = byPlayer ? -1 : g_damageByAi;
        int killerTeam = -1;
        if (killer == -1) killerTeam = g_playerTeamForScripts;
        else if (killer >= 0 && (size_t)killer < g_aiUnits.size()) killerTeam = g_aiUnits[(size_t)killer].homeTeam;
        if (killerTeam >= 0 && killerTeam != au.homeTeam && !IsHostile(killerTeam, au.homeTeam))
        {
            bool aimed = false;
            if (killer >= 0 && (size_t)killer < g_aiUnits.size())
            {
                const AIUnitState& k = g_aiUnits[(size_t)killer];
                aimed = k.haveCachedTarget && !k.cachedTargetIsPlayer && k.cachedTargetAiIdx == aiUnitIndex;
            }
            checkpointf("LOCALS team kill: team %d (unit %d) killed team %d (unit %u) with \"%s\" - %s",
                killerTeam, killer, au.homeTeam, (unsigned)aiUnitIndex, g_damageSource ? g_damageSource : "?",
                aimed ? "AIMED at it (hostile)" : "stray fire / blast, not its target");
        }
        AwardKill(killer, killerTeam, (int)aiUnitIndex, au.homeTeam, false);
        CampFireObjectKill(pi.unitClass, pi.instName, au.homeTeam, killer == -1 ? 0 : (killer >= 0 ? killer + 1 : -1), g_damageSource);
        FireObjectKillName(pi.instName, killer == -1 ? 0 : (killer >= 0 ? killer + 1 : -1));
        void* killerHandle = nullptr;
        if (killer == -1) killerHandle = g_playerSoldierForScripts;
        else if (killer >= 0 && (size_t)killer < g_aiUnits.size()) killerHandle = AIUnitHandle(killer);
        FireCharacterDeathEvent(g_onCharacterDeathRefs, AIUnitHandle(aiUnitIndex), killerHandle);
    }

    if (HeroDeathRigToken())
    {
        auto vit = g_unitClassLoadout.find(pi.unitClass);
        const char* deathSound = vit == g_unitClassLoadout.end() ? "?" : vit->second.deathSound.c_str();
        const char* heroSpawn = vit == g_unitClassLoadout.end() ? "?" : vit->second.heroSpawnCue.c_str();
        const float flee = vit == g_unitClassLoadout.end() ? -1.0f : vit->second.fleeLikeAHero;
        const TroopVoiceData& v = ClassPainVoice(pi.unitClass, pi.team, true);
        checkpointf("HERODEATH rig \"%s\" team %d: flee %.0f, DeathSound \"%s\", hero spawn cue \"%s\", death voice %u clip(s)",
                    pi.unitClass.c_str(), pi.team, flee, deathSound, heroSpawn, (unsigned)v.clips.size());
    }
    if (pi.team >= 1)
    {
        const float dx = pi.position.m_X - g_playerBlastPos.m_X, dz = pi.position.m_Z - g_playerBlastPos.m_Z;
        const float dist = sqrtf(dx * dx + dz * dz);
        const float kMinDist = 10.0f, kMaxDist = 50.0f, kRollOff = 3.0f;
        if (dist < kMaxDist)
        {
            const float gain = (dist <= kMinDist) ? 1.0f : kMinDist / (kMinDist + kRollOff * (dist - kMinDist));
            PlayTroopVoice(ClassPainVoice(pi.unitClass, pi.team, true), AI_VOICE_OWNER_BASE + (int)aiUnitIndex, gain, VOICE_DEATH);
        }
    }

    if (pi.team > 0 && pi.team < 8 && au.cachedTargetCpIndex >= 0 && (size_t)au.cachedTargetCpIndex < g_commandPosts.size())
    {
        if (s_cpDeaths[pi.team].size() != g_commandPosts.size()) { s_cpDeaths[pi.team].assign(g_commandPosts.size(), 0); s_cpDeathDistSum[pi.team].assign(g_commandPosts.size(), 0.0f); }
        const Vector3& cpp = g_commandPosts[(size_t)au.cachedTargetCpIndex].position;
        const float ddx = cpp.m_X - pi.position.m_X, ddz = cpp.m_Z - pi.position.m_Z;
        ++s_cpDeaths[pi.team][(size_t)au.cachedTargetCpIndex];
        s_cpDeathDistSum[pi.team][(size_t)au.cachedTargetCpIndex] += sqrtf(ddx * ddx + ddz * ddz);
    }
    if (au.flyer && au.airborne)
    { au.thrown = true; au.thrownPhase = 1; au.thrownTimer = 0.0f; au.pushVelY = -0.5f; au.airborne = false; }
    au.heroFlee = false; au.heroFleeT = 0.0f;
    if (!au.thrown && !au.jumpLeg && !HeroDeathOldToken())
    {
        auto lit = g_unitClassLoadout.find(pi.unitClass);
        if (lit != g_unitClassLoadout.end() && lit->second.fleeLikeAHero >= 0.5f)
        {
            au.heroFlee = true;
            checkpointf("HERODEATH AI %u \"%s\": HERO_FLEE (stand_deadhero, fade 3.1-4 s)", (unsigned)aiUnitIndex, pi.unitClass.c_str());
        }
    }
    au.life = AI_LIFE_DYING;
    RespawnNoteAiDeath(aiUnitIndex);
    au.localPathValid = false; au.localPath.clear(); au.localPlanPending = false;
    au.droidekaLocoState = 0;
    au.droidekaLocoTimer = 0.0f;
    au.dekaStep = 0; au.dekaTurnTimer = 0.0f; au.dekaTurnDir = 0; au.dekaYawValid = false;
    au.navPath.clear();
    au.navPathIndex = 0;
    au.navPathGoalCp = -1;
    au.navRepathTimer = 0.0f;
    au.haveCachedTarget = false;
    au.cachedTargetIsPlayer = false;
    au.cachedTargetAiIdx = (size_t)-1;
    au.cachedTargetCpIndex = -1;
    au.targetReevalTimer = 0.0f;
    au.combatThinkTimer = 0.0f;
    au.fireCooldown = 0.0f;
    au.reloadTimer = 0.0f;
    au.reloadAnimClock = 0.0f;
    au.avoidActive = false;
    au.avoidX = au.avoidZ = 0.0f;
    au.barrierStopTime = 0.0f;
    au.hintNodeIdx = -1;
    au.poseSpeed = 0.0f;
    au.currentPose = au.thrown ? AIPOSE_THROWN : AIPOSE_DEATH;
    au.candidatePose = AIPOSE_DEATH;
    au.candidateHoldSec = 999.0f;

    float deathClipSec = 1.33f;
    if (g_soldierAnimBank0 != nullptr)
    {
        uint32_t frames = 0, bones = 0;
        if (g_soldierAnimBank0->GetAnimationMetadata(ANIM_DEATH_FORWARD, frames, bones) && frames > 0)
            deathClipSec = (float)frames / 30.0f;
    }
    (void)deathClipSec;
    au.deathAnimTimer = REAL_SPAWN_DELAY_BASE
        + REAL_SPAWN_DELAY_STAGGER * (float)(aiUnitIndex % 8u);
    if (IsCapturingTeam(au.homeTeam)) { au.deathAnimTimer = 4.0f; au.spawnCycleSet = false; au.spawnRefuseMask = 0; }
    {
        bool anotherAlreadyDying = false;
        for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
        {
            if (oi == aiUnitIndex) continue;
            if (g_aiUnits[oi].deathAnimTimer > 0.0f
                && g_aiUnits[oi].baseModelIndex == au.baseModelIndex)
            {
                anotherAlreadyDying = true;
                break;
            }
        }
        auto vit = g_aiPoseVariants.find(au.baseModelIndex);
        if (!anotherAlreadyDying && vit != g_aiPoseVariants.end() && g_uniqueModelsForAnim != nullptr)
        {
            const size_t dv = vit->second[AIPOSE_DEATH];
            if (dv < g_uniqueModelsForAnim->size())
            {
                (*g_uniqueModelsForAnim)[dv].animLocalClock = 0.0f;
                (*g_uniqueModelsForAnim)[dv].lastSkinnedFrame = 0xFFFF;
            }
        }
    }
}

struct DoorState
{
    size_t placed = 0;
    uint32_t frames = 0, nBones = 0;
    std::vector<float> delta;
    std::vector<int> segBone;
    Vector3 trigger; float radius = 3.0f;
    float t = 0.0f;
    int frame = 0;
    bool classLocked = false;
    bool lockedWarned = false;
};
static std::vector<DoorState> g_doors;
static void RigidMatrix(const BoneWorldTransform& w, float m[16]) { QuatToMatrix(w.rotation, m); m[12] = w.position.m_X; m[13] = w.position.m_Y; m[14] = w.position.m_Z; }
static void RigidInverse(const float m[16], float o[16])
{
    for (int c = 0; c < 3; ++c) for (int r = 0; r < 3; ++r) o[c * 4 + r] = m[r * 4 + c];
    o[3] = o[7] = o[11] = 0.0f; o[15] = 1.0f;
    for (int r = 0; r < 3; ++r) o[12 + r] = -(o[0 * 4 + r] * m[12] + o[1 * 4 + r] * m[13] + o[2 * 4 + r] * m[14]);
}
static void RegisterDoor(Level* lvl, const std::string& cls, size_t placedIdx, std::vector<PlacedInstance>& placed, std::vector<ModelData>& uniqueModels)
{
    Level* src = lvl;
    const EntityClass* ec = GetEntityClassAnyLevel(lvl, cls.c_str(), src);
    PlacedInstance& pi = placed[placedIdx];
    if (ec == nullptr || pi.modelIndex >= uniqueModels.size()) return;
    const ModelData& md = uniqueModels[pi.modelIndex];
    String v;
    std::string bankName = ec->GetProperty(String("AnimationName"), v) ? v.Buffer() : "";
    std::string clipName = ec->GetProperty(String("Animation"), v) ? v.Buffer() : "open";
    std::string trig = ec->GetProperty(String("AnimationTrigger"), v) ? v.Buffer() : "hp_door 3";
    bool classLocked = false;
    if (ec->GetProperty(String("IsLocked"), v))
    {
        const std::string sv = v.Buffer();
        classLocked = !(sv.empty() || sv == "0" || strcasecmp(sv.c_str(), "false") == 0);
    }
    char hpName[64] = "hp_door"; float radius = 3.0f;
    sscanf(trig.c_str(), "%63s %f", hpName, &radius);
    const AnimationBank* bank = bankName.empty() ? nullptr : lvl->GetAnimationBank(String(bankName.c_str()));
    const CRCChecksum clip = CRC::CalcLowerCRC(clipName.c_str());
    DoorState d; d.placed = placedIdx; d.radius = radius;
    uint32_t nb = 0;
    const List<Bone>& bindB = md.bindBones.Size() > 0 ? md.bindBones : md.rigidBones;
    if (bank == nullptr || bindB.Size() == 0 || !bank->GetAnimationMetadata(clip, d.frames, nb) || d.frames == 0)
    { checkpointf("M526 door \"%s\" (%s): no clip \"%s\" in bank \"%s\"", pi.instName.c_str(), cls.c_str(), clipName.c_str(), bankName.c_str()); return; }
    d.nBones = (uint32_t)bindB.Size();
    Vector3 hp(0, 0, 0);
    for (size_t i = 0; i < bindB.Size(); ++i) if (strcasecmp(bindB[i].m_BoneName.Buffer(), hpName) == 0) hp = bindB[i].m_Position;
    const Vector3 hw = QuatRotateVector(pi.rotation, hp);
    d.trigger = Vector3(pi.position.m_X + hw.m_X, pi.position.m_Y + hw.m_Y, pi.position.m_Z + hw.m_Z);
    d.delta.resize((size_t)d.frames * d.nBones * 16);
    std::vector<float> inv0((size_t)d.nBones * 16);
    for (uint32_t f = 0; f < d.frames; ++f)
    {
        List<Bone> pose = bindB;
        ApplyAnimationToSkeleton(pose, *bank, clip, (uint16_t)f);
        const std::vector<BoneWorldTransform> w = ComputeBoneWorldTransforms(pose);
        for (uint32_t b = 0; b < d.nBones && b < w.size(); ++b)
        {
            float m[16]; RigidMatrix(w[b], m);
            if (f == 0) RigidInverse(m, &inv0[(size_t)b * 16]);
            Mat4MultiplySm(m, &inv0[(size_t)b * 16], &d.delta[((size_t)f * d.nBones + b) * 16]);
        }
    }
    for (const SegmentData& sd : md.segments)
    {
        int bi = -1;
        for (size_t b = 0; b < bindB.Size(); ++b) if (strcasecmp(bindB[b].m_BoneName.Buffer(), sd.rigidBone.c_str()) == 0) { bi = (int)b; break; }
        d.segBone.push_back(bi);
    }
    d.classLocked = classLocked;
    pi.doorIndex = (int)g_doors.size();
    checkpointf("M526 door \"%s\" (%s): clip %u frame(s), %u bone(s), trigger %s r %.1f", pi.instName.c_str(), cls.c_str(), d.frames, d.nBones, hpName, radius);
    g_doors.push_back(d);
}
static void DoorSegmentMatrix(const PlacedInstance& pi, size_t seg, float inOut[16])
{
    if (pi.doorIndex < 0 || (size_t)pi.doorIndex >= g_doors.size()) return;
    const DoorState& d = g_doors[(size_t)pi.doorIndex];
    if (d.frame == 0 || seg >= d.segBone.size() || d.segBone[seg] < 0) return;
    float out[16];
    Mat4MultiplySm(inOut, &d.delta[((size_t)d.frame * d.nBones + (size_t)d.segBone[seg]) * 16], out);
    memcpy(inOut, out, sizeof(out));
}
static bool DoorIsLocked(const DoorState& d, const PlacedInstance& pi)
{
    bool locked = d.classLocked;
    auto it = g_instanceProps.find(LowerStr(pi.instName));
    if (it != g_instanceProps.end())
        for (const auto& kv : it->second)
            if (strcasecmp(kv.first.c_str(), "IsLocked") == 0)
            {
                locked = kv.second.numeric ? (atof(kv.second.value.c_str()) != 0.0)
                                           : !(kv.second.value == "0" || strcasecmp(kv.second.value.c_str(), "false") == 0);
                break;
            }
    return locked;
}
static void UpdateDoors(float dt, std::vector<PlacedInstance>& placed, std::vector<ModelData>& uniqueModels, const Vector3& playerPos, bool playerAlive)
{
    (void)uniqueModels;
    for (DoorState& d : g_doors)
    {
        if (d.placed >= placed.size()) continue;
        PlacedInstance& pi = placed[d.placed];
        if (pi.modelIndex == MODEL_LOAD_FAILED) continue;
        const float r2 = d.radius * d.radius;
        auto inR = [&](const Vector3& p) { const float dx = p.m_X - d.trigger.m_X, dy = p.m_Y - d.trigger.m_Y, dz = p.m_Z - d.trigger.m_Z; return dx * dx + dy * dy + dz * dz <= r2; };
        bool occupied = playerAlive && inR(playerPos);
        for (size_t i = 0; i < g_aiUnits.size() && !occupied; ++i)
        {
            const AIUnitState& au = g_aiUnits[i];
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
            if (inR(placed[au.placedIndex].position)) occupied = true;
        }
        if (occupied && DoorIsLocked(d, pi))
        {
            if (!d.lockedWarned) { d.lockedWarned = true; checkpointf("DOORLOCK: door \"%s\" is LOCKED and stays shut (someone in the trigger)", pi.instName.c_str()); }
            occupied = false;
        }
        else if (!occupied) d.lockedWarned = false;
        const float rate = 30.0f / (float)(d.frames > 1 ? d.frames - 1 : 1);
        d.t += (occupied ? rate : -rate) * dt;
        if (d.t < 0.0f) d.t = 0.0f; if (d.t > 1.0f) d.t = 1.0f;
        d.frame = (int)(d.t * (float)(d.frames - 1) + 0.5f);
        g_rscWorld.SetObjectCollision((int32_t)d.placed, d.t < 0.5f);
    }
}

static int Lua_GetMissionTime(lua_State* L) { lua_pushnumber(L, (lua_Number)g_aiClock); return 1; }

struct MatchWorldSnapshot
{
    std::vector<PlacedInstance> placed;
    std::vector<AIUnitState> aiUnits;
    std::vector<VehicleState> vehicles;
    std::vector<VehicleSpawnState> vehicleSpawns;
    std::vector<PowerupStationState> stations;
    std::map<int, std::vector<AIGoalEntry>> aiGoalsByTeam;
    struct DoorPart { size_t placed; float t; int frame; bool lockedWarned; };
    std::vector<DoorPart> doors;
    struct TimerPart { std::string name; float value; float rate; bool running; bool inUse; };
    std::vector<TimerPart> timers;
};
static MatchWorldSnapshot g_matchWorld;
static void SaveMatchWorldSnapshot(const std::vector<PlacedInstance>& placedRef)
{
    g_matchWorld.placed = placedRef;
    g_matchWorld.aiUnits = g_aiUnits;
    g_matchWorld.vehicles = g_vehicles;
    g_matchWorld.vehicleSpawns = g_vehicleSpawns;
    g_matchWorld.stations = g_stations;
    g_matchWorld.aiGoalsByTeam = g_aiGoalsByTeam;
    g_matchWorld.doors.clear();
    g_matchWorld.doors.reserve(g_doors.size());
    for (const DoorState& d : g_doors) g_matchWorld.doors.push_back(MatchWorldSnapshot::DoorPart{ d.placed, d.t, d.frame, d.lockedWarned });
    g_matchWorld.timers.clear();
    g_matchWorld.timers.reserve(g_timers.size());
    for (const TimerState& t : g_timers) g_matchWorld.timers.push_back(MatchWorldSnapshot::TimerPart{ t.name, t.value, t.rate, t.running, t.inUse });
}

static void ResetLuaObjectiveForRestart()
{
    lua_State* L = g_missionLuaState;
    if (L == nullptr) return;
    unsigned reset = 0;
    lua_pushnil(L);
    while (lua_next(L, LUA_GLOBALSINDEX) != 0)
    {
        if (lua_type(L, -1) == LUA_TTABLE)
        {
            lua_pushstring(L, "isComplete");
            lua_gettable(L, -2);
            const bool complete = lua_toboolean(L, -1) != 0;
            lua_pop(L, 1);
            lua_pushstring(L, "spaceVOTimer");
            lua_gettable(L, -2);
            const bool hadVoTimer = !lua_isnil(L, -1);
            lua_pop(L, 1);
            if (hadVoTimer) { lua_pushstring(L, "spaceVOTimer"); lua_pushnil(L); lua_settable(L, -3); }
            if (complete)
            {
                lua_pushstring(L, "isComplete");
                lua_pushboolean(L, 0);
                lua_settable(L, -3);
                lua_pushstring(L, "winningTeam");
                lua_pushnumber(L, 0);
                lua_settable(L, -3);
                ++reset;
            }
        }
        lua_pop(L, 1);
    }
    unsigned droppedTimers = 0;
    while (g_timers.size() > g_timersAtSnapshot)
    {
        TimerState& t = g_timers.back();
        if (t.callbackRef != LUA_NOREF) luaL_unref(L, LUA_REGISTRYINDEX, t.callbackRef);
        g_timerNameToIndex.erase(t.name);
        g_timers.pop_back(); ++droppedTimers;
    }
    const unsigned rearmed = (unsigned)g_releasedTeamPointsRefs.size();
    for (int ref : g_releasedTeamPointsRefs) g_onTeamPointsChangeRefs.push_back(ref);
    g_releasedTeamPointsRefs.clear();
    checkpointf("MATCHLEN restart: %u Lua objective(s) re-armed (isComplete=false), %u points callback(s) re-armed, %u match timer(s) dropped", reset, rearmed, droppedTimers);
}

static void RestoreMatchWorldSnapshot(std::vector<PlacedInstance>& placedRef)
{
    g_stationModelWriteTag = -2;
    g_stations = g_matchWorld.stations;
    g_aiGoalsByTeam = g_matchWorld.aiGoalsByTeam;
    ResetLuaObjectiveForRestart();
    placedRef = g_matchWorld.placed;
    g_aiUnits = g_matchWorld.aiUnits;
    g_vehicles = g_matchWorld.vehicles;
    g_vehicleSpawns = g_matchWorld.vehicleSpawns;
    for (size_t i = 0; i < g_doors.size() && i < g_matchWorld.doors.size(); ++i)
    {
        DoorState& d = g_doors[i];
        const MatchWorldSnapshot::DoorPart& s = g_matchWorld.doors[i];
        d.t = s.t; d.frame = s.frame; d.lockedWarned = s.lockedWarned;
        g_rscWorld.SetObjectCollision((int32_t)d.placed, d.t < 0.5f);
    }
    for (size_t i = 0; i < g_timers.size(); ++i)
    {
        TimerState& t = g_timers[i];
        const bool atLoad = (i < g_matchWorld.timers.size() && t.inUse && g_matchWorld.timers[i].name == t.name);
        if (atLoad) { t.value = g_matchWorld.timers[i].value; t.rate = g_matchWorld.timers[i].rate; t.running = g_matchWorld.timers[i].running; }
        else { t.running = false; t.value = 0.0f; t.rate = 1.0f; }
    }
}

int TeamAliveForSpawnGate(int team)
{
    int n = (team >= 0 && team < 8) ? g_aiAliveNow[team] : 0;
    if (g_playerTeamForScripts == team && g_playerAliveForAI) ++n;
    return n;
}
int TeamTicketsLeft(int team)
{
    return ((size_t)team < g_teams.size()) ? g_teams[team].reinforcementCount : -1;
}
bool g_reserveOldDbg = false;
static void ReserveLogRefusal(AIUnitState& au, int iReason)
{
    if (au.homeTeam < 1 || au.homeTeam > 7) return;
    const unsigned short bit = (unsigned short)(1u << iReason);
    if (au.spawnRefuseMask & bit) return;
    au.spawnRefuseMask |= bit;
    const size_t ui = (size_t)(&au - g_aiUnits.data());
    SpawnClock& c = g_spawnClock[au.homeTeam];
    const int tickets = TeamTicketsLeft(au.homeTeam);
    checkpointf("RESERVE u%u team %d: spawn refused - %s (wave %d, needs %d, slot %.2f s | alive %d cap %d | tickets %d)",
                (unsigned)ui, au.homeTeam,
                iReason == 1 ? "no reinforcements left" : iReason == 2 ? "waiting for its wave/slot" : "team at the alive cap",
                c.cycleIndex, au.spawnCycle, c.slotTimer, TeamAliveForSpawnGate(au.homeTeam), g_aiAliveCap, tickets);
}
static bool RetailSpawnGate(AIUnitState& au)
{
    if (au.homeTeam < 1 || au.homeTeam > 7) return true;
    SpawnClock& c = g_spawnClock[au.homeTeam];
    if (!au.spawnCycleSet) { au.spawnCycle = c.cycleIndex + 1; au.spawnCycleSet = true; }
    const int tickets = TeamTicketsLeft(au.homeTeam);
    if (tickets >= 0 && tickets <= TeamAliveForSpawnGate(au.homeTeam)) { ++g_ticketWaits[au.homeTeam]; ++g_spawnRefuse[au.homeTeam][1]; ReserveLogRefusal(au, 1); return false; }
    if (c.cycleIndex < au.spawnCycle || c.slotTimer > 0.0f) { ++g_spawnRefuse[au.homeTeam][2]; ReserveLogRefusal(au, 2); return false; }
    c.slotTimer = c.slotDelay;
    if (!g_uberMode && g_aiAliveNow[au.homeTeam] >= g_aiAliveCap) { au.deathAnimTimer = 5.0f; ++g_capWaits; ++g_spawnRefuse[au.homeTeam][3]; ReserveLogRefusal(au, 3); return false; }
    ++g_aiAliveNow[au.homeTeam]; ++g_waveSpawns; ++g_spawnRefuse[au.homeTeam][0];
    return true;
}

static bool g_spawnPathOld = false;
static bool g_carrierSpawnOld = false;
struct VehicleClassDef; static bool VehicleSpawnPostUsable(const VehicleState& v, const VehicleClassDef& d);
static Vector3 VehiclePostSpawnPoint(const VehicleState& v, const VehicleClassDef& d, const std::vector<PlacedInstance>& placedRef, uint32_t slot, float& yaw);
static const CommandPostState* RetailSpawnPost(int team)
{
    if (g_spawnPathOld)
    {
        auto eligible = [&](const CommandPostState& cp, bool needPath) { return cp.team == team && (!needPath || !cp.spawnPath.empty()); };
        bool needPath = true;
        int n = 0;
        for (const CommandPostState& cp : g_commandPosts) if (eligible(cp, needPath)) ++n;
        if (n == 0) { needPath = false; for (const CommandPostState& cp : g_commandPosts) if (eligible(cp, false)) ++n; }
        if (n == 0) return nullptr;
        int k = rand() % n;
        for (const CommandPostState& cp : g_commandPosts) if (eligible(cp, needPath) && k-- == 0) return &cp;
        return nullptr;
    }
    int n = 0;
    for (const CommandPostState& cp : g_commandPosts) if (cp.team == team && !cp.spawnPath.empty()) ++n;
    if (n == 0) return nullptr;
    int k = rand() % n;
    for (const CommandPostState& cp : g_commandPosts) if (cp.team == team && !cp.spawnPath.empty() && k-- == 0) return &cp;
    return nullptr;
}

static void CampSetAIUnitClass(size_t ai, const std::string& clsIn, std::vector<PlacedInstance>& placed);
extern std::string g_playerLoadoutClass;
static bool ClassPickBeforeRespawn(size_t ai, std::vector<PlacedInstance>& placedRef)
{
    AIUnitState& au = g_aiUnits[ai];
    if (g_classPickOld || au.placedIndex >= placedRef.size()) return true;
    const bool classless = g_classlessPlaced.count(au.placedIndex) != 0;
    if (au.lifeGen == 0 && !classless) return true;
    static int s_repick = -1;
    if (s_repick < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_repick = strstr(ab, "classrepick") ? 1 : 0; }
    if (!classless && !s_repick) return true;
    if (classless && !s_repick)
    {
        bool reserveNow = g_aiClock < 60.0f;
        if (g_playerTeam == au.homeTeam && !g_playerLoadoutClass.empty()) reserveNow = true;
        PlacedInstance& hp = placedRef[au.placedIndex];
        if (reserveNow) { hp.team = -1; hp.position.m_Y = -10000.0f; au.waveSpawn = true; return false; }
        g_classlessPlaced.erase(au.placedIndex);
        checkpointf("CLASSPICK unit %u: held slot enters as \"%s\" (the reserve no longer applies)", (unsigned)ai, hp.unitClass.c_str());
        return true;
    }
    if (au.homeTeam < 0 || (size_t)au.homeTeam >= g_teams.size()) return true;
    const TeamInfo& t = g_teams[(size_t)au.homeTeam];
    if (t.unitClasses.empty()) return true;
    std::vector<int> counts(t.unitClasses.size(), 0);
    auto add = [&](const std::string& c) {
        for (size_t i = 0; i < t.unitClasses.size(); ++i) if (strcasecmp(t.unitClasses[i].c_str(), c.c_str()) == 0) { ++counts[i]; return; }
    };
    for (const AIUnitState& o : g_aiUnits)
        if (o.homeTeam == au.homeTeam && o.placedIndex < placedRef.size() && !g_classlessPlaced.count(o.placedIndex))
            add(placedRef[o.placedIndex].unitClass);
    bool reserve = g_aiClock < 60.0f;
    if (g_playerTeam == au.homeTeam && !g_playerLoadoutClass.empty()) { reserve = true; add(g_playerLoadoutClass); }
    const int ci = TeamPickRandomClassIndex(t, counts, reserve);
    PlacedInstance& pi = placedRef[au.placedIndex];
    if (ci < 0)
    {
        if (!classless) { g_classlessPlaced.insert(au.placedIndex); checkpointf("CLASSPICK unit %u: no class open on team %d - held unspawned", (unsigned)ai, au.homeTeam); }
        pi.team = -1; pi.position.m_Y = -10000.0f;
        au.waveSpawn = true;
        return false;
    }
    if (classless) g_classlessPlaced.erase(au.placedIndex);
    const std::string& cls = t.unitClasses[(size_t)ci];
    if (classless || strcasecmp(cls.c_str(), pi.unitClass.c_str()) != 0) CampSetAIUnitClass(ai, cls, placedRef);
    return true;
}

static void RespawnAIUnit(size_t aiUnitIndex, std::vector<PlacedInstance>& placedRef, bool scriptedSpawn = false)
{
    if (!ClassPickBeforeRespawn(aiUnitIndex, placedRef)) return;
    if (g_aiUnits[aiUnitIndex].placedIndex < placedRef.size()) placedRef[g_aiUnits[aiUnitIndex].placedIndex].corpse = false;
    if (g_aiUnits[aiUnitIndex].placedIndex < placedRef.size()) placedRef[g_aiUnits[aiUnitIndex].placedIndex].keepFrac = 1.0f;
    {
        const PlacedInstance& rp = placedRef[g_aiUnits[aiUnitIndex].placedIndex];
        if (rp.inVehicle || g_aiUnits[aiUnitIndex].vehicle >= 0)
            checkpointf("GHOSTRESPAWN u%u \"%s\": respawning while still inVehicle %d vehicle %d seat %d",
                        (unsigned)aiUnitIndex, rp.unitClass.c_str(), (int)rp.inVehicle, g_aiUnits[aiUnitIndex].vehicle, g_aiUnits[aiUnitIndex].vehicleSeat);
        if (!SeatDeathOldToken() && (rp.inVehicle || g_aiUnits[aiUnitIndex].vehicle >= 0)) ReleaseAISeatOnDeath(aiUnitIndex, placedRef);
    }
    g_aiUnits[aiUnitIndex].heroFlee = false; g_aiUnits[aiUnitIndex].heroFleeT = 0.0f;
    AIUnitState& au = g_aiUnits[aiUnitIndex];
    ++au.lifeGen;
    au.abilitiesReady = false;
    au.actionKind = 0; au.actionTimer = 0.0f; au.supportAlly = -2;
    au.follower = false; au.followState = 3; au.followAwaySec = 0.0f; au.followRepick = 0.0f;
    au.thrown = false; au.thrownPhase = 0; au.thrownTimer = 0.0f;
    au.pushVelX = au.pushVelY = au.pushVelZ = 0.0f;
    au.chokeTimer = 0.0f;
    au.meleeState = -1; au.meleeFireQueued = false; au.meleeBladeValid = false;
    if (au.placedIndex >= placedRef.size()) return;
    PlacedInstance& pi = placedRef[au.placedIndex];
    if (!scriptedSpawn && !IsCapturingTeam(au.homeTeam) && RetailSpawnPost(au.homeTeam) == nullptr)
    {
        long long budget = 0;
        for (const CommandPostState& c : g_commandPosts)
            if (c.team >= 1 && IsFriend(c.team, au.homeTeam)) budget += c.allyCount;
        int aliveLocals = 0;
        for (const AIUnitState& o : g_aiUnits) if (&o != &au && o.homeTeam == au.homeTeam && o.life == AI_LIFE_ALIVE) ++aliveLocals;
        int best = -1, bestN = 1 << 30;
        if (aliveLocals < budget)
            for (size_t ci = 0; ci < g_commandPosts.size(); ++ci)
            {
                const CommandPostState& c = g_commandPosts[ci];
                if (c.allyPath.empty() || c.team < 1 || !IsFriend(c.team, au.homeTeam)) continue;
                int n = 0;
                for (const AIUnitState& o : g_aiUnits) if (&o != &au && o.allyCp == (int)ci && o.life == AI_LIFE_ALIVE) ++n;
                if (n < bestN) { bestN = n; best = (int)ci; }
            }
        if (best < 0)
        {
            au.life = AI_LIFE_RESPAWNING; au.respawnTimer = 2.0f;
            pi.team = -1; pi.position.m_Y = -10000.0f;
            return;
        }
        au.allyCp = best;
        float yaw = 0.0f; Vector3 np = g_commandPosts[(size_t)best].position;
        const uint32_t allySlot = (uint32_t)aiUnitIndex + g_spawnSlotCounter;
        const bool allyNode = RealSpawnPathNode(g_commandPosts[(size_t)best].allyPath, allySlot, np, &yaw);
        ++g_spawnSlotCounter;
        checkpointf("M476 local respawn u%u \"%s\": budget %lld alive %d best \"%s\" AllyPath \"%s\" node %u pos=(%.1f,%.1f,%.1f) yaw=%.2f%s",
            (unsigned)aiUnitIndex, pi.unitClass.c_str(), budget, aliveLocals,
            g_commandPosts[(size_t)best].name.c_str(), g_commandPosts[(size_t)best].allyPath.c_str(), allySlot,
            np.m_X, np.m_Y, np.m_Z, yaw, allyNode ? "" : " (no nodes - the post itself)");
        pi.position = np;
        pi.rotation = ModelQuatFromFacingYaw(yaw);
        au.airborne = false; au.flyClock = 0.0f; au.flyGoalTimer = 0.0f;
    }
    const CommandPostState* spawnCp = scriptedSpawn ? nullptr : RetailSpawnPost(au.homeTeam);
    if (!scriptedSpawn && spawnCp == nullptr && IsCapturingTeam(au.homeTeam) && g_spawnPathOld) spawnCp = ChooseNearestFriendlyCP(au.homeTeam, pi.position);
    int carrierVi = -1;
    if (!g_carrierSpawnOld && IsCapturingTeam(au.homeTeam))
    {
        int posts = 0;
        for (const CommandPostState& cp : g_commandPosts) if (cp.team == au.homeTeam && !cp.spawnPath.empty()) ++posts;
        std::vector<int> carriers;
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& cv = g_vehicles[vi];
            if (cv.team != au.homeTeam) continue;
            auto cdit = g_vehicleClassDefs.find(cv.cls);
            if (cdit != g_vehicleClassDefs.end() && VehicleSpawnPostUsable(cv, cdit->second)) carriers.push_back((int)vi);
        }
        if (posts + (int)carriers.size() > 0)
        {
            const int k = rand() % (posts + (int)carriers.size());
            if (k >= posts) carrierVi = carriers[(size_t)(k - posts)];
        }
    }
    if (!scriptedSpawn && spawnCp == nullptr && carrierVi < 0 && IsCapturingTeam(au.homeTeam) && !g_spawnPathOld)
    {
        if (au.homeTeam >= 0 && au.homeTeam < 8 && g_aiAliveNow[au.homeTeam] > 0) --g_aiAliveNow[au.homeTeam];
        if (g_waveSpawns > 0) --g_waveSpawns;
        au.life = AI_LIFE_RESPAWNING; au.waveSpawn = true; au.respawnTimer = 1.0f;
        pi.team = -1; pi.position.m_Y = -10000.0f;
        static std::set<size_t> s_noPostLogged;
        if (s_noPostLogged.insert(aiUnitIndex).second)
            checkpointf("SPAWNPATHGATE u%u team %d: no command post this team can spawn from (T1d CommandPost::CanTeamSpawnHere) - held out of the world",
                        (unsigned)aiUnitIndex, au.homeTeam);
        return;
    }
    au.waveSpawn = false;
    if (carrierVi >= 0)
    {
        const VehicleState& cv = g_vehicles[(size_t)carrierVi];
        float yaw = 0.0f;
        pi.position = VehiclePostSpawnPoint(cv, g_vehicleClassDefs.find(cv.cls)->second, placedRef, (uint32_t)aiUnitIndex + g_spawnSlotCounter++, yaw);
        pi.rotation = ModelQuatFromFacingYaw(yaw);
        checkpointf("CARRIERSPAWN u%u spawns on landed carrier #%d \"%s\" (team %d)", (unsigned)aiUnitIndex, carrierVi, cv.cls.c_str(), au.homeTeam);
        spawnCp = nullptr;
    }
    else if (spawnCp != nullptr)
    {
        float spawnYaw = 0.0f;
        pi.position = ChooseRealSpawnPosition(*spawnCp, (uint32_t)aiUnitIndex + g_spawnSlotCounter++, &spawnYaw);
        pi.rotation = ModelQuatFromFacingYaw(spawnYaw);
    }
    LogSpawnSafety("ai", (int)aiUnitIndex, au.homeTeam, pi.position, placedRef);
    pi.team = au.homeTeam;
    au.health = au.maxHealth * GcSpawnHealthScale(au.homeTeam);
    au.poisonTimer = au.regenTimer = au.defenseBuffTimer = au.offenseBuffTimer = 0.0f;
    au.life = AI_LIFE_ALIVE;
    au.spawnRefuseMask = 0;
    RespawnNoteAiAlive(aiUnitIndex);
    FireCharacterSpawnEvent(AIUnitHandle(aiUnitIndex));
    au.rwActive = false;
    au.animLastCRC = 0;
    au.animOwnClock = 0.0f;
    au.animBlendWeight = 1.0f;
    au.currentPose = AIPOSE_IDLE;
    au.candidatePose = AIPOSE_IDLE;
    au.deathTraceFrames = 0;
    au.deathPoseLogged = false;
    au.ammoInClip = -1;
    au.killStreak = 0; au.heroKillsSpawn = 0; au.advanceSec = 0.0f; au.aimSec = 0.0f;
    au.bubble = AimBubble();
    au.rscBody = rsc::Body(); au.rscDone = false; au.rscScale = -1.0f;
    au.reloadTimer = 0.0f;
    au.reloadAnimClock = 0.0f;
    au.respawnTimer = 0.0f;
    au.collPending = false;
    au.navPath.clear(); au.navPathIndex = 0; au.navPathGoalCp = -1; au.routeDoneGoal = -1;
    au.navFail = false; au.navDirBlocked = false; au.navDirChk = 0.0f;
    au.localPathValid = false; au.localPath.clear(); au.localPlanCooldown = 0.0f; au.localPlanPending = false;
    au.cachedTargetCpIndex = -1;
    au.apArrived = false; au.forceRepick = false; au.cmMode = 0; au.cmHave = false;
    au.targetReevalTimer = 0.0f;
    checkpointf("SPAWN u%u t=%.2f team=%d pos=%.2f,%.2f,%.2f cp=%s", (unsigned)aiUnitIndex, g_aiClock, au.homeTeam,
                pi.position.m_X, pi.position.m_Y, pi.position.m_Z, spawnCp ? spawnCp->name.c_str() : "(none)");
    checkpointf("MILESTONE 75 - AI unit respawned (team=%d) at real CommandPost \"%s\"",
        au.homeTeam, (spawnCp != nullptr) ? spawnCp->name.c_str() : "(none)");
}

