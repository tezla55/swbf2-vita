#pragma once

struct CampBotState
{
    int mode = -1;
    int neg = 0;
    bool noTouch = false;
    std::string mission;
    const CampPlayRule* rules = nullptr;
    size_t ruleCount = 0;

    int set = -1;
    float setT = 0.0f;
    float startClock = -1.0f;
    int lastShotSet = -2;

    float probeT = 0.0f, logT = 0.0f, actionLogT = -10.0f;
    int step = 0;

    int targetAi = -1, targetVeh = -1;
    std::string targetName;
    Vector3 target;
    bool hasTarget = false;
    float targetRepathT = 0.0f;

    std::vector<Vector3> path;
    size_t pathIdx = 0;
    Vector3 pathGoal;
    bool pathDone = false;
    float pathT = 0.0f;
    Vector3 lastPos;
    float stuckT = 0.0f, detourT = 0.0f, detourYaw = 0.0f;
    int stuckCount = 0;

    bool classActive = false;
    float classT = 0.0f;
    float pressT = 0.0f;
    float pressCd = 0.0f;
    int pressBtn = 0;
    int uiRowSeen = -1;
    int uiDir = 0;
    int uiTries = 0;

    float fireT = 0.0f;
    float repairTapT = 0.0f;
    float wantJumpT = 0.0f;
    float noHitT = 0.0f;
    float lastTargetHp = -1.0f;
    int skipAi = -1; float skipUntil = -1.0f;
    Vector3 flankPoint;
    float flankT = 0.0f;
    int padLx = 128, padLy = 128, padRx = 128, padRy = 128;
    int kills = 0;
    int setsDone = 0;
    float lastSetClock = -1.0f;
    std::string lastObjText;
    bool negLogged = false;
    bool ended = false;
    bool failLogged = false;
    float moveCheckT = 0.0f;
    float moveReqT = 0.0f;
    Vector3 moveCheckPos;
    float jetClimbT = 0.0f;
    Vector3 jetAim;
    bool jetHop = false;
};
static CampBotState g_campBot;
static Vector3 g_botPlayerPos;
static const std::vector<ModelData>* g_botUniqueModels = nullptr;
static const TerrainData* g_botTerrain = nullptr;
static PlayerSoldierState* g_botSoldier = nullptr;

static std::string CampBotTokenValue(const char* key)
{
    const std::string& t = AutotestText();
    const size_t p = t.find(key);
    if (p == std::string::npos) return std::string();
    size_t b = p + strlen(key);
    while (b < t.size() && (t[b] == ' ' || t[b] == '\t')) ++b;
    size_t e = b;
    while (e < t.size() && t[e] != ' ' && t[e] != '\t' && t[e] != '\r' && t[e] != '\n') ++e;
    return t.substr(b, e - b);
}

static std::string CampBotLower(std::string s) { for (char& c : s) c = (char)tolower((unsigned char)c); return s; }

static std::string CampBotObjectiveKey()
{
    for (auto it = g_campObjectives.rbegin(); it != g_campObjectives.rend(); ++it)
        if (it->state == 1 && (it->team == 0 || it->team == g_playerTeam)) return it->text;
    return std::string();
}
static std::string CampBotObjectiveText()
{
    const std::string k = CampBotObjectiveKey();
    if (k.empty()) return std::string();
    const std::string t = CampLocText(k);
    return t.empty() ? k : t;
}

static const CampPlayRule* CampBotRuleFor(int set)
{
    if (g_campBot.rules == nullptr) return nullptr;
    for (size_t i = 0; i < g_campBot.ruleCount; ++i)
        if (g_campBot.rules[i].obj == set) return &g_campBot.rules[i];
    return nullptr;
}

static bool CampBotAiAlive(int ai, Vector3& pos)
{
    if (ai < 0 || (size_t)ai >= g_aiUnits.size()) return false;
    const AIUnitState& au = g_aiUnits[(size_t)ai];
    if (au.life != AI_LIFE_ALIVE || au.health <= 0.0f) return false;
    if (g_placedForScripts == nullptr || au.placedIndex >= g_placedForScripts->size()) return false;
    pos = (*g_placedForScripts)[au.placedIndex].position;
    return true;
}

static bool CampBotVehAlive(int vi, Vector3& pos)
{
    if (vi < 0 || (size_t)vi >= g_vehicles.size()) return false;
    const VehicleState& v = g_vehicles[(size_t)vi];
    if (!v.alive) return false;
    if (g_placedForScripts == nullptr || v.placedIndex >= g_placedForScripts->size()) return false;
    pos = (*g_placedForScripts)[v.placedIndex].position;
    return true;
}

static int CampBotFindAi(const char* classes, int teamFilter, bool wrong, Vector3& pos)
{
    int best = -1; float bestD = 1e18f;
    const std::string list = (classes != nullptr) ? classes : "";
    const Vector3 p = g_botPlayerPos;
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        Vector3 tp;
        if (!CampBotAiAlive((int)i, tp)) continue;
        if ((int)i == g_campBot.skipAi && g_aiClock < g_campBot.skipUntil) continue;
        const PlacedInstance& pi = (*g_placedForScripts)[g_aiUnits[i].placedIndex];
        if (teamFilter >= 0 && pi.team != teamFilter) continue;
        if (teamFilter < 0 && pi.team == g_playerTeamForScripts) continue;
        const bool match = list.empty() ? true : CampPlayNameInList(list.c_str(), pi.unitClass);
        if (wrong ? match : !match) continue;
        const float d = (tp.m_X - p.m_X) * (tp.m_X - p.m_X) + (tp.m_Z - p.m_Z) * (tp.m_Z - p.m_Z);
        if (d < bestD) { bestD = d; best = (int)i; pos = tp; }
    }
    return best;
}

static int CampBotFindVeh(const char* classes, bool wrong, Vector3& pos)
{
    int best = -1; float bestD = 1e18f;
    const std::string list = (classes != nullptr) ? classes : "";
    const Vector3 p = g_botPlayerPos;
    for (size_t i = 0; i < g_vehicles.size(); ++i)
    {
        Vector3 tp;
        if (!CampBotVehAlive((int)i, tp)) continue;
        const VehicleState& v = g_vehicles[i];
        if (v.isTurret) continue;
        const bool match = list.empty() ? true : CampPlayNameInList(list.c_str(), v.cls);
        if (wrong ? match : !match) continue;
        const float d = (tp.m_X - p.m_X) * (tp.m_X - p.m_X) + (tp.m_Z - p.m_Z) * (tp.m_Z - p.m_Z);
        if (d < bestD) { bestD = d; best = (int)i; pos = tp; }
    }
    return best;
}

static int CampBotFindStation(const char* names, Vector3& pos)
{
    const std::string list = (names != nullptr) ? names : "";
    int best = -1; float bestD = 1e18f;
    int dead = -1; float deadD = 1e18f;
    for (size_t i = 0; i < g_stations.size(); ++i)
    {
        const PowerupStationState& st = g_stations[i];
        if (st.name.empty()) continue;
        if (!CampPlayNameInList(list.c_str(), st.name)) continue;
        const float d = (st.position.m_X - g_botPlayerPos.m_X) * (st.position.m_X - g_botPlayerPos.m_X)
                      + (st.position.m_Z - g_botPlayerPos.m_Z) * (st.position.m_Z - g_botPlayerPos.m_Z);
        if (d < bestD) { bestD = d; best = (int)i; pos = st.position; }
        if ((!st.alive || st.hitPoints <= 0.0f) && d < deadD) { deadD = d; dead = (int)i; }
    }
    if (dead >= 0) { pos = g_stations[(size_t)dead].position; return dead; }
    return best;
}

static CtfFlagState* CampBotFlag(const char* name)
{
    if (name == nullptr || name[0] == 0) return nullptr;
    for (CtfFlagState& f : g_ctfFlags) if (strcasecmp(f.name.c_str(), name) == 0) return &f;
    return nullptr;
}

static std::string CampBotNeedClass(const CampPlayRule* r)
{
    if (r == nullptr) return std::string();
    if (r->kind == CPLAY_CLASS) return CampBotLower(r->arg != nullptr ? r->arg : "");
    const std::string w = CampBotLower(r->arg3 != nullptr ? r->arg3 : "");
    if (w.find("lightsaber") != std::string::npos || w.find("sabre") != std::string::npos) return "mace";
    if (w.find("sniper") != std::string::npos) return "sniper";
    if (w.find("rocket") != std::string::npos) return "rocket";
    return std::string();
}

static uint8_t CampBotAxis(float v, uint8_t centre)
{
    float c = centre ? (float)centre : 128.0f;
    if (c < 96.0f || c > 160.0f) c = 128.0f;
    int raw = (int)lroundf(c + v * ((v >= 0.0f) ? (255.0f - c) : c));
    if (raw < 8) raw = 8;
    if (raw > 255) raw = 255;
    return (uint8_t)raw;
}
static float CampBotWrap(float a) { while (a > 3.14159265f) a -= 6.2831853f; while (a < -3.14159265f) a += 6.2831853f; return a; }
static float CampBotYawTo(const Vector3& from, const Vector3& to) { return atan2f(-(to.m_X - from.m_X), -(to.m_Z - from.m_Z)); }
static float CampBotLookMag(float err, float gain)
{
    if (err == 0.0f) return 0.0f;
    float m = fabsf(err) * gain;
    if (m < 0.55f) m = 0.55f;
    if (m > 1.0f) m = 1.0f;
    return (err < 0.0f) ? -m : m;
}

static bool CampBotAimAt(const Vector3& p, float eyeY, float& yawErr, float& pitchErr)
{
    PlayerSoldierState& s = *g_botSoldier;
    const float dx = p.m_X - s.position.m_X, dz = p.m_Z - s.position.m_Z;
    const float horiz = sqrtf(dx * dx + dz * dz);
    const float dy = (p.m_Y + eyeY) - (s.position.m_Y + 1.55f);
    const float wantYaw = atan2f(-dx, -dz);
    const float wantPitch = atan2f(dy, fmaxf(horiz, 0.05f));
    yawErr = CampBotWrap(wantYaw - s.yaw);
    pitchErr = CampBotWrap(wantPitch - s.pitch);
    const float lx = CampBotLookMag(yawErr, 3.0f);
    float ly = CampBotLookMag(pitchErr, 3.0f);
    const int mode = g_playerIsHero ? CTRL_MODE_JEDI : CTRL_MODE_SOLDIER;
    if (g_optFlipY[mode] != kRetailFlipY[mode]) ly = -ly;
    g_campBot.padRx = CampBotAxis(-lx, g_axisCentreRX);
    g_campBot.padRy = CampBotAxis(-ly, g_axisCentreRY);
    return fabsf(yawErr) < 0.055f && fabsf(pitchErr) < 0.09f;
}

static float CampBotWalkTo(const Vector3& goal, float stopDist, float deltaSec)
{
    PlayerSoldierState& s = *g_botSoldier;
    g_campBot.pathT += deltaSec;
    const float tdx = goal.m_X - g_campBot.pathGoal.m_X, tdz = goal.m_Z - g_campBot.pathGoal.m_Z;
    const bool goalMoved = (tdx * tdx + tdz * tdz) > 16.0f;
    const float dGoal = sqrtf((goal.m_X - s.position.m_X) * (goal.m_X - s.position.m_X) + (goal.m_Z - s.position.m_Z) * (goal.m_Z - s.position.m_Z));
    if (!g_campBot.pathDone && (g_campBot.path.empty() || goalMoved))
    {
        g_campBot.pathT = 0.0f;
        g_campBot.pathGoal = goal;
        g_campBot.pathDone = false;
        g_campBot.path.clear(); g_campBot.pathIdx = 0;
        if (dGoal > 7.0f && !g_navHubs.empty())
        {
            const int sh = NavNearestHub(s.position), gh = NavNearestHub(goal);
            std::vector<uint16_t> hubs;
            if (sh >= 0 && gh >= 0 && NavFindPath(sh, gh, hubs))
                for (uint16_t h : hubs) if ((size_t)h < g_navHubs.size()) g_campBot.path.push_back(g_navHubs[(size_t)h].position);
            static int s_pdbg = 0;
            if (g_campBot.set == 10 && s_pdbg < 4)
            {
                ++s_pdbg;
                checkpointf("CAMPBOT2 path dbg: from hub %d (%.1f,%.1f,%.1f) to hub %d (%.1f,%.1f,%.1f) goal (%.1f,%.1f,%.1f) -> %u hub(s)",
                            sh, sh >= 0 ? g_navHubs[(size_t)sh].position.m_X : 0.0f, sh >= 0 ? g_navHubs[(size_t)sh].position.m_Y : 0.0f, sh >= 0 ? g_navHubs[(size_t)sh].position.m_Z : 0.0f,
                            gh, gh >= 0 ? g_navHubs[(size_t)gh].position.m_X : 0.0f, gh >= 0 ? g_navHubs[(size_t)gh].position.m_Y : 0.0f, gh >= 0 ? g_navHubs[(size_t)gh].position.m_Z : 0.0f,
                            goal.m_X, goal.m_Y, goal.m_Z, (unsigned)g_campBot.path.size());
                for (size_t hh = 0; hh < g_campBot.path.size(); ++hh)
                    checkpointf("CAMPBOT2 path dbg hub %u: (%.1f,%.1f,%.1f)", (unsigned)hh, g_campBot.path[hh].m_X, g_campBot.path[hh].m_Y, g_campBot.path[hh].m_Z);
            }
        }
        if (g_campBot.path.empty()) g_campBot.pathDone = true;
    }
    Vector3 movePt = goal;
    if (!g_campBot.path.empty())
    {
        while (g_campBot.pathIdx < g_campBot.path.size())
        {
            const Vector3& h = g_campBot.path[g_campBot.pathIdx];
            const float hd = sqrtf((h.m_X - s.position.m_X) * (h.m_X - s.position.m_X) + (h.m_Z - s.position.m_Z) * (h.m_Z - s.position.m_Z));
            float reach = 2.2f;
            for (const NavHub& nh : g_navHubs)
                if (fabsf(nh.position.m_X - h.m_X) < 0.01f && fabsf(nh.position.m_Z - h.m_Z) < 0.01f)
                { reach = fminf(fmaxf(2.2f, nh.radius * 0.8f), 12.0f); break; }
            if (hd < reach && fabsf(h.m_Y - s.position.m_Y) < 2.5f) { ++g_campBot.pathIdx; continue; }
            movePt = h; break;
        }
        if (g_campBot.pathIdx >= g_campBot.path.size()) movePt = goal;
    }
    if (g_campBot.flankT > 0.0f)
    {
        g_campBot.flankT -= deltaSec;
        movePt = g_campBot.flankPoint;
        g_campBot.detourT = 0.0f;
    }
    float faceYaw = CampBotYawTo(s.position, movePt);
    const float mdx = movePt.m_X - s.position.m_X, mdz = movePt.m_Z - s.position.m_Z;
    const float md = sqrtf(mdx * mdx + mdz * mdz);
    if (md > 0.6f)
    {
        auto clearHeading = [&](float off) -> bool
        {
            const float f = faceYaw + off;
            const Vector3 dir(-sinf(f), 0.0f, -cosf(f));
            float hd = 0.0f; Vector3 hp;
            return !FireRayHitTest(Vector3(s.position.m_X, s.position.m_Y + 1.0f, s.position.m_Z), dir, 3.2f,
                                   *g_botUniqueModels, *g_placedForScripts, hd, hp, SIZE_MAX, false);
        };
        static const float kOff[] = { 0.0f, 0.30f, -0.30f, 0.60f, -0.60f, 0.95f, -0.95f, 1.35f, -1.35f };
        bool found = false;
        for (float off : kOff) if (clearHeading(off)) { faceYaw += off; found = true; break; }
        if (!found) { faceYaw += 1.5707963f; g_campBot.wantJumpT = 0.12f; }
    }
    g_campBot.stuckT += deltaSec;
    if (g_campBot.stuckT >= 1.5f)
    {
        const float moved = sqrtf((s.position.m_X - g_campBot.lastPos.m_X) * (s.position.m_X - g_campBot.lastPos.m_X)
                                + (s.position.m_Z - g_campBot.lastPos.m_Z) * (s.position.m_Z - g_campBot.lastPos.m_Z));
        g_campBot.stuckT = 0.0f; g_campBot.lastPos = s.position;
        if (dGoal > stopDist + 1.0f && moved < 0.4f)
        {
            if (++g_campBot.stuckCount >= 2)
            {
                g_campBot.stuckCount = 0;
                {
                    auto jl = g_unitClassLoadout.find(s.loadoutClass);
                    if (jl != g_unitClassLoadout.end() && jl->second.hasJet && s.jetFuel >= jl->second.jetFuelMin
                        && g_campBot.jetClimbT <= 0.0f)
                    {
                        g_campBot.jetAim = (goal.m_Y - s.position.m_Y > 2.0f && dGoal < 60.0f)
                                             ? goal
                                             : ((g_campBot.pathIdx < g_campBot.path.size()) ? g_campBot.path[g_campBot.pathIdx] : goal);
                        g_campBot.jetHop = !(goal.m_Y - s.position.m_Y > 2.0f && dGoal < 60.0f);
                        g_campBot.jetClimbT = 4.0f;
                        checkpointf("CAMPBOT2 JET: hop toward (%.1f,%.1f,%.1f) from (%.1f,%.1f,%.1f) - stuck against geometry (fuel %.2f)",
                                    g_campBot.jetAim.m_X, g_campBot.jetAim.m_Y, g_campBot.jetAim.m_Z,
                                    s.position.m_X, s.position.m_Y, s.position.m_Z, s.jetFuel);
                        return dGoal;
                    }
                }
                if (!g_campBot.path.empty() && g_campBot.pathIdx + 1 < g_campBot.path.size())
                {
                    ++g_campBot.pathIdx;
                    checkpointf("CAMPBOT STUCK at (%.1f,%.1f,%.1f): hub %u unreachable, skipping to %u of %u",
                                s.position.m_X, s.position.m_Y, s.position.m_Z, (unsigned)(g_campBot.pathIdx - 1),
                                (unsigned)g_campBot.pathIdx, (unsigned)g_campBot.path.size());
                }
                else
                {
                    g_campBot.pathDone = true;
                    if (goal.m_Y - s.position.m_Y > 3.5f && dGoal < 30.0f)
                    {
                        auto jl = g_unitClassLoadout.find(s.loadoutClass);
                        if (jl != g_unitClassLoadout.end() && jl->second.hasJet && g_campBot.jetClimbT <= 0.0f)
                        {
                            g_campBot.jetClimbT = 6.0f;
                            g_campBot.jetAim = goal; g_campBot.jetHop = false;
                            g_campBot.flankT = 0.0f;
                            checkpointf("CAMPBOT2 JET: goal (%.1f,%.1f,%.1f) is %.1f m ABOVE the player at (%.1f,%.1f,%.1f) and the nav graph ends here - trying the jetpack",
                                        goal.m_X, goal.m_Y, goal.m_Z, goal.m_Y - s.position.m_Y,
                                        s.position.m_X, s.position.m_Y, s.position.m_Z);
                            return dGoal;
                        }
                    }
                    g_campBot.detourT = 1.0f;
                    g_campBot.detourYaw = (g_campBot.detourYaw > 0.0f ? -1.2f : 1.2f);
                    g_campBot.wantJumpT = 0.12f;
                    const float gy = CampBotYawTo(s.position, goal);
                    const float side = (g_campBot.detourYaw > 0.0f ? 1.0f : -1.0f);
                    g_campBot.flankPoint = Vector3(s.position.m_X - sinf(gy + side * 1.5707963f) * 7.0f,
                                                   s.position.m_Y,
                                                   s.position.m_Z - cosf(gy + side * 1.5707963f) * 7.0f);
                    g_campBot.flankT = 2.5f;
                    checkpointf("CAMPBOT STUCK at (%.1f,%.1f,%.1f) going to (%.1f,%.1f,%.1f) - jumping, then flanking to (%.1f,%.1f,%.1f)",
                                s.position.m_X, s.position.m_Y, s.position.m_Z, goal.m_X, goal.m_Y, goal.m_Z,
                                g_campBot.flankPoint.m_X, g_campBot.flankPoint.m_Y, g_campBot.flankPoint.m_Z);
                }
            }
        }
        else g_campBot.stuckCount = 0;
    }
    if (g_campBot.detourT > 0.0f) { g_campBot.detourT -= deltaSec; faceYaw += g_campBot.detourYaw; }
    if (g_botTerrain != nullptr && s.grounded)
    {
        auto edgeAhead = [&](float yaw) -> bool
        {
            uint32_t hint = 0; float gy = 0.0f; Vector3 gn;
            const float ax = s.position.m_X - sinf(yaw) * 2.2f, az = s.position.m_Z - cosf(yaw) * 2.2f;
            if (!GetCombinedGroundHeightAt(*g_botTerrain, *g_botUniqueModels, *g_placedForScripts, ax, s.position.m_Y + 0.6f, az,
                                           hint, gy, gn, SIZE_MAX, false, false, nullptr)) return true;
            const float drop = s.position.m_Y - gy;
            return drop > ((goal.m_Y < s.position.m_Y - 4.0f) ? 12.0f : 4.0f);
        };
        if (edgeAhead(faceYaw))
        {
            static const float kSide[] = { 0.5f, -0.5f, 1.0f, -1.0f, 1.6f, -1.6f };
            bool side = false;
            for (float off : kSide) if (!edgeAhead(faceYaw + off)) { faceYaw += off; side = true; break; }
            if (!side)
            {
                g_campBot.padLx = 128; g_campBot.padLy = 128;
                g_campBot.padRx = CampBotAxis(-CampBotLookMag(CampBotWrap(faceYaw + 3.14159265f - s.yaw), 2.2f), g_axisCentreRX);
                g_campBot.padRy = 128;
                if (g_campBot.stuckCount == 0)
                    checkpointf("CAMPBOT2 EDGE: no ground 2.2 m ahead at (%.1f,%.1f,%.1f) toward (%.1f,%.1f,%.1f) - not walking off it",
                                s.position.m_X, s.position.m_Y, s.position.m_Z, goal.m_X, goal.m_Y, goal.m_Z);
                return dGoal;
            }
        }
    }
    float yawErr = CampBotWrap(faceYaw - s.yaw);
    const float lx = CampBotLookMag(yawErr, 2.2f);
    g_campBot.padRx = CampBotAxis(-lx, g_axisCentreRX);
    g_campBot.padRy = 128;
    g_campBot.padLx = 128;
    g_campBot.padLy = ((dGoal > stopDist) || g_campBot.flankT > 0.0f) ? 0 : 128;
    static float s_moveLog = 0.0f;
    s_moveLog += deltaSec;
    if (s_moveLog >= 5.0f)
    {
        s_moveLog = 0.0f;
        checkpointf("CAMPBOT MOVE pos (%.1f,%.1f,%.1f) -> goal (%.1f,%.1f,%.1f) d %.1f | movePt (%.1f,%.1f,%.1f) | hubs %u idx %u | yaw %.2f want %.2f err %.2f | vf %.2f grounded %d | veh %d hp %.0f thrown %d pause %d dying %d alive %d respawn %.2f",
                    s.position.m_X, s.position.m_Y, s.position.m_Z, goal.m_X, goal.m_Y, goal.m_Z, dGoal,
                    movePt.m_X, movePt.m_Y, movePt.m_Z, (unsigned)g_campBot.path.size(), (unsigned)g_campBot.pathIdx,
                    s.yaw, faceYaw, yawErr, s.velForward, (int)s.grounded, g_playerVehicle, s.health,
                    (int)s.thrown, (int)UiPausesGame(), (int)s.dying, (int)g_playerAliveForAI, s.respawnTimer);
    }
    return dGoal;
}

static float CampBotVehAimSteer(VehicleState& v, const Vector3& tp, float stopDist, bool& aligned, float& yawErrOut, float& pitchErrOut)
{
    const Vector3 vp = (*g_placedForScripts)[v.placedIndex].position;
    const float dx = tp.m_X - vp.m_X, dz = tp.m_Z - vp.m_Z;
    const float dist = sqrtf(dx * dx + dz * dz);
    const float wantYaw = atan2f(-dx, -dz);
    const float aimYaw = v.yaw + v.aimYawOff;
    const float dy = (tp.m_Y + 1.5f) - (vp.m_Y + 1.5f);
    yawErrOut = CampBotWrap(wantYaw - aimYaw);
    pitchErrOut = CampBotWrap(atan2f(dy, fmaxf(dist, 0.05f)) - v.aimPitch);
    const float lx = CampBotLookMag(yawErrOut, 3.0f);
    float ly = CampBotLookMag(pitchErrOut, 3.0f);
    if (g_optFlipY[CTRL_MODE_VEHICLE] != kRetailFlipY[CTRL_MODE_VEHICLE]) ly = -ly;
    g_campBot.padRx = CampBotAxis(-lx, g_axisCentreRX);
    g_campBot.padRy = CampBotAxis(-ly, g_axisCentreRY);
    aligned = fabsf(yawErrOut) < 0.045f && fabsf(pitchErrOut) < 0.09f;
    const float hullErr = CampBotWrap(wantYaw - v.yaw);
    if (fabsf(hullErr) > 0.10f)
    {
        float m = fminf(1.0f, fabsf(hullErr) / 0.9f);
        if (m < 0.55f) m = 0.55f;
        g_campBot.padLx = CampBotAxis((hullErr > 0.0f) ? -m : m, 128);
        g_campBot.padLy = 128;
    }
    else
    {
        g_campBot.padLx = 128;
        g_campBot.padLy = (dist > stopDist) ? 0 : 128;
    }
    return dist;
}

static void CampBotProbeGround(const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                               const std::vector<PlacedInstance>& placed)
{
    static int s_done = 0;
    if (s_done != 0) return;
    if (!AutotestHas("cbprobe")) return;
    CtfFlagState* f = CampBotFlag("holocron");
    if (f == nullptr) return;
    s_done = 1;
    const Vector3 c = f->freePos;
    checkpointf("CAMPBOTPROBE holocron at (%.1f,%.1f,%.1f) bound r %.2f, band %.1f..%.1f (4 m grid, . = none)",
                c.m_X, c.m_Y, c.m_Z, f->boundRadius, c.m_Y - 6.0f, c.m_Y + 1.7f);
    for (int gz = -60; gz <= 60; gz += 4)
    {
        std::string row;
        for (int gx = -60; gx <= 60; gx += 4)
        {
            uint32_t hint = 0; float gy = 0.0f; Vector3 gn;
            const bool ok = GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, c.m_X + (float)gx,
                                                      c.m_Y + 1.0f, c.m_Z + (float)gz, hint, gy, gn, SIZE_MAX, false, false, nullptr);
            if (!ok) { row += "  ."; continue; }
            char b[8]; snprintf(b, sizeof(b), "%3d", (int)lroundf(gy)); row += b;
        }
        checkpointf("CAMPBOTPROBE z%+03d: %s", gz, row.c_str());
    }
}

static bool CampBotHighStage(const Vector3& flag, const Vector3& me, const TerrainData& terrainData,
                             const std::vector<ModelData>& uniqueModels, Vector3& out)
{
    float bestD = 1e18f; bool found = false;
    for (int gz = -26; gz <= 26; gz += 2)
        for (int gx = -26; gx <= 26; gx += 2)
        {
            uint32_t hint = 0; float gy = 0.0f; Vector3 gn;
            const float x = flag.m_X + (float)gx, z = flag.m_Z + (float)gz;
            if (!GetCombinedGroundHeightAt(terrainData, uniqueModels, *g_placedForScripts, x, flag.m_Y + 1.0f, z,
                                           hint, gy, gn, SIZE_MAX, false, false, nullptr)) continue;
            if (gy < flag.m_Y - 2.5f || gy > flag.m_Y + 1.5f) continue;
            const float dx = x - me.m_X, dz = z - me.m_Z;
            const float d2 = dx * dx + dz * dz;
            if (d2 < 9.0f) continue;
            if (d2 < bestD) { bestD = d2; out = Vector3(x, gy, z); found = true; }
        }
    return found;
}

static bool CampBotPress(uint32_t btn)
{    if (g_campBot.pressT > 0.0f || g_campBot.pressCd > 0.0f) return false;
    g_campBot.pressBtn = (int)btn;
    g_campBot.pressT = 0.06f;
    g_campBot.pressCd = 0.22f;
    return true;
}
static void CampBotApplyPress(SceCtrlData& pad)
{
    if (g_campBot.pressCd > 0.0f) g_campBot.pressCd -= 0.033f;
    if (g_campBot.pressT > 0.0f) { pad.buttons |= (uint32_t)g_campBot.pressBtn; g_campBot.pressT -= 0.033f; }
}

static bool CampBotJetClimb(const Vector3& tp, PlayerSoldierState& s, float deltaSec, SceCtrlData& pad)
{
    if (g_campBot.jetClimbT <= 0.0f) return false;
    auto lit = g_unitClassLoadout.find(s.loadoutClass);
    if (lit == g_unitClassLoadout.end() || !lit->second.hasJet) { g_campBot.jetClimbT = 0.0f; return false; }
    const UnitLoadout& jl = lit->second;
    g_campBot.jetClimbT -= deltaSec;
    const float fy = CampBotYawTo(s.position, tp);
    const bool hoverClimb = jl.jetHover && !g_campBot.jetHop;
    const float wantPitch = hoverClimb ? 1.05f : 0.0f;
    const float lx = CampBotLookMag(CampBotWrap(fy - s.yaw), 2.2f);
    float ly = CampBotLookMag(CampBotWrap(wantPitch - s.pitch), 3.0f);
    if (g_optFlipY[CTRL_MODE_SOLDIER] != kRetailFlipY[CTRL_MODE_SOLDIER]) ly = -ly;
    pad.rx = CampBotAxis(-lx, g_axisCentreRX);
    pad.ry = CampBotAxis(-ly, g_axisCentreRY);
    pad.lx = 128; pad.ly = 0;
    if (s.grounded)
    {
        if (CampBotPress(SCE_CTRL_CROSS))
            checkpointf("CAMPBOT2 JET: jump (goal is %.1f m above at (%.1f,%.1f,%.1f))", tp.m_Y - s.position.m_Y, tp.m_X, tp.m_Y, tp.m_Z);
    }
    else if (!s.jetting && s.jetFuel >= jl.jetFuelMin)
    {
        if (CampBotPress(SCE_CTRL_CROSS))
            checkpointf("CAMPBOT2 JET: ignite in the air (fuel %.2f, y %.2f)", s.jetFuel, s.position.m_Y);
    }
    else if (s.jetting && hoverClimb && tp.m_Y - s.position.m_Y < 1.2f)
    {
        if (CampBotPress(SCE_CTRL_CROSS))
            checkpointf("CAMPBOT2 JET: cut at the goal's height (y %.2f, goal %.2f)", s.position.m_Y, tp.m_Y);
    }
    CampBotApplyPress(pad);
    if (g_campBot.jetClimbT <= 0.0f || (!g_campBot.jetHop && tp.m_Y - s.position.m_Y < 0.6f) || s.jetFuel <= 0.0f)
    {
        g_campBot.jetClimbT = 0.0f; g_campBot.jetHop = false;
        checkpointf("CAMPBOT2 JET: stop at y %.2f (goal y %.2f, fuel %.2f, grounded %d)", s.position.m_Y, tp.m_Y, s.jetFuel, (int)s.grounded);
    }
    return true;
}

static void CampBotDriveUnitScreen(SceCtrlData& pad, const std::string& want)
{
    if (g_uiStack.empty()) return;
    UiScreenState& top = g_uiStack.back();
    if (top.id == UI_SCREEN_FACTION || top.id == UI_SCREEN_POST)
    {
        if (g_campBot.pressT <= 0.0f) CampBotPress(SCE_CTRL_CROSS);
        return;
    }
    if (top.id != UI_SCREEN_UNIT) return;
    if (g_uiUnitRoster.empty()) return;
    int wantRow = -1;
    if (!want.empty())
        for (size_t i = 0; i < g_uiUnitRoster.size(); ++i)
            if (CampBotLower(g_uiUnitRoster[i]).find(want) != std::string::npos) { wantRow = (int)i; break; }
    else wantRow = (top.cursor >= 0 && (size_t)top.cursor < g_uiUnitRoster.size()) ? top.cursor : 0;
    if (wantRow < 0)
    {
        static float s_noRowT = 0.0f;
        s_noRowT += 0.033f;
        if (s_noRowT >= 2.0f)
        {
            s_noRowT = 0.0f;
            checkpointf("CAMPBOT class menu: \"%s\" is not on the %u-row roster yet - waiting",
                        want.c_str(), (unsigned)g_uiUnitRoster.size());
        }
        return;
    }
    if (top.cursor == wantRow)
    {
        if (g_campBot.pressT <= 0.0f) CampBotPress(SCE_CTRL_CROSS);
        return;
    }
    const uint32_t dir = (top.cursor < wantRow) ? SCE_CTRL_RIGHT : SCE_CTRL_LEFT;
    if (g_campBot.pressT <= 0.0f)
    {
        CampBotPress(dir);
        if (++g_campBot.uiTries <= 24)
            checkpointf("CAMPBOT class menu: cursor %d -> %d (wanted \"%s\", %u row(s))",
                        top.cursor, wantRow, want.c_str(), (unsigned)g_uiUnitRoster.size());
    }
}

static bool g_geo1cOn = false, g_geo1cRead = false;
static float g_geo1cT = -1.0f;
static std::vector<Vector3> g_geo1cPrev;
static std::vector<uint8_t> g_geo1cPrevOk;
static std::vector<uint8_t> g_geo1cWasAlive;
static void Geo1cInstrument(float clock)
{
    if (!g_geo1cRead)
    {
        g_geo1cRead = true;
        g_geo1cOn = AutotestHas("campgeo");
        if (g_geo1cOn)
        {
            checkpointf("GEOFIX test tooling (campgeo): read-only census for the owner's geo1c_c notes");
            int pads = 0;
            if (g_placedForScripts != nullptr)
                for (size_t i = 0; i < g_placedForScripts->size(); ++i)
                {
                    const PlacedInstance& pi = (*g_placedForScripts)[i];
                    if (pi.instName.find("pad") == std::string::npos && pi.stationIndex < 0) continue;
                    if (pads++ < 16)
                        checkpointf("GEOFIX placed #%u name \"%s\" class \"%s\" station %d pos (%.1f,%.1f,%.1f)",
                                    (unsigned)i, pi.instName.c_str(), pi.worldClass.c_str(), pi.stationIndex,
                                    pi.position.m_X, pi.position.m_Y, pi.position.m_Z);
                }
            checkpointf("GEOFIX placed pad/station rows: %d of %u placed", pads,
                        g_placedForScripts != nullptr ? (unsigned)g_placedForScripts->size() : 0u);
            g_geo1cPrev.resize(g_aiUnits.size()); g_geo1cPrevOk.assign(g_aiUnits.size(), 0);
            g_geo1cWasAlive.assign(g_aiUnits.size(), 0);
            for (size_t i = 0; i < g_aiUnits.size(); ++i) g_geo1cWasAlive[i] = (g_aiUnits[i].life == AI_LIFE_ALIVE);
            g_geo1cT = clock;
        }
    }
    if (!g_geo1cOn) return;

    for (size_t i = 0; i < g_aiUnits.size() && i < g_geo1cWasAlive.size(); ++i)
    {
        const bool alive = (g_aiUnits[i].life == AI_LIFE_ALIVE);
        if (g_geo1cWasAlive[i] && !alive && g_aiUnits[i].placedIndex < g_placedForScripts->size())
        {
            const PlacedInstance& pi = (*g_placedForScripts)[g_aiUnits[i].placedIndex];
            checkpointf("GEOFIX death t=%.1f u%u team %d class \"%s\" at (%.2f,%.2f,%.2f) cause \"%s\"",
                        clock, (unsigned)i, g_aiUnits[i].homeTeam,
                        g_aiUnits[i].placedIndex < g_placedForScripts->size() ? (*g_placedForScripts)[g_aiUnits[i].placedIndex].unitClass.c_str() : "?",
                        pi.position.m_X, pi.position.m_Y, pi.position.m_Z, g_damageSource ? g_damageSource : "-");
        }
        g_geo1cWasAlive[i] = alive;
    }

    if (clock - g_geo1cT < 5.0f) return;
    const float dt = clock - g_geo1cT;
    g_geo1cT = clock;
    for (int team = 1; team <= 4; ++team)
    {
        int alive = 0, frozen = 0, total = 0;
        float spd = 0.0f;
        for (size_t i = 0; i < g_aiUnits.size(); ++i)
        {
            const AIUnitState& au = g_aiUnits[i];
            if (au.homeTeam != team) continue;
            ++total;
            const bool a = (au.life == AI_LIFE_ALIVE);
            if (!a || au.placedIndex >= g_placedForScripts->size()) { g_geo1cPrevOk[i] = 0; continue; }
            const Vector3& p = (*g_placedForScripts)[au.placedIndex].position;
            ++alive;
            if (g_geo1cPrevOk[i])
            {
                const float dx = p.m_X - g_geo1cPrev[i].m_X, dz = p.m_Z - g_geo1cPrev[i].m_Z;
                const float d = sqrtf(dx * dx + dz * dz);
                spd += d / dt;
                if (d < 0.05f * dt) ++frozen;
            }
            g_geo1cPrev[i] = p; g_geo1cPrevOk[i] = 1;
        }
        checkpointf("GEOFIX t=%.1f team %d: alive %d of %d, mean speed %.2f m/s, frozen %d", clock, team, alive, total,
                    alive > 0 ? spd / (float)alive : 0.0f, frozen);
    }
    for (int slot = 1; slot <= 2; ++slot)
    {
        const int t = slot;
        if ((size_t)t >= g_teams.size()) continue;
        const bool infinite = !g_teamScoreActive && g_teams[t].reinforcementCount < 0;
        char rText[24];
        const char* branch = "reinf";
        if (g_teamScoreActive)
        {
            const int lim = HudScoreLimit();
            if (lim > 0) { snprintf(rText, sizeof(rText), "%d/%d", g_teams[t].score, lim); branch = "score/limit"; }
            else         { snprintf(rText, sizeof(rText), "%d", g_teams[t].score); branch = "score"; }
        }
        else if (infinite) snprintf(rText, sizeof(rText), "--");
        else               snprintf(rText, sizeof(rText), "%d", g_teams[t].reinforcementCount);
        checkpointf("GEOFIX HUD t=%.1f slot %d (team %d) = \"%s\" [%s] | scoreActive %d score %d limit %d reinf %d showPoints %d",
                    clock, slot, t, rText, branch, (int)g_teamScoreActive, g_teams[t].score, HudScoreLimit(),
                    g_teams[t].reinforcementCount, (int)g_teams[t].showPoints);
    }
    checkpointf("GEOFIX scoutscan units %u", (unsigned)g_aiUnits.size());
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.homeTeam != 4) continue;
        checkpointf("GEOFIX scout hook u%u life %d placed %u", (unsigned)i, (int)au.life, (unsigned)au.placedIndex);
        if (au.life != AI_LIFE_ALIVE) continue;
        if (g_placedForScripts == nullptr || au.placedIndex >= g_placedForScripts->size()) continue;
        const PlacedInstance& pi = (*g_placedForScripts)[au.placedIndex];
        checkpointf("GEOFIX scout u%u mgKind %d mgState %d handle %d goal pos (%.1f,%.1f) at (%.1f,%.1f) | nav %u/%u | cached %d have %d | agent %d mode %d why %d | navFail %d dirBlocked %d yield %.2f crowd %.2f vel (%.2f,%.2f)",
                    (unsigned)i, au.mgKind, au.mgState, au.mgGoalHandle, au.mgX, au.mgZ, pi.position.m_X, pi.position.m_Z,
                    (unsigned)au.navPath.size(), (unsigned)au.navPathIndex, au.cachedTargetCpIndex, (int)au.haveCachedTarget,
                    (int)au.agentKind, (int)au.agentCombatMode, (int)au.why,
                    (int)au.navFail, (int)au.navDirBlocked, au.yieldSec, au.crowdTimer, au.velX, au.velZ);
        checkpointf("GEOFIX scout exit u%u lap %d", (unsigned)i, (int)au.exitSec);
    }
    int walkers = 0;
    for (const VehicleState& v : g_vehicles)
        if (v.alive && v.cls == "cis_walk_spider")
        {
            ++walkers;
            const Vector3 p = v.placedIndex < g_placedForScripts->size() ? (*g_placedForScripts)[v.placedIndex].position : Vector3();
            checkpointf("GEOFIX walker #%d \"%s\" team %d hp %.0f at (%.1f,%.1f,%.1f) pilot %d",
                        walkers, v.cls.c_str(), v.team, v.hitPoints, p.m_X, p.m_Y, p.m_Z, v.pilot);
        }
    int classMarkers = 0;
    for (const CampMarker& m : g_campMarkers)
        if (m.kind == 2)
        {
            ++classMarkers;
            std::vector<Vector3> mp; CampMarkerPositions(m, mp);
            checkpointf("GEOFIX class marker \"%s\" tex \"%s\" teamMask 0x%x showHud %d positions %u", m.className.c_str(), m.texture.c_str(), m.teamMask, (int)m.showHud, (unsigned)mp.size());
        }
    checkpointf("GEOFIX walkers alive %d, class markers %d", walkers, classMarkers);
}

static void CampBotStartSet(int set, float clock)
{
    g_campBot.set = set;
    g_campBot.setT = 0.0f;
    g_campBot.step = 0;
    g_campBot.classActive = false;
    g_campBot.classT = 0.0f;
    g_campBot.uiTries = 0;
    g_campBot.targetAi = -1; g_campBot.targetVeh = -1;
    g_campBot.hasTarget = false;
    g_campBot.path.clear(); g_campBot.pathIdx = 0;
    g_campBot.pathDone = false;
    g_campBot.detourT = 0.0f; g_campBot.stuckCount = 0; g_campBot.stuckT = 0.0f;
    g_campBot.noHitT = 0.0f; g_campBot.lastTargetHp = -1.0f;
    g_campBot.failLogged = false; g_campBot.moveCheckT = 0.0f; g_campBot.moveReqT = 0.0f; g_campBot.moveCheckPos = g_botSoldier->position;
    g_campBot.actionLogT = -10.0f;
    if (g_campBot.lastSetClock >= 0.0f) ++g_campBot.setsDone;
    g_campBot.lastSetClock = clock;
    g_campBot.flankT = 0.0f;
    g_campBot.lastShotSet = set;
    g_shotRequest = "campbot_set" + std::to_string(set);
    const CampPlayRule* r = CampBotRuleFor(set);
    checkpointf("CAMPBOT set %d OPEN t=%.1f | objective \"%s\" (\"%s\") | rule %s | player class \"%s\" | tickets t1 %d t2 %d | pos (%.1f,%.1f,%.1f)",
                set, clock, CampBotObjectiveKey().c_str(), CampBotObjectiveText().c_str(),
                r != nullptr ? "yes" : "NO", g_playerLoadoutClass.c_str(),
                TeamTicketsLeft(1), TeamTicketsLeft(2),
                g_botSoldier->position.m_X, g_botSoldier->position.m_Y, g_botSoldier->position.m_Z);
}

static void CampBotLogAction(const char* what, const char* detail)
{
    checkpointf("CAMPBOT set %d %.1f s %s%s%s | class \"%s\" | veh %d | tickets t1 %d t2 %d",
                g_campBot.set, g_campBot.setT, what, (detail && detail[0]) ? ": " : "", detail ? detail : "",
                g_playerLoadoutClass.c_str(), g_playerVehicle, TeamTicketsLeft(1), TeamTicketsLeft(2));
}

static void CampBotTick(PlayerSoldierState& soldier, float deltaSec, const std::vector<ModelData>& uniqueModels, SceCtrlData& pad, const TerrainData& terrainData)
{
    if (g_placedForScripts == nullptr) return;
    g_botSoldier = &soldier;
    g_botPlayerPos = soldier.position;
    g_botUniqueModels = &uniqueModels;
    g_botTerrain = &terrainData;
    if (g_campBot.mode < 0)
    {
        g_campBot.mode = 0;
        const std::string v = CampBotTokenValue("campbot=");
        if (!v.empty())
        {
            g_campBot.mode = 1;
            g_campBot.mission = v;
            const std::string neg = CampBotTokenValue("neg=");
            if (!neg.empty())
            {
                g_campBot.mode = 2;
                g_campBot.neg = (neg == "idle") ? 1 : (neg == "wrongclass") ? 2 : (neg == "wrongtarget") ? 3 : 0;
                if (g_campBot.neg == 0) { checkpointf("CAMPBOT neg=%s is not a known arm (idle|wrongclass|wrongtarget) - rig off", neg.c_str()); g_campBot.mode = 0; }
            }
            if (AutotestHas("campbotnotouch")) g_campBot.noTouch = true;
            if (g_campBot.mode != 0)
            {
                g_campBot.rules = CampPlayRules(g_campBot.mission, g_campBot.ruleCount);
                if (g_campBot.mission != g_map.mission)
                    checkpointf("CAMPBOT warning: campbot=%s on mission \"%s\" - the rig only plays the map it was asked for",
                                g_campBot.mission.c_str(), g_map.mission.c_str());
                if (g_campBot.rules == nullptr)
                {
                    checkpointf("CAMPBOT test tooling: no objective table for mission \"%s\" - nothing to play", g_campBot.mission.c_str());
                    g_campBot.mode = 0;
                }
                else
                    checkpointf("CAMPBOT test tooling: campbot=%s%s%s - pad-only playthrough (stick + buttons only, no state writes)",
                                g_campBot.mission.c_str(), g_campBot.mode == 2 ? " neg=" : "",
                                g_campBot.mode == 2 ? (g_campBot.neg == 1 ? "idle" : g_campBot.neg == 2 ? "wrongclass" : "wrongtarget") : "");
            }
        }
        if (g_campBot.mode == 0) return;
    }
    if (g_campBot.mode == 0 || g_missionLuaState == nullptr) return;

    const float clock = MissionClockSec();
    Geo1cInstrument(clock);
    if (g_campBot.startClock < 0.0f) g_campBot.startClock = clock;
    g_campBot.setT += deltaSec;
    const float t = g_campBot.setT;

    if (g_missionOver && !g_campBot.ended)
    {
        g_campBot.ended = true;
        g_shotRequest = "campbot_end";
        checkpointf("CAMPBOT END t=%.1f | %d set(s) played, %d kill(s), last set %d | player class \"%s\" | tickets t1 %d t2 %d",
                    clock, g_campBot.setsDone, g_campBot.kills, g_campBot.set, g_playerLoadoutClass.c_str(),
                    TeamTicketsLeft(1), TeamTicketsLeft(2));
    }
    if (g_campBot.ended) return;

    if (g_campPopupKind != 0 && UiPausesGame())
    {
        if (CampBotPress(SCE_CTRL_CROSS))
        {
            checkpointf("CAMPBOT popup kind %d accepted (\"%s\")", g_campPopupKind, g_campPopupKey.c_str());
        }
        CampBotApplyPress(pad);
        return;
    }

    g_campBot.probeT += deltaSec;
    if (g_campBot.probeT >= 0.25f)
    {
        g_campBot.probeT = 0.0f;
        int set = -1, obj = -1, open = 0;
        if (CampPlayProbe(set, obj, open))
        {
            if (set != g_campBot.set) CampBotStartSet(set, clock);
            if (g_campBot.step < 0) g_campBot.step = 0;
        }
        else if (g_campBot.set >= 0 && !g_campBot.negLogged)
        {
            g_campBot.negLogged = true;
            checkpointf("CAMPBOT the container has no open objective set after %d (mission end path)", g_campBot.set);
        }
    }
    if (g_campBot.set < 0) return;

    g_campBot.moveReqT = (g_campBot.padLy == 0) ? g_campBot.moveReqT + deltaSec : 0.0f;
    g_campBot.moveCheckT += deltaSec;
    if (g_campBot.moveCheckT >= 15.0f)
    {
        const float moved = sqrtf((soldier.position.m_X - g_campBot.moveCheckPos.m_X) * (soldier.position.m_X - g_campBot.moveCheckPos.m_X)
                                + (soldier.position.m_Z - g_campBot.moveCheckPos.m_Z) * (soldier.position.m_Z - g_campBot.moveCheckPos.m_Z));
        g_campBot.moveCheckT = 0.0f;
        g_campBot.moveCheckPos = soldier.position;
        if (!g_campBot.failLogged && g_campBot.setT > 45.0f && moved < 1.0f && g_campBot.moveReqT > 13.0f
            && g_playerVehicle < 0 && !UiIsActive() && !soldier.dying)
        {
            g_campBot.failLogged = true;
            const CampPlayRule* fr = CampBotRuleFor(g_campBot.set);
            checkpointf("CAMPBOT FAIL set %d after %.1f s: the player moved %.2f m in 15 s at (%.1f,%.1f,%.1f), vf %.2f, hp %.0f, class \"%s\", target \"%s\", objective \"%s\" - a person cannot make progress here",
                        g_campBot.set, g_campBot.setT, moved, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                        soldier.velForward, soldier.health, g_playerLoadoutClass.c_str(),
                        fr != nullptr && fr->arg != nullptr ? fr->arg : "?", CampBotObjectiveKey().c_str());
            g_shotRequest = "campbot_fail" + std::to_string(g_campBot.set);
        }
    }

    const CampPlayRule* rule = CampBotRuleFor(g_campBot.set);
    const std::string need = CampBotNeedClass(rule);
    if (UiIsActive())
    {
        if (!g_uiStack.empty() && (g_uiStack.back().id == UI_SCREEN_FACTION || g_uiStack.back().id == UI_SCREEN_POST
                                   || g_uiStack.back().id == UI_SCREEN_UNIT))
        {
            CampBotDriveUnitScreen(pad, need);
            CampBotApplyPress(pad);
            g_campBot.classActive = true;
            g_campBot.classT += deltaSec;
            return;
        }
        static float s_uiLogT = -100.0f;
        if (t - s_uiLogT >= 5.0f)
        {
            s_uiLogT = t;
            checkpointf("CAMPBOT set %d: a UI screen is active (top %d \"%s\", stack %u) - the pad is the screen's, no play this frame",
                        g_campBot.set, g_uiStack.empty() ? -1 : g_uiStack.back().id,
                        g_uiStack.empty() ? "-" : g_uiStack.back().title.c_str(), (unsigned)g_uiStack.size());
        }
        return;
    }
    if (soldier.dying) { g_campBot.classActive = false; return; }
    g_campBot.classT = 0.0f;

    g_campBot.padRx = 128; g_campBot.padRy = 128; g_campBot.padLx = 128; g_campBot.padLy = 128;
    if (g_campBot.wantJumpT > 0.0f) { pad.buttons |= SCE_CTRL_CROSS; g_campBot.wantJumpT -= deltaSec; }

    if (g_campBot.mode == 2)
    {
        if (g_campBot.neg == 1)
        {
            if (t - g_campBot.actionLogT >= 15.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT NEG idle: set %d still open after %.1f s - player stands at (%.1f,%.1f,%.1f), \"%s\", tickets t1 %d t2 %d",
                            g_campBot.set, t, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                            CampBotObjectiveKey().c_str(), TeamTicketsLeft(1), TeamTicketsLeft(2));
            }
            pad.lx = 128; pad.ly = 128; pad.rx = 128; pad.ry = 128;
            return;
        }
        if (g_campBot.neg == 2)
        {
            if (rule != nullptr && rule->kind == CPLAY_CLASS && !g_playerLoadoutClass.empty()
                && CampBotLower(g_playerLoadoutClass).find(need) == std::string::npos)
            {
                if (t - g_campBot.actionLogT >= 10.0f)
                {
                    g_campBot.actionLogT = t;
                    checkpointf("CAMPBOT NEG wrongclass: set %d wants \"%s\", player holds \"%s\" - the objective must stay open",
                                g_campBot.set, need.c_str(), g_playerLoadoutClass.c_str());
                }
                pad.lx = 128; pad.ly = 128; pad.rx = 128; pad.ry = 128;
                return;
            }
            if (rule != nullptr && rule->kind == CPLAY_CLASS) { CampBotDriveUnitScreen(pad, "\x01wrong"); return; }
        }
        if (g_campBot.neg == 3)
        {
            if (rule != nullptr && (rule->kind == CPLAY_KILL_CLASS_AI || rule->kind == CPLAY_KILL_CLASS_ANY
                                    || rule->kind == CPLAY_KILL_TEAM_AI || rule->kind == CPLAY_KILL_CLASS_VEH))
            {
                Vector3 tp;
                const bool veh = (rule->kind == CPLAY_KILL_CLASS_VEH);
                const int ti = veh ? CampBotFindVeh(rule->arg, true, tp) : CampBotFindAi(rule->arg, -1, true, tp);
                if (ti >= 0)
                {
                    const float d = sqrtf((tp.m_X - soldier.position.m_X) * (tp.m_X - soldier.position.m_X) + (tp.m_Z - soldier.position.m_Z) * (tp.m_Z - soldier.position.m_Z));
                    float ye = 0.0f, pe = 0.0f; bool aligned = false;
                    if (d <= 30.0f) aligned = CampBotAimAt(tp, 1.2f, ye, pe);
                    if (d > 8.0f) CampBotWalkTo(tp, 7.0f, deltaSec);
                    if (aligned) pad.buttons |= SCE_CTRL_RTRIGGER;
                    if (t - g_campBot.actionLogT >= 10.0f)
                    {
                        g_campBot.actionLogT = t;
                        checkpointf("CAMPBOT NEG wrongtarget: firing at a NON-target %s %.1f m away (set %d wants \"%s\")",
                                    veh ? "vehicle" : "soldier", d, g_campBot.set, rule->arg != nullptr ? rule->arg : "?");
                    }
                }
                else if (t - g_campBot.actionLogT >= 15.0f)
                {
                    g_campBot.actionLogT = t;
                    checkpointf("CAMPBOT NEG wrongtarget: no non-target alive to shoot - set %d still open", g_campBot.set);
                }
                pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
                pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
                return;
            }
            pad.lx = 128; pad.ly = 128; pad.rx = 128; pad.ry = 128;
            if (t - g_campBot.actionLogT >= 15.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT NEG wrongtarget: set %d is not a kill set - the bot plays it normally, then will shoot only NON-targets (\"%s\")",
                            g_campBot.set, CampBotObjectiveKey().c_str());
            }
        }
    }

    if (rule == nullptr)
    {
        if (t - g_campBot.actionLogT >= 10.0f)
        {
            g_campBot.actionLogT = t;
            checkpointf("CAMPBOT set %d has NO table row - the bot cannot act (objective \"%s\")", g_campBot.set, CampBotObjectiveKey().c_str());
        }
        return;
    }

    if (!need.empty() && CampBotLower(g_playerLoadoutClass).find(need) == std::string::npos)
    {
        if (g_playerVehicle >= 0)
        {
            if (CampBotPress(SCE_CTRL_TRIANGLE))
                checkpointf("CAMPBOT set %d CLASS \"%s\": leaving vehicle #%d first (a class change is on foot)", g_campBot.set, need.c_str(), g_playerVehicle);
            pad.lx = 128; pad.ly = 128; pad.rx = 128; pad.ry = 128;
            CampBotApplyPress(pad);
            return;
        }
        if (!g_campBot.classActive)
        {
            g_campBot.classActive = true;
            g_campBot.classT = 0.0f;
            g_campBot.uiTries = 0;
            g_campBot.pressT = 0.0f;
            CampBotLogAction("CLASS needed", need.c_str());
        }
        CommandPostState* best = nullptr; float bestD = 1e18f;
        for (CommandPostState& cp : g_commandPosts)
        {
            if (cp.team != soldier.team || !cp.hasCaptureRegion) continue;
            const float d = (cp.position.m_X - soldier.position.m_X) * (cp.position.m_X - soldier.position.m_X)
                          + (cp.position.m_Z - soldier.position.m_Z) * (cp.position.m_Z - soldier.position.m_Z);
            if (d < bestD) { bestD = d; best = &cp; }
        }
        if (best == nullptr)
        {
            if (t - g_campBot.actionLogT >= 10.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT set %d CLASS: no friendly post with a capture region to change class at", g_campBot.set);
            }
            return;
        }
        const Vector3 stand = CampPlayCpStandPoint(*best);
        const float d = CampBotWalkTo(stand, 1.8f, deltaSec);
        if (d < 2.4f)
        {
            const float fy = CampBotYawTo(soldier.position, best->position);
            const float ye = CampBotWrap(fy - soldier.yaw);
            g_campBot.padRx = CampBotAxis(-CampBotLookMag(ye, 2.2f), g_axisCentreRX);
            g_campBot.padLy = 128;
            if (CampBotPress(SCE_CTRL_TRIANGLE))
            {
                ++g_campBot.uiTries;
                const bool inside = PointInRegion(best->captureRegionPos, best->captureRegionRot, best->captureRegionSize,
                                                  best->captureRegionType, soldier.position);
                const Vector3 eyeDir = GetForward(soldier.yaw, soldier.pitch);
                const float edx = best->position.m_X - soldier.position.m_X, edy = best->position.m_Y + 1.0f - (soldier.position.m_Y + 1.0f),
                            edz = best->position.m_Z - soldier.position.m_Z;
                const float ed = sqrtf(edx * edx + edy * edy + edz * edz);
                const float dot = ed > 0.0001f ? (eyeDir.m_X * edx + eyeDir.m_Y * edy + eyeDir.m_Z * edz) / ed : 0.0f;
                checkpointf("CAMPBOT set %d CLASS: at post \"%s\" (%.1f m), Use pressed (try %d) for \"%s\" | inside %d dot %.2f yaw %.2f hero %d ui %d",
                            g_campBot.set, best->name.c_str(), d, g_campBot.uiTries, need.c_str(), (int)inside, dot, soldier.yaw,
                            (int)g_playerIsHero, (int)UiIsActive());
            }
        }
        pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
        pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
        CampBotApplyPress(pad);
        return;
    }

    const std::string W = (rule->arg3 != nullptr) ? rule->arg3 : "";
    Vector3 tp;
    bool hasTarget = false;
    int ai = -1, veh = -1;

    switch (rule->kind)
    {
    case CPLAY_REGION:
    {
        const int ri = CampPlayRegionIndex(rule->arg);
        if (ri < 0) return;
        const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
        tp = Vector3(rg.pos.m_X, CampPlayRegionFloorY(rg) + 0.35f, rg.pos.m_Z);
        hasTarget = true;
        break;
    }
    case CPLAY_KILL_CLASS_AI:
    case CPLAY_KILL_CLASS_ANY:
    case CPLAY_KILL_TEAM_AI:
    {
        ai = CampBotFindAi(rule->kind == CPLAY_KILL_TEAM_AI ? nullptr : rule->arg,
                           rule->kind == CPLAY_KILL_TEAM_AI ? CampPlayEnemyTeam() : -1, false, tp);
        hasTarget = ai >= 0;
        break;
    }
    case CPLAY_KILL_CLASS_VEH:
    case CPLAY_KILL_NAME:
    {
        if (rule->kind == CPLAY_KILL_CLASS_VEH)
        {
            veh = CampBotFindVeh(rule->arg, false, tp);
        }
        else
        {
            const std::string list = rule->arg != nullptr ? rule->arg : "";
            veh = -1;
            for (size_t i = 0; i < g_vehicles.size() && veh < 0; ++i)
            {
                const VehicleState& v = g_vehicles[i];
                if (!v.alive) continue;
                const char* nm = (v.spawn >= 0 && (size_t)v.spawn < g_vehicleSpawns.size()) ? g_vehicleSpawns[(size_t)v.spawn].name.c_str() : "";
                const char* pn = (v.placedIndex < g_placedForScripts->size()) ? (*g_placedForScripts)[v.placedIndex].instName.c_str() : "";
                if (CampPlayNameInList(list.c_str(), nm) || CampPlayNameInList(list.c_str(), pn)) { veh = (int)i; tp = (*g_placedForScripts)[v.placedIndex].position; break; }
            }
            if (veh < 0)
            {
                int si = CampBotFindStation(list.c_str(), tp);
                if (si >= 0) { hasTarget = true; g_campBot.targetName = "station"; }
            }
        }
        if (veh >= 0) { hasTarget = true; g_campBot.targetName = g_vehicles[(size_t)veh].cls; }
        break;
    }
    case CPLAY_CAPTURE:
    {
        CommandPostState* cp = FindCommandPostByName(rule->arg);
        if (cp == nullptr) break;
        if (rule->arg2 != nullptr && g_campBot.step == 0)
        {
            const int ri = CampPlayRegionIndex(rule->arg2);
            if (ri >= 0)
            {
                const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
                tp = Vector3(rg.pos.m_X, CampPlayRegionFloorY(rg) + 0.35f, rg.pos.m_Z);
                hasTarget = true;
            }
            else g_campBot.step = 1;
        }
        else if (cp->team == soldier.team)
        {
            tp = CampPlayCpStandPoint(*cp); hasTarget = true;
        }
        else
        {
            tp = CampPlayCpStandPoint(*cp); hasTarget = true;
            Vector3 ep; int ei = CampBotFindAi(nullptr, CampPlayEnemyTeam(), false, ep);
            if (ei >= 0)
            {
                const float ed = sqrtf((ep.m_X - soldier.position.m_X) * (ep.m_X - soldier.position.m_X) + (ep.m_Z - soldier.position.m_Z) * (ep.m_Z - soldier.position.m_Z));
                if (ed < 18.0f) { ai = ei; tp = ep; }
            }
        }
        break;
    }
    case CPLAY_CLASS:
        return;
    case CPLAY_REPAIR:
    {
        int si = CampBotFindStation(rule->arg, tp);
        if (si >= 0) hasTarget = true;
        break;
    }
    case CPLAY_VEHICLE:
    {
        for (size_t i = 0; i < g_vehicles.size() && veh < 0; ++i)
        {
            const VehicleState& v = g_vehicles[i];
            if (!v.alive) continue;
            const char* nm = (v.spawn >= 0 && (size_t)v.spawn < g_vehicleSpawns.size()) ? g_vehicleSpawns[(size_t)v.spawn].name.c_str() : "";
            const char* pn = (v.placedIndex < g_placedForScripts->size()) ? (*g_placedForScripts)[v.placedIndex].instName.c_str() : "";
            if (strcasecmp(nm, rule->arg) == 0 || strcasecmp(pn, rule->arg) == 0) { veh = (int)i; tp = (*g_placedForScripts)[v.placedIndex].position; }
        }
        hasTarget = veh >= 0;
        break;
    }
    case CPLAY_FLAG:
    {
        CtfFlagState* f = CampBotFlag(rule->arg);
        if (f != nullptr)
        {
            if (f->carrier == g_playerSoldierForScripts && rule->arg2 != nullptr)
            {
                const int ri = CampPlayRegionIndex(rule->arg2);
                if (ri >= 0)
                {
                    const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
                    tp = Vector3(rg.pos.m_X, CampPlayRegionFloorY(rg) + 0.35f, rg.pos.m_Z);
                    hasTarget = true;
                }
                else tp = f->freePos, hasTarget = true;
            }
            else if (f->carrier == nullptr || f->carrier == g_playerSoldierForScripts)
            {
                tp = f->freePos; hasTarget = true;
            }
            else
            {
                Vector3 ep; int ei = CampBotFindAi(nullptr, CampPlayEnemyTeam(), false, ep);
                if (ei >= 0) { ai = ei; tp = ep; hasTarget = true; }
            }
        }
        break;
    }
    default:
        return;
    }

    if (rule->kind == CPLAY_FLAG && rule->arg2 != nullptr)
    {
        CtfFlagState* f = CampBotFlag(rule->arg);
        if (f != nullptr && f->carrier == g_playerSoldierForScripts)
        {
            const int ri = CampPlayRegionIndex(rule->arg2);
            if (ri >= 0)
            {
                const DeathRegionInfo& rg = g_scriptRegions[(size_t)ri];
                tp = Vector3(rg.pos.m_X, CampPlayRegionFloorY(rg) + 0.35f, rg.pos.m_Z);
                hasTarget = true;
                if (g_campBot.step == 0) { g_campBot.step = 1; checkpointf("CAMPBOT set %d FLAG: picked up \"%s\" - walking it to \"%s\"",
                                                                         g_campBot.set, rule->arg, rule->arg2); }
            }
        }
    }

    if (!hasTarget)
    {
        if (t - g_campBot.actionLogT >= 10.0f)
        {
            g_campBot.actionLogT = t;
            checkpointf("CAMPBOT set %d: no live target yet for \"%s\" (%s) - waiting", g_campBot.set,
                        rule->arg != nullptr ? rule->arg : "?", CampBotObjectiveKey().c_str());
        }
        return;
    }

    const float dx = tp.m_X - soldier.position.m_X, dz = tp.m_Z - soldier.position.m_Z;
    const float dist = sqrtf(dx * dx + dz * dz);
    const bool melee = CampBotLower(W).find("lightsaber") != std::string::npos;
    const bool sniperSet = (rule->kind == CPLAY_KILL_TEAM_AI && CampBotLower(W).find("sniper") != std::string::npos);
    const float stop = melee ? 1.25f
                     : (ai >= 0 ? (sniperSet ? 40.0f : 10.0f)
                     : (rule->kind == CPLAY_FLAG ? 0.5f : (rule->kind == CPLAY_CAPTURE ? 0.6f : (rule->kind == CPLAY_REGION ? 0.6f : 8.0f))));
    const bool shootable = (rule->kind == CPLAY_KILL_CLASS_AI || rule->kind == CPLAY_KILL_CLASS_ANY
                         || rule->kind == CPLAY_KILL_TEAM_AI || rule->kind == CPLAY_KILL_CLASS_VEH
                         || rule->kind == CPLAY_KILL_NAME || (rule->kind == CPLAY_CAPTURE && ai >= 0));

    if (rule->kind == CPLAY_VEHICLE && veh >= 0)
    {
        if (g_playerVehicle < 0)
        {
            CampBotWalkTo(tp, 3.0f, deltaSec);
            if (dist < 4.5f && g_campBot.pressT <= 0.0f)
            {
                CampBotPress(SCE_CTRL_TRIANGLE);
                ++g_campBot.uiTries;
                if (g_campBot.uiTries % 5 == 1) CampBotLogAction("ENTER: Use pressed at", rule->arg);
            }
            pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
            pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
            CampBotApplyPress(pad);
            return;
        }
        else
        {
            float ye = 0.0f, pe = 0.0f;
            const bool aligned = CampBotAimAt(tp, 1.8f, ye, pe);
            if (dist > 45.0f)
            {
                g_campBot.padLy = 0; g_campBot.padLx = 128;
            }
            else
            {
                g_campBot.padLy = 128; g_campBot.padLx = 128;
                if (aligned) pad.buttons |= SCE_CTRL_RTRIGGER;
            }
            if (t - g_campBot.actionLogT >= 5.0f)
            {
                g_campBot.actionLogT = t;
                CampBotLogAction("VEHICLE fire", "");
                checkpointf("CAMPBOT set %d VEHICLE aim: %.1f m, yaw err %.3f rad, pitch err %.3f rad, aligned %d, playerVehicle %d",
                            g_campBot.set, dist, ye, pe, (int)aligned, g_playerVehicle);
            }
            return;
        }
    }

    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()
        && (rule->kind == CPLAY_KILL_CLASS_VEH || rule->kind == CPLAY_KILL_CLASS_AI
            || rule->kind == CPLAY_KILL_TEAM_AI || rule->kind == CPLAY_KILL_CLASS_ANY))
    {
        VehicleState& hv = g_vehicles[(size_t)g_playerVehicle];
        auto hdit = g_vehicleClassDefs.find(hv.cls);
        if (hdit != g_vehicleClassDefs.end() && (hdit->second.label == "walker" || hdit->second.label == "commandwalker"))
        {
            static bool s_once = false;
            if (!s_once) { s_once = true; checkpointf("CAMPBOT2 vehicle block ENTERED set %d veh %d \"%s\" target %d", g_campBot.set, g_playerVehicle, hv.cls.c_str(), veh); }
            const float vstop = 40.0f;
            float ye = 0.0f, pe = 0.0f; bool aligned = false;
            const float vdist = CampBotVehAimSteer(hv, tp, vstop, aligned, ye, pe);
            const WeaponStats* s0 = VehicleSlotWeapon(hv, 0);
            const WeaponStats* s1 = VehicleSlotWeapon(hv, 1);
            const float d0 = (s0 != nullptr) ? s0->maxDamage * s0->ordVehicleScale : -1.0f;
            const float d1 = (s1 != nullptr) ? s1->maxDamage * s1->ordVehicleScale : -1.0f;
            const bool use1 = (d1 > d0);
            if (aligned && vdist <= vstop + 2.0f)
            {
                if (use1) pad.buttons |= SCE_CTRL_DOWN;
                else      pad.buttons |= SCE_CTRL_RTRIGGER;
            }
            pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
            pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
            const float hpNow = (veh >= 0 && (size_t)veh < g_vehicles.size()) ? g_vehicles[(size_t)veh].hitPoints : -1.0f;
            if (hpNow >= 0.0f && g_campBot.lastTargetHp >= 0.0f && hpNow < g_campBot.lastTargetHp - 0.01f && t - g_campBot.actionLogT >= 2.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT set %d VEHICLE hit: \"%s\" hp %.0f -> %.0f, last hit by %d | seat %d section0 \"%s\" (%.0f/veh) section1 \"%s\" (%.0f/veh) | gunners %d/%d",
                            g_campBot.set, g_campBot.targetName.c_str(), g_campBot.lastTargetHp, hpNow,
                            g_vehicles[(size_t)veh].lastHitBy, g_playerSeat,
                            s0 ? s0->name.c_str() : "-", d0, s1 ? s1->name.c_str() : "-", d1,
                            hv.gunner[0], hv.gunner[1]);
            }
            if (hpNow >= 0.0f) g_campBot.lastTargetHp = hpNow;
            if (t - g_campBot.actionLogT >= 5.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT set %d VEHICLE drive: %.1f m, aim yaw err %.3f pitch err %.3f aligned %d, %s | seat %d, hull yaw %.2f aim %.2f+%.2f, vy %.1f | target hp %.0f, gunners %d/%d",
                            g_campBot.set, vdist, ye, pe, (int)aligned,
                            use1 ? "D-pad DOWN (section 1)" : "RTRIGGER (section 0)", g_playerSeat,
                            hv.yaw, hv.aimYawOff, hv.aimPitch,
                            sqrtf(hv.driveVelX * hv.driveVelX + hv.driveVelZ * hv.driveVelZ),
                            hpNow, hv.gunner[0], hv.gunner[1]);
            }
            return;
        }
    }

    if (rule->kind == CPLAY_REPAIR)
    {
        Vector3 ep; int ei = CampBotFindAi(nullptr, CampPlayEnemyTeam(), false, ep);
        if (ei >= 0)
        {
            const float ed = sqrtf((ep.m_X - soldier.position.m_X) * (ep.m_X - soldier.position.m_X)
                                 + (ep.m_Z - soldier.position.m_Z) * (ep.m_Z - soldier.position.m_Z));
            if (ed < 22.0f)
            {
                float ye = 0.0f, pe = 0.0f;
                const bool aligned = CampBotAimAt(ep, 1.25f, ye, pe);
                if (ed > 6.0f) CampBotWalkTo(ep, 5.0f, deltaSec);
                else { g_campBot.padLx = 128; g_campBot.padLy = 128; }
                if (aligned && ed <= 10.0f) pad.buttons |= SCE_CTRL_RTRIGGER | SCE_CTRL_SQUARE;
                pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
                pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
                if (t - g_campBot.actionLogT >= 6.0f)
                {
                    g_campBot.actionLogT = t;
                    checkpointf("CAMPBOT set %d REPAIR: an enemy is %.1f m away - closing and engaging before the cutter", g_campBot.set, ed);
                }
                return;
            }
        }
        CampBotWalkTo(tp, 4.5f, deltaSec);
        if (dist < 9.0f)
        {
            const bool cutter = g_playerWeaponValid && CampBotLower(g_playerWeapon.name).find("fusioncutter") != std::string::npos;
            if (!cutter)
            {
                if (CampBotPress(SCE_CTRL_RIGHT))
                    checkpointf("CAMPBOT set %d REPAIR: the player holds \"%s\" - D-pad Right to the fusion cutter",
                                g_campBot.set, g_playerWeaponValid ? g_playerWeapon.name.c_str() : "?");
            }
            float ye = 0.0f, pe = 0.0f;
            const bool aligned = CampBotAimAt(tp, 0.8f, ye, pe);
            if (dist <= 4.6f) { g_campBot.padLx = 128; g_campBot.padLy = 128; }
            if (aligned && cutter && dist <= 4.6f)
            {
                pad.buttons |= SCE_CTRL_RTRIGGER;
                g_campBot.repairTapT += deltaSec;
                if (g_campBot.repairTapT >= 1.0f)
                {
                    g_campBot.repairTapT = 0.0f;
                    checkpointf("CAMPBOT set %d REPAIR: firing the cutter at \"%s\" at %.1f m (weapon \"%s\")",
                                g_campBot.set, rule->arg, dist, g_playerWeapon.name.c_str());
                }
            }
        }
        pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
        pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
        CampBotApplyPress(pad);
        return;
    }

    if (g_campBot.jetClimbT <= 0.0f && soldier.position.m_Y < tp.m_Y - 25.0f)
    {
        auto jl = g_unitClassLoadout.find(soldier.loadoutClass);
        if (jl != g_unitClassLoadout.end() && jl->second.hasJet && soldier.jetFuel >= jl->second.jetFuelMin)
        {
            g_campBot.jetAim = tp; g_campBot.jetHop = false; g_campBot.jetClimbT = 14.0f;
            checkpointf("CAMPBOT2 JET: the player is %.0f m BELOW the objective at (%.1f,%.1f,%.1f) - flying up (fuel %.2f)",
                        tp.m_Y - soldier.position.m_Y, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z, soldier.jetFuel);
        }
    }

    if (CampBotJetClimb(g_campBot.jetAim, soldier, deltaSec, pad)) return;

    if (rule->kind == CPLAY_FLAG && tp.m_Y - soldier.position.m_Y > 5.0f && dist < 70.0f)
    {
        static Vector3 s_stage; static float s_stageAt = -1.0e9f; static bool s_stageOk = false;
        if (g_aiClock - s_stageAt > 2.0f)
        {
            s_stageAt = g_aiClock;
            s_stageOk = CampBotHighStage(tp, soldier.position, terrainData, uniqueModels, s_stage);
            if (s_stageOk)
                checkpointf("CAMPBOT set %d HIGH GOAL: (%.1f,%.1f,%.1f) is %.1f m above; nearest deck cell at the goal's level (%.1f,%.1f,%.1f)",
                            g_campBot.set, tp.m_X, tp.m_Y, tp.m_Z, tp.m_Y - soldier.position.m_Y,
                            s_stage.m_X, s_stage.m_Y, s_stage.m_Z);
        }
        if (s_stageOk)
        {
            const float sdx = s_stage.m_X - soldier.position.m_X, sdz = s_stage.m_Z - soldier.position.m_Z;
            const float sd = sqrtf(sdx * sdx + sdz * sdz);
            if (sd > 2.0f)
            {
                CampBotWalkTo(s_stage, 1.5f, deltaSec);
                pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
                pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
                return;
            }
        }
    }
    if (rule->kind == CPLAY_FLAG && fabsf(tp.m_Y - soldier.position.m_Y) < 2.5f && dist > 2.0f && dist < 10.0f)
    {
        uint32_t ghint = 0; float gy = 0.0f; Vector3 gn;
        const float mx = (tp.m_X + soldier.position.m_X) * 0.5f, mz = (tp.m_Z + soldier.position.m_Z) * 0.5f;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, *g_placedForScripts, mx, soldier.position.m_Y + 1.0f, mz,
                                      ghint, gy, gn, SIZE_MAX, false, false, nullptr)
            && gy < soldier.position.m_Y - 4.0f)
        {
            const float fy = CampBotYawTo(soldier.position, tp);
            const float lx = CampBotLookMag(CampBotWrap(fy - soldier.yaw), 2.2f);
            pad.rx = CampBotAxis(-lx, g_axisCentreRX); pad.ry = 128;
            pad.lx = 128; pad.ly = 0;
            if (CampBotPress(SCE_CTRL_CROSS))
                checkpointf("CAMPBOT set %d GAP JUMP: %.1f m to the goal over a %.1f m drop", g_campBot.set, dist, soldier.position.m_Y - gy);
            CampBotApplyPress(pad);
            return;
        }
    }

    if (dist > stop + 0.5f)
    {
        CampBotWalkTo(tp, stop, deltaSec);
        pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
        pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
        CampBotApplyPress(pad);
        return;
    }

    bool los = true;
    if (shootable)
    {
        const Vector3 eye(soldier.position.m_X, soldier.position.m_Y + 1.55f, soldier.position.m_Z);
        Vector3 to(tp.m_X - eye.m_X, (tp.m_Y + (ai >= 0 ? 1.25f : 1.6f)) - eye.m_Y, tp.m_Z - eye.m_Z);
        const float len = sqrtf(to.m_X * to.m_X + to.m_Y * to.m_Y + to.m_Z * to.m_Z);
        if (len > 1.5f)
        {
            to.m_X /= len; to.m_Y /= len; to.m_Z /= len;
            float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
            const size_t selfPlaced = (ai >= 0 && (size_t)ai < g_aiUnits.size()) ? g_aiUnits[(size_t)ai].placedIndex : SIZE_MAX;
            if (FireRayHitTest(eye, to, len - 1.2f, uniqueModels, *g_placedForScripts, hd, hp, SIZE_MAX, true, &hitPlaced))
                los = (selfPlaced != SIZE_MAX && hitPlaced == selfPlaced);
        }
    }
    if (!los)
    {
        const float closeTo = fmaxf(6.0f, stop * 0.5f);
        CampBotWalkTo(tp, closeTo, deltaSec);
        pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
        pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
        if (t - g_campBot.actionLogT >= 6.0f)
        {
            g_campBot.actionLogT = t;
            checkpointf("CAMPBOT set %d NO LINE OF SIGHT to the target at %.1f m - closing in to 2.5 m", g_campBot.set, dist);
        }
        return;
    }
    if (shootable)
    {
        const Vector3 aimDir = GetForward(soldier.yaw, soldier.pitch);
        float hd = 0.0f; Vector3 hp;
        if (FireRayHitTest(Vector3(soldier.position.m_X + aimDir.m_X * 0.25f, soldier.position.m_Y + 1.0f,
                                   soldier.position.m_Z + aimDir.m_Z * 0.25f), aimDir, 2.0f,
                           uniqueModels, *g_placedForScripts, hd, hp, SIZE_MAX, true))
        {
            const bool rightSide = (fmodf(t, 1.2f) < 0.6f);
            pad.lx = rightSide ? 255 : 0; pad.ly = 128;
            pad.rx = 128; pad.ry = 128;
            if (t - g_campBot.actionLogT >= 6.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT set %d MUZZLE BLOCKED at %.1f m - strafing %s to find a firing line", g_campBot.set, hd, rightSide ? "right" : "left");
            }
            return;
        }
    }
    g_campBot.padLx = 128; g_campBot.padLy = 128;
    float ye = 0.0f, pe = 0.0f;
    const bool aligned = CampBotAimAt(tp, ai >= 0 ? 1.25f : 1.6f, ye, pe);
    if (ai >= 0 && (size_t)ai < g_aiUnits.size())
    {
        const float hpNow = g_aiUnits[(size_t)ai].health;
        if (g_campBot.lastTargetHp >= 0.0f && hpNow >= g_campBot.lastTargetHp - 0.01f) g_campBot.noHitT += deltaSec;
        else g_campBot.noHitT = 0.0f;
        g_campBot.lastTargetHp = hpNow;
        if (g_campBot.noHitT >= 8.0f)
        {
            g_campBot.skipAi = ai; g_campBot.skipUntil = g_aiClock + 30.0f;
            g_campBot.noHitT = 0.0f; g_campBot.hasTarget = false;
            checkpointf("CAMPBOT set %d: target ai %d took no damage for 8 s (hp %.0f) - dropping it for 30 s", g_campBot.set, ai, hpNow);
            return;
        }
        if (g_campBot.noHitT >= 4.0f)
        {
            const bool rightSide = (fmodf(t, 1.6f) < 0.8f);
            g_campBot.padLx = rightSide ? 255 : 0; g_campBot.padLy = 128;
            if (aligned && fmodf(t, 1.6f) >= 0.2f && fmodf(t, 1.6f) < 1.2f) pad.buttons |= SCE_CTRL_RTRIGGER;
            if (t - g_campBot.actionLogT >= 6.0f)
            {
                g_campBot.actionLogT = t;
                checkpointf("CAMPBOT set %d NO DAMAGE for %.0f s at %.1f m (target hp %.0f) - strafing %s for a firing line",
                            g_campBot.set, g_campBot.noHitT, dist, hpNow, rightSide ? "right" : "left");
            }
            pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
            pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
            return;
        }
    }
    const bool shootable2 = shootable; (void)shootable2;
    if (shootable)
    {
        g_campBot.fireT += deltaSec;
        if (aligned && (melee ? (g_campBot.fireT >= 0.30f) : true))
        {
            pad.buttons |= SCE_CTRL_RTRIGGER;
            g_campBot.fireT = 0.0f;
        }
        if (rule->kind != CPLAY_CAPTURE || ai >= 0) pad.buttons |= SCE_CTRL_SQUARE;
    }
    pad.lx = g_campBot.padLx; pad.ly = g_campBot.padLy;
    pad.rx = g_campBot.padRx; pad.ry = g_campBot.padRy;
    if (t - g_campBot.actionLogT >= 6.0f)
    {
        g_campBot.actionLogT = t;
        checkpointf("CAMPBOT set %d ENGAGE %.1f m: %s \"%s\" hp %.0f, yaw err %.3f pitch err %.3f aligned %d shoot %d | t %.1f player (%.1f,%.1f,%.1f) yaw %.2f rx %d ry %d | ai %d",
                    g_campBot.set, dist, ai >= 0 ? "soldier" : "object",
                    ai >= 0 ? (*g_placedForScripts)[g_aiUnits[(size_t)ai].placedIndex].unitClass.c_str() : g_campBot.targetName.c_str(),
                    ai >= 0 ? g_aiUnits[(size_t)ai].health : (veh >= 0 && (size_t)veh < g_vehicles.size() ? g_vehicles[(size_t)veh].hitPoints : -1.0f),
                    ye, pe, (int)aligned, (int)shootable, t, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                    soldier.yaw, (int)pad.rx, (int)pad.ry, ai);
        checkpointf("CAMPBOT dbg veh %d dying %d thrown %d weaponValid %d weapon \"%s\" slot %d ammo %d buttons 0x%x locked %d | target (%.2f,%.2f,%.2f)",
                    g_playerVehicle, (int)soldier.dying, (int)soldier.thrown, (int)g_playerWeaponValid,
                    g_playerWeaponValid ? g_playerWeapon.name.c_str() : "?", soldier.weaponSlot, soldier.ammoInClip,
                    (unsigned)pad.buttons, (int)soldier.lockOn, tp.m_X, tp.m_Y, tp.m_Z);
    }
}
