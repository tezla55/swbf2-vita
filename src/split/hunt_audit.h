#ifndef HUNT_AUDIT_H
#define HUNT_AUDIT_H

enum HuntAuditArm { HUNT_AUDIT_OFF = 0, HUNT_AUDIT_TEAM1, HUNT_AUDIT_TEAM2, HUNT_AUDIT_CLOCK };

struct HuntAuditState
{
    int arm = HUNT_AUDIT_OFF;
    bool parsed = false, started = false, negDone = false, limitHit = false, done = false;
    float t = 0.0f;
    int killerTeam = 1;
    int scriptAtt = -1, scriptDef = -1, celebrity = 0;
    std::string scriptKey = "?", scriptList;
    int limit = 0;
    unsigned kills = 0, points = 0, mismatches = 0, misses = 0;
    float lastReport = 0.0f, nextKill = 0.0f;
};
static HuntAuditState g_huntAudit;

static void HuntAuditParse()
{
    if (g_huntAudit.parsed) return;
    g_huntAudit.parsed = true;
    char tb[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); }
    const char* p = strstr(tb, "huntaudit=");
    if (p == nullptr) return;
    p += strlen("huntaudit=");
    if (strncmp(p, "team1", 5) == 0) { g_huntAudit.arm = HUNT_AUDIT_TEAM1; g_huntAudit.killerTeam = 1; }
    else if (strncmp(p, "team2", 5) == 0) { g_huntAudit.arm = HUNT_AUDIT_TEAM2; g_huntAudit.killerTeam = 2; }
    else if (strncmp(p, "clock", 5) == 0) g_huntAudit.arm = HUNT_AUDIT_CLOCK;
}

static void HuntAuditReadScript()
{
    if (g_missionLuaState == nullptr) return;
    static const char* kProbe =
        "__haAtt = -1 __haDef = -1 __haCeleb = 0 __haKey = '?' __haList = '' "
        "for k, v in pairs(_G) do "
        "  if type(v) == 'table' and type(rawget(v, 'teamATT')) == 'number' and type(v.pointsPerKillATT) == 'number' then "
        "    __haList = __haList .. tostring(k) .. '[att=' .. tostring(v.pointsPerKillATT) .. ',def=' .. tostring(v.pointsPerKillDEF) .. ',cel=' .. tostring(v.isCelebrityDeathmatch) .. '] ' "
        "    __haAtt = v.pointsPerKillATT "
        "    __haDef = v.pointsPerKillDEF or v.pointsPerKillATT "
        "    __haKey = tostring(k) "
        "    if v.isCelebrityDeathmatch == true then __haCeleb = 1 else __haCeleb = 0 end "
        "  end "
        "end";
    if (lua_dostring(g_missionLuaState, kProbe) != 0) { lua_pop(g_missionLuaState, 1); return; }
    lua_getglobal(g_missionLuaState, "__haAtt"); g_huntAudit.scriptAtt = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__haDef"); g_huntAudit.scriptDef = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__haCeleb"); g_huntAudit.celebrity = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__haKey"); const char* key = lua_tostring(g_missionLuaState, -1);
    g_huntAudit.scriptKey = key != nullptr ? key : "?";
    lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__haList"); const char* list = lua_tostring(g_missionLuaState, -1);
    g_huntAudit.scriptList = list != nullptr ? list : "";
    lua_pop(g_missionLuaState, 1);
}

static int HuntAuditLimit()
{
    if (g_huntShowScoreLimit == 2) return AssaultScoreLimitValue();
    if (g_huntShowScoreLimit == 3) return g_uberScoreLimit;
    if (g_huntShowScoreLimit == 1) return HuntOldRule() ? 100 : g_huntScoreLimit;
    return 0;
}

static int HuntAuditAlive(int team)
{
    int n = 0;
    for (const AIUnitState& au : g_aiUnits)
        if (au.life == AI_LIFE_ALIVE && g_placedForScripts != nullptr && au.placedIndex < g_placedForScripts->size()
            && (*g_placedForScripts)[au.placedIndex].team == team) ++n;
    return n;
}

static int HuntAuditVictim(int victimTeam, int skip)
{
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        if ((int)i == skip) continue;
        const AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE || au.vehicle >= 0) continue;
        if (g_placedForScripts == nullptr || au.placedIndex >= g_placedForScripts->size()) continue;
        if ((*g_placedForScripts)[au.placedIndex].team == victimTeam) return (int)i;
    }
    return -1;
}

static int HuntAuditKiller(int team)
{
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
        if (g_aiUnits[i].life == AI_LIFE_ALIVE && g_aiUnits[i].homeTeam == team) return (int)i;
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
        if (g_aiUnits[i].homeTeam == team) return (int)i;
    return -1;
}

static int HuntAuditKill(int victim, int killer, bool byPlayer, const char* why)
{
    if (victim < 0 || g_placedForScripts == nullptr) return -999;
    const PlacedInstance& pi = (*g_placedForScripts)[g_aiUnits[(size_t)victim].placedIndex];
    const int vTeam = pi.team;
    const std::string vClass = pi.unitClass;
    const int before[3] = { 0, GetOrAddTeam(1).score, GetOrAddTeam(2).score };
    const bool pb = g_damageByPlayer; const int pa = g_damageByAi; const char* ps = g_damageSource;
    g_damageByPlayer = byPlayer;
    g_damageByAi = byPlayer ? -2 : killer;
    g_damageSource = "huntaudit";
    ApplyDamageToAIUnit((size_t)victim, 1.0e6f, const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts));
    g_damageByPlayer = pb; g_damageByAi = pa; g_damageSource = ps;
    const int after[3] = { 0, GetOrAddTeam(1).score, GetOrAddTeam(2).score };
    const int delta = after[g_huntAudit.killerTeam] - before[g_huntAudit.killerTeam];
    if (strcmp(why, "same-team") == 0 || strcmp(why, "no-killer") == 0)
    {
        checkpointf("HUNTAUDIT %s: \"%s\" (team %d) killed by %s -> team %d score %d -> %d (delta %+d, expected 0) t=%.2f",
                    why, vClass.c_str(), vTeam,
                    byPlayer ? "the player" : (killer >= 0 ? "an AI of the same team" : "nobody"),
                    g_huntAudit.killerTeam, before[g_huntAudit.killerTeam], after[g_huntAudit.killerTeam], delta, g_aiClock);
        if (delta != 0) ++g_huntAudit.mismatches;
        return delta;
    }
    ++g_huntAudit.kills;
    const int expect = (g_huntAudit.killerTeam == 1 ? g_huntAudit.scriptAtt : g_huntAudit.scriptDef);
    if (delta > 0) g_huntAudit.points += (unsigned)delta;
    checkpointf("HUNTAUDIT kill %u: \"%s\" victim team %d by %s (team %d) script +%d => team %d score %d/%d (delta %+d) t=%.2f",
                g_huntAudit.kills, vClass.c_str(), vTeam,
                byPlayer ? "the player" : "ai", g_huntAudit.killerTeam,
                expect, g_huntAudit.killerTeam, after[g_huntAudit.killerTeam], g_huntAudit.limit, delta, g_aiClock);
    if (expect > 0 && delta != expect) ++g_huntAudit.mismatches;
    return delta;
}

static void HuntAuditTick(float deltaSec)
{
    HuntAuditParse();
    if (g_huntAudit.arm == HUNT_AUDIT_OFF || g_huntAudit.done) return;
    if (g_missionLuaState == nullptr || g_placedForScripts == nullptr || g_aiUnits.size() < 2) return;
    if (g_missionOver) { g_huntAudit.done = true; return; }

    if (!g_huntAudit.started)
    {
        if (g_aiClock < 1.0f) return;
        HuntAuditReadScript();
        g_huntAudit.started = true;
        g_huntAudit.t = g_aiClock;
        g_huntAudit.limit = HuntAuditLimit();
        const TeamInfo& t1 = GetOrAddTeam(1);
        const TeamInfo& t2 = GetOrAddTeam(2);
        checkpointf("HUNTAUDIT setup: mission \"%s\" arm=%s script \"%s\" points ATT=%d DEF=%d celebrity=%d (tables: %s) | "
                    "selector=%d limit=%d hunt option %d pts / %d min (engine answers %d s) | "
                    "assault option %d | teams units %d/%d reinforce %d/%d heroClass \"%s\"/\"%s\" | alive %d/%d | respawn %.2f s",
                    g_map.mission.c_str(),
                    g_huntAudit.arm == HUNT_AUDIT_CLOCK ? "clock" : (g_huntAudit.killerTeam == 1 ? "team1" : "team2"),
                    g_huntAudit.scriptKey.c_str(),
                    g_huntAudit.scriptAtt, g_huntAudit.scriptDef, g_huntAudit.celebrity, g_huntAudit.scriptList.c_str(),
                    g_huntShowScoreLimit, g_huntAudit.limit, HuntOptions().limit, HuntOptions().minutes,
                    (int)(60 * HuntOptions().minutes), AssaultScoreLimitValue(),
                    t1.unitCount, t2.unitCount, t1.reinforcementCount, t2.reinforcementCount,
                    t1.heroClass.empty() ? "-" : t1.heroClass.c_str(), t2.heroClass.empty() ? "-" : t2.heroClass.c_str(),
                    HuntAuditAlive(1), HuntAuditAlive(2), (double)REAL_SPAWN_DELAY_BASE);
        if (g_huntAudit.arm == HUNT_AUDIT_CLOCK)
            checkpointf("HUNTAUDIT clock: celebrity=%d -> ObjectiveTDM:GetGameTimeLimit() %s (T1 shipped script); the engine's clock answer is %d s",
                        g_huntAudit.celebrity, g_huntAudit.celebrity ? "returns 0 - no clock by data" : "arms the loseTimer",
                        (int)(60 * HuntOptions().minutes));
    }

    g_huntAudit.t = g_aiClock;

    if (g_huntAudit.arm == HUNT_AUDIT_CLOCK)
    {
        if (g_aiClock >= g_huntAudit.lastReport + 10.0f)
        {
            g_huntAudit.lastReport = g_aiClock;
            checkpointf("HUNTAUDIT clock t=%.1f: scores %d/%d, limit %d, alive %d/%d",
                        g_aiClock, GetOrAddTeam(1).score, GetOrAddTeam(2).score, g_huntAudit.limit,
                        HuntAuditAlive(1), HuntAuditAlive(2));
        }
        return;
    }

    if (g_aiClock < 2.0f) return;
    const int victimTeam = 3 - g_huntAudit.killerTeam;

    if (!g_huntAudit.negDone)
    {
        g_huntAudit.negDone = true;
        const int sameVictim = HuntAuditVictim(g_huntAudit.killerTeam, -1);
        const int sameKiller = (g_huntAudit.killerTeam == 1) ? -1 : HuntAuditKiller(g_huntAudit.killerTeam);
        if (sameVictim >= 0) HuntAuditKill(sameVictim, sameKiller, g_huntAudit.killerTeam == 1, "same-team");
        const int suicVictim = HuntAuditVictim(victimTeam, -1);
        if (suicVictim >= 0) HuntAuditKill(suicVictim, -2, false, "no-killer");
        g_huntAudit.nextKill = g_aiClock + 1.0f;
        return;
    }
    if (g_aiClock < g_huntAudit.nextKill) return;

    if (!g_huntAudit.limitHit && g_huntAudit.limit > 0 && GetOrAddTeam(g_huntAudit.killerTeam).score >= g_huntAudit.limit)
        g_huntAudit.limitHit = true;
    if (g_huntAudit.limitHit)
    {
        return;
    }

    int victim = HuntAuditVictim(victimTeam, -1);
    int killer = (g_huntAudit.killerTeam == 1) ? -1 : HuntAuditKiller(g_huntAudit.killerTeam);
    if (victim < 0)
    {
        if (g_aiClock >= g_huntAudit.lastReport + 15.0f)
        {
            g_huntAudit.lastReport = g_aiClock;
            checkpointf("HUNTAUDIT waiting t=%.1f: no live team %d victim (%u kill(s), score %d/%d, alive %d/%d)",
                        g_aiClock, victimTeam, g_huntAudit.kills, GetOrAddTeam(g_huntAudit.killerTeam).score,
                        g_huntAudit.limit, HuntAuditAlive(1), HuntAuditAlive(2));
        }
        return;
    }
    HuntAuditKill(victim, killer, g_huntAudit.killerTeam == 1, "score");
}
#endif
