
struct NavHub
{
    Vector3 position;
    float radius = 0.0f;
    int16_t slotNext[5][8];
    uint8_t rowCount[5] = { 0, 0, 0, 0, 0 };
    uint32_t setBase = 0, setCount = 0;
    std::vector<uint8_t> rows[5];
    NavHub() { for (int t = 0; t < 5; ++t) for (int k = 0; k < 8; ++k) slotNext[t][k] = -1; }
};
static std::vector<NavHub> g_navHubs;
static std::vector<std::vector<uint16_t>> g_navAdj;
static std::vector<std::vector<float>> g_navArcPenalty;
static std::unordered_map<uint32_t, uint8_t> g_navArcFlags;
static std::unordered_set<uint32_t> g_navArcJump;
struct NavArcRec { uint16_t a, b; uint8_t attr; };
static std::map<std::string, std::vector<std::pair<uint16_t, uint16_t>>> g_navArcByName;
static std::set<uint32_t> g_navBlocked;
static std::set<std::string> g_navBlockedNames;
static bool NavArcBlocked(uint32_t a, uint32_t b) { return !g_navBlocked.empty() && (g_navBlocked.count((a << 16) | b) || g_navBlocked.count((b << 16) | a)); }
static void NavSetArcsBlocked(const std::string& nameIn, bool blocked)
{
    std::string n = nameIn; for (char& c : n) c = (char)tolower((unsigned char)c);
    if (blocked) g_navBlockedNames.insert(n); else g_navBlockedNames.erase(n);
    auto it = g_navArcByName.find(n);
    if (it == g_navArcByName.end()) return;
    for (const auto& pr : it->second)
    {
        const uint32_t k = ((uint32_t)pr.first << 16) | pr.second;
        if (blocked) g_navBlocked.insert(k); else g_navBlocked.erase(k);
    }
}
static int Lua_BlockPlanningGraphArcs(lua_State* L)
{
    if (lua_gettop(L) >= 1 && lua_isstring(L, 1)) { NavSetArcsBlocked(lua_tostring(L, 1), true); checkpointf("M525 BlockPlanningGraphArcs(\"%s\")", lua_tostring(L, 1)); }
    return 0;
}
static int Lua_UnblockPlanningGraphArcs(lua_State* L)
{
    if (lua_gettop(L) >= 1 && lua_isstring(L, 1)) NavSetArcsBlocked(lua_tostring(L, 1), false);
    return 0;
}
static std::vector<NavArcRec> g_navArcList;
static std::vector<int> g_navComp;
static std::vector<uint8_t> g_navHubSoldier;
static uint32_t g_aiJumps = 0;
static uint32_t g_aiJumpShorts = 0;
static uint32_t g_aiHubBans = 0;

static bool NavArcAllowsSoldier(LibSWBF2::EArcFilterFlags f)
{
    return ((uint32_t)f & (uint32_t)LibSWBF2::EArcFilterFlags::Soldier) != 0;
}

struct NavBarrier
{
    Vector3 position;
    Vector4 rotation;
    float halfX = 0.0f, halfZ = 0.0f;
    uint32_t flag = 0;
    uint32_t realFlag = 0;
    std::string name;
};
static std::vector<NavBarrier> g_navBarriers;
static std::unordered_map<int64_t, std::vector<uint32_t>> g_navBarrierGrid;
static const float BARRIER_GRID_CELL = 16.0f;

static const uint32_t BARRIER_BANS_SOLDIER = 1u;

static bool PointInBarrier(const NavBarrier& b, float x, float z, float inflate)
{
    const Vector4 invRot(-b.rotation.m_X, -b.rotation.m_Y, -b.rotation.m_Z, b.rotation.m_W);
    const Vector3 local = QuatRotateVector(invRot, Vector3(x - b.position.m_X, 0.0f, z - b.position.m_Z));
    return fabsf(local.m_X) <= (b.halfX + inflate) && fabsf(local.m_Z) <= (b.halfZ + inflate);
}

static uint32_t g_barrierVersion = 1;
static void SetBarriersEnabled(const char* name, bool on)
{
    ++g_barrierVersion;
    if (name == nullptr) return;
    std::string n = name;
    for (char& ch : n) ch = (char)tolower((unsigned char)ch);
    if (on) g_disabledBarrierNames.erase(n); else g_disabledBarrierNames.insert(n);
    unsigned hit = 0;
    for (NavBarrier& b : g_navBarriers) if (b.name == n) { b.flag = on ? b.realFlag : 0u; ++hit; }
    checkpointf("M494 %s(\"%s\"): %u barrier(s)", on ? "EnableBarriers" : "DisableBarriers", name, hit);
}
static int Lua_DisableBarriers(lua_State* L) { SetBarriersEnabled(lua_tostring(L, 1), false); return 0; }
static int Lua_EnableBarriers(lua_State* L) { SetBarriersEnabled(lua_tostring(L, 1), true); return 0; }

static void BuildNavBarriersFromLevel(Level* lvl)
{
    g_navBarriers.clear();
    g_navBarrierGrid.clear();
    if (lvl == nullptr) return;

    const List<World>& worlds = lvl->GetWorlds();
    for (uint32_t w = 0; w < (uint32_t)worlds.Size(); ++w)
    {
        const List<LibSWBF2::Wrappers::Barrier>& barrs = worlds[w].GetBarriers();
        for (uint32_t i = 0; i < (uint32_t)barrs.Size(); ++i)
        {
            NavBarrier nb;
            nb.position = barrs[i].GetPosition();
            nb.position.m_Z = -nb.position.m_Z;
            {
                const Vector4 q = barrs[i].GetRotation();
                nb.rotation = Vector4(-q.m_X, -q.m_Y, q.m_Z, q.m_W);
            }
            const Vector3 sz = barrs[i].GetSize();
            nb.halfX = fabsf(sz.m_X);
            nb.halfZ = fabsf(sz.m_Z);
            nb.flag = barrs[i].GetFlag();
            nb.realFlag = nb.flag;
            nb.name = barrs[i].GetName().Buffer();
            for (char& ch : nb.name) ch = (char)tolower((unsigned char)ch);
            if (g_disabledBarrierNames.count(nb.name)) { nb.flag = 0; checkpointf("M494 barrier \"%s\" built DISABLED (a script call before the build)", nb.name.c_str()); }
            g_navBarriers.push_back(nb);
        }
    }

    for (uint32_t i = 0; i < (uint32_t)g_navBarriers.size(); ++i)
    {
        const NavBarrier& b = g_navBarriers[i];
        const float reach = sqrtf(b.halfX * b.halfX + b.halfZ * b.halfZ);
        const int32_t cx0 = (int32_t)floorf((b.position.m_X - reach) / BARRIER_GRID_CELL);
        const int32_t cx1 = (int32_t)floorf((b.position.m_X + reach) / BARRIER_GRID_CELL);
        const int32_t cz0 = (int32_t)floorf((b.position.m_Z - reach) / BARRIER_GRID_CELL);
        const int32_t cz1 = (int32_t)floorf((b.position.m_Z + reach) / BARRIER_GRID_CELL);
        for (int32_t cz = cz0; cz <= cz1; ++cz)
        for (int32_t cx = cx0; cx <= cx1; ++cx)
            g_navBarrierGrid[PackGridCell(cx, cz)].push_back(i);
    }

    uint32_t soldierBanning = 0, perBit[6] = {};
    for (const NavBarrier& b : g_navBarriers)
    {
        if (b.flag & BARRIER_BANS_SOLDIER) soldierBanning++;
        for (int k = 0; k < 6; ++k) if (b.flag & (1u << k)) perBit[k]++;
    }
    logf("BuildNavBarriersFromLevel: real AI barriers loaded - %u total, %u ban Soldier | M463 per size: soldier %u hover %u small %u medium %u huge %u flyer %u\n",
        (unsigned)g_navBarriers.size(), soldierBanning, perBit[0], perBit[1], perBit[2], perBit[3], perBit[4], perBit[5]);
}

bool PointBlockedByBarrier(float x, float z, float unitRadius)
{
    if (g_navBarrierGrid.empty()) return false;
    const int32_t cx = (int32_t)floorf(x / BARRIER_GRID_CELL);
    const int32_t cz = (int32_t)floorf(z / BARRIER_GRID_CELL);
    auto it = g_navBarrierGrid.find(PackGridCell(cx, cz));
    if (it == g_navBarrierGrid.end()) return false;
    for (uint32_t bi : it->second)
    {
        const NavBarrier& b = g_navBarriers[bi];
        if ((b.flag & BARRIER_BANS_SOLDIER) == 0) continue;
        if (PointInBarrier(b, x, z, unitRadius)) return true;
    }
    return false;
}

static uint32_t g_legPlans = 0, g_legCornerPlans = 0, g_legFails = 0, g_sideSteps = 0;
static rbl::Box ToLegBox(const NavBarrier& b)
{
    const Vector3 u = QuatRotateVector(b.rotation, Vector3(1.0f, 0.0f, 0.0f));
    const Vector3 v = QuatRotateVector(b.rotation, Vector3(0.0f, 0.0f, 1.0f));
    return rbl::Box{ b.position.m_X, b.position.m_Z, u.m_X, u.m_Z, v.m_X, v.m_Z, b.halfX, b.halfZ };
}
static bool g_iv3OldDbg = true;
static bool g_iv3AheadDbg = false;
static uint32_t g_iv3VehLegs = 0;
struct PlanVehBox
{
    float x = 0.0f, z = 0.0f;
    float fx = 0.0f, fz = -1.0f;
    float sx = 0.0f, sz = 0.0f;
    int veh = -1;
};
static void ForEachSoldierBarrier(float x0, float z0, float x1, float z1, float pad, const std::function<void(const rbl::Box&)>& fn,
                                  const std::vector<PlanVehBox>* vehBoxes = nullptr, int ignoreVeh = -1)
{
    const int32_t cx0 = (int32_t)floorf((fminf(x0, x1) - pad) / BARRIER_GRID_CELL), cx1 = (int32_t)floorf((fmaxf(x0, x1) + pad) / BARRIER_GRID_CELL);
    const int32_t cz0 = (int32_t)floorf((fminf(z0, z1) - pad) / BARRIER_GRID_CELL), cz1 = (int32_t)floorf((fmaxf(z0, z1) + pad) / BARRIER_GRID_CELL);
    static std::vector<uint32_t> seen; seen.clear();
    for (int32_t cz = cz0; cz <= cz1; ++cz)
    for (int32_t cx = cx0; cx <= cx1; ++cx)
    {
        auto it = g_navBarrierGrid.find(PackGridCell(cx, cz));
        if (it == g_navBarrierGrid.end()) continue;
        for (uint32_t bi : it->second)
        {
            if ((g_navBarriers[bi].flag & BARRIER_BANS_SOLDIER) == 0) continue;
            if (std::find(seen.begin(), seen.end(), bi) != seen.end()) continue;
            seen.push_back(bi);
            fn(ToLegBox(g_navBarriers[bi]));
        }
    }
    if (vehBoxes == nullptr || g_iv3OldDbg) return;
    const float bx0 = fminf(x0, x1) - pad, bx1 = fmaxf(x0, x1) + pad, bz0 = fminf(z0, z1) - pad, bz1 = fmaxf(z0, z1) + pad;
    for (const PlanVehBox& b : *vehBoxes)
    {
        if (b.veh == ignoreVeh) continue;
        const float rad = sqrtf(b.sx * b.sx + b.sz * b.sz);
        if (b.x + rad < bx0 || b.x - rad > bx1 || b.z + rad < bz0 || b.z - rad > bz1) continue;
        fn(rbl::Box{ b.x, b.z, b.fx, b.fz, -b.fz, b.fx, b.sx, b.sz });
    }
}
static bool PlanBarrierLeg(float sx, float sz, float gx, float gz, float r, std::vector<float>& corners,
                           const std::vector<PlanVehBox>* vehBoxes = nullptr, int ignoreVeh = -1)
{
    ++g_legPlans;
    const rbl::ForEach each = [&](float x0, float z0, float x1, float z1, float pad, const std::function<void(const rbl::Box&)>& fn)
    { ForEachSoldierBarrier(x0, z0, x1, z1, pad, fn, vehBoxes, ignoreVeh); };
    const rbl::Result res = rbl::PlanLeg(each, sx, sz, gx, gz, r, corners);
    if (res != rbl::STRAIGHT) ++g_legCornerPlans;
    if (!corners.empty() && vehBoxes != nullptr && !g_iv3OldDbg) ++g_iv3VehLegs;
    if (res == rbl::GOAL_BLOCKED || res == rbl::NO_ROUTE) { ++g_legFails; corners.clear(); return false; }
    return true;
}

static bool PointBlockedByBarrierForSize(float x, float z, float radius, uint32_t sizeFlag)
{
    if (g_navBarrierGrid.empty()) return false;
    const int32_t cx = (int32_t)floorf(x / BARRIER_GRID_CELL);
    const int32_t cz = (int32_t)floorf(z / BARRIER_GRID_CELL);
    for (int32_t oz = -1; oz <= 1; ++oz)
    for (int32_t ox = -1; ox <= 1; ++ox)
    {
        auto it = g_navBarrierGrid.find(PackGridCell(cx + ox, cz + oz));
        if (it == g_navBarrierGrid.end()) continue;
        for (uint32_t bi : it->second)
        {
            const NavBarrier& b = g_navBarriers[bi];
            if ((b.flag & sizeFlag) == 0) continue;
            if (PointInBarrier(b, x, z, radius)) return true;
        }
    }
    return false;
}

enum HintNodeType
{
    HINT_SNIPE = 0, HINT_PATROL = 1, HINT_COVER = 2, HINT_ACCESS = 3,
    HINT_JETJUMP = 4, HINT_MINE = 5, HINT_LAND = 6,
    HINT_FORTIFICATION = 7, HINT_VEHICLECOVER = 8,
};

struct HintNodeData
{
    bool mined = false;
    Vector3 position;
    Vector3 forward;
    int type = -1;
    int primaryStance = 0;
    int secondaryStance = 0;
    int mode = 0;
    int reservedBy = -1;
};
static std::vector<HintNodeData> g_hintNodes;
static std::vector<int> g_landHintIdx;

static bool g_restartStateLog = false;
static std::string g_matchStateDump;
static unsigned RsMixBytes(unsigned h, const void* p, size_t n)
{
    const unsigned char* b = (const unsigned char*)p;
    for (size_t i = 0; i < n; ++i) { h ^= b[i]; h *= 16777619u; }
    return h;
}
template <typename T> static unsigned RsMixV(unsigned h, const T& v) { return RsMixBytes(h, &v, sizeof(T)); }

static std::string BuildMatchStateDump(unsigned matchNo, const char* when, const std::vector<PlacedInstance>& placedRef)
{
    std::string s;
    char buf[512];
    auto add = [&](const char* fmt, ...) { va_list ap; va_start(ap, fmt); vsnprintf(buf, sizeof(buf), fmt, ap); va_end(ap); s += buf; };
    add("RSTATE match %u (%s)\n", matchNo, when);

    {
        unsigned h = 2166136261u, live = 0;
        for (const PlacedInstance& pi : placedRef)
        {
            h = RsMixV(h, pi.modelIndex); h = RsMixV(h, pi.position.m_X); h = RsMixV(h, pi.position.m_Y); h = RsMixV(h, pi.position.m_Z);
            h = RsMixV(h, pi.rotation.m_X); h = RsMixV(h, pi.rotation.m_Y); h = RsMixV(h, pi.rotation.m_Z); h = RsMixV(h, pi.rotation.m_W);
            h = RsMixV(h, pi.team); h = RsMixV(h, pi.corpse); h = RsMixV(h, pi.isSoldier); h = RsMixV(h, pi.inVehicle);
            if (pi.modelIndex != MODEL_LOAD_FAILED) ++live;
        }
        add("RSTATE   placed n=%u live=%u h=%08x\n", (unsigned)placedRef.size(), live, h);
    }
    {
        unsigned h = 2166136261u, alive = 0, seated = 0;
        for (const AIUnitState& au : g_aiUnits)
        {
            h = RsMixV(h, au.life); h = RsMixV(h, au.placedIndex); h = RsMixV(h, au.health); h = RsMixV(h, au.ammoInClip);
            h = RsMixV(h, au.vehicle); h = RsMixV(h, au.vehicleSeat); h = RsMixV(h, au.points);
            if (au.life == AI_LIFE_ALIVE) ++alive;
            if (au.vehicle >= 0) ++seated;
        }
        add("RSTATE   ai n=%u alive=%u seated=%u h=%08x\n", (unsigned)g_aiUnits.size(), alive, seated, h);
    }
    {
        unsigned h = 2166136261u, alive = 0, manned = 0;
        for (const VehicleState& v : g_vehicles)
        {
            h = RsMixV(h, v.alive); h = RsMixV(h, v.hitPoints); h = RsMixV(h, v.team); h = RsMixV(h, v.spawn);
            h = RsMixV(h, v.pilot); for (int gq = 0; gq < MAX_GUN_SEATS; ++gq) h = RsMixV(h, v.gunner[gq]); h = RsMixV(h, v.poseModel);
            if (v.alive) ++alive;
            if (v.pilot >= 0 || VehicleHasGunnerAboard(v)) ++manned;
        }
        add("RSTATE   vehicles n=%u alive=%u manned=%u h=%08x\n", (unsigned)g_vehicles.size(), alive, manned, h);
    }
    {
        unsigned h = 2166136261u, active = 0;
        for (const VehicleSpawnState& vs : g_vehicleSpawns)
        {
            h = RsMixV(h, vs.cp); h = RsMixV(h, vs.active); h = RsMixV(h, vs.respawnClock);
            for (int t = 0; t < 3; ++t) h = RsMixV(h, vs.vehicleForTeam[t]);
            if (vs.active >= 0) ++active;
        }
        add("RSTATE   vspawns n=%u active=%u h=%08x\n", (unsigned)g_vehicleSpawns.size(), active, h);
    }
    {
        unsigned h = 2166136261u, alive = 0;
        for (const PowerupStationState& st : g_stations)
        {
            h = RsMixV(h, st.alive); h = RsMixV(h, st.hitPoints); h = RsMixV(h, st.rebuild); h = RsMixV(h, st.tickClock);
            h = RsMixV(h, st.serves); h = RsMixV(h, st.servesPlayer);
            if (st.alive) ++alive;
        }
        add("RSTATE   stations n=%u alive=%u h=%08x\n", (unsigned)g_stations.size(), alive, h);
    }
    {
        unsigned h = 2166136261u;
        for (const CommandPostState& cp : g_commandPosts)
        {
            h = RsMixV(h, cp.team); h = RsMixV(h, cp.captureTeam); h = RsMixV(h, cp.captureTimer);
            h = RsMixV(h, cp.captureDisputed); h = RsMixV(h, cp.captureToNeutral); h = RsMixV(h, cp.captureCount);
        }
        add("RSTATE   cps n=%u h=%08x\n", (unsigned)g_commandPosts.size(), h);
    }
    {
        unsigned open = 0;
        std::string detail;
        for (size_t i = 0; i < g_doors.size(); ++i)
        {
            const DoorState& d = g_doors[i];
            if (d.t > 0.0f) ++open;
            if (i < 6)
            {
                const char* nm = (d.placed < placedRef.size()) ? placedRef[d.placed].instName.c_str() : "?";
                char one[96];
                snprintf(one, sizeof(one), " %s=%.2f/%d", nm, d.t, d.frame);
                detail += one;
            }
        }
        add("RSTATE   doors n=%u open=%u%s\n", (unsigned)g_doors.size(), open, detail.c_str());
    }
    {
        unsigned running = 0;
        std::string detail;
        for (size_t i = 0; i < g_timers.size(); ++i)
        {
            const TimerState& t = g_timers[i];
            if (t.running) ++running;
            if (i < 4) { char one[96]; snprintf(one, sizeof(one), " %s=%.2f/%.2f/%d", t.name.c_str(), t.value, t.rate, (int)t.running); detail += one; }
        }
        add("RSTATE   timers n=%u running=%u%s\n", (unsigned)g_timers.size(), running, detail.c_str());
    }
    {
        unsigned h = 2166136261u;
        for (const TeamInfo& t : g_teams)
        {
            h = RsMixV(h, t.reinforcementCount); h = RsMixV(h, t.startingReinforcementCount); h = RsMixV(h, t.score);
        }
        add("RSTATE   teams n=%u h=%08x\n", (unsigned)g_teams.size(), h);
    }
    {
        unsigned n = 0;
        for (const auto& kv : g_aiGoalsByTeam) n += (unsigned)kv.second.size();
        add("RSTATE   goals teams=%u goals=%u\n", (unsigned)g_aiGoalsByTeam.size(), n);
    }
    add("RSTATE   fx ord=%u trc=%u blasts=%u beams=%u fx=%u worldfx=%u tow=%u boltlights=%u\n",
        (unsigned)g_activeOrdnance.size(), (unsigned)g_activeTracers.size(), (unsigned)g_blastFlashes.size(),
        (unsigned)g_beams.size(), (unsigned)g_fxLive.size(), (unsigned)g_worldFx.size(),
        (unsigned)g_towCables.size(), (unsigned)g_boltImpactLights.size());
    add("RSTATE   player points=%d heroPoints=%d kills=%d teamKills=%d hero=%d damageSource=%s\n",
        g_playerPoints, g_playerHeroPoints, g_playerKills, g_playerTeamKills, (int)g_playerIsHero,
        g_damageSource ? g_damageSource : "-");
    {
        unsigned mined = 0;
        for (const HintNodeData& hn : g_hintNodes) if (hn.mined) ++mined;
        add("RSTATE   hints n=%u mined=%u\n", (unsigned)g_hintNodes.size(), mined);
    }
    add("RSTATE   match over=%d win=%d aiClock=%.2f cpEvents=%u/%u tally=%u\n",
        (int)g_missionOver, g_missionWinningTeam, g_aiClock,
        (unsigned)g_cpLostEvents.size(), (unsigned)g_cpCapturedEvents.size(), (unsigned)g_deathTally.size());
    return s;
}

static void BuildHintNodesFromLevel(Level* lvl)
{
    g_hintNodes.clear();
    if (lvl == nullptr) return;

    const LibSWBF2::FNVHash HASH_PRIMARY   = LibSWBF2::FNV::Hash(String("PrimaryStance"));
    const LibSWBF2::FNVHash HASH_SECONDARY = LibSWBF2::FNV::Hash(String("SecondaryStance"));
    const LibSWBF2::FNVHash HASH_MODE      = LibSWBF2::FNV::Hash(String("Mode"));

    const List<World>& worlds = lvl->GetWorlds();
    for (uint32_t w = 0; w < (uint32_t)worlds.Size(); ++w)
    {
        const List<LibSWBF2::Wrappers::HintNode>& hints = worlds[w].GetHintNodes();
        for (uint32_t i = 0; i < (uint32_t)hints.Size(); ++i)
        {
            HintNodeData hn;
            hn.position = hints[i].GetPosition();
            const Vector4 rot = hints[i].GetRotation();
            hn.forward = QuatRotateVector(rot, Vector3(0.0f, 0.0f, -1.0f));

            const uint16_t rawType = hints[i].GetType();
            hn.type = (rawType >= '0' && rawType <= '9') ? (int)(rawType - '0') : (int)rawType;

            List<LibSWBF2::FNVHash> ph; List<String> pv;
            hints[i].GetProperties(ph, pv);
            for (uint32_t k = 0; k < (uint32_t)ph.Size(); ++k)
            {
                const int val = atoi(pv[k].Buffer());
                if (ph[k] == HASH_PRIMARY)        hn.primaryStance = val;
                else if (ph[k] == HASH_SECONDARY) hn.secondaryStance = val;
                else if (ph[k] == HASH_MODE)      hn.mode = val;
            }
            g_hintNodes.push_back(hn);
        }
    }

    int counts[9] = { 0 };
    for (const HintNodeData& h : g_hintNodes)
        if (h.type >= 0 && h.type < 9) counts[h.type]++;
    logf("BuildHintNodesFromLevel: real AI hint nodes loaded - %u total "
         "(Snipe=%d Cover=%d Fortification=%d VehicleCover=%d, others=%d)\n",
        (unsigned)g_hintNodes.size(), counts[HINT_SNIPE], counts[HINT_COVER],
        counts[HINT_FORTIFICATION], counts[HINT_VEHICLECOVER],
        counts[1] + counts[3] + counts[4] + counts[5] + counts[6]);
    {
        std::map<int, int> raw;
        for (const HintNodeData& h : g_hintNodes) raw[h.type]++;
        std::string s = "BuildHintNodesFromLevel: raw hint types:";
        for (const auto& kv : raw) { char b[32]; snprintf(b, sizeof(b), " %d=%d", kv.first, kv.second); s += b; }
        logf("%s\n", s.c_str());
        g_landHintIdx.clear();
        for (size_t i = 0; i < g_hintNodes.size(); ++i)
            if (g_hintNodes[i].type == HINT_LAND) g_landHintIdx.push_back((int)i);
        logf("BuildHintNodesFromLevel: LAND hints (type \"6\"): %u\n", (unsigned)g_landHintIdx.size());
        for (int hi : g_landHintIdx)
            logf("  LAND hint at (%.1f,%.1f,%.1f) fwd (%.2f,%.2f,%.2f)\n",
                 g_hintNodes[(size_t)hi].position.m_X, g_hintNodes[(size_t)hi].position.m_Y, g_hintNodes[(size_t)hi].position.m_Z,
                 g_hintNodes[(size_t)hi].forward.m_X, g_hintNodes[(size_t)hi].forward.m_Y, g_hintNodes[(size_t)hi].forward.m_Z);
    }
}

static bool g_navGraphDbg = false, g_navGraphOldDbg = false, g_nodePointOldDbg = false, g_navDirectOldDbg = false;
static bool g_navFollowDbg = false, g_navFollowOldDbg = false;
static bool g_navTokensRead = false;
static void NavTokens()
{
    if (g_navTokensRead) return;
    g_navTokensRead = true;
    char b[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    g_navGraphDbg = strstr(b, "navgraph") != nullptr;
    g_navGraphOldDbg = strstr(b, "navgraphold") != nullptr;
    g_nodePointOldDbg = strstr(b, "nodepointold") != nullptr;
    g_navDirectOldDbg = strstr(b, "navdirectold") != nullptr;
    g_navFollowDbg = strstr(b, "navfollow") != nullptr;
    g_navFollowOldDbg = strstr(b, "navfollowold") != nullptr;
}
static uint32_t g_ngPlans = 0;
static uint32_t g_ngOk = 0;
static uint32_t g_ngDirect = 0;
static uint32_t g_ngRoute = 0;
static uint32_t g_ngAstar = 0;
static uint32_t g_ngFail = 0;
static double g_ngDetourSum = 0.0;
static uint32_t g_ngDetourN = 0;
static uint32_t g_ngLegs = 0;
static uint32_t g_ngStalls = 0;
static uint32_t g_ngBlocked = 0;

static void BuildNavGraphFromLevel(Level* lvl)
{
    NavTokens();
    g_navHubs.clear();
    g_navAdj.clear();
    g_navArcList.clear(); g_navHubSoldier.clear(); g_navComp.clear();
    g_navArcByName.clear(); g_navBlocked.clear();
    if (lvl == nullptr) return;

    const List<LibSWBF2::Wrappers::PlanSet>& plans = lvl->GetPlanSets();
    uint32_t totalArcs = 0, soldierArcs = 0;

    const uint32_t firstPlan = (plans.Size() > 0 && !getenv("SWBF2_ALL_PLANS")) ? (uint32_t)plans.Size() - 1 : 0;
    for (uint32_t p = firstPlan; p < (uint32_t)plans.Size(); ++p)
    {
        const List<LibSWBF2::Types::Hub>& hubs = plans[p].GetHubs();
        const List<LibSWBF2::Types::Connection>& cons = plans[p].GetConnections();

        const uint32_t base = (uint32_t)g_navHubs.size();
        for (uint32_t h = 0; h < (uint32_t)hubs.Size(); ++h)
        {
            NavHub nh;
            nh.position = hubs[h].m_Position;
            nh.radius = hubs[h].m_Radius;
            nh.setBase = base; nh.setCount = (uint32_t)hubs.Size();
            size_t layerOff = 0;
            for (int t = 0; t < 5; ++t)
            {
                for (int sl = 0; sl < 8; ++sl)
                {
                    const uint8_t c = hubs[h].m_ConnectionIndices[sl];
                    if (c == 0xff || c >= cons.Size() || ((uint32_t)cons[c].m_FilterFlags & (1u << t)) == 0) continue;
                    const uint32_t o = (cons[c].m_Start == h) ? cons[c].m_End : cons[c].m_Start;
                    if (o < (uint32_t)hubs.Size()) nh.slotNext[t][sl] = (int16_t)(base + o);
                }
                const int full = hubs[h].m_ConnectionsPerLayer[t];
                nh.rowCount[t] = (uint8_t)std::min<int>(4, full);
                const size_t need = (size_t)nh.rowCount[t] * nh.setCount;
                if (hubs[h].m_QuantizedDataBuffer.Size() >= layerOff + need)
                    nh.rows[t].assign(hubs[h].m_QuantizedDataBuffer.GetArrayPtr() + layerOff, hubs[h].m_QuantizedDataBuffer.GetArrayPtr() + layerOff + need);
                else nh.rowCount[t] = 0;
                layerOff += (size_t)full * nh.setCount;
            }
            g_navHubs.push_back(nh);
        }
        { char tb[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); }
          if (strstr(tb, "hubdump")) for (size_t q = 0; q < g_navHubs.size(); ++q) { std::string ad; if (q < g_navAdj.size()) for (uint16_t o : g_navAdj[q]) { ad += std::to_string(o); ad += ","; } logf("HUBDUMP %u (%.1f,%.1f,%.1f) r %.1f adj %s\n", (unsigned)q, g_navHubs[q].position.m_X, g_navHubs[q].position.m_Y, g_navHubs[q].position.m_Z, g_navHubs[q].radius, ad.c_str()); } }
        g_navAdj.resize(g_navHubs.size());

        for (uint32_t c = 0; c < (uint32_t)cons.Size(); ++c)
        {
            totalArcs++;
            if (!NavArcAllowsSoldier(cons[c].m_FilterFlags)) continue;
            const uint32_t a = base + (uint32_t)cons[c].m_Start;
            const uint32_t b = base + (uint32_t)cons[c].m_End;
            if (a >= g_navHubs.size() || b >= g_navHubs.size()) continue;
            soldierArcs++;
            g_navAdj[a].push_back((uint16_t)b);
            const bool oneWay = ((uint32_t)cons[c].m_AttributeFlags & (uint32_t)LibSWBF2::EArcAttributeFlags::OneWay) != 0;
            if (!oneWay) g_navAdj[b].push_back((uint16_t)a);
            g_navArcFlags[(a << 16) | b] = (uint8_t)cons[c].m_FilterFlags;
            g_navArcList.push_back({ (uint16_t)a, (uint16_t)b, (uint8_t)cons[c].m_AttributeFlags });
            {
                std::string cn = cons[c].m_Name.Buffer(); for (char& ch : cn) ch = (char)tolower((unsigned char)ch);
                g_navArcByName[cn].push_back({ (uint16_t)a, (uint16_t)b });
                if (g_navBlockedNames.count(cn)) g_navBlocked.insert((a << 16) | b);
            }
            if (g_navHubSoldier.size() < g_navHubs.size()) g_navHubSoldier.resize(g_navHubs.size(), 0);
            g_navHubSoldier[a] = g_navHubSoldier[b] = 1;
            if ((uint32_t)cons[c].m_AttributeFlags & (uint32_t)LibSWBF2::EArcAttributeFlags::Jump)
            {
                g_navArcJump.insert((a << 16) | b);
                if (!oneWay) g_navArcJump.insert((b << 16) | a);
            }
            if (!oneWay) g_navArcFlags[(b << 16) | a] = (uint8_t)cons[c].m_FilterFlags;
        }
    }

    logf("BuildNavGraphFromLevel: real AI planning graph loaded - %u hub(s), %u of %u real arc(s) soldier-traversable\n",
        (unsigned)g_navHubs.size(), soldierArcs, totalArcs);
    {
        uint32_t withRows[5] = {}, slots[5] = {};
        for (const NavHub& h : g_navHubs)
            for (int t = 0; t < 5; ++t) { if (h.rowCount[t]) ++withRows[t]; for (int k = 0; k < 8; ++k) if (h.slotNext[t][k] >= 0) ++slots[t]; }
        logf("VEHNAV route table by type (soldier hover small medium huge): hubs with rows %u %u %u %u %u | arc ends %u %u %u %u %u\n",
             withRows[0], withRows[1], withRows[2], withRows[3], withRows[4], slots[0], slots[1], slots[2], slots[3], slots[4]);
    }
    if (g_navGraphDbg)
    {
        std::vector<int> comp(g_navHubs.size(), -1);
        uint32_t isolated = 0, untyped = 0;
        for (size_t i = 0; i < g_navHubs.size(); ++i)
            if (i >= g_navAdj.size() || g_navAdj[i].empty()) { ++isolated; ++untyped; }
        int nc = 0;
        for (size_t s = 0; s < g_navHubs.size(); ++s)
        {
            if (comp[s] >= 0 || s >= g_navAdj.size() || g_navAdj[s].empty()) continue;
            std::vector<size_t> st{ s }; comp[s] = nc;
            while (!st.empty()) { size_t h = st.back(); st.pop_back(); for (uint16_t nb : g_navAdj[h]) if (nb < comp.size() && comp[nb] < 0 && !g_navAdj[nb].empty()) { comp[nb] = nc; st.push_back(nb); } }
            ++nc;
        }
        uint32_t soldierArcsTotal = 0;
        for (const auto& v : g_navAdj) soldierArcsTotal += (uint32_t)v.size();
        checkpointf("NAVGRAPH graph: nodes %u (soldier %u), soldier arc directions %u, components %u, isolated %u",
                    (unsigned)g_navHubs.size(), (unsigned)(g_navHubs.size() - untyped), soldierArcsTotal, nc, isolated);
    }

    BuildNavBarriersFromLevel(lvl);
    BuildHintNodesFromLevel(lvl);

    {
        const float BARRIER_ARC_PENALTY = 12.0f;
        g_navArcPenalty.assign(g_navAdj.size(), std::vector<float>());
        uint32_t prunedByBarrier = 0;
        for (size_t h = 0; h < g_navAdj.size(); ++h)
        {
            std::vector<uint16_t> kept;
            std::vector<float> keptPenalty;
            kept.reserve(g_navAdj[h].size());
            keptPenalty.reserve(g_navAdj[h].size());
            for (uint16_t nb : g_navAdj[h])
            {
                if ((size_t)nb >= g_navHubs.size()) continue;
                const Vector3& pa = g_navHubs[h].position;
                const Vector3& pb = g_navHubs[nb].position;
                const float dx = pb.m_X - pa.m_X, dz = pb.m_Z - pa.m_Z;
                const float len = sqrtf(dx * dx + dz * dz);
                const int steps = (int)fminf(64.0f, fmaxf(2.0f, len * 0.5f));
                bool blocked = false;
                for (int i = 1; i < steps && !blocked; ++i)
                {
                    const float t = (float)i / (float)steps;
                    if (PointBlockedByBarrier(pa.m_X + dx * t, pa.m_Z + dz * t, PLAYER_COLLISION_RADIUS))
                        blocked = true;
                }
                if (blocked) prunedByBarrier++;
                kept.push_back(nb);
                keptPenalty.push_back(blocked ? BARRIER_ARC_PENALTY : 1.0f);
            }
            g_navAdj[h].swap(kept);
            g_navArcPenalty[h].swap(keptPenalty);
        }
        logf("BuildNavGraphFromLevel: MILESTONE 105 - %u real arc-direction(s) PENALIZED for crossing a real Soldier-banned barrier\n",
            prunedByBarrier);
    }
}

static void PruneNavArcsBlockedByWorld(const std::vector<ModelData>& uniqueModels,
                                       std::vector<PlacedInstance>& placed)
{
    const float CHEST_Y = 1.0f;
    const float WORLD_ARC_PENALTY = 1.0f;
    uint32_t pruned = 0, kept = 0;
    for (size_t h = 0; h < g_navAdj.size(); ++h)
    {
        std::vector<uint16_t> survivors;
        std::vector<float> survivorPenalty;
        survivors.reserve(g_navAdj[h].size());
        survivorPenalty.reserve(g_navAdj[h].size());
        for (uint16_t nb : g_navAdj[h])
        {
            if ((size_t)nb >= g_navHubs.size()) continue;
            const Vector3& pa = g_navHubs[h].position;
            const Vector3& pb = g_navHubs[nb].position;
            const float dx = pb.m_X - pa.m_X, dy = pb.m_Y - pa.m_Y, dz = pb.m_Z - pa.m_Z;
            const float len = sqrtf(dx * dx + dy * dy + dz * dz);
            if (len < 0.01f) { survivors.push_back(nb); kept++; continue; }
            const Vector3 origin(pa.m_X, pa.m_Y + CHEST_Y, pa.m_Z);
            const Vector3 dir(dx / len, dy / len, dz / len);
            float hitDist = 0.0f; Vector3 hitPt;
            const bool wallBetween = FireRayHitTest(origin, dir, len, uniqueModels, placed, hitDist, hitPt,
                                                    SIZE_MAX,  false);
            if (wallBetween) pruned++; else kept++;
            if (wallBetween)
                logf("M404 world-penalized arc (%.1f,%.1f,%.1f) -> (%.1f,%.1f,%.1f) hit at %.1f of %.1fm\n",
                    pa.m_X, pa.m_Y, pa.m_Z, pb.m_X, pb.m_Y, pb.m_Z, hitDist, len);
            survivors.push_back(nb);
            survivorPenalty.push_back((h < g_navArcPenalty.size() && survivorPenalty.size() < g_navArcPenalty[h].size()
                                       ? g_navArcPenalty[h][survivorPenalty.size()] : 1.0f)
                                      * (wallBetween ? WORLD_ARC_PENALTY : 1.0f));
        }
        g_navAdj[h].swap(survivors);
        if (h < g_navArcPenalty.size()) g_navArcPenalty[h].swap(survivorPenalty);
    }
    checkpointf("MILESTONE 105 - real nav arcs vs world geometry: %u direction(s) PENALIZED, %u clear",
        pruned, kept);
}

static int NavNearestHub(const Vector3& pos)
{
    int best = -1;
    float bestDistSq = 0.0f;
    for (size_t i = 0; i < g_navHubs.size(); ++i)
    {
        const float dx = g_navHubs[i].position.m_X - pos.m_X;
        const float dz = g_navHubs[i].position.m_Z - pos.m_Z;
        const float d = dx * dx + dz * dz;
        if (best < 0 || d < bestDistSq) { best = (int)i; bestDistSq = d; }
    }
    return best;
}

static bool NavFindPath(int startHub, int goalHub, std::vector<uint16_t>& outPath,
                        uint8_t requireFlag = 1,
                        const int* avoid = nullptr)
{
    outPath.clear();
    if (startHub < 0 || goalHub < 0) return false;
    if (startHub >= (int)g_navHubs.size() || goalHub >= (int)g_navHubs.size()) return false;
    if (startHub == goalHub) { outPath.push_back((uint16_t)startHub); return true; }

    const size_t n = g_navHubs.size();
    std::vector<float> gScore(n, 3.4e38f);
    std::vector<int> cameFrom(n, -1);
    std::vector<uint8_t> closed(n, 0);

    auto heuristic = [&](int a, int b)
    {
        const float dx = g_navHubs[a].position.m_X - g_navHubs[b].position.m_X;
        const float dz = g_navHubs[a].position.m_Z - g_navHubs[b].position.m_Z;
        return sqrtf(dx * dx + dz * dz);
    };

    std::vector<uint8_t> open(n, 0);
    gScore[startHub] = 0.0f;
    open[startHub] = 1;

    for (;;)
    {
        int current = -1;
        float bestF = 0.0f;
        for (size_t i = 0; i < n; ++i)
        {
            if (!open[i]) continue;
            const float f = gScore[i] + heuristic((int)i, goalHub);
            if (current < 0 || f < bestF) { current = (int)i; bestF = f; }
        }
        if (current < 0) return false;

        if (current == goalHub)
        {
            for (int at = goalHub; at >= 0; at = cameFrom[at]) outPath.push_back((uint16_t)at);
            std::reverse(outPath.begin(), outPath.end());
            return true;
        }

        open[current] = 0;
        closed[current] = 1;
        for (size_t ni = 0; ni < g_navAdj[current].size(); ++ni)
        {
            const uint16_t nb = g_navAdj[current][ni];
            if (nb >= n || closed[nb]) continue;
            if (NavArcBlocked((uint32_t)current, nb)) continue;
            if (avoid && nb != goalHub && (nb == avoid[0] || nb == avoid[1] || nb == avoid[2])) continue;
            if (requireFlag != 1)
            {
                auto fl = g_navArcFlags.find(((uint32_t)current << 16) | nb);
                if (fl == g_navArcFlags.end() || (fl->second & requireFlag) == 0) continue;
            }
            const float penalty = (current < g_navArcPenalty.size() && ni < g_navArcPenalty[current].size())
                                  ? g_navArcPenalty[current][ni] : 1.0f;
            const float tentative = gScore[current] + heuristic(current, nb) * penalty;
            if (tentative < gScore[nb])
            {
                gScore[nb] = tentative;
                cameFrom[nb] = current;
                open[nb] = 1;
            }
        }
    }
}

struct RnLocate { int hub = -1; int arcA = -1, arcB = -1; int tier = 0; };
static float RnArcProject(const NavHub& A, const NavHub& B, const Vector3& p, float& outDist, float& outR)
{
    const float ex = B.position.m_X - A.position.m_X, ey = B.position.m_Y - A.position.m_Y, ez = B.position.m_Z - A.position.m_Z;
    const float l2 = ex * ex + ey * ey + ez * ez;
    const float t = l2 > 1e-6f ? ((p.m_X - A.position.m_X) * ex + (p.m_Y - A.position.m_Y) * ey + (p.m_Z - A.position.m_Z) * ez) / l2 : 0.0f;
    const float qx = p.m_X - (A.position.m_X + ex * t), qy = p.m_Y - (A.position.m_Y + ey * t), qz = p.m_Z - (A.position.m_Z + ez * t);
    outDist = sqrtf(qx * qx + qy * qy + qz * qz);
    outR = t * B.radius + (1.0f - t) * A.radius;
    return t;
}
static RnLocate RetailNavLocate(const Vector3& p)
{
    RnLocate r;
    float best = 10000.0f;
    for (size_t i = 0; i < g_navHubs.size(); ++i)
    {
        if (i >= g_navHubSoldier.size() || !g_navHubSoldier[i]) continue;
        const NavHub& h = g_navHubs[i];
        if (h.radius >= best) continue;
        const float dx = h.position.m_X - p.m_X, dz = h.position.m_Z - p.m_Z;
        if (dx * dx + dz * dz < h.radius * h.radius) { best = h.radius; r.hub = (int)i; r.tier = 1; }
    }
    if (r.hub >= 0) return r;
    best = 10000.0f;
    for (const NavArcRec& a : g_navArcList)
    {
        if (a.attr & 7) continue;
        const NavHub& A = g_navHubs[a.a]; const NavHub& B = g_navHubs[a.b];
        if (A.radius + B.radius >= best) continue;
        float d, rr; const float t = RnArcProject(A, B, p, d, rr);
        if (t >= 0.0f && t <= 1.0f && d < rr) { best = A.radius + B.radius; r.arcA = a.a; r.arcB = a.b; r.tier = 2; }
    }
    if (r.arcA >= 0) return r;
    best = 3.4e38f;
    for (const NavArcRec& a : g_navArcList)
    {
        if (a.attr & 1) continue;
        const NavHub& A = g_navHubs[a.a]; const NavHub& B = g_navHubs[a.b];
        float d, rr; const float t = RnArcProject(A, B, p, d, rr);
        float g;
        if (t >= 0.0f && t <= 1.0f) g = d < rr ? 0.0f : d - rr;
        else
        {
            const NavHub& E = t < 0.0f ? A : B;
            const float x = p.m_X - E.position.m_X, y = p.m_Y - E.position.m_Y, z = p.m_Z - E.position.m_Z;
            g = fmaxf(0.0f, sqrtf(x * x + y * y + z * z) - E.radius);
        }
        if (g < best) { best = g; r.arcA = a.a; r.arcB = a.b; r.tier = 3; }
    }
    return r;
}
static float RnRouteLen(const std::vector<uint16_t>& path)
{
    float s = 0.0f;
    for (size_t i = 1; i < path.size(); ++i)
    {
        const Vector3& a = g_navHubs[path[i - 1]].position; const Vector3& b = g_navHubs[path[i]].position;
        s += sqrtf((a.m_X - b.m_X) * (a.m_X - b.m_X) + (a.m_Z - b.m_Z) * (a.m_Z - b.m_Z));
    }
    return s;
}
static uint32_t g_rnLocHub = 0, g_rnLocCorridor = 0, g_rnLocNearest = 0;
static int NavComponentOf(const Vector3& p)
{
    if (g_navComp.size() != g_navHubs.size())
    {
        g_navComp.assign(g_navHubs.size(), -1);
        std::vector<std::vector<uint16_t>> und(g_navHubs.size());
        for (const NavArcRec& a : g_navArcList) { und[a.a].push_back(a.b); und[a.b].push_back(a.a); }
        int c = 0;
        for (size_t s = 0; s < g_navHubs.size(); ++s)
        {
            if (g_navComp[s] >= 0) continue;
            std::vector<size_t> st{ s }; g_navComp[s] = c;
            while (!st.empty()) { size_t h = st.back(); st.pop_back(); for (uint16_t nb : und[h]) if (g_navComp[nb] < 0) { g_navComp[nb] = c; st.push_back(nb); } }
            ++c;
        }
    }
    const RnLocate l = RetailNavLocate(p);
    const int h = l.hub >= 0 ? l.hub : l.arcA;
    return h >= 0 ? g_navComp[(size_t)h] : -1;
}
static uint32_t g_routeLcg = 0x2545f491u;
static uint32_t RouteRand()
{
    const uint32_t a = g_routeLcg * 0x19660du + 0x3c6ef35fu;
    g_routeLcg = a * 0x19660du + 0x3c6ef35fu;
    return (g_routeLcg & 0xffff0000u) | (a >> 16);
}
static uint32_t g_routeWalks = 0, g_routeFallbacks = 0;
static int RouteNextHop(int h, int arr, int dest, int type = 0)
{
    const NavHub& H = g_navHubs[(size_t)h];
    const int16_t* slotNext = H.slotNext[type];
    const int rowCount = H.rowCount[type];
    if (rowCount == 0 || dest < (int)H.setBase || dest >= (int)(H.setBase + H.setCount)) return -1;
    const size_t di = (size_t)(dest - (int)H.setBase);
    auto entry = [&](int k) { return H.rows[type][(size_t)k * H.setCount + di]; };
    int budget = 31;
    if (arr >= 0)
        for (int k = 0; k < rowCount; ++k)
        {
            const uint8_t e = entry(k);
            if (e == 0) break;
            if ((e & 7) == arr) { budget = 31 - (e >> 3); break; }
        }
    if (budget < 1)
    {
        int o[8], n = 0;
        for (int sl = 0; sl < 8; ++sl) if (slotNext[sl] >= 0 && sl != arr) o[n++] = slotNext[sl];
        return n ? o[RouteRand() % (uint32_t)n] : -1;
    }
    if (entry(0) == 0) return -1;
    int r = (int)(RouteRand() % (uint32_t)budget);
    for (int k = 0; k < rowCount; ++k)
    {
        const uint8_t e = entry(k);
        if (e == 0) return -1;
        r -= (e >> 3);
        if (r < 1 && (e & 7) != arr) return slotNext[e & 7];
    }
    return -1;
}
static bool RouteWalk(int start, int goal, std::vector<uint16_t>& out, int type = 0)
{
    out.clear(); out.push_back((uint16_t)start);
    if (start == goal) return true;
    int h = start, arr = -1;
    for (uint32_t steps = 0; steps < 2u * g_navHubs[(size_t)start].setCount + 2u; ++steps)
    {
        const int nx = RouteNextHop(h, arr, goal, type);
        if (nx < 0 || NavArcBlocked((uint32_t)h, (uint32_t)nx)) return false;
        arr = -1;
        for (int sl = 0; sl < 8; ++sl) if (g_navHubs[(size_t)nx].slotNext[type][sl] == h) { arr = sl; break; }
        h = nx; out.push_back((uint16_t)h);
        if (h == goal) return true;
    }
    return false;
}
static uint32_t g_rnDirect = 0;
static bool SameArcOldToken()
{
    static int r = -1;
    if (r < 0) { r = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "samearcold")) r = 1; } }
    return r == 1;
}
static bool GoalLegOldToken()
{
    static int r = -1;
    if (r < 0) { r = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "goalledold")) r = 1; } }
    return r == 1;
}
static bool RetailNavPlan(const Vector3& from, const Vector3& to, std::vector<uint16_t>& out, const int* avoid = nullptr)
{
    NavTokens();
    out.clear();
    ++g_ngPlans;
    { static bool s_hd = false; if (!s_hd) { s_hd = true; char tb[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); }
        if (strstr(tb, "hubdump")) for (size_t q = 0; q < g_navHubs.size(); ++q) { std::string ad; if (q < g_navAdj.size()) for (uint16_t o : g_navAdj[q]) { ad += std::to_string(o); ad += ","; }
            checkpointf("HUBGRAPH %u (%.1f,%.1f,%.1f) r %.1f comp %d soldier %d adj %s", (unsigned)q, g_navHubs[q].position.m_X, g_navHubs[q].position.m_Y, g_navHubs[q].position.m_Z, g_navHubs[q].radius,
                        q < g_navComp.size() ? g_navComp[q] : -9, q < g_navHubSoldier.size() ? (int)g_navHubSoldier[q] : -1, ad.c_str()); } } }
    const RnLocate s = RetailNavLocate(from), g = RetailNavLocate(to);
    if (!SameArcOldToken())
    {
        const bool sameNode = s.hub >= 0 && s.hub == g.hub;
        const bool sameArc = s.hub < 0 && g.hub < 0 && s.arcA >= 0 && g.arcA >= 0
                          && ((s.arcA == g.arcA && s.arcB == g.arcB) || (s.arcA == g.arcB && s.arcB == g.arcA));
        const bool nodeToArc = s.hub >= 0 && g.hub < 0 && (g.arcA == s.hub || g.arcB == s.hub);
        const bool arcToNode = s.hub < 0 && g.hub >= 0 && (s.arcA == g.hub || s.arcB == g.hub);
        if (sameNode || sameArc || nodeToArc || arcToNode) { ++g_rnDirect; ++g_ngDirect; ++g_ngOk; return true; }
    }
    std::vector<int> starts, goals;
    if (s.hub >= 0) starts.push_back(s.hub);
    else if (s.arcA >= 0) { starts.push_back(s.arcA); starts.push_back(s.arcB); }
    if (s.tier == 1) ++g_rnLocHub; else if (s.tier == 2) ++g_rnLocCorridor; else if (s.tier == 3) ++g_rnLocNearest;
    if (g.hub >= 0) goals.push_back(g.hub);
    else if (g.arcA >= 0) { goals.push_back(g.arcA); goals.push_back(g.arcB); }
    if (starts.empty() || goals.empty()) { ++g_ngFail; return false; }
    float best = 3.4e38f;
    std::vector<uint16_t> path;
    bool usedRoute = false, usedAstar = false;
    for (int sh : starts)
        for (int gh : goals)
        {
            ++g_routeWalks;
            if (!RouteWalk(sh, gh, path))
            {
                ++g_routeFallbacks;
                if (!NavFindPath(sh, gh, path, 1, avoid) && !(avoid && NavFindPath(sh, gh, path))) continue;
                usedAstar = true;
            }
            else usedRoute = true;
            const Vector3& a = g_navHubs[sh].position; const Vector3& b = g_navHubs[gh].position;
            const float c = sqrtf((from.m_X - a.m_X) * (from.m_X - a.m_X) + (from.m_Z - a.m_Z) * (from.m_Z - a.m_Z))
                          + RnRouteLen(path)
                          + sqrtf((to.m_X - b.m_X) * (to.m_X - b.m_X) + (to.m_Z - b.m_Z) * (to.m_Z - b.m_Z));
            if (c < best) { best = c; out = path; }
        }
    if (out.empty()) { ++g_ngFail; return false; }
    ++g_ngOk;
    if (usedRoute) ++g_ngRoute; else if (usedAstar) ++g_ngAstar;
    {
        const float straight = sqrtf((to.m_X - from.m_X) * (to.m_X - from.m_X) + (to.m_Z - from.m_Z) * (to.m_Z - from.m_Z));
        if (straight >= 1.0f)
        {
            const Vector3& a = g_navHubs[out.front()].position; const Vector3& b = g_navHubs[out.back()].position;
            const float walked = sqrtf((a.m_X - from.m_X) * (a.m_X - from.m_X) + (a.m_Z - from.m_Z) * (a.m_Z - from.m_Z))
                               + RnRouteLen(out)
                               + sqrtf((to.m_X - b.m_X) * (to.m_X - b.m_X) + (to.m_Z - b.m_Z) * (to.m_Z - b.m_Z));
            g_ngDetourSum += (double)(walked / straight); ++g_ngDetourN;
        }
    }
    return true;
}

static const char* FactionSuffixForTeam(int team)
{
    if (team < 0 || (size_t)team >= g_teams.size()) return "Locals";
    const std::string& n = g_teams[(size_t)team].name;
    if (n == "rep") return "Republic";
    if (n == "cis") return "CIS";
    if (n == "imp") return "Empire";
    if (n == "all") return "Alliance";
    return "Locals";
}

static float CpValue(const std::map<std::string, float>& m, const char* fac)
{
    auto it = m.find(fac);
    return it != m.end() ? it->second : 10.0f;
}

static int NavComponentOf(const Vector3& p);
static int RetailConquestPost(int team, const Vector3& fromPos, bool& outDefend,
                              bool retailAffiliation = false, int excludeCp = -1, uint32_t banMask = 0)
{
    const char* fac = FactionSuffixForTeam(team);
    const size_t n = g_commandPosts.size();
    if (n == 0) return -1;
    const int myComp = NavComponentOf(fromPos);
    for (int pass = 0; pass < 2; ++pass)
    {
        std::vector<float> w(n, 0.0f);
        float sum = 0.0f;
        for (size_t i = 0; i < n; ++i)
        {
            const CommandPostState& cp = g_commandPosts[i];
            const bool ally = retailAffiliation ? (cp.team >= 1 && IsFriend(team, cp.team)) : (cp.team == team);
            const bool enemy = retailAffiliation ? (cp.team >= 1 && IsHostile(team, cp.team))
                                                 : (cp.team >= 1 && cp.team != team && IsHostile(cp.team, team));
            if (pass == 0 && ally) continue;
            if (excludeCp >= 0 && (int)i == excludeCp) continue;
            if (banMask != 0 && ((uint32_t)cp.strategicBan & banMask) != 0) continue;
            const float v = ally ? CpValue(cp.valueDef, fac) : enemy ? CpValue(cp.valueAtk, fac)
                                 : 0.5f * (CpValue(cp.valueAtk, fac) + CpValue(cp.valueDef, fac));
            if (v <= 0.0f) continue;
            if (myComp >= 0) { const int c = NavComponentOf(cp.position); if (c >= 0 && c != myComp) continue; }
            w[i] = v; sum += v;
        }
        if (sum <= 0.0f) continue;
        float r = ((float)rand() / (float)RAND_MAX) * sum, acc = 0.0f;
        for (size_t i = 0; i < n; ++i)
        {
            if (w[i] <= 0.0f) continue;
            acc += w[i];
            if (r <= acc) { outDefend = retailAffiliation ? IsFriend(team, g_commandPosts[i].team) : (g_commandPosts[i].team == team); return (int)i; }
        }
        for (size_t i = n; i-- > 0; ) if (w[i] > 0.0f) { outDefend = retailAffiliation ? IsFriend(team, g_commandPosts[i].team) : (g_commandPosts[i].team == team); return (int)i; }
    }
    if (excludeCp >= 0 && n <= 1) return -1;
    int i = rand() % (int)n;
    if (excludeCp >= 0 && i == excludeCp) i = (i + 1) % (int)n;
    outDefend = retailAffiliation ? IsFriend(team, g_commandPosts[(size_t)i].team) : (g_commandPosts[(size_t)i].team == team);
    return i;
}
static bool g_retailConquest = true;
static int ChooseConquestPost(int team, const Vector3& fromPos, int currentCp,
                              const std::vector<int>& assigned, const std::vector<int>& enemiesNear,
                              int teamUnits, bool& outDefend, bool retailAffiliation = false)
{
    if (g_retailConquest) return RetailConquestPost(team, fromPos, outDefend, retailAffiliation,
                                                    retailAffiliation ? currentCp : -1);
    const char* fac = FactionSuffixForTeam(team);
    const size_t n = g_commandPosts.size();
    bool dmOnly = TeamDeathmatchOnly(team);
    std::vector<float> w(n, 0.0f);
    float sumW = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        const CommandPostState& cp = g_commandPosts[i];
        if (cp.team == team)
        {
            if (dmOnly) continue;
            float threat = 0.25f + 0.5f * (float)enemiesNear[i];
            if (cp.captureCount > 0 && cp.captureTeam != team) threat += 2.0f;
            w[i] = CpValue(cp.valueDef, fac) * fminf(threat, 4.0f);
        }
        else
            w[i] = CpValue(cp.valueAtk, fac);
        sumW += w[i];
    }
    if (sumW <= 0.0f)
    {
        if (!dmOnly) return -1;
        int best = -1; float bd = -1.0f;
        for (size_t i = 0; i < n; ++i)
        {
            const float dx = g_commandPosts[i].position.m_X - fromPos.m_X;
            const float dz = g_commandPosts[i].position.m_Z - fromPos.m_Z;
            const float d = dx * dx + dz * dz;
            if (d > bd) { bd = d; best = (int)i; }
        }
        if (best < 0) return -1;
        outDefend = false;
        return best;
    }

    std::vector<float> score(n, 0.0f);
    float sumS = 0.0f;
    for (size_t i = 0; i < n; ++i)
    {
        if (w[i] <= 0.0f) continue;
        const CommandPostState& cp = g_commandPosts[i];
        const float dx = cp.position.m_X - fromPos.m_X, dz = cp.position.m_Z - fromPos.m_Z;
        const float dist = sqrtf(dx * dx + dz * dz);
        const float share = fmaxf(0.5f, (float)teamUnits * w[i] / sumW);
        const float crowd = 1.0f / (1.0f + (float)assigned[i] / share);
        const float near  = 1.0f / (1.0f + dist / 120.0f);
        score[i] = w[i] * crowd * near * ((int)i == currentCp ? 1.5f : 1.0f);
        sumS += score[i];
    }
    float r = ((float)rand() / (float)RAND_MAX) * sumS;
    for (size_t i = 0; i < n; ++i)
    {
        if (score[i] <= 0.0f) continue;
        r -= score[i];
        if (r <= 0.0f) { outDefend = (g_commandPosts[i].team == team); return (int)i; }
    }
    for (size_t i = n; i-- > 0; ) if (score[i] > 0.0f) { outDefend = (g_commandPosts[i].team == team); return (int)i; }
    return -1;
}

static const CommandPostState* ChooseAITargetCP(int team, const Vector3& fromPos, size_t unitIndex,
                                                int currentCpIndex = -1)
{
    const CommandPostState* candidates[3] = { nullptr, nullptr, nullptr };
    float candidateDistSq[3] = { 0.0f, 0.0f, 0.0f };
    int candidateCount = 0;
    for (const CommandPostState& cp : g_commandPosts)
    {
        if (cp.team == team) continue;
        float dx = cp.position.m_X - fromPos.m_X, dz = cp.position.m_Z - fromPos.m_Z;
        float distSq = dx * dx + dz * dz;
        int insertAt = candidateCount < 3 ? candidateCount : -1;
        for (int i = 0; i < candidateCount && i < 3; ++i)
        {
            if (distSq < candidateDistSq[i]) { insertAt = i; break; }
        }
        if (insertAt >= 0)
        {
            for (int i = (candidateCount < 3 ? candidateCount : 2); i > insertAt; --i)
            {
                candidates[i] = candidates[i - 1];
                candidateDistSq[i] = candidateDistSq[i - 1];
            }
            candidates[insertAt] = &cp;
            candidateDistSq[insertAt] = distSq;
            if (candidateCount < 3) candidateCount++;
        }
    }
    for (int i = 0; i < candidateCount; ++i)
        if (currentCpIndex >= 0 && candidates[i] == &g_commandPosts[(size_t)currentCpIndex]) return candidates[i];
    if (candidateCount > 0) return candidates[unitIndex % (size_t)candidateCount];

    const CommandPostState* best = nullptr;
    float bestDistSq = 0.0f;
    for (const CommandPostState& cp : g_commandPosts)
    {
        if (cp.team != team) continue;
        float dx = cp.position.m_X - fromPos.m_X, dz = cp.position.m_Z - fromPos.m_Z;
        float distSq = dx * dx + dz * dz;
        if (best == nullptr || distSq < bestDistSq) { best = &cp; bestDistSq = distSq; }
    }
    return best;
}

static uint64_t g_aiCollisionUs = 0;
static uint64_t g_postFxUs = 0;
static uint64_t g_aiLapT = 0, g_aiSecUs[15] = {};
static int g_aiLapSec = -1;
static bool g_aiProf = false;
static bool g_spkFrameDbg = false;
static uint64_t g_spkMark[8] = {};
static inline void SpkMark(int i) { if (g_spkFrameDbg) g_spkMark[i] = PerfRealUs(); }
static uint64_t g_spkAiPart[6] = {};
static inline void AiLap(int nextSec)
{
    if (!g_aiProf) return;
    const uint64_t t = PerfRealUs();
    if (g_aiLapSec >= 0) g_aiSecUs[g_aiLapSec] += t - g_aiLapT;
    g_aiLapT = t; g_aiLapSec = nextSec;
}
static bool TumbleRollOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "tumblerollold")) s = 1; } }
    return s == 1;
}
static bool g_thrownFreezeOldDbg = false;
static uint32_t g_thrownFreezeFixed = 0;
static void IntegrateAIBlastPush(AIUnitState& au, PlacedInstance& pi, float deltaSec,
                                 const TerrainData& terrainData,
                                 const std::vector<ModelData>& uniqueModels,
                                 std::vector<PlacedInstance>& placedRef)
{
            if (g_meleePushTrace == (int)(&au - g_aiUnits.data()) && (g_meleePushTraceT += deltaSec) < 1.5f)
                checkpointf("MELEEPUSH trace u%d t %.2f pos (%.2f,%.2f,%.2f) vel (%.2f,%.2f,%.2f) thrown %d phase %d slide %d", g_meleePushTrace, g_meleePushTraceT,
                            pi.position.m_X, pi.position.m_Y, pi.position.m_Z, au.pushVelX, au.pushVelY, au.pushVelZ, (int)au.thrown, au.thrownPhase, (int)au.thrownSliding);
            if (au.pushVelX != 0.0f || au.pushVelY != 0.0f || au.pushVelZ != 0.0f)
            {
                const float startY = pi.position.m_Y;
                pi.position.m_X += au.pushVelX * deltaSec;
                pi.position.m_Y += au.pushVelY * deltaSec;
                pi.position.m_Z += au.pushVelZ * deltaSec;
                au.pushVelY -= 9.81f * deltaSec;
                const float decay = fmaxf(0.0f, 1.0f - deltaSec * 2.0f);
                au.pushVelX *= decay; au.pushVelZ *= decay;
                bool retailLanded = false;
                if (g_retailSoldierCollision)
                {
                    EnsureRetailWorld(uniqueModels, placedRef, terrainData);
                    rsc::Body& rb = au.rscBody;
                    rb.pos = rsc::V3(pi.position.m_X, pi.position.m_Y, pi.position.m_Z);
                    rb.vel = rsc::V3(au.pushVelX, au.pushVelY, au.pushVelZ);
                    rsc::ResolveContacts(g_rscWorld, rb, 0.0f, 0.0f, au.rscScale > 0.0f ? au.rscScale : 1.0f, nullptr, nullptr, 4, false, au.vehicleClaim >= 0 ? au.vehicleClaim : -1);
                    pi.position = Vector3(rb.pos.x, rb.pos.y, rb.pos.z);
                    au.pushVelX = rb.vel.x; au.pushVelZ = rb.vel.z;
                    if (au.pushVelY < 0.0f || rb.vel.y < au.pushVelY) au.pushVelY = rb.vel.y;
                    retailLanded = rb.grounded && au.pushVelY <= 0.0f;
                    if (retailLanded && (g_thrownFreezeOldDbg ? au.pushVelY < 0.0f : au.pushVelY <= 0.0f))
                    {
                        if (au.pushVelY == 0.0f && au.thrown && au.thrownPhase == 1) ++g_thrownFreezeFixed;
                        au.pushVelY = -0.01f;
                    }
                }
                if (au.pushVelY < 0.0f)
                {
                    float gy = pi.position.m_Y; Vector3 gn;
                    if (g_retailSoldierCollision ? retailLanded
                        : (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef,
                                                     pi.position.m_X, fmaxf(startY, pi.position.m_Y), pi.position.m_Z,
                                                     au.terrainHint, gy, gn, au.placedIndex)
                           && pi.position.m_Y <= gy))
                    {
                        pi.position.m_Y = gy;
                        if (g_retailSoldierCollision) { au.rscBody.vel = rsc::V3(0, 0, 0); au.rscBody.airTime = 0.0f; }
                        const float hs = sqrtf(au.pushVelX * au.pushVelX + au.pushVelZ * au.pushVelZ);
                        const bool rollOld = TumbleRollOldToken();
                        if (au.thrown && au.thrownPhase == 1 && (rollOld ? hs > 3.0f : (hs >= 4.0f || au.thrownTimer < 0.5f) && au.thrownTimer < 0.75f))
                        {
                            au.thrownSliding = true;
                            const float f = rollOld ? fmaxf(0.0f, 1.0f - 5.0f * deltaSec)
                                                    : fmaxf(0.0f, 1.0f - 2.5f * deltaSec) / fmaxf(0.05f, 1.0f - deltaSec * 2.0f);
                            au.pushVelX *= f; au.pushVelZ *= f; au.pushVelY = 0.0f;
                            return;
                        }
                        au.pushVelX = au.pushVelY = au.pushVelZ = 0.0f;
                        if (au.thrown && au.life == AI_LIFE_ALIVE && au.thrownPhase == 1) { au.thrownPhase = 2; au.thrownTimer = 0.0f; au.thrownSliding = false; }
                        else if (au.thrown && au.life != AI_LIFE_ALIVE) { au.thrown = false; au.thrownPhase = 0; }
                    }
                    else
                    {
                        float ty; Vector3 tn;
                        if (GetTerrainHeightAt(terrainData, pi.position.m_X, pi.position.m_Z, ty, tn, au.terrainHint) && pi.position.m_Y < ty - 8.0f)
                        {
                            checkpointf("M470 fell through the world: AI placed %u at (%.1f,%.1f,%.1f) terrain %.1f - put back on the terrain",
                                        (unsigned)au.placedIndex, pi.position.m_X, pi.position.m_Y, pi.position.m_Z, ty);
                            pi.position.m_Y = ty;
                            au.pushVelX = au.pushVelY = au.pushVelZ = 0.0f;
                            if (au.thrown && au.life == AI_LIFE_ALIVE && au.thrownPhase == 1) { au.thrownPhase = 2; au.thrownTimer = 0.0f; au.thrownSliding = false; }
                            else if (au.thrown && au.life != AI_LIFE_ALIVE) { au.thrown = false; au.thrownPhase = 0; }
                        }
                    }
                }
            }

}

static uint32_t g_aiBigRiseDiagCount = 0;
static uint32_t g_aiCurbSteps = 0;
static uint32_t g_aiSpreadInBarrier = 0;
static std::set<size_t> g_aiTraceSet;
static bool AITraceUnit(size_t n) { return g_aiTraceSet.count(n) > 0; }
static int g_bbTraceUnit = -1;
static float g_bbTraceLeft = 0.0f;
static uint32_t g_bbDumps = 0;
static float g_bbMatchSec = 0.0f;
static bool g_bbSamples = false;
static bool g_ptrackDbg = false;
static bool g_pinPlayer = false; static float g_pinDmgAcc = 0.0f;
static std::vector<float> g_bbAtSec; static int g_bbFixedUnit = -1;
struct PadSelPress { uint32_t frame; uint32_t buttons; };
static std::vector<PadSelPress> g_padSelFrames;
static bool g_freeCamBoot = false;
static void BlackBoxDump(const std::vector<PlacedInstance>& placed, const Vector3& eye, float eyeYaw, float matchSec, const char* why)
{
    ++g_bbDumps;
    sceIoMkdir("ux0:data/swbf2/blackbox", 0777);
    char path[96]; snprintf(path, sizeof(path), "ux0:data/swbf2/blackbox/bb_%03u.txt", g_bbDumps);
    FILE* f = fopen(path, "w");
    int pick = g_bbFixedUnit; float bestD = 40.0f;
    const float fx = -sinf(eyeYaw), fz = -cosf(eyeYaw);
    if (pick < 0)
        for (size_t i = 0; i < g_aiUnits.size(); ++i)
        {
            const AIUnitState& au = g_aiUnits[i];
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
            const Vector3& p = placed[au.placedIndex].position;
            const float dx = p.m_X - eye.m_X, dz = p.m_Z - eye.m_Z, d = sqrtf(dx * dx + dz * dz);
            if (d < 0.5f || d > bestD || (dx * fx + dz * fz) < d * 0.866f) continue;
            bestD = d; pick = (int)i;
        }
    g_bbTraceUnit = pick; g_bbTraceLeft = pick >= 0 ? 10.0f : 0.0f;
    unsigned alive = 0;
    if (f)
    {
        fprintf(f, "BLACKBOX %u (%s) build M%d match t=%.1f s | player (%.2f,%.2f,%.2f) yaw %.2f | traced unit %d\n",
                g_bbDumps, why, SWBF2_BUILD_MILESTONE, matchSec, eye.m_X, eye.m_Y, eye.m_Z, eyeYaw, pick);
        for (const CommandPostState& c : g_commandPosts)
            fprintf(f, "post %s team %d at (%.1f,%.1f,%.1f)\n", c.name.c_str(), c.team, c.position.m_X, c.position.m_Y, c.position.m_Z);
    }
    for (size_t i = 0; i < g_aiUnits.size(); ++i)
    {
        const AIUnitState& au = g_aiUnits[i];
        if (au.placedIndex >= placed.size()) continue;
        const PlacedInstance& pi = placed[au.placedIndex];
        if (au.life == AI_LIFE_ALIVE) ++alive;
        if (!f) continue;
        fprintf(f, "u%u %s team %d life %d pos (%.2f,%.2f,%.2f) vel (%.2f,%.2f) inVeh %d | goal cp%d defend %d | route %u/%u hub %d wp (%.2f,%.2f) prev (%.2f,%.2f) leg %u/%u",
            (unsigned)i, pi.unitClass.c_str(), pi.team, (int)au.life, pi.position.m_X, pi.position.m_Y, pi.position.m_Z, au.velX, au.velZ,
            (int)pi.inVehicle, au.cachedTargetCpIndex, (int)au.targetIsDefend, (unsigned)au.navPathIndex, (unsigned)au.navPath.size(),
            au.rnHub, au.rnX, au.rnZ, au.rnPrevX, au.rnPrevZ, (unsigned)au.rnLegIdx, (unsigned)(au.rnLeg.size() / 2));
        for (size_t k = 0; k + 1 < au.rnLeg.size(); k += 2) fprintf(f, " c(%.2f,%.2f)", au.rnLeg[k], au.rnLeg[k + 1]);
        fprintf(f, " | anchorSec %.1f bestSec %.1f stuckEv %u blockEv %u | rw %d to (%.1f,%.1f) %.1fs | push (%.2f,%.2f) side %d | target %d hint %d why %d sec %d crowd %.1f | path:",
            au.rnAnchorSec, au.rnBestSec, au.rnStuck, au.rnBlocked, (int)au.rwActive, au.rwTX, au.rwTZ, au.rwSec,
            au.rscBody.wallPush.x, au.rscBody.wallPush.z, (int)au.sideStep, (int)au.haveCachedTarget, au.hintNodeIdx, (int)au.why, (int)au.exitSec, au.crowdTimer);
        for (uint16_t h : au.navPath) fprintf(f, " %u", (unsigned)h);
        fprintf(f, "\n");
    }
    if (f) fclose(f);
    checkpointf("M532 BLACKBOX %u (%s): %u AI alive, state of every unit -> %s; tracing u%d every frame for 10 s", g_bbDumps, why, alive, path, pick);
}
static uint32_t g_aiSpotUnreachable = 0;
static uint32_t g_aiResolverLiftCount = 0;
static float g_aiResolverLiftMax = 0.0f;
static uint32_t g_aiTunnelRedo = 0;
static uint32_t g_aiUpperLift = 0;
static uint32_t g_aiRefusedStepCount = 0;
static float ClassCollisionRootScale(const std::string& cls)
{
    auto lit = g_unitClassLoadout.find(cls);
    return (lit != g_unitClassLoadout.end()) ? lit->second.collisionRootScale : 1.0f;
}
static bool g_vehAvoidDbg = false;
static bool g_vaPlayerVehPush = false;
static bool VehicleBarrierAt(float x, float z, float r);
struct VehAvoidTally
{
    unsigned aiFrames = 0, aiStuck = 0, aiStuckNear = 0, aiStuckNearMoving = 0, aiStuckInHull = 0;
    unsigned aiStuckInBarrier = 0;
    unsigned aiStuckNearRuns = 0, aiStuckNearRunMax = 0;
    unsigned aiVehPush = 0, aiVehPushInside = 0, aiInside = 0, aiInsideNear = 0;
    unsigned aiDeep = 0, aiVehPushDeep = 0;
    unsigned pFrames = 0, pVehPush = 0, pVehPushInside = 0, pInside = 0;
    float pInsideMax = 0.0f, aiInsideMax = 0.0f;
    std::string pWorst, aiWorst;
    std::vector<Vector3> vehLast;
    std::vector<uint8_t> vehOk;
    std::vector<float> vehSpeed;
    float tick = 0.0f;
    float dtSum = 0.0f;
};
static VehAvoidTally g_va;
static float DeepestWallOverlap(const rsc::World& w, const rsc::V3& s, float r)
{
    float worst = 0.0f;
    const int ax = (int)floorf((s.x - r) / w.cell), bx = (int)floorf((s.x + r) / w.cell);
    const int az = (int)floorf((s.z - r) / w.cell), bz = (int)floorf((s.z + r) / w.cell);
    for (int ix = ax; ix <= bx; ++ix) for (int iz = az; iz <= bz; ++iz)
        for (uint32_t id : w.grid.Cell(ix, iz))
        {
            if ((id & 0xC0000000u) == 0xC0000000u)
            {
                if (w.Off(w.boxObj[id & 0x3fffffffu])) continue;
                const rsc::Box& q = w.box[id & 0x3fffffffu];
                const rsc::V3 d = s - q.c;
                const float lx = rsc::Dot(d, q.ax), ly = rsc::Dot(d, q.ay), lz = rsc::Dot(d, q.az);
                const float px = q.h.x - fabsf(lx), py = q.h.y - fabsf(ly), pz = q.h.z - fabsf(lz);
                if (px <= 0 || py <= 0 || pz <= 0) continue;
                if (py <= px && py <= pz) continue;
                const float pen = fminf(px, pz) + r;
                if (pen > worst) worst = pen;
                continue;
            }
            if (id & 0x80000000u) continue;
            if (id & 0x40000000u)
            {
                const rsc::Cyl& q = w.cyl[id & 0x3fffffffu];
                const float cy = fmaxf(q.c.y - q.halfH, fminf(q.c.y + q.halfH, s.y));
                const float dx = s.x - q.c.x, dz = s.z - q.c.z; const float hl = sqrtf(dx * dx + dz * dz);
                if (hl >= q.r + r) continue;
                if (hl <= q.r) { const float pen = q.r - hl + r; if (pen > worst) worst = pen; }
                else { const float pen = r - (hl - q.r); if (pen > worst) worst = pen; }
                (void)cy;
                continue;
            }
            if (!w.objOff.empty() && w.Off(w.triObj[id])) continue;
            const rsc::V3 a = w.tri[id * 3], b = w.tri[id * 3 + 1], c = w.tri[id * 3 + 2];
            if (s.y + r < fminf(a.y, fminf(b.y, c.y)) || s.y - r > fmaxf(a.y, fmaxf(b.y, c.y))) continue;
            const rsc::V3 cp = rsc::ClosestOnTri(s, a, b, c);
            const rsc::V3 d = s - cp; const float l = rsc::Len(d);
            if (l >= r) continue;
            rsc::V3 n = (l > 1e-5f) ? d * (1.0f / l) : rsc::Norm(rsc::Cross(b - a, c - a));
            if (fabsf(n.y) >= 0.3f) continue;
            if (r - l > worst) worst = r - l;
        }
    return worst;
}
static float StaticOverlapAt(const Vector3& feet, float scale, bool crouch)
{
    if (!g_rscBuilt) return 0.0f;
    const float ys[2] = { rsc::kLowerY, rsc::UpperY(scale > 0.0f ? scale : 1.0f, crouch) };
    float worst = 0.0f;
    for (int k = 0; k < 2; ++k)
    {
        const float d = DeepestWallOverlap(g_rscWorld, rsc::V3(feet.m_X, feet.m_Y + ys[k], feet.m_Z), rsc::kRadius);
        if (d > worst) worst = d;
    }
    return worst;
}

static void HullProbe(const PlacedInstance& pi, const ModelData* md, const Vector3& p,
                      bool& insideBox, float& surfDist, float& sphereClear)
{
    insideBox = false; surfDist = 1e30f; sphereClear = 0.0f;
    if (md == nullptr) return;
    const Vector3 d(p.m_X - pi.position.m_X, p.m_Y - pi.position.m_Y, p.m_Z - pi.position.m_Z);
    const Vector4 qInv(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
    const Vector3 l = QuatRotateVector(qInv, d);
    Vector3 lo(1e30f, 1e30f, 1e30f), hi(-1e30f, -1e30f, -1e30f);
    for (const CollisionFloorTri& t : md->solidTris)
        for (int k = 0; k < 3; ++k)
        {
            const Vector3& v = (k == 0) ? t.localA : (k == 1) ? t.localB : t.localC;
            lo = Vector3(fminf(lo.m_X, v.m_X), fminf(lo.m_Y, v.m_Y), fminf(lo.m_Z, v.m_Z));
            hi = Vector3(fmaxf(hi.m_X, v.m_X), fmaxf(hi.m_Y, v.m_Y), fmaxf(hi.m_Z, v.m_Z));
        }
    if (!md->solidTris.empty())
        insideBox = (l.m_X > lo.m_X && l.m_X < hi.m_X && l.m_Y > lo.m_Y && l.m_Y < hi.m_Y && l.m_Z > lo.m_Z && l.m_Z < hi.m_Z);
    for (const CollisionFloorTri& t : md->solidTris)
    {
        auto W = [&](const Vector3& v) { const Vector3 r = QuatRotateVector(pi.rotation, v);
                                         return rsc::V3(pi.position.m_X + r.m_X, pi.position.m_Y + r.m_Y, pi.position.m_Z + r.m_Z); };
        const rsc::V3 cp = rsc::ClosestOnTri(rsc::V3(p.m_X, p.m_Y, p.m_Z), W(t.localA), W(t.localB), W(t.localC));
        const float dd = sqrtf((cp.x - p.m_X) * (cp.x - p.m_X) + (cp.y - p.m_Y) * (cp.y - p.m_Y) + (cp.z - p.m_Z) * (cp.z - p.m_Z));
        if (dd < surfDist) surfDist = dd;
    }
    if (surfDist > 1e29f) surfDist = -1.0f;
    if (md->boundRadius > 0.0f)
    {
        const Vector3 c = QuatRotateVector(pi.rotation, md->boundCenter);
        const float dx = p.m_X - (pi.position.m_X + c.m_X), dy = p.m_Y - (pi.position.m_Y + c.m_Y), dz = p.m_Z - (pi.position.m_Z + c.m_Z);
        sphereClear = sqrtf(dx * dx + dy * dy + dz * dz) - md->boundRadius;
    }
}
static const ModelData* VehiclePosedModel(const VehicleState& v, const PlacedInstance& pi, const std::vector<ModelData>& models)
{
    if (v.poseModel < models.size() && !models[v.poseModel].solidTris.empty()) return &models[v.poseModel];
    if (pi.modelIndex < models.size() && !models[pi.modelIndex].solidTris.empty()) return &models[pi.modelIndex];
    if (v.liveModel < models.size() && !models[v.liveModel].solidTris.empty()) return &models[v.liveModel];
    return nullptr;
}
struct ExitSpot { Vector3 pos; int cand; bool ground; };
static bool g_exitOldDbg = getenv("SWBF2_EXITOLD") != nullptr;
static bool g_exitGeoDbg = false;
static bool g_exitHullDbg = getenv("SWBF2_EXITHULL") != nullptr;
static bool g_exitAnywhereDbg = getenv("SWBF2_EXITANYWHERE") != nullptr;
static bool g_chairExitOldDbg = getenv("SWBF2_CHAIREXITOLD") != nullptr;

static void VehicleExitSphere(const VehicleState& v, const std::vector<PlacedInstance>& placedRef,
                             const std::vector<ModelData>& models, Vector3& centre, float& radius)
{
    centre = (v.placedIndex < placedRef.size()) ? placedRef[v.placedIndex].position : Vector3(0, 0, 0);
    radius = 0.0f;
    if (v.placedIndex >= placedRef.size()) return;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    const ModelData* md = nullptr;
    if (v.poseModel < models.size() && models[v.poseModel].boundRadius > 0.0f) md = &models[v.poseModel];
    else if (pi.modelIndex < models.size() && models[pi.modelIndex].boundRadius > 0.0f) md = &models[pi.modelIndex];
    if (md == nullptr) return;
    const Vector3 c = QuatRotateVector(pi.rotation, md->boundCenter);
    centre = Vector3(pi.position.m_X + c.m_X, pi.position.m_Y + c.m_Y, pi.position.m_Z + c.m_Z);
    radius = md->boundRadius;
}
static Vector3 ExitSpotOld(const Vector3& vp, float yaw, float side,
                           const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                           const std::vector<PlacedInstance>& placed, const char* cls)
{
    const Vector3 rgt = GetRight(yaw);
    Vector3 out(vp.m_X - rgt.m_X * side, vp.m_Y, vp.m_Z - rgt.m_Z * side);
    const Vector3 fwd = GetForward(yaw, 0.0f);
    const float cand[4][2] = { { -rgt.m_X, -rgt.m_Z }, { rgt.m_X, rgt.m_Z }, { -fwd.m_X, -fwd.m_Z }, { fwd.m_X, fwd.m_Z } };
    for (int ci = 0; ci < 4; ++ci)
    {
        const Vector3 c(vp.m_X + cand[ci][0] * side, vp.m_Y, vp.m_Z + cand[ci][1] * side);
        float cgy = c.m_Y; Vector3 cgn(0.0f, 1.0f, 0.0f); uint32_t ch = 0;
        if (!GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, c.m_X, vp.m_Y + 2.0f, c.m_Z, ch, cgy, cgn)) continue;
        if (fabsf(cgy - vp.m_Y) > 3.0f) continue;
        out = c;
        if (ci > 0) checkpointf("EXITSPOT \"%s\": left spot unusable, exit %s", cls, ci == 1 ? "right" : ci == 2 ? "behind" : "ahead");
        break;
    }
    return out;
}
static ExitSpot RetailExitSpot(const Vector3& vp, float yaw, const Vector3& collCentre, float collRadius, float scale,
                               const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                               const std::vector<PlacedInstance>& placed, size_t selfPlaced)
{
    ExitSpot r; r.pos = vp; r.cand = 8; r.ground = false;
    const float rho = collRadius + 0.684f;
    const float k = 0.7071f;
    const Vector3 fwd = GetForward(yaw, 0.0f);
    const Vector3 rgt = GetRight(yaw);
    const float cand[9][2] =
    {
        { 0.0f, -1.0f }, { -1.0f, 0.0f }, { 1.0f, 0.0f },
        { -k, -k }, { k, -k }, { k, k }, { -k, k },
        { 0.0f, 1.0f }, { 0.0f, 0.0f }
    };
    for (int i = 0; i < 9; ++i)
    {
        const Vector3 c(vp.m_X + rgt.m_X * cand[i][0] * rho + fwd.m_X * cand[i][1] * rho,
                        vp.m_Y + 1.0f,
                        vp.m_Z + rgt.m_Z * cand[i][0] * rho + fwd.m_Z * cand[i][1] * rho);
        if (i != 8)
        {
            const Vector3 a(collCentre.m_X, vp.m_Y + 1.0f, collCentre.m_Z);
            const Vector3 d(c.m_X - a.m_X, 0.0f, c.m_Z - a.m_Z);
            const float len = sqrtf(d.m_X * d.m_X + d.m_Z * d.m_Z);
            float hd = 0.0f; Vector3 hp;
            if (len > 0.01f && FireRayHitTest(a, d, len, uniqueModels, placed, hd, hp, selfPlaced, true) && hd < len - 0.02f) continue;
        }
        float upT = 1.0f;
        {
            float hd = 0.0f; Vector3 hp;
            if (FireRayHitTest(c, Vector3(0.0f, 1.0f, 0.0f), 5.0f, uniqueModels, placed, hd, hp, selfPlaced, true)) upT = hd / 5.0f;
        }
        const Vector3 top(c.m_X, c.m_Y + 5.0f * upT - 0.1f, c.m_Z);
        const float downMax = 15.5f;
        float best = downMax;
        {
            const Vector3 dn(0.0f, -1.0f, 0.0f);
            float hd = 0.0f; Vector3 hp;
            if (FireRayHitTest(top, dn, downMax, uniqueModels, placed, hd, hp, selfPlaced, true) && hd < best) best = hd;
            uint32_t th = 0;
            const float td = RayTerrainImpactDist(top, dn, downMax, terrainData, th);
            if (td < best) best = td;
        }
        if (best < 15.0f)
        {
            r.pos = Vector3(c.m_X, top.m_Y - best, c.m_Z);
            r.cand = i; r.ground = true;
            if (StaticOverlapAt(r.pos, scale, false) <= rsc::kRadius + 0.03f) return r;
        }
    }
    return r;
}
static float ExitWallDist(const Vector3& p, float reach, const std::vector<ModelData>& uniqueModels,
                          const std::vector<PlacedInstance>& placed, size_t selfPlaced)
{
    float best = 1e30f;
    const Vector3 o(p.m_X, p.m_Y + 0.9f, p.m_Z);
    for (int i = 0; i < 8; ++i)
    {
        const float a = i * 0.785398f;
        const Vector3 d(cosf(a), 0.0f, sinf(a));
        float hd = 0.0f; Vector3 hp;
        if (FireRayHitTest(o, d, reach, uniqueModels, placed, hd, hp, selfPlaced, true) && hd < best) best = hd;
    }
    return best;
}
static bool ExitPathBlocked(const Vector3& vp, const Vector3& spot, const std::vector<ModelData>& uniqueModels,
                            const std::vector<PlacedInstance>& placed, size_t selfPlaced, float& hitAt)
{
    const Vector3 a(vp.m_X, vp.m_Y + 1.0f, vp.m_Z);
    const Vector3 b(spot.m_X, vp.m_Y + 1.0f, spot.m_Z);
    const Vector3 d(b.m_X - a.m_X, 0.0f, b.m_Z - a.m_Z);
    const float len = sqrtf(d.m_X * d.m_X + d.m_Z * d.m_Z);
    hitAt = len;
    if (len < 0.01f) return false;
    float hd = 0.0f; Vector3 hp;
    if (!FireRayHitTest(a, d, len, uniqueModels, placed, hd, hp, selfPlaced, true)) return false;
    hitAt = hd;
    return hd < len - 0.02f;
}
struct ExitGeoTally
{
    unsigned spots = 0, wallSpots = 0;
    unsigned oldBlocked = 0, newBlocked = 0;
    unsigned oldWallBlocked = 0, newWallBlocked = 0;
    unsigned oldInside = 0, oldAny = 0, newInside = 0, newAny = 0;
    unsigned newDeep = 0;
    float oldMax = 0.0f, newMax = 0.0f;
    std::string oldWorst, newWorst;
    bool done = false;
};
static ExitGeoTally g_exitGeo;
static void ExitGeoSweep(float scale, const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                         const std::vector<PlacedInstance>& placed)
{
    if (!g_exitGeoDbg || g_exitGeo.done) return;
    g_exitGeo.done = true;
    int vehiclesDone = 0;
    for (size_t vi = 0; vi < g_vehicles.size() && vehiclesDone < 2; ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.isTurret || v.placedIndex >= placed.size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end()) continue;
        const float hullR = dit->second.hullRadius, side = hullR + 1.0f;
        ++vehiclesDone;
        std::vector<Vector3> probes;
        for (const CommandPostState& cp : g_commandPosts) probes.push_back(cp.position);
        for (const VehicleSpawnState& vs : g_vehicleSpawns) probes.push_back(vs.position);
        const size_t base = probes.size();
        const float rings[3] = { 2.0f, 4.0f, 6.0f };
        for (size_t pi = 0; pi < base; ++pi)
            for (int r = 0; r < 3; ++r)
                for (int a = 0; a < 8; ++a)
                    probes.push_back(Vector3(probes[pi].m_X + rings[r] * cosf(a * 0.785398f), probes[pi].m_Y,
                                             probes[pi].m_Z + rings[r] * sinf(a * 0.785398f)));
        for (size_t pi = 0; pi < probes.size(); ++pi)
        {
            float gy = probes[pi].m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
            if (!GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, probes[pi].m_X, probes[pi].m_Y + 1.0f,
                                           probes[pi].m_Z, hint, gy, gn)) continue;
            const Vector3 p(probes[pi].m_X, gy, probes[pi].m_Z);
            const float wall = ExitWallDist(p, hullR + 4.0f, uniqueModels, placed, v.placedIndex);
            if (wall < hullR - 0.05f) continue;
            if (StaticOverlapAt(p, scale, false) > rsc::kRadius + 0.03f) continue;
            for (int yi = 0; yi < 8; ++yi)
            {
                const float yaw = yi * 0.785398f;
                const Vector3 oldS = ExitSpotOld(p, yaw, side, terrainData, uniqueModels, placed, v.cls.c_str());
                Vector3 sc = p; float sr = hullR;
                if (dit->second.IsFlyer() && !g_exitHullDbg)
                { VehicleExitSphere(v, placed, uniqueModels, sc, sr); if (sr <= 0.0f) { sc = p; sr = hullR; } }
                const ExitSpot ns = RetailExitSpot(p, yaw, sc, sr, scale, terrainData, uniqueModels, placed, v.placedIndex);
                Vector3 oldP = oldS, newP = ns.pos;
                { float oy = oldP.m_Y; Vector3 on(0.0f, 1.0f, 0.0f); uint32_t oh = 0;
                  if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, oldP.m_X, p.m_Y + 2.0f, oldP.m_Z, oh, oy, on)) oldP.m_Y = oy; }
                { float ny = newP.m_Y; Vector3 nn(0.0f, 1.0f, 0.0f); uint32_t nh = 0;
                  if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, newP.m_X, p.m_Y + 2.0f, newP.m_Z, nh, ny, nn)) newP.m_Y = ny; }
                const float ovOld = StaticOverlapAt(oldP, scale, false);
                const float ovNew = StaticOverlapAt(newP, scale, false);
                float hOld = 0.0f, hNew = 0.0f;
                const bool bOld = ExitPathBlocked(p, oldP, uniqueModels, placed, v.placedIndex, hOld);
                const bool bNew = ExitPathBlocked(p, newP, uniqueModels, placed, v.placedIndex, hNew);
                const bool wallSpot = wall < hullR + 1.5f;
                ++g_exitGeo.spots;
                if (wallSpot) ++g_exitGeo.wallSpots;
                if (bOld) { ++g_exitGeo.oldBlocked; if (wallSpot) ++g_exitGeo.oldWallBlocked; }
                if (bNew) { ++g_exitGeo.newBlocked; if (wallSpot) ++g_exitGeo.newWallBlocked; }
                if (ns.ground && newP.m_Y < p.m_Y - 3.0f) ++g_exitGeo.newDeep;
                if (ovOld > 0.05f) ++g_exitGeo.oldAny;
                if (ovNew > 0.05f) ++g_exitGeo.newAny;
                if (ovOld > 0.15f) ++g_exitGeo.oldInside;
                if (ovNew > 0.15f) ++g_exitGeo.newInside;
                char b[176];
                const float wallShow = (wall < 1e29f) ? wall : -1.0f;
                if (bOld || ovOld > g_exitGeo.oldMax)
                {
                    if (ovOld > g_exitGeo.oldMax) g_exitGeo.oldMax = ovOld;
                    snprintf(b, sizeof(b), "\"%s\" (%.1f,%.1f,%.1f) yaw %.0f wall %.1f old (%.1f,%.1f,%.1f) ov %.2f blocked %d at %.1f",
                             v.cls.c_str(), p.m_X, p.m_Y, p.m_Z, yaw * 57.2958f, wallShow, oldP.m_X, oldP.m_Y, oldP.m_Z, ovOld, (int)bOld, hOld);
                    g_exitGeo.oldWorst = b;
                }
                if (bNew || ovNew > g_exitGeo.newMax)
                {
                    if (ovNew > g_exitGeo.newMax) g_exitGeo.newMax = ovNew;
                    snprintf(b, sizeof(b), "\"%s\" (%.1f,%.1f,%.1f) yaw %.0f wall %.1f cand %d new (%.1f,%.1f,%.1f) ov %.2f blocked %d at %.1f",
                             v.cls.c_str(), p.m_X, p.m_Y, p.m_Z, yaw * 57.2958f, wallShow, ns.cand, newP.m_X, newP.m_Y, newP.m_Z, ovNew, (int)bNew, hNew);
                    g_exitGeo.newWorst = b;
                }
            }
        }
    }
    checkpointf("EXITGEO sweep: %u exits (%u wall-adjacent) | OLD path-through-wall %u (wall-adjacent %u), capsule >0.15 m %u, any >0.05 m %u, deepest %.2f | NEW path-through-wall %u (wall-adjacent %u), capsule >0.15 m %u, any >0.05 m %u, deepest %.2f | NEW >3 m below the hull %u",
                g_exitGeo.spots, g_exitGeo.wallSpots, g_exitGeo.oldBlocked, g_exitGeo.oldWallBlocked, g_exitGeo.oldInside,
                g_exitGeo.oldAny, g_exitGeo.oldMax, g_exitGeo.newBlocked, g_exitGeo.newWallBlocked, g_exitGeo.newInside,
                g_exitGeo.newAny, g_exitGeo.newMax, g_exitGeo.newDeep);
    checkpointf("EXITGEO worst old: %s", g_exitGeo.oldWorst.c_str());
    checkpointf("EXITGEO worst new: %s", g_exitGeo.newWorst.c_str());
}
static bool NearestVehicleGap(const Vector3& p, const std::vector<PlacedInstance>& placed, float& gap, bool& moving,
                              std::string& cls, size_t* outVeh = nullptr)
{
    bool found = false; float best = 1e30f; size_t bestV = SIZE_MAX;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.isTurret || v.placedIndex >= placed.size()) continue;
        const Vector3& vp = placed[v.placedIndex].position;
        const float dx = vp.m_X - p.m_X, dz = vp.m_Z - p.m_Z;
        auto dit = g_vehicleClassDefs.find(v.cls);
        const float hull = (dit != g_vehicleClassDefs.end()) ? dit->second.hullRadius : 1.0f;
        const float g = sqrtf(dx * dx + dz * dz) - hull;
        if (g < best) { best = g; bestV = vi; cls = v.cls; found = true; }
    }
    if (!found) return false;
    gap = best;
    moving = (bestV < g_va.vehSpeed.size()) ? (g_va.vehSpeed[bestV] > 0.5f) : false;
    if (outVeh) *outVeh = bestV;
    return true;
}
static void VehAvoidTick(float dt, const std::vector<PlacedInstance>& placed)
{
    g_va.dtSum += dt;
    g_va.vehLast.resize(g_vehicles.size());
    g_va.vehOk.resize(g_vehicles.size(), 0);
    g_va.vehSpeed.resize(g_vehicles.size(), 0.0f);
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.placedIndex >= placed.size()) { g_va.vehOk[vi] = 0; g_va.vehSpeed[vi] = 0.0f; continue; }
        const Vector3& vp = placed[v.placedIndex].position;
        if (vi < g_va.vehOk.size() && g_va.vehOk[vi] && dt > 1e-4f)
        {
            const Vector3& lp = g_va.vehLast[vi];
            const float sdx = vp.m_X - lp.m_X, sdz = vp.m_Z - lp.m_Z;
            g_va.vehSpeed[vi] = sqrtf(sdx * sdx + sdz * sdz) / dt;
        }
        g_va.vehLast[vi] = vp;
        g_va.vehOk[vi] = 1;
    }
}
static void VehAvoidAiSample(AIUnitState& au, const PlacedInstance& pi, float intended, float achieved,
                             float dt, const std::vector<PlacedInstance>& placed)
{
    if (!g_vehAvoidDbg || au.life != AI_LIFE_ALIVE || pi.inVehicle) return;
    ++g_va.aiFrames;
    float gap = 1e30f; bool moving = false; std::string cls;
    const bool have = NearestVehicleGap(pi.position, placed, gap, moving, cls);
    const bool near = have && gap <= 1.0f;
    if (intended > 0.0001f && achieved < 0.35f * intended)
    {
        ++g_va.aiStuck;
        if (VehicleBarrierAt(pi.position.m_X, pi.position.m_Z, rsc::kRadius)) ++g_va.aiStuckInBarrier;
        if (near)
        {
            ++g_va.aiStuckNear;
            if (moving) ++g_va.aiStuckNearMoving;
            if (gap < 0.0f) ++g_va.aiStuckInHull;
            if (au.stuckNearRun == 0) ++g_va.aiStuckNearRuns;
            au.stuckNearRun = (au.stuckNearRun < 60000) ? au.stuckNearRun + 1 : au.stuckNearRun;
            if (au.stuckNearRun > g_va.aiStuckNearRunMax) g_va.aiStuckNearRunMax = au.stuckNearRun;
        }
    }
    else if (near == false || intended <= 0.0001f) au.stuckNearRun = 0;
    if (au.vaVehPush) ++g_va.aiVehPush;
    const float ov = StaticOverlapAt(pi.position, ClassCollisionRootScale(pi.unitClass), au.currentPose == AIPOSE_CROUCH);
    if (ov > 0.05f)
    {
        ++g_va.aiInside;
        if (ov > g_va.aiInsideMax)
        {
            g_va.aiInsideMax = ov;
            char b[128]; snprintf(b, sizeof(b), "u%u (%.1f,%.1f,%.1f) ov %.2f near %s gap %.1f vehpush %d", (unsigned)(&au - &g_aiUnits[0]),
                                  pi.position.m_X, pi.position.m_Y, pi.position.m_Z, ov, have ? cls.c_str() : "-", gap, (int)au.vaVehPush);
            g_va.aiWorst = b;
        }
        if (near) ++g_va.aiInsideNear;
        if (au.vaVehPush) ++g_va.aiVehPushInside;
        if (ov > 0.15f)
        {
            ++g_va.aiDeep;
            if (au.vaVehPush) ++g_va.aiVehPushDeep;
        }
    }
    (void)dt;
}
static void VehAvoidPlayerSample(const Vector3& p, const std::string& cls, bool crouching, float dt, const std::vector<PlacedInstance>& placed)
{
    if (!g_vehAvoidDbg) return;
    ++g_va.pFrames;
    if (g_vaPlayerVehPush) ++g_va.pVehPush;
    const float ov = StaticOverlapAt(p, ClassCollisionRootScale(cls), crouching);
    if (ov > 0.05f)
    {
        ++g_va.pInside;
        if (ov > g_va.pInsideMax)
        {
            g_va.pInsideMax = ov;
            char b[128]; snprintf(b, sizeof(b), "(%.1f,%.1f,%.1f) ov %.2f vehpush %d", p.m_X, p.m_Y, p.m_Z, ov, (int)g_vaPlayerVehPush);
            g_va.pWorst = b;
        }
        if (g_vaPlayerVehPush) ++g_va.pVehPushInside;
    }
    VehAvoidTick(dt, placed);
    g_vaPlayerVehPush = false;
    if (g_va.dtSum >= 30.0f)
    {
        checkpointf("VEHAVOID %s: AI frames %u, stuck %u, stuck-inside-a-vehicle-barrier %u, stuck-near-vehicle %u (moving hull %u, inside hull %u, %u episodes, longest %u frames) | vehPush frames %u, vehPush+inside %u (deep %u) | inside static %u (deep %u, near veh %u), deepest %.2f %s",
                    "ai", g_va.aiFrames, g_va.aiStuck, g_va.aiStuckInBarrier, g_va.aiStuckNear, g_va.aiStuckNearMoving, g_va.aiStuckInHull,
                    g_va.aiStuckNearRuns, g_va.aiStuckNearRunMax, g_va.aiVehPush, g_va.aiVehPushInside,
                    g_va.aiVehPushDeep, g_va.aiInside, g_va.aiDeep, g_va.aiInsideNear, g_va.aiInsideMax, g_va.aiWorst.c_str());
        checkpointf("VEHAVOID player: frames %u, vehPush %u, vehPush+inside %u | inside static %u, deepest %.2f %s",
                    g_va.pFrames, g_va.pVehPush, g_va.pVehPushInside, g_va.pInside, g_va.pInsideMax, g_va.pWorst.c_str());
        g_va.dtSum = 0.0f;
    }
}
static void RetailAIStep(AIUnitState& au, PlacedInstance& pi, const Vector3& startPos, float dt,
                         const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef, const TerrainData& td)
{
    EnsureRetailWorld(uniqueModels, placedRef, td);
    rsc::Body& b = au.rscBody;
    const float dx = pi.position.m_X - startPos.m_X, dz = pi.position.m_Z - startPos.m_Z;
    const float travel = sqrtf(dx * dx + dz * dz);
    float fx = 0.0f, fz = 0.0f;
    if (travel > 1e-3f) { fx = dx / travel; fz = dz / travel; }
    if (au.rscScale < 0.0f)
    {
        auto lit = g_unitClassLoadout.find(pi.unitClass);
        au.rscScale = (lit != g_unitClassLoadout.end()) ? lit->second.collisionRootScale : 1.0f;
    }
    const bool crouch = (au.currentPose == AIPOSE_CROUCH);
    const int boxH0 = rsc::BoxInsideHits(), boxD0 = rsc::BoxInsideDown();
    rsc::V3 preResolve = b.pos;
    b.wallPush = rsc::V3(0, 0, 0);
    int redo = 0;
    bool upperOnly = rsc::StepMove(g_rscWorld, b, rsc::V3(startPos.m_X, startPos.m_Y, startPos.m_Z), dx, dz, dt, fx, fz, au.rscScale, crouch, &preResolve, &redo, nullptr, nullptr, au.vehicleClaim >= 0 ? au.vehicleClaim : -1);
    g_aiTunnelRedo += (uint32_t)redo;
    if (upperOnly && b.grounded)
    {
        if (rsc::LiftOutOfFloor(g_rscWorld, b, fx, fz, au.rscScale, crouch, nullptr, nullptr, au.vehicleClaim >= 0 ? au.vehicleClaim : -1)) { upperOnly = false; ++g_aiUpperLift; }
    }
    if (upperOnly && !au.upperGroundLogged)
    {
        au.upperGroundLogged = true;
        static uint32_t s_upLog = 0;
        if (s_upLog++ < 16)
        {
            std::string tr;
            for (uint32_t k = 0; k < 8 && k < au.fallTrackN; ++k)
            {
                const Vector3& q = au.fallTrack[(au.fallTrackN - 1 - k) % 8];
                char cb[48]; snprintf(cb, sizeof(cb), " (%.2f,%.2f,%.2f)", q.m_X, q.m_Y, q.m_Z); tr += cb;
            }
            checkpointf("M509 upper-grounded u%u %s at (%.2f,%.2f,%.2f) pre (%.2f,%.2f,%.2f) start (%.2f,%.2f,%.2f) crouch=%d deka=%d airTime %.2f track (newest first):%s",
                (unsigned)(&au - g_aiUnits.data()), pi.unitClass.c_str(), b.pos.x, b.pos.y, b.pos.z, preResolve.x, preResolve.y, preResolve.z,
                startPos.m_X, startPos.m_Y, startPos.m_Z, (int)crouch, (int)pi.isDroideka, b.airTime, tr.c_str());
        }
    }
    else if (b.grounded && !upperOnly) au.upperGroundLogged = false;
    au.upperGroundNow = upperOnly;
    if (rsc::BoxInsideHits() != boxH0) { au.fallBoxHits += rsc::BoxInsideHits() - boxH0; au.fallBoxDown += rsc::BoxInsideDown() - boxD0; }
    au.fallTrackSec -= dt;
    if (au.fallTrackSec <= 0.0f && b.grounded)
    {
        au.fallTrackSec = 0.25f;
        au.fallTrack[au.fallTrackN % 8] = Vector3(b.pos.x, b.pos.y, b.pos.z); ++au.fallTrackN;
    }
    if (!b.grounded && b.airTime < 1.0f && b.airTime + dt >= 1.0f)
    {
        static uint32_t s_fallLog = 0;
        if (s_fallLog++ < 12)
        {
            std::string tr;
            for (uint32_t k = 0; k < 8 && k < au.fallTrackN; ++k)
            {
                const Vector3& q = au.fallTrack[(au.fallTrackN - 1 - k) % 8];
                char cb[48]; snprintf(cb, sizeof(cb), " (%.2f,%.2f,%.2f)", q.m_X, q.m_Y, q.m_Z); tr += cb;
            }
            checkpointf("M505 fall u%u at (%.2f,%.2f,%.2f) pre (%.2f,%.2f,%.2f) crouch=%d boxHits=%u boxDown=%u vel.y=%.1f last grounded (newest first):%s",
                (unsigned)(&au - g_aiUnits.data()), b.pos.x, b.pos.y, b.pos.z, preResolve.x, preResolve.y, preResolve.z, (int)crouch,
                au.fallBoxHits, au.fallBoxDown, b.vel.y, tr.c_str());
        }
    }
    if (b.grounded) au.fallBoxHits = au.fallBoxDown = 0;
    if (!b.grounded && b.airTime > 2.0f)
    {
        float ty; Vector3 tn;
        static int s_fnOld = -1;
        if (s_fnOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_fnOld = strstr(ab, "fallnetold") ? 1 : 0; }
        const bool belowLastFloor = s_fnOld || au.fallTrackN == 0 || b.pos.y < au.fallTrack[(au.fallTrackN - 1) % 8].m_Y - 8.0f;
        if (GetTerrainHeightAt(td, b.pos.x, b.pos.z, ty, tn, au.terrainHint) && b.pos.y < ty - 8.0f && belowLastFloor)
        {
            checkpointf("M506 fell through the world: AI u%u at (%.1f,%.1f,%.1f) terrain %.1f - put back on the terrain",
                        (unsigned)(&au - g_aiUnits.data()), b.pos.x, b.pos.y, b.pos.z, ty);
            b.pos.y = ty; b.vel = rsc::V3(0, 0, 0); b.airTime = 0.0f;
            au.collPending = false;
        }
    }
    if (b.grounded) { b.vel.y = 0.0f; b.airTime = 0.0f; } else b.airTime += dt;
    pi.position = Vector3(b.pos.x, b.pos.y, b.pos.z);
    const float keepY = pi.position.m_Y;
    const Vector3 preVehPush = pi.position;
    g_zeroResolveVehiclesOnly = true;
    ResolveSoldierCollisionZero(pi.position, Vector3(startPos.m_X, keepY, startPos.m_Z), uniqueModels, placedRef, au.placedIndex);
    g_zeroResolveVehiclesOnly = false;
    pi.position.m_Y = keepY;
    {
        const size_t ui = (size_t)(&au - g_aiUnits.data());
        if (ui < g_aiUnits.size())
        {
            if (g_ivNormalX.size() < g_aiUnits.size()) { g_ivNormalX.resize(g_aiUnits.size(), 0.0f); g_ivNormalZ.resize(g_aiUnits.size(), 0.0f); g_ivDir.resize(g_aiUnits.size(), (int8_t)0); }
            if (g_resolveHits > 0) { g_ivNormalX[ui] += g_resolveSumN.m_X; g_ivNormalZ[ui] += g_resolveSumN.m_Z; }
            if (g_infVehDbg)
            {
                const float pushX = pi.position.m_X - preVehPush.m_X, pushZ = pi.position.m_Z - preVehPush.m_Z;
                const float pushD = sqrtf(pushX * pushX + pushZ * pushZ);
                const float movedX = pi.position.m_X - startPos.m_X, movedZ = pi.position.m_Z - startPos.m_Z;
                const float movedD = sqrtf(movedX * movedX + movedZ * movedZ);
                if (g_resolveHits > 0)
                {
                    ++g_ivContactFrames;
                    if (!g_ivContactUnits) ++g_ivContactUnits;
                    if (pushD > 0.02f) ++g_ivOverlapFrames;
                }
                if (ui >= g_ivPushRun.size())
                {
                    g_ivPushRun.resize(ui + 1, 0); g_ivPushGap.resize(ui + 1, 0); g_ivPushTold.resize(ui + 1, 0);
                    g_ivPushSteer.resize(ui + 1, 0);
                }
                const bool pushing = (g_resolveHits > 0 && travel > 0.01f && movedD < 0.35f * travel);
                if (pushing)
                {
                    ++g_ivPushFrames; if (!g_ivPushUnits) ++g_ivPushUnits;
                    ++g_ivPushRun[ui];
                    g_ivPushGap[ui] = 0;
                    const float runSec = (float)g_ivPushRun[ui] / 30.0f;
                    if (runSec > g_ivPushRunMax) g_ivPushRunMax = runSec;
                    if (g_ivPushRun[ui] == 30) ++g_ivLongPush;
                    if (g_ivPushRun[ui] == 30 && !g_ivPushTold[ui])
                    {
                        g_ivPushTold[ui] = 1;
                        checkpointf("INFVEH push >= 1 s: u%u \"%s\" team %d at (%.2f,%.2f,%.2f) goal offset (%+.2f,%+.2f) %.1f m move (%+.2f,%+.2f) moved %.2f of %.2f | hit \"%s\" n(%.2f,%.2f,%.2f) sum n(%.2f,%.2f) hits %u | claim %d plan-pending %d path %d %u/%u nav %u/%u stuck %.1f s steers %u",
                            (unsigned)ui, pi.unitClass.c_str(), pi.team, pi.position.m_X, pi.position.m_Y, pi.position.m_Z,
                            au.goalX, au.goalZ, au.goalD, (travel > 1e-3f ? dx : 0.0f), (travel > 1e-3f ? dz : 0.0f), movedD, travel,
                            g_resolveFirstName, g_resolveFirstN.m_X, g_resolveFirstN.m_Y, g_resolveFirstN.m_Z,
                            g_resolveSumN.m_X, g_resolveSumN.m_Z, g_resolveHits,
                            au.vehicleClaim, (int)au.localPlanPending, (int)au.localPathValid,
                            (unsigned)au.localPathIndex, (unsigned)au.localPath.size(),
                            (unsigned)au.navPathIndex, (unsigned)au.navPath.size(),
                            au.stuckTimer, (ui < g_ivPushSteer.size()) ? (unsigned)g_ivPushSteer[ui] : 0u);
                        checkpointf("INFVEH push steer u%u: last steer (%.2f,%.2f) vel (%.2f,%.2f) bar %d inside %d yaw want %.1f have %d",
                            (unsigned)ui, au.dbgSteerX, au.dbgSteerZ, au.velX, au.velZ, (int)au.dbgBarBranch,
                            (int)au.dbgInsideBar, au.wantYaw, (int)au.haveWantYaw);
                    }
                }
                else if (g_ivPushRun[ui] > 0)
                {
                    if (++g_ivPushGap[ui] > 15)
                    {
                        if (g_ivPushRun[ui] >= 30)
                            checkpointf("INFVEH push u%u \"%s\" ended after %.2f s at (%.2f,%.2f,%.2f), last hit \"%s\", %u steer(s) in the episode",
                                        (unsigned)ui, pi.unitClass.c_str(), (float)g_ivPushRun[ui] / 30.0f,
                                        pi.position.m_X, pi.position.m_Y, pi.position.m_Z, g_resolveFirstName,
                                        (ui < g_ivPushSteer.size()) ? (unsigned)g_ivPushSteer[ui] : 0u);
                        g_ivPushRun[ui] = 0; g_ivPushGap[ui] = 0; g_ivPushTold[ui] = 0;
                        if (ui < g_ivPushSteer.size()) g_ivPushSteer[ui] = 0;
                    }
                }
                if (!pi.inVehicle)
                    for (size_t h = 0; h + 7 < g_ivHull.size(); h += 8)
                    {
                        const float dx = pi.position.m_X - g_ivHull[h], dz = pi.position.m_Z - g_ivHull[h + 1];
                        const float fx = g_ivHull[h + 2], fz = g_ivHull[h + 3];
                        const float sx = g_ivHull[h + 4], sz = g_ivHull[h + 5];
                        const float hy = g_ivHull[h + 6], hhy = g_ivHull[h + 7];
                        const float bodyY = pi.position.m_Y + 0.9f;
                        if (hhy > 0.01f && fabsf(bodyY - hy) > hhy + 0.9f) continue;
                        const float lx = fz * dx - fx * dz;
                        const float lz = fx * dx + fz * dz;
                        if (fabsf(lx) < sx && fabsf(lz) < sz) { ++g_ivInsideFrames; break; }
                        const float r = PLAYER_COLLISION_RADIUS;
                        if (fabsf(lx) < sx + r && fabsf(lz) < sz + r) { ++g_ivTouchFrames; break; }
                    }
            }
        }
    }
    if (g_vehAvoidDbg) au.vaVehPush = (g_resolveHits > 0) ? 1 : 0;
}

static void ApplyAIGroundContact(AIUnitState& au, PlacedInstance& pi, float deltaSec,
                                 const TerrainData& terrainData,
                                 const std::vector<ModelData>& uniqueModels,
                                 std::vector<PlacedInstance>& placedRef,
                                 bool collisionDeferred, size_t unitIndex,
                                 float preMoveX, float preMoveZ)
{
    if (au.pushVelX != 0.0f || au.pushVelY != 0.0f || au.pushVelZ != 0.0f) return;
    if (g_retailSoldierCollision)
    {
        if (au.rscDone) { au.rscDone = false; return; }
        if (collisionDeferred && au.rscBody.grounded) return;
        RetailAIStep(au, pi, Vector3(preMoveX, pi.position.m_Y, preMoveZ), (au.movedThisFrame || !au.rscBody.grounded) ? deltaSec : deltaSec * 8.0f,
                     uniqueModels, placedRef, terrainData);
        return;
    }

    float groundY; Vector3 groundN;
            bool refusedStep = false;
            const bool groundFound = GetGroundUnderFootprint(terrainData, uniqueModels, placedRef, pi.position.m_X, pi.position.m_Y, pi.position.m_Z,
                                                             au.terrainHint, groundY, groundN, au.placedIndex, false,  true, &refusedStep);
            if (refusedStep)
            {
                float hereY; Vector3 hereN; bool refusedHere = false;
                uint32_t hereHint = au.terrainHint;
                GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, preMoveX, pi.position.m_Y, preMoveZ,
                                          hereHint, hereY, hereN, au.placedIndex, false,  true, &refusedHere);
                if (refusedHere) refusedStep = false;
            }
            if (refusedStep)
            {
                pi.position.m_X = preMoveX;
                pi.position.m_Z = preMoveZ;
                ++g_aiRefusedStepCount;
                au.lastRefuseAge = 0.0f; au.lastRefuseY = g_lastRefusedY; au.lastRefuseFeetY = pi.position.m_Y;
                au.lastRefusePlaced = g_lastRefusedPlaced; ++au.refuseCount;
                if (au.localPathValid) au.localPlanCooldown = 0.0f;
                au.localPathValid = false;
                return;
            }
            if (groundFound)
            {
                if (groundY > pi.position.m_Y)
                {
                    const float SOLDIER_HEAD = 1.8f;
                    float ceilY = 0.0f;
                    if (GetCeilingHeightAt(uniqueModels, placedRef, pi.position.m_X, pi.position.m_Z,
                            pi.position.m_Y + SOLDIER_HEAD, groundY + SOLDIER_HEAD, ceilY, au.placedIndex))
                    {
                        groundY = fminf(groundY, ceilY - SOLDIER_HEAD - 0.02f);
                        if (groundY < pi.position.m_Y) groundY = pi.position.m_Y;
                    }
                }
                const float rise = groundY - pi.position.m_Y;
                if (rise > 0.6f && g_aiBigRiseDiagCount < 40)
                {
                    ++g_aiBigRiseDiagCount;
                    checkpointf("M332 aiBigRise: unit=%u deferred=%d from=(%.1f,%.1f,%.1f) toY=%.2f rise=%.2f",
                        (unsigned)unitIndex, (int)collisionDeferred, pi.position.m_X, pi.position.m_Y, pi.position.m_Z, groundY, rise);
                }
                if (collisionDeferred && rise > 0.35f) groundY = pi.position.m_Y;
                pi.position.m_Y = groundY;
            }
            else
            {
                pi.position.m_Y -= 9.8f * deltaSec;
            }

}

static bool DroidekaInCombat(const AIUnitState& au)
{
    return au.haveCachedTarget || au.fireCooldown > 0.0f || au.hintNodeIdx >= 0 || au.shieldRaised;
}

static volatile bool g_planSnapWanted = false;
static std::vector<uint8_t> g_planSnap;
static int g_planSnapStart = 0, g_planSnapGoal = 0, g_planSnapBest = 0;
static float g_planSnapFeetY = 0.0f;
static const int   LOCALNAV_N = 96;
static const float LOCALNAV_CELL = 0.5f;
static const float LOCALNAV_INFLATE = 0.6f;
static const float LOCALNAV_BAND_LO = AI_STEP_UP_REACH;
static const float LOCALNAV_LEDGE_DROP = 2.0f;
static const float LOCALNAV_BAND_HI = 1.7f;
static const float LOCALNAV_CLIFF = 1.0f;
static uint32_t g_localPlansThisFrame = 0;
static const uint32_t LOCALNAV_PLANS_PER_FRAME = 2;
static const uint64_t LOCALNAV_PLAN_BUDGET_US = 6000;
static uint64_t g_localPlanUsThisFrame = 0;
static int64_t g_planDebtUs = 0;
static uint32_t g_localPlanRetriesWon = 0;
static std::deque<uint32_t> g_planQueue;
static std::vector<uint32_t> g_planAskFrame;
static std::vector<uint8_t> g_planQueuedFlag;
static uint32_t g_planFrame = 1;
static uint32_t g_localNavDiagCount = 0;
static uint64_t g_localNavPlanUs = 0, g_localNavCheckUs = 0;
static uint64_t g_lnPhaseUs[5] = { 0, 0, 0, 0, 0 };
static uint32_t g_lnExpanded = 0;
static uint32_t g_localNavPlans = 0, g_localNavChecks = 0;

struct NavWall
{
    float x[3], y[3], z[3];
    float ylo, yhi;
    bool isSeg;
    bool steep = false;
    bool floorLip = false;
    bool notLedge = false;
};
struct NavWallCircle { float x, z, r, ylo, yhi; };
static std::vector<NavWall> g_navWalls;
static std::vector<NavWallCircle> g_navWallCircles;
static std::unordered_map<int64_t, std::vector<uint32_t>> g_navWallGrid;
static std::unordered_map<int64_t, std::vector<uint32_t>> g_navCircleGrid;
static std::vector<uint32_t> g_navWallStamp;
static uint32_t g_navWallStampNow = 0;
static bool g_navWallsBuilt = false;
static const float NAVWALL_GRID_CELL = 8.0f;

static void BuildNavWalls(const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef)
{
    g_navWalls.clear(); g_navWallCircles.clear(); g_navWallGrid.clear(); g_navCircleGrid.clear();
    auto reg = [](std::unordered_map<int64_t, std::vector<uint32_t>>& grid, float minX, float minZ, float maxX, float maxZ, uint32_t idx) {
        const int32_t cx0 = (int32_t)floorf(minX / NAVWALL_GRID_CELL), cx1 = (int32_t)floorf(maxX / NAVWALL_GRID_CELL);
        const int32_t cz0 = (int32_t)floorf(minZ / NAVWALL_GRID_CELL), cz1 = (int32_t)floorf(maxZ / NAVWALL_GRID_CELL);
        for (int32_t cz = cz0; cz <= cz1; ++cz)
        for (int32_t cx = cx0; cx <= cx1; ++cx)
            grid[PackGridCell(cx, cz)].push_back(idx);
    };
    for (size_t pI = 0; pI < placedRef.size(); ++pI)
    {
        const PlacedInstance& pl = placedRef[pI];
        if (pl.isSoldier || pl.isActiveOrdnance) continue;
        if (pl.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[pl.modelIndex];
        for (const CollisionSegment& seg : md.collisionSegments)
        {
            NavWall w;
            const Vector3 ra = QuatRotateVector(pl.rotation, seg.localA);
            const Vector3 rb = QuatRotateVector(pl.rotation, seg.localB);
            w.x[0] = pl.position.m_X + ra.m_X; w.y[0] = pl.position.m_Y + ra.m_Y; w.z[0] = pl.position.m_Z + ra.m_Z;
            w.x[1] = pl.position.m_X + rb.m_X; w.y[1] = pl.position.m_Y + rb.m_Y; w.z[1] = pl.position.m_Z + rb.m_Z;
            if (seg.isTri)
            {
                const Vector3 rcv = QuatRotateVector(pl.rotation, seg.localC);
                w.x[2] = pl.position.m_X + rcv.m_X; w.y[2] = pl.position.m_Y + rcv.m_Y; w.z[2] = pl.position.m_Z + rcv.m_Z;
                w.ylo = fminf(w.y[0], fminf(w.y[1], w.y[2])); w.yhi = fmaxf(w.y[0], fmaxf(w.y[1], w.y[2]));
                w.isSeg = false;
            }
            else
            {
                w.x[2] = w.x[1]; w.y[2] = w.y[1]; w.z[2] = w.z[1];
                w.ylo = pl.position.m_Y + seg.localMinY; w.yhi = pl.position.m_Y + seg.localMaxY;
                w.isSeg = true;
            }
            const uint32_t idx = (uint32_t)g_navWalls.size();
            g_navWalls.push_back(w);
            reg(g_navWallGrid, fminf(w.x[0], fminf(w.x[1], w.x[2])), fminf(w.z[0], fminf(w.z[1], w.z[2])),
                               fmaxf(w.x[0], fmaxf(w.x[1], w.x[2])), fmaxf(w.z[0], fmaxf(w.z[1], w.z[2])), idx);
        }
        for (const CollisionFloorTri& ft : md.floorTris)
        {
            const Vector3 ra = QuatRotateVector(pl.rotation, ft.localA);
            const Vector3 rb = QuatRotateVector(pl.rotation, ft.localB);
            const Vector3 rcv = QuatRotateVector(pl.rotation, ft.localC);
            const float e1x = rb.m_X - ra.m_X, e1y = rb.m_Y - ra.m_Y, e1z = rb.m_Z - ra.m_Z;
            const float e2x = rcv.m_X - ra.m_X, e2y = rcv.m_Y - ra.m_Y, e2z = rcv.m_Z - ra.m_Z;
            const float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
            const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl < 1e-6f || (fabsf(ny) / nl >= AI_WALKABLE_NY_MIN && !pl.isVehicle)) continue;
            NavWall w;
            w.x[0] = pl.position.m_X + ra.m_X;  w.y[0] = pl.position.m_Y + ra.m_Y;  w.z[0] = pl.position.m_Z + ra.m_Z;
            w.x[1] = pl.position.m_X + rb.m_X;  w.y[1] = pl.position.m_Y + rb.m_Y;  w.z[1] = pl.position.m_Z + rb.m_Z;
            w.x[2] = pl.position.m_X + rcv.m_X; w.y[2] = pl.position.m_Y + rcv.m_Y; w.z[2] = pl.position.m_Z + rcv.m_Z;
            w.ylo = fminf(w.y[0], fminf(w.y[1], w.y[2])); w.yhi = fmaxf(w.y[0], fmaxf(w.y[1], w.y[2]));
            w.isSeg = false;
            w.steep = true;
            const uint32_t idx = (uint32_t)g_navWalls.size();
            g_navWalls.push_back(w);
            reg(g_navWallGrid, fminf(w.x[0], fminf(w.x[1], w.x[2])), fminf(w.z[0], fminf(w.z[1], w.z[2])),
                               fmaxf(w.x[0], fmaxf(w.x[1], w.x[2])), fmaxf(w.z[0], fmaxf(w.z[1], w.z[2])), idx);
        }
        for (const CollisionCircle& cc : md.collisionCircles)
        {
            const Vector3 wc = QuatRotateVector(pl.rotation, cc.localCenter);
            NavWallCircle c;
            c.x = pl.position.m_X + wc.m_X; c.z = pl.position.m_Z + wc.m_Z; c.r = cc.radius;
            c.ylo = pl.position.m_Y + cc.localMinY; c.yhi = pl.position.m_Y + cc.localMaxY;
            const uint32_t idx = (uint32_t)g_navWallCircles.size();
            g_navWallCircles.push_back(c);
            reg(g_navCircleGrid, c.x - c.r, c.z - c.r, c.x + c.r, c.z + c.r, idx);
        }
    }
    {
        auto floorNear = [&](float x, float z, float y) {
            for (size_t pI = 0; pI < placedRef.size(); ++pI)
            {
                const PlacedInstance& pl = placedRef[pI];
                if (pl.isSoldier || pl.isActiveOrdnance || pl.isVehicle || pl.modelIndex >= uniqueModels.size()) continue;
                const ModelData& md = uniqueModels[pl.modelIndex];
                if (md.floorTris.empty()) continue;
                const Vector3 rc = QuatRotateVector(pl.rotation, md.boundCenter);
                const float dx = pl.position.m_X + rc.m_X - x, dz = pl.position.m_Z + rc.m_Z - z, rr = md.boundRadius + 0.5f;
                if (dx * dx + dz * dz > rr * rr) continue;
                float fy;
                if (GetModelFloorHeightAt(md, pl, x, y + 0.3f, z, fy, y + 0.3f, y - 0.3f)) return true;
            }
            return false;
        };
        uint32_t seams = 0;
        for (NavWall& w : g_navWalls)
        {
            if (w.isSeg) continue;
            const float e1x = w.x[1] - w.x[0], e1y = w.y[1] - w.y[0], e1z = w.z[1] - w.z[0];
            const float e2x = w.x[2] - w.x[0], e2y = w.y[2] - w.y[0], e2z = w.z[2] - w.z[0];
            const float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
            const float nl = sqrtf(nx * nx + ny * ny + nz * nz), hl = sqrtf(nx * nx + nz * nz);
            if (nl < 1e-6f || hl < 0.9f * nl) continue;
            const float hx = nx / hl * 0.3f, hz = nz / hl * 0.3f;
            float sx[3], sz[3]; int ns = 0;
            for (int k = 0; k < 3 && ns < 2; ++k) if (w.y[k] >= w.yhi - 0.05f) { sx[ns] = w.x[k]; sz[ns] = w.z[k]; ++ns; }
            if (ns == 2) { sx[2] = 0.5f * (sx[0] + sx[1]); sz[2] = 0.5f * (sz[0] + sz[1]); ns = 3; }
            bool inside = true;
            for (int k = 0; k < ns && inside; ++k)
            {
                float qx = sx[k], qz = sz[k];
                if (ns == 3 && k < 2) { qx += (sx[2] - sx[k]) * 0.1f; qz += (sz[2] - sz[k]) * 0.1f; }
                inside = floorNear(qx + hx, qz + hz, w.yhi) && floorNear(qx - hx, qz - hz, w.yhi);
            }
            if (inside) { w.notLedge = true; ++seams; }
        }
        checkpointf("M481 nav walls: %u upright face(s) are seams inside a floor - not ledges", seams);
    }
    g_navWallStamp.assign(g_navWalls.size() + g_navWallCircles.size(), 0);
    g_navWallsBuilt = true;
    checkpointf("MILESTONE 327: nav wall cache built - %u wall(s), %u circle(s), %u + %u grid cell(s)",
        (unsigned)g_navWalls.size(), (unsigned)g_navWallCircles.size(),
        (unsigned)g_navWallGrid.size(), (unsigned)g_navCircleGrid.size());
}

struct TerrainHTile { int16_t h[16 * 16]; };
static std::unordered_map<int64_t, TerrainHTile> g_terrHTiles;
static const int16_t TERR_H_NONE = (int16_t)-32768;
static const TerrainHTile* TerrainHTileFor(const TerrainData& td, int32_t tx, int32_t tz)
{
    const int64_t key = PackGridCell(tx, tz);
    auto it = g_terrHTiles.find(key);
    if (it != g_terrHTiles.end()) return &it->second;
    TerrainHTile t;
    uint32_t hint = 0;
    for (int j = 0; j < 16; ++j)
    for (int i = 0; i < 16; ++i)
    {
        float y = 0.0f; Vector3 n;
        const float wx = (float)(tx * 16 + i) + 0.5f, wz = (float)(tz * 16 + j) + 0.5f;
        if (GetTerrainHeightAt(td, wx, wz, y, n, hint))
        {
            const float cm = fmaxf(-32000.0f, fminf(32000.0f, y * 100.0f));
            t.h[j * 16 + i] = (int16_t)lrintf(cm);
        }
        else t.h[j * 16 + i] = TERR_H_NONE;
    }
    return &g_terrHTiles.emplace(key, t).first->second;
}

static bool g_ivPlanOldDbg = true;

static bool PlanVehBoxesBlock(const std::vector<PlanVehBox>& boxes, float px, float pz, float r, int ignoreVeh)
{
    for (const PlanVehBox& b : boxes)
    {
        if (b.veh == ignoreVeh) continue;
        const float dx = px - b.x, dz = pz - b.z;
        const float lx = b.fz * dx - b.fx * dz;
        const float lz = b.fx * dx + b.fz * dz;
        if (fabsf(lx) < b.sx + r && fabsf(lz) < b.sz + r) return true;
    }
    return false;
}

static bool AIStraightWalkClear(const Vector3& from, const Vector3& to,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef, size_t selfIndex,
    float* outBlockDist = nullptr,
    const std::vector<PlanVehBox>* vehBoxes = nullptr, int ignoreVeh = -1)
{
    const float dx = to.m_X - from.m_X, dz = to.m_Z - from.m_Z;
    const float d = sqrtf(dx * dx + dz * dz);
    if (d < 0.5f) return true;
    const float len = fminf(d, 20.0f);
    const Vector3 dir(dx / d, 0.0f, dz / d);
    const float heights[3] = { LOCALNAV_BAND_LO + 0.05f, 1.15f, LOCALNAV_BAND_HI + 0.09f };
    const Vector3 side(-dir.m_Z * PLAYER_COLLISION_RADIUS, 0.0f, dir.m_X * PLAYER_COLLISION_RADIUS);
    const float rays[6][2] = { { heights[0], 0.0f }, { heights[1], 0.0f }, { heights[2], 0.0f },
                               { heights[1], 1.0f }, { heights[1], -1.0f },
                               { -LOCALNAV_LEDGE_DROP, 0.0f } };
    float nearest = 1e30f;
    for (const auto& r : rays)
    {
        const Vector3 o(from.m_X + side.m_X * r[1], from.m_Y + r[0], from.m_Z + side.m_Z * r[1]);
        float hd; Vector3 hp;
        if (FireRayHitTest(o, dir, len, uniqueModels, placedRef, hd, hp, selfIndex,  false))
        {
            if (outBlockDist == nullptr) return false;
            nearest = fminf(nearest, hd);
        }
    }
    if (nearest < 1e29f) { *outBlockDist = nearest; return false; }
    if (!PointBlockedByBarrier(from.m_X, from.m_Z, PLAYER_COLLISION_RADIUS))
        for (float t = 1.0f; t <= len; t += 1.0f)
            if (PointBlockedByBarrier(from.m_X + dir.m_X * t, from.m_Z + dir.m_Z * t, PLAYER_COLLISION_RADIUS))
                return false;
    if (vehBoxes != nullptr && !g_ivPlanOldDbg)
        for (float t = 1.0f; t <= len; t += 1.0f)
            if (PlanVehBoxesBlock(*vehBoxes, from.m_X + dir.m_X * t, from.m_Z + dir.m_Z * t, PLAYER_COLLISION_RADIUS, ignoreVeh))
            {
                if (outBlockDist != nullptr) *outBlockDist = t;
                return false;
            }
    return true;
}

static bool PlanLocalPath(const Vector3& start, const Vector3& target,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef,
    const TerrainData& terrainData, size_t selfIndex, std::vector<Vector3>& outPath,
    int* outExpanded, bool* outReached, bool centerOnStart = false,
    float barrierClearRadius = 0.0f,
    const std::vector<PlanVehBox>* vehBoxes = nullptr, int ignoreVeh = -1)
{
    static std::vector<uint8_t> blocked;
    static std::vector<float> gcost;
    static std::vector<int> from;
    const int N = LOCALNAV_N;
    const float CELL = LOCALNAV_CELL;
    const float HALF = (float)N * CELL * 0.5f;
    blocked.assign((size_t)(N * N), 0);
    gcost.assign((size_t)(N * N), 1e30f);
    from.assign((size_t)(N * N), -1);
    outPath.clear();

    float cx = start.m_X, cz = start.m_Z;
    {
        const float dx = target.m_X - start.m_X, dz = target.m_Z - start.m_Z;
        const float d = sqrtf(dx * dx + dz * dz);
        const float reach = fminf(d, HALF * 0.8f);
        if (d > 0.01f && !centerOnStart) { cx += dx / d * reach * 0.5f; cz += dz / d * reach * 0.5f; }
    }
    const float ox = cx - HALF, oz = cz - HALF;
    const float feetY = start.m_Y;
    const float bandLo = feetY + LOCALNAV_BAND_LO, bandHi = feetY + LOCALNAV_BAND_HI;
    const float INF = LOCALNAV_INFLATE;

    auto cellOf = [&](float x, float z, int& i, int& j) {
        i = (int)floorf((x - ox) / CELL); j = (int)floorf((z - oz) / CELL); };
    auto markSeg = [&](float ax, float az, float bx, float bz, uint8_t tag) {
        int i0, j0, i1, j1;
        cellOf(fminf(ax, bx) - INF, fminf(az, bz) - INF, i0, j0);
        cellOf(fmaxf(ax, bx) + INF, fmaxf(az, bz) + INF, i1, j1);
        if (i1 < 0 || j1 < 0 || i0 >= N || j0 >= N) return;
        const float ex = bx - ax, ez = bz - az, l2 = ex * ex + ez * ez;
        for (int j = (j0 < 0 ? 0 : j0); j <= (j1 >= N ? N - 1 : j1); ++j)
        for (int i = (i0 < 0 ? 0 : i0); i <= (i1 >= N ? N - 1 : i1); ++i)
        {
            const float px = ox + (i + 0.5f) * CELL, pz = oz + (j + 0.5f) * CELL;
            float u = (l2 > 1e-9f) ? ((px - ax) * ex + (pz - az) * ez) / l2 : 0.0f;
            u = fmaxf(0.0f, fminf(1.0f, u));
            const float qx = ax + ex * u - px, qz = az + ez * u - pz;
            if (qx * qx + qz * qz <= INF * INF) blocked[(size_t)(j * N + i)] |= tag;
        }
    };

    uint64_t phT = sceKernelGetProcessTimeWide();
    auto phase = [&](int k) { const uint64_t t = sceKernelGetProcessTimeWide(); g_lnPhaseUs[k] += t - phT; phT = t; };
    if (!g_navWallsBuilt) BuildNavWalls(uniqueModels, placedRef);
    (void)selfIndex;
    const float topSlice = bandHi + 0.09f;
    const float sliceY[3] = { bandLo + 0.1f, (bandLo + bandHi) * 0.5f, topSlice };
    const float steepSliceY = feetY + 0.2f;
    float ledgeSliceY = -1e30f;
    {
        float ty = 0.0f; Vector3 tn; uint32_t th = 0;
        if (!GetTerrainHeightAt(terrainData, start.m_X, start.m_Z, ty, tn, th) || feetY > ty + LOCALNAV_LEDGE_DROP)
            ledgeSliceY = feetY - LOCALNAV_LEDGE_DROP;
    }
    if (++g_navWallStampNow == 0) { std::fill(g_navWallStamp.begin(), g_navWallStamp.end(), 0u); g_navWallStampNow = 1; }
    const int32_t gcx0 = (int32_t)floorf(ox / NAVWALL_GRID_CELL), gcx1 = (int32_t)floorf((ox + 2.0f * HALF) / NAVWALL_GRID_CELL);
    const int32_t gcz0 = (int32_t)floorf(oz / NAVWALL_GRID_CELL), gcz1 = (int32_t)floorf((oz + 2.0f * HALF) / NAVWALL_GRID_CELL);
    const size_t circleStampBase = g_navWalls.size();
    for (int32_t gz = gcz0; gz <= gcz1; ++gz)
    for (int32_t gx = gcx0; gx <= gcx1; ++gx)
    {
        auto wit = g_navWallGrid.find(PackGridCell(gx, gz));
        if (wit != g_navWallGrid.end())
        {
            for (uint32_t wi : wit->second)
            {
                if (g_navWallStamp[wi] == g_navWallStampNow) continue;
                g_navWallStamp[wi] = g_navWallStampNow;
                const NavWall& w = g_navWalls[wi];
                if (w.yhi < (ledgeSliceY > -1e29f ? ledgeSliceY : (w.steep ? steepSliceY : bandLo)) || w.ylo > topSlice) continue;
                if (ledgeSliceY > -1e29f)
                {
                    float ax, az, bx, bz;
                    if (!w.isSeg && !w.notLedge && SliceTriangleAtY(w.x, w.y, w.z, ledgeSliceY, ax, az, bx, bz)) markSeg(ax, az, bx, bz, 1);
                }
                if (w.yhi < (w.steep ? steepSliceY : bandLo)) continue;
                if (w.isSeg) { markSeg(w.x[0], w.z[0], w.x[1], w.z[1], 1); continue; }
                for (float yq : sliceY)
                {
                    float ax, az, bx, bz;
                    if (SliceTriangleAtY(w.x, w.y, w.z, yq, ax, az, bx, bz)) markSeg(ax, az, bx, bz, 1);
                }
                if (w.steep)
                {
                    float ax, az, bx, bz;
                    if (SliceTriangleAtY(w.x, w.y, w.z, steepSliceY, ax, az, bx, bz)) markSeg(ax, az, bx, bz, 1);
                }
            }
        }
        auto cit = g_navCircleGrid.find(PackGridCell(gx, gz));
        if (cit != g_navCircleGrid.end())
        {
            for (uint32_t ci2 : cit->second)
            {
                if (g_navWallStamp[circleStampBase + ci2] == g_navWallStampNow) continue;
                g_navWallStamp[circleStampBase + ci2] = g_navWallStampNow;
                const NavWallCircle& c = g_navWallCircles[ci2];
                if (c.yhi < bandLo || c.ylo > bandHi) continue;
                const float r = c.r + INF;
                int i0, j0, i1, j1;
                cellOf(c.x - r, c.z - r, i0, j0); cellOf(c.x + r, c.z + r, i1, j1);
                for (int j = (j0 < 0 ? 0 : j0); j <= (j1 >= N ? N - 1 : j1); ++j)
                for (int i = (i0 < 0 ? 0 : i0); i <= (i1 >= N ? N - 1 : i1); ++i)
                {
                    const float px = ox + (i + 0.5f) * CELL - c.x, pz = oz + (j + 0.5f) * CELL - c.z;
                    if (px * px + pz * pz <= r * r) blocked[(size_t)(j * N + i)] |= 2;
                }
            }
        }
    }

    phase(0);
    if (!PointBlockedByBarrier(start.m_X, start.m_Z, PLAYER_COLLISION_RADIUS))
    {
        for (const NavBarrier& b : g_navBarriers)
        {
            if ((b.flag & BARRIER_BANS_SOLDIER) == 0) continue;
            const float r = sqrtf(b.halfX * b.halfX + b.halfZ * b.halfZ) + INF;
            if (fabsf(b.position.m_X - cx) > HALF + r || fabsf(b.position.m_Z - cz) > HALF + r) continue;
            int i0, j0, i1, j1;
            cellOf(b.position.m_X - r, b.position.m_Z - r, i0, j0);
            cellOf(b.position.m_X + r, b.position.m_Z + r, i1, j1);
            const Vector3 axX = QuatRotateVector(b.rotation, Vector3(1.0f, 0.0f, 0.0f));
            const Vector3 axZ = QuatRotateVector(b.rotation, Vector3(0.0f, 0.0f, 1.0f));
            const float limX = b.halfX + INF, limZ = b.halfZ + INF;
            for (int j = (j0 < 0 ? 0 : j0); j <= (j1 >= N ? N - 1 : j1); ++j)
            for (int i = (i0 < 0 ? 0 : i0); i <= (i1 >= N ? N - 1 : i1); ++i)
            {
                const float ddx = ox + (i + 0.5f) * CELL - b.position.m_X;
                const float ddz = oz + (j + 0.5f) * CELL - b.position.m_Z;
                if (fabsf(ddx * axX.m_X + ddz * axX.m_Z) <= limX && fabsf(ddx * axZ.m_X + ddz * axZ.m_Z) <= limZ)
                    blocked[(size_t)(j * N + i)] |= 4;
            }
        }
    }

    phase(1);
    if (vehBoxes != nullptr && !g_ivPlanOldDbg && !PointBlockedByBarrier(start.m_X, start.m_Z, PLAYER_COLLISION_RADIUS)
        && !PlanVehBoxesBlock(*vehBoxes, start.m_X, start.m_Z, PLAYER_COLLISION_RADIUS, ignoreVeh))
    {
        for (const PlanVehBox& b : *vehBoxes)
        {
            if (b.veh == ignoreVeh) continue;
            const float r = sqrtf(b.sx * b.sx + b.sz * b.sz) + INF;
            if (fabsf(b.x - cx) > HALF + r || fabsf(b.z - cz) > HALF + r) continue;
            int i0, j0, i1, j1;
            cellOf(b.x - r, b.z - r, i0, j0);
            cellOf(b.x + r, b.z + r, i1, j1);
            const float limX = b.sx + INF, limZ = b.sz + INF;
            for (int j = (j0 < 0 ? 0 : j0); j <= (j1 >= N ? N - 1 : j1); ++j)
            for (int i = (i0 < 0 ? 0 : i0); i <= (i1 >= N ? N - 1 : i1); ++i)
            {
                const float ddx = ox + (i + 0.5f) * CELL - b.x;
                const float ddz = oz + (j + 0.5f) * CELL - b.z;
                const float lx = b.fz * ddx - b.fx * ddz;
                const float lz = b.fx * ddx + b.fz * ddz;
                if (fabsf(lx) <= limX && fabsf(lz) <= limZ) blocked[(size_t)(j * N + i)] |= 16;
            }
        }
    }

    static std::vector<int16_t> s_terrHcm;
    s_terrHcm.assign((size_t)(N * N), TERR_H_NONE);
    {
        const int16_t cliffCm = (int16_t)lrintf(fmaxf(-32000.0f, fminf(32000.0f, (feetY + LOCALNAV_CLIFF) * 100.0f)));
        int32_t colTx[N]; int colIn[N];
        for (int ii = 0; ii < N; ++ii)
        {
            const int32_t mx = (int32_t)floorf(ox + ((float)ii + 0.5f) * CELL);
            colTx[ii] = (mx >= 0) ? mx / 16 : -((-mx + 15) / 16);
            colIn[ii] = (int)(mx - colTx[ii] * 16);
        }
        for (int jj = 0; jj < N; ++jj)
        {
            const int32_t mz = (int32_t)floorf(oz + ((float)jj + 0.5f) * CELL);
            const int32_t tz = (mz >= 0) ? mz / 16 : -((-mz + 15) / 16);
            const int rowOff = (int)(mz - tz * 16) * 16;
            int32_t lastTx = INT32_MIN;
            const TerrainHTile* tile = nullptr;
            for (int ii = 0; ii < N; ++ii)
            {
                if (colTx[ii] != lastTx) { lastTx = colTx[ii]; tile = TerrainHTileFor(terrainData, lastTx, tz); }
                s_terrHcm[(size_t)(jj * N + ii)] = tile->h[rowOff + colIn[ii]];
            }
        }
        const size_t sIdx = (size_t)((int)((start.m_Z - oz) / CELL) * N + (int)((start.m_X - ox) / CELL));
        const int16_t startTerr = (sIdx < s_terrHcm.size()) ? s_terrHcm[sIdx] : TERR_H_NONE;
        const bool onRaisedFloor = startTerr == TERR_H_NONE || (float)startTerr * 0.01f < feetY - 1.0f;
        const int16_t CLIFF_RISE_CM = 119;
        for (int jj = 0; jj < N; ++jj)
        for (int ii = 0; ii < N; ++ii)
        {
            const int16_t hc = s_terrHcm[(size_t)(jj * N + ii)];
            if (hc == TERR_H_NONE) continue;
            bool cliff = false;
            if (onRaisedFloor) cliff = hc > cliffCm;
            else
            {
                const int nb[4][2] = { { 1, 0 }, { -1, 0 }, { 0, 1 }, { 0, -1 } };
                for (const auto& d : nb)
                {
                    const int ni = ii + d[0], nj = jj + d[1];
                    if (ni < 0 || nj < 0 || ni >= N || nj >= N) continue;
                    const int16_t hn = s_terrHcm[(size_t)(nj * N + ni)];
                    if (hn != TERR_H_NONE && hc - hn > CLIFF_RISE_CM) { cliff = true; break; }
                }
            }
            if (cliff) blocked[(size_t)(jj * N + ii)] |= 8;
        }
    }

    phase(2);
    int si, sj, gi, gj;
    cellOf(start.m_X, start.m_Z, si, sj);
    if (si < 0 || sj < 0 || si >= N || sj >= N) return false;
    for (int dj = -1; dj <= 1; ++dj)
    for (int di = -1; di <= 1; ++di)
    {
        const int ni = si + di, nj = sj + dj;
        if (ni >= 0 && nj >= 0 && ni < N && nj < N)
        {
            uint8_t& cellB = blocked[(size_t)(nj * N + ni)];
            cellB = (di == 0 && dj == 0) ? 0 : (uint8_t)(cellB & 4);
        }
    }
    if (barrierClearRadius > 0.0f)
    {
        const int rc = (int)ceilf(barrierClearRadius / CELL);
        for (int dj = -rc; dj <= rc; ++dj)
        for (int di = -rc; di <= rc; ++di)
        {
            const int ni = si + di, nj = sj + dj;
            if (ni < 0 || nj < 0 || ni >= N || nj >= N || (float)(di * di + dj * dj) * CELL * CELL > barrierClearRadius * barrierClearRadius) continue;
            blocked[(size_t)(nj * N + ni)] &= (uint8_t)~4u;
        }
    }
    {
        const float gx = fmaxf(ox + CELL, fminf(ox + 2.0f * HALF - CELL, target.m_X));
        const float gz = fmaxf(oz + CELL, fminf(oz + 2.0f * HALF - CELL, target.m_Z));
        cellOf(gx, gz, gi, gj);
    }
    const float HEUR_W = 1.5f;
    auto heur = [&](int i, int j) {
        const float ax = fabsf((float)(i - gi)), az = fabsf((float)(j - gj));
        return HEUR_W * ((ax + az) + (1.41421f - 2.0f) * fminf(ax, az)); };
    typedef std::pair<float, int> QE;
    struct ReusableHeap : std::priority_queue<QE, std::vector<QE>, std::greater<QE>> { void reset() { c.clear(); } };
    static ReusableHeap open;
    open.reset();
    const int startC = sj * N + si, goalC = gj * N + gi;
    gcost[(size_t)startC] = 0.0f;
    open.push(QE(heur(si, sj), startC));
    int best = startC; float bestH = heur(si, sj); int expanded = 0;
    while (!open.empty())
    {
        const QE top = open.top(); open.pop();
        const int c = top.second, ci = c % N, cj = c / N;
        if (top.first - heur(ci, cj) > gcost[(size_t)c] + 1e-4f) continue;
        ++expanded;
        const float hc = heur(ci, cj);
        if (hc < bestH) { bestH = hc; best = c; }
        if (c == goalC) { best = c; break; }
        if (expanded >= LOCALNAV_N * LOCALNAV_N) break;
        for (int dj = -1; dj <= 1; ++dj)
        for (int di = -1; di <= 1; ++di)
        {
            if (di == 0 && dj == 0) continue;
            const int ni = ci + di, nj = cj + dj;
            if (ni < 0 || nj < 0 || ni >= N || nj >= N) continue;
            if (blocked[(size_t)(nj * N + ni)]) continue;
            if (di != 0 && dj != 0 && (blocked[(size_t)(cj * N + ni)] || blocked[(size_t)(nj * N + ci)])) continue;
            const float ng = gcost[(size_t)c] + ((di != 0 && dj != 0) ? 1.41421f : 1.0f);
            const int nc = nj * N + ni;
            if (ng < gcost[(size_t)nc]) { gcost[(size_t)nc] = ng; from[(size_t)nc] = c; open.push(QE(ng + heur(ni, nj), nc)); }
        }
    }
    if (outExpanded) *outExpanded = expanded;
    if (outReached) *outReached = (best == goalC);
    if (g_planSnapWanted)
    {
        g_planSnapWanted = false;
        g_planSnap.assign(blocked.begin(), blocked.end());
        g_planSnapStart = startC; g_planSnapGoal = goalC; g_planSnapBest = best;
        g_planSnapFeetY = feetY;
    }
    g_lnExpanded += (uint32_t)expanded;
    phase(3);
    if (best == startC) return false;

    std::vector<int> cells;
    for (int c = best; c != -1; c = from[(size_t)c]) cells.push_back(c);
    std::reverse(cells.begin(), cells.end());

    auto visible = [&](int a, int b) {
        const float ax = (float)(a % N) + 0.5f, az = (float)(a / N) + 0.5f;
        const float bx = (float)(b % N) + 0.5f, bz = (float)(b / N) + 0.5f;
        const float len = sqrtf((bx - ax) * (bx - ax) + (bz - az) * (bz - az));
        const int steps = (int)(len * 3.0f) + 1;
        for (int k = 1; k < steps; ++k)
        {
            const float t = (float)k / (float)steps;
            const int ci = (int)floorf(ax + (bx - ax) * t), cj = (int)floorf(az + (bz - az) * t);
            if (blocked[(size_t)(cj * N + ci)]) return false;
        }
        return true;
    };
    size_t k = 0;
    while (k + 1 < cells.size())
    {
        size_t far = k + 1;
        for (size_t m = cells.size() - 1; m > k + 1; --m)
            if (visible(cells[k], cells[m])) { far = m; break; }
        const int c = cells[far];
        outPath.push_back(Vector3(ox + ((float)(c % N) + 0.5f) * CELL, feetY, oz + ((float)(c / N) + 0.5f) * CELL));
        k = far;
    }
    phase(4);
    return !outPath.empty();
}

static void UpdateAIVehicle(size_t n, std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels,
    const TerrainData& terrainData, float deltaSec, const Vector3& playerPos);

struct LocalPlanJob
{
    uint32_t unit = 0; size_t placedIndex = 0;
    Vector3 start, target; float floorY = 0.0f; bool onRaisedFloor = false; bool allowRetry = false;
    std::vector<Vector3> path; bool planned = false, reached = false; int expanded = 0;
    bool floorWon = false, retryWon = false, retryFailed = false; uint64_t us = 0;
    bool snap = false;
    std::vector<PlanVehBox> vehBoxes; int ignoreVeh = -1;
};
static LocalPlanJob g_planJob;
static volatile int g_planJobState = 0;
static SceUID g_planJobSema = -1;
static const std::vector<ModelData>* g_planJobModels = nullptr;
static const std::vector<PlacedInstance>* g_planJobPlaced = nullptr;
static const TerrainData* g_planJobTerrain = nullptr;

static void RunLocalPlanJob(LocalPlanJob& j)
{
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    g_planSnapWanted = j.snap;
    j.planned = PlanLocalPath(j.start, j.target, *g_planJobModels, *g_planJobPlaced, *g_planJobTerrain,
                              j.placedIndex, j.path, &j.expanded, &j.reached,  false,  0.0f,
                              &j.vehBoxes, j.ignoreVeh);
    g_planSnapWanted = false;
    if ((!j.planned || !j.reached) && j.allowRetry && j.onRaisedFloor)
    {
        static std::vector<Vector3> s_floorPath;
        int e3 = 0; bool r3 = false;
        const Vector3 floorStart(j.start.m_X, j.floorY, j.start.m_Z);
        if (PlanLocalPath(floorStart, j.target, *g_planJobModels, *g_planJobPlaced, *g_planJobTerrain,
                          j.placedIndex, s_floorPath, &e3, &r3,  true,  3.0f,
                          &j.vehBoxes, j.ignoreVeh) && r3)
        {
            j.path.swap(s_floorPath); j.planned = true; j.reached = true; j.expanded += e3; j.floorWon = true;
        }
    }
    if (j.planned && !j.reached && j.allowRetry)
    {
        static std::vector<Vector3> s_retryPath;
        int e2 = 0; bool r2 = false;
        if (PlanLocalPath(j.start, j.target, *g_planJobModels, *g_planJobPlaced, *g_planJobTerrain,
                          j.placedIndex, s_retryPath, &e2, &r2,  true,  0.0f,
                          &j.vehBoxes, j.ignoreVeh) && r2)
        {
            j.path.swap(s_retryPath); j.reached = true; j.expanded += e2; j.retryWon = true;
        }
        else j.retryFailed = true;
    }
    j.us = sceKernelGetProcessTimeWide() - t0;
}

static int LocalPlanThreadMain(SceSize, void*)
{
    for (;;)
    {
        sceKernelWaitSema(g_planJobSema, 1, nullptr);
        if (g_planJobState != 1) continue;
        __sync_synchronize();
        RunLocalPlanJob(g_planJob);
        __sync_synchronize();
        g_planJobState = 2;
    }
    return 0;
}

static bool StartLocalPlanWorker()
{
    if (g_planJobSema >= 0) return true;
    g_planJobSema = sceKernelCreateSema("localplan_sema", 0, 0, 1, nullptr);
    const SceUID t = sceKernelCreateThread("localplan_worker", LocalPlanThreadMain, 0x10000100 + 20, 0x10000, 0, SCE_KERNEL_CPU_MASK_USER_2, nullptr);
    if (g_planJobSema < 0 || t < 0)
    {
        checkpointf("M456 local plan worker FAILED (sema 0x%08x thread 0x%08x)", (unsigned)g_planJobSema, (unsigned)t);
        g_planJobSema = -1;
        return false;
    }
    sceKernelStartThread(t, 0, nullptr);
    checkpoint("M456 local plan worker started");
    return true;
}

