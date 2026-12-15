#include "port_state.h"
#include "ai_aim.h"
#include "respawn.h"

static std::vector<float> g_respawnVehDeathT;
static std::vector<float> g_respawnAiDeathT;
static float g_respawnMaxVehWait = -1.0f, g_respawnMaxAiWait = -1.0f;
static uint32_t g_respawnVehDeaths = 0, g_respawnVehSpawns = 0, g_respawnAiDeaths = 0, g_respawnAiSpawns = 0;
static int   g_respawnStep = 0;
static float g_respawnMovedT = -1.0f;
static int   g_respawnMovedVeh = -1;

static void RespawnPadOf(size_t vi, const char** pad, float* auth)
{
    *pad = "-"; *auth = -1.0f;
    if (vi >= g_vehicles.size()) return;
    const int sp = g_vehicles[vi].spawn;
    if (sp >= 0 && (size_t)sp < g_vehicleSpawns.size())
    { *pad = g_vehicleSpawns[(size_t)sp].name.c_str(); *auth = g_vehicleSpawns[(size_t)sp].spawnTime; }
}

void RespawnNoteVehicleDeath(size_t vi)
{
    if (!g_respawnDbg) return;
    if (g_respawnVehDeathT.size() < g_vehicles.size()) g_respawnVehDeathT.resize(g_vehicles.size(), -1.0f);
    if (vi >= g_vehicles.size()) return;
    g_respawnVehDeathT[vi] = g_aiClock; ++g_respawnVehDeaths;
    const char* pad; float auth; RespawnPadOf(vi, &pad, &auth);
    checkpointf("RESPAWN veh dead t=%.2f f=%u #%u \"%s\" team %d pad \"%s\" authored SpawnTime %.1f s",
                g_aiClock, (unsigned)(g_aiClock * 30.0f), (unsigned)vi, g_vehicles[vi].cls.c_str(),
                g_vehicles[vi].team, pad, auth);
}

void RespawnNoteVehicleSpawned(int vi)
{
    if (!g_respawnDbg || vi < 0 || (size_t)vi >= g_vehicles.size()) return;
    if (g_respawnVehDeathT.size() < g_vehicles.size()) g_respawnVehDeathT.resize(g_vehicles.size(), -1.0f);
    ++g_respawnVehSpawns;
    float wait = -1.0f;
    if ((size_t)vi < g_respawnVehDeathT.size() && g_respawnVehDeathT[(size_t)vi] >= 0.0f)
        wait = g_aiClock - g_respawnVehDeathT[(size_t)vi];
    if (wait > g_respawnMaxVehWait) g_respawnMaxVehWait = wait;
    g_respawnVehDeathT[(size_t)vi] = -1.0f;
    const char* pad; float auth; RespawnPadOf((size_t)vi, &pad, &auth);
    auto dit = g_vehicleClassDefs.find(g_vehicles[(size_t)vi].cls);
    const float landT = (dit != g_vehicleClassDefs.end()) ? dit->second.landingTime : 0.0f;
    checkpointf("RESPAWN veh up t=%.2f f=%u #%d \"%s\" team %d pad \"%s\" death->back %.2f s "
                "(authored SpawnTime %.1f - flyer LandingTime %.1f = %.1f s)",
                g_aiClock, (unsigned)(g_aiClock * 30.0f), vi, g_vehicles[(size_t)vi].cls.c_str(),
                g_vehicles[(size_t)vi].team, pad, wait, auth, landT, auth - landT);
}

void RespawnNoteAiDeath(size_t aiIndex)
{
    if (!g_respawnDbg || aiIndex >= g_aiUnits.size()) return;
    if (g_respawnAiDeathT.size() < g_aiUnits.size()) g_respawnAiDeathT.resize(g_aiUnits.size(), -1.0f);
    g_respawnAiDeathT[aiIndex] = g_aiClock; ++g_respawnAiDeaths;
    const AIUnitState& au = g_aiUnits[aiIndex];
    checkpointf("RESPAWN ai dead t=%.2f f=%u u%u team %d (corpse delay %.2f s, wave cycle %d)",
                g_aiClock, (unsigned)(g_aiClock * 30.0f), (unsigned)aiIndex, au.homeTeam,
                au.deathAnimTimer, au.spawnCycle);
}

void RespawnNoteAiAlive(size_t aiIndex)
{
    if (!g_respawnDbg || aiIndex >= g_aiUnits.size()) return;
    if (g_respawnAiDeathT.size() <= aiIndex || g_respawnAiDeathT[aiIndex] < 0.0f) return;
    const float wait = g_aiClock - g_respawnAiDeathT[aiIndex];
    g_respawnAiDeathT[aiIndex] = -1.0f;
    ++g_respawnAiSpawns;
    if (wait > g_respawnMaxAiWait) g_respawnMaxAiWait = wait;
    checkpointf("RESPAWN ai up t=%.2f f=%u u%u team %d death->respawn %.2f s",
                g_aiClock, (unsigned)(g_aiClock * 30.0f), (unsigned)aiIndex, g_aiUnits[aiIndex].homeTeam, wait);
}

bool g_aiBoardDbg = false;
bool g_aiBoardOldDbg = false;
std::vector<float> g_aiBoardSpawnT;
std::vector<char>  g_aiBoardTaken;

void AiBoardNoteSpawn(int vi)
{
    if (!g_aiBoardDbg || vi < 0 || (size_t)vi >= g_vehicles.size()) return;
    if (g_aiBoardSpawnT.size() < g_vehicles.size()) g_aiBoardSpawnT.resize(g_vehicles.size(), -1.0f);
    if (g_aiBoardTaken.size() < g_vehicles.size()) g_aiBoardTaken.resize(g_vehicles.size(), 0);
    g_aiBoardSpawnT[(size_t)vi] = g_aiClock;
    g_aiBoardTaken[(size_t)vi] = 0;
}

void AiBoardNoteAllSpawned()
{
    g_aiBoardSpawnT.assign(g_vehicles.size(), g_aiClock);
    g_aiBoardTaken.assign(g_vehicles.size(), 0);
}

bool g_aiBoardHoldDbg = false;
int  g_aiBoardHoldRefusals = 0;

float PointSegDistXZ(const Vector3& p, const Vector3& a, const Vector3& b)
{
    const float abx = b.m_X - a.m_X, abz = b.m_Z - a.m_Z;
    const float l2 = abx * abx + abz * abz;
    float t = (l2 > 1.0e-6f) ? ((p.m_X - a.m_X) * abx + (p.m_Z - a.m_Z) * abz) / l2 : 0.0f;
    t = fmaxf(0.0f, fminf(1.0f, t));
    const float dx = p.m_X - (a.m_X + abx * t), dz = p.m_Z - (a.m_Z + abz * t);
    return sqrtf(dx * dx + dz * dz);
}

bool g_laatCrewDbg = false;
bool g_laatCrewOldDbg = false;
unsigned g_laatCrewGate[8] = { 0 };
unsigned g_laatCrewShots[3] = { 0 };
unsigned g_laatCrewBoards = 0;
unsigned g_laatCrewProbe = 0;
unsigned g_laatCrewShotLines = 0;

static bool LaatCrewClass(const VehicleClassDef& d) { return d.IsFlyer() && d.gunSeats.size() >= 2; }

bool g_seatGunDbg = false;
bool g_seatGunOldDbg = false;
float g_seatGunGunSec = 0.0f;
unsigned g_seatGunThinks = 0, g_seatGunCandVeh = 0, g_seatGunAcqVeh = 0, g_seatGunAcq = 0, g_seatGunShots = 0;

void SeatGunInstrument(float dt)
{
    if (!g_seatGunDbg) return;
    static float sNext = 30.0f;
    (void)dt;
    if (g_aiClock < sNext) return;
    sNext = g_aiClock + 30.0f;
    const float mins = g_seatGunGunSec / 60.0f;
    checkpointf("SEATGUN t=%.0f gunner-sec %.1f thinks %u | vehicle candidates %u, vehicle targets %u | targets acquired %u | shots %u (%.1f per gunner-min)",
                g_aiClock, g_seatGunGunSec, g_seatGunThinks, g_seatGunCandVeh, g_seatGunAcqVeh, g_seatGunAcq,
                g_seatGunShots, mins > 0.0001f ? (float)g_seatGunShots / mins : 0.0f);
}

void LaatCrewInstrument(float dt, const std::vector<PlacedInstance>& placedRef)
{
    if (!g_laatCrewDbg) return;
    (void)dt;
    static float sNext = 5.0f;
    if (g_aiClock < sNext) return;
    sNext = g_aiClock + 5.0f;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (v.isTurret || v.isRemoteTerminal || !v.alive) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || !LaatCrewClass(dit->second)) continue;
        const size_t nSeats = std::min(dit->second.gunSeats.size(), (size_t)MAX_GUN_SEATS);
        std::string seats;
        char buf[32];
        for (size_t g = 0; g < nSeats; ++g)
        {
            if (v.gunner[g] == -1) snprintf(buf, sizeof buf, " s%u empty", (unsigned)(g + 1));
            else if (v.gunner[g] == -2) snprintf(buf, sizeof buf, " s%u player", (unsigned)(g + 1));
            else snprintf(buf, sizeof buf, " s%u ai%u", (unsigned)(g + 1), (unsigned)v.gunner[g]);
            seats += buf;
        }
        const Vector3& vp = (v.placedIndex < placedRef.size()) ? placedRef[v.placedIndex].position : Vector3(0, 0, 0);
        int near50 = 0, near100 = 0, claims = 0;
        for (const AIUnitState& u : g_aiUnits)
        {
            if (u.life != AI_LIFE_ALIVE || u.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& up = placedRef[u.placedIndex];
            if (up.team != v.team || up.inVehicle) continue;
            const float dx = up.position.m_X - vp.m_X, dz = up.position.m_Z - vp.m_Z;
            const float d2 = dx * dx + dz * dz;
            if (d2 <= 2500.0f) ++near50;
            if (d2 <= 10000.0f) ++near100;
            if (u.vehicleClaim == (int)vi) ++claims;
        }
        checkpointf("LAATCREW t=%.1f #%u \"%s\" team %d fly %d pilot %d gunner%s | on foot 50m %d 100m %d (claiming %d) | gun shots t1 %u t2 %u | refusals alive/team %u hold %u full %u combat %u nearer %u far %u | gun boardings %u",
                    g_aiClock, (unsigned)vi, v.cls.c_str(), v.team, v.flyState, v.pilot, seats.c_str(),
                    near50, near100, claims, g_laatCrewShots[1], g_laatCrewShots[2],
                    g_laatCrewGate[0], g_laatCrewGate[1], g_laatCrewGate[2], g_laatCrewGate[3],
                    g_laatCrewGate[4], g_laatCrewGate[5], g_laatCrewBoards);
    }
}

bool g_board3Dbg = false;
float g_board3Stuck[3] = { 0.0f, 0.0f, 0.0f };
unsigned g_board3Boards[3] = { 0, 0, 0 };

namespace {
struct B3Sample { Vector3 pos; float moved = 0.0f; float dist = 0.0f; int sec = -1; };
std::unordered_map<int, B3Sample> s_b3;
}

void Board3Instrument(float dt, const std::vector<PlacedInstance>& placedRef)
{
    if (!g_board3Dbg) return;
    (void)dt;
    const int sec = (int)g_aiClock;
    for (size_t n = 0; n < g_aiUnits.size(); ++n)
    {
        const AIUnitState& au = g_aiUnits[n];
        auto it = s_b3.find((int)n);
        if (au.vehicleClaim < 0 || au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size())
        { if (it != s_b3.end()) s_b3.erase(it); continue; }
        const size_t vi = (size_t)au.vehicleClaim;
        if (vi >= g_vehicles.size()) continue;
        const VehicleState& v = g_vehicles[vi];
        const PlacedInstance& up = placedRef[au.placedIndex];
        if (it == s_b3.end())
        { B3Sample s; s.pos = up.position; s.sec = sec; s_b3[(int)n] = s; continue; }
        B3Sample& s = it->second;
        if (s.sec == sec) continue;
        const float mdx = up.position.m_X - s.pos.m_X, mdz = up.position.m_Z - s.pos.m_Z;
        s.moved = sqrtf(mdx * mdx + mdz * mdz);
        s.pos = up.position;
        s.sec = sec;
        if (v.placedIndex < placedRef.size())
        {
            const Vector3& vp = placedRef[v.placedIndex].position;
            const float dx = vp.m_X - up.position.m_X, dy = vp.m_Y - up.position.m_Y, dz = vp.m_Z - up.position.m_Z;
            s.dist = sqrtf(dx * dx + dy * dy + dz * dz);
        }
        const int tm = (up.team >= 1 && up.team <= 2) ? up.team : 0;
        if (s.moved < 0.3f && s.dist < 15.0f) g_board3Stuck[tm] += 1.0f;
    }
    static float sNextList = 5.0f, sNextTally = 60.0f;
    if (g_aiClock >= sNextList)
    {
        sNextList = g_aiClock + 5.0f;
        for (size_t n = 0; n < g_aiUnits.size(); ++n)
        {
            const AIUnitState& au = g_aiUnits[n];
            auto it = s_b3.find((int)n);
            if (it == s_b3.end() || au.vehicleClaim < 0 || au.placedIndex >= placedRef.size()) continue;
            const VehicleState& v = g_vehicles[(size_t)au.vehicleClaim];
            const Vector3& up = placedRef[au.placedIndex].position;
            const Vector3 vp = v.placedIndex < placedRef.size() ? placedRef[v.placedIndex].position : Vector3(0, 0, 0);
            std::string hp; for (size_t k = au.navPathIndex; k < au.navPath.size() && k < au.navPathIndex + 6; ++k) { hp += std::to_string(au.navPath[k]); hp += " "; }
            checkpointf("BOARD3 t=%.0f u%u [%s] walk \"%s\" d=%.1f moved=%.2f claim=%.1f stall=%.1f pilot %d gun0 %d | at (%.1f,%.1f,%.1f) veh (%.1f,%.1f,%.1f) path %u/%u [%s] goalCp %d",
                        g_aiClock, (unsigned)n, placedRef[au.placedIndex].unitClass.c_str(), v.cls.c_str(),
                        it->second.dist, it->second.moved, au.vehicleClaimSec, au.claimStallSec,
                        v.pilot, v.gunner[0], up.m_X, up.m_Y, up.m_Z, vp.m_X, vp.m_Y, vp.m_Z,
                        (unsigned)au.navPathIndex, (unsigned)au.navPath.size(), hp.c_str(), au.navPathGoalCp);
        }
    }
    if (g_aiClock >= sNextTally)
    {
        sNextTally = g_aiClock + 60.0f;
        checkpointf("BOARD3 t=%.0f stuck-at-hull s: team1 %.1f team2 %.1f | boards: team1 %u team2 %u (walking %u)",
                    g_aiClock, g_board3Stuck[1], g_board3Stuck[2], g_board3Boards[1], g_board3Boards[2], (unsigned)s_b3.size());
    }
}

void AiBoardInstrument(float dt)
{
    if (!g_aiBoardDbg) return;
    if (g_aiClock > 60.0f) return;
    static int sLastStep = -1;
    const int s = (int)g_aiClock;
    if (s % 5 != 0 || s == sLastStep) return;
    sLastStep = s;
    (void)dt;
    int free1 = 0, free2 = 0, occ1 = 0, occ2 = 0;
    for (const VehicleState& v : g_vehicles)
    {
        if (v.isTurret || v.isRemoteTerminal || !v.alive) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || !dit->second.IsFlyer()) continue;
        if (v.pilot == -1) { if (v.team == 1) ++free1; else if (v.team == 2) ++free2; }
        else { if (v.team == 1) ++occ1; else if (v.team == 2) ++occ2; }
    }
    checkpointf("AIBOARD t=%.1f free flyers: team1 %d (piloted %d) team2 %d (piloted %d)",
                g_aiClock, free1, occ1, free2, occ2);
    if (g_aiBoardHoldDbg)
    {
        static bool s_holdDone = false;
        static int  s_holdVeh = -1;
        if (!s_holdDone && g_aiClock >= 25.0f && g_aiClock <= 120.0f)
        {
            for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
            {
                VehicleState& v = g_vehicles[vi];
                if (v.isTurret || v.isRemoteTerminal || !v.alive || v.pilot != -1 || v.team != 1) continue;
                if (v.reservedForPlayer) continue;
                auto dit = g_vehicleClassDefs.find(v.cls);
                if (dit == g_vehicleClassDefs.end() || !dit->second.IsFlyer()) continue;
                v.holdForPlayerUntil = g_aiClock + 30.0f; s_holdVeh = (int)vi; s_holdDone = true;
                checkpointf("AIBOARD hold test t=%.2f: #%d \"%s\" held for the player until t=%.2f (T1d EntitySoldier::ExitVehicle's ReserveForPlayer(30.0f); the player's own exit is not driven headlessly)",
                            g_aiClock, (int)vi, v.cls.c_str(), v.holdForPlayerUntil);
                break;
            }
            if (!s_holdDone) { checkpointf("AIBOARD hold test t=%.2f: no free unreserved REP flyer yet", g_aiClock); }
        }
        if (s_holdVeh >= 0 && (size_t)s_holdVeh < g_vehicles.size())
        {
            const VehicleState& v = g_vehicles[(size_t)s_holdVeh];
            if (v.pilot != -1 && v.holdForPlayerUntil > g_aiClock)
                checkpointf("AIBOARD hold test t=%.2f: \"%s\" was boarded while held (pilot %d)", g_aiClock, v.cls.c_str(), v.pilot);
        }
    }
}

void RespawnInstrument(float dt, std::vector<PlacedInstance>& placedRef)
{
    if (!g_respawnDbg) return;
    (void)dt;
    const float t = g_aiClock;
    if (g_respawnVehDeathT.size() < g_vehicles.size()) g_respawnVehDeathT.resize(g_vehicles.size(), -1.0f);
    if (g_respawnAiDeathT.size() < g_aiUnits.size()) g_respawnAiDeathT.resize(g_aiUnits.size(), -1.0f);
    const bool drive = g_spaceAssaultOn;

    if (drive && g_respawnStep == 0 && t >= 20.0f)
    {
        g_respawnStep = 1;
        for (size_t i = 0; i < g_vehicles.size(); ++i)
        {
            const VehicleState& v = g_vehicles[i];
            if (!v.alive || v.team != 1 || v.isTurret || v.spawn < 0) continue;
            if (v.cls.find("vwing") == std::string::npos) continue;
            checkpointf("RESPAWN act t=%.2f destroying #%u \"%s\" on pad \"%s\" (the real damage path)",
                        t, (unsigned)i, v.cls.c_str(), g_vehicleSpawns[(size_t)v.spawn].name.c_str());
            ApplyDamageToVehicle(i, g_vehicles[i].hitPoints + 1.0f, placedRef, "respawn-test");
            break;
        }
    }
    if (drive && g_respawnStep == 1 && t >= 45.0f)
    {
        g_respawnStep = 2;
        for (size_t i = 0; i < g_vehicles.size(); ++i)
        {
            const VehicleState& v = g_vehicles[i];
            if (!v.alive || v.team != 1 || v.isTurret || v.spawn < 0) continue;
            if (v.cls.find("arc170") == std::string::npos) continue;
            checkpointf("RESPAWN act t=%.2f destroying #%u \"%s\" on pad \"%s\" (the real damage path)",
                        t, (unsigned)i, v.cls.c_str(), g_vehicleSpawns[(size_t)v.spawn].name.c_str());
            ApplyDamageToVehicle(i, g_vehicles[i].hitPoints + 1.0f, placedRef, "respawn-test");
            break;
        }
    }
    if (drive && g_respawnStep == 2 && t >= 90.0f)
    {
        g_respawnStep = 3;
        for (size_t i = 0; i < g_vehicles.size(); ++i)
        {
            VehicleState& v = g_vehicles[i];
            if (!v.alive || v.team != 1 || v.isTurret || v.spawn < 0 || v.pilot != -1) continue;
            if (v.placedIndex >= placedRef.size()) continue;
            g_respawnMovedVeh = (int)i; g_respawnMovedT = t;
            placedRef[v.placedIndex].position.m_Y += 300.0f;
            checkpointf("RESPAWN act t=%.2f #%u \"%s\" (pad \"%s\") moved 300 m up while ALIVE and empty - "
                        "the pad's single slot is still occupied; does it ever put a ship back?",
                        t, (unsigned)i, v.cls.c_str(), g_vehicleSpawns[(size_t)v.spawn].name.c_str());
            break;
        }
    }
    if (drive && g_respawnStep == 3 && t >= 130.0f)
    {
        g_respawnStep = 4;
        int k[3] = { 0, 0, 0 };
        for (size_t i = 0; i < g_aiUnits.size(); ++i)
        {
            AIUnitState& au = g_aiUnits[i];
            if (au.homeTeam < 1 || au.homeTeam > 2 || au.life != AI_LIFE_ALIVE) continue;
            if (au.placedIndex >= placedRef.size() || placedRef[au.placedIndex].team < 0) continue;
            if (k[au.homeTeam] >= 5) continue;
            ++k[au.homeTeam];
            checkpointf("RESPAWN act t=%.2f killing AI u%u team %d (the real damage path)", t, (unsigned)i, au.homeTeam);
            g_damageByAi = -2; g_damageByPlayer = false; g_damageSource = "respawn-test";
            ApplyDamageToAIUnit(i, 1.0e6f, placedRef);
            if (k[1] >= 5 && k[2] >= 5) break;
        }
    }
    static int s_lastCensus = -1;
    const int bucket = (int)(t / 10.0f);
    if (bucket > s_lastCensus)
    {
        s_lastCensus = bucket;
        int noShip = 0, pads = 0, out = 0;
        for (const VehicleSpawnState& sp : g_vehicleSpawns)
        {
            const int owner = (sp.cp >= 0) ? g_commandPosts[(size_t)sp.cp].team : sp.fixedTeam;
            if (owner < 1 || owner > 2) continue;
            if (sp.vehicleForTeam[owner] < 0) continue;
            ++pads;
            if (sp.active < 0) { ++noShip; continue; }
            const VehicleState& v = g_vehicles[(size_t)sp.active];
            ++out;
            if (!v.alive || v.placedIndex >= placedRef.size()) { ++noShip; continue; }
            const PlacedInstance& pi = placedRef[v.placedIndex];
            const float dx = pi.position.m_X - sp.position.m_X, dy = pi.position.m_Y - sp.position.m_Y, dz = pi.position.m_Z - sp.position.m_Z;
            if (sqrtf(dx * dx + dy * dy + dz * dz) > 100.0f) ++noShip;
        }
        int dying = 0, over30 = 0;
        int dyingTeam[3] = { 0, 0, 0 };
        for (size_t i = 0; i < g_aiUnits.size(); ++i)
        {
            if (g_aiUnits[i].life != AI_LIFE_DYING) continue;
            ++dying;
            if (g_aiUnits[i].homeTeam >= 1 && g_aiUnits[i].homeTeam <= 2) ++dyingTeam[g_aiUnits[i].homeTeam];
            if (i < g_respawnAiDeathT.size() && g_respawnAiDeathT[i] >= 0.0f && t - g_respawnAiDeathT[i] > 30.0f) ++over30;
        }
        checkpointf("RESPAWN census t=%.2f f=%u pads %d (out %d, NO SHIP %d) | ai dying %d (t1 %d t2 %d) dead>30s %d | "
                    "max death->respawn veh %.2f s soldier %.2f s | veh deaths %u spawns %u ai deaths %u respawns %u",
                    t, (unsigned)(t * 30.0f), pads, out, noShip, dying, dyingTeam[1], dyingTeam[2], over30,
                    g_respawnMaxVehWait, g_respawnMaxAiWait, g_respawnVehDeaths, g_respawnVehSpawns,
                    g_respawnAiDeaths, g_respawnAiSpawns);
        for (int tm = 1; tm <= 2; ++tm)
            checkpointf("RESPAWN gate t=%.2f team %d tickets %d alive %d cap %d cycle %d | passed %u "
                        "refused ticket %u wave %u cap %u",
                        t, tm, TeamTicketsLeft(tm), TeamAliveForSpawnGate(tm), g_aiAliveCap,
                        g_spawnClock[tm].cycleIndex, g_spawnRefuse[tm][0], g_spawnRefuse[tm][1],
                        g_spawnRefuse[tm][2], g_spawnRefuse[tm][3]);
        if (g_respawnMovedVeh >= 0)
        {
            const VehicleState& mv = g_vehicles[(size_t)g_respawnMovedVeh];
            const VehicleSpawnState& msp = g_vehicleSpawns[(size_t)mv.spawn];
            checkpointf("RESPAWN moved t=%.2f #%d alive %d pad active %d moved-away for %.1f s",
                        t, g_respawnMovedVeh, (int)mv.alive, msp.active, t - g_respawnMovedT);
        }
    }
}

void VehSpawnInstrument(float dt, const std::vector<PlacedInstance>& placedRef)
{
    if (!g_vehSpawnDbg) return;
    static float s_t = 0.0f;
    static int s_lastBucket = -1;
    s_t += dt;
    const int bucket = (int)(s_t / 5.0f);
    if (bucket == s_lastBucket) return;
    s_lastBucket = bucket;
    int pads = 0, anyOnPad = 0, sumOnPad = 0;
    float emptySec = 0.0f;
    for (size_t si = 0; si < g_vehicleSpawns.size(); ++si)
    {
        const VehicleSpawnState& sp = g_vehicleSpawns[si];
        const int owner = (sp.cp >= 0) ? g_commandPosts[(size_t)sp.cp].team : sp.fixedTeam;
        if (owner < 1 || owner > 2) continue;
        const char* cls = "-";
        for (const VehicleState& v : g_vehicles)
            if (v.spawn == (int)si && v.homeTeam == owner) { cls = v.cls.c_str(); break; }
        if (strcmp(cls, "-") == 0) continue;
        ++pads;
        int tracked = 0, onPad = 0, heldBy = -1;
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& v = g_vehicles[vi];
            if (v.spawn != (int)si || v.isTurret || !v.alive || v.placedIndex >= placedRef.size()) continue;
            ++tracked;
            const PlacedInstance& pi = placedRef[v.placedIndex];
            const float dx = pi.position.m_X - sp.position.m_X, dy = pi.position.m_Y - sp.position.m_Y, dz = pi.position.m_Z - sp.position.m_Z;
            const float lx = dx * cosf(-2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W)) - dz * sinf(-2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W));
            const float lz = dx * sinf(-2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W)) + dz * cosf(-2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W));
            const bool inBox = fabsf(lx) <= sp.regionHalfX + 1.0f && fabsf(lz) <= sp.regionHalfZ + 1.0f
                               && (sp.regionHalfY > 0.0f ? fabsf(dy) <= sp.regionHalfY + 1.0f : fabsf(dy) <= 6.0f);
            if (inBox) { ++onPad; if (heldBy < 0) heldBy = (int)vi; }
        }
        const int want = g_spawnCountOld ? 1 : sp.spawnCount;
        const char* why = (tracked >= want) ? "full" : (heldBy >= 0) ? "region" : "wait";
        char held[32] = {};
        if (heldBy >= 0 && tracked < want) snprintf(held, sizeof(held), " hull#%d", heldBy);
        if (onPad > 0) { ++anyOnPad; sumOnPad += onPad; emptySec += 0.0f; } else emptySec += 5.0f;
        checkpointf("VEHSPAWN t=%.1f pad \"%s\" team %d \"%s\" tracked %d/%d onpad %d | timer %.2f trigger %d why %s%s ETA %.2f",
                    s_t, sp.name.c_str(), owner, cls, tracked, want, onPad, sp.respawnClock, (int)sp.spawnTrigger,
                    why, held, (heldBy < 0 && tracked < want) ? fmaxf(0.0f, sp.respawnClock) : 0.0f);
    }
    checkpointf("VEHSPAWN census t=%.1f pads %d with-a-hull-on-pad %d mean-on-pad %.2f empty-pad-sec %.0f (%.2f min)",
                s_t, pads, anyOnPad, pads > 0 ? (float)sumOnPad / (float)pads : 0.0f, emptySec, emptySec / 60.0f);
}
