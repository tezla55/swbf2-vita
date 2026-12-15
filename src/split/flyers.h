static uint64_t g_flyGroundUs = 0; static uint32_t g_flyGroundN = 0;

static Vector3 V3Norm(const Vector3& a) { const float l = sqrtf(Vec3Dot(a, a)); return l > 1e-6f ? Vec3Scale(a, 1.0f / l) : a; }
static Vector3 V3RotAxis(const Vector3& v, const Vector3& axis, float ang)
{
    const float c = cosf(ang), s = sinf(ang);
    const Vector3 k = Vec3Cross(axis, v);
    return Vec3Add(Vec3Add(Vec3Scale(v, c), Vec3Scale(k, s)), Vec3Scale(axis, Vec3Dot(axis, v) * (1.0f - c)));
}
static Vector4 QuatFromRows(const Vector3& R, const Vector3& U, const Vector3& F)
{
    const float m00 = R.m_X, m01 = U.m_X, m02 = F.m_X, m10 = R.m_Y, m11 = U.m_Y, m12 = F.m_Y, m20 = R.m_Z, m21 = U.m_Z, m22 = F.m_Z;
    const float tr = m00 + m11 + m22;
    float x, y, z, w;
    if (tr > 0.0f) { const float s = sqrtf(tr + 1.0f) * 2.0f; w = 0.25f * s; x = (m21 - m12) / s; y = (m02 - m20) / s; z = (m10 - m01) / s; }
    else if (m00 > m11 && m00 > m22) { const float s = sqrtf(1.0f + m00 - m11 - m22) * 2.0f; w = (m21 - m12) / s; x = 0.25f * s; y = (m01 + m10) / s; z = (m02 + m20) / s; }
    else if (m11 > m22) { const float s = sqrtf(1.0f + m11 - m00 - m22) * 2.0f; w = (m02 - m20) / s; x = (m01 + m10) / s; y = 0.25f * s; z = (m12 + m21) / s; }
    else { const float s = sqrtf(1.0f + m22 - m00 - m11) * 2.0f; w = (m10 - m01) / s; x = (m02 + m20) / s; y = (m12 + m21) / s; z = 0.25f * s; }
    return Vector4(x, y, z, w);
}
static float Clamp01(float x) { return x < 0.0f ? 0.0f : (x > 1.0f ? 1.0f : x); }
static bool g_flyPauseOldDbg = false;
struct SpeedAiStats
{
    unsigned cand = 0, tgt = 0, shots0 = 0, shots1 = 0;
    unsigned passFrames = 0; float passMax = 0.0f;
    float atatY = 0.0f, atatGnd = 0.0f, atatBodyY = 0.0f, atatHull = 0.0f;
    void dump(const char* why)
    {
        checkpointf("SPEEDERAI %s: ATAT candidate %u, chosen %u, shots section0 %u section1 %u | pass-through frames %u (longest %.2f m)",
                    why, cand, tgt, shots0, shots1, passFrames, passMax);
        checkpointf("SPEEDERAI %s: ATAT hull y %.1f, ground %.1f, body aim point y %.1f (%.1f m above the origin), hullRadius %.1f",
                    why, atatY, atatGnd, atatBodyY, atatBodyY - atatY, atatHull);
    }
};
static bool g_speedAiDbg = false;
static SpeedAiStats g_speedAi;
static float g_speedAiLogT = 0.0f;
static bool IsAtAtClass(const std::string& cls) { return LowerStr(cls).find("atat") != std::string::npos; }
static bool g_speedAiOldAimDbg = false;
static bool g_speedAiNoAttackDbg = false;
static bool g_flyStrafeOldDbg = false;
static bool g_aiTakeoffOldDbg = false;
static bool g_aiTakeoffDbg = false;
struct AiTakeoffRec
{
    float elapsed = -1.0f;
    float takeoffT = -1.0f, flyT = -1.0f, leftT = -1.0f;
    Vector3 from;
    bool haveFrom = false, loggedTakeoff = false, loggedFly = false, loggedLeft = false;
};
static std::map<size_t, AiTakeoffRec> s_aiTakeoff;
static bool g_flyerNavOldDbg = false;
static bool g_flyerNavDbg = false;
struct FlyerNavRec
{
    int   pilot = -1;
    unsigned rid = 0;
    float age = 0.0f;
    float liftAge = -1.0f, offAge = -1.0f;
    float runM = 0.0f;
    unsigned clips = 0; float clipMax = 0.0f;
    float stuckSec = 0.0f, sampleT = 0.0f;
    float flySec = 0.0f;
    Vector3 samplePos;
    float speedMax = 0.0f, logT = 0.0f;
};
static std::map<size_t, FlyerNavRec> s_flyerNav;
static unsigned g_flyerNavSerial = 0;
static bool g_flyerHullDbg = false;
static int  g_flyerHullMode = 0;
static bool g_flyerBounceDbg = false;
struct FlyerHullRec
{
    int   pilot = -1;
    unsigned rid = 0;
    float age = 0.0f, logT = 0.0f;
    unsigned penBelow = 0, penAbove = 0;
    float penMax = 0.0f;
    unsigned deepFrames = 0; float deepMax = 0.0f;
    float flySec = 0.0f, stuckSec = 0.0f;
    float stuckRun = 0.0f, sampleT = 0.0f;
    unsigned stuckRuns3 = 0;
    std::string blk;
    Vector3 samplePos;
    unsigned swHits = 0, pushFrames = 0, blends = 0;
    float holdSec = 0.0f;
};
static std::map<size_t, FlyerHullRec> s_flyerHull;
static unsigned g_flyerHullSerial = 0;
static bool g_flyHullDbg = false;
static bool g_flyHullOldDbg = false;
struct FlyHullHist { float t; Vector3 pos, f; float trn, pit, thr; };
struct FlyHullRec2
{
    int pilot = -1;
    unsigned rid = 0;
    float age = 0.0f, flySec = 0.0f, logT = 0.0f;
    unsigned frames[5] = { 0, 0, 0, 0, 0 };
    unsigned episodes[5] = { 0, 0, 0, 0, 0 };
    std::map<size_t, float> lastHit;
    std::vector<FlyHullHist> hist;
};
static std::map<size_t, FlyHullRec2> s_flyHull2;
static unsigned g_flyHullSerial = 0;
static const char* kFlyHullBody[5] = { "frigate", "capital", "asteroid", "hangar", "static" };
static int FlyHullBodyClass(const std::string& modelName)
{
    const std::string n = LowerStr(modelName);
    if (n.find("frig") != std::string::npos || n.find("fedcruiser") != std::string::npos) return 0;
    if (n.find("asteroid") != std::string::npos || n.find("rock") != std::string::npos) return 2;
    if (n.find("_cap") != std::string::npos || n.find("cap1") != std::string::npos ||
        n.find("cap2") != std::string::npos || n.find("assaultship") != std::string::npos ||
        n.find("cruiser") != std::string::npos) return 1;
    if (n.find("hall") != std::string::npos || n.find("hangar") != std::string::npos ||
        n.find("bay") != std::string::npos) return 3;
    return 4;
}
static bool g_arcTakeoffDbg = false;
static bool g_arcTakeoffOldDbg = false;
struct ArcTakeoffRec
{
    bool  live = false;
    int   pilot = -1;
    unsigned id = 0;
    float t = 0.0f, logT = 0.0f;
    Vector3 from;
    Vector3 left;
    float maxLat = 0.0f, maxFwd = 0.0f, maxUp = 0.0f;
    float nearM = 1e9f; std::string nearCls;
};
static std::map<size_t, ArcTakeoffRec> s_arcTakeoff;
static unsigned g_arcTakeoffN = 0, g_arcTakeoffContactN = 0;
struct PilotSwapRec { int pilot = -1; int state = 0; int seat = 0; };
static std::map<size_t, PilotSwapRec> s_pilotSwap;
static unsigned g_psAir[4] = {};
static unsigned g_psAirTotal = 0;
static float g_psLastReport = 0.0f;
static void PilotSwapWatch(const std::vector<PlacedInstance>& placedRef)
{
    if (!g_pilotSwapDbg) return;
    if (g_aiClock - g_psLastReport >= 60.0f)
    {
        g_psLastReport = g_aiClock;
        checkpointf("PILOTSWAP summary t=%.0f: %u flyer(s) lost an AI pilot in the air - dead %u, left for another hull %u, left on foot %u, unknown %u",
                    g_aiClock, g_psAirTotal, g_psAir[0], g_psAir[1], g_psAir[2], g_psAir[3]);
    }
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        PilotSwapRec& r = s_pilotSwap[vi];
        auto dit = g_vehicleClassDefs.find(v.cls);
        const bool flyer = (dit != g_vehicleClassDefs.end() && dit->second.IsFlyer());
        const bool air = (v.flyState == 1 || v.flyState == 2 || v.flyState == 3 || v.flyState == 4);
        if (flyer && air && r.pilot >= 0 && v.pilot != r.pilot)
        {
            const AIUnitState* a = ((size_t)r.pilot < g_aiUnits.size()) ? &g_aiUnits[(size_t)r.pilot] : nullptr;
            int cause = 3;
            if (a == nullptr) cause = 3;
            else if (a->life != AI_LIFE_ALIVE) cause = 0;
            else if (a->vehicle >= 0) cause = 1;
            else cause = 2;
            ++g_psAir[cause]; ++g_psAirTotal;
            const float px = (a != nullptr && a->placedIndex < placedRef.size()) ? placedRef[a->placedIndex].position.m_X : 0.0f;
            const float pz = (a != nullptr && a->placedIndex < placedRef.size()) ? placedRef[a->placedIndex].position.m_Z : 0.0f;
            checkpointf("PILOTSWAP t=%.2f #%u \"%s\" pilot %d -> %d in flyState %d (%s): pilot life %d now in hull %d seat %d at (%.1f,%.1f), hull hp %.0f pos (%.1f,%.1f)",
                        g_aiClock, (unsigned)vi, v.cls.c_str(), r.pilot, v.pilot, v.flyState,
                        cause == 0 ? "pilot DEAD" : cause == 1 ? "pilot LEFT for another hull" : cause == 2 ? "pilot LEFT on foot" : "pilot unknown",
                        a ? a->life : -1, a ? a->vehicle : -1, a ? a->vehicleSeat : -1, px, pz, v.hitPoints,
                        (v.placedIndex < placedRef.size()) ? placedRef[v.placedIndex].position.m_X : 0.0f,
                        (v.placedIndex < placedRef.size()) ? placedRef[v.placedIndex].position.m_Z : 0.0f);
        }
        r.pilot = v.pilot; r.state = v.flyState; r.seat = 0;
    }
}
static bool g_flyCamOldDbg = false;
static bool g_flyCamDbg = false;
static bool g_spaceAiDbg = false;
static bool g_flyPopDbg = false;
static unsigned g_fpReason[3][8] = { { 0 } };
static unsigned g_spaceAiBoardCount[3] = { 0, 0, 0 };
static bool g_chairBoardOldDbg = false;
static bool g_boardDbg = false;
static unsigned g_boardLand[3] = { 0u, 0u, 0u }, g_boardLandEnemy[3] = { 0u, 0u, 0u };
static unsigned g_boardExit[3] = { 0u, 0u, 0u }, g_boardExitEnemy[3] = { 0u, 0u, 0u };
static unsigned g_boardNoPad = 0u;
static double   g_boardEnemySec[3] = { 0.0, 0.0, 0.0 }, g_boardHoldSec[3] = { 0.0, 0.0, 0.0 };
extern bool g_boardFightOldDbg;
extern bool g_padLandOldDbg;
extern bool g_boardLiveOldDbg;
static bool g_chairOfferOldDbg = false;
static bool g_dmHuntGateOldDbg = false;
static bool g_offerNearOldDbg = false;
static bool g_huntRoamOldDbg = false;
static bool g_dmRunPointOldDbg = false;
static bool g_boardWalkOldDbg = false;
static uint32_t g_psChairRefused = 0, g_psHuntFlyer = 0, g_psHuntNoRoute = 0, g_psRunPoint = 0, g_psBoardRoutes = 0;
static bool g_runEnemyOldDbg = false;
static uint32_t g_huntKeySerial = 0;
static bool g_spaceNotifyOldDbg = false;
static bool g_dogfightDbg = false;
static bool g_dogfightNewDbg = false;
static bool g_dogfightConeDbg = false;
static double   g_dogEngageSec[3] = { 0.0, 0.0, 0.0 };
static double   g_dogEngageNoShotSec[3] = { 0.0, 0.0, 0.0 };
static unsigned g_dogEngageEpisodes[3] = { 0u, 0u, 0u };
static double   g_dogAirSec[3] = { 0.0, 0.0, 0.0 };
static double   g_dogPairSec = 0.0;
static unsigned g_dogShotsAtFlyer[3] = { 0u, 0u, 0u };
static float    g_dogLastShotT[3] = { -1e9f, -1e9f, -1e9f };
static std::map<std::string, double> g_dogShotsByCls, g_dogAirByCls, g_dogBldgByCls, g_dogVehByCls, g_dogNoneByCls;
static bool g_visGatherOldDbg = false;
static std::map<size_t, unsigned> g_turretShots;
static std::map<size_t, unsigned> g_turretShotsVeh;
static bool g_exitRingOld = false;
static bool g_flyBubbleOld2 = false;
static bool g_multiCrewOldDbg = false; static bool g_multiCrewDbg = false;
static bool g_visFovOnDbg = false;
static bool g_flyAiDbg = false;
static bool g_autoPlayerNoDamage = false;
static bool g_flyFootOldDbg = false;
static bool g_flyHangarOldDbg = false;
static bool g_flyChaseOffDbg = false;
static uint32_t g_flyAiFootSteerSkips = 0, g_flyAiHangarSteerSkips = 0, g_flyAiFootNoWeapon = 0;
static uint32_t g_flyFovCulled = 0;
static bool g_fireConeDbg = false;
static bool g_fireConeOldDbg = false;
static bool g_dogfightVulnDbg = false;
static unsigned g_dogfightDeaths = 0;
struct FireConeTally
{
    unsigned shots[2] = { 0, 0 }, outside[2] = { 0, 0 };
    float maxDeg[2] = { 0.0f, 0.0f };
    float maxBolt[2] = { 0.0f, 0.0f };
    unsigned playerHits = 0; float playerDmg = 0.0f;
};
static FireConeTally g_fireCone;
static void FireConeNote(int kind, float tgtDeg, float boltDeg)
{
    FireConeTally& t = g_fireCone;
    const int k = (kind != 0) ? 1 : 0;
    ++t.shots[k];
    if (tgtDeg > 22.5f) ++t.outside[k];
    if (tgtDeg > t.maxDeg[k]) t.maxDeg[k] = tgtDeg;
    if (boltDeg > t.maxBolt[k]) t.maxBolt[k] = boltDeg;
}
static void FireConeDump(const char* when)
{
    const FireConeTally& t = g_fireCone;
    checkpointf("FIRECONE %s: unit/vehicle targets %u shot(s), %u with the target OUTSIDE the 22.5 deg lined-up cone (worst %.1f deg off the nose, worst bolt %.1f) | capital-ship systems (strafe run) %u shot(s), %u outside (worst %.1f / bolt %.1f) | AI vehicle bolts on the PLAYER's hull %u for %.0f damage",
                when, t.shots[0], t.outside[0], t.maxDeg[0], t.maxBolt[0], t.shots[1], t.outside[1], t.maxDeg[1], t.maxBolt[1], t.playerHits, t.playerDmg);
}
static bool g_hoverSpdDbg = false;
struct HoverSpdTally
{
    unsigned samples = 0, overMax = 0, overFwd = 0, pushSamples = 0, wallSamples = 0, wallRun = 0, wallRunMax = 0;
    unsigned stuckSamples = 0, stuckRun = 0, stuckRunMax = 0;
    float maxSpeed = 0.0f, maxGain = 0.0f;
    std::string maxCls;
};
static HoverSpdTally g_hwTally;
static float g_hwSumSec = 0.0f;
static bool g_gunLosDbg = false;
static bool g_gunLosOldDbg = false;
struct GunLosTally
{
    unsigned turretShots = 0, turretBlocked = 0, vehShots = 0, vehBlocked = 0;
    unsigned holdFire = 0;
};
static GunLosTally g_gunLos;
static bool g_aimBoxOld = false;
static bool VehicleBodyAimPoint(const VehicleState& v, const std::vector<PlacedInstance>& placedRef,
                                const std::vector<ModelData>& models, Vector3& out)
{
    if (v.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    const ModelData* md = nullptr;
    if (v.poseModel < models.size() && !models[v.poseModel].solidTris.empty()) md = &models[v.poseModel];
    else if (pi.modelIndex < models.size() && !models[pi.modelIndex].solidTris.empty()) md = &models[pi.modelIndex];
    else if (v.liveModel < models.size() && !models[v.liveModel].solidTris.empty()) md = &models[v.liveModel];
    if (md == nullptr) return false;
    if (g_aimBoxOld || md->aimCtrData != (const void*)md->solidTris.data() || md->aimCtrCount != md->solidTris.size())
    {
        Vector3 lo(1e30f, 1e30f, 1e30f), hi(-1e30f, -1e30f, -1e30f);
        for (const CollisionFloorTri& t : md->solidTris)
            for (int k = 0; k < 3; ++k)
            {
                const Vector3& p = (k == 0) ? t.localA : (k == 1) ? t.localB : t.localC;
                lo = Vector3(fminf(lo.m_X, p.m_X), fminf(lo.m_Y, p.m_Y), fminf(lo.m_Z, p.m_Z));
                hi = Vector3(fmaxf(hi.m_X, p.m_X), fmaxf(hi.m_Y, p.m_Y), fmaxf(hi.m_Z, p.m_Z));
            }
        md->aimCtr = Vector3(0.5f * (lo.m_X + hi.m_X), 0.5f * (lo.m_Y + hi.m_Y), 0.5f * (lo.m_Z + hi.m_Z));
        md->aimCtrData = (const void*)md->solidTris.data(); md->aimCtrCount = md->solidTris.size();
    }
    const Vector3 c = QuatRotateVector(pi.rotation, md->aimCtr);
    out = Vector3(pi.position.m_X + c.m_X, pi.position.m_Y + c.m_Y, pi.position.m_Z + c.m_Z);
    return true;
}
static void VehicleExitSphere(const VehicleState& v, const std::vector<PlacedInstance>& placedRef,
                             const std::vector<ModelData>& models, Vector3& centre, float& radius);

static bool g_vehCrashOldDbg = false;
static bool g_vehCrashAiOldDbg = true;
static bool g_vehCrashDbg = false;
static bool g_laatAiDbg = false;
static bool g_vehCrashWallCoolDbg = false;
unsigned g_flyerCrashHits = 0;
float g_flyerCrashDmg = 0.0f;
unsigned g_flyerCrashPlayerHits = 0;
float g_flyerCrashPlayerDmg = 0.0f;

static float FlyerWorldCrash(size_t vi, const Vector3& nIn, std::vector<PlacedInstance>& placedRef,
                             float otherInflict, float otherMaxHealth, const char* what)
{
    if (vi >= g_vehicles.size()) return 0.0f;
    VehicleState& v = g_vehicles[vi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end() || !v.alive) return 0.0f;
    const VehicleClassDef& d = dit->second;
    const bool aiPiloted = (v.pilot >= 0) || g_laatAiDbg;
    if (aiPiloted && g_vehCrashAiOldDbg) return 0.0f;
    const float nl = sqrtf(Vec3Dot(nIn, nIn));
    if (nl < 1e-4f) return 0.0f;
    const Vector3 n = Vec3Scale(nIn, 1.0f / nl);
    const Vector3 up = (v.flyBasisOk ? v.flyU : Vector3(0, 1, 0));
    const Vector3 fwd = (v.flyBasisOk ? v.flyF : Vector3(0, 0, 1));
    const float approach = Vec3Dot(n, v.flyVel);
    if (!(approach < 0.0f)) return 0.0f;
    const float fUp = Vec3Dot(up, n), fFront = Vec3Dot(fwd, n);
    const float thr = d.collThreshold[1] * fUp + d.collThreshold[0] + d.collThreshold[2] * fFront;
    float excess = thr + approach;
    if (excess > 0.0f) excess = 0.0f;
    float dmg = (d.collScale[1] * fUp + d.collScale[0] + d.collScale[2] * fFront) * excess * excess;
    dmg *= otherInflict;
    if (v.flyState == 2)
    {
        float headOn = Vec3Dot(fwd, Vec3Scale(n, -1.0f));
        if (!(headOn > 0.0f)) headOn = 0.0f;
        dmg += d.maxHealth * 0.5f * headOn;
    }
    if (otherMaxHealth > 0.0f) dmg = fminf(dmg, otherMaxHealth * 0.5f);
    if (!(dmg > 0.0f)) return 0.0f;
    if (g_flyHullDbg && aiPiloted && v.placedIndex < placedRef.size())
    {
        const Vector3& cp = placedRef[v.placedIndex].position;
        checkpointf("FLYROUTE crash %s t=%.2f #%u \"%s\" pos (%.1f,%.1f,%.1f) vel (%.1f,%.1f,%.1f) n (%.2f,%.2f,%.2f) state %d run %d land %d slide %d%s",
                    what, MissionClockSec(), (unsigned)vi, v.cls.c_str(), cp.m_X, cp.m_Y, cp.m_Z,
                    v.flyVel.m_X, v.flyVel.m_Y, v.flyVel.m_Z, n.m_X, n.m_Y, n.m_Z, v.flyState,
                    v.aiTakeoffRun ? 1 : 0, v.aiLandReq ? 1 : 0, v.flySlide ? 1 : 0, (v.hitPoints - dmg <= 0.0f ? " DESTROYED" : ""));
    }
    const float hpBefore = v.hitPoints;
    const int shooterSave = g_vehicleShooter;
    g_vehicleShooter = -2;
    ApplyDamageToVehicle(vi, dmg, placedRef, "collision");
    g_vehicleShooter = shooterSave;
    ++g_flyerCrashHits; g_flyerCrashDmg += dmg;
    if ((int)vi == g_playerVehicle) { ++g_flyerCrashPlayerHits; g_flyerCrashPlayerDmg += dmg; }
    checkpointf("VEHCRASH %s contact t=%.2f \"%s\"%s%s: approach %.1f m/s (up %+.2f front %+.2f) threshold %.2f, damage %.0f, hp %.0f -> %.0f%s",
                what, MissionClockSec(), v.cls.c_str(), ((int)vi == g_playerVehicle ? " PLAYER" : ""),
                (aiPiloted ? " AI-PILOTED" : ""),
                approach, fUp, fFront, thr, dmg, hpBefore, fmaxf(v.hitPoints, 0.0f),
                (v.alive ? "" : " - DESTROYED (CRASHED)"));
    if (v.alive)
    {
        const float fBounce = approach * -1.4f;
        Vector3 vel = Vec3Add(v.flyVel, Vec3Scale(n, -approach));
        const float vl = sqrtf(Vec3Dot(vel, vel));
        float drag = (vl > 1e-6f) ? (fBounce * 0.125f / vl) : 1.0f;
        if (drag > 1.0f) drag = 1.0f;
        vel = Vec3Add(vel, Vec3Scale(vel, -drag));
        vel = Vec3Add(vel, Vec3Scale(n, fBounce + approach));
        v.flyVel = vel;
    }
    return dmg;
}

static bool FlyerDoTrick(VehicleState& v, const VehicleClassDef& d, int trick, float sideX, float sideY,
                         const char* logTag, const char* stickNote, size_t vi, const Vector3* srcPos = nullptr)
{
    const float kTrickCost = (d.energyTrickSingle >= 0.0f) ? d.energyTrickSingle : 15.0f;
    if (!(kTrickCost > 0.0f)) return false;
    const float kTrickFlipCost = (d.energyTrickDouble >= 0.0f) ? d.energyTrickDouble : 50.0f;
    if (!(kTrickFlipCost > 0.0f)) trick = 0;
    const float kTrickSpeed = d.trickRollSpeed > 0.0f ? d.trickRollSpeed : 1.0f;
    const float kTrickFlipSpeed = d.trickFlipSpeed > 0.0f ? d.trickFlipSpeed : 1.0f;
    const float cost = (trick == 0) ? kTrickCost : kTrickFlipCost;
    const bool inRollOrFlip = (v.flyTrickRem != 0.0f || v.flyFlipTarget != 0.0f || v.flyRollCur != 0.0f);
    if (inRollOrFlip || v.boostEnergy + 0.0001f < cost)
    {
        v.flyTrickArm = 0.0f; v.flyTrickDbl = false;
        v.flySideX = v.flySideY = 0.0f;
        checkpointf("%s \"%s\" #%u: trick refused, energy %.0f < %.0f (T1d DoTrick TTT_FlyerNoEnergy path)",
                    logTag, v.cls.c_str(), (unsigned)vi, v.boostEnergy, cost);
        return false;
    }
    const float before = v.boostEnergy;
    v.boostEnergy = fmaxf(0.0f, v.boostEnergy - cost);
    if (!g_flySoundOldDbg) PlayVehicleCue(v.cls, (trick == 0) ? VEH_CUE_TRICK : VEH_CUE_FLIP, 1.0f, 1.0f, srcPos,
                                          v.pilot == -2);
    v.flyTrickArm = 0.0f; v.flyTrickDbl = false;
    v.flyTrickAng = 0.0f; v.flyTrickT = 0.0f; v.flyFlipAng = 0.0f; v.flyFlipT = 0.0f;
    v.flyLevelT = 0.0f;
    static const char* kFlipName[7] = { "SIDE_ROLL", "FLIP_UP", "FLIP_DOWN", "FLIP_UP_RIGHT", "FLIP_UP_LEFT", "FLIP_DOWN_RIGHT", "FLIP_DOWN_LEFT" };
    if (trick == 0)
    {
        float sx = sideX, sy = sideY;
        const float n = sqrtf(sx * sx + sy * sy);
        if (n > 1e-4f) { sx /= n; sy /= n; }
        else { sx = 1.0f; sy = 0.0f; }
        v.flySideX = sx; v.flySideY = sy;
        v.flyTrickRem = (sx < 0.0f ? -1.0f : 1.0f) * 6.2831853f * 1.1f;
        checkpointf("%s \"%s\" #%u: SIDE_ROLL %s (side %.2f,%.2f), 396 deg at %.1f rad/s, energy %.0f -> %.0f (cost %.0f)",
                    logTag, v.cls.c_str(), (unsigned)vi, sx < 0.0f ? "left" : "right", sx, sy, kTrickSpeed, before, v.boostEnergy, cost);
    }
    else
    {
        const float rollMag = (v.flySpeed >= (v.flyCapMin + v.flyCapMid) * 0.5f) ? 10.210176f : 3.926991f;
        v.flyFlipTarget = ((trick == 2 || trick == 5 || trick == 6) ? 1.0f : -1.0f) * 3.1415927f;
        if (trick >= 3) v.flyTrickRem += ((trick == 3 || trick == 6) ? 1.0f : -1.0f) * rollMag;
        checkpointf("%s \"%s\" #%u: %s (%s), flip 180 deg at %.1f rad/s%s, energy %.0f -> %.0f (cost %.0f)",
                    logTag, v.cls.c_str(), (unsigned)vi, kFlipName[trick], stickNote, kTrickFlipSpeed,
                    trick >= 3 ? " + barrel roll" : "", before, v.boostEnergy, cost);
    }
    return true;
}

static bool RetailExitPoint(const VehicleState& v, const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef,
                            int slot, float floorY, Vector3& out)
{
    if (g_exitRingOld || v.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& hp = placedRef[v.placedIndex];
    if (hp.modelIndex >= uniqueModels.size()) return false;
    const ModelData& hm = uniqueModels[hp.modelIndex];
    const Vector3 cOff = QuatRotateVector(hp.rotation, hm.boundCenter);
    const Vector3 ctr(hp.position.m_X + cOff.m_X, floorY + 1.0f, hp.position.m_Z + cOff.m_Z);
    const float R = hm.boundRadius + 0.684f, dg = R * 0.7071f;
    const float ring[8][2] = { { 0, -1 }, { -1, 0 }, { 1, 0 }, { -0.7071f, -0.7071f }, { 0.7071f, -0.7071f }, { 0.7071f, 0.7071f }, { -0.7071f, 0.7071f }, { 0, 1 } };
    (void)dg;
    const Vector3 rgt = GetRight(v.yaw), fwd = GetForward(v.yaw, 0.0f);
    for (int k = 0; k < 8; ++k)
    {
        const int ri = (k + slot) % 8;
        const float lx = ring[ri][0] * R, lz = ring[ri][1] * R;
        const Vector3 pt(ctr.m_X + rgt.m_X * lx + fwd.m_X * lz, ctr.m_Y, ctr.m_Z + rgt.m_Z * lx + fwd.m_Z * lz);
        const Vector3 dd = Vec3Sub(pt, ctr); const float dl = sqrtf(Vec3Dot(dd, dd));
        if (dl < 0.1f) continue;
        float hd; Vector3 hpt;
        if (FireRayHitTest(ctr, Vec3Scale(dd, 1.0f / dl), dl, uniqueModels, placedRef, hd, hpt, v.placedIndex)) continue;
        out = Vector3(pt.m_X, floorY, pt.m_Z);
        return true;
    }
    return false;
}
void DriveFlyerVehicle(size_t vi, float thr, float str, float trn, float pit, bool boost, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    if (vi >= g_vehicles.size() || dt <= 0.0f) return;
    if (!g_flyPauseOldDbg && UiPausesGame()) { if ((int)vi == g_playerVehicle) { g_flyerTakeoffLand = false; g_flyerTrickPress = false; } return; }
    VehicleState& v = g_vehicles[vi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end() || v.placedIndex >= placedRef.size()) return;
    const VehicleClassDef& d = dit->second;
    PlacedInstance& pi = placedRef[v.placedIndex];
    auto pick = [](float x, float def) { return x > 0.0f ? x : def; };
    const float kMinRaw = pick(d.minSpeed, 10.0f), kMidRaw = pick(d.midSpeed, 20.0f), kMaxRaw = pick(d.walkMaxSpeed, 30.0f);
    float landFactor = 0.0f;
    int landRegion = -1;
    if (!g_landingOldDbg && g_landingRegionsExist)
    {
        Vector3 cc = pi.position; float cr = 0.0f;
        VehicleExitSphere(v, placedRef, uniqueModels, cc, cr);
        landFactor = LandingRegionFactor(cc, cr, &landRegion);
    }
    v.flyLandFactor = landFactor;
    const float kMin = (landFactor != 0.0f) ? fminf(kMinRaw * 0.2f, 10.0f) : kMinRaw;
    const float kMid = (landFactor != 0.0f) ? fminf(kMidRaw, 20.0f) : kMidRaw;
    const float kMax = (landFactor != 0.0f) ? fminf(kMaxRaw, 60.0f) : kMaxRaw;
    v.flyCapMax = kMax; v.flyCapMid = kMid; v.flyCapMin = kMin;
    if (g_spaceCapDbg)
    {
        static std::map<size_t, float> s_prevFactor;
        static bool s_listed = false;
        if (!s_listed)
        {
            s_listed = true;
            checkpointf("SPACECAP: %u landing region(s) in this level", (unsigned)g_landingRegions.size());
            for (size_t k = 0; k < g_landingRegions.size(); ++k)
            {
                const LandingRegionInfo& lr = g_landingRegions[k];
                checkpointf("SPACECAP region %u \"%s\": %s at (%.2f,%.2f,%.2f) size (%.2f,%.2f,%.2f) rot (%.3f,%.3f,%.3f,%.3f)",
                            (unsigned)k, lr.name.c_str(), lr.type.c_str(), lr.pos.m_X, lr.pos.m_Y, lr.pos.m_Z,
                            lr.size.m_X, lr.size.m_Y, lr.size.m_Z, lr.rot.m_X, lr.rot.m_Y, lr.rot.m_Z, lr.rot.m_W);
            }
        }
        const float prev = s_prevFactor.count(vi) ? s_prevFactor[vi] : 0.0f;
        if ((prev == 0.0f) != (landFactor == 0.0f))
        {
            checkpointf("SPACECAP \"%s\" #%u team %d %s: %s factor %.2f -> %.2f | MaxSpeed %.1f -> %.1f, MidSpeed %.1f -> %.1f, MinSpeed %.1f -> %.1f | speed %.1f m/s | pos (%.2f,%.2f,%.2f)",
                        v.cls.c_str(), (unsigned)vi, v.team, (v.pilot == -2 ? "PLAYER" : (v.pilot >= 0 ? "AI" : "empty")),
                        (landRegion >= 0 ? g_landingRegions[(size_t)landRegion].name.c_str() : "-"),
                        prev, landFactor, kMaxRaw, kMax, kMidRaw, kMid, kMinRaw, kMin, v.flySpeed,
                        pi.position.m_X, pi.position.m_Y, pi.position.m_Z);
            s_prevFactor[vi] = landFactor;
        }
    }
    const float kBoost = d.boostSpeed > 0.0f ? d.boostSpeed : 0.0f, kBoostAcc = d.boostAcceleration;
    const float kAcc = pick(d.walkAcceleration, 5.0f);
    const float kPitchRate = pick(d.pitchRate, 1.0f), kTurnRate = pick(d.turnRate, 2.0f);
    const float kPitchF = pick(d.pitchFilter, 10.0f), kPitchFD = pick(d.pitchFilterDecel, 10.0f);
    const float kTurnF = pick(d.turnFilter, 10.0f), kTurnFD = pick(d.turnFilterDecel, 10.0f);
    const float kPitchBU = pick(d.pitchBuildup, 1.0f), kTurnBU = pick(d.turnBuildup, 1.0f);
    const float kBank = pick(d.bankAngle, 0.5f), kBankF = pick(d.bankFilter, 2.0f), kLevelF = pick(d.levelFilter, 3.0f);
    const float kLevelFL = pick(d.levelFilterLanding, 5.0f), kRollRate = pick(d.rollRate, 3.15f), kRollF = 4.0f;
    const float kTrickCost = d.energyTrickSingle >= 0.0f ? d.energyTrickSingle : 15.0f;
    const float kTrickSpeed = d.trickRollSpeed > 0.0f ? d.trickRollSpeed : 1.0f;
    const float kTrickFlipCost = d.energyTrickDouble >= 0.0f ? d.energyTrickDouble : 50.0f;
    const float kTrickFlipSpeed = d.trickFlipSpeed > 0.0f ? d.trickFlipSpeed : 1.0f;
    const float kTrickStrafe = d.trickSideRollStrafe > 0.0f ? d.trickSideRollStrafe : 0.0f;
    const float kThrPitch = d.thrustPitchAngle > 0.0f ? d.thrustPitchAngle : 0.0f, kMomF = pick(d.momentumFilter, 8.0f);
    const float kToH = pick(d.takeoffHeight, 5.0f), kToT = pick(d.takeoffTime, 5.0f), kToS = pick(d.takeoffSpeed, 3.0f);
    const float kLaT = pick(d.landingTime, 5.0f), kLaS = pick(d.landingSpeed, 3.0f), kLanded = v.landedH;
    const float kTopSpeed = fmaxf(kMaxRaw, kBoost);
    const Vector3 kUp(0.0f, 1.0f, 0.0f);

    if (!v.flyBasisOk)
    {
        v.flyF = GetForward(v.yaw, 0.0f); v.flyU = kUp; v.flyR = V3Norm(Vec3Cross(v.flyU, v.flyF));
        v.flyVel = Vector3(0, 0, 0); v.flyW = Vector3(0, 0, 0); v.flyBasisOk = true;
        v.flyState = v.flying ? 2 : 0; v.flyFrac = v.flying ? 1.0f : 0.0f;
    }
    float groundY = 0.0f; Vector3 gnormal(0.0f, 1.0f, 0.0f);
    const uint64_t flyG0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
    const bool haveGround = GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, pi.position.m_X, pi.position.m_Y + 0.5f,
                                                      pi.position.m_Z, v.groundHint, groundY, gnormal, v.placedIndex);
    const float h = haveGround ? (pi.position.m_Y - groundY) : 1024.0f;
    if (g_ordProf) { g_flyGroundUs += sceKernelGetProcessTimeWide() - flyG0; ++g_flyGroundN; }

    const bool manned = (v.pilot != -1) || VehicleHasGunnerAboard(v);
    const bool cmd = ((int)vi == g_playerVehicle) ? g_flyerTakeoffLand : false;
    if ((int)vi == g_playerVehicle) g_flyerTakeoffLand = false;
    const bool trickPress = ((int)vi == g_playerVehicle) ? g_flyerTrickPress : false;
    const bool trickDbl = ((int)vi == g_playerVehicle) ? g_flyerTrickDbl : false;
    if ((int)vi == g_playerVehicle) { g_flyerTrickPress = false; g_flyerTrickDbl = false; }
    const bool aiPilot = v.pilot >= 0;
    auto playClip = [](const char* nm) { auto it = g_soundClipIndexByName.find(nm); if (it != g_soundClipIndexByName.end()) PlaySoundClip(it->second, 1.0f); };
    auto landCue = [&]() {
        if (g_flySoundOldDbg) return;
        PlayVehicleCue(v.cls, VEH_CUE_LAND, 1.0f, 1.0f, &pi.position, v.pilot == -2);
    };
    if (!aiPilot)
    {
        v.aiCrewWaitT = -1.0f;
        v.aiTakeoffHoldT = -1.0f;
        v.aiTakeoffRun = false;
        if (g_aiTakeoffDbg) s_aiTakeoff.erase(vi);
    }
    else if (v.aiTakeoffHoldT < 0.0f)
    {
        const bool transport = LowerStr(d.vehicleType) == "transport";
        v.aiTakeoffHoldT = transport ? 10.0f : 4.0f;
        if (g_aiTakeoffDbg)
        {
            AiTakeoffRec& r = s_aiTakeoff[vi];
            r = AiTakeoffRec();
            r.elapsed = 0.0f; r.haveFrom = true; r.from = pi.position;
            checkpointf("AITAKEOFF t+0.00 #%u \"%s\" %s boards as the AI pilot: hold %.1f s (T1d UnitFlyAgent state 3%s)",
                        (unsigned)vi, v.cls.c_str(), transport ? "transport" : "fighter", v.aiTakeoffHoldT,
                        transport ? " / IsTransport 10 s" : " / fighter 4 s");
        }
    }
    else if (!g_multiCrewOldDbg && g_spaceAssaultOn && v.aiCrewWaitT != 0.0f && v.flyState == 0 && !v.flying)
    {
        if (v.aiCrewWaitT < 0.0f) { v.aiCrewWaitT = 4.0f; v.aiCrewHitHp = v.hitPoints; }
        else v.aiCrewWaitT = fmaxf(0.0f, v.aiCrewWaitT - dt);
        int walking = 0;
        for (const AIUnitState& o : g_aiUnits) if (o.life == AI_LIFE_ALIVE && o.vehicleClaim == (int)vi) ++walking;
        const bool full = FirstFreeGunSeat(v, d) <= 0;
        const bool hit = v.hitPoints < v.aiCrewHitHp - 0.01f;
        if (full || hit || (v.aiCrewWaitT <= 0.0f && walking == 0))
        {
            if (g_multiCrewDbg) checkpointf("MULTICREW #%u \"%s\" crew wait over: %s (walking %d)", (unsigned)vi, v.cls.c_str(),
                                            full ? "full" : hit ? "hit" : "nobody walking", walking);
            v.aiCrewWaitT = 0.0f;
        }
    }
    else v.aiTakeoffHoldT = fmaxf(0.0f, v.aiTakeoffHoldT - dt);
    if (g_aiTakeoffDbg)
    {
        auto it = s_aiTakeoff.find(vi);
        if (it != s_aiTakeoff.end())
        {
            AiTakeoffRec& r = it->second;
            if (r.elapsed >= 0.0f) r.elapsed += dt;
            if (!r.loggedTakeoff && v.flyState == 1)
            {
                r.loggedTakeoff = true; r.takeoffT = r.elapsed;
                checkpointf("AITAKEOFF t+%.2f #%u \"%s\" LIFT-OFF (state 0 -> 1), hold left %.2f s", r.elapsed, (unsigned)vi, v.cls.c_str(), v.aiTakeoffHoldT);
            }
            if (!r.loggedLeft && r.haveFrom)
            {
                const Vector3 dpos = Vec3Sub(pi.position, r.from);
                if (Vec3Dot(dpos, dpos) > 25.0f)
                {
                    r.loggedLeft = true; r.leftT = r.elapsed;
                    checkpointf("AITAKEOFF t+%.2f #%u \"%s\" LEFT THE PAD (5 m from the boarding point), state %d", r.elapsed, (unsigned)vi, v.cls.c_str(), v.flyState);
                }
            }
            if (!r.loggedFly && v.flyState == 2)
            {
                r.loggedFly = true; r.flyT = r.elapsed;
                checkpointf("AITAKEOFF t+%.2f #%u \"%s\" FLYING (state 2, flight ratio 1)", r.elapsed, (unsigned)vi, v.cls.c_str());
            }
        }
    }
    if ((v.flyState == 1 || v.flyState == 2) && !manned) { v.flyState = 4; v.flyStateT = 0.5f; }
    else if (v.flyState == 4 && manned) v.flyState = 1;
    FlyerNavRec* nav = nullptr;
    if (g_flyerNavDbg)
    {
        if (aiPilot)
        {
            FlyerNavRec& r = s_flyerNav[vi];
            if (r.pilot != v.pilot)
            {
                r = FlyerNavRec(); r.pilot = v.pilot; r.rid = ++g_flyerNavSerial;
                r.samplePos = pi.position; r.sampleT = 1.0f;
            }
            r.age += dt;
            nav = &r;
        }
        else s_flyerNav.erase(vi);
    }
    switch (v.flyState)
    {
    case 0:
        v.flyFrac = 0.0f;
        if (cmd || (aiPilot && thr > 0.5f && (g_aiTakeoffOldDbg || v.aiTakeoffHoldT <= 0.0f)))
        {
            v.flyState = 1;
            if (aiPilot && !cmd && !g_flyerNavOldDbg)
            {
                float hd; Vector3 hp;
                if (FireRayHitTest(pi.position, Vector3(0.0f, 1.0f, 0.0f), 100.0f, uniqueModels, placedRef, hd, hp,
                                   v.placedIndex,  true, nullptr,  false,  true))
                {
                    const Vector3 F = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
                    const float fl = sqrtf(F.m_X * F.m_X + F.m_Z * F.m_Z);
                    const float fx = (fl > 1e-4f) ? F.m_X / fl : 0.0f, fz = (fl > 1e-4f) ? F.m_Z / fl : 0.0f;
                    v.aiTakeoffRun = true;
                    v.aiTakeoffRunFrom = pi.position;
                    v.aiTakeoffRunTo = Vector3(pi.position.m_X + fx * 200.0f, pi.position.m_Y + 1.0f, pi.position.m_Z + fz * 200.0f);
                    v.aiTakeoffRoofT = 0.5f;
                    checkpointf("FLYERNAV \"%s\" #%u: roof overhead (%.1f m up), take-off path %s 200 m along the nose to (%.1f,%.1f,%.1f) (T1d UnitFlyAgent state 2)",
                                v.cls.c_str(), (unsigned)vi, hd, fl > 1e-4f ? "flat" : "no flat nose - origin",
                                v.aiTakeoffRunTo.m_X, v.aiTakeoffRunTo.m_Y, v.aiTakeoffRunTo.m_Z);
                }
            }
            if (nav) nav->liftAge = nav->age;
            if (g_flySoundOldDbg) { playClip("GO_HvrTrnsprt"); if (v.pilot == -2) NotePlayerCue(VEH_CUE_TAKEOFF); }
            else PlayVehicleCue(v.cls, VEH_CUE_TAKEOFF, 1.0f, 1.0f, &pi.position, v.pilot == -2);
            checkpointf("FLYER \"%s\": takeoff (%s)", v.cls.c_str(), cmd ? "Cross" : "AI driver");
        }
        break;
    case 1:
        if (cmd && v.flyFrac > 0.75f) { v.flyState = 3; landCue(); break; }
        if (h > kLanded + kToH) { v.flyFrac += dt / kToT; if (v.flyFrac >= 1.0f) { v.flyFrac = 1.0f; v.flyState = 2; v.flyRollIn = 0.0f; } }
        break;
    case 2:
        v.flyFrac = 1.0f;
        {
            bool landNow = cmd;
            if (!landNow && aiPilot && v.aiLandReq)
            {
                const float ldx = v.aiLandSpot.m_X - pi.position.m_X, ldy = v.aiLandSpot.m_Y - pi.position.m_Y,
                            ldz = v.aiLandSpot.m_Z - pi.position.m_Z;
                landNow = (ldx * ldx + ldy * ldy + ldz * ldz) < 64.0f;
            }
            if (!landNow) break;
        }
        {
            bool canLand;
            if (g_landingOldDbg || g_landingAnywhereDbg) canLand = true;
            else if (g_landingGateDbg) canLand = (landFactor > 0.99f || !g_landingRegionsExist);
            else canLand = (landFactor > 0.0f || !g_landingRegionsExist || (haveGround && h <= kLanded + kToH));
            if (canLand)
            { v.flyState = 3; landCue(); checkpointf("FLYER \"%s\": landing (Cross, landing region %s factor %.2f)", v.cls.c_str(),
                                          landRegion >= 0 ? g_landingRegions[(size_t)landRegion].name.c_str() : "-", landFactor); }
            else checkpointf("SPACECAP \"%s\": landing REFUSED - not inside a landing region (factor %.2f at (%.1f,%.1f,%.1f))",
                             v.cls.c_str(), landFactor, pi.position.m_X, pi.position.m_Y, pi.position.m_Z);
        }
        break;
    case 3:
        if (cmd && v.flyFrac < 0.05f) { v.flyState = 1; break; }
        v.flyFrac = fmaxf(0.0f, v.flyFrac - dt / kLaT);
        if (haveGround && h < kLanded + 0.2f && Vec3Dot(gnormal, v.flyU) > 0.9375f)
        {
            v.flyState = 0; v.flyFrac = 0.0f;
            v.flyVel = Vector3(0, 0, 0); v.flyW = Vector3(0, 0, 0); v.flyCmdSpeed = 0.0f;
            if (g_flySoundOldDbg) { playClip("C_FlyVehCar_land01"); if (v.pilot == -2) NotePlayerCue(VEH_CUE_LAND); }
            checkpointf("FLYER \"%s\": landed at y %.2f (ground %.2f)", v.cls.c_str(), pi.position.m_Y, groundY);
            if (v.pilot == -2) CampFireLandedFlyer(g_playerSoldierForScripts, pi.instName);
            else if (v.pilot >= 0) CampFireLandedFlyer(AIUnitHandle((size_t)v.pilot), pi.instName);
            if (aiPilot && v.aiLandReq) v.aiLanded = true;
            if (!aiPilot && !g_landExitOldDbg)
            {
                const Vector3 rgtE = GetRight(v.yaw);
                for (int g = 0; g < MAX_GUN_SEATS; ++g)
                {
                    const int gi = v.gunner[g];
                    if (gi < 0 || (size_t)gi >= g_aiUnits.size()) continue;
                    AIUnitState& ga = g_aiUnits[(size_t)gi];
                    v.gunner[g] = -1; ga.vehicle = -1; ga.vehicleSeat = 0; ga.vehicleThinkSec = 20.0f;
                    ga.vehPath.clear(); ga.vehPathCp = -1;
                    if (ga.placedIndex < placedRef.size())
                    {
                        PlacedInstance& gp = placedRef[ga.placedIndex];
                        const float side = (g & 1) ? 1.0f : -1.0f, off = d.hullRadius + 1.2f + 1.5f * (float)(g / 2);
                        gp.position = Vector3(pi.position.m_X + rgtE.m_X * side * off, groundY, pi.position.m_Z + rgtE.m_Z * side * off);
                        { Vector3 ep; if (RetailExitPoint(v, uniqueModels, placedRef, g, groundY, ep)) { gp.position = ep; checkpointf("EXITRING unit %d exits \"%s\" on the retail ring", gi, v.cls.c_str()); } }
                        gp.inVehicle = false; gp.riderVisible = false; gp.riderExposed = false;
                    }
                    checkpointf("LANDEXIT AI unit %d leaves seat %d of the landed \"%s\" (TellAIToExit, vehicle-blocked 20 s)", gi, g + 1, v.cls.c_str());
                }
            }
            if (g_spaceBoardDbg && aiPilot)
            {
                int rgn = -1, own = 0;
                for (size_t k = 0; k < g_landingRegions.size(); ++k)
                    if (RegionIntersectionFactor(g_landingRegions[k], pi.position, 0.01f) > 0.0f) { rgn = (int)k; break; }
                if (rgn >= 0)
                {
                    float best = 1e30f;
                    for (const CommandPostState& c : g_commandPosts)
                    {
                        const Vector3 dd(c.position.m_X - g_landingRegions[(size_t)rgn].pos.m_X, c.position.m_Y - g_landingRegions[(size_t)rgn].pos.m_Y, c.position.m_Z - g_landingRegions[(size_t)rgn].pos.m_Z);
                        const float d2 = Vec3Dot(dd, dd);
                        if (d2 < best) { best = d2; own = c.team; }
                    }
                }
                checkpointf("SPACEBOARD landing t=%.1f \"%s\" pilot %d team %d rgn \"%s\" own %d %s", g_aiClock, v.cls.c_str(), v.pilot, pi.team,
                            rgn >= 0 ? g_landingRegions[(size_t)rgn].name.c_str() : "-", own, (rgn >= 0 && own != 0 && own != pi.team) ? "ENEMY HANGAR" : "");
            }
        }
        break;
    case 4:
        v.flyFrac = fmaxf(0.0f, v.flyFrac - dt * 0.2f);
        break;
    default: break;
    }

    if (aiPilot) str = 0.0f;
    if (v.flyState != 2) v.flyInFlip = false;
    if (v.flyState != 2) { v.flyTrickRem = 0.0f; v.flyRollCur = 0.0f; v.flyRollDelta = 0.0f; v.flyTrickArm = 0.0f; v.flyFlipCur = 0.0f; v.flyFlipTarget = 0.0f;
                           v.flySideX = v.flySideY = 0.0f; v.flyStrafeX = v.flyStrafeY = 0.0f; }
    if (aiPilot && v.flyState == 2 && !v.aiFlyRetail)
    {
        const float want = fmaxf(-0.35f, fminf(0.35f, (30.0f - h) * 0.03f));
        pit = fmaxf(-1.0f, fminf(1.0f, (want - asinf(fmaxf(-1.0f, fminf(1.0f, v.flyF.m_Y)))) * 4.0f));
    }
    const bool canBoost = kBoost > 0.0f && boost && v.flyState == 2 && thr >= 0.2f && v.flySpeed >= kMinRaw * 0.3f && v.boostEnergy > 0.0f;
    if (canBoost) v.boostEnergy = fmaxf(0.0f, v.boostEnergy - d.energyBoostDrain * dt);
    else if (v.flySpeed - 0.0001f <= kMaxRaw) v.boostEnergy = fminf(d.energyBar, v.boostEnergy + d.energyAutoRestore * dt);
    {
        float target;
        if (canBoost) target = kBoost;
        else
        {
            target = (thr < 0.0f) ? kMid - thr * (kMin - kMid) : kMid + thr * (kMax - kMid);
            target = (target >= kMin) ? fminf(target, kMax) : kMin;
        }
        const float acc = ((canBoost || v.flySpeed > kMaxRaw) && kBoostAcc > 0.0f ? kBoostAcc : kAcc) * dt;
        const float decelMul = (landFactor != 0.0f) ? 3.0f : 1.0f;
        const float getSpeed = (g_hullBounceOld || v.flyState != 2) ? v.flySpeed : Vec3Dot(v.flyVel, v.flyF);
        v.flyCmdSpeed = fmaxf(getSpeed - acc * decelMul, fminf(getSpeed + acc, target));
    }

    const float aPit = fabsf(pit), aTrn = fabsf(trn);
    float pitchRateNow = fminf(kPitchRate, kTurnRate), turnRateNow = pitchRateNow;
    if (aTrn >= 0.7f) { const float k = Clamp01((aTrn - 0.7f) * 3.3333333f); turnRateNow = turnRateNow * (1.0f - k) + kTurnRate * k; }
    if (aPit >= 0.7f) { const float k = Clamp01((aPit - 0.7f) * 3.3333333f); pitchRateNow = pitchRateNow * (1.0f - k) + kPitchRate * k; }
    float pitchMul = 1.0f, turnMul = 1.0f;
    if (v.flySpeed > kMaxRaw + 0.0001f && kBoost > 0.0f && kBoost > kMaxRaw)
    {
        const float k = 1.0f - 0.3f * Clamp01((v.flySpeed - kMaxRaw) / (kBoost - kMaxRaw));
        pitchMul = turnMul = k; v.flyFullT[0] = v.flyFullT[1] = 0.0f;
    }
    else
    {
        if (trn * trn + pit * pit >= 0.9f) { v.flyFullT[0] = fminf(v.flyFullT[0] + dt, 1.0f); v.flyFullT[1] = fminf(v.flyFullT[1] + dt, 1.0f); }
        else v.flyFullT[0] = v.flyFullT[1] = 0.0f;
        if (v.flyFullT[1] > 0.5f) pitchMul = 1.0f + 2.0f * (kPitchBU - 1.0f) * (v.flyFullT[1] - 0.5f);
        if (v.flyFullT[0] > 0.5f) turnMul = 1.0f + 2.0f * (kTurnBU - 1.0f) * (v.flyFullT[0] - 0.5f);
    }
    float rollStick = 0.0f;
    if (landFactor == 0.0f && fabsf(str) >= 0.3f) rollStick = fmaxf(-1.0f, fminf(1.0f, (str > 0.0f ? str - 0.3f : str + 0.3f) * 1.4285715f));

    Vector3 driveF = v.flyF;
    if (!g_flyTrickFrameOldDbg && (v.flyFlipTarget != 0.0f || fabsf(v.flyTiltP) > 0.5f))
        driveF = V3RotAxis(v.flyF, V3RotAxis(v.flyR, v.flyF, v.flyTiltR), -v.flyTiltP);
    const Vector3 vAir = Vec3Add(Vec3Add(Vec3Scale(driveF, v.flyCmdSpeed), Vec3Scale(v.flyR, -v.flyStrafeX)),
                                Vec3Scale(v.flyU, -v.flyStrafeY));
    Vector3 latAcc(0, 0, 0);
    if (v.flyState == 1 || v.flyState == 3)
    {
        const float hf = Clamp01(h / kToH), lowF = 1.0f - v.flyFrac;
        const Vector3 gUp = haveGround ? gnormal : kUp;
        v.flyW.m_X = v.flyW.m_X * fmaxf(0.0f, 1.0f - kLevelFL * lowF * dt) + kLevelFL * Vec3Dot(v.flyF, gUp) * 0.5f * lowF;
        v.flyW.m_X += (-pitchRateNow * pit * v.flyFrac - v.flyW.m_X) * Clamp01(kPitchF * dt);
        v.flyW.m_Y += (-turnRateNow * trn * hf - v.flyW.m_Y) * Clamp01(kTurnF * dt);
        v.flyW.m_Z = -kLevelFL * Vec3Dot(v.flyR, gUp);
        const float vert = (v.flyState == 1) ? kToS * (hf * 0.875f + 0.125f) : -kLaS * (hf * 0.875f + 0.125f);
        const Vector3 vLift(0.0f, vert, 0.0f);
        v.flyVel = Vec3Add(vLift, Vec3Scale(Vec3Add(vAir, Vec3Scale(vLift, -1.0f)), v.flyFrac));
    }
    else if (v.flyState == 2)
    {
        v.flyRollIn += (rollStick - v.flyRollIn) * kRollF * dt;
        if (fabsf(v.flyRollIn) > 0.0001f)
        {
            const float a = v.flyRollIn * kRollRate * dt;
            v.flyR = V3RotAxis(v.flyR, v.flyF, a); v.flyU = V3RotAxis(v.flyU, v.flyF, a);
            if (rollStick != 0.0f) v.flyLevelT = 0.0f;
        }
        else v.flyRollIn = 0.0f;
        v.flyTrickArm = fmaxf(-1.0f, v.flyTrickArm - dt);
        const bool inTrick = (v.flyTrickRem != 0.0f || v.flyFlipTarget != 0.0f || v.flyRollCur != 0.0f);
        const bool trickAllowed = (landFactor == 0.0f);
        if (inTrick) v.flyTrickDbl = false;
        else if (trickAllowed && trickPress && kTrickFlipCost != 0.0f && trickDbl) { v.flyTrickArm = 1.0f; v.flyTrickDbl = true; }
        else if (trickAllowed && trickPress && kTrickCost != 0.0f)
        {
            v.flyTrickArm = 1.0f;
            v.flyTrickDbl = trickDbl && (kTrickFlipCost != 0.0f);
        }
        else if (trickPress && kTrickCost == 0.0f)
        {
            static std::set<std::string> s_noTrickNamed;
            if (s_noTrickNamed.insert(v.cls).second)
                checkpointf("FLYERTRICK \"%s\" #%u: dodge press IGNORED - the class authors EnergyTrickDrainSingleTap 0, so retail's press gate (T1d EntityFlyer.cpp:3587) never opens the trick window and DoTrick refuses (T1d 0x004b18f0, ps2ee +0xe18). Nothing to port: this class has no dodge on PC or PS2.",
                            v.cls.c_str(), (unsigned)vi);
        }
        {
            const float wantX = v.flySideX * kTrickStrafe, wantY = v.flySideY * kTrickStrafe;
            const float kFrames = g_flyStrafeDecayOldDbg ? dt : dt * 30.0f;
            const float stepX = (v.flySideX == 0.0f) ? kAcc * 0.0333333f * kFrames : (g_flyStrafeDecayOldDbg ? kAcc * dt : kAcc);
            const float stepY = (v.flySideY == 0.0f) ? kAcc * 0.0333333f * kFrames : (g_flyStrafeDecayOldDbg ? kAcc * dt : kAcc);
            v.flyStrafeX = fmaxf(v.flyStrafeX - stepX, fminf(v.flyStrafeX + stepX, wantX));
            v.flyStrafeY = fmaxf(v.flyStrafeY - stepY, fminf(v.flyStrafeY + stepY, wantY));
        }
        if (trickAllowed && (fabsf(pit) > 0.2f || fabsf(trn) > 0.2f))
        {
            if (v.flyTrickArm > 0.0f && !inTrick)
            {
                int trick = 0;
                const char* dirNote;
                if (g_dodge2OldDbg)
                {
                    if (v.flyTrickDbl && !g_flyFlipOldDbg)
                        trick = (fabsf(pit) > fabsf(trn)) ? (pit < 0.0f ? 2 : 1)
                                                          : (trn < 0.0f ? 4 : 3);
                    dirNote = (pit < 0.0f ? "stick fwd" : "stick back");
                }
                else
                {
                    if (fabsf(pit) > fabsf(trn)) trick = (pit < 0.0f) ? 2 : 1;
                    else trick = 0;
                    dirNote = (trick == 0) ? (trn < 0.0f ? "stick left - barrel roll" : "stick right - barrel roll")
                                           : (trick == 2 ? "stick fwd - turn-around (heading reverses)"
                                                         : "stick back - nose-up flip");
                }
                FlyerDoTrick(v, d, trick, trn, -pit, "FLYERTRICK", dirNote, vi, &pi.position);
            }
        }
        if (aiPilot && !g_aiEvadeOldDbg)
        {
            if (v.aiFreeFlyT > 0.0f)
            {
                if (v.aiTrickT > 0.0f)
                {
                    v.aiTrickT -= dt;
                    if (v.aiTrickT <= 0.0f)
                    {
                        float fTrick = ((float)rand() / (float)RAND_MAX) * 7.0f;
                        if (fTrick < 0.0f) fTrick = 0.0f; else if (fTrick > 6.0f) fTrick = 6.0f;
                        float sx = ((float)rand() / (float)RAND_MAX) - 0.5f;
                        const float sy = ((float)rand() / (float)RAND_MAX) - 0.5f;
                        if (sx == 0.0f) sx = 0.01f;
                        FlyerDoTrick(v, d, (int)fTrick, sx, sy, "AIEVADE", "damage trick", vi, &pi.position);
                    }
                }
                v.aiFreeFlyT = fmaxf(0.0f, v.aiFreeFlyT - dt);
            }
            if (v.aiNextTrickT > 0.0f) v.aiNextTrickT = fmaxf(0.0f, v.aiNextTrickT - dt);
        }
        if (v.flyFlipTarget != 0.0f)
        {
            const float s = (v.flyFlipTarget < 0.0f) ? -1.0f : 1.0f;
            const bool oldLoop = g_flyTrickFrameOldDbg && !g_flyFlipHalfDbg;
            const float lim = oldLoop ? 6.2831853f : 3.1415927f;
            const float stepA = s * fminf(kTrickFlipSpeed * dt, fmaxf(0.0f, lim - fabsf(v.flyFlipCur)));
            v.flyFlipCur += stepA;
            v.flyFlipAng += fabsf(stepA); v.flyFlipT += dt;
            if (g_flyTrickFrameOldDbg && g_flyFlipHalfDbg) v.flyTiltP += stepA;
            else if (oldLoop)
            {
                v.flyU = V3RotAxis(v.flyU, v.flyR, stepA); v.flyF = V3RotAxis(v.flyF, v.flyR, stepA);
            }
            v.flyLevelT = 0.0f;
            if (fabsf(v.flyFlipCur) >= lim - 1e-4f)
            {
                v.flyFlipCur = 0.0f; v.flyFlipTarget = 0.0f;
                const float rollMag = (v.flySpeed >= (kMin + kMid) * 0.5f) ? 10.210176f : 3.926991f;
                if (!g_flyTrickFrameOldDbg)
                {
                    v.flyR = Vec3Scale(v.flyR, -1.0f); v.flyF = Vec3Scale(v.flyF, -1.0f);
                    v.flyW.m_X = -v.flyW.m_X; v.flyW.m_Z = -v.flyW.m_Z;
                    v.flyTiltP += 3.1415927f;
                    while (v.flyTiltP > 3.1415927f) v.flyTiltP -= 6.2831853f;
                    const float o = ((v.flyRollCur + v.flyTrickRem) < 0.0f) ? 3.1415927f : -3.1415927f;
                    v.flyTiltR = -(v.flyTiltR + o); v.flyRollCur = -(v.flyRollCur + o); v.flyTrickRem = -v.flyTrickRem;
                    v.flyRollDelta = 1.0f;
                    v.flyTrickAng = 0.0f; v.flyTrickT = 0.0f;
                }
                else if (g_flyFlipHalfDbg)
                {
                    v.flyTiltP = 0.0f;
                    v.flyTrickRem += 3.1415927f + rollMag;
                    v.flyTrickAng = 0.0f; v.flyTrickT = 0.0f;
                }
                checkpointf("FLYERTRICK \"%s\" #%u: flip done, %.0f deg in %.2f s (%s)",
                            v.cls.c_str(), (unsigned)vi, (lim > 4.0f ? 360.0f : 180.0f), v.flyFlipT,
                            !g_flyTrickFrameOldDbg ? "half loop, heading reversed, roll-out next (T1d FlipUpdate)"
                            : g_flyFlipHalfDbg ? "180 deg + the completion roll" : "full loop");
            }
        }
        if (v.flyTrickRem != 0.0f)
        {
            const float sgn = (v.flyTrickRem > 0.0f) ? 1.0f : -1.0f;
            const float step = fminf(fabsf(v.flyTrickRem), kTrickSpeed * dt);
            const float a = sgn * step;
            if (g_flyTrickFrameOldDbg) { v.flyR = V3RotAxis(v.flyR, v.flyF, a); v.flyU = V3RotAxis(v.flyU, v.flyF, a); }
            else v.flyRollCur += a;
            v.flyTrickRem -= a; v.flyTrickAng += a; v.flyTrickT += dt;
            v.flyLevelT = 0.0f;
            if (fabsf(v.flyTrickRem) < 0.001f)
            {
                v.flyTrickRem = 0.0f;
                v.flySideX = v.flySideY = 0.0f;
                if (g_flyTrickFrameOldDbg || fabsf(v.flyRollCur) < 0.001f) v.flyRollCur = 0.0f;
                checkpointf("FLYERTRICK \"%s\" #%u: roll done, %.0f deg in %.2f s",
                            v.cls.c_str(), (unsigned)vi, v.flyTrickAng * 57.29578f, v.flyTrickT);
            }
        }
        else if (v.flyRollCur != 0.0f && v.flyFlipTarget == 0.0f && fabsf(v.flyRollDelta) < 0.25f)
        {
            const float k = roundf(v.flyRollCur / 6.2831853f) * 6.2831853f;
            v.flyRollCur -= k; v.flyTiltR -= k;
            if (fabsf(fabsf(v.flyRollCur) - 3.1415927f) < 0.001f)
                v.flyTrickRem = ((v.flyRollDelta < 0.0f) ? -1.0f : 1.0f) * ((sqrtf(Vec3Dot(v.flyVel, v.flyVel)) > kMin * 0.9f) ? 10.210176f : 3.926991f);
            else v.flyTrickRem = -v.flyRollCur;
            v.flyTrickAng = 0.0f; v.flyTrickT = 0.0f;
        }
        {
            const bool isPlayer = ((int)vi == g_playerVehicle);
            const float lo = isPlayer ? g_minPlayerFlyHeight : g_minFlyHeight, hi = isPlayer ? g_maxPlayerFlyHeight : g_maxFlyHeight;
            float f = 1.0f;
            if (v.flyVel.m_Y < 0.0f)      f = Clamp01(((lo - pi.position.m_Y) * 0.5f) / v.flyVel.m_Y);
            else if (v.flyVel.m_Y > 0.0f) f = Clamp01(((hi - pi.position.m_Y) * 0.5f) / v.flyVel.m_Y);
            if (f < 1.0f)
            {
                const float level = fmaxf(-1.0f, fminf(1.0f, -Vec3Dot(v.flyF, kUp) / (kPitchRate * dt)));
                pit = level + (pit - level) * f * f;
            }
        }
        auto approach = [dt](float cur, float want, float acc, float dec) {
            const float a = ((cur >= 0.0f && want >= cur) || (cur <= 0.0f && want <= cur)) ? acc : dec;
            if (cur < want) return fminf(want, cur + a * dt);
            if (cur > want) return fmaxf(want, cur - a * dt);
            return cur;
        };
        v.flyW.m_X = approach(v.flyW.m_X, -pitchRateNow * pit * pitchMul, kPitchF, kPitchFD);
        v.flyW.m_Y = approach(v.flyW.m_Y, -turnRateNow * trn * turnMul, kTurnF, kTurnFD);
        if (landFactor != 0.0f) v.flyLevelT = 1.0f;
        else if (v.flyLevelT != 0.0f && v.flyLevelT < 0.8f)
        {
            if (aPit > 0.1f || aTrn > 0.1f) v.flyLevelT = 0.01f;
            else v.flyLevelT = fminf(1.0f, v.flyLevelT + dt);
        }
        else if (v.flyLevelT == 0.0f && aTrn > 0.3f) v.flyLevelT = 0.01f;
        if (v.flyLevelT >= 0.8f) { v.flyW.m_Z = -kLevelF * Vec3Dot(v.flyR, kUp); v.flyRollIn = 0.0f; }
        else v.flyW.m_Z = 0.0f;
        const float k = Clamp01(kMomF * dt);
        v.flyVel = Vec3Add(Vec3Scale(v.flyVel, 1.0f - k), Vec3Scale(vAir, k));
        const float along = Vec3Dot(v.flyVel, v.flyF);
        if (!g_hullBounceOld)
        {
            if (fabsf(along) > 1e-5f && (along > v.flyCmdSpeed + 1e-5f || (v.flyCmdSpeed > along + 1e-5f && along > 0.0f)))
                v.flyVel = Vec3Scale(v.flyVel, v.flyCmdSpeed / along);
        }
        else
        if (along > 0.0f && fabsf(along - v.flyCmdSpeed) > 1e-5f) v.flyVel = Vec3Scale(v.flyVel, v.flyCmdSpeed / along);
    }
    else if (v.flyState >= 4)
    {
        v.flyVel.m_Y += -9.8f * (1.0f - v.flyFrac) * dt;
        if (v.flyState == 4) { v.flyStateT -= dt; if (v.flyStateT < 0.0f) v.flyState = 5; }
        if (v.flyState == 5 && !g_flyCrashOldDbg && v.alive)
        {
            checkpointf("FLYER \"%s\" #%u: unmanned for 0.5 s in the air -> destroyed (T1d CRASHING -> CRASHED)", v.cls.c_str(), (unsigned)vi);
            ApplyDamageToVehicle(vi, v.hitPoints + 1.0f, placedRef, "crash");
            return;
        }
        if (v.flyState == 5) v.flyVel.m_Y -= 9.8f * v.flyFrac * dt;
    }
    else
    {
        v.flyVel = Vector3(0, 0, 0); v.flyW = Vector3(0, 0, 0);
        v.flyTiltP = v.flyTiltR = 0.0f;
    }

    if (v.flyState != 0)
    {
        const Vector3 wWorld = Vec3Add(Vec3Add(Vec3Scale(v.flyR, v.flyW.m_X), Vec3Scale(v.flyU, v.flyW.m_Y)), Vec3Scale(v.flyF, v.flyW.m_Z));
        const float wl = sqrtf(Vec3Dot(wWorld, wWorld));
        if (wl > 0.0001f)
        {
            const Vector3 ax = Vec3Scale(wWorld, 1.0f / wl);
            v.flyR = V3RotAxis(v.flyR, ax, wl * dt); v.flyU = V3RotAxis(v.flyU, ax, wl * dt); v.flyF = V3RotAxis(v.flyF, ax, wl * dt);
        }
        v.flyF = V3Norm(v.flyF); v.flyR = V3Norm(Vec3Cross(v.flyU, v.flyF)); v.flyU = Vec3Cross(v.flyF, v.flyR);
        latAcc = Vec3Scale(Vec3Cross(wWorld, v.flyVel), 1.0f / fmaxf(kTopSpeed, 1.0f));
    }
    const Vector3 pos = pi.position;
    Vector3 np = Vec3Add(pos, Vec3Scale(v.flyVel, dt));
    {
        const bool isPlayer = ((int)vi == g_playerVehicle);
        const float lo = isPlayer ? g_minPlayerFlyHeight : g_minFlyHeight, hi = isPlayer ? g_maxPlayerFlyHeight : g_maxFlyHeight;
        np.m_Y = fmaxf(lo - 0.2f, fminf(hi + 0.2f, np.m_Y));
    }
    if (v.flyState >= 1 && v.flyState <= 3)
    {
        const float fr = (v.flyState == 2) ? 1.0f : v.flyFrac;
        const float wantP = thr * kThrPitch * fr + (g_flyTrickFrameOldDbg ? v.flyFlipCur : -v.flyFlipCur);
        const float wantR = -Vec3Dot(latAcc, v.flyR) * kBank + v.flyRollCur;
        v.flyTiltP += (wantP - v.flyTiltP) * kBankF * dt;
        v.flyTiltR += (wantR - v.flyTiltR) * kBankF * dt;
        v.flyRollDelta = wantR - v.flyTiltR;
        if (v.flyFlipTarget != 0.0f) v.flyInFlip = true;
        else if (v.flyInFlip && fabsf(wantP - v.flyTiltP) < 0.01f) v.flyInFlip = false;
    }

    auto hullRespond = [&](const Vector3& n) -> bool
    {
        const float fApproach = Vec3Dot(n, v.flyVel);
        if (!(fApproach < 0.0f)) return false;
        const float fBounce = -1.4f * fApproach;
        Vector3 bv = Vec3Add(v.flyVel, Vec3Scale(n, -fApproach));
        const float bl = sqrtf(Vec3Dot(bv, bv));
        float fDrag = (bl > 0.0001f) ? fBounce * 0.125f / bl : 1.0f;
        if (fDrag > 1.0f) fDrag = 1.0f;
        bv = Vec3Add(bv, Vec3Scale(bv, -fDrag));
        v.flyVel = Vec3Add(bv, Vec3Scale(n, fBounce + fApproach));
        const float spd = sqrtf(Vec3Dot(v.flyVel, v.flyVel));
        if (spd > 0.01f)
        {
            const float fBlend = fminf(1.0f, spd / 40.0f + 0.01f) * 0.3f;
            Vector3 vDir = Vec3Add(Vec3Scale(v.flyF, 1.0f - fBlend), Vec3Scale(n, fBlend));
            vDir = Vec3Add(vDir, Vec3Scale(Vec3Scale(v.flyVel, 1.0f / spd), 0.3f));
            v.flyF = V3Norm(vDir);
            v.flyR = V3Norm(Vec3Cross(v.flyU, v.flyF));
            v.flyU = Vec3Cross(v.flyF, v.flyR);
            if (g_flyerHullDbg) s_flyerHull[vi].blends++;
        }
        v.flyStrafeX = Vec3Dot(v.flyVel, v.flyR);
        v.flyStrafeY = Vec3Dot(v.flyVel, v.flyU);
        return true;
    };
    bool roofContact = false; Vector3 roofN(0.0f, -1.0f, 0.0f);
    bool crossedFloor = false;
    Vector3 sbSweptNp = np;
    if (v.flyState != 0)
    {
        bool wallContact = false;
        Vector3 preResolve = np;
        Vector3 sweepHit(0.0f, 0.0f, 0.0f);
        Vector3 sweepN(0.0f, 0.0f, 0.0f); bool haveSweepN = false;
        size_t wallPlaced = SIZE_MAX;
        if (g_flyerHullMode != 1)
        {
            const Vector3 stp(np.m_X - pos.m_X, np.m_Y - pos.m_Y, np.m_Z - pos.m_Z);
            const float sl = sqrtf(Vec3Dot(stp, stp));
            if (sl > 0.01f)
            {
                float hd; Vector3 hp; size_t blockedIdx = SIZE_MAX;
                const bool roofRule = !g_spaceBoardOld;
                const float roofReach = (roofRule && stp.m_Y > 0.0f) ? d.hullRadius : 0.0f;
                g_rayBlockFromBelow = roofRule; g_rayWantNormal = !g_hullBounceOld;
                bool swept = FireRayHitTest(pos, Vector3(stp.m_X / sl, stp.m_Y / sl, stp.m_Z / sl), sl + roofReach, uniqueModels, placedRef,
                                   hd, hp, v.placedIndex,  false, &blockedIdx, false, false, false,
                                    true);
                g_rayBlockFromBelow = false; g_rayWantNormal = false;
                const bool roofHit = swept && g_rayHitFromBelow;
                if (swept && g_rayHitNormalOk) { sweepN = g_rayHitNormal; haveSweepN = true; }
                crossedFloor = g_raySawFloorFromAbove;
                if (swept && !roofHit && hd > sl) swept = false;
                if (roofHit) { roofContact = true; roofN = g_rayHitBelowNormal; }
                if (swept)
                {
                    const float keep = roofHit
                        ? fmaxf(hd - roofReach - 0.25f, -0.25f) / sl
                        : (g_flyerHullMode == 3)
                        ? fmaxf(0.0f, hd - 0.25f) / sl
                        : (hd - 0.25f) / sl;
                    np = Vector3(pos.m_X + stp.m_X * keep, pos.m_Y + stp.m_Y * keep, pos.m_Z + stp.m_Z * keep);
                    wallContact = true;
                    preResolve = np;
                    sweepHit = hp;
                    wallPlaced = blockedIdx;
                    if (g_flyerHullDbg) s_flyerHull[vi].swHits++;
                    if (g_flyerHullDbg && blockedIdx != SIZE_MAX && blockedIdx < placedRef.size()
                        && placedRef[blockedIdx].modelIndex < uniqueModels.size())
                        s_flyerHull[vi].blk = uniqueModels[placedRef[blockedIdx].modelIndex].debugName;
                    if (g_flyHullDbg && aiPilot && blockedIdx != SIZE_MAX && blockedIdx < placedRef.size()
                        && placedRef[blockedIdx].modelIndex < uniqueModels.size())
                    {
                        FlyHullRec2& r = s_flyHull2[vi];
                        if (r.pilot != v.pilot) { FlyHullRec2 nr; nr.pilot = v.pilot; nr.rid = ++g_flyHullSerial; r = nr; }
                        const std::string& mn = uniqueModels[placedRef[blockedIdx].modelIndex].debugName;
                        const int bc = FlyHullBodyClass(mn);
                        ++r.frames[bc];
                        const float now = MissionClockSec();
                        auto it = r.lastHit.find(blockedIdx);
                        const bool ep = (it == r.lastHit.end()) || (now - it->second >= 1.0f);
                        if (ep)
                        {
                            ++r.episodes[bc]; r.lastHit[blockedIdx] = now;
                            const Vector3& bp = placedRef[blockedIdx].position;
                            Vector3 nrm(hp.m_X - bp.m_X, hp.m_Y - bp.m_Y, hp.m_Z - bp.m_Z);
                            const float nl = sqrtf(Vec3Dot(nrm, nrm));
                            if (nl > 0.01f) nrm = Vec3Scale(nrm, 1.0f / nl);
                            const float sp = sqrtf(Vec3Dot(v.flyVel, v.flyVel));
                            float appr = 0.0f;
                            if (nl > 0.01f && sp > 0.01f)
                                appr = acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(Vec3Scale(v.flyVel, 1.0f / sp), Vec3Scale(nrm, -1.0f))))) * 57.29578f;
                            const Vector3 nose = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
                            const Vector3 cd(bp.m_X - pos.m_X, bp.m_Y - pos.m_Y, bp.m_Z - pos.m_Z);
                            const float cdl = sqrtf(Vec3Dot(cd, cd));
                            const float offNose = (cdl > 0.5f) ? acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(cd, nose) / cdl))) * 57.29578f : 0.0f;
                            const float contactM = sqrtf((hp.m_X - pos.m_X) * (hp.m_X - pos.m_X) + (hp.m_Y - pos.m_Y) * (hp.m_Y - pos.m_Y) + (hp.m_Z - pos.m_Z) * (hp.m_Z - pos.m_Z));
                            float bAng = -1.0f, trn1 = 0.0f, pit1 = 0.0f, thr1 = 0.0f;
                            for (const FlyHullHist& hh : r.hist)
                            {
                                if (fabsf(hh.t - (now - 1.0f)) < 0.15f)
                                {
                                    Vector3 dd(bp.m_X - hh.pos.m_X, bp.m_Y - hh.pos.m_Y, bp.m_Z - hh.pos.m_Z);
                                    const float dl = sqrtf(Vec3Dot(dd, dd));
                                    if (dl > 0.5f) bAng = acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(dd, hh.f) / dl))) * 57.29578f;
                                    trn1 = hh.trn; pit1 = hh.pit; thr1 = hh.thr;
                                    break;
                                }
                            }
                            checkpointf("FLYHULL t=%.1f \"%s\" #%u pilot %d BODY \"%s\" class %s | contact %.1f m ahead, approach %.0f deg, speed %.1f, alt %.1f, body %.0f deg off the nose | 1 s before: body %.0f deg off the nose, turn %.2f pitch %.2f thr %.2f | state %d takeoffrun %d pos (%.1f,%.1f,%.1f) | episode %u",
                                        now, v.cls.c_str(), (unsigned)vi, v.pilot, mn.c_str(), kFlyHullBody[bc], contactM, appr, sp, h, offNose, bAng, trn1, pit1, thr1,
                                        v.flyState, v.aiTakeoffRun ? 1 : 0, pos.m_X, pos.m_Y, pos.m_Z, r.episodes[bc]);
                            {
                                Vector3 pf(v.flyF.m_X, 0.0f, v.flyF.m_Z);
                                const float pfl = sqrtf(Vec3Dot(pf, pf));
                                if (pfl > 1e-4f) pf = Vec3Scale(pf, 1.0f / pfl); else pf = Vector3(0, 0, 1);
                                const float pr = fmaxf(15.0f, d.hullRadius);
                                const float pmax = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : 30.0f;
                                const float pahea = fmaxf(1.0f, pmax);
                                Vector3 plat = Vec3Cross(pf, Vector3(0, 1, 0));
                                const float pll = sqrtf(Vec3Dot(plat, plat));
                                if (pll > 1e-4f) plat = Vec3Scale(plat, 1.0f / pll);
                                char pb[240]; int pn = 0;
                                for (int k = -1; k <= 1; ++k)
                                {
                                    const Vector3 st(pos.m_X + plat.m_X * pr * (float)k, pos.m_Y + 1.0f,
                                                     pos.m_Z + plat.m_Z * pr * (float)k);
                                    float phd; Vector3 php;
                                    const bool phit = FireRayHitTest(st, pf, pahea, uniqueModels, placedRef, phd, php,
                                                                     v.placedIndex,  false, nullptr,
                                                                     false, false, false,  true);
                                    pn += snprintf(pb + pn, sizeof(pb) - (size_t)pn, " %s%.1f",
                                                   phit ? "" : "MISS", phit ? phd : 0.0f);
                                    if (pn >= (int)sizeof(pb) - 24) break;
                                }
                                checkpointf("FLYHULL probe-at-contact t=%.1f \"%s\" #%u: corridor r %.1f m ahead %.1f m ->%s (centre, left rail, right rail; MISS = no hit along that ray)",
                                            now, v.cls.c_str(), (unsigned)vi, pr, pahea, pb);
                            }
                        }
                    }
                }
            }
        }
        sbSweptNp = np;
        if (g_flyerHullMode == 0 || g_flyerHullMode == 3 || h < 8.0f)
        {
            const Vector3 before = np;
            g_collideAsVehicle = true;
            ResolveSoldierCollision(np, pos.m_Y + 0.5f, pos.m_Y + 3.0f, uniqueModels, placedRef, nullptr, v.placedIndex, d.hullRadius, 0.5f);
            g_collideAsVehicle = false;
            if (g_flyerHullDbg)
            {
                const float pdx = np.m_X - before.m_X, pdz = np.m_Z - before.m_Z;
                if (pdx * pdx + pdz * pdz > 0.0001f) s_flyerHull[vi].pushFrames++;
            }
            {
                const float pdx = np.m_X - before.m_X, pdz = np.m_Z - before.m_Z;
                if (pdx * pdx + pdz * pdz > 0.0001f) wallContact = true;
            }
        }
        if ((g_flyerHullMode == 0 || g_flyerHullMode == 3 || g_flyerHullMode == 4 || !g_vehCrashOldDbg) && wallContact && v.flyState == 2)
        {
            const Vector3 push(np.m_X - preResolve.m_X, 0.0f, np.m_Z - preResolve.m_Z);
            const float pl = sqrtf(Vec3Dot(push, push));
            Vector3 n(0.0f, 0.0f, 0.0f);
            bool haveN = false;
            if (roofContact) { n = roofN; haveN = true; }
            else if (haveSweepN && pl <= 0.01f) { n = sweepN; haveN = true; }
            else if (pl > 0.01f) { n = Vec3Scale(push, 1.0f / pl); haveN = true; }
            else if (g_flyerHullMode == 4 || !g_vehCrashOldDbg)
            {
                const Vector3 d(sweepHit.m_X - np.m_X, (pos.m_Y + 1.5f) - sweepHit.m_Y, sweepHit.m_Z - np.m_Z);
                const float dl = sqrtf(Vec3Dot(d, d));
                if (dl > 0.05f) { n = Vec3Scale(d, -1.0f / dl); haveN = true; }
            }
            const bool closing = haveN && Vec3Dot(n, v.flyVel) < 0.0f;
            if (!g_vehCrashOldDbg && haveN)
            {
                float otherInflict = 1.0f, otherMax = 0.0f;
                const bool otherIsVehicle = (wallPlaced != SIZE_MAX && wallPlaced < placedRef.size() && placedRef[wallPlaced].isVehicle);
                if (!otherIsVehicle && (g_vehCrashWallCoolDbg || v.wallCrashCool <= 0.0f))
                {
                    FlyerWorldCrash(vi, n, placedRef, otherInflict, otherMax, "world");
                    v.wallCrashCool = 0.9f;
                }
            }
            if (haveN && (g_hullBounceOld || closing))
            {
                float spd = sqrtf(Vec3Dot(v.flyVel, v.flyVel));
                const float fApproach = Vec3Dot(n, v.flyVel);
                if ((!g_hullBounceOld || (g_flyerBounceDbg && g_vehCrashOldDbg)) && fApproach < 0.0f)
                {
                    const float fBounce = -1.4f * fApproach;
                    Vector3 bv = Vec3Add(v.flyVel, Vec3Scale(n, -fApproach));
                    const float bl = sqrtf(Vec3Dot(bv, bv));
                    float fDrag = (bl > 0.0001f) ? fBounce * 0.125f / bl : 1.0f;
                    if (fDrag > 1.0f) fDrag = 1.0f;
                    bv = Vec3Add(bv, Vec3Scale(bv, -fDrag));
                    bv = Vec3Add(bv, Vec3Scale(n, fBounce + fApproach));
                    v.flyVel = bv;
                    spd = sqrtf(Vec3Dot(v.flyVel, v.flyVel));
                }
                if (spd > 0.01f)
                {
                    const float fImpact = fminf(1.0f, spd / 40.0f + 0.01f);
                    const float fBlend = fImpact * 0.3f;
                    Vector3 vDir = Vec3Add(Vec3Scale(v.flyF, 1.0f - fBlend), Vec3Scale(n, fBlend));
                    vDir = Vec3Add(vDir, Vec3Scale(Vec3Scale(v.flyVel, 1.0f / spd), 0.3f));
                    v.flyF = V3Norm(vDir);
                    v.flyR = V3Norm(Vec3Cross(v.flyU, v.flyF));
                    v.flyU = Vec3Cross(v.flyF, v.flyR);
                    if (g_flyerHullDbg) s_flyerHull[vi].blends++;
                    if (!g_hullBounceOld)
                    {
                        v.flyStrafeX = Vec3Dot(v.flyVel, v.flyR);
                        v.flyStrafeY = Vec3Dot(v.flyVel, v.flyU);
                    }
                }
            }
        }
    }
    if (g_flyRouteTrace == (int)vi && v.flyState == 2) checkpointf("HBDBG wall t=%.2f pos (%.2f,%.2f,%.2f) swept (%.2f,%.2f,%.2f) np (%.2f,%.2f,%.2f) roof %d vel (%.1f,%.1f,%.1f) F (%.2f,%.2f,%.2f) cmd %.1f", MissionClockSec(), pos.m_X, pos.m_Y, pos.m_Z, sbSweptNp.m_X, sbSweptNp.m_Y, sbSweptNp.m_Z, np.m_X, np.m_Y, np.m_Z, roofContact ? 1 : 0, v.flyVel.m_X, v.flyVel.m_Y, v.flyVel.m_Z, v.flyF.m_X, v.flyF.m_Y, v.flyF.m_Z, v.flyCmdSpeed);
    if (roofContact)
    {
        const float into = -Vec3Dot(v.flyVel, roofN);
        if (into > 0.0f) v.flyVel = Vec3Add(v.flyVel, Vec3Scale(roofN, into));
    }
    float newGround = groundY; Vector3 gn2(0.0f, 1.0f, 0.0f);
    const uint64_t flyG1 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
    const float groundQueryY = ((!g_spaceBoardOld && v.flyState != 0 && pos.m_Y > np.m_Y) ? pos.m_Y : np.m_Y) + 0.5f;
    if (!g_spaceBoardOld && v.flyState != 0 && !crossedFloor) g_groundStepReachOverride = -0.5f;
    const bool haveNewGround = GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, np.m_X, groundQueryY, np.m_Z, v.groundHint, newGround, gn2, v.placedIndex);
    g_groundStepReachOverride = -1000.0f;
    if (g_ordProf) g_flyGroundUs += sceKernelGetProcessTimeWide() - flyG1;
    if (v.crashCooldown > 0.0f) v.crashCooldown -= dt;
    if (v.wallCrashCool > 0.0f) v.wallCrashCool -= dt;
    if (haveNewGround && v.flyState != 0 && np.m_Y < newGround + kLanded)
    {
        const float into = -Vec3Dot(v.flyVel, gn2);
        np.m_Y = newGround + kLanded;
        if (v.flyState == 3) {   }
        else if (v.flyState >= 4)
        {
            checkpointf("FLYER \"%s\": unmanned hull hit the ground at %.1f m/s", v.cls.c_str(), sqrtf(Vec3Dot(v.flyVel, v.flyVel)));
            ApplyDamageToVehicle(vi, v.hitPoints + 1.0f, placedRef, "crash");
            v.flyVel = Vector3(0, 0, 0);
        }
        else
        {
            if (v.flyState == 2 && into > 0.0f && v.crashCooldown <= 0.0f && !g_vehCrashOldDbg)
            {
                Vector3 gn = gn2;
                const float gnl = sqrtf(Vec3Dot(gn, gn));
                if (gnl > 1e-4f) gn = Vec3Scale(gn, 1.0f / gnl);
                FlyerWorldCrash(vi, gn, placedRef, 1.0f, 0.0f, "ground");
                v.crashCooldown = 0.9f;
            }
            else if (into > 4.0f && v.crashCooldown <= 0.0f && v.flyState == 2)
            {
                const float dmg = (into - 4.0f) * 30.0f;
                if (!g_spaceAssaultOn) ApplyDamageToVehicle(vi, dmg, placedRef, "crash");
                else { static uint32_t s_scrape = 0; if (s_scrape++ < 30) checkpointf("FLYER \"%s\": space hull scrape at %.1f m/s (no damage, OURS; replace: attack pattern)", v.cls.c_str(), into); }
                v.crashCooldown = 0.9f;
            }
            if (!g_hullBounceOld && v.flyState == 2 && v.alive)
            {
                Vector3 gn = gn2;
                const float gnl = sqrtf(Vec3Dot(gn, gn));
                if (gnl > 1e-4f) hullRespond(Vec3Scale(gn, 1.0f / gnl));
            }
            else
            {
            if (into > 0.0f) v.flyVel = Vec3Add(v.flyVel, Vec3Scale(gn2, into));
            if (v.flyState == 2 && Vec3Dot(v.flyF, gn2) < 0.0f) v.flyW.m_X = fminf(v.flyW.m_X, -0.3f);
            }
        }
    }
    if (!g_spaceBoardOld && v.flyState != 0)
    {
        const Vector3 mv(np.m_X - sbSweptNp.m_X, np.m_Y - sbSweptNp.m_Y, np.m_Z - sbSweptNp.m_Z);
        if (crossedFloor || Vec3Dot(mv, mv) > 1e-6f)
        {
            const Vector3 stp(np.m_X - pos.m_X, np.m_Y - pos.m_Y, np.m_Z - pos.m_Z);
            const float sl = sqrtf(Vec3Dot(stp, stp));
            float hd; Vector3 hp;
            g_rayWantNormal = !g_hullBounceOld;
            const bool fmHit = sl > 0.01f && FireRayHitTest(pos, Vector3(stp.m_X / sl, stp.m_Y / sl, stp.m_Z / sl), sl, uniqueModels, placedRef,
                                             hd, hp, v.placedIndex,  true, nullptr, false, false, false,  true);
            g_rayWantNormal = false;
            if (fmHit)
            {
                if (g_flyRouteTrace == (int)vi) checkpointf("HBDBG final t=%.2f pos (%.2f,%.2f,%.2f) swept (%.2f,%.2f,%.2f) np (%.2f,%.2f,%.2f) hd %.3f sl %.3f nOk %d n (%.2f,%.2f,%.2f) ground %d %.2f kL %.2f crossed %d roof %d vel (%.1f,%.1f,%.1f)", MissionClockSec(), pos.m_X, pos.m_Y, pos.m_Z, sbSweptNp.m_X, sbSweptNp.m_Y, sbSweptNp.m_Z, np.m_X, np.m_Y, np.m_Z, hd, sl, g_rayHitNormalOk ? 1 : 0, g_rayHitNormal.m_X, g_rayHitNormal.m_Y, g_rayHitNormal.m_Z, haveNewGround ? 1 : 0, newGround, kLanded, crossedFloor ? 1 : 0, roofContact ? 1 : 0, v.flyVel.m_X, v.flyVel.m_Y, v.flyVel.m_Z);
                if (!g_hullBounceOld && !crossedFloor && np.m_Y > sbSweptNp.m_Y + 1e-3f && haveNewGround && sbSweptNp.m_Y > newGround)
                    np = sbSweptNp;
                else
                {
                const float keep = (hd - 0.25f) / sl;
                np = Vector3(pos.m_X + stp.m_X * keep, pos.m_Y + stp.m_Y * keep, pos.m_Z + stp.m_Z * keep);
                }
                if (!g_hullBounceOld && v.flyState == 2 && v.alive)
                    hullRespond(g_rayHitNormalOk ? g_rayHitNormal : Vector3(-stp.m_X / sl, -stp.m_Y / sl, -stp.m_Z / sl));
            }
        }
    }
    if (g_mapBoundsValid)
    {
        const float m = 8.0f;
        const float minX = g_mapMinX + m, maxX = g_mapMinX + g_mapSizeX - m, minZ = g_mapMinZ + m, maxZ = g_mapMinZ + g_mapSizeZ - m;
        bool out = false;
        if (np.m_X < minX) { np.m_X = minX; out = true; }
        if (np.m_X > maxX) { np.m_X = maxX; out = true; }
        if (np.m_Z < minZ) { np.m_Z = minZ; out = true; }
        if (np.m_Z > maxZ) { np.m_Z = maxZ; out = true; }
        if (out && v.flyState == 2)
        {
            const Vector3 toC = V3Norm(Vector3(g_mapMinX + g_mapSizeX * 0.5f - np.m_X, 0.0f, g_mapMinZ + g_mapSizeZ * 0.5f - np.m_Z));
            v.flyW.m_Y = (Vec3Dot(Vec3Cross(v.flyF, toC), v.flyU) > 0.0f) ? kTurnRate : -kTurnRate;
        }
    }
    pi.position = np;

    if (g_flyerHullDbg && aiPilot && v.flyState != 0)
    {
        FlyerHullRec& r = s_flyerHull[vi];
        if (r.pilot != v.pilot) { FlyerHullRec nr; nr.pilot = v.pilot; nr.rid = ++g_flyerHullSerial; r = nr; }
        r.age += dt;
        if (v.flyState >= 1 && v.flyState <= 3) r.flySec += dt;
        if (v.aiHolding) r.holdSec += dt;
        const Vector3 stp(np.m_X - pos.m_X, np.m_Y - pos.m_Y, np.m_Z - pos.m_Z);
        const float sl = sqrtf(Vec3Dot(stp, stp));
        if (sl > 0.01f)
        {
            float hd; Vector3 hp;
            if (FireRayHitTest(pos, Vector3(stp.m_X / sl, stp.m_Y / sl, stp.m_Z / sl), sl, uniqueModels, placedRef,
                               hd, hp, v.placedIndex, true, nullptr, false, false, false,  true))
            {
                if (h < 8.0f) ++r.penBelow; else ++r.penAbove;
                r.penMax = fmaxf(r.penMax, sl);
            }
        }
        {
            Vector3 probe = np;
            g_collideAsVehicle = true;
            ResolveSoldierCollision(probe, np.m_Y + 0.5f, np.m_Y + 3.0f, uniqueModels, placedRef, nullptr, v.placedIndex, d.hullRadius, 0.5f);
            g_collideAsVehicle = false;
            const float pdx = probe.m_X - np.m_X, pdz = probe.m_Z - np.m_Z;
            const float pd = sqrtf(pdx * pdx + pdz * pdz);
            if (pd > 0.01f) { ++r.deepFrames; r.deepMax = fmaxf(r.deepMax, pd); }
        }
        r.sampleT -= dt;
        if (r.sampleT <= 0.0f)
        {
            const float sdx = np.m_X - r.samplePos.m_X, sdz = np.m_Z - r.samplePos.m_Z;
            if (v.flyState == 2 && sqrtf(sdx * sdx + sdz * sdz) < 1.0f)
            {
                r.stuckSec += 1.0f; r.stuckRun += 1.0f;
                if (r.stuckRun >= 3.0f && r.stuckRun < 3.5f)
                {
                    ++r.stuckRuns3;
                    checkpointf("FLYERHULL STUCK \"%s\" #%u pilot %d pos (%.1f,%.1f,%.1f) alt %.1f speed %.1f thr %.2f hold %d land %d sweeps %u pushes %u blends %u blocked by \"%s\" (3 s under 1 m)",
                                v.cls.c_str(), (unsigned)vi, v.pilot, np.m_X, np.m_Y, np.m_Z, h, v.flySpeed, thr,
                                v.aiHolding ? 1 : 0, v.aiLandReq ? 1 : 0, r.swHits, r.pushFrames, r.blends, r.blk.c_str());
                }
            }
            else r.stuckRun = 0.0f;
            r.samplePos = np; r.sampleT = 1.0f;
        }
        r.logT += dt;
        if (r.logT >= 10.0f)
        {
            r.logT = 0.0f;
            checkpointf("FLYERHULL rid=%u age=%.1f #%u \"%s\" team %d pos (%.1f,%.1f,%.1f) penBelow %u penAbove %u penMax %.1f deep %u deepMax %.1f flysec %.1f stuck %.1f stuck3 %u sw %u push %u blend %u hold %.1f",
                        r.rid, r.age, (unsigned)vi, v.cls.c_str(), v.team, np.m_X, np.m_Y, np.m_Z,
                        r.penBelow, r.penAbove, r.penMax, r.deepFrames, r.deepMax, r.flySec, r.stuckSec, r.stuckRuns3,
                        r.swHits, r.pushFrames, r.blends, r.holdSec);
        }
    }

    if (g_spaceBoardDbg && aiPilot && v.flyState != 0)
    {
        static uint32_t s_sbPass[2][3] = {}; static uint32_t s_sbRoofStop[2] = {}; static float s_sbT = 0.0f;
        int rgn = -1;
        for (size_t k = 0; k < g_landingRegions.size(); ++k)
            if (RegionIntersectionFactor(g_landingRegions[k], pos, 0.01f) > 0.0f) { rgn = (int)k; break; }
        if (roofContact) ++s_sbRoofStop[rgn >= 0 ? 1 : 0];
        const Vector3 stp(np.m_X - pos.m_X, np.m_Y - pos.m_Y, np.m_Z - pos.m_Z);
        const float sl = sqrtf(Vec3Dot(stp, stp));
        if (sl > 0.01f)
        {
            const Vector3 sd(stp.m_X / sl, stp.m_Y / sl, stp.m_Z / sl);
            float hd; Vector3 hp; size_t bi = SIZE_MAX; int kind = -1;
            g_rayBlockFromBelow = true;
            if (FireRayHitTest(pos, sd, sl, uniqueModels, placedRef, hd, hp, v.placedIndex, false, &bi, false, false, false,  true))
                kind = g_rayHitFromBelow ? 0 : 1;
            g_rayBlockFromBelow = false;
            if (kind < 0 && FireRayHitTest(pos, sd, sl, uniqueModels, placedRef, hd, hp, v.placedIndex, true, &bi, false, false, false,  true))
                kind = 2;
            if (kind >= 0)
            {
                ++s_sbPass[rgn >= 0 ? 1 : 0][kind];
                int own = 0;
                if (rgn >= 0)
                {
                    float best = 1e30f;
                    for (const CommandPostState& c : g_commandPosts)
                    {
                        const Vector3 dd(c.position.m_X - g_landingRegions[(size_t)rgn].pos.m_X, c.position.m_Y - g_landingRegions[(size_t)rgn].pos.m_Y, c.position.m_Z - g_landingRegions[(size_t)rgn].pos.m_Z);
                        const float d2 = Vec3Dot(dd, dd);
                        if (d2 < best) { best = d2; own = c.team; }
                    }
                }
                static uint32_t s_sbLog = 0, s_sbLogIn = 0;
                if (rgn >= 0 ? (s_sbLogIn++ < 400u) : (s_sbLog++ < 40u))
                    checkpointf("SPACEBOARD pass t=%.2f \"%s\" #%u pilot %d team %d %s rgn \"%s\" own %d | from (%.1f,%.1f,%.1f) step (%.2f,%.2f,%.2f) hit %.2f m at y %.1f body \"%s\" | state %d speed %.1f",
                                g_aiClock, v.cls.c_str(), (unsigned)vi, v.pilot, pi.team, kind == 0 ? "ROOF" : kind == 1 ? "WALL" : "FLOOR",
                                rgn >= 0 ? g_landingRegions[(size_t)rgn].name.c_str() : "-", own, pos.m_X, pos.m_Y, pos.m_Z, stp.m_X, stp.m_Y, stp.m_Z, hd, hp.m_Y,
                                (bi < placedRef.size() && placedRef[bi].modelIndex < uniqueModels.size()) ? uniqueModels[placedRef[bi].modelIndex].debugName.c_str() : "?",
                                v.flyState, sqrtf(Vec3Dot(v.flyVel, v.flyVel)));
            }
        }
        if (g_aiClock - s_sbT >= 30.0f)
        {
            s_sbT = g_aiClock;
            checkpointf("SPACEBOARD passes t=%.0f: in a hangar roof %u wall %u floor %u | outside roof %u wall %u floor %u | roof stops (the rule) hangar %u outside %u",
                        g_aiClock, s_sbPass[1][0], s_sbPass[1][1], s_sbPass[1][2], s_sbPass[0][0], s_sbPass[0][1], s_sbPass[0][2], s_sbRoofStop[1], s_sbRoofStop[0]);
        }
    }
    if (g_flyHullDbg && aiPilot && v.flyState != 0)
    {
        {
            static bool s_flyHullRegionsListed = false;
            if (!s_flyHullRegionsListed)
            {
                s_flyHullRegionsListed = true;
                checkpointf("FLYHULL regions: %u in this level (the danger test is T1d FlyRegionManager::RayTest)", (unsigned)g_allRegionsByName.size());
                for (const DeathRegionInfo& rr : g_allRegionsByName)
                    checkpointf("FLYHULL region \"%s\" type %s pos (%.1f,%.1f,%.1f) size (%.1f,%.1f,%.1f)",
                                rr.name.c_str(), rr.type.c_str(), rr.pos.m_X, rr.pos.m_Y, rr.pos.m_Z,
                                rr.size.m_X, rr.size.m_Y, rr.size.m_Z);
            }
        }
        FlyHullRec2& r = s_flyHull2[vi];
        if (r.pilot != v.pilot) { FlyHullRec2 nr; nr.pilot = v.pilot; nr.rid = ++g_flyHullSerial; r = nr; }
        r.age += dt;
        if (v.flyState >= 1 && v.flyState <= 3) r.flySec += dt;
        const float now = MissionClockSec();
        FlyHullHist hh; hh.t = now; hh.pos = np; hh.f = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
        hh.trn = trn; hh.pit = pit; hh.thr = thr;
        r.hist.push_back(hh);
        while (!r.hist.empty() && r.hist.front().t < now - 2.5f) r.hist.erase(r.hist.begin());
        r.logT += dt;
        if (r.logT >= 10.0f)
        {
            r.logT = 0.0f;
            checkpointf("FLYHULL rid=%u age=%.1f #%u \"%s\" team %d flysec %.1f | contacts (frames/episodes) frigate %u/%u capital %u/%u asteroid %u/%u hangar %u/%u static %u/%u",
                        r.rid, r.age, (unsigned)vi, v.cls.c_str(), v.team, r.flySec,
                        r.frames[0], r.episodes[0], r.frames[1], r.episodes[1], r.frames[2], r.episodes[2],
                        r.frames[3], r.episodes[3], r.frames[4], r.episodes[4]);
        }
    }

    if (g_speedAiDbg && v.pilot >= 0 && v.flyState != 0)
    {
        const Vector3 stp(np.m_X - pos.m_X, np.m_Y - pos.m_Y, np.m_Z - pos.m_Z);
        const float sl = sqrtf(Vec3Dot(stp, stp));
        if (sl > 0.01f)
        {
            float hd; Vector3 hp;
            if (FireRayHitTest(pos, Vector3(stp.m_X / sl, stp.m_Y / sl, stp.m_Z / sl), sl, uniqueModels, placedRef, hd, hp, v.placedIndex))
            { ++g_speedAi.passFrames; g_speedAi.passMax = fmaxf(g_speedAi.passMax, sl); }
        }
    }

    {
        const float normNow = (kMaxRaw > 0.1f) ? Vec3Dot(v.flyVel, v.flyF) / kMaxRaw : 0.0f;
        const float normPrev = (kMaxRaw > 0.1f) ? v.flySpeed / kMaxRaw : 0.0f;
        if (v.flyState == 2 && !g_flySoundOldDbg) FlyerBoostSounds(v.cls, normNow, normPrev, &pi.position);
    }
    v.flySpeed = fmaxf(0.0f, Vec3Dot(v.flyVel, v.flyF));
    v.flying = (v.flyState != 0);
    v.landing = (v.flyState == 3);
    v.yaw = atan2f(-v.flyF.m_X, -v.flyF.m_Z);
    if (g_arcTakeoffDbg && v.pilot >= 0 && fabsf(trn) > 0.3f && v.flyState != 0)
    {
        static std::map<size_t, std::pair<float, float>> s_turnPrev;
        auto& pp = s_turnPrev[vi];
        const float dy = (pp.second > 0.0f) ? AngleDiff(pp.first, v.yaw) : 0.0f;
        pp.first = v.yaw; pp.second += dt;
        if (pp.second >= 0.1f)
        {
            pp.second = 0.0f;
            checkpointf("ARCTURN #%u st %d trn %+.2f w.y %+.3f yaw %.1f dyaw %+.1f | turnRate %.2f flySpeed %.1f (T1d: turn word + = right)",
                        (unsigned)vi, v.flyState, trn, v.flyW.m_Y, v.yaw * 57.29578f, dy * 57.29578f, turnRateNow, v.flySpeed);
        }
    }

    v.aimPitch = asinf(fmaxf(-1.0f, fminf(1.0f, v.flyF.m_Y)));
    v.tiltPitch = v.flyTiltP; v.tiltRoll = v.flyTiltR;
    v.liftVelY = v.flyVel.m_Y; v.turnVel = -v.flyW.m_Y;
    v.driveVelX = 0.0f; v.driveVelZ = 0.0f;
    v.throttleIn = thr;
    if (aiPilot && !g_flyerNavOldDbg && v.aiTakeoffRun && v.flyState != 0)
    {
        v.aiTakeoffRoofT -= dt;
        const float rdx = pi.position.m_X - v.aiTakeoffRunFrom.m_X, rdz = pi.position.m_Z - v.aiTakeoffRunFrom.m_Z;
        const float runM = sqrtf(rdx * rdx + rdz * rdz);
        bool done = (v.flyState == 3 || runM >= 200.0f);
        if (!done && v.aiTakeoffRoofT <= 0.0f)
        {
            v.aiTakeoffRoofT = 0.5f;
            float hd; Vector3 hp;
            if (!FireRayHitTest(pi.position, Vector3(0.0f, 1.0f, 0.0f), 100.0f, uniqueModels, placedRef, hd, hp,
                                v.placedIndex,  true, nullptr,  false,  true))
                done = true;
        }
        if (done)
        {
            v.aiTakeoffRun = false;
            if (nav) { nav->offAge = nav->age; nav->runM = runM; }
            checkpointf("FLYERNAV \"%s\" #%u: ROOF CLEAR after %.0f m (state %d, speed %.1f) - now steers at its goal (T1d UnitFlyAgent state 2 -> 4)",
                        v.cls.c_str(), (unsigned)vi, runM, v.flyState, v.flySpeed);
        }
    }
    if (nav)
    {
        if (v.flyState == 2)
        {
            nav->speedMax = fmaxf(nav->speedMax, v.flySpeed);
            nav->flySec += dt;
            const Vector3 stp(np.m_X - pos.m_X, np.m_Y - pos.m_Y, np.m_Z - pos.m_Z);
            const float sl = sqrtf(Vec3Dot(stp, stp));
            if (sl > 0.01f)
            {
                float hd; Vector3 hp;
                if (FireRayHitTest(pos, Vector3(stp.m_X / sl, stp.m_Y / sl, stp.m_Z / sl), sl, uniqueModels, placedRef, hd, hp, v.placedIndex))
                { ++nav->clips; nav->clipMax = fmaxf(nav->clipMax, sl); }
            }
        }
        nav->sampleT -= dt;
        if (nav->sampleT <= 0.0f)
        {
            const float sdx = pi.position.m_X - nav->samplePos.m_X, sdz = pi.position.m_Z - nav->samplePos.m_Z;
            if (v.flyState == 2 && !v.aiLandReq && !v.aiHolding && sqrtf(sdx * sdx + sdz * sdz) < 1.0f) nav->stuckSec += 1.0f;
            nav->samplePos = pi.position; nav->sampleT = 1.0f;
        }
        nav->logT += dt;
        if (nav->logT >= 5.0f)
        {
            nav->logT = 0.0f;
            float runNow = nav->runM;
            if (v.aiTakeoffRun)
            {
                const float rdx = pi.position.m_X - v.aiTakeoffRunFrom.m_X, rdz = pi.position.m_Z - v.aiTakeoffRunFrom.m_Z;
                runNow = sqrtf(rdx * rdx + rdz * rdz);
            }
            checkpointf("FLYERNAV rid=%u age=%.1f #%u \"%s\" team %d state %d hold %d land %d pilot %d pos (%.1f,%.1f,%.1f) speed %.1f classmax %.1f run %d runm %.1f stuck %.1f clips %u flysec %.1f lift %.2f off %.2f speedmax %.1f",
                        nav->rid, nav->age, (unsigned)vi, v.cls.c_str(), v.team, v.flyState,
                        v.aiHolding ? 1 : 0, v.aiLandReq ? 1 : 0, v.pilot,
                        pi.position.m_X, pi.position.m_Y, pi.position.m_Z, v.flySpeed, kMaxRaw,
                        v.aiTakeoffRun ? 1 : 0, runNow, nav->stuckSec, nav->clips, nav->flySec,
                        nav->liftAge, nav->offAge, nav->speedMax);
        }
    }

    {
        Vector3 R = v.flyR, U = v.flyU, F = v.flyF;
        if (!g_flyTrickFrameOldDbg)
        {
            if (v.flyTiltR != 0.0f) { R = V3RotAxis(R, F, v.flyTiltR); U = V3RotAxis(U, F, v.flyTiltR); }
            if (v.flyTiltP != 0.0f) { U = V3RotAxis(U, R, -v.flyTiltP); F = V3RotAxis(F, R, -v.flyTiltP); }
        }
        else
        {
        if (v.flyTiltP != 0.0f) { U = V3RotAxis(U, R, -v.flyTiltP); F = V3RotAxis(F, R, -v.flyTiltP); }
        if (v.flyTiltR != 0.0f) { R = V3RotAxis(R, F, v.flyTiltR); U = V3RotAxis(U, F, v.flyTiltR); }
        }
        pi.rotation = QuatFromRows(R, U, F);
    }
    if ((int)vi == g_playerVehicle)
    {
        static float s_logT = 0.0f; s_logT += dt;
        if (s_logT >= (g_flyTrace ? 0.1f : 1.0f))
        {
            s_logT = 0.0f;
            const Vector3 drawnR = V3RotAxis(v.flyR, v.flyF, v.flyTiltR);
            checkpointf("FLYER \"%s\": st %d frac %.2f spd %.2f cmd %.2f pos (%.1f %.2f %.1f) h %.2f F (%.3f %.3f %.3f) R.y %.3f drawn %.3f w (%.3f %.3f %.3f) tilt %.3f %.3f in %.2f %.2f %.2f %.2f",
                v.cls.c_str(), v.flyState, v.flyFrac, v.flySpeed, v.flyCmdSpeed, np.m_X, np.m_Y, np.m_Z, h, v.flyF.m_X, v.flyF.m_Y, v.flyF.m_Z,
                v.flyR.m_Y, drawnR.m_Y, v.flyW.m_X, v.flyW.m_Y, v.flyW.m_Z, v.flyTiltP, v.flyTiltR, thr, str, trn, pit);
        }
    }
}

