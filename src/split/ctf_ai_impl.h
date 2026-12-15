
struct CtfAiGoalInfo
{
    int handle = 0;
    int team = 0;
    bool offense = true;
    int flagIdx = -1;
    int capRegionIdx = -1;
    float weight = 0.0f;
};
static std::vector<CtfAiGoalInfo> g_ctfAiGoals;
static int g_ctfAiBuiltVersion = -1;
static bool g_ctfAiOld = false;
static bool g_ctfEscortOld = true;
static bool g_ctfVehOld = false;
static bool g_ctfCarryOld = false;
static bool g_ctfCombat8Old = false;
static int g_ctfCombat8Entries = 0;
static float g_ctfCombat8Sec[3] = {0.0f, 0.0f, 0.0f};
static bool g_ctfAiRead = false;
static bool g_ctfAiDbg = false;

static bool CtfStrIs(const std::string& s, const char* want)
{
    size_t i = 0;
    for (; i < s.size() && want[i] != 0; ++i)
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)want[i])) return false;
    return i == s.size() && want[i] == 0;
}

static void CtfAiReadTokens()
{
    if (g_ctfAiRead) return;
    g_ctfAiRead = true;
    char b[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    g_ctfAiOld = strstr(b, "ctfaiold") != nullptr;
    g_ctfVehOld = strstr(b, "ctfvehold") != nullptr;
    g_ctfCarryOld = strstr(b, "ctfcarryold") != nullptr;
    g_ctfCombat8Old = strstr(b, "ctfcombat8old") != nullptr;
    g_ctfEscortOld = strstr(b, "ctfescort ") == nullptr && strstr(b, "ctfescort\n") == nullptr && !(strlen(b) >= 9 && strcmp(b + strlen(b) - 9, "ctfescort") == 0);
    g_ctfAiDbg = (strstr(b, "ctfai") != nullptr) && !g_ctfAiOld;
}

static void CtfAiBuildGoals()
{
    if (g_aiGoalsVersion == g_ctfAiBuiltVersion) return;
    g_ctfAiBuiltVersion = g_aiGoalsVersion;
    g_ctfAiGoals.clear();
    for (const auto& kv : g_aiGoalsByTeam)
    {
        const int team = kv.first;
        for (const AIGoalEntry& e : kv.second)
        {
            const bool offense = CtfStrIs(e.type, "ctfoffense");
            if (!offense && !CtfStrIs(e.type, "ctfdefense")) continue;
            CtfAiGoalInfo g;
            g.handle = e.handle; g.team = team; g.offense = offense; g.weight = e.weight;
            const int want = offense ? (e.targetHandle2 != 0 ? e.targetHandle2 : e.targetHandle) : e.targetHandle;
            if (want > 0)
                for (size_t i = 0; i < g_ctfFlags.size(); ++i)
                    if (CtfFlagScriptIndex(g_ctfFlags[i]) == want) { g.flagIdx = (int)i; break; }
            if (g.flagIdx < 0)
                for (size_t i = 0; i < g_ctfFlags.size(); ++i)
                {
                    const int t = g_ctfFlags[i].team;
                    if (offense ? (t != team) : (t == team)) { g.flagIdx = (int)i; break; }
                }
            if (offense) g.capRegionIdx = CtfRegionIndex(e.target.c_str());
            g_ctfAiGoals.push_back(g);
            checkpointf("CTFAI goal: team %d %s -> flag \"%s\" (team %d), capture region %s (weight %.1f, handle %d)",
                        team, offense ? "OFFENSE" : "DEFENSE",
                        g.flagIdx >= 0 ? g_ctfFlags[(size_t)g.flagIdx].name.c_str() : "-",
                        g.flagIdx >= 0 ? g_ctfFlags[(size_t)g.flagIdx].team : 0,
                        g.capRegionIdx >= 0 ? g_scriptRegions[(size_t)g.capRegionIdx].name.c_str() : "-",
                        g.weight, g.handle);
        }
    }
}

static bool CtfAiTeamActive(int team)
{
    CtfAiReadTokens();
    if (g_ctfAiOld || team <= 0) return false;
    if (g_ctfGameplayType == CTF_GP_NONE) return false;
    CtfAiBuildGoals();
    for (const CtfAiGoalInfo& g : g_ctfAiGoals) if (g.team == team && g.flagIdx >= 0) return true;
    return false;
}

static int CtfAiAssignGoal(int team, size_t selfIdx)
{
    float totalWeight = 0.0f;
    int teamMembers = 0;
    for (const CtfAiGoalInfo& g : g_ctfAiGoals) if (g.team == team && g.flagIdx >= 0) totalWeight += g.weight;
    for (const AIUnitState& u : g_aiUnits) if (u.life == AI_LIFE_ALIVE && u.homeTeam == team) ++teamMembers;
    if (!(totalWeight > 0.0f)) return -1;
    int best = -1; float bestRatio = 1.0e11f;
    for (const CtfAiGoalInfo& g : g_ctfAiGoals)
    {
        if (g.team != team || g.flagIdx < 0) continue;
        int members = 0;
        for (const AIUnitState& u : g_aiUnits) if (u.ctfGoalHandle == g.handle) ++members;
        const float share = (g.weight / totalWeight) * (float)fmaxf(1.0f, (float)teamMembers);
        const float ratio = (float)members / fmaxf(share, 0.001f);
        if (ratio < bestRatio) { bestRatio = ratio; best = g.handle; }
    }
    return best;
}

static const CtfAiGoalInfo* CtfAiGoalByHandle(int handle)
{
    for (const CtfAiGoalInfo& g : g_ctfAiGoals) if (g.handle == handle) return &g;
    return nullptr;
}

static bool CtfAiRefusesVehicles(const AIUnitState& au)
{
    if (g_ctfAiOld || g_ctfVehOld || au.ctfGoalHandle < 0) return false;
    const CtfAiGoalInfo* g = CtfAiGoalByHandle(au.ctfGoalHandle);
    return g != nullptr && g->offense;
}

static float CtfAiUpdateRate(int state)
{
    switch (state)
    {
    case 3: case 8: return 0.8f;
    case 4: return 1.0f;
    case 2: case 5: return 2.0f;
    case 6: case 7: return 1.5f;
    default: return 1.0f;
    }
}

static void CtfAiCensus(float deltaSec)
{
    for (const AIUnitState& u : g_aiUnits)
        if (u.life == AI_LIFE_ALIVE && u.ctfState == 8 && u.homeTeam >= 1 && u.homeTeam <= 2) g_ctfCombat8Sec[u.homeTeam] += deltaSec;
    static float s_next = 5.0f;
    static float s_t = 0.0f;
    s_t += deltaSec;
    {
        static float s_next1 = 1.0f;
        if (s_t >= s_next1)
        {
            s_next1 = s_t + 1.0f;
            char b[512]; size_t w = 0;
            for (const CtfFlagState& f : g_ctfFlags)
            {
                Vector3 p = f.freePos; float mhp = 0.0f; int ct = 0; bool al = false, iv = false;
                int unit = -1, st = 0, veh = -1;
                int goal = -1; float godist = -1.0f; float oy = p.m_Y;
                if (f.carrier != nullptr)
                {
                    CtfCharState(f.carrier, p, ct, al, iv); oy = p.m_Y;
                    size_t idx = 0;
                    if (IsAIUnitHandle(f.carrier, idx) && idx < g_aiUnits.size())
                    {
                        mhp = g_aiUnits[idx].maxHealth; unit = (int)idx; st = g_aiUnits[idx].ctfState; veh = g_aiUnits[idx].vehicle;
                        const CtfAiGoalInfo* gu = CtfAiGoalByHandle(g_aiUnits[idx].ctfGoalHandle);
                        if (gu != nullptr && gu->capRegionIdx >= 0)
                        {
                            goal = gu->capRegionIdx;
                            const Vector3& gp = g_scriptRegions[(size_t)goal].pos;
                            godist = sqrtf((gp.m_X - p.m_X) * (gp.m_X - p.m_X) + (gp.m_Z - p.m_Z) * (gp.m_Z - p.m_Z));
                        }
                    }
                    else if (g_playerSoldierState != nullptr) mhp = -1.0f;
                }
                w += (size_t)snprintf(b + w, sizeof(b) - w, " %s %d %.1f %.1f %.0f u%d/s%d/v%d t%d y%.1f g%d d%.1f",
                                      f.name.c_str(), f.carrier != nullptr ? 1 : 0, p.m_X, p.m_Z, mhp, unit, st, veh,
                                      ct, oy, goal, godist);
                if (w >= sizeof(b) - 48) break;
            }
            int a1 = 0, a2 = 0;
            for (const AIUnitState& u : g_aiUnits) if (u.life == AI_LIFE_ALIVE) { if (u.homeTeam == 1) ++a1; else if (u.homeTeam == 2) ++a2; }
            for (size_t di = 0; di < g_aiUnits.size(); ++di)
            {
                const AIUnitState& d = g_aiUnits[di];
                if (d.life != AI_LIFE_ALIVE || d.placedIndex >= g_placedForScripts->size()) continue;
                const PlacedInstance& dp = (*g_placedForScripts)[d.placedIndex];
                if (!dp.isDroideka) continue;
                int in50 = 0, in64 = 0, tgtMe = 0, tgtMeIn = 0; float nearest = 1e9f;
                for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
                {
                    const AIUnitState& o = g_aiUnits[oi];
                    if (o.life != AI_LIFE_ALIVE || o.placedIndex >= g_placedForScripts->size()) continue;
                    const PlacedInstance& op = (*g_placedForScripts)[o.placedIndex];
                    if (op.team < 0 || !IsHostile(dp.team, op.team)) continue;
                    const float dx = op.position.m_X - dp.position.m_X, dy = op.position.m_Y - dp.position.m_Y, dz = op.position.m_Z - dp.position.m_Z;
                    const float dd = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (dd < nearest) nearest = dd;
                    if (dd < 50.0f) ++in50;
                    if (dd < 64.0f) ++in64;
                    if (o.haveCachedTarget && !o.cachedTargetIsPlayer && o.cachedTargetAiIdx == di) { ++tgtMe; if (dd < 50.0f) ++tgtMeIn; }
                }
                float td = -1.0f;
                if (d.haveCachedTarget)
                {
                    const Vector3& tp = d.cachedTargetPos;
                    td = sqrtf((tp.m_X - dp.position.m_X) * (tp.m_X - dp.position.m_X) + (tp.m_Y - dp.position.m_Y) * (tp.m_Y - dp.position.m_Y) + (tp.m_Z - dp.position.m_Z) * (tp.m_Z - dp.position.m_Z));
                }
                checkpointf("DEKATRACE t=%.1f u%u pos (%.0f %.1f %.0f) form %d shield %d pool %.0f hp %.0f | enemies <50m %d <64m %d nearest %.0f | targeting me %d (in 50m %d) | my target %.0f m",
                            s_t, (unsigned)di, dp.position.m_X, dp.position.m_Y, dp.position.m_Z, d.droidekaLocoState, (int)d.shieldRaised, d.shieldPool, d.health,
                            in50, in64, nearest, tgtMe, tgtMeIn, td);
            }
            checkpointf("CTFLOG t=%.1f score %d %d alive %d %d flags%s", s_t, g_teams.size() > 1 ? g_teams[1].score : 0,
                        g_teams.size() > 2 ? g_teams[2].score : 0, a1, a2, b);
        }
    }
    if (s_t < s_next) return;
    s_next = s_t + 5.0f;
    char flags[512] = {};
    size_t w = 0;
    for (const CtfFlagState& f : g_ctfFlags)
    {
        const char* who = f.carrier == nullptr ? "none" : (f.carrier == g_playerSoldierForScripts ? "player" : "ai");
        float nearest = 1.0e9f; float nearestY = 0.0f;
        for (const AIUnitState& u : g_aiUnits)
        {
            if (u.life != AI_LIFE_ALIVE || u.placedIndex >= g_placedForScripts->size()) continue;
            const CtfAiGoalInfo* gu = CtfAiGoalByHandle(u.ctfGoalHandle);
            if (gu == nullptr || !gu->offense || gu->flagIdx < 0) continue;
            if (&g_ctfFlags[(size_t)gu->flagIdx] != &f) continue;
            const Vector3& p = (*g_placedForScripts)[u.placedIndex].position;
            const float d = sqrtf((p.m_X - f.freePos.m_X) * (p.m_X - f.freePos.m_X) + (p.m_Z - f.freePos.m_Z) * (p.m_Z - f.freePos.m_Z));
            if (d < nearest) { nearest = d; nearestY = p.m_Y; }
        }
        w += (size_t)snprintf(flags + w, sizeof(flags) - w, " %s(t%d)=%s%s/nearest %.0fm y%.1f vs flag y%.1f", f.name.c_str(), f.team, who,
                              f.carrier == nullptr && f.moved ? "/dropped" : "", nearest, nearestY, f.freePos.m_Y);
        if (w >= sizeof(flags) - 64) break;
    }
    int off1 = 0, def1 = 0, off2 = 0, def2 = 0;
    for (const AIUnitState& u : g_aiUnits)
    {
        if (u.life != AI_LIFE_ALIVE) continue;
        const CtfAiGoalInfo* g = CtfAiGoalByHandle(u.ctfGoalHandle);
        if (g == nullptr) continue;
        if (g->team == 1) { if (g->offense) ++off1; else ++def1; }
        else if (g->team == 2) { if (g->offense) ++off2; else ++def2; }
    }
    const int s1 = g_teams.size() > 1 ? g_teams[1].score : 0;
    const int s2 = g_teams.size() > 2 ? g_teams[2].score : 0;
    {
        std::map<std::string, int> c1, c2;
        for (const AIUnitState& u : g_aiUnits)
            if (u.life == AI_LIFE_ALIVE && u.placedIndex < g_placedForScripts->size())
                (u.homeTeam == 1 ? c1 : c2)[(*g_placedForScripts)[u.placedIndex].unitClass]++;
        std::string a, b2;
        for (auto& kv : c1) a += " " + kv.first.substr(kv.first.rfind('_') + 1) + "=" + std::to_string(kv.second);
        for (auto& kv : c2) b2 += " " + kv.first.substr(kv.first.rfind('_') + 1) + "=" + std::to_string(kv.second);
        {   std::string hr;
            for (auto& kv : g_shotsAtClass) { char db[32]; snprintf(db, sizeof db, "@%.0fm", kv.second ? g_shotDistAtClass[kv.first] / kv.second : 0.0); hr += " " + kv.first + "=" + std::to_string(g_hitsOnClass[kv.first]) + "/" + std::to_string(kv.second) + db; }
            checkpointf("HITRATE t=%.1f hits/shots by target class:%s", s_t, hr.c_str());
            std::string oc;
            for (auto& kv : g_shotOutcome) { char b3[96]; snprintf(b3, sizeof b3, " %s=%u/%u/%u/%u", kv.first.c_str(), kv.second[0], kv.second[1], kv.second[2], kv.second[3]); oc += b3; }
            checkpointf("SHOTOUTCOME t=%.1f target/other unit/world/clean miss:%s", s_t, oc.c_str()); }
        checkpointf("CLASSCENSUS t=%.1f t1%s | t2%s | AI shots at droidekas %u, at others %u, sight rays that reached the target body %u | droideka candidates %u, rayed %u, seen %u | AI shots t1 %u t2 %u, hits t1 %u t2 %u, dmg t1 %.0f t2 %.0f", s_t, a.c_str(), b2.c_str(), g_shotsAtDeka, g_shotsAtOther, g_losSelfHits, g_dekaOffered, g_dekaRayTried, g_dekaRayPassed, g_teamShots[1], g_teamShots[2], g_teamHits[1], g_teamHits[2], g_teamDmg[1], g_teamDmg[2]);
    }
    checkpointf("CTFAICENSUS t=%.1f t1 off/def %d/%d t2 off/def %d/%d flags%s score %d/%d | CTFCOMBAT8 entries %d, state-8 seconds t1 %.1f t2 %.1f",
                s_t, off1, def1, off2, def2, flags, s1, s2, g_ctfCombat8Entries, g_ctfCombat8Sec[1], g_ctfCombat8Sec[2]);
    {
        static int s_probe = -1; static float s_probeNext = 0.0f;
        if (s_probe < 0)
        {
            char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
            s_probe = strstr(ab, "ctfprobe") ? 1 : 0;
        }
        if (s_probe && s_t >= s_probeNext)
        {
            s_probeNext = s_t + (s_t < 120.0f ? 2.0f : 60.0f);
            for (const AIUnitState& u : g_aiUnits)
            {
                if (u.life != AI_LIFE_ALIVE || u.placedIndex >= g_placedForScripts->size()) continue;
                const PlacedInstance& pi = (*g_placedForScripts)[u.placedIndex];
                const bool named = pi.unitClass.find("officer") != std::string::npos || pi.unitClass.find("sniper") != std::string::npos;
                if (!named) continue;
                float vd = 1.0e9f; std::string vcls = "-"; float vy = 0.0f;
                for (const VehicleState& v : g_vehicles)
                {
                    if (v.placedIndex >= g_placedForScripts->size()) continue;
                    const PlacedInstance& vp = (*g_placedForScripts)[v.placedIndex];
                    const float dx = vp.position.m_X - pi.position.m_X, dz = vp.position.m_Z - pi.position.m_Z;
                    const float d = sqrtf(dx * dx + dz * dz);
                    if (d < vd) { vd = d; vcls = v.cls; vy = vp.position.m_Y; }
                }
                checkpointf("CTFPROBE t=%.1f %s team %d pos (%.1f %.1f %.1f) hp %.0f/%.0f pose %d | veh %d seat %d inVeh %d exposed %d | target %d | nearest vehicle %s at %.1f m (y %.1f)",
                            s_t, pi.unitClass.c_str(), pi.team, pi.position.m_X, pi.position.m_Y, pi.position.m_Z, u.health, u.maxHealth,
                            (int)u.currentPose, u.vehicle, u.vehicleSeat, (int)pi.inVehicle, (int)pi.riderExposed,
                            (int)u.haveCachedTarget, vcls.c_str(), vd, vy);
            }
        }
    }
}

static void AiAutoBalanceTick()
{
    static bool s_tokRead = false;
    static int  s_frames = 0;
    static float s_nextLog = 0.0f;
    if (!s_tokRead)
    {
        s_tokRead = true;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "autobalold") != nullptr) { AiAutoBalanceOld() = true; checkpointf("AUTOBAL autobalold: the auto-balance term is 0 (the old rule)"); }
    }
    if (++s_frames <= 15) return;
    s_frames = 1;
    const int t1cur = (g_teams.size() > 1) ? g_teams[1].reinforcementCount : -1;
    const int t2cur = (g_teams.size() > 2) ? g_teams[2].reinforcementCount : -1;
    const int mode = AiAutoBalanceMode((int)g_ctfGameplayType, g_spaceAssaultOn, t1cur, t2cur);
    const bool p1 = (g_playerTeam == 1), p2 = (g_playerTeam == 2);
    if (!(p1 ^ p2)) { AiAutoBalanceUpdate(3, 0, 0, 0, 0, 0); return; }
    const size_t pt = p1 ? 1u : 2u, et = p1 ? 2u : 1u;
    const int pScore = (g_teams.size() > pt) ? g_teams[pt].score : 0;
    const int eScore = (g_teams.size() > et) ? g_teams[et].score : 0;
    const int sentinel = 0x7fffffff;
    const int pCur = (g_teams.size() > pt && g_teams[pt].reinforcementCount >= 0) ? g_teams[pt].reinforcementCount : sentinel;
    const int eCur = (g_teams.size() > et && g_teams[et].reinforcementCount >= 0) ? g_teams[et].reinforcementCount : sentinel;
    const int eMax = (g_teams.size() > et && g_teams[et].startingReinforcementCount >= 0) ? g_teams[et].startingReinforcementCount : sentinel;
    AiAutoBalanceUpdate(mode, pScore, eScore, pCur, eCur, eMax);
    if (g_aiClock >= s_nextLog)
    {
        s_nextLog = g_aiClock + 30.0f;
        checkpointf("AUTOBAL t=%.0f mode %d/applied %d (flags %d, space %d) | modifiers player-side %+d enemy-side %+d (%s) | points t1 %d t2 %d | reinforcements t1 %d t2 %d | int skill t1 %d t2 %d",
                    g_aiClock, mode, AiAutoBalanceLastMode(), (int)g_ctfGameplayType, (int)g_spaceAssaultOn,
                    AiAutoBalancePlayerMod(), AiAutoBalanceEnemyMod(),
                    AiAutoBalanceOld() ? "autobalold" : (AiAutoBalanceLuaOff() ? "DisableAIAutoBalance" : "on"),
                    (g_teams.size() > 1) ? g_teams[1].score : 0, (g_teams.size() > 2) ? g_teams[2].score : 0,
                    t1cur, t2cur,
                    AiIntSkill(g_playerTeam == 1), AiIntSkill(g_playerTeam == 2));
    }
}

static void CtfAiCensusTick(float deltaSec)
{
    AiAutoBalanceTick();
    CtfAiReadTokens();
    if (g_ctfGameplayType == CTF_GP_NONE || g_ctfFlags.empty()) return;
    CtfAiBuildGoals();
    CtfAiCensus(deltaSec);
}

static bool CtfAiCarrierState(const CtfFlagState& f, Vector3& pos, int& team)
{
    if (f.carrier == nullptr) return false;
    bool alive = false, inVeh = false;
    return CtfCharState(f.carrier, pos, team, alive, inVeh) && alive;
}

static int CtfAiDispatch(size_t unitIdx, AIUnitState& au, const PlacedInstance& pi, const CtfAiGoalInfo& g)
{
    const CtfFlagState& f = g_ctfFlags[(size_t)g.flagIdx];
    if (g.team != pi.team) return 1;
    void* me = AIUnitHandle(unitIdx);
    Vector3 cpos; int cteam = 0;
    const bool haveCarrier = CtfAiCarrierState(f, cpos, cteam);

    if (au.ctfState == 8)
    {
        if (!g.offense || !haveCarrier || f.carrier == me || !au.haveCachedTarget) return 1;
        return 8;
    }

    int next;
    if (!g.offense)
    {
        next = au.ctfDefendAtFlag ? 6 : 7;
    }
    else if (!haveCarrier)
    {
        next = f.allowAiPickup ? 2 : 6;
    }
    else if (f.carrier == me) next = 3;
    else if (!IsHostile(pi.team, cteam))
    {
        if (au.ctfState == 4) next = 4;
        else
        {
            const float dx = cpos.m_X - pi.position.m_X, dy = cpos.m_Y - pi.position.m_Y, dz = cpos.m_Z - pi.position.m_Z;
            next = 7;
            if (g_ctfEscortOld) { if (dx * dx + dy * dy + dz * dz < 2500.0f) next = 4; }
            else if (dx * dx + dy * dy + dz * dz < 2500.0f)
            {
                int escorts = 0;
                for (size_t oi = 0; oi < g_aiUnits.size(); ++oi)
                    if (oi != unitIdx && g_aiUnits[oi].life == AI_LIFE_ALIVE && g_aiUnits[oi].ctfState == 4 && g_aiUnits[oi].ctfGoalHandle == au.ctfGoalHandle) ++escorts;
                if (escorts < 1) next = 4;
            }
        }
    }
    else next = 5;

    if (g.offense && !g_ctfCombat8Old && au.haveCachedTarget && au.ctfState != 3 && au.ctfState != 4)
    {
        bool flagInReach = false;
        if (au.ctfState == 2)
        {
            const float dx = f.freePos.m_X - pi.position.m_X, dz = f.freePos.m_Z - pi.position.m_Z;
            flagInReach = dx * dx + dz * dz < 100.0f;
        }
        if (!flagInReach) next = 8;
    }
    return next;
}

static bool CtfAiUnitGoal(size_t unitIdx, AIUnitState& au, const PlacedInstance& pi, float deltaSec,
                          Vector3& dest, float& stopRadius, bool& carrying)
{
    CtfAiReadTokens();
    if (g_ctfAiOld || g_ctfGameplayType == CTF_GP_NONE || pi.team <= 0) return false;
    if (!CtfAiTeamActive(pi.team)) { au.ctfGoalHandle = -1; return false; }
    const CtfAiGoalInfo* g = CtfAiGoalByHandle(au.ctfGoalHandle);
    if (g == nullptr || g->team != pi.team || g->flagIdx < 0)
    {
        const int before = au.ctfGoalHandle;
        au.ctfGoalHandle = CtfAiAssignGoal(pi.team, unitIdx);
        au.ctfState = 1; au.ctfThinkSec = 0.0f;
        au.ctfDefendAtFlag = (rand() % 2) == 1;
        g = CtfAiGoalByHandle(au.ctfGoalHandle);
        if (g == nullptr) return false;
        if (g_ctfAiDbg || before != au.ctfGoalHandle)
            checkpointf("CTFAI unit %u \"%s\" team %d ASSIGNED %s goal for flag \"%s\" (%s), defend at %s",
                        (unsigned)unitIdx, pi.unitClass.c_str(), pi.team, g->offense ? "OFFENSE" : "DEFENSE",
                        g_ctfFlags[(size_t)g->flagIdx].name.c_str(),
                        g_ctfFlags[(size_t)g->flagIdx].carrier == nullptr ? "free" : "carried",
                        au.ctfDefendAtFlag ? "the flag" : "the home region");
    }

    if (!g_ctfCarryOld)
    {
        void* me = AIUnitHandle(unitIdx);
        for (const CtfAiGoalInfo& gi : g_ctfAiGoals)
        {
            if (gi.team != pi.team || !gi.offense || gi.flagIdx < 0) continue;
            if (g_ctfFlags[(size_t)gi.flagIdx].carrier != me) continue;
            if (au.ctfGoalHandle != gi.handle)
            {
                if (g_ctfAiDbg)
                    checkpointf("CTFAI unit %u \"%s\" t%.1f: CTFGoal::Update re-commands the CARRIER of flag \"%s\" (goal %d -> %d, state %d -> 1)",
                                (unsigned)unitIdx, pi.unitClass.c_str(), g_aiClock, g_ctfFlags[(size_t)gi.flagIdx].name.c_str(),
                                au.ctfGoalHandle, gi.handle, au.ctfState);
                au.ctfGoalHandle = gi.handle;
                au.ctfState = 1; au.ctfThinkSec = 0.0f;
            }
            break;
        }
        g = CtfAiGoalByHandle(au.ctfGoalHandle);
        if (g == nullptr) return false;
    }
    const CtfFlagState& f = g_ctfFlags[(size_t)g->flagIdx];

    au.ctfThinkSec -= deltaSec;
    if (au.ctfThinkSec <= 0.0f)
    {
        const int prev = au.ctfState;
        int next = CtfAiDispatch(unitIdx, au, pi, *g);
        if (next == 1 && prev != 1)
        {
            au.ctfState = 1;
            next = CtfAiDispatch(unitIdx, au, pi, *g);
        }
        au.ctfState = next;
        au.ctfThinkSec = CtfAiUpdateRate(next);
        if (next == 8 && prev != 8) ++g_ctfCombat8Entries;
        if (g_ctfAiDbg && next != prev)
            checkpointf("CTFAI unit %u \"%s\" t%.1f state %d -> %d (flag \"%s\" %s, %s%s)",
                        (unsigned)unitIdx, pi.unitClass.c_str(), g_aiClock, prev, next, f.name.c_str(),
                        f.carrier == nullptr ? "free" : "carried", g->offense ? "offense" : "defense",
                        next == 8 ? ", combat: the target holder is the CombatHelper" : "");
    }

    Vector3 cpos; int cteam = 0;
    const bool haveCarrier = CtfAiCarrierState(f, cpos, cteam);
    const bool atHome = [&]() -> bool {
        if (!f.hasHome) return false;
        const int hi = CtfRegionIndex(f.homeRegion.c_str());
        if (hi < 0) return false;
        return CtfPointInRegion(g_scriptRegions[(size_t)hi], f.freePos);
    }();
    carrying = (au.ctfState == 3);
    stopRadius = 0.0f;
    switch (au.ctfState)
    {
    case 2:
    {
        dest = f.freePos;
        const float reach = f.boundRadius + PLAYER_COLLISION_RADIUS;
        const float dy = pi.position.m_Y - CtfFlagSphereCentre(f).m_Y;
        const float horiz2 = reach * reach - dy * dy;
        stopRadius = horiz2 > 0.0025f ? sqrtf(horiz2) : 0.05f;
        break;
    }
    case 3:
        if (g->capRegionIdx >= 0) dest = g_scriptRegions[(size_t)g->capRegionIdx].pos;
        else dest = f.startPos;
        break;
    case 4:
    case 5:
        if (!haveCarrier) { dest = f.freePos; break; }
        dest = cpos;
        stopRadius = 3.0f;
        break;
    case 6:
        dest = f.freePos;
        break;
    case 7:
    {
        const int hi = f.hasHome ? CtfRegionIndex(f.homeRegion.c_str()) : -1;
        dest = hi >= 0 ? g_scriptRegions[(size_t)hi].pos : f.freePos;
        break;
    }
    case 8:
        dest = pi.position;
        stopRadius = 1.0f;
        break;
    default:
        return false;
    }
    if (!g->offense && atHome && !haveCarrier) dest = pi.position;
    return true;
}
