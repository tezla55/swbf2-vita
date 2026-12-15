
static bool g_retailSoldierCollision = true;
static bool g_zeroResolveVehiclesOnly = false;
bool g_collideAsVehicle = false;
static bool g_rscPlayerStepGround = false;
static rsc::V3 g_rscPlayerStepN = rsc::V3(0, 1, 0);
static float g_rscPlayerTravel = 0.0f;
rsc::World g_rscWorld;
static std::vector<uint32_t> g_rscTriOwner;
static bool g_rscBuilt = false;
const TerrainData* g_rscTerrain = nullptr;
static uint32_t g_rscTerrainHint = 0;
static void EnsureRetailWorld(const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed, const TerrainData& td)
{
    g_rscTerrain = &td;
    if (g_rscBuilt) return;
    g_rscBuilt = true;
    g_rscWorld.BeginBatch();
    size_t nInst = 0;
    for (const PlacedInstance& pi : placed)
    {
        if (pi.isSoldier || pi.isVehicle || pi.isActiveOrdnance || pi.modelIndex >= uniqueModels.size()) continue;
        if (pi.soldierPassable) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        if (md.solidTris.empty()) continue;
        ++nInst;
        g_rscWorld.curObj = (int32_t)(&pi - &placed[0]);
        auto W = [&](const Vector3& l) { const Vector3 r = QuatRotateVector(pi.rotation, l); return rsc::V3(pi.position.m_X + r.m_X, pi.position.m_Y + r.m_Y, pi.position.m_Z + r.m_Z); };
        for (const CollisionFloorTri& t : md.solidTris)
        {
            const size_t before = g_rscWorld.tri.size();
            g_rscWorld.AddTri(W(t.localA), W(t.localB), W(t.localC));
            if (g_rscWorld.tri.size() > before) g_rscTriOwner.push_back((uint32_t)(&pi - &placed[0]));
        }
        for (const ModelData::SolidBox& sb : md.solidBoxes)
        {
            rsc::V3 T[4], B[4];
            for (int k = 0; k < 4; ++k) { T[k] = W(sb.top[k]); B[k] = W(sb.bot[k]); }
            g_rscWorld.AddSolidBoxCorners(T, B);
        }
    }
    g_rscWorld.curObj = -1;
    size_t nTerr = 0;
    if (td.valid && td.verts != nullptr && td.indices != nullptr)
        for (uint32_t k = 0; k + 2 < td.iCount; k += 3)
        {
            const uint32_t ia = td.indices[k], ib = td.indices[k + 1], ic = td.indices[k + 2];
            if (ia >= td.vCount || ib >= td.vCount || ic >= td.vCount) continue;
            const Vector3& a = td.verts[ia]; const Vector3& b = td.verts[ib]; const Vector3& c = td.verts[ic];
            const size_t before = g_rscWorld.tri.size();
            g_rscWorld.AddTri(rsc::V3(a.m_X, a.m_Y, a.m_Z), rsc::V3(b.m_X, b.m_Y, b.m_Z), rsc::V3(c.m_X, c.m_Y, c.m_Z));
            if (g_rscWorld.tri.size() > before) { g_rscTriOwner.push_back(0xffffffffu); ++nTerr; }
        }
    g_rscWorld.EndBatch();
    checkpointf("M499 retail soldier world: + %u terrain triangle(s)", (unsigned)nTerr);
    checkpointf("M499 retail soldier world: %u triangle(s) from %u static instance(s), %u grid cell(s)",
        (unsigned)(g_rscWorld.tri.size() / 3), (unsigned)nInst, (unsigned)g_rscWorld.grid.CellCount());
    logLoadTiming("M532 retail soldier world built (M499)");
}

static bool g_vehHullBodyOld = false;
static bool g_vehHullEagerOld = false;
static bool g_vehDynOld = false;
static bool g_vehPerfDbg = false;
static uint32_t g_vehHullBodies = 0, g_vehHullTris = 0, g_vehHullRebuilds = 0;
static uint32_t g_vehHullLive = 0;
static uint32_t g_vehHullXfN = 0, g_vehHullAabbs = 0;
static uint32_t g_vehFrameNo = 0;
static uint64_t g_vehHullUs = 0;
struct VehLocalTri { rsc::V3 lo, hi; uint32_t idx; };
struct VehLocalModel { std::vector<VehLocalTri> tri; const std::vector<CollisionFloorTri>* src = nullptr; rsc::V3 lo, hi, c; float r = 0.0f; };
static std::vector<VehLocalModel> s_vehLocalModels;
static void EnsureVehLocalModel(size_t modelIndex, const ModelData& md)
{
    if (s_vehLocalModels.size() <= modelIndex) s_vehLocalModels.resize(modelIndex + 1);
    VehLocalModel& m = s_vehLocalModels[modelIndex];
    if (m.src != &md.solidTris) { m.tri.clear(); m.src = &md.solidTris; }
    if (!m.tri.empty() || md.solidTris.empty()) return;
    m.lo = rsc::V3(1e30f, 1e30f, 1e30f); m.hi = rsc::V3(-1e30f, -1e30f, -1e30f);
    m.tri.reserve(md.solidTris.size());
    for (size_t ti = 0; ti < md.solidTris.size(); ++ti)
    {
        const CollisionFloorTri& t = md.solidTris[ti];
        VehLocalTri e;
        e.lo = rsc::V3(fminf(t.localA.m_X, fminf(t.localB.m_X, t.localC.m_X)), fminf(t.localA.m_Y, fminf(t.localB.m_Y, t.localC.m_Y)), fminf(t.localA.m_Z, fminf(t.localB.m_Z, t.localC.m_Z)));
        e.hi = rsc::V3(fmaxf(t.localA.m_X, fmaxf(t.localB.m_X, t.localC.m_X)), fmaxf(t.localA.m_Y, fmaxf(t.localB.m_Y, t.localC.m_Y)), fmaxf(t.localA.m_Z, fmaxf(t.localB.m_Z, t.localC.m_Z)));
        e.idx = (uint32_t)ti;
        m.lo.x = fminf(m.lo.x, e.lo.x); m.lo.y = fminf(m.lo.y, e.lo.y); m.lo.z = fminf(m.lo.z, e.lo.z);
        m.hi.x = fmaxf(m.hi.x, e.hi.x); m.hi.y = fmaxf(m.hi.y, e.hi.y); m.hi.z = fmaxf(m.hi.z, e.hi.z);
        m.tri.push_back(e);
    }
    m.c = (m.lo + m.hi) * 0.5f;
    m.r = Len(m.hi - m.c);
}
struct VehHullCache
{
    Vector3 pos; Vector4 rot;
    Vector4 inv;
    bool xfValid = false;
    std::vector<rsc::DynTri> tri;
    rsc::V3 lo, hi;
    uint32_t modelIndex = 0xffffffffu;
    uint32_t epoch = 0;
    uint32_t lastBuildFrame = 0;
    bool built = false;
    int32_t bx0 = 0, bz0 = 0, bx1 = -1, bz1 = -1;
    bool listed = false, always = false;
    uint32_t bucketFrame = 0;
};
static std::vector<VehHullCache> s_vehHullCache;
static inline void VehXformTri(VehHullCache& c, const CollisionFloorTri& st, rsc::DynTri& t)
{
    const auto W = [&](const Vector3& lv) { const Vector3 w = QuatRotateVector(c.rot, lv);
        return rsc::V3(c.pos.m_X + w.m_X, c.pos.m_Y + w.m_Y, c.pos.m_Z + w.m_Z); };
    t.a = W(st.localA); t.b = W(st.localB); t.c = W(st.localC);
    t.lo = rsc::V3(fminf(t.a.x, fminf(t.b.x, t.c.x)), fminf(t.a.y, fminf(t.b.y, t.c.y)), fminf(t.a.z, fminf(t.b.z, t.c.z)));
    t.hi = rsc::V3(fmaxf(t.a.x, fmaxf(t.b.x, t.c.x)), fmaxf(t.a.y, fmaxf(t.b.y, t.c.y)), fmaxf(t.a.z, fmaxf(t.b.z, t.c.z)));
    t.epoch = c.epoch;
    ++g_vehHullXfN;
}
static void VehEnsureHullTris(const rsc::World&  , const rsc::DynBody& b, const rsc::V3& s, float r)
{
    if (b.obj < 0) return;
    const size_t u = (size_t)b.obj;
    if (u >= s_vehHullCache.size()) return;
    VehHullCache& c = s_vehHullCache[u];
    if (c.modelIndex >= s_vehLocalModels.size()) return;
    const VehLocalModel& lm = s_vehLocalModels[c.modelIndex];
    if (!lm.src || lm.tri.empty() || c.tri.size() != lm.tri.size()) return;
    if (c.lastBuildFrame != g_vehFrameNo) { c.lastBuildFrame = g_vehFrameNo; ++g_vehHullRebuilds; }
    if (!c.xfValid) { c.inv = Vector4(-c.rot.m_X, -c.rot.m_Y, -c.rot.m_Z, c.rot.m_W); c.xfValid = true; }
    const Vector3 d(s.x - c.pos.m_X, s.y - c.pos.m_Y, s.z - c.pos.m_Z);
    const Vector3 l = QuatRotateVector(c.inv, d);
    const float rr = r + 0.01f;
    const bool prof = rsc::DynProf();
    for (const VehLocalTri& e : lm.tri)
    {
        if (prof) ++rsc::DynPicks();
        rsc::DynTri& t = c.tri[e.idx];
        if (t.epoch == c.epoch) continue;
        if (e.hi.x < l.m_X - rr || e.lo.x > l.m_X + rr ||
            e.hi.y < l.m_Y - rr || e.lo.y > l.m_Y + rr ||
            e.hi.z < l.m_Z - rr || e.lo.z > l.m_Z + rr) continue;
        VehXformTri(c, (*lm.src)[e.idx], t);
    }
}
void UpdateRetailVehicleBodies(const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
                               const Vector3& playerPos)
{
    (void)playerPos;
    const uint64_t vehT0 = g_vehPerfDbg ? PerfRealUs() : 0;
    if (g_vehPerfDbg && !rsc::DynClock()) rsc::DynClock() = &PerfRealUs;
    const bool grid = !g_vehDynOld && !g_vehHullBodyOld;
    if (g_rscWorld.dynUseGrid != grid)
    {
        g_rscWorld.dynGrid.Clear();
        g_rscWorld.dynUseGrid = grid;
        for (VehHullCache& c : s_vehHullCache) { c.listed = false; c.always = false; }
    }
    if (grid) g_rscWorld.dynOfVeh.assign(g_vehicles.size(), -1);
    ++g_vehFrameNo;
    std::vector<rsc::DynBody>& dyn = g_rscWorld.dyn;
    if (s_vehHullCache.size() < g_vehicles.size()) s_vehHullCache.resize(g_vehicles.size());
    size_t k = 0; g_vehHullTris = 0; g_vehHullLive = 0;
    if (!g_vehHullBodyOld)
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& v = g_vehicles[vi];
            if (!v.alive || v.placedIndex >= placed.size()) continue;
            const PlacedInstance& pi = placed[v.placedIndex];
            if (pi.modelIndex >= uniqueModels.size()) continue;
            const ModelData& md = uniqueModels[pi.modelIndex];
            if (md.solidTris.empty()) continue;
            ++g_vehHullLive;
            EnsureVehLocalModel(pi.modelIndex, md);
            const VehLocalModel& lm = s_vehLocalModels[pi.modelIndex];
            VehHullCache& c = s_vehHullCache[vi];
            const bool modelChanged = c.modelIndex != (uint32_t)pi.modelIndex || c.tri.size() != md.solidTris.size();
            const bool moved = modelChanged || !c.built ||
                c.pos.m_X != pi.position.m_X || c.pos.m_Y != pi.position.m_Y || c.pos.m_Z != pi.position.m_Z ||
                c.rot.m_X != pi.rotation.m_X || c.rot.m_Y != pi.rotation.m_Y || c.rot.m_Z != pi.rotation.m_Z || c.rot.m_W != pi.rotation.m_W;
            if (modelChanged)
            {
                c.modelIndex = (uint32_t)pi.modelIndex;
                c.tri.assign(md.solidTris.size(), rsc::DynTri());
                c.xfValid = false;
            }
            if (moved)
            {
                c.pos = pi.position; c.rot = pi.rotation; c.xfValid = false;
                ++c.epoch; if (c.epoch == 0) c.epoch = 1;
                c.lo = rsc::V3(1e30f, 1e30f, 1e30f); c.hi = rsc::V3(-1e30f, -1e30f, -1e30f);
                for (int corner = 0; corner < 8; ++corner)
                {
                    const Vector3 lp((corner & 1) ? lm.hi.x : lm.lo.x, (corner & 2) ? lm.hi.y : lm.lo.y,
                                     (corner & 4) ? lm.hi.z : lm.lo.z);
                    const Vector3 w = QuatRotateVector(pi.rotation, lp);
                    const float x = pi.position.m_X + w.m_X, y = pi.position.m_Y + w.m_Y, z = pi.position.m_Z + w.m_Z;
                    c.lo.x = fminf(c.lo.x, x); c.lo.y = fminf(c.lo.y, y); c.lo.z = fminf(c.lo.z, z);
                    c.hi.x = fmaxf(c.hi.x, x); c.hi.y = fmaxf(c.hi.y, y); c.hi.z = fmaxf(c.hi.z, z);
                }
                c.lo = rsc::V3(c.lo.x - 0.01f, c.lo.y - 0.01f, c.lo.z - 0.01f);
                c.hi = rsc::V3(c.hi.x + 0.01f, c.hi.y + 0.01f, c.hi.z + 0.01f);
                c.built = true;
                ++g_vehHullAabbs;
                if (g_vehHullEagerOld)
                {
                    for (size_t ti = 0; ti < md.solidTris.size(); ++ti) VehXformTri(c, md.solidTris[ti], c.tri[ti]);
                    c.lastBuildFrame = g_vehFrameNo; ++g_vehHullRebuilds;
                }
            }
            if (grid)
            {
                const float gc = g_rscWorld.cell > 0.0f ? g_rscWorld.cell : 4.0f;
                const int x0 = (int)floorf(c.lo.x / gc), x1 = (int)floorf(c.hi.x / gc);
                const int z0 = (int)floorf(c.lo.z / gc), z1 = (int)floorf(c.hi.z / gc);
                const bool big = ((int64_t)(x1 - x0 + 1) * (int64_t)(z1 - z0 + 1)) > 4096;
                const bool changed = !c.listed || c.always != big ||
                    (!big && (c.bx0 != x0 || c.bx1 != x1 || c.bz0 != z0 || c.bz1 != z1));
                if (changed)
                {
                    if (c.listed)
                    {
                        if (c.always)
                        {
                            std::vector<int32_t>& al = g_rscWorld.dynGrid.always;
                            for (size_t ai = 0; ai < al.size(); ++ai)
                                if (al[ai] == (int32_t)vi) { al[ai] = al.back(); al.pop_back(); break; }
                        }
                        else g_rscWorld.dynGrid.RemoveRange(c.bx0, c.bz0, c.bx1, c.bz1, (int32_t)vi);
                    }
                    if (big) g_rscWorld.dynGrid.always.push_back((int32_t)vi);
                    else g_rscWorld.dynGrid.AddRange(x0, z0, x1, z1, (int32_t)vi);
                    c.listed = true; c.always = big;
                    c.bx0 = x0; c.bz0 = z0; c.bx1 = x1; c.bz1 = z1;
                }
                c.bucketFrame = g_vehFrameNo;
                g_rscWorld.dynOfVeh[vi] = (int32_t)k;
            }
            if (k >= dyn.size()) dyn.push_back(rsc::DynBody());
            rsc::DynBody& b = dyn[k++];
            b.obj = (int32_t)vi; b.tri = &c.tri; b.lo = c.lo; b.hi = c.hi; b.epoch = c.epoch;
            g_vehHullTris += (uint32_t)c.tri.size();
        }
    if (grid)
        for (size_t vi = 0; vi < s_vehHullCache.size(); ++vi)
        {
            VehHullCache& c = s_vehHullCache[vi];
            if (!c.listed || c.bucketFrame == g_vehFrameNo) continue;
            if (c.always)
            {
                std::vector<int32_t>& al = g_rscWorld.dynGrid.always;
                for (size_t ai = 0; ai < al.size(); ++ai)
                    if (al[ai] == (int32_t)vi) { al[ai] = al.back(); al.pop_back(); break; }
            }
            else g_rscWorld.dynGrid.RemoveRange(c.bx0, c.bz0, c.bx1, c.bz1, (int32_t)vi);
            c.listed = false; c.always = false;
        }
    g_rscWorld.dynN = k;
    g_rscWorld.dynEnsure = VehEnsureHullTris;
    g_vehHullBodies = (uint32_t)k;
    if (g_vehPerfDbg) g_vehHullUs += PerfRealUs() - vehT0;
}
bool DeepestVehicleContact(int vi, const Vector3& pos, float r, Vector3& nOut, float& depthOut)
{
    if (vi < 0 || (size_t)vi >= g_vehicles.size()) return false;
    if (g_rscWorld.dynN == 0 || g_rscWorld.dyn.empty()) return false;
    rsc::Contact c;
    const rsc::V3 s(pos.m_X, pos.m_Y, pos.m_Z);
    if (!rsc::DeepestContactObj(g_rscWorld, vi, s, r, c)) return false;
    nOut = Vector3(c.n.x, c.n.y, c.n.z); depthOut = c.depth;
    return true;
}
static void ResolveSoldierCollisionZero(Vector3& pos, const Vector3& startPos,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    size_t selfIndex = SIZE_MAX)
{
    g_resolveHits = 0; g_resolveReverted = false; g_resolveFirstN = Vector3(0.0f, 0.0f, 0.0f); g_resolveAntiLock = 0; g_resolveFirstName = "?";
    g_resolveSumN = Vector3(0.0f, 0.0f, 0.0f);
    const float radius = PLAYER_COLLISION_RADIUS;
    const float SOLDIER_HEIGHT = 1.8f;
    const float sampleY[3] = { radius, SOLDIER_HEIGHT * 0.5f, SOLDIER_HEIGHT - radius };

    {
        const Vector3 d0 = Vec3Sub(pos, startPos);
        const float moveSq = Vec3Dot(d0, d0);
        const float EPS = 0.0001f;
        if (moveSq < EPS) return;
    }

    const int tryCount = 5;
    int attempt = 0;
    bool resolved = false;

    static std::vector<uint32_t> s_candidates;
    s_candidates.clear();
    {
        const float capsuleReach = SOLDIER_HEIGHT * 0.5f + radius + 1.0f;
        const Vector3 capA(pos.m_X,      pos.m_Y      + SOLDIER_HEIGHT * 0.5f, pos.m_Z);
        const Vector3 capB(startPos.m_X, startPos.m_Y + SOLDIER_HEIGHT * 0.5f, startPos.m_Z);
        for (size_t pI = 0; pI < placed.size(); ++pI)
        {
            if (pI == selfIndex) continue;
            const PlacedInstance& pi2 = placed[pI];
            if (pi2.soldierPassable) continue;
            if (g_zeroResolveVehiclesOnly && !pi2.isVehicle) continue;
            if (pi2.modelIndex >= uniqueModels.size()) continue;
            const ModelData& md2 = uniqueModels[pi2.modelIndex];
            if (md2.solidTris.empty() || md2.solidGrid.empty()) continue;
            const Vector3 rc2 = QuatRotateVector(pi2.rotation, md2.boundCenter);
            const float bx2 = pi2.position.m_X + rc2.m_X;
            const float by2 = pi2.position.m_Y + rc2.m_Y;
            const float bz2 = pi2.position.m_Z + rc2.m_Z;
            const float reach2 = md2.boundRadius + capsuleReach;
            const float ax = bx2 - capA.m_X, ay = by2 - capA.m_Y, az = bz2 - capA.m_Z;
            const float bxd = bx2 - capB.m_X, byd = by2 - capB.m_Y, bzd = bz2 - capB.m_Z;
            if (ax * ax + ay * ay + az * az <= reach2 * reach2
                || bxd * bxd + byd * byd + bzd * bzd <= reach2 * reach2)
                s_candidates.push_back((uint32_t)pI);
        }
    }
    if (s_candidates.empty()) return;

    for (; attempt < tryCount; ++attempt)
    {
        Vector3 dir = Vec3Sub(pos, startPos);
        bool hitAny = false;

        const float STEP_BAND = 0.45f;
        const float horiz2 = dir.m_X * dir.m_X + dir.m_Z * dir.m_Z;
        const bool horizontalMove = dir.m_Y * dir.m_Y <= 0.0625f * horiz2;
        const float ignoreBelowY = horizontalMove ? pos.m_Y + STEP_BAND : -1e30f;
        for (int sIdx = 0; sIdx < 3 && !hitAny; ++sIdx)
        {
            const Vector3 centre(pos.m_X, pos.m_Y + sampleY[sIdx], pos.m_Z);
            const Vector3 startCentre(startPos.m_X, startPos.m_Y + sampleY[sIdx], startPos.m_Z);

            Vector3 cp, n;
            if (!FindClosestCollisionZero(centre, dir, radius, uniqueModels, placed, selfIndex, cp, n, &s_candidates, ignoreBelowY))
                continue;

            if (horizontalMove)
            {
                const float hl = sqrtf(n.m_X * n.m_X + n.m_Z * n.m_Z);
                if (hl < 0.1f) continue;
                n = Vector3(n.m_X / hl, 0.0f, n.m_Z / hl);
                if (Vec3Dot(dir, n) >= 0.0f) continue;
            }

            const Vector3 fromStart = Vec3Sub(cp, startCentre);
            if (Vec3Dot(fromStart, fromStart) < radius * radius)
            {
                const Vector3 fromEnd = Vec3Sub(cp, centre);
                const bool deeper = Vec3Dot(fromEnd, fromEnd) < Vec3Dot(fromStart, fromStart);
                if (!horizontalMove || !deeper) { ++g_resolveAntiLock; continue; }
            }

            hitAny = true;
            if (g_resolveHits++ == 0) { g_resolveFirstN = n; g_resolveFirstName = (g_resolveCandidateName && *g_resolveCandidateName) ? g_resolveCandidateName : "?"; }
            g_resolveSumN = Vec3Add(g_resolveSumN, n);

            const float dirVal = Vec3Dot(dir, n);
            if (dirVal < 0.0f)
            {
                const float wantedY = dir.m_Y;
                dir = Vec3Sub(dir, Vec3Scale(n, dirVal));

                if (dir.m_Y < wantedY) dir.m_Y = wantedY;
            }
            else
            {
                dir = Vec3Scale(dir, 0.5f);
            }
            pos = Vec3Add(startPos, dir);
        }

        if (!hitAny) { resolved = true; break; }
    }

    if (!resolved) { pos = startPos; g_resolveReverted = true; }
}

void ResolveSoldierCollision(Vector3& pos, float feetY, float headY,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    const char* debugTag = nullptr, size_t selfIndex = SIZE_MAX,
    float radius = PLAYER_COLLISION_RADIUS, float stepReach = 1.78f)
{
    const int32_t cellReach = 1 + (int32_t)(radius / SEGMENT_GRID_CELL);

    for (size_t placedI = 0; placedI < placed.size(); ++placedI)
    {
        if (placedI == selfIndex) continue;
        const PlacedInstance& pi = placed[placedI];
        if (pi.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        if (md.collisionCircles.empty() && md.collisionSegments.empty()) continue;
        if (g_collideAsVehicle ? pi.vehiclePassable : pi.soldierPassable) continue;

        Vector3 rotatedBoundCenter = QuatRotateVector(pi.rotation, md.boundCenter);
        float boundWorldX = pi.position.m_X + rotatedBoundCenter.m_X;
        float boundWorldZ = pi.position.m_Z + rotatedBoundCenter.m_Z;
        float dxBroad = boundWorldX - pos.m_X, dzBroad = boundWorldZ - pos.m_Z;
        float maxReach = md.boundRadius + radius + 2.0f;
        if (dxBroad * dxBroad + dzBroad * dzBroad > maxReach * maxReach) continue;

        for (const CollisionCircle& cc : md.collisionCircles)
        {
            if (cc.navOnly && radius > 1.0f) continue;
            Vector3 rotatedCenter = QuatRotateVector(pi.rotation, cc.localCenter);
            float worldX = pi.position.m_X + rotatedCenter.m_X;
            float worldZ = pi.position.m_Z + rotatedCenter.m_Z;
            float worldMinY = pi.position.m_Y + cc.localMinY;
            float worldMaxY = pi.position.m_Y + cc.localMaxY;
            if (headY < worldMinY || feetY > worldMaxY) continue;

            float ddx = pos.m_X - worldX, ddz = pos.m_Z - worldZ;
            float distSq = ddx * ddx + ddz * ddz;
            float minDist = cc.radius + radius;
            if (distSq >= minDist * minDist) continue;
            if (g_resolveHits == 0) g_resolveFirstName = md.debugName.empty() ? "?" : md.debugName.c_str();

            if (distSq > 0.0000001f)
            {
                float dist = sqrtf(distSq);
                float push = minDist - dist;
                pos.m_X += (ddx / dist) * push;
                pos.m_Z += (ddz / dist) * push;
                if (debugTag != nullptr)
                {
                    g_collPushCount++;
                    if (push > g_collMaxPush) g_collMaxPush = push;
                    snprintf(g_collLastModel, sizeof(g_collLastModel), "%s", md.debugName.c_str());
                }
            }
            else
            {
                pos.m_X += minDist;
            }
        }

        if (!md.collisionSegments.empty())
        {
            Vector4 invRot(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
            Vector3 localPos = QuatRotateVector(invRot, Vector3(pos.m_X - pi.position.m_X, pos.m_Y - pi.position.m_Y, pos.m_Z - pi.position.m_Z));
            int32_t cx = (int32_t)floorf(localPos.m_X / SEGMENT_GRID_CELL);
            int32_t cz = (int32_t)floorf(localPos.m_Z / SEGMENT_GRID_CELL);

            for (int32_t dz = -cellReach; dz <= cellReach; ++dz)
            for (int32_t dx = -cellReach; dx <= cellReach; ++dx)
            {
                auto cellIt = md.segmentGrid.find(PackGridCell(cx + dx, cz + dz));
                if (cellIt == md.segmentGrid.end()) continue;

                for (uint32_t segIdx : cellIt->second)
                {
                    const CollisionSegment& seg = md.collisionSegments[segIdx];
                    float worldMinY = pi.position.m_Y + seg.localMinY;
                    float worldMaxY = pi.position.m_Y + seg.localMaxY;
                    if (headY < worldMinY || feetY > worldMaxY) continue;

                    const float STEP_UP_REACH = stepReach;
                    if (worldMaxY <= feetY + STEP_UP_REACH) continue;

                    Vector3 ra = QuatRotateVector(pi.rotation, seg.localA);
                    Vector3 rb = QuatRotateVector(pi.rotation, seg.localB);
                    float wallAX, wallAZ, wallBX, wallBZ;
                    if (seg.isTri)
                    {
                        Vector3 rc = QuatRotateVector(pi.rotation, seg.localC);
                        const float vx[3] = { pi.position.m_X + ra.m_X, pi.position.m_X + rb.m_X, pi.position.m_X + rc.m_X };
                        const float vy[3] = { pi.position.m_Y + ra.m_Y, pi.position.m_Y + rb.m_Y, pi.position.m_Y + rc.m_Y };
                        const float vz[3] = { pi.position.m_Z + ra.m_Z, pi.position.m_Z + rb.m_Z, pi.position.m_Z + rc.m_Z };
                        const float triLo = fminf(vy[0], fminf(vy[1], vy[2]));
                        const float triHi = fmaxf(vy[0], fmaxf(vy[1], vy[2]));
                        const float bandLo = fmaxf(triLo, feetY);
                        const float bandHi = fminf(triHi, headY);
                        if (bandHi <= bandLo) continue;
                        if (!SliceTriangleAtY(vx, vy, vz, 0.5f * (bandLo + bandHi),
                                              wallAX, wallAZ, wallBX, wallBZ)) continue;
                    }
                    else
                    {
                        wallAX = pi.position.m_X + ra.m_X; wallAZ = pi.position.m_Z + ra.m_Z;
                        wallBX = pi.position.m_X + rb.m_X; wallBZ = pi.position.m_Z + rb.m_Z;
                    }
                    float beforeX = pos.m_X, beforeZ = pos.m_Z;
                    PushOutOfSegment2D(pos.m_X, pos.m_Z,
                        wallAX, wallAZ, wallBX, wallBZ,
                        radius);
                    if (debugTag != nullptr && (pos.m_X != beforeX || pos.m_Z != beforeZ))
                    {
                        float pushDist = sqrtf((pos.m_X - beforeX) * (pos.m_X - beforeX) + (pos.m_Z - beforeZ) * (pos.m_Z - beforeZ));
                        g_collPushCount++;
                        if (pushDist > g_collMaxPush) g_collMaxPush = pushDist;
                        snprintf(g_collLastModel, sizeof(g_collLastModel), "%s", md.debugName.c_str());
                    }
                }
            }
        }
    }
}

static void ResolveCharacterVsCharacter(Vector3& pos, const std::vector<PlacedInstance>& placed,
    size_t selfPlacedIndex, const Vector3* extraOther)
{
    const float minDist = PLAYER_COLLISION_RADIUS * 2.0f;
    const int selfTeam = (selfPlacedIndex < placed.size()) ? placed[selfPlacedIndex].team : -99;
    float pushScale = 1.0f;
    auto pushFrom = [&](const Vector3& otherPos)
    {
        if (fabsf(pos.m_Y - otherPos.m_Y) > 1.8f) return;
        float dx = pos.m_X - otherPos.m_X, dz = pos.m_Z - otherPos.m_Z;
        float distSq = dx * dx + dz * dz;
        if (distSq >= minDist * minDist) return;
        if (distSq > 0.0000001f)
        {
            float dist = sqrtf(distSq);
            float push = (minDist - dist) * pushScale;
            pos.m_X += (dx / dist) * push;
            pos.m_Z += (dz / dist) * push;
        }
        else
        {
            const float ang = (float)(selfPlacedIndex % 997u) * 2.39996f;
            pos.m_X += cosf(ang) * minDist * fmaxf(pushScale, 0.15f);
            pos.m_Z += sinf(ang) * minDist * fmaxf(pushScale, 0.15f);
        }
    };

    for (size_t i = 0; i < placed.size(); ++i)
    {
        if (i == selfPlacedIndex) continue;
        const PlacedInstance& other = placed[i];
        if (!other.isSoldier || other.team < 0 || other.corpse) continue;
        if (other.inVehicle) continue;
        pushScale = (selfTeam >= 0 && other.team == selfTeam) ? 0.15f : 1.0f;
        pushFrom(other.position);
    }
    pushScale = 1.0f;
    if (extraOther != nullptr) pushFrom(*extraOther);
}

static std::vector<float> g_modelRayReach;
static void RebuildModelRayReach(const std::vector<ModelData>& uniqueModels)
{
    g_modelRayReach.resize(uniqueModels.size());
    for (size_t m = 0; m < uniqueModels.size(); ++m)
    {
        const ModelData& md = uniqueModels[m];
        const Vector3& c = md.boundCenter;
        g_modelRayReach[m] = (md.collisionCircles.empty() && md.solidTris.empty()) ? -1.0f
            : md.boundRadius + sqrtf(c.m_X * c.m_X + c.m_Y * c.m_Y + c.m_Z * c.m_Z);
    }
}
static uint32_t g_rayCalls = 0, g_rayMarch = 0, g_rayTris = 0;
static bool g_rayMarchOld = false;
static bool g_ordProf = false; static uint64_t g_ordUs[4] = {}; static uint32_t g_ordN = 0; static uint64_t g_ordEraseUs = 0, g_ordRestUs[4] = {}; static uint32_t g_ordDetN = 0;
static uint32_t g_rayWorstTris = 0; static size_t g_rayWorstPlaced = SIZE_MAX; static float g_rayWorstRange = 0.0f;
static Vector3 g_rayWorstOrigin;
uint32_t g_rayCnt[4] = {};
static bool g_rayBlockFromBelow = false;
static bool g_rayHitFromBelow = false;
static bool g_raySawFloorFromAbove = false;
static Vector3 g_rayHitBelowNormal;
static bool g_rayWantNormal = false;
static bool g_rayHitNormalOk = false;
static Vector3 g_rayHitNormal;

bool FireRayHitTest(const Vector3& origin, const Vector3& dir, float maxRange,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    float& outHitDist, Vector3& outHitPoint, size_t selfIndex,
    bool blockOnWalkable, size_t* outPlacedIndex,
    bool frontOnly,
    bool staticsOnly,
    bool exactCells,
    bool vehicleLayer,
    bool anyHit)
{
    g_rayCalls++;
    g_rayHitNormalOk = false;
    g_rayHitFromBelow = false; g_raySawFloorFromAbove = false;
    outHitDist = maxRange;
    bool hitAnything = false;
    if (outPlacedIndex) *outPlacedIndex = SIZE_MAX;

    ++g_rayCnt[0]; g_rayCnt[1] += (uint32_t)placed.size();
    for (size_t placedI = 0; placedI < placed.size(); ++placedI)
    {
        if (placedI == selfIndex) continue;
        const PlacedInstance& pi = placed[placedI];
        if (pi.isActiveOrdnance) continue;
        if (pi.corpse) continue;
        if (staticsOnly && (pi.isVehicle || pi.isSoldier)) continue;
        if (vehicleLayer && pi.vehiclePassable) continue;
        if (pi.doorIndex >= 0 && g_rscWorld.Off((int32_t)placedI)) continue;
        if (pi.modelIndex >= uniqueModels.size()) continue;

        {
            if (g_modelRayReach.size() != uniqueModels.size()) RebuildModelRayReach(uniqueModels);
            const float rr = g_modelRayReach[pi.modelIndex];
            if (rr < 0.0f) continue;
            const float ox = pi.position.m_X - origin.m_X, oz = pi.position.m_Z - origin.m_Z;
            const float sx = dir.m_X * maxRange, sz = dir.m_Z * maxRange, sl2 = sx * sx + sz * sz;
            float u = (sl2 > 1e-9f) ? (ox * sx + oz * sz) / sl2 : 0.0f;
            u = fmaxf(0.0f, fminf(1.0f, u));
            const float qx = ox - sx * u, qz = oz - sz * u;
            if (qx * qx + qz * qz > rr * rr) continue;
        }
        const ModelData& md = uniqueModels[pi.modelIndex];
        Vector3 rotatedBoundCenter = QuatRotateVector(pi.rotation, md.boundCenter);
        float boundWorldX = pi.position.m_X + rotatedBoundCenter.m_X;
        float boundWorldZ = pi.position.m_Z + rotatedBoundCenter.m_Z;
        float dxBroad = boundWorldX - origin.m_X, dzBroad = boundWorldZ - origin.m_Z;
        float maxReach = md.boundRadius + maxRange;
        if (dxBroad * dxBroad + dzBroad * dzBroad > maxReach * maxReach) continue;
        {
            const float sx = dir.m_X * maxRange, sz = dir.m_Z * maxRange, sl2 = sx * sx + sz * sz;
            float u = (sl2 > 1e-9f) ? (dxBroad * sx + dzBroad * sz) / sl2 : 0.0f;
            u = fmaxf(0.0f, fminf(1.0f, u));
            const float qx = dxBroad - sx * u, qz = dzBroad - sz * u;
            if (qx * qx + qz * qz > md.boundRadius * md.boundRadius) continue;
        }
        ++g_rayCnt[2];

        for (const CollisionCircle& cc : md.collisionCircles)
        {
            if (cc.navOnly) continue;
            Vector3 rotatedCenter = QuatRotateVector(pi.rotation, cc.localCenter);
            float cx = pi.position.m_X + rotatedCenter.m_X;
            float cz = pi.position.m_Z + rotatedCenter.m_Z;
            float worldMinY = pi.position.m_Y + cc.localMinY;
            float worldMaxY = pi.position.m_Y + cc.localMaxY;

            float ox = origin.m_X - cx, oz = origin.m_Z - cz;
            float a = dir.m_X * dir.m_X + dir.m_Z * dir.m_Z;
            if (a < 0.0000001f) continue;
            float b = 2.0f * (ox * dir.m_X + oz * dir.m_Z);
            float c = ox * ox + oz * oz - cc.radius * cc.radius;
            float disc = b * b - 4.0f * a * c;
            if (disc < 0.0f) continue;

            float sqrtDisc = sqrtf(disc);
            float t0 = (-b - sqrtDisc) / (2.0f * a);
            float t1 = (-b + sqrtDisc) / (2.0f * a);
            float t = (t0 >= 0.0f) ? t0 : t1;
            if (t < 0.0f || t > outHitDist) continue;

            float hitY = origin.m_Y + t * dir.m_Y;
            if (hitY < worldMinY || hitY > worldMaxY) continue;

            g_rayHitFromBelow = false;
            g_rayHitNormalOk = false;
            outHitDist = t;
            outHitPoint = Vector3(origin.m_X + t * dir.m_X, hitY, origin.m_Z + t * dir.m_Z);
            hitAnything = true;
            if (outPlacedIndex) *outPlacedIndex = placedI;
            if (anyHit) return true;
        }

        if (!md.solidTris.empty() && !md.solidGrid.empty())
        {
            Vector4 invRot(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
            Vector3 relOrigin(origin.m_X - pi.position.m_X, origin.m_Y - pi.position.m_Y, origin.m_Z - pi.position.m_Z);
            Vector3 localOrigin = QuatRotateVector(invRot, relOrigin);
            Vector3 localDir = QuatRotateVector(invRot, dir);

            const float MARCH_STEP = SEGMENT_GRID_CELL * 0.5f;
            float marchLimit = fminf(maxRange, outHitDist);
            float marchStart = 0.0f;
            {
                const float ax = dir.m_X * dir.m_X + dir.m_Z * dir.m_Z;
                if (ax > 1e-6f)
                {
                    const float bx = dxBroad * dir.m_X + dzBroad * dir.m_Z;
                    const float cq = dxBroad * dxBroad + dzBroad * dzBroad - md.boundRadius * md.boundRadius;
                    const float disc = bx * bx - ax * cq;
                    if (disc >= 0.0f)
                    {
                        const float sq = sqrtf(disc);
                        const float tIn = (bx - sq) / ax, tOut = (bx + sq) / ax;
                        if (tIn > 0.0f) marchStart = floorf(tIn / MARCH_STEP) * MARCH_STEP;
                        marchLimit = fminf(marchLimit, tOut + MARCH_STEP);
                    }
                }
            }
            const float rayY0 = localOrigin.m_Y, rayY1 = localOrigin.m_Y + localDir.m_Y * maxRange;
            const float rayYlo = fminf(rayY0, rayY1) - 0.01f, rayYhi = fmaxf(rayY0, rayY1) + 0.01f;
            if (md.solidYHi < md.solidYLo)
            {
                float lo = FLT_MAX, hi = -FLT_MAX;
                for (const CollisionFloorTri& t : md.solidTris)
                {
                    lo = fminf(lo, fminf(t.localA.m_Y, fminf(t.localB.m_Y, t.localC.m_Y)));
                    hi = fmaxf(hi, fmaxf(t.localA.m_Y, fmaxf(t.localB.m_Y, t.localC.m_Y)));
                }
                md.solidYLo = lo; md.solidYHi = hi;
            }
            if (fabsf(localDir.m_Y) > 1e-6f)
            {
                float tA = (md.solidYLo - 0.01f - localOrigin.m_Y) / localDir.m_Y;
                float tB = (md.solidYHi + 0.01f - localOrigin.m_Y) / localDir.m_Y;
                if (tA > tB) { const float tt = tA; tA = tB; tB = tt; }
                if (tA > marchStart) marchStart = floorf(tA / MARCH_STEP) * MARCH_STEP;
                marchLimit = fminf(marchLimit, tB + MARCH_STEP);
            }
            else if (localOrigin.m_Y < md.solidYLo - 0.01f || localOrigin.m_Y > md.solidYHi + 0.01f)
                marchLimit = -1.0f;
            const float lo3[3] = { localOrigin.m_X, localOrigin.m_Y, localOrigin.m_Z };
            const float ld3[3] = { localDir.m_X, localDir.m_Y, localDir.m_Z };
            int32_t lastCx = INT32_MIN, lastCz = INT32_MIN;
            uint32_t instTris = 0;
            float travelled = marchStart;
            for (int guard = 0; guard < 4096 && travelled <= marchLimit; ++guard)
            {
                g_rayMarch++;
                const float sx = localOrigin.m_X + localDir.m_X * travelled;
                const float sz = localOrigin.m_Z + localDir.m_Z * travelled;
                const int32_t cx = (int32_t)floorf(sx / SEGMENT_GRID_CELL);
                const int32_t cz = (int32_t)floorf(sz / SEGMENT_GRID_CELL);
                {
                    if (g_rayMarchOld || !exactCells) travelled += MARCH_STEP;
                    else
                    {
                        float nextT = 1.0e30f;
                        if (fabsf(localDir.m_X) > 1e-6f)
                            nextT = ((localDir.m_X > 0.0f ? (float)(cx + 1) : (float)cx) * SEGMENT_GRID_CELL - localOrigin.m_X) / localDir.m_X;
                        if (fabsf(localDir.m_Z) > 1e-6f)
                        {
                            const float tz = ((localDir.m_Z > 0.0f ? (float)(cz + 1) : (float)cz) * SEGMENT_GRID_CELL - localOrigin.m_Z) / localDir.m_Z;
                            if (tz < nextT) nextT = tz;
                        }
                        travelled = (nextT > 1.0e29f) ? marchLimit + 1.0f : fmaxf(nextT + 0.001f, travelled + 0.001f);
                    }
                }
                if (cx == lastCx && cz == lastCz) continue;
                lastCx = cx; lastCz = cz;

                auto cellIt = md.solidGrid.find(PackGridCell(cx, cz));
                if (cellIt == md.solidGrid.end()) continue;

                instTris += (uint32_t)cellIt->second.size(); g_rayTris += (uint32_t)cellIt->second.size();
                for (uint32_t triIdx : cellIt->second)
                {
                    ++g_rayCnt[3];
                    const CollisionFloorTri& tri = md.solidTris[triIdx];
                    if (fmaxf(tri.localA.m_Y, fmaxf(tri.localB.m_Y, tri.localC.m_Y)) < rayYlo
                        || fminf(tri.localA.m_Y, fminf(tri.localB.m_Y, tri.localC.m_Y)) > rayYhi) continue;
                    const float p0[3] = { tri.localA.m_X, tri.localA.m_Y, tri.localA.m_Z };
                    const float e1[3] = { tri.localB.m_X - p0[0], tri.localB.m_Y - p0[1], tri.localB.m_Z - p0[2] };
                    const float e2[3] = { tri.localC.m_X - p0[0], tri.localC.m_Y - p0[1], tri.localC.m_Z - p0[2] };
                    const float pv[3] = { ld3[1]*e2[2] - ld3[2]*e2[1],
                                          ld3[2]*e2[0] - ld3[0]*e2[2],
                                          ld3[0]*e2[1] - ld3[1]*e2[0] };
                    const float det = e1[0]*pv[0] + e1[1]*pv[1] + e1[2]*pv[2];
                    if (fabsf(det) < 0.000001f) continue;
                    if (frontOnly && det > -0.000001f) continue;
                    const float invDet = 1.0f / det;
                    const float tv[3] = { lo3[0] - p0[0], lo3[1] - p0[1], lo3[2] - p0[2] };
                    const float u = (tv[0]*pv[0] + tv[1]*pv[1] + tv[2]*pv[2]) * invDet;
                    if (u < 0.0f || u > 1.0f) continue;
                    const float qv[3] = { tv[1]*e1[2] - tv[2]*e1[1],
                                          tv[2]*e1[0] - tv[0]*e1[2],
                                          tv[0]*e1[1] - tv[1]*e1[0] };
                    const float v = (ld3[0]*qv[0] + ld3[1]*qv[1] + ld3[2]*qv[2]) * invDet;
                    if (v < 0.0f || u + v > 1.0f) continue;
                    const float tHit = (e2[0]*qv[0] + e2[1]*qv[1] + e2[2]*qv[2]) * invDet;
                    if (tHit < 0.0f || tHit > outHitDist) continue;
                    bool fromBelow = false; Vector3 belowN(0.0f, 0.0f, 0.0f);
                    if (!blockOnWalkable)
                    {
                        const float WALKABLE_NORMAL_Y_MIN = AI_WALKABLE_NY_MIN;
                        const Vector3 wn = QuatRotateVector(pi.rotation, Vector3(e1[1]*e2[2] - e1[2]*e2[1],
                                                                                 e1[2]*e2[0] - e1[0]*e2[2],
                                                                                 e1[0]*e2[1] - e1[1]*e2[0]));
                        const float wnx = wn.m_X, wny = wn.m_Y, wnz = wn.m_Z;
                        const float wnlen = sqrtf(wnx*wnx + wny*wny + wnz*wnz);
                        if (wnlen > 0.000001f && fabsf(wny) / wnlen > WALKABLE_NORMAL_Y_MIN)
                        {
                            if (!g_rayBlockFromBelow) continue;
                            const float sgn = (wny > 0.0f) ? 1.0f / wnlen : -1.0f / wnlen;
                            if ((dir.m_X * wnx + dir.m_Y * wny + dir.m_Z * wnz) * sgn <= 0.0f) { g_raySawFloorFromAbove = true; continue; }
                            fromBelow = true;
                            belowN = Vector3(-wnx * sgn, -wny * sgn, -wnz * sgn);
                        }
                    }
                    g_rayHitFromBelow = fromBelow; if (fromBelow) g_rayHitBelowNormal = belowN;
                    if (g_rayWantNormal)
                    {
                        const Vector3 hn = QuatRotateVector(pi.rotation, Vector3(e1[1]*e2[2] - e1[2]*e2[1],
                                                                                 e1[2]*e2[0] - e1[0]*e2[2],
                                                                                 e1[0]*e2[1] - e1[1]*e2[0]));
                        const float hl = sqrtf(hn.m_X*hn.m_X + hn.m_Y*hn.m_Y + hn.m_Z*hn.m_Z);
                        g_rayHitNormalOk = hl > 0.000001f;
                        if (g_rayHitNormalOk)
                        {
                            const float sg = ((dir.m_X*hn.m_X + dir.m_Y*hn.m_Y + dir.m_Z*hn.m_Z) > 0.0f ? -1.0f : 1.0f) / hl;
                            g_rayHitNormal = Vector3(hn.m_X * sg, hn.m_Y * sg, hn.m_Z * sg);
                        }
                    }
                    outHitDist = tHit;
                    outHitPoint = Vector3(origin.m_X + tHit * dir.m_X,
                                          origin.m_Y + tHit * dir.m_Y,
                                          origin.m_Z + tHit * dir.m_Z);
                    hitAnything = true;
                    if (outPlacedIndex) *outPlacedIndex = placedI;
                    if (anyHit) return true;
                }
            }
            if (instTris > g_rayWorstTris) { g_rayWorstTris = instTris; g_rayWorstPlaced = placedI; g_rayWorstRange = maxRange; g_rayWorstOrigin = origin; }
        }
    }
    return hitAnything;
}

static void BuildBoneCache(ModelData& md, CRCChecksum attachBoneCRC)
{
    static int s_attachOld = -1;
    if (s_attachOld < 0) { s_attachOld = 0; char tb[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "attachold")) s_attachOld = 1; } }
    if (attachBoneCRC == 0 && !s_attachOld) attachBoneCRC = CRC::CalcLowerCRC("hp_weapons");
    const List<Bone>& bones = md.bindBones;
    const size_t n = bones.Size();
    md.boneParentIdx.assign(n, -1);
    md.boneOrder.clear();
    md.boneOrder.reserve(n);
    md.attachBoneIdx = -1;

    md.boneCRCs.assign(n, 0);
    md.poseScratch = bones;
    std::unordered_map<std::string, size_t> nameToIdx;
    for (size_t i = 0; i < n; ++i)
    {
        md.boneCRCs[i] = CRC::CalcLowerCRC(bones[i].m_BoneName.Buffer());
        nameToIdx[bones[i].m_BoneName.Buffer()] = i;
        if (attachBoneCRC != 0
            && CRC::CalcLowerCRC(bones[i].m_BoneName.Buffer()) == attachBoneCRC)
            md.attachBoneIdx = (int)i;
    }
    for (size_t i = 0; i < n; ++i)
    {
        const std::string parent = bones[i].m_Parent.Buffer();
        if (parent.empty()) continue;
        auto it = nameToIdx.find(parent);
        if (it != nameToIdx.end()) md.boneParentIdx[i] = (int)it->second;
    }
    std::vector<uint8_t> placed(n, 0);
    bool progress = true;
    while (progress)
    {
        progress = false;
        for (size_t i = 0; i < n; ++i)
        {
            if (placed[i]) continue;
            const int p = md.boneParentIdx[i];
            if (p >= 0 && !placed[(size_t)p]) continue;
            md.boneOrder.push_back((uint16_t)i);
            placed[i] = 1;
            progress = true;
        }
    }
    for (size_t i = 0; i < n; ++i)
        if (!placed[i]) md.boneOrder.push_back((uint16_t)i);
    md.boneCacheBuilt = true;
}

static void PoseSkeletonCached(const ModelData& md, const List<Bone>& bones,
                               std::vector<BoneWorldTransform>& out)
{
    const size_t n = bones.Size();
    if (out.size() != n) out.resize(n);
    for (uint16_t oi : md.boneOrder)
    {
        const size_t i = oi;
        if (i >= n) continue;
        const int p = (i < md.boneParentIdx.size()) ? md.boneParentIdx[i] : -1;
        if (p < 0 || (size_t)p >= n)
        {
            out[i].position = bones[i].m_Position;
            out[i].rotation = bones[i].m_Rotation;
            continue;
        }
        const Vector3 rotatedLocal = QuatRotateVector(out[(size_t)p].rotation, bones[i].m_Position);
        out[i].position = Vector3(out[(size_t)p].position.m_X + rotatedLocal.m_X,
                                  out[(size_t)p].position.m_Y + rotatedLocal.m_Y,
                                  out[(size_t)p].position.m_Z + rotatedLocal.m_Z);
        out[i].rotation = QuatMultiply(out[(size_t)p].rotation, bones[i].m_Rotation);
    }
}

std::vector<BoneWorldTransform> ComputeBoneWorldTransforms(const List<Bone>& bones)
{
    std::vector<BoneWorldTransform> world(bones.Size());
    std::vector<uint8_t> done(bones.Size(), 0);
    std::unordered_map<std::string, size_t> nameToIdx;
    for (size_t i = 0; i < bones.Size(); ++i)
    {
        nameToIdx[bones[i].m_BoneName.Buffer()] = i;
    }

    for (size_t i = 0; i < bones.Size(); ++i)
    {
        if (std::string(bones[i].m_Parent.Buffer()).empty())
        {
            world[i].position = bones[i].m_Position;
            world[i].rotation = bones[i].m_Rotation;
            done[i] = 1;
        }
    }
    bool progress = true;
    while (progress)
    {
        progress = false;
        for (size_t i = 0; i < bones.Size(); ++i)
        {
            if (done[i]) continue;
            auto it = nameToIdx.find(bones[i].m_Parent.Buffer());
            if (it == nameToIdx.end()) continue;
            size_t p = it->second;
            if (!done[p]) continue;

            Vector3 rotatedLocalPos = QuatRotateVector(world[p].rotation, bones[i].m_Position);
            world[i].position = Vector3(
                world[p].position.m_X + rotatedLocalPos.m_X,
                world[p].position.m_Y + rotatedLocalPos.m_Y,
                world[p].position.m_Z + rotatedLocalPos.m_Z);
            world[i].rotation = QuatMultiply(world[p].rotation, bones[i].m_Rotation);
            done[i] = 1;
            progress = true;
        }
    }
    for (size_t i = 0; i < bones.Size(); ++i)
    {
        if (!done[i])
        {
            world[i].position = Vector3(0.0f, 0.0f, 0.0f);
            world[i].rotation = Vector4(0.0f, 0.0f, 0.0f, 1.0f);
        }
    }
    return world;
}

static std::vector<uint8_t> ComputeBoneMask(const List<Bone>& bones, const std::string& rootBoneName)
{
    std::vector<uint8_t> inMask(bones.Size(), 0);
    std::unordered_map<std::string, size_t> nameToIdx;
    for (size_t i = 0; i < bones.Size(); ++i) nameToIdx[bones[i].m_BoneName.Buffer()] = i;
    auto rootIt = nameToIdx.find(rootBoneName);
    if (rootIt == nameToIdx.end()) return inMask;
    inMask[rootIt->second] = 1;
    bool progress = true;
    while (progress)
    {
        progress = false;
        for (size_t i = 0; i < bones.Size(); ++i)
        {
            if (inMask[i]) continue;
            auto pit = nameToIdx.find(bones[i].m_Parent.Buffer());
            if (pit != nameToIdx.end() && inMask[pit->second]) { inMask[i] = 1; progress = true; }
        }
    }
    return inMask;
}

static const std::vector<uint8_t>& MaskForScope(ModelData& md, AnimScope sc)
{
    if (!md.boneMasksBuilt)
    {
        md.upperMask = ComputeBoneMask(md.bindBones, "bone_a_spine");
        {
            bool any = false; for (uint8_t b : md.upperMask) if (b) { any = true; break; }
            static int s_old = -1;
            if (s_old < 0) { s_old = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "grievwalkold")) s_old = 1; } }
            if (!any && s_old == 0) md.upperMask = ComputeBoneMask(md.bindBones, "bone_abdomen");
        }
        md.lowerMask.assign(md.upperMask.size(), 0);
        md.fullMask.assign(md.upperMask.size(), 1);
        for (size_t bi = 0; bi < md.upperMask.size(); ++bi)
            md.lowerMask[bi] = md.upperMask[bi] ? 0 : 1;
        md.boneMasksBuilt = true;
        uint32_t upperCount = 0;
        for (uint8_t b : md.upperMask) if (b) upperCount++;
        logf("MILESTONE 309: real per-model bone mask for \"%s\" - %u of %u bone(s) are upper-body\n",
             md.debugName.c_str(), (unsigned)upperCount, (unsigned)md.upperMask.size());
    }
    if (sc == AS_UPPER) return md.upperMask;
    if (sc == AS_LOWER) return md.lowerMask;
    return md.fullMask;
}

static bool SampleCurvePairVec(const std::vector<uint16_t>& indices,
                               const std::vector<float>& values,
                               uint16_t f0, float& v0, float& v1)
{
    if (indices.empty()) return false;
    v0 = values[0]; v1 = values[0];
    bool gotNext = false;
    for (size_t i = 0; i < indices.size() && i < values.size(); ++i)
    {
        if (indices[i] <= f0) { v0 = values[i]; v1 = values[i]; }
        else { v1 = (indices[i] <= f0 + 1) ? values[i] : v0; gotNext = true; break; }
    }
    if (!gotNext) v1 = v0;
    return true;
}

static bool SampleCurveAtFrame(const List<uint16_t>& indices, const List<float>& values, uint16_t frame, float& outValue)
{
    if (indices.Size() == 0) return false;
    float best = values[0];
    for (size_t i = 0; i < indices.Size(); ++i)
    {
        if (indices[i] > frame) break;
        best = values[i];
    }
    outValue = best;
    return true;
}

struct AnimatedBonePose
{
    bool valid = false;
    Vector3 position;
    Vector4 rotation;
};

static float AnimClipSec(uint32_t frames) { return frames > 1 ? (float)(frames - 1) / 30.0f : (1.0f / 30.0f); }

struct RealBoneCurves
{
    std::vector<uint16_t> idx[7];
    std::vector<float>    val[7];
    bool valid = false;
};
struct BoneCurveKeyHash { size_t operator()(const std::pair<const void*, uint64_t>& k) const
    { return std::hash<uint64_t>()(k.second) ^ (std::hash<const void*>()(k.first) * 1099511628211ull); } };
static std::unordered_map<std::pair<const void*, uint64_t>, RealBoneCurves, BoneCurveKeyHash> g_boneCurveCache;

static const RealBoneCurves& GetCachedBoneCurves(const AnimationBank& bank,
                                                 CRCChecksum animCRC, CRCChecksum boneCRC)
{
    const std::pair<const void*, uint64_t> key((const void*)&bank, ((uint64_t)animCRC << 32) | (uint64_t)boneCRC);
    auto it = g_boneCurveCache.find(key);
    if (it != g_boneCurveCache.end()) return it->second;

    RealBoneCurves entry;
    entry.valid = true;
    for (int c = 0; c < 7; ++c)
    {
        List<uint16_t> idx;
        List<float> val;
        if (!bank.GetCurve(animCRC, boneCRC, (uint16_t)c, idx, val)) { entry.valid = false; break; }
        entry.idx[c].assign(idx.GetArrayPtr(), idx.GetArrayPtr() + idx.Size());
        entry.val[c].assign(val.GetArrayPtr(), val.GetArrayPtr() + val.Size());
    }
    auto ins = g_boneCurveCache.emplace(key, std::move(entry));
    return ins.first->second;
}

static AnimatedBonePose SampleBonePose(const AnimationBank& bank, CRCChecksum animCRC, CRCChecksum boneCRC, float frame)
{
    AnimatedBonePose pose;
    const RealBoneCurves& curves = GetCachedBoneCurves(bank, animCRC, boneCRC);
    if (!curves.valid) return pose;
    const uint16_t f0 = (uint16_t)fmaxf(0.0f, floorf(frame));
    const float frac = fmaxf(0.0f, fminf(1.0f, frame - (float)f0));
    float a[7], b[7];
    for (int c = 0; c < 7; ++c)
    {
        if (!SampleCurvePairVec(curves.idx[c], curves.val[c], f0, a[c], b[c])) return pose;
    }
    const Vector4 qa(a[0], a[1], a[2], a[3]), qb(b[0], b[1], b[2], b[3]);
    pose.rotation = (frac > 0.0f) ? QuatSlerp(qa, qb, frac) : qa;
    pose.position = Vector3(a[4] + (b[4] - a[4]) * frac,
                            a[5] + (b[5] - a[5]) * frac,
                            a[6] + (b[6] - a[6]) * frac);
    pose.valid = true;
    return pose;
}

static const CRCChecksum DUMMYROOT_BONE_CRC = 0x4446e9b8u;
static CRCChecksum BoneRootCrc() { static const CRCChecksum c = CRC::CalcLowerCRC("bone_root"); return c; }
static CRCChecksum HpWeaponsCrc() { static const CRCChecksum c = CRC::CalcLowerCRC("hp_weapons"); return c; }

static bool g_boneLensOldDbg = getenv("SWBF2_BONELENSOLD") != nullptr;
static bool g_boneLensDbg = getenv("SWBF2_BONEDBG") != nullptr;
static void ApplyAnimationToSkeleton(List<Bone>& bones, const AnimationBank& bank, CRCChecksum animCRC, float frame,
                                     const std::vector<CRCChecksum>* boneCRCs = nullptr, float retargetRoot = 0.0f,
                                     bool ownLengths = false)
{
    const bool ownBones = ownLengths && !g_boneLensOldDbg;
    float kAll = 1.0f;
    if (retargetRoot > 0.0f && ownBones)
    {
        kAll = retargetRoot;
    }
    else if (retargetRoot > 0.0f)
    {
        for (size_t i = 0; i < bones.Size(); ++i)
        {
            const CRCChecksum bc = (boneCRCs != nullptr && i < boneCRCs->size())
                ? (*boneCRCs)[i] : CRC::CalcLowerCRC(bones[i].m_BoneName.Buffer());
            if (bc != BoneRootCrc()) continue;
            const AnimatedBonePose rp = SampleBonePose(bank, animCRC, bc, frame);
            if (rp.valid)
            {
                const Vector3& bp = bones[i].m_Position; const Vector3& cp = rp.position;
                const float bl = sqrtf(bp.m_X * bp.m_X + bp.m_Y * bp.m_Y + bp.m_Z * bp.m_Z);
                const float cl = sqrtf(cp.m_X * cp.m_X + cp.m_Y * cp.m_Y + cp.m_Z * cp.m_Z);
                kAll = (bl > 0.01f && fabsf(cl / bl - 1.0f) < 0.1f) ? 1.0f : retargetRoot;
                {
                    static int s_retLog = 0;
                    if (s_retLog < 24) { ++s_retLog; checkpointf("RETARGET root: bind %.3f clip %.3f -> k %.3f (retarget %.3f)", bl, cl, kAll, retargetRoot); }
                }
            }
            break;
        }
    }
    for (size_t i = 0; i < bones.Size(); ++i)
    {
        CRCChecksum boneCRC = (boneCRCs != nullptr && i < boneCRCs->size())
            ? (*boneCRCs)[i]
            : CRC::CalcLowerCRC(bones[i].m_BoneName.Buffer());
        if (boneCRC == DUMMYROOT_BONE_CRC) continue;
        AnimatedBonePose pose = SampleBonePose(bank, animCRC, boneCRC, frame);
        if (pose.valid)
        {
            const float ql = pose.rotation.m_X * pose.rotation.m_X + pose.rotation.m_Y * pose.rotation.m_Y
                           + pose.rotation.m_Z * pose.rotation.m_Z + pose.rotation.m_W * pose.rotation.m_W;
            if (!isfinite(pose.position.m_X) || !isfinite(pose.position.m_Y) || !isfinite(pose.position.m_Z)
                || !isfinite(ql) || ql < 1e-8f) continue;
            if (ownBones)
            {
                if (boneCRC == BoneRootCrc())
                    bones[i].m_Position = Vector3(pose.position.m_X * kAll, pose.position.m_Y * kAll, pose.position.m_Z * kAll);
                else if (boneCRC == HpWeaponsCrc())
                    bones[i].m_Position = pose.position;
            }
            else if (retargetRoot <= 0.0f) bones[i].m_Position = pose.position;
            else bones[i].m_Position = Vector3(pose.position.m_X * kAll, pose.position.m_Y * kAll, pose.position.m_Z * kAll);
            bones[i].m_Rotation = pose.rotation;
        }
    }
}

static void BoneLensTrace(const List<Bone>& bones, const char* tag)
{
    if (!g_boneLensDbg) return;
    static std::set<std::string> s_done;
    if (!s_done.insert(tag).second) return;
    for (size_t i = 0; i < bones.Size(); ++i)
    {
        const char* n = bones[i].m_BoneName.Buffer();
        if (n == nullptr) continue;
        if (strcmp(n, "bone_head") != 0 && strcmp(n, "bone_neck") != 0 && strcmp(n, "bone_ribcage") != 0
            && strcmp(n, "bone_l_upperarm") != 0 && strcmp(n, "bone_root") != 0) continue;
        const Vector3& p = bones[i].m_Position;
        logf("MARKSNECK %s %-16s local (%.4f %.4f %.4f) len %.4f\n", tag, n, p.m_X, p.m_Y, p.m_Z,
             sqrtf(p.m_X * p.m_X + p.m_Y * p.m_Y + p.m_Z * p.m_Z));
    }
}

static void SampleAndBlendBoneList(const List<Bone>& bindBones, const AnimationBank* bank, CRCChecksum animCRC,
    float frame, List<Bone>& blendState, float blendWeight, float retargetRoot = 0.0f, bool ownLengths = false)
{
    if (bank == nullptr) return;
    List<Bone> targetBones = bindBones;
    ApplyAnimationToSkeleton(targetBones, *bank, animCRC, frame, nullptr, retargetRoot, ownLengths);
    bool sameSkeleton = (blendState.Size() == targetBones.Size());
    for (size_t i = 0; sameSkeleton && i < blendState.Size(); ++i)
    {
        const char* a = blendState[i].m_BoneName.Buffer();
        const char* b = targetBones[i].m_BoneName.Buffer();
        sameSkeleton = (a == b) || (a != nullptr && b != nullptr && strcmp(a, b) == 0);
    }
    if (!sameSkeleton)
    {
        blendState = targetBones;
    }
    else if (blendWeight < 0.9999f)
    {
        for (size_t i = 0; i < blendState.Size(); ++i)
        {
            blendState[i].m_Position = Lerp3(blendState[i].m_Position, targetBones[i].m_Position, blendWeight);
            blendState[i].m_Rotation = QuatSlerp(blendState[i].m_Rotation, targetBones[i].m_Rotation, blendWeight);
        }
    }
    else
    {
        blendState = targetBones;
    }
}

