#ifndef CONQUEST_AUDIT_H
#define CONQUEST_AUDIT_H

enum ConAuditArm
{
    CON_AUDIT_OFF = 0,
    CON_AUDIT_CAPTURE,
    CON_AUDIT_ALL,
    CON_AUDIT_TICKETS,
    CON_AUDIT_CLOCK
};

struct ConAuditState
{
    int arm = CON_AUDIT_OFF;
    int team = 1;
    bool parsed = false, started = false, done = false;
    bool phaseA = true;
    bool phaseALogged = false, phaseBStart = false;
    bool allCaptured = false, countdownLogged = false;
    bool cancelLogged = false;
    bool killPhaseDone = false;
    int killTarget = 5;
    float t = 0.0f;
    float tPhase = 0.0f;
    float tMeasure = 0.0f;
    float tAllCaptured = 0.0f;
    float nextLog = 0.0f, nextKill = 0.0f, nextTick = 0.0f;
    int targetsA[64] = {}, nA = 0;
    int targetsB = -1;
    int bleedTeam = 2;
    int c0 = 0, d0 = 0;
    int p0 = 0;
    int playerDeaths = 0;
    bool playerWasAlive = true;
    int lastVictimCount = 0;
    unsigned kills = 0, killMismatch = 0, deathCount = 0;
    bool killPlayer = false;
    unsigned cpsTotal = 0, cpsMine = 0, cpsTheirs = 0, cpsNeutral = 0;
    int totalBleed = 0, bleedPoints = 0, threshold = 0;
    std::vector<char> wasAlive;
    std::vector<std::string> scriptPosts;
    int scriptAtt = -1, scriptDef = -1;
    std::string scriptKey = "?";
    int optionMinutes = 0, optionMult = 100;
};

static ConAuditState g_conAudit;
static void ConquestAuditParse();

static bool ConquestAuditParkPlayer()
{
    ConquestAuditParse();
    return g_conAudit.arm == CON_AUDIT_CAPTURE || g_conAudit.arm == CON_AUDIT_TICKETS;
}

static void ConquestAuditParse()
{
    if (g_conAudit.parsed) return;
    g_conAudit.parsed = true;
    char tb[1024] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); }
    const char* p = strstr(tb, "conquestaudit=");
    if (p == nullptr) return;
    p += strlen("conquestaudit=");
    if (strncmp(p, "capture1", 8) == 0) { g_conAudit.arm = CON_AUDIT_CAPTURE; g_conAudit.team = 1; }
    else if (strncmp(p, "capture2", 8) == 0) { g_conAudit.arm = CON_AUDIT_CAPTURE; g_conAudit.team = 2; }
    else if (strncmp(p, "all1", 4) == 0) { g_conAudit.arm = CON_AUDIT_ALL; g_conAudit.team = 1; }
    else if (strncmp(p, "all2", 4) == 0) { g_conAudit.arm = CON_AUDIT_ALL; g_conAudit.team = 2; }
    else if (strncmp(p, "tickets1", 8) == 0) { g_conAudit.arm = CON_AUDIT_TICKETS; g_conAudit.team = 1; }
    else if (strncmp(p, "tickets2", 8) == 0) { g_conAudit.arm = CON_AUDIT_TICKETS; g_conAudit.team = 2; }
    else if (strncmp(p, "clock", 5) == 0) { g_conAudit.arm = CON_AUDIT_CLOCK; g_conAudit.team = 1; }
    g_conAudit.bleedTeam = 3 - g_conAudit.team;
}

static int ConAuditCpValue(int team)
{
    if (team < 0 || (size_t)team >= g_teams.size()) return 0;
    auto it = g_cpBleedValueByFaction.find(g_teams[(size_t)team].name);
    return it == g_cpBleedValueByFaction.end() ? 0 : (int)(it->second + 0.5f);
}

static void ConAuditReadScriptPosts()
{
    g_conAudit.scriptPosts.clear();
    if (g_missionLuaState == nullptr) return;
    static const char* kProbe =
        "__caList = '' "
        "if __caObj and __caObj.commandPosts then for i, cp in pairs(__caObj.commandPosts) do __caList = __caList .. cp.name .. ',' end end";
    if (lua_dostring(g_missionLuaState, kProbe) != 0) { lua_pop(g_missionLuaState, 1); return; }
    lua_getglobal(g_missionLuaState, "__caList"); const char* list = lua_tostring(g_missionLuaState, -1);
    lua_pop(g_missionLuaState, 1);
    if (list == nullptr) return;
    std::string s(list), cur;
    for (char ch : s)
    {
        if (ch == ',') { if (!cur.empty()) g_conAudit.scriptPosts.push_back(cur); cur.clear(); }
        else cur += (char)tolower((unsigned char)ch);
    }
    if (!cur.empty()) g_conAudit.scriptPosts.push_back(cur);
}
static int ConAuditPostIndex(const std::string& name)
{
    for (size_t i = 0; i < g_commandPosts.size(); ++i)
        if (strcasecmp(g_commandPosts[i].name.c_str(), name.c_str()) == 0) return (int)i;
    return -1;
}
static bool ConAuditInScript(int idx)
{
    if (idx < 0 || (size_t)idx >= g_commandPosts.size()) return false;
    for (const std::string& n : g_conAudit.scriptPosts)
        if (strcasecmp(n.c_str(), g_commandPosts[(size_t)idx].name.c_str()) == 0) return true;
    return false;
}

static int ConAuditTotalBleed(int team)
{
    int total = 0;
    for (size_t i = 0; i < g_conAudit.scriptPosts.size(); ++i) total += ConAuditCpValue(team);
    return total;
}
static int ConAuditBleedPoints(int team)
{
    int pts = 0;
    for (const std::string& n : g_conAudit.scriptPosts)
    {
        const int idx = ConAuditPostIndex(n);
        if (idx < 0) continue;
        const CommandPostState& cp = g_commandPosts[(size_t)idx];
        if (cp.team == 3 - team) pts += ConAuditCpValue(cp.team);
    }
    return pts;
}

static void ConAuditCensus()
{
    g_conAudit.cpsTotal = (unsigned)g_conAudit.scriptPosts.size();
    g_conAudit.cpsMine = g_conAudit.cpsTheirs = g_conAudit.cpsNeutral = 0;
    for (const std::string& n : g_conAudit.scriptPosts)
    {
        const int idx = ConAuditPostIndex(n);
        if (idx < 0) continue;
        const CommandPostState& cp = g_commandPosts[(size_t)idx];
        if (cp.team == g_conAudit.team) ++g_conAudit.cpsMine;
        else if (cp.team == 3 - g_conAudit.team) ++g_conAudit.cpsTheirs;
        else ++g_conAudit.cpsNeutral;
    }
}

static int ConAuditCount(int team)
{
    if (team < 0 || (size_t)team >= g_teams.size()) return -1;
    return g_teams[(size_t)team].reinforcementCount;
}

static void ConAuditReadScript()
{
    if (g_missionLuaState == nullptr) return;
    static const char* kProbe =
        "__caAtt = -1 __caDef = -1 __caKey = '?' __caObj = nil "
        "for k, v in pairs(_G) do "
        "  if type(v) == 'table' and type(rawget(v, 'teamATT')) == 'number' and rawget(v, 'commandPosts') ~= nil then "
        "    __caAtt = v.teamATT __caDef = v.teamDEF or (3 - v.teamATT) __caKey = tostring(k) __caObj = v "
        "  end "
        "end";
    if (lua_dostring(g_missionLuaState, kProbe) != 0) { lua_pop(g_missionLuaState, 1); return; }
    lua_getglobal(g_missionLuaState, "__caAtt"); g_conAudit.scriptAtt = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__caDef"); g_conAudit.scriptDef = (int)lua_tonumber(g_missionLuaState, -1); lua_pop(g_missionLuaState, 1);
    lua_getglobal(g_missionLuaState, "__caKey"); const char* key = lua_tostring(g_missionLuaState, -1);
    g_conAudit.scriptKey = key != nullptr ? key : "?";
    lua_pop(g_missionLuaState, 1);
}

static int ConAuditUnitOfTeam(int team, int skipOrdinal, bool allowVehicle = false)
{
    if (g_placedForScripts == nullptr) return -1;
    int seen = 0;
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE) continue;
        if (!allowVehicle && au.vehicle >= 0) continue;
        if (au.placedIndex >= g_placedForScripts->size()) continue;
        if ((*g_placedForScripts)[au.placedIndex].team != team) continue;
        if (seen++ == skipOrdinal) return (int)i;
    }
    return -1;
}

static int ConAuditHoldPost(const CommandPostState& cp, int team, int perPost, int ordinalStart, std::vector<PlacedInstance>& placed){
    if (!cp.hasCaptureRegion || g_placedForScripts == nullptr) return 0;
    const float lo = cp.captureRegionPos.m_Y - cp.captureRegionSize.m_Y + 0.2f;
    const float hi = cp.captureRegionPos.m_Y + cp.captureRegionSize.m_Y - 0.2f;
    const float px = cp.captureRegionPos.m_X, pz = cp.captureRegionPos.m_Z, py = cp.captureRegionPos.m_Y;
    float y = fmaxf(py, cp.position.m_Y) + 0.35f;
    if (hi > lo) y = fminf(fmaxf(y, lo), hi);
    int moved = 0;
    for (int k = 0; k < perPost; ++k)
    {
        const int ai = ConAuditUnitOfTeam(team, ordinalStart + k);
        if (ai < 0) break;
        const size_t pi = g_aiUnits[(size_t)ai].placedIndex;
        placed[pi].position = Vector3(px + 0.4f * (float)k, y, pz + 0.3f * (float)k);
        ++moved;
    }
    return moved;
}

static int ConAuditAvail(int team)
{
    int avail = 0;
    for (const AIUnitState& au : g_aiUnits)
        if (au.life == AI_LIFE_ALIVE && au.vehicle < 0 && g_placedForScripts != nullptr &&
            au.placedIndex < g_placedForScripts->size() && (*g_placedForScripts)[au.placedIndex].team == team) ++avail;
    return avail;
}

static int ConAuditHold(const std::vector<int>& targets, std::vector<PlacedInstance>& placed)
{
    if (targets.empty()) return 0;
    std::vector<int> units;
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE || au.vehicle >= 0 || g_placedForScripts == nullptr) continue;
        if (au.placedIndex >= g_placedForScripts->size()) continue;
        if ((*g_placedForScripts)[au.placedIndex].team != g_conAudit.team) continue;
        units.push_back((int)i);
    }
    const int n = (int)targets.size();
    int placedCount = 0;
    for (int k = 0; k < (int)units.size(); ++k)
    {
        const int ti = k % n;
        const int idx = targets[(size_t)ti];
        if (idx < 0 || (size_t)idx >= g_commandPosts.size()) continue;
        if (k >= n && placedCount >= n * 3) break;
        ConAuditHoldPost(g_commandPosts[(size_t)idx], g_conAudit.team, 1, k, placed);
        ++placedCount;
    }
    return placedCount;
}

static Vector3 ConAuditCorralPoint()
{
    float sx = 0.0f, sz = 0.0f, sy = 0.0f; int n = 0;
    for (const std::string& name : g_conAudit.scriptPosts)
    {
        const int idx = ConAuditPostIndex(name);
        if (idx < 0) continue;
        sx += g_commandPosts[(size_t)idx].position.m_X;
        sy = g_commandPosts[(size_t)idx].position.m_Y;
        sz += g_commandPosts[(size_t)idx].position.m_Z;
        ++n;
    }
    if (n == 0) return Vector3(0.0f, 200.0f, 0.0f);
    return Vector3(sx / (float)n, sy + 60.0f, sz / (float)n);
}

static void ConAuditEvictTeam(std::vector<PlacedInstance>& placed, int team)
{
    const Vector3 corral = ConAuditCorralPoint();
    for (AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.vehicle >= 0) continue;
        if (au.placedIndex >= placed.size() || placed[au.placedIndex].team != team) continue;
        placed[au.placedIndex].position = corral;
    }
}
static void ConAuditEvictEnemy(std::vector<PlacedInstance>& placed) { ConAuditEvictTeam(placed, 3 - g_conAudit.team); }

static void ConAuditEvictTeamFromPosts(std::vector<PlacedInstance>& placed, int team)
{
    for (AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.vehicle >= 0) continue;
        if (au.placedIndex >= placed.size() || placed[au.placedIndex].team != team) continue;
        for (const CommandPostState& cp : g_commandPosts)
        {
            if (!cp.hasCaptureRegion) continue;
            if (!PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, placed[au.placedIndex].position)) continue;
            placed[au.placedIndex].position = Vector3(placed[au.placedIndex].position.m_X,
                                                      cp.captureRegionPos.m_Y + cp.captureRegionSize.m_Y + 8.0f,
                                                      placed[au.placedIndex].position.m_Z);
            break;
        }
    }
}

static void ConAuditEvictTeamFromNonTargets(std::vector<PlacedInstance>& placed, int team, const std::vector<int>& keep)
{
    for (AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.vehicle >= 0) continue;
        if (au.placedIndex >= placed.size() || placed[au.placedIndex].team != team) continue;
        for (size_t ci = 0; ci < g_commandPosts.size(); ++ci)
        {
            const CommandPostState& cp = g_commandPosts[ci];
            if (!cp.hasCaptureRegion) continue;
            if (!PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, placed[au.placedIndex].position)) continue;
            bool keepIt = false;
            for (int k : keep) if (k == (int)ci) keepIt = true;
            if (keepIt) break;
            placed[au.placedIndex].position = ConAuditCorralPoint();
            break;
        }
    }
}

static void ConAuditPlanA()
{
    const int total = g_conAudit.totalBleed;
    const int half = total / 2;
    std::vector<int> order;
    for (const std::string& n : g_conAudit.scriptPosts)
    {
        const int idx = ConAuditPostIndex(n);
        if (idx < 0) continue;
        if (g_commandPosts[(size_t)idx].team != g_conAudit.team && g_commandPosts[(size_t)idx].hasCaptureRegion) order.push_back(idx);
    }
    std::stable_sort(order.begin(), order.end(), [](int a, int b) {
        const int ta = g_commandPosts[(size_t)a].team, tb = g_commandPosts[(size_t)b].team;
        return (ta == 0) > (tb == 0);
    });
    g_conAudit.nA = 0;
    int pts = g_conAudit.bleedPoints;
    for (int idx : order)
    {
        if (g_conAudit.nA >= 64) break;
        const int v = ConAuditCpValue(g_conAudit.team);
        if (pts + v > half) break;
        g_conAudit.targetsA[g_conAudit.nA++] = idx;
        pts += v;
        g_conAudit.targetsB = idx;
    }
    g_conAudit.targetsB = -1;
    int pts2 = g_conAudit.bleedPoints;
    for (int i = 0; i < g_conAudit.nA; ++i) pts2 += ConAuditCpValue(g_conAudit.team);
    for (int idx : order)
    {
        bool already = false;
        for (int i = 0; i < g_conAudit.nA; ++i) if (g_conAudit.targetsA[i] == idx) already = true;
        if (already) continue;
        if (pts2 + ConAuditCpValue(g_conAudit.team) > half) { g_conAudit.targetsB = idx; break; }
        pts2 += ConAuditCpValue(g_conAudit.team);
    }
}

static std::vector<int> ConAuditTargetsA()
{
    std::vector<int> v;
    for (int i = 0; i < g_conAudit.nA; ++i) v.push_back(g_conAudit.targetsA[i]);
    return v;
}

static bool ConAuditKill(int victim, int killer, bool byPlayer, const char* why, std::vector<PlacedInstance>& placed)
{
    if (victim < 0 || g_placedForScripts == nullptr) return false;
    const PlacedInstance& pi = (*g_placedForScripts)[g_aiUnits[(size_t)victim].placedIndex];
    const int vTeam = pi.team;
    const int before = ConAuditCount(vTeam);
    const bool pb = g_damageByPlayer; const int pa = g_damageByAi; const char* ps = g_damageSource;
    g_damageByPlayer = byPlayer;
    g_damageByAi = byPlayer ? -2 : killer;
    g_damageSource = "conquestaudit";
    ApplyDamageToAIUnit((size_t)victim, 1.0e7f, placed);
    g_damageByPlayer = pb; g_damageByAi = pa; g_damageSource = ps;
    const int after = ConAuditCount(vTeam);
    const int delta = after - before;
    checkpointf("CONQUESTAUDIT kill %u (%s): \"%s\" team %d by %s (team %d) reinforcements %d -> %d (delta %+d, the shipped -1 rule) t=%.2f",
                ++g_conAudit.kills, why, pi.unitClass.c_str(), vTeam,
                byPlayer ? "the player" : "an AI", g_conAudit.team, before, after, delta, g_aiClock);
    if (delta != -1) ++g_conAudit.killMismatch;
    return true;
}

static void ConAuditProbeScript()
{
    if (g_missionLuaState == nullptr) return;
    static const char* kProbe =
        "__caDbg = '' "
        "if __caObj and __caObj.commandPosts then for i, cp in pairs(__caObj.commandPosts) do "
        "  __caDbg = __caDbg .. cp.name .. '=t' .. tostring(GetObjectTeam(cp.name)) .. '/v' .. tostring(GetCommandPostBleedValue(cp.name, 1)) .. ',' .. tostring(GetCommandPostBleedValue(cp.name, 2)) .. ' ' "
        "end end "
        "__caTotal1 = __caObj and __caObj.totalBleedValue and __caObj.totalBleedValue[1] or -1 "
        "__caTotal2 = __caObj and __caObj.totalBleedValue and __caObj.totalBleedValue[2] or -1";
    if (lua_dostring(g_missionLuaState, kProbe) != 0) { lua_pop(g_missionLuaState, 1); return; }
    lua_getglobal(g_missionLuaState, "__caDbg"); const char* dbg = lua_tostring(g_missionLuaState, -1);
    lua_getglobal(g_missionLuaState, "__caTotal1"); const int tot1 = (int)lua_tonumber(g_missionLuaState, -1);
    lua_getglobal(g_missionLuaState, "__caTotal2"); const int tot2 = (int)lua_tonumber(g_missionLuaState, -1);
    checkpointf("CONQUESTAUDIT script probe: %s | totalBleedValue 1/2 = %d/%d", dbg != nullptr ? dbg : "?", tot1, tot2);
    lua_pop(g_missionLuaState, 3);
}

static void ConAuditSetupLog()
{
    ConAuditCensus();
    g_conAudit.totalBleed = ConAuditTotalBleed(g_conAudit.team);
    g_conAudit.bleedPoints = ConAuditBleedPoints(g_conAudit.team);
    const int half = g_conAudit.totalBleed / 2;
    g_conAudit.threshold = half + 1;
    std::string cps;
    for (const CommandPostState& cp : g_commandPosts)
    {
        cps += " " + cp.name + "=t" + std::to_string(cp.team) + (cp.hasCaptureRegion ? "" : "(noRegion)");
    }
    const TeamInfo& t1 = GetOrAddTeam(1);
    const TeamInfo& t2 = GetOrAddTeam(2);
    checkpointf("CONQUESTAUDIT setup: mission \"%s\" arm=%s team %d objective \"%s\" teamATT/DEF %d/%d | posts %u (%u mine, %u theirs, %u neutral):%s",
                g_map.mission.c_str(),
                g_conAudit.arm == CON_AUDIT_CAPTURE ? "capture" : (g_conAudit.arm == CON_AUDIT_ALL ? "all" :
                (g_conAudit.arm == CON_AUDIT_TICKETS ? "tickets" : "clock")),
                g_conAudit.team, g_conAudit.scriptKey.c_str(), g_conAudit.scriptAtt, g_conAudit.scriptDef,
                g_conAudit.cpsTotal, g_conAudit.cpsMine, g_conAudit.cpsTheirs, g_conAudit.cpsNeutral, cps.c_str());
    checkpointf("CONQUESTAUDIT setup: reinforcements %d/%d (starting %d/%d), units %d/%d | CP bleed value %d each, total %d, bleed starts above %d points (ObjectiveConquest.lua:40,138) | CON option %d min / mult %d%% (engine clock %d s)",
                t1.reinforcementCount, t2.reinforcementCount, t1.startingReinforcementCount, t2.startingReinforcementCount,
                t1.unitCount, t2.unitCount,
                ConAuditCpValue(g_conAudit.team), g_conAudit.totalBleed, g_conAudit.threshold,
                g_conAudit.optionMinutes, g_conAudit.optionMult, 60 * g_conAudit.optionMinutes);
    int placed1 = 0, placed2 = 0;
    if (g_placedForScripts != nullptr)
        for (const PlacedInstance& pi : *g_placedForScripts)
        {
            if (pi.isVehicle) continue;
            if (pi.team == 1) ++placed1; else if (pi.team == 2) ++placed2;
        }
    checkpointf("CONQUESTAUDIT setup: GetNumTeamMembersAlive old answer (placed) %d/%d, T1d answer (SetUnitCount) %d/%d",
                placed1, placed2, t1.unitCount, t2.unitCount);
    if (g_conAudit.arm == CON_AUDIT_CAPTURE || g_conAudit.arm == CON_AUDIT_ALL)
        checkpointf("CONQUESTAUDIT rig choice: our units are stood in the shipped capture region, the enemy team's on-foot units are pushed just outside it - no post's team, no score and no timer is written by the rig");
    if (g_conAudit.arm == CON_AUDIT_TICKETS)
        checkpointf("CONQUESTAUDIT rig choice: both teams' on-foot units are kept out of the capture regions so no post changes hands and the ticket count is the only variable; no post's team, no score and no timer is written by the rig");
    int noRegion = 0;
    for (const CommandPostState& cp : g_commandPosts) if (!cp.hasCaptureRegion) ++noRegion;
    if (noRegion > 0) checkpointf("CONQUESTAUDIT setup: %d post(s) have no capture region (UpdateCommandPost ignores them)", noRegion);
    {
        float os = 0.0f; bool run = false;
        const int oev = HudObjectiveTimerEvent(os, run);
        checkpointf("CONQUESTAUDIT setup: the shipped loseTimer/ShowTimer slot: event=%d value=%.1f running=%d (0 = no CON clock armed)",
                    oev, os, (int)run);
    }
}

static void ConquestAuditTick(float deltaSec, std::vector<PlacedInstance>& placed)
{
    ConquestAuditParse();
    if (g_conAudit.arm == CON_AUDIT_OFF || g_conAudit.done) return;
    if (g_missionLuaState == nullptr || g_placedForScripts == nullptr || g_commandPosts.empty()) return;
    if (g_missionOver)
    {
        if (!g_conAudit.done)
        {
            g_conAudit.done = true;
            ConAuditCensus();
            checkpointf("CONQUESTAUDIT END: missionOver winner %d (arm team %d) at t=%.2f, posts mine %u theirs %u neutral %u, reinforcements %d/%d, kills %u",
                        g_missionWinningTeam, g_conAudit.team, g_aiClock, g_conAudit.cpsMine, g_conAudit.cpsTheirs,
                        g_conAudit.cpsNeutral, ConAuditCount(1), ConAuditCount(2), g_conAudit.kills);
        }
        return;
    }

    if (g_conAudit.wasAlive.size() != g_aiUnits.size()) g_conAudit.wasAlive.assign(g_aiUnits.size(), 1);
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const char now = (g_aiUnits[i].life == AI_LIFE_ALIVE) ? 1 : 0;
        if (g_conAudit.wasAlive[i] && !now && g_placedForScripts != nullptr && g_aiUnits[i].placedIndex < g_placedForScripts->size()
            && (*g_placedForScripts)[g_aiUnits[i].placedIndex].team == g_conAudit.bleedTeam)
            ++g_conAudit.deathCount;
        g_conAudit.wasAlive[i] = now;
    }
    if (g_conAudit.bleedTeam == g_playerTeamForScripts)
    {
        const bool pa = g_playerAliveForAI;
        if (g_conAudit.playerWasAlive && !pa) ++g_conAudit.playerDeaths;
        g_conAudit.playerWasAlive = pa;
    }

    if (!g_conAudit.started)
    {
        if (g_aiClock < 1.0f) return;
        ConAuditReadScript();
        ConAuditReadScriptPosts();
        g_conAudit.started = true;
        g_conAudit.t = g_aiClock;
        g_conAudit.tPhase = g_aiClock;
        g_conAudit.tMeasure = g_aiClock;
        g_conAudit.nextLog = g_aiClock + 10.0f;
        g_conAudit.optionMinutes = ConOptionClockMinutes();
        g_conAudit.optionMult = ConOptionReinforcementMult();
        ConAuditSetupLog();
        if (g_conAudit.arm == CON_AUDIT_CAPTURE)
        {
            ConAuditPlanA();
            checkpointf("CONQUESTAUDIT capture: phase A holds %d post(s) (<= half: %d of %d points); the next post to take is index %d",
                        g_conAudit.nA, g_conAudit.bleedPoints + g_conAudit.nA * ConAuditCpValue(g_conAudit.team),
                        g_conAudit.totalBleed, g_conAudit.targetsB);
            if (g_conAudit.targetsB < 0)
                checkpointf("CONQUESTAUDIT capture: FAIL - no post can push the bleeding team over the threshold (all owned already?)");
        }
    }
    g_conAudit.t = g_aiClock;

    switch (g_conAudit.arm)
    {
    case CON_AUDIT_CAPTURE:
    {
        std::vector<int> targets = ConAuditTargetsA();
        if (g_conAudit.phaseBStart && g_conAudit.targetsB >= 0) targets.push_back(g_conAudit.targetsB);
        ConAuditEvictEnemy(placed);
        ConAuditEvictTeamFromNonTargets(placed, g_conAudit.team, targets);
        ConAuditHold(targets, placed);

        if (!g_conAudit.phaseALogged)
        {
            bool ok = true;
            for (int i = 0; i < g_conAudit.nA; ++i)
                if (g_commandPosts[(size_t)g_conAudit.targetsA[i]].team != g_conAudit.team) ok = false;
            if (ok)
            {
                g_conAudit.phaseALogged = true;
                g_conAudit.tMeasure = g_aiClock;
                g_conAudit.c0 = ConAuditCount(g_conAudit.bleedTeam);
                g_conAudit.d0 = (int)g_conAudit.deathCount;
                g_conAudit.p0 = g_conAudit.playerDeaths;
                ConAuditCensus();
                g_conAudit.bleedPoints = ConAuditBleedPoints(g_conAudit.bleedTeam);
                checkpointf("CONQUESTAUDIT capture t=%.2f: phase A done - team %d owns %u post(s), bleeding team %d has %d of %d points (threshold > %d) - NO BLEED expected | reinforcements %d, deaths %d",
                            g_aiClock, g_conAudit.team, g_conAudit.cpsMine, g_conAudit.bleedTeam,
                            ConAuditBleedPoints(g_conAudit.bleedTeam), ConAuditTotalBleed(g_conAudit.bleedTeam),
                            ConAuditTotalBleed(g_conAudit.bleedTeam) / 2, g_conAudit.c0, g_conAudit.d0);
                ConAuditProbeScript();
            }
            break;
        }
        if (!g_conAudit.phaseBStart)
        {
            if (g_aiClock - g_conAudit.tMeasure >= 12.0f)
            {
                const int c1 = ConAuditCount(g_conAudit.bleedTeam);
                const int deaths = (int)g_conAudit.deathCount - g_conAudit.d0 + g_conAudit.playerDeaths - g_conAudit.p0;
                const int lost = g_conAudit.c0 - c1;
                checkpointf("CONQUESTAUDIT capture t=%.2f: under-half window %.1f s - team %d reinforcements %d -> %d (deaths %d, script losses %d) - %s",
                            g_aiClock, g_aiClock - g_conAudit.tMeasure, g_conAudit.bleedTeam, g_conAudit.c0, c1, deaths, lost - deaths,
                            (lost - deaths) == 0 ? "PASS (no bleed below half)" : "FAIL (bled below half)");
                if (g_conAudit.targetsB >= 0)
                {
                    g_conAudit.phaseBStart = true;
                    g_conAudit.tPhase = g_aiClock;
                    checkpointf("CONQUESTAUDIT capture t=%.2f: capturing post index %d (\"%s\", team %d) to cross the threshold",
                                g_aiClock, g_conAudit.targetsB, g_commandPosts[(size_t)g_conAudit.targetsB].name.c_str(),
                                g_commandPosts[(size_t)g_conAudit.targetsB].team);
                }
                else
                {
                    checkpointf("CONQUESTAUDIT capture t=%.2f: N/A - no CAPTURABLE post can push the bleeding team over the threshold (data: all remaining posts have no capture region)", g_aiClock);
                    g_conAudit.done = true;
                }
            }
            break;
        }
        if (!g_conAudit.allCaptured)
        {
            const int ptsNow = ConAuditBleedPoints(g_conAudit.bleedTeam);
            if (ptsNow > ConAuditTotalBleed(g_conAudit.bleedTeam) / 2)
            {
                g_conAudit.allCaptured = true;
                g_conAudit.tMeasure = g_aiClock;
                g_conAudit.c0 = ConAuditCount(g_conAudit.bleedTeam);
                g_conAudit.d0 = (int)g_conAudit.deathCount;
                g_conAudit.p0 = g_conAudit.playerDeaths;
                ConAuditCensus();
                checkpointf("CONQUESTAUDIT capture t=%.2f: over half - team %d owns %u post(s), bleeding team %d now has %d of %d points (> %d) | reinforcements %d, deaths %d",
                            g_aiClock, g_conAudit.team, g_conAudit.cpsMine, g_conAudit.bleedTeam,
                            ptsNow, ConAuditTotalBleed(g_conAudit.bleedTeam),
                            ConAuditTotalBleed(g_conAudit.bleedTeam) / 2, g_conAudit.c0, g_conAudit.d0);
            }
            else if (g_aiClock - g_conAudit.tPhase > 120.0f)
            {
                checkpointf("CONQUESTAUDIT capture t=%.2f: FAIL - 120 s on the phase-B post and the bleeding team still has %d of %d points", g_aiClock, ptsNow, ConAuditTotalBleed(g_conAudit.bleedTeam));
                g_conAudit.done = true;
            }
            break;
        }
        if (g_aiClock - g_conAudit.tMeasure >= 33.0f)
        {
            const int c1 = ConAuditCount(g_conAudit.bleedTeam);
            const int deaths = (int)g_conAudit.deathCount - g_conAudit.d0 + g_conAudit.playerDeaths - g_conAudit.p0;
            const int lost = g_conAudit.c0 - c1;
            const float scriptLoss = (float)(lost - deaths);
            const float rate = scriptLoss / (g_aiClock - g_conAudit.tMeasure);
            const float want = 1.0f / 3.0f;
            const bool pass = fabsf(rate - want) <= (want * 0.35f);
            checkpointf("CONQUESTAUDIT capture t=%.2f: BLEED window %.1f s - team %d reinforcements %d -> %d (deaths %d) = %.2f script losses = %.4f/s vs ObjectiveConquest defaultBleedRate %.4f - %s (ticks %d, one tick = 3.0 s)",
                        g_aiClock, g_aiClock - g_conAudit.tMeasure, g_conAudit.bleedTeam, g_conAudit.c0, c1, deaths,
                        scriptLoss, rate, want, pass ? "PASS" : "FAIL", (int)(scriptLoss + 0.5f));
            g_conAudit.done = true;
        }
        break;
    }
    case CON_AUDIT_ALL:
    {
        if (!g_conAudit.allCaptured && !g_conAudit.cancelLogged)
        {
            int stuck = -1;
            bool capturableAllOurs = true;
            for (const std::string& n : g_conAudit.scriptPosts)
            {
                const int ci = ConAuditPostIndex(n);
                if (ci < 0) continue;
                const CommandPostState& cp = g_commandPosts[(size_t)ci];
                if (!cp.hasCaptureRegion) { if (cp.team != g_conAudit.team) stuck = ci; }
                else if (cp.team != g_conAudit.team) capturableAllOurs = false;
            }
            if (capturableAllOurs && stuck >= 0)
            {
                g_conAudit.cancelLogged = true;
                g_conAudit.done = true;
                checkpointf("CONQUESTAUDIT all t=%.2f: every CAPTURABLE post is team %d, but \"%s\" is team %d with no capture region - the shipped UpdateState keeps winningTeam 0 (R11 cancel), so NO countdown is the correct result",
                            g_aiClock, g_conAudit.team, g_commandPosts[(size_t)stuck].name.c_str(), g_commandPosts[(size_t)stuck].team);
                break;
            }
        }
        std::vector<int> all;
        for (const std::string& n : g_conAudit.scriptPosts)
        {
            const int idx = ConAuditPostIndex(n);
            if (idx >= 0) all.push_back(idx);
        }
        const int avail = ConAuditAvail(g_conAudit.team);
        if (!g_conAudit.allCaptured && avail < (int)all.size())
        {
            if (g_aiClock >= g_conAudit.nextLog)
            {
                g_conAudit.nextLog = g_aiClock + 10.0f;
                checkpointf("CONQUESTAUDIT all t=%.2f: waiting - %d live unit(s) for %u posts (one holder per post is needed)",
                            g_aiClock, avail, g_conAudit.cpsTotal);
            }
            break;
        }
        ConAuditEvictEnemy(placed);
        ConAuditHold(all, placed);
        ConAuditCensus();
        if (!g_conAudit.allCaptured && g_conAudit.cpsMine == g_conAudit.cpsTotal && g_conAudit.cpsTotal > 0)
        {
            g_conAudit.allCaptured = true;
            g_conAudit.tAllCaptured = g_aiClock;
            float secs = 0.0f; bool running = false;
            const int ev = HudTimerEvent(g_conAudit.team, secs, running);
            checkpointf("CONQUESTAUDIT all t=%.2f: team %d owns ALL %u post(s) - the shipped UpdateState starts its %d s defeat timer now | HUD slot event=%s value=%.1f running=%d team=%d",
                        g_aiClock, g_conAudit.team, g_conAudit.cpsTotal, 20, ev > 0 ? "victorytimer" : (ev < 0 ? "defeattimer" : "none"),
                        secs, (int)running, g_hudTimerSlot.team);
        }
        if (g_conAudit.allCaptured)
        {
            if (g_aiClock >= g_conAudit.nextLog)
            {
                g_conAudit.nextLog = g_aiClock + 2.0f;
                float secs = 0.0f; bool running = false;
                const int ev = HudTimerEvent(g_conAudit.team, secs, running);
                checkpointf("CONQUESTAUDIT all t=%.2f: %.1f s since the last post flipped, defeat timer %.1f running=%d event=%s",
                            g_aiClock, g_aiClock - g_conAudit.tAllCaptured, secs, (int)running,
                            ev > 0 ? "victorytimer" : (ev < 0 ? "defeattimer" : "none"));
            }
        }
        break;
    }
    case CON_AUDIT_TICKETS:
    {
        const int victimTeam = 3 - g_conAudit.team;
        for (AIUnitState& au : g_aiUnits)
        {
            if (au.life != AI_LIFE_ALIVE) continue;
            if (g_placedForScripts == nullptr || au.placedIndex >= g_placedForScripts->size()) continue;
            if ((*g_placedForScripts)[au.placedIndex].team == g_conAudit.team && au.maxHealth > 0.0f) au.health = au.maxHealth;
        }
        if (g_aiClock < 2.0f) return;
        ConAuditEvictTeamFromPosts(placed, 1);
        ConAuditEvictTeamFromPosts(placed, 2);
        if (g_aiClock < g_conAudit.nextKill) return;
        g_conAudit.nextKill = g_aiClock + 1.5f;
        const int victim = ConAuditUnitOfTeam(victimTeam, 0, true);
        if (victim < 0)
        {
            if (victimTeam == g_playerTeamForScripts && ConAuditCount(victimTeam) > 0)
                g_conAudit.killPlayer = true;
            if (g_aiClock >= g_conAudit.nextLog)
            {
                g_conAudit.nextLog = g_aiClock + 10.0f;
                int aliveAll = 0, aliveFoot = 0;
                for (const AIUnitState& au : g_aiUnits)
                    if (au.life == AI_LIFE_ALIVE && g_placedForScripts != nullptr && au.placedIndex < g_placedForScripts->size()
                        && (*g_placedForScripts)[au.placedIndex].team == victimTeam) { ++aliveAll; if (au.vehicle < 0) ++aliveFoot; }
                int aliveClock = (victimTeam >= 0 && victimTeam < 8) ? g_aiAliveNow[victimTeam] : -1;
                checkpointf("CONQUESTAUDIT tickets t=%.2f: no live team %d unit at all (alive %d, on foot %d, spawn counter %d; kills %u, reinforcements %d/%d) - waiting for a respawn wave",
                            g_aiClock, victimTeam, aliveAll, aliveFoot, aliveClock, g_conAudit.kills, ConAuditCount(1), ConAuditCount(2));
            }
            return;
        }
        int killer = -1;
        if (g_conAudit.team != 1)
        {
            killer = ConAuditUnitOfTeam(g_conAudit.team, 0);
            if (killer < 0) killer = -2;
        }
        ConAuditKill(victim, killer, g_conAudit.team == 1, "ticket", placed);
        break;
    }
    case CON_AUDIT_CLOCK:
    {
        if (g_aiClock >= g_conAudit.nextLog)
        {
            g_conAudit.nextLog = g_aiClock + 10.0f;
            float secs = 0.0f; bool running = false;
            const int ev = HudTimerEvent(1, secs, running);
            float osecs = 0.0f; bool orun = false;
            const int oev = HudObjectiveTimerEvent(osecs, orun);
            checkpointf("CONQUESTAUDIT clock t=%.1f: reinforcements %d/%d, CON clock %d min (engine %d s) | objective timer event=%d value=%.1f running=%d | victory/defeat slot value=%.1f running=%d event=%d",
                        g_aiClock, ConAuditCount(1), ConAuditCount(2), g_conAudit.optionMinutes,
                        60 * g_conAudit.optionMinutes, oev, osecs, (int)orun, secs, (int)running, ev);
        }
        break;
    }
    default: break;
    }
}
#endif
