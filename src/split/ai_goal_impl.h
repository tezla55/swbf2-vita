
struct AiGoalRec
{
    int handle = 0;
    int type = AI_GOAL_NONE;
    int team = 0;
    float weight = 0.0f;
    bool enabled = true;
    std::vector<size_t> members;
    std::string target;
    int targetPlaced = -2;
    int targetDestr = -1;
};

static bool g_mgOld = false, g_mgOn = false, g_mgRead = false;
static uint32_t g_mgIssued[8] = {}, g_mgArrived[8] = {}, g_mgRearmed[8] = {};

static std::vector<AiGoalRec> g_aiGoalRecs;
static int g_aiGoalBuiltVersion = -1;
static bool g_aiGoalRead = false, g_aiGoalOld = false, g_aiGoalOn = false, g_aiGoalTrace = false;
static float g_aiGoalNextT = -1.0f;
static uint32_t g_aiGoalAssigns[8] = {};
static uint32_t g_aiGoalSwitches[8] = {};
static double   g_aiGoalDefendSec[8] = {};
static std::vector<Vector3> g_aiGoalLastPos;
static std::vector<uint8_t> g_aiGoalHavePos;

static bool AiGoalStrIs(const std::string& s, const char* want)
{
    size_t i = 0;
    for (; i < s.size() && want[i] != 0; ++i)
        if (tolower((unsigned char)s[i]) != tolower((unsigned char)want[i])) return false;
    return i == s.size() && want[i] == 0;
}

static bool AiGoalOldToken()
{
    if (!g_aiGoalRead)
    {
        g_aiGoalRead = true;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        g_aiGoalOld = strstr(b, "aigoalold") != nullptr;
        g_aiGoalOn = !g_aiGoalOld && strstr(b, "aigoal") != nullptr;
        g_aiGoalTrace = strstr(b, "aigoaldbg") != nullptr;
    }
    return g_aiGoalOld;
}

static int AiGoalTypeFromName(const std::string& s)
{
    if (AiGoalStrIs(s, "conquest")) return AI_GOAL_CONQUEST;
    if (AiGoalStrIs(s, "deathmatch")) return AI_GOAL_DEATHMATCH;
    if (AiGoalStrIs(s, "destroy")) return AI_GOAL_DESTROY;
    if (AiGoalStrIs(s, "defend")) return AI_GOAL_DEFEND;
    if (AiGoalStrIs(s, "ctfoffense")) return AI_GOAL_CTFOFFENSE;
    if (AiGoalStrIs(s, "ctfdefense")) return AI_GOAL_CTFDEFENSE;
    if (AiGoalStrIs(s, "follow")) return AI_GOAL_FOLLOW;
    return AI_GOAL_NONE;
}

static bool AiGoalModeOldToken()
{
    if (!g_mgRead)
    {
        g_mgRead = true;
        g_mgOld = AutotestHas("modegoalold");
        g_mgOn = !g_mgOld && AutotestHas("modegoals");
    }
    return g_mgOld;
}

static bool AiGoalResolveTarget(AiGoalRec& g)
{
    if (g.targetPlaced != -2) return g.targetPlaced >= 0;
    if (g_placedForScripts == nullptr || g_placedForScripts->empty()) return false;
    if (g.target.empty()) { g.targetPlaced = -1; return false; }
    for (size_t i = 0; i < g_placedForScripts->size(); ++i)
        if (strcasecmp((*g_placedForScripts)[i].instName.c_str(), g.target.c_str()) == 0)
        {
            g.targetPlaced = (int)i;
            ResolvePlacedDestructibles();
            g.targetDestr = DestructibleIndexForPlaced(i);
            if (g_mgOn)
                checkpointf("MODEGOALS goal %d \"%s\" team %d: target \"%s\" = placed %d (%s, destructible %d)",
                            g.handle, g.target.c_str(), g.team, g.target.c_str(), g.targetPlaced,
                            (*g_placedForScripts)[i].worldClass.c_str(), g.targetDestr);
            return true;
        }
    g.targetPlaced = -1;
    checkpointf("MODEGOALS goal %d \"%s\" team %d: target \"%s\" NOT FOUND in the placed list", g.handle,
                g.target.c_str(), g.team, g.target.c_str());
    return false;
}

static int AiGoalDestrIndex(AiGoalRec& g)
{
    if (g.targetPlaced < 0) return -1;
    if (g.targetDestr >= 0 && (size_t)g.targetDestr < g_placedDestructibles.size()
        && g_placedDestructibles[(size_t)g.targetDestr].placed == (size_t)g.targetPlaced) return g.targetDestr;
    ResolvePlacedDestructibles();
    g.targetDestr = DestructibleIndexForPlaced((size_t)g.targetPlaced);
    return g.targetDestr;
}

static bool AiGoalTargetDead(AiGoalRec& g)
{
    if (g.type != AI_GOAL_DESTROY) return false;
    const int di = AiGoalDestrIndex(g);
    if (di >= 0 && (size_t)di < g_placedDestructibles.size())
        return !g_placedDestructibles[(size_t)di].alive;
    return false;
}

static bool AiGoalTargetCenter(AiGoalRec& g, Vector3& out)
{
    if (!AiGoalResolveTarget(g) || g_placedForScripts == nullptr) return false;
    const int di = AiGoalDestrIndex(g);
    if (di >= 0 && (size_t)di < g_placedDestructibles.size())
        out = g_placedDestructibles[(size_t)di].colCenter;
    else
        out = (*g_placedForScripts)[(size_t)g.targetPlaced].position;
    return true;
}

static void AiGoalBuild()
{
    if (g_aiGoalBuiltVersion == g_aiGoalsVersion) return;
    g_aiGoalBuiltVersion = g_aiGoalsVersion;
    g_aiGoalRecs.clear();
    for (const auto& kv : g_aiGoalsByTeam)
    {
        const int team = kv.first;
        for (const AIGoalEntry& e : kv.second)
        {
            if (!(e.weight > 0.0f)) continue;
            AiGoalRec g;
            g.handle = e.handle; g.team = team; g.weight = e.weight;
            g.type = AiGoalTypeFromName(e.type);
            g.target = e.target;
            if (g.type == AI_GOAL_NONE) continue;
            g_aiGoalRecs.push_back(g);
        }
    }
    for (AIUnitState& u : g_aiUnits) u.aiGoalHandle = -1;
    if (g_aiGoalOn)
        checkpointf("AIGOAL manager: %u goal(s) built from the mission script (%d team goal list(s))",
                    (unsigned)g_aiGoalRecs.size(), (int)g_aiGoalsByTeam.size());}

static AiGoalRec* AiGoalByHandle(int handle)
{
    for (AiGoalRec& g : g_aiGoalRecs) if (g.handle == handle) return &g;
    return nullptr;
}

static bool AiGoalDrivable(AiGoalRec& g)
{
    if (g.type == AI_GOAL_CONQUEST || g.type == AI_GOAL_DEATHMATCH
        || g.type == AI_GOAL_CTFOFFENSE || g.type == AI_GOAL_CTFDEFENSE) return true;
    if (g.type == AI_GOAL_DESTROY || g.type == AI_GOAL_DEFEND)
        return !AiGoalModeOldToken() && AiGoalResolveTarget(g) && !AiGoalTargetDead(g);
    return false;
}

static void AiGoalRemoveMember(AiGoalRec& g, size_t idx)
{
    for (size_t i = 0; i < g.members.size(); ++i)
        if (g.members[i] == idx) { g.members.erase(g.members.begin() + (long)i); return; }
}

static void AiGoalAddMember(AiGoalRec& g, size_t idx)
{
    for (AiGoalRec& o : g_aiGoalRecs) if (&o != &g) AiGoalRemoveMember(o, idx);
    AiGoalRemoveMember(g, idx);
    g.members.push_back(idx);
    g_aiUnits[idx].aiGoalHandle = g.handle;
}

static void AiGoalAssignUnit(size_t idx)
{
    AIUnitState& au = g_aiUnits[idx];
    if (au.life != AI_LIFE_ALIVE || au.homeTeam < 1 || au.homeTeam > 7) return;
    const int team = au.homeTeam;
    float totalWeight = 0.0f;
    int nGoals = 0;
    for (AiGoalRec& g : g_aiGoalRecs)
        if (g.team == team && g.enabled && AiGoalDrivable(g)) { totalWeight += g.weight; ++nGoals; }
    if (nGoals == 0 || !(totalWeight > 0.0f)) return;
    int teamMembers = 0;
    for (const AIUnitState& u : g_aiUnits) if (u.life == AI_LIFE_ALIVE && u.homeTeam == team) ++teamMembers;
    const int before = au.aiGoalHandle;
    int best = -1;
    float bestRatio = 1.0e11f;
    for (size_t gi = 0; gi < g_aiGoalRecs.size(); ++gi)
    {
        AiGoalRec& g = g_aiGoalRecs[gi];
        if (g.team != team || !g.enabled || !AiGoalDrivable(g)) continue;
        const float share = (g.weight / totalWeight) * (float)fmaxf(1.0f, (float)teamMembers);
        const float ratio = (float)g.members.size() / fmaxf(share, 0.001f);
        if (ratio < bestRatio) { bestRatio = ratio; best = (int)gi; }
    }
    if (best < 0) return;
    AiGoalRec& g = g_aiGoalRecs[(size_t)best];
    AiGoalAddMember(g, idx);
    ++g_aiGoalAssigns[team];
    if (before != g.handle)
    {
        if (before >= 0) ++g_aiGoalSwitches[team];
        if (g_aiGoalOn)
            checkpointf("AIGOAL unit %u (placed %d) team %d t=%.1f %s goal %d \"%s\" (members %u/%d, weight %.1f)",
                        (unsigned)idx, g_aiUnits[idx].placedIndex, team, g_aiClock,
                        before >= 0 ? "SWITCHED to" : "ASSIGNED", g.handle, g.target.c_str(),
                        (unsigned)g.members.size(), teamMembers, g.weight);
    }
}

static void AiGoalMakeSure(size_t idx)
{
    AIUnitState& au = g_aiUnits[idx];
    if (au.life != AI_LIFE_ALIVE) return;
    AiGoalRec* g = au.aiGoalHandle >= 0 ? AiGoalByHandle(au.aiGoalHandle) : nullptr;
    if (g != nullptr && g->team == au.homeTeam && g->enabled)
    {
        for (size_t m : g->members) if (m == idx) return;
        AiGoalAddMember(*g, idx);
        return;
    }
    if (g != nullptr) AiGoalRemoveMember(*g, idx);
    au.aiGoalHandle = -1;
    AiGoalAssignUnit(idx);
}

static void AiGoalConquestUpdate(AiGoalRec& g)
{
    const char* fac = FactionSuffixForTeam(g.team);
    for (size_t idx : g.members)
    {
        if (idx >= g_aiUnits.size()) continue;
        AIUnitState& au = g_aiUnits[idx];
        if (au.life != AI_LIFE_ALIVE) continue;
        if (au.follower) continue;
        bool need = au.forceRepick;
        if (au.cachedTargetCpIndex < 0 || au.cachedTargetCpIndex >= (int)g_commandPosts.size())
            need = true;
        else
        {
            const CommandPostState& cp = g_commandPosts[(size_t)au.cachedTargetCpIndex];
            if (cp.team >= 1 && IsFriend(g.team, cp.team) && CpValue(cp.valueDef, fac) <= 0.0f) need = true;
        }
        if (need)
        {
            au.aiGoalPick = true;
            if (g_aiGoalTrace)
                checkpointf("AIGOAL ConquestGoal::Assign unit %u team %d t=%.1f: new post (post %d, forceRepick %d)",
                            (unsigned)idx, g.team, g_aiClock, au.cachedTargetCpIndex, (int)au.forceRepick);
        }
    }
}

static float AiGoalModeRate(const AIUnitState& au)
{
    if (au.mgKind == AI_GOAL_DESTROY) return 1.0f;
    if (au.mgState == 3) return 2.0f;
    return 1.5f;
}

static void AiGoalModeIssue(AiGoalRec& g, size_t idx, const std::vector<PlacedInstance>& placedRef)
{
    if (idx >= g_aiUnits.size()) return;
    AIUnitState& au = g_aiUnits[idx];
    if (au.placedIndex >= placedRef.size()) return;
    Vector3 tc(0.0f, 0.0f, 0.0f);
    if (!AiGoalTargetCenter(g, tc)) return;
    const PlacedInstance& pi = placedRef[au.placedIndex];
    const float r01 = (float)rand() / (float)RAND_MAX;
    const float vx = 2.0f * ((float)rand() / (float)RAND_MAX) - 1.0f;
    const float vz = 2.0f * ((float)rand() / (float)RAND_MAX) - 1.0f;
    float dx = vx, dz = vz;
    const float dl = sqrtf(dx * dx + dz * dz);
    if (dl < 0.001f) { dx = 1.0f; dz = 0.0f; } else { dx /= dl; dz /= dl; }
    float dist;
    if (g.type == AI_GOAL_DESTROY)
    {
        const WeaponStats* w = (pi.weaponIndex >= 0 && (size_t)pi.weaponIndex < g_weaponTable.size())
            ? &g_weaponTable[(size_t)pi.weaponIndex] : nullptr;
        dist = (float)(3.0 + 7.0 * r01);
        float fMin = w ? w->minRange : 0.0f;
        const float fMax = (w && w->maxRange > 0.0f) ? w->maxRange : 60.0f;
        if (!(fMin > dist)) dist = dist > fMax ? fMax : dist;
        if (w != nullptr && w->isMelee) dist = 0.0f;
    }
    else
    {
        dist = (float)(2.0 + 3.0 * r01);
    }
    au.mgX = tc.m_X + dx * dist;
    au.mgZ = tc.m_Z + dz * dist;
    if (PointBlockedByBarrier(au.mgX, au.mgZ, rsc::kRadius)) { au.mgX = tc.m_X; au.mgZ = tc.m_Z; }
    au.mgKind = g.type; au.mgGoalHandle = g.handle; au.mgPlaced = (size_t)g.targetPlaced;
    au.mgDestr = AiGoalDestrIndex(g); au.mgLastX = tc.m_X; au.mgLastZ = tc.m_Z;
    au.mgState = 2; au.mgThink = g_aiClock + AiGoalModeRate(au);
    au.mgAttackPlaced = SIZE_MAX;
    au.mgArrived = false;
    au.navPath.clear(); au.navPathIndex = 0; au.navPathGoalCp = -1; au.routeDoneGoal = -1; au.navDirectGoal = -1;
    if (g.team >= 0 && g.team < 8) ++g_mgIssued[g.team];
    if (g_mgOn)
        checkpointf("MODEGOALS %s goal %d \"%s\" team %d t=%.1f: unit %u (placed %d) ordered to (%.1f,%.1f), object at (%.1f,%.1f) %.1f m",
                    g.type == AI_GOAL_DESTROY ? "Destroy" : "Defend", g.handle, g.target.c_str(), g.team, g_aiClock,
                    (unsigned)idx, au.placedIndex, au.mgX, au.mgZ, tc.m_X, tc.m_Z,
                    sqrtf((tc.m_X - pi.position.m_X) * (tc.m_X - pi.position.m_X) + (tc.m_Z - pi.position.m_Z) * (tc.m_Z - pi.position.m_Z)));
}

static void AiGoalModeAgentTick(size_t idx, const std::vector<PlacedInstance>& placedRef)
{
    if (idx >= g_aiUnits.size()) return;
    AIUnitState& au = g_aiUnits[idx];
    if (au.mgKind == 0 || au.mgPlaced == SIZE_MAX) return;
    AiGoalRec* g = AiGoalByHandle(au.mgGoalHandle);
    if (g == nullptr || !g->enabled || (au.aiGoalHandle != g->handle)) { au.mgKind = 0; au.mgGoalHandle = -1; au.mgPlaced = SIZE_MAX; au.mgDestr = -1; return; }
    if (g->type == AI_GOAL_DESTROY && AiGoalTargetDead(*g)) { au.mgKind = 0; au.mgGoalHandle = -1; au.mgPlaced = SIZE_MAX; au.mgDestr = -1; return; }
    if (g_aiClock < au.mgThink) return;
    au.mgThink = g_aiClock + AiGoalModeRate(au);
    Vector3 tc(0.0f, 0.0f, 0.0f);
    if (!AiGoalTargetCenter(*g, tc)) return;
    if (au.placedIndex >= placedRef.size()) return;
    const PlacedInstance& pi = placedRef[au.placedIndex];
    const float move2 = (tc.m_X - au.mgLastX) * (tc.m_X - au.mgLastX) + (tc.m_Z - au.mgLastZ) * (tc.m_Z - au.mgLastZ);
    const float self2 = (tc.m_X - pi.position.m_X) * (tc.m_X - pi.position.m_X) + (tc.m_Z - pi.position.m_Z) * (tc.m_Z - pi.position.m_Z);
    if (g->type == AI_GOAL_DESTROY)
    {
        if (move2 > 15.0f * 15.0f) { AiGoalModeIssue(*g, idx, placedRef); ++g_mgRearmed[g->team]; return; }
    }
    else
    {
        const float lim = (au.mgState == 2) ? 25.0f : 5.0f;
        if (self2 > 50.0f * 50.0f && move2 > lim * lim) { AiGoalModeIssue(*g, idx, placedRef); ++g_mgRearmed[g->team]; return; }
    }
    if (g->type == AI_GOAL_DEFEND && au.mgState == 2)
    {
        const float gx = au.mgX - pi.position.m_X, gz = au.mgZ - pi.position.m_Z;
        if (gx * gx + gz * gz <= 1.5f * 1.5f) au.mgState = 3;
    }
    if (!au.mgArrived)
    {
        const float ax = tc.m_X - pi.position.m_X, az = tc.m_Z - pi.position.m_Z;
        if (ax * ax + az * az <= 5.0f * 5.0f)
        {
            au.mgArrived = true;
            if (g->team >= 0 && g->team < 8) ++g_mgArrived[g->team];
            if (g_mgOn)
                checkpointf("MODEGOALS t=%.1f unit %u reached its %s goal %d: %.1f m from \"%s\"",
                            g_aiClock, (unsigned)idx, g->type == AI_GOAL_DESTROY ? "Destroy" : "Defend", g->handle,
                            sqrtf(ax * ax + az * az), g->target.c_str());
        }
    }
}

static bool AiGoalModeOrderActive(const AIUnitState& au)
{
    return au.mgKind != 0;
}

static void AiGoalModeUpdate(AiGoalRec& g, const std::vector<PlacedInstance>& placedRef)
{
    if (g.type != AI_GOAL_DESTROY && g.type != AI_GOAL_DEFEND) return;
    if (AiGoalModeOldToken()) return;
    if (g.type == AI_GOAL_DESTROY)
    {
        const bool dead = AiGoalTargetDead(g);
        if (g.enabled && dead)
        {
            g.enabled = false;
            for (size_t i : g.members)
                if (i < g_aiUnits.size()) { g_aiUnits[i].mgKind = 0; g_aiUnits[i].mgGoalHandle = -1; g_aiUnits[i].mgPlaced = SIZE_MAX; g_aiUnits[i].mgDestr = -1; }
            g.members.clear();
            if (g_mgOn) checkpointf("MODEGOALS Destroy goal %d \"%s\": target destroyed, goal disabled (members released)",
                                    g.handle, g.target.c_str());
            return;
        }
        if (!g.enabled && !dead)
        {
            g.enabled = true;
            if (g_mgOn) checkpointf("MODEGOALS Destroy goal %d \"%s\": target alive again, goal re-enabled",
                                    g.handle, g.target.c_str());
        }
        if (!g.enabled) return;
    }
    for (size_t i : g.members)
    {
        if (i >= g_aiUnits.size()) continue;
        AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE) continue;
        if (au.mgKind == 0 || au.mgGoalHandle != g.handle) AiGoalModeIssue(g, i, placedRef);
    }
}
static void AiGoalManagerTick(float deltaSec, const std::vector<PlacedInstance>& placedRef)
{
    (void)deltaSec;
    if (AiGoalOldToken()) return;
    AiGoalBuild();
    if (g_aiClock < g_aiGoalNextT) return;
    g_aiGoalNextT = g_aiClock + 1.0f;
    for (size_t i = 0; i < g_aiUnits.size(); ++i) AiGoalMakeSure(i);
    for (AiGoalRec& g : g_aiGoalRecs)
    {
        for (size_t i = g.members.size(); i-- > 0; )
        {
            const size_t idx = g.members[i];
            if (idx >= g_aiUnits.size() || g_aiUnits[idx].life != AI_LIFE_ALIVE
                || g_aiUnits[idx].homeTeam != g.team || g_aiUnits[idx].aiGoalHandle != g.handle)
                g.members.erase(g.members.begin() + (long)i);
        }
        if (g.type == AI_GOAL_CONQUEST) AiGoalConquestUpdate(g);
        AiGoalModeUpdate(g, placedRef);
    }
}

static bool AiGoalTeamConquest(int team)
{
    if (AiGoalOldToken()) return false;
    AiGoalBuild();
    for (const AiGoalRec& g : g_aiGoalRecs)
        if (g.team == team && g.enabled && g.type == AI_GOAL_CONQUEST) return true;
    return false;
}

static void AiGoalCensusTick(float deltaSec, const std::vector<PlacedInstance>& placedRef)
{
    if (!g_aiGoalOn && !AiGoalOldToken()) return;
    for (const AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.homeTeam < 1 || au.homeTeam > 7) continue;
        if (au.cachedTargetCpIndex < 0 || au.cachedTargetCpIndex >= (int)g_commandPosts.size()) continue;
        const CommandPostState& cp = g_commandPosts[(size_t)au.cachedTargetCpIndex];
        if (cp.team >= 1 && IsFriend(au.homeTeam, cp.team) && cp.captureCount > 0 && cp.captureTeam != au.homeTeam)
            g_aiGoalDefendSec[au.homeTeam] += deltaSec;
    }
    static float s_next = 5.0f;
    static float s_t = 0.0f;
    s_t += deltaSec;
    if (g_aiGoalLastPos.size() != g_aiUnits.size())
    {
        g_aiGoalLastPos.assign(g_aiUnits.size(), Vector3(0, 0, 0));
        g_aiGoalHavePos.assign(g_aiUnits.size(), 0);
    }
    if (s_t < s_next) return;
    s_next = s_t + 5.0f;

    struct TeamAcc
    {
        int goals = 0, members = 0, withGoal = 0, noGoal = 0, alive = 0, atPost = 0, moved = 0, idle = 0;
        double orderDist = 0.0; int orderN = 0;
    };
    TeamAcc acc[8];
    for (const AiGoalRec& g : g_aiGoalRecs) if (g.enabled && g.team >= 0 && g.team < 8) { ++acc[g.team].goals; acc[g.team].members += (int)g.members.size(); }

    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.life != AI_LIFE_ALIVE || au.homeTeam < 1 || au.homeTeam > 7 || au.placedIndex >= placedRef.size())
        { g_aiGoalHavePos[i] = 0; continue; }
        const PlacedInstance& pi = placedRef[au.placedIndex];
        TeamAcc& a = acc[au.homeTeam];
        ++a.alive;
        const AiGoalRec* g = au.aiGoalHandle >= 0 ? AiGoalByHandle(au.aiGoalHandle) : nullptr;
        if (g != nullptr && g->team == au.homeTeam) ++a.withGoal; else ++a.noGoal;
        const Vector3 last = g_aiGoalLastPos[i];
        if (!g_aiGoalHavePos[i]) ++a.moved;
        else
        {
            const float dx = pi.position.m_X - last.m_X, dz = pi.position.m_Z - last.m_Z;
            if (dx * dx + dz * dz > 1.0f) ++a.moved; else ++a.idle;
        }
        g_aiGoalHavePos[i] = 1;
        g_aiGoalLastPos[i] = pi.position;
        const bool validCp = au.cachedTargetCpIndex >= 0 && au.cachedTargetCpIndex < (int)g_commandPosts.size();
        if (validCp)
        {
            const CommandPostState& cp = g_commandPosts[(size_t)au.cachedTargetCpIndex];
            const Vector3 gp = cp.hasCaptureRegion ? cp.captureRegionPos : cp.position;
            const float dx = gp.m_X - pi.position.m_X, dz = gp.m_Z - pi.position.m_Z;
            a.orderDist += sqrtf(dx * dx + dz * dz); ++a.orderN;
            if (cp.hasCaptureRegion
                    ? PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, pi.position)
                    : (dx * dx + dz * dz < 4.0f))
                ++a.atPost;
        }
        else if (g != nullptr && g->type == AI_GOAL_CONQUEST && !g_commandPosts.empty())
        {
            float best = 3.4e38f;
            for (const CommandPostState& cp : g_commandPosts)
            {
                if (cp.team >= 1 && IsFriend(au.homeTeam, cp.team)) continue;
                const float dx = cp.position.m_X - pi.position.m_X, dz = cp.position.m_Z - pi.position.m_Z;
                best = fminf(best, sqrtf(dx * dx + dz * dz));
            }
            if (best < 3.4e38f) { a.orderDist += best; ++a.orderN; }
        }
    }

    for (int t = 1; t <= 7; ++t)
    {
        if (acc[t].alive == 0) continue;
        std::string split;
        for (const AiGoalRec& g : g_aiGoalRecs)
            if (g.team == t && g.enabled)
            {
                if (!split.empty()) split += "/";
                split += std::to_string(g.handle) + ":" + std::to_string(g.members.size());
            }
        checkpointf("AIGOALCENSUS t=%.1f team=%d goals=%d members=%d withGoal=%d noGoal=%d assign=%u switch=%u orderDist=%.1f atPost=%d defendSec=%.0f idle=%d/%d split=%s",
                    g_aiClock, t, acc[t].goals, acc[t].members, acc[t].withGoal, acc[t].noGoal,
                    (unsigned)g_aiGoalAssigns[t], (unsigned)g_aiGoalSwitches[t],
                    acc[t].orderN ? (float)(acc[t].orderDist / acc[t].orderN) : -1.0f,
                    acc[t].atPost, g_aiGoalDefendSec[t], acc[t].idle, acc[t].moved,
                    split.empty() ? "-" : split.c_str());
        g_aiGoalAssigns[t] = 0; g_aiGoalSwitches[t] = 0;
    }

    if (!AiGoalModeOldToken())
    {
        for (const AiGoalRec& g : g_aiGoalRecs)
        {
            if (g.type != AI_GOAL_DESTROY && g.type != AI_GOAL_DEFEND) continue;
            int at = 0;
            float hp = -1.0f, maxHp = -1.0f;
            if (g.targetDestr >= 0 && (size_t)g.targetDestr < g_placedDestructibles.size())
            { hp = g_placedDestructibles[(size_t)g.targetDestr].hp; maxHp = g_placedDestructibles[(size_t)g.targetDestr].maxHp; }
            Vector3 tc(0.0f, 0.0f, 0.0f);
            AiGoalRec& gm = const_cast<AiGoalRec&>(g);
            const bool haveTc = AiGoalTargetCenter(gm, tc);
            for (size_t i : g.members)
            {
                if (i >= g_aiUnits.size() || g_aiUnits[i].life != AI_LIFE_ALIVE || !haveTc) continue;
                if (g_placedForScripts == nullptr || g_aiUnits[i].placedIndex >= g_placedForScripts->size()) continue;
                const PlacedInstance& pi = (*g_placedForScripts)[g_aiUnits[i].placedIndex];
                const float dx = tc.m_X - pi.position.m_X, dz = tc.m_Z - pi.position.m_Z;
                if (dx * dx + dz * dz <= 100.0f) ++at;
            }
            checkpointf("MODEGOALS t=%.0f goal %d \"%s\" team %d %s: %u member(s), %d within 10 m, object hp %.0f/%.0f%s",
                        g_aiClock, g.handle, g.target.c_str(), g.team, g.type == AI_GOAL_DESTROY ? "Destroy" : "Defend",
                        (unsigned)g.members.size(), at, hp, maxHp, g.enabled ? "" : " (DISABLED)");
        }
        for (int t = 1; t <= 7; ++t)
        {
            bool any = false;
            for (const AiGoalRec& g : g_aiGoalRecs) if (g.team == t && (g.type == AI_GOAL_DESTROY || g.type == AI_GOAL_DEFEND)) { any = true; break; }
            if (!any) continue;
            checkpointf("MODEGOALS t=%.0f team %d: orders issued %u, reached the object %u, re-goto %u | goal-target bolts %u for %.0f damage",
                        g_aiClock, t, (unsigned)g_mgIssued[t], (unsigned)g_mgArrived[t], (unsigned)g_mgRearmed[t],
                        (unsigned)g_mgObjHits[t], g_mgObjDamage[t]);
        }
    }
}
