
#pragma once

static bool g_targetMgrOldDbg = false;
static bool g_targetMgrEmptyOldDbg = false;
static bool g_targetMgrDbg = false;
static bool g_lockNameOld = false;
static bool g_lockHudOld = false;

struct TargetMgrSlot
{
    int veh = -1;
    float timer = 0.0f;
    bool visible = false, friendly = false, locked = false;
};
struct TargetMgrState
{
    TargetMgrSlot slot[64];
    int lockedVeh = -1;
    int forceNewLock = 0;
    float timeSinceForce = 0.0f;
    int history[64]; int histNext = 0, histCount = 0;
    int mask = 0; float lockDist = 100.0f, loseDist = 110.0f;
    int visCursor = 0;
    bool active = false;
    float lockHeldSec = 0.0f; bool lockPrev = false;
    int ownVeh = -1;
    int myTeam = 0;
};
static TargetMgrState g_tmgr;
static const int kTmgrSys = 100000;

static void TmgrHistClear() { g_tmgr.histNext = 0; g_tmgr.histCount = 0; }
static void TmgrHistAdd(int v) { if (g_tmgr.histCount < 64) ++g_tmgr.histCount; g_tmgr.history[g_tmgr.histNext++] = v; if (g_tmgr.histNext >= 64) g_tmgr.histNext = 0; }
static bool TmgrHistCheck(int v) { for (int i = 0; i < g_tmgr.histCount; ++i) if (g_tmgr.history[i] == v) return true; return false; }

static int TmgrHealthType(const VehicleState& t) { return t.isTurret ? 4 : 3; }
static bool TmgrIsFlyer(const VehicleState& t)
{
    auto it = g_vehicleClassDefs.find(t.cls);
    return it != g_vehicleClassDefs.end() && it->second.IsFlyer();
}

static Vector3 TmgrVehCenter(const VehicleState& t, const std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels)
{
    const PlacedInstance& pi = placedRef[t.placedIndex];
    if (pi.modelIndex < uniqueModels.size())
    {
        const Vector3 c = QuatRotateVector(pi.rotation, uniqueModels[pi.modelIndex].boundCenter);
        return Vector3(pi.position.m_X + c.m_X, pi.position.m_Y + c.m_Y, pi.position.m_Z + c.m_Z);
    }
    return Vector3(pi.position.m_X, pi.position.m_Y + 1.5f, pi.position.m_Z);
}

static Vector3 TmgrCenter(int id, const std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels)
{
    if (id >= kTmgrSys) return g_criticalSystems[(size_t)(id - kTmgrSys)].aimPos;
    return TmgrVehCenter(g_vehicles[(size_t)id], placedRef, uniqueModels);
}
static int TmgrTeam(int id) { return id >= kTmgrSys ? g_criticalSystems[(size_t)(id - kTmgrSys)].team : g_vehicles[(size_t)id].team; }
static bool TmgrIdValid(int id)
{
    if (id >= kTmgrSys) { const size_t si = (size_t)(id - kTmgrSys); return si < g_criticalSystems.size() && g_criticalSystems[si].alive && g_criticalSystems[si].sysHealth > 0.0f; }
    return id >= 0 && (size_t)id < g_vehicles.size() && g_vehicles[(size_t)id].alive;
}

static bool TmgrAllowed(int id, int myTeam, bool noLockon, int mask)
{
    if (id >= kTmgrSys)
    {

        if (!g_spaceAssaultOn || !TmgrIdValid(id)) return false;
        const CriticalSystemState& cs = g_criticalSystems[(size_t)(id - kTmgrSys)];
        const bool enabled = g_spaceLockOnNames.find(cs.lower) != g_spaceLockOnNames.end();
        if (!((1 << (enabled ? 3 : 4)) & mask)) return false;
        return cs.team >= 1 && IsHostile(myTeam, cs.team);
    }
    if (id < 0 || (size_t)id >= g_vehicles.size() || id == g_tmgr.ownVeh) return false;
    const VehicleState& t = g_vehicles[(size_t)id];
    if (!t.alive || t.hitPoints <= 0.0f || t.placedIndex == SIZE_MAX) return false;
    if (!((1 << TmgrHealthType(t)) & mask)) return false;
    if (t.team < 1) return false;

    if (!g_targetMgrEmptyOldDbg && t.pilot == -1 && !VehicleHasGunnerAboard(t) && !t.autoTurret)
    {
        auto cit = g_vehicleClassDefs.find(t.cls);
        const bool cmdClass = cit != g_vehicleClassDefs.end() && cit->second.label.compare(0, 7, "command") == 0;
        if (!cmdClass) return false;
    }
    if (!IsHostile(myTeam, t.team))
    {
        if (!noLockon) return false;
        return TmgrIsFlyer(t);
    }
    return true;
}
static bool TmgrCanSee(const Vector3& eye, int id, const Vector3& c, const std::vector<PlacedInstance>& placedRef,
                       const std::vector<ModelData>& uniqueModels)
{
    Vector3 d(c.m_X - eye.m_X, c.m_Y - eye.m_Y, c.m_Z - eye.m_Z);
    const float len = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
    if (len < 0.5f) return true;
    d = Vector3(d.m_X / len, d.m_Y / len, d.m_Z / len);
    float shortBy = 2.5f; size_t tPlaced = SIZE_MAX;
    if (id >= kTmgrSys) { const CriticalSystemState& cs = g_criticalSystems[(size_t)(id - kTmgrSys)]; shortBy = fmaxf(2.5f, cs.geomRadius); tPlaced = cs.placed; }
    else
    {
        const VehicleState& t = g_vehicles[(size_t)id];
        auto it = g_vehicleClassDefs.find(t.cls);
        shortBy = (it != g_vehicleClassDefs.end() ? it->second.hullRadius : 2.0f) + 0.5f; tPlaced = t.placedIndex;
    }
    float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
    const size_t self = (g_tmgr.ownVeh >= 0) ? g_vehicles[(size_t)g_tmgr.ownVeh].placedIndex : SIZE_MAX;
    const bool hit = FireRayHitTest(eye, d, fmaxf(0.1f, len - shortBy), uniqueModels, placedRef, hd, hp, self, true, &hitPlaced);
    return !hit || (tPlaced != SIZE_MAX && hitPlaced == tPlaced);
}
static void TmgrSetLocked(int vi)
{
    if (vi != g_tmgr.lockedVeh && g_targetMgrDbg)
        checkpointf("TARGETMGR lock %d -> %d (\"%s\")", g_tmgr.lockedVeh, vi, vi < 0 ? "-" : vi >= kTmgrSys ? g_criticalSystems[(size_t)(vi - kTmgrSys)].name.c_str() : g_vehicles[(size_t)vi].cls.c_str());
    g_tmgr.lockedVeh = vi;
    for (TargetMgrSlot& s : g_tmgr.slot) s.locked = (vi >= 0 && s.veh == vi);
}
static void TmgrClear()
{
    for (TargetMgrSlot& s : g_tmgr.slot) s = TargetMgrSlot();
    g_tmgr.lockedVeh = -1; g_tmgr.forceNewLock = 0; TmgrHistClear(); g_tmgr.active = false;
}

static void UpdateTargetMgr(int ownVeh, int myTeam, const Vector3& eye, const Vector3& eyeDir, bool lockBtn, float dt,
                            const std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels, bool flyer = true)
{
    if (g_targetMgrOldDbg || ownVeh < 0) { if (g_tmgr.active) TmgrClear(); return; }
    if (!g_tmgr.active || g_tmgr.ownVeh != ownVeh) { TmgrClear(); g_tmgr.ownVeh = ownVeh; }
    g_tmgr.active = true; g_tmgr.myTeam = myTeam;
    const VehicleState& own = g_vehicles[(size_t)ownVeh];
    const WeaponStats* w0 = VehicleSlotWeapon(own, 0);
    g_tmgr.mask = w0 ? w0->lockTypesMask : 0;
    g_tmgr.lockDist = w0 ? w0->targetLockMaxDist : 2000.0f;
    g_tmgr.loseDist = w0 ? w0->targetLockMaxDistLose : 2500.0f;
    const float loseSq = g_tmgr.loseDist * g_tmgr.loseDist, lockSq = g_tmgr.lockDist * g_tmgr.lockDist;

    const bool pressed = lockBtn && !g_tmgr.lockPrev;
    g_tmgr.lockHeldSec = lockBtn ? g_tmgr.lockHeldSec + dt : 0.0f;
    g_tmgr.lockPrev = lockBtn;
    if (pressed) { g_tmgr.forceNewLock = 5; }
    else if (lockBtn && g_tmgr.lockHeldSec > 0.3f && g_tmgr.lockedVeh >= 0)
    {
        for (TargetMgrSlot& s : g_tmgr.slot) if (s.veh == g_tmgr.lockedVeh) s = TargetMgrSlot();
        TmgrSetLocked(-1); g_tmgr.forceNewLock = 0;
        if (g_targetMgrDbg) checkpoint("TARGETMGR lock cleared (held)");
    }

    if (g_tmgr.forceNewLock > 0) --g_tmgr.forceNewLock;

    for (TargetMgrSlot& s : g_tmgr.slot)
        if (s.veh >= 0 && !TmgrAllowed(s.veh, myTeam, s.veh != g_tmgr.lockedVeh, g_tmgr.mask))
        { if (s.veh == g_tmgr.lockedVeh) TmgrSetLocked(-1); s = TargetMgrSlot(); }
    if (g_tmgr.lockedVeh >= 0 && g_tmgr.forceNewLock == 0) g_tmgr.timeSinceForce += dt; else g_tmgr.timeSinceForce = 0.0f;
    if (g_tmgr.forceNewLock == 0)
    {
        if (g_tmgr.lockedVeh < 0 || g_tmgr.timeSinceForce > 0.5f) TmgrHistClear();
        if (g_tmgr.lockedVeh >= 0) TmgrHistAdd(g_tmgr.lockedVeh);
    }

    float maxDot = 0.0f; int maxDotSlot = -1, emptySlot = -1;
    for (int i = 0; i < 64; ++i)
    {
        TargetMgrSlot& s = g_tmgr.slot[i];
        if (s.veh >= 0)
        {
            const bool isLocked = s.veh == g_tmgr.lockedVeh;
            const float loseT = isLocked ? (flyer ? 10.0f : 2.0f) : 2.0f, loseDot = isLocked ? -1.0f : 0.4f;
            const Vector3 c = TmgrCenter(s.veh, placedRef, uniqueModels);
            const Vector3 d(c.m_X - eye.m_X, c.m_Y - eye.m_Y, c.m_Z - eye.m_Z);
            const float dsq = d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z, dl = sqrtf(fmaxf(dsq, 1e-6f));
            const float dot = (d.m_X * eyeDir.m_X + d.m_Y * eyeDir.m_Y + d.m_Z * eyeDir.m_Z) / dl;
            if (dot >= loseDot && loseSq >= dsq && s.visible) s.timer = 0.0f; else s.timer += dt;
            if (s.timer >= loseT) { if (isLocked) TmgrSetLocked(-1); s = TargetMgrSlot(); }
            else if (dot > 0.98f && g_tmgr.forceNewLock > 0 && (g_tmgr.histCount == 0 || !TmgrHistCheck(s.veh))
                     && TmgrAllowed(s.veh, myTeam, false, g_tmgr.mask))
            { if (maxDotSlot < 0 || dot > maxDot) { maxDot = dot; maxDotSlot = i; } }
        }
        if (emptySlot < 0 && s.veh < 0) emptySlot = i;
    }
    if (maxDotSlot >= 0)
    {
        TmgrSetLocked(g_tmgr.slot[maxDotSlot].veh); g_tmgr.forceNewLock = 0; TmgrHistAdd(g_tmgr.lockedVeh);
    }

    int startIdx = 0, endIdx = 0;
    if (g_tmgr.forceNewLock > 0) { startIdx = emptySlot >= 0 ? emptySlot : 0; endIdx = startIdx + 1; }
    else if (emptySlot >= 0) { startIdx = 0; endIdx = 64; }
    if (startIdx != endIdx)
    {
        const bool forced = g_tmgr.forceNewLock > 0;

        int raysLeft = 4;
        static std::vector<uint8_t> s_marked; s_marked.assign(g_vehicles.size() + g_criticalSystems.size(), 0);
        for (const TargetMgrSlot& o : g_tmgr.slot)
            if (o.veh >= 0) { const size_t ci = o.veh >= kTmgrSys ? g_vehicles.size() + (size_t)(o.veh - kTmgrSys) : (size_t)o.veh; if (ci < s_marked.size()) s_marked[ci] = 1; }
        for (int i = startIdx; i < endIdx; ++i)
        {
            TargetMgrSlot& s = g_tmgr.slot[i];
            if (s.veh >= 0 && !forced) continue;
            float best = FLT_MAX; int bestV = -1; size_t bestC = 0;
            const size_t nCand = g_vehicles.size() + (g_spaceAssaultOn ? g_criticalSystems.size() : 0);
            for (size_t ci = 0; ci < nCand; ++ci)
            {
                const int vi = ci < g_vehicles.size() ? (int)ci : kTmgrSys + (int)(ci - g_vehicles.size());
                if (!TmgrAllowed(vi, myTeam, !forced, g_tmgr.mask)) continue;
                if (forced && TmgrHistCheck(vi)) continue;
                if (!forced && s_marked[ci]) continue;
                const Vector3 c = TmgrCenter(vi, placedRef, uniqueModels);
                const Vector3 d(c.m_X - eye.m_X, c.m_Y - eye.m_Y, c.m_Z - eye.m_Z);
                float dsq = d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z;
                const float dl = sqrtf(fmaxf(dsq, 1e-6f));
                const float dot = (d.m_X * eyeDir.m_X + d.m_Y * eyeDir.m_Y + d.m_Z * eyeDir.m_Z) / dl;
                const bool okCone = forced ? (dot >= (flyer ? -1.0f : 0.8f) && loseSq > dsq) : (dot >= 0.5f && loseSq > dsq);
                if (!(lockSq >= dsq && okCone)) continue;
                float dd = fmaxf(dot, 0.1f);
                if (dd > 0.998f) dsq *= 1e-8f;
                if (dd > 0.98f) dsq *= 1e-6f;
                dsq /= dd * dd;
                if (dsq >= best) continue;
                if (raysLeft <= 0) continue;
                --raysLeft;
                if (!TmgrCanSee(eye, vi, c, placedRef, uniqueModels)) continue;
                best = dsq; bestV = vi; bestC = ci;
            }
            if (bestV < 0) break;
            s_marked[bestC] = 1;
            if (forced) for (TargetMgrSlot& o : g_tmgr.slot) if (o.veh == bestV) o = TargetMgrSlot();
            if (s.veh == g_tmgr.lockedVeh && s.veh >= 0) TmgrSetLocked(-1);
            s = TargetMgrSlot(); s.veh = bestV; s.visible = true;
            s.friendly = !IsHostile(myTeam, TmgrTeam(bestV));
            if (forced)
            {
                if (!TmgrHistCheck(bestV)) TmgrHistAdd(bestV);
                TmgrSetLocked(bestV); g_tmgr.forceNewLock = 0;
            }
        }
    }
    if (g_tmgr.forceNewLock > 0 && g_tmgr.histCount > 0 && g_tmgr.lockedVeh < 0) TmgrHistClear();

    for (int k = 0; k < 64; ++k)
    {
        TargetMgrSlot& s = g_tmgr.slot[g_tmgr.visCursor];
        g_tmgr.visCursor = (g_tmgr.visCursor + 1) & 63;
        if (s.veh < 0) continue;
        s.visible = TmgrCanSee(eye, s.veh, TmgrCenter(s.veh, placedRef, uniqueModels), placedRef, uniqueModels);
        break;
    }
}

static int TargetMgrLauncherTarget(const WeaponStats* w, const Vector3& eye, const Vector3& eyeDir,
                                   const std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels)
{

    if (!g_tmgr.active || w == nullptr || g_tmgr.lockedVeh < 0 || g_tmgr.lockedVeh >= kTmgrSys || (size_t)g_tmgr.lockedVeh >= g_vehicles.size()) return -1;
    const VehicleState& t = g_vehicles[(size_t)g_tmgr.lockedVeh];
    if (!t.alive || !((1 << TmgrHealthType(t)) & w->lockTypesMask)) return -1;
    const Vector3 c = TmgrVehCenter(t, placedRef, uniqueModels);
    const Vector3 d(c.m_X - eye.m_X, c.m_Y - eye.m_Y, c.m_Z - eye.m_Z);
    const float dl = sqrtf(fmaxf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z, 1e-6f));
    if ((d.m_X * eyeDir.m_X + d.m_Y * eyeDir.m_Y + d.m_Z * eyeDir.m_Z) / dl < 0.9f) return -1;
    for (const TargetMgrSlot& s : g_tmgr.slot) if (s.veh == g_tmgr.lockedVeh) return s.visible ? g_tmgr.lockedVeh : -1;
    return -1;
}
