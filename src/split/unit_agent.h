#pragma once

enum
{
    AGENT_NONE = 0,
    AGENT_TROOPER = 1,
    AGENT_COMBAT = 2,
    AGENT_BOARD = 3
};
enum
{
    AGENT_STATE_START = 1,
    AGENT_STATE_GOTO = 2,
    AGENT_STATE_PATROL = 3,
    AGENT_STATE_DONE = 100
};
enum
{
    AGENT_COMBAT_ENGAGE = 0,
    AGENT_COMBAT_TURN = 1,
    AGENT_COMBAT_INVESTIGATE = 2,
    AGENT_COMBAT_FLEE = 3
};

static bool g_agentOldDbg = false;
static bool g_spaceAgentOldDbg = false;
static bool g_agentCensusDbg = false;
static bool g_agentTraceDbg = false;
static bool g_agentTokenRead = false;

static uint32_t g_agentTrans[4] = { 0, 0, 0, 0 };
static uint32_t g_agentTransTeam[3] = { 0, 0, 0 };
static uint32_t g_agentTurns = 0, g_agentFlees = 0, g_agentOrders = 0, g_agentBoardTimeouts = 0;
static float g_agentCensusT = -1.0e9f;

static void AgentTokens()
{
    if (g_agentTokenRead) return;
    g_agentTokenRead = true;
    char b[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    g_agentOldDbg = strstr(b, "agentold") != nullptr;
    g_spaceAgentOldDbg = strstr(b, "spacegateold") != nullptr;
    g_agentCensusDbg = strstr(b, "agents") != nullptr;
    g_agentTraceDbg = strstr(b, "agentdbg") != nullptr;
}

static float AgentRate(const AIUnitState& au, const Vector3& pos, const Vector3& playerPos)
{
    const float own = au.agentKind == AGENT_TROOPER ? 2.0f
                    : au.agentKind == AGENT_COMBAT ? 0.4f
                    : 1.0f;
    return own * kAiTierInterval[AiLodTier(pos, playerPos, AiLodPlayerInWorld())];
}

static const char* AgentKindName(int k)
{
    return k == AGENT_TROOPER ? "trooper" : k == AGENT_COMBAT ? "combat" : k == AGENT_BOARD ? "board" : "none";
}

static void AgentSetNext(AIUnitState& au, size_t n, int next, const char* why)
{
    if (next == au.agentNext) return;
    au.agentNext = next;
    if (g_agentTraceDbg)
        checkpointf("AGENT u%u %s state %d -> %d (%s) post %d veh %d tgt %d",
                    (unsigned)n, AgentKindName(au.agentKind), au.agentCur, next, why,
                    au.agentPost, au.agentVeh, au.cachedTargetCpIndex);
}

static void AgentTrooperUpdate(AIUnitState& au, size_t n, const PlacedInstance& pi,
                               const std::vector<PlacedInstance>& placedRef)
{
    if (au.agentPost < 0 || au.agentPost >= (int)g_commandPosts.size()) { AgentSetNext(au, n, AGENT_STATE_DONE, "no post"); return; }
    const CommandPostState& cp = g_commandPosts[(size_t)au.agentPost];
    bool near = false;
    if (cp.hasCaptureRegion) near = PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, pi.position);
    else
    {
        const float dx = cp.position.m_X - pi.position.m_X, dz = cp.position.m_Z - pi.position.m_Z;
        near = dx * dx + dz * dz < 100.0f;
    }
    switch (au.agentCur)
    {
    case AGENT_STATE_START:
        AgentSetNext(au, n, near ? AGENT_STATE_PATROL : AGENT_STATE_GOTO, "start: near post");
        break;
    case AGENT_STATE_GOTO:
        if (au.navFail) AgentSetNext(au, n, AGENT_STATE_DONE, "navigator failed path");
        else if (near) AgentSetNext(au, n, AGENT_STATE_PATROL, "arrived");
        break;
    case AGENT_STATE_PATROL:
        if (au.forceRepick) AgentSetNext(au, n, AGENT_STATE_DONE, "at-post helper done");
        else if (au.cachedTargetCpIndex >= 0 && au.cachedTargetCpIndex != au.agentPost) AgentSetNext(au, n, AGENT_STATE_GOTO, "post changed");
        break;
    default: break;
    }
    (void)placedRef;
}

static void AgentCombatUpdate(AIUnitState& au, size_t n, const PlacedInstance& pi, const Vector3& playerPos)
{
    if (au.agentCur == 2)
    {
        if (au.haveCachedTarget) { au.agentEnterT = g_aiClock; return; }
        if (au.agentCombatMode == AGENT_COMBAT_TURN || au.agentCombatMode == AGENT_COMBAT_FLEE
            || au.agentCombatMode == AGENT_COMBAT_INVESTIGATE)
        {
            if (g_aiClock - au.agentEnterT > 0.0f) AgentSetNext(au, n, AGENT_STATE_DONE, "reaction done");
            return;
        }
        if (g_aiClock - au.agentEnterT >= AgentRate(au, pi.position, playerPos))
            AgentSetNext(au, n, AGENT_STATE_DONE, "target lost");
    }
}

static void AgentBoardUpdate(AIUnitState& au, size_t n)
{
    if (au.vehicle >= 0) { AgentSetNext(au, n, AGENT_STATE_DONE, "boarded"); return; }
    if (au.agentVeh < 0 || au.vehicleClaim != au.agentVeh)
    {
        if (g_aiClock - au.agentEnterT > 30.0f) ++g_agentBoardTimeouts;
        AgentSetNext(au, n, AGENT_STATE_DONE, "claim ended");
        return;
    }
    if (au.agentCur == AGENT_STATE_GOTO && g_aiClock - au.agentEnterT > 30.0f)
    {
        au.vehicleClaim = -1; au.vehicleThinkSec = 10.0f; ++g_agentBoardTimeouts;
        AgentSetNext(au, n, AGENT_STATE_DONE, "30 s walk cap");
    }
    else if (au.agentCur == AGENT_STATE_PATROL && g_aiClock - au.agentEnterT > 10.0f)
    {
        au.vehicleClaim = -1; au.vehicleThinkSec = 10.0f; ++g_agentBoardTimeouts;
        AgentSetNext(au, n, AGENT_STATE_DONE, "10 s enter cap");
    }
}

static void AgentFsmUpdate(AIUnitState& au, size_t n, const PlacedInstance& pi,
                           const std::vector<PlacedInstance>& placedRef, const Vector3& playerPos)
{
    int guard = 0;
    while (au.agentNext != 0 && guard++ < 40)
    {
        au.agentCur = au.agentNext;
        au.agentNext = 0;
        au.agentEnterT = g_aiClock;
        ++g_agentTrans[(au.agentKind >= 0 && au.agentKind <= 3) ? au.agentKind : 0];
        if (pi.team >= 1 && pi.team <= 2) ++g_agentTransTeam[pi.team];
        if (au.agentKind == AGENT_TROOPER)
        {
            if (au.agentCur == AGENT_STATE_GOTO) { au.agentPost = au.cachedTargetCpIndex; ++g_agentOrders; }
        }
        else if (au.agentKind == AGENT_BOARD) au.agentVeh = au.vehicleClaim;
    }
    if (au.agentCur == 0 || au.agentCur == AGENT_STATE_DONE) return;
    if (au.agentKind == AGENT_TROOPER) AgentTrooperUpdate(au, n, pi, placedRef);
    else if (au.agentKind == AGENT_COMBAT) AgentCombatUpdate(au, n, pi, playerPos);
    else if (au.agentKind == AGENT_BOARD) AgentBoardUpdate(au, n);
}

static void AgentDamagedEvent(AIUnitState& au, size_t n, const PlacedInstance& pi, const Vector3& playerPos)
{
    if (au.agentHitT <= au.agentLastEventT) return;
    au.agentLastEventT = au.agentHitT;
    const bool hasWeapons = pi.weaponIndex >= 0;
    if (!hasWeapons) return;
    const float dx = au.agentHitX - pi.position.m_X, dz = au.agentHitZ - pi.position.m_Z;
    const float d2 = dx * dx + dz * dz;
    const float view = AiSightRange(1.0f, false);
    au.agentKind = AGENT_COMBAT; au.agentCur = 0; au.agentNext = 2;
    au.agentEnterT = g_aiClock;
    if (d2 < view * view)
    {
        au.agentCombatMode = AGENT_COMBAT_TURN;
        au.agentTargetX = au.agentHitX; au.agentTargetZ = au.agentHitZ;
        ++g_agentTurns;
        if (g_agentTraceDbg) checkpointf("AGENT u%u damaged -> TURN to (%.1f,%.1f) %.1f m (view %.1f)", (unsigned)n, au.agentHitX, au.agentHitZ, sqrtf(d2), view);
    }
    else if (!pi.isDroideka && au.vehicle < 0)
    {
        const float rx = 2.0f * (float)rand() / (float)RAND_MAX - 1.0f;
        const float rz = 2.0f * (float)rand() / (float)RAND_MAX - 1.0f;
        au.agentCombatMode = AGENT_COMBAT_FLEE;
        au.agentTargetX = pi.position.m_X + rx; au.agentTargetZ = pi.position.m_Z + rz;
        ++g_agentFlees;
        if (g_agentTraceDbg) checkpointf("AGENT u%u damaged -> FLEE to (%.1f,%.1f) (attacker %.1f m > view %.1f)", (unsigned)n, au.agentTargetX, au.agentTargetZ, sqrtf(d2), view);
    }
    else { au.agentKind = AGENT_NONE; au.agentCur = 0; au.agentNext = 0; }
    (void)playerPos;
}

static void AgentVisionEvent(AIUnitState& au, size_t n, const PlacedInstance& pi)
{
    if (!au.haveCachedTarget || au.agentKind == AGENT_COMBAT) return;
    if (pi.isDroideka)
    {
        const float dx = au.cachedTargetPos.m_X - pi.position.m_X, dz = au.cachedTargetPos.m_Z - pi.position.m_Z;
        if (dx * dx + dz * dz > 100.0f) return;
    }
    if (pi.weaponIndex < 0) return;
    au.agentKind = AGENT_COMBAT; au.agentCur = 0; au.agentNext = 2;
    au.agentCombatMode = AGENT_COMBAT_ENGAGE;
    au.agentTargetX = au.cachedTargetPos.m_X; au.agentTargetZ = au.cachedTargetPos.m_Z;
    au.agentEnterT = g_aiClock;
}

static void AgentAudibleEvent(AIUnitState& au, size_t n, const PlacedInstance& pi)
{
    if (au.noiseSerial == au.agentLastNoise) return;
    au.agentLastNoise = au.noiseSerial;
    if (au.noiseSec <= 0.0f || au.agentKind == AGENT_COMBAT || pi.weaponIndex < 0 || pi.isDroideka) return;
    au.agentKind = AGENT_COMBAT; au.agentCur = 0; au.agentNext = 2;
    au.agentCombatMode = AGENT_COMBAT_INVESTIGATE;
    au.agentTargetX = au.noiseX; au.agentTargetZ = au.noiseZ;
    au.agentEnterT = g_aiClock;
}

static void AgentTick(size_t n, AIUnitState& au, const PlacedInstance& pi,
                      const std::vector<PlacedInstance>& placedRef, const Vector3& playerPos)
{
    AgentTokens();
    au.agentOrderDue = false;
    if (g_agentOldDbg) return;
    if (g_aiVehicleNotifyRadius > 0.0f && !g_spaceAgentOldDbg && au.agentKind == AGENT_BOARD
        && (au.vehicleClaim < 0 || au.vehicleClaim != au.agentVeh))
    {
        au.agentKind = AGENT_NONE; au.agentCur = au.agentNext = 0;
    }
    if (au.life != AI_LIFE_ALIVE || pi.team < 0) { au.agentKind = AGENT_NONE; au.agentCur = au.agentNext = 0; return; }
    if (g_aiClock < au.agentThink) return;
    au.agentThink = g_aiClock + AgentRate(au, pi.position, playerPos);

    AgentDamagedEvent(au, n, pi, playerPos);
    if (au.agentKind != AGENT_COMBAT) AgentVisionEvent(au, n, pi);
    if (au.agentKind != AGENT_COMBAT) AgentAudibleEvent(au, n, pi);
    if (au.agentKind != AGENT_COMBAT && au.agentKind != AGENT_BOARD && au.vehicleClaim >= 0 && au.vehicle < 0)
    {
        au.agentKind = AGENT_BOARD; au.agentCur = 0; au.agentNext = AGENT_STATE_GOTO;
        au.agentVeh = au.vehicleClaim; au.agentEnterT = g_aiClock;
    }
    if (au.agentKind == AGENT_NONE && !pi.isDroideka && au.vehicle < 0 && au.vehicleClaim < 0
        && au.cachedTargetCpIndex >= 0 && au.cachedTargetCpIndex < (int)g_commandPosts.size())
    {
        au.agentKind = AGENT_TROOPER; au.agentCur = 0; au.agentNext = AGENT_STATE_START;
        au.agentPost = au.cachedTargetCpIndex; au.agentEnterT = g_aiClock;
    }
    if (au.agentKind == AGENT_COMBAT && au.agentCur == AGENT_STATE_DONE && !au.haveCachedTarget)
        au.agentKind = AGENT_TROOPER;
    if (au.agentKind == AGENT_BOARD && au.agentCur == AGENT_STATE_DONE)
        au.agentKind = AGENT_TROOPER;
    if (au.agentKind == AGENT_TROOPER && au.agentCur == AGENT_STATE_DONE)
    {
        au.agentOrderDue = true;
        au.agentKind = AGENT_NONE;
        au.agentCur = 0; au.agentNext = 0;
    }
    if (au.agentKind == AGENT_TROOPER && au.agentCur != AGENT_STATE_DONE) au.agentOrderDue = true;
    AgentFsmUpdate(au, n, pi, placedRef, playerPos);
    if (g_aiVehicleNotifyRadius > 0.0f && !g_spaceAgentOldDbg && au.agentKind == AGENT_COMBAT
        && (au.agentCur == AGENT_STATE_DONE
            || (!au.haveCachedTarget && au.agentCombatMode == AGENT_COMBAT_ENGAGE)
            || au.agentCombatMode == AGENT_COMBAT_FLEE))
    {
        au.agentKind = AGENT_NONE; au.agentCur = au.agentNext = 0; au.agentOrderDue = true;
    }
    else if (au.agentKind == AGENT_COMBAT && au.agentCur == AGENT_STATE_DONE)
        au.agentKind = AGENT_TROOPER;
}

static void AgentCensusTick(float deltaSec, const std::vector<PlacedInstance>& placedRef)
{
    (void)deltaSec;
    AgentTokens();
    if (!g_agentCensusDbg) return;
    if (g_aiClock - g_agentCensusT < 10.0f) return;
    g_agentCensusT = g_aiClock;
    int troG[3] = { 0, 0, 0 }, troP[3] = { 0, 0, 0 }, comb[3] = { 0, 0, 0 }, board[3] = { 0, 0, 0 }, none[3] = { 0, 0, 0 };
    for (const AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
        const int t = placedRef[au.placedIndex].team;
        if (t < 1 || t > 2) continue;
        if (au.agentKind == AGENT_TROOPER) { if (au.agentCur == AGENT_STATE_PATROL) ++troP[t]; else ++troG[t]; }
        else if (au.agentKind == AGENT_COMBAT) ++comb[t];
        else if (au.agentKind == AGENT_BOARD) ++board[t];
        else ++none[t];
    }
    for (int t = 1; t <= 2; ++t)
        checkpointf("AGENTCENSUS t=%.0f team%d trooper goto=%d patrol=%d combat=%d board=%d none=%d | transitions %u turns %u flees %u orders %u boardtimeouts %u | kinds trooper=%u combat=%u board=%u",
                    g_aiClock, t, troG[t], troP[t], comb[t], board[t], none[t],
                    g_agentTransTeam[t], g_agentTurns, g_agentFlees, g_agentOrders, g_agentBoardTimeouts,
                    g_agentTrans[AGENT_TROOPER], g_agentTrans[AGENT_COMBAT], g_agentTrans[AGENT_BOARD]);
}
