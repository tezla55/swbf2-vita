static int VehicleHitTeam(size_t vi, const std::vector<PlacedInstance>& placedRef)
{
    if (vi >= g_vehicles.size()) return 0;
    const VehicleState& v = g_vehicles[vi];
    if (v.team > 0) return v.team;
    if (v.pilot == -2) return g_playerTeam;
    if (v.pilot >= 0 && (size_t)v.pilot < g_aiUnits.size() && g_aiUnits[(size_t)v.pilot].placedIndex < placedRef.size())
        return placedRef[g_aiUnits[(size_t)v.pilot].placedIndex].team;
    return v.team;
}

static float PointTriDistSq(const Vector3& p, const Vector3& a, const Vector3& b, const Vector3& c)
{
    auto sub = [](const Vector3& u, const Vector3& v) { return Vector3(u.m_X - v.m_X, u.m_Y - v.m_Y, u.m_Z - v.m_Z); };
    auto dot = [](const Vector3& u, const Vector3& v) { return u.m_X * v.m_X + u.m_Y * v.m_Y + u.m_Z * v.m_Z; };
    auto at = [&](const Vector3& q) { const Vector3 d = sub(p, q); return dot(d, d); };
    const Vector3 ab = sub(b, a), ac = sub(c, a), ap = sub(p, a);
    const float d1 = dot(ab, ap), d2 = dot(ac, ap);
    if (d1 <= 0.0f && d2 <= 0.0f) return at(a);
    const Vector3 bp = sub(p, b); const float d3 = dot(ab, bp), d4 = dot(ac, bp);
    if (d3 >= 0.0f && d4 <= d3) return at(b);
    const float vc = d1 * d4 - d3 * d2;
    if (vc <= 0.0f && d1 >= 0.0f && d3 <= 0.0f) { const float v = d1 / (d1 - d3); return at(Vector3(a.m_X + ab.m_X * v, a.m_Y + ab.m_Y * v, a.m_Z + ab.m_Z * v)); }
    const Vector3 cp = sub(p, c); const float d5 = dot(ab, cp), d6 = dot(ac, cp);
    if (d6 >= 0.0f && d5 <= d6) return at(c);
    const float vb = d5 * d2 - d1 * d6;
    if (vb <= 0.0f && d2 >= 0.0f && d6 <= 0.0f) { const float w = d2 / (d2 - d6); return at(Vector3(a.m_X + ac.m_X * w, a.m_Y + ac.m_Y * w, a.m_Z + ac.m_Z * w)); }
    const float va = d3 * d6 - d5 * d4;
    if (va <= 0.0f && (d4 - d3) >= 0.0f && (d5 - d6) >= 0.0f)
    {
        const float w = (d4 - d3) / ((d4 - d3) + (d5 - d6));
        return at(Vector3(b.m_X + (c.m_X - b.m_X) * w, b.m_Y + (c.m_Y - b.m_Y) * w, b.m_Z + (c.m_Z - b.m_Z) * w));
    }
    const float denom = 1.0f / (va + vb + vc), v = vb * denom, w = vc * denom;
    return at(Vector3(a.m_X + ab.m_X * v + ac.m_X * w, a.m_Y + ab.m_Y * v + ac.m_Y * w, a.m_Z + ab.m_Z * v + ac.m_Z * w));
}
static float BlastDistanceToInstance(const Vector3& centre, const PlacedInstance& pi, const std::vector<ModelData>& uniqueModels, float fallbackLift,
                                     float cutoff = 3.4e38f)
{
    if (pi.modelIndex >= uniqueModels.size())
    {
        const float dx = pi.position.m_X - centre.m_X, dy = pi.position.m_Y + fallbackLift - centre.m_Y, dz = pi.position.m_Z - centre.m_Z;
        return sqrtf(dx * dx + dy * dy + dz * dz);
    }
    const ModelData& md = uniqueModels[pi.modelIndex];
    const Vector4 inv(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
    const Vector3 lp = QuatRotateVector(inv, Vector3(centre.m_X - pi.position.m_X, centre.m_Y - pi.position.m_Y, centre.m_Z - pi.position.m_Z));
    if (md.solidTris.empty())
    {
        const float dx = lp.m_X - md.boundCenter.m_X, dy = lp.m_Y - md.boundCenter.m_Y, dz = lp.m_Z - md.boundCenter.m_Z;
        return fmaxf(0.0f, sqrtf(dx * dx + dy * dy + dz * dz) - md.boundRadius);
    }
    static int s_bpOld = -1;
    if (s_bpOld < 0)
    {
        s_bpOld = 0; char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "blastperfold")) s_bpOld = 1; }
    }
    if (cutoff < 3.0e38f && s_bpOld == 0)
    {
        static std::vector<float> s_reach;
        const size_t mi = pi.modelIndex;
        if (s_reach.size() <= mi) s_reach.resize(uniqueModels.size(), -1.0f);
        if (s_reach[mi] < 0.0f)
        {
            float r2 = 0.0f;
            for (const CollisionFloorTri& t : md.solidTris)
                for (const Vector3* v : { &t.localA, &t.localB, &t.localC })
                    r2 = fmaxf(r2, v->m_X * v->m_X + v->m_Y * v->m_Y + v->m_Z * v->m_Z);
            s_reach[mi] = sqrtf(r2);
        }
        const float far = sqrtf(lp.m_X * lp.m_X + lp.m_Y * lp.m_Y + lp.m_Z * lp.m_Z) - s_reach[mi];
        if (far > cutoff) return far;
    }
    float best = 3.4e38f;
    for (const CollisionFloorTri& t : md.solidTris) best = fminf(best, PointTriDistSq(lp, t.localA, t.localB, t.localC));
    return sqrtf(best);
}
static const std::vector<ModelData>* g_blastModels = nullptr;
static bool BlastOccluded(const Vector3& centre, const Vector3& target, const std::vector<PlacedInstance>& placedRef, size_t targetPlaced)
{
    if (g_blastWallOld || g_blastModels == nullptr) return false;
    Vector3 d(target.m_X - centre.m_X, target.m_Y - centre.m_Y, target.m_Z - centre.m_Z);
    const float len = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
    if (len < 0.05f) return false;
    d = Vector3(d.m_X / len, d.m_Y / len, d.m_Z / len);
    float hd; Vector3 hp;
    if (FireRayHitTest(centre, d, len, *g_blastModels, placedRef, hd, hp, targetPlaced, true, nullptr,  false, true,  false,  false,  !g_turPerfOld)) return true;
    if (g_rscTerrain != nullptr)
    {
        uint32_t hint = 0;
        if (RayTerrainImpactDist(centre, d, len, *g_rscTerrain, hint) < len) return true;
    }
    return false;
}
static uint32_t g_blastSysOccluded = 0, g_blastSysApplied = 0;
static Vector3 BlastTargetPoint(const PlacedInstance& pi)
{
    if (g_blastModels != nullptr && pi.modelIndex < g_blastModels->size())
    {
        const Vector3 c = QuatRotateVector(pi.rotation, (*g_blastModels)[pi.modelIndex].boundCenter);
        return Vector3(pi.position.m_X + c.m_X, pi.position.m_Y + c.m_Y, pi.position.m_Z + c.m_Z);
    }
    return Vector3(pi.position.m_X, pi.position.m_Y + 1.0f, pi.position.m_Z);
}

static int StationIndexForPlaced(size_t placedIdx)
{
    if (placedIdx == SIZE_MAX) return -1;
    for (size_t i = 0; i < g_stations.size(); ++i)
        if (g_stations[i].placedIndex == placedIdx) return (int)i;
    return -1;
}

static void DestroyStation(size_t si, std::vector<PlacedInstance>& placedRef, const char* why)
{
    PowerupStationState& s = g_stations[si];
    if (!s.alive) return;
    s.alive = false; s.hitPoints = 0.0f; s.rebuild = 0.0f; s.tickClock = 0.0f;
    if (s.placedIndex < placedRef.size() && s.deadModel != SIZE_MAX) placedRef[s.placedIndex].modelIndex = s.deadModel;
    g_stationModelWriteTag = (int)si;
    const Vector3 centre(s.position.m_X, s.position.m_Y + 1.0f, s.position.m_Z);
    if (s.explosion.valid)
    {
        const RealExplosion& rx = s.explosion;
        WeaponStats tmp;
        tmp.name = rx.name;
        tmp.hasExplosion = true;
        tmp.explDamage = rx.damage;
        tmp.explRadiusInner = rx.dmgRadiusInner;
        tmp.explRadiusOuter = rx.dmgRadiusOuter;
        tmp.explPersonScale = rx.personScale;
        tmp.explDroidScale = rx.droidScale;
        tmp.explVehicleScale = rx.vehicleScale;
        tmp.explBuildingScale = rx.buildingScale;
        tmp.explPush = rx.push;
        tmp.explPushRadius = rx.pushRadiusOuter;
        tmp.explImpact = rx;
        tmp.explExpire = RealExplosion();
        if (rx.dmgRadiusOuter > 0.0f) ApplyRealExplosion(centre, tmp, placedRef, SIZE_MAX - 1,  false);
        else SpawnEffect(rx.effect, centre);
    }
    checkpointf("M469 station DESTROYED: #%u %s \"%s\" (%s) at (%.1f,%.1f,%.1f)", (unsigned)si, s.cls.c_str(), s.name.c_str(), why,
        s.position.m_X, s.position.m_Y, s.position.m_Z);
}

static void ApplyDamageToStation(size_t si, float damage, std::vector<PlacedInstance>& placedRef, const char* source)
{
    if (si >= g_stations.size() || damage <= 0.0f) return;
    PowerupStationState& s = g_stations[si];
    if (!s.alive) return;
    s.hitPoints -= damage;
    checkpointf("M469 station hit: #%u %s -%.1f from %s, health %.0f/%.0f", (unsigned)si, s.cls.c_str(), damage, source,
        fmaxf(s.hitPoints, 0.0f), s.maxHealth);
    if (s.hitPoints <= 0.0f) DestroyStation(si, placedRef, source);
}

bool DirectHitStation(size_t placedIdx, float damage, float buildingScale, std::vector<PlacedInstance>& placedRef, const char* source)
{
    const int si = StationIndexForPlaced(placedIdx);
    if (si < 0) return false;
    ApplyDamageToStation((size_t)si, damage * buildingScale, placedRef, source);
    return true;
}

static void ApplyBlastToStations(const Vector3& centre, const WeaponStats& wpn, std::vector<PlacedInstance>& placedRef)
{
    if (wpn.explBuildingScale <= 0.0f || wpn.explRadiusOuter <= 0.0f) return;
    for (size_t si = 0; si < g_stations.size(); ++si)
    {
        const PowerupStationState& s = g_stations[si];
        if (!s.alive) continue;
        float dist;
        if (g_blastModels != nullptr && s.placedIndex < placedRef.size()) dist = BlastDistanceToInstance(centre, placedRef[s.placedIndex], *g_blastModels, 1.0f, wpn.explRadiusOuter);
        else { const float dx = s.position.m_X - centre.m_X, dy = s.position.m_Y + 1.0f - centre.m_Y, dz = s.position.m_Z - centre.m_Z; dist = sqrtf(dx * dx + dy * dy + dz * dz); }
        const float t = RealExplosionFalloff(dist, wpn.explRadiusInner, wpn.explRadiusOuter);
        if (t > 0.0f && s.placedIndex < placedRef.size() && BlastOccluded(centre, BlastTargetPoint(placedRef[s.placedIndex]), placedRef, s.placedIndex)) continue;
        if (t > 0.0f) ApplyDamageToStation(si, wpn.explDamage * t * wpn.explBuildingScale, placedRef, wpn.name.c_str());
    }
}

static bool RepairStation(size_t si, float rebuildAmount, float healAmount, std::vector<PlacedInstance>& placedRef)
{
    if (si >= g_stations.size()) return false;
    PowerupStationState& s = g_stations[si];
    if (!s.alive)
    {
        if (rebuildAmount <= 0.0f) return false;
        s.rebuild += rebuildAmount;
        if (s.rebuild >= s.maxHealth)
        {
            s.alive = true; s.hitPoints = s.maxHealth; s.rebuild = 0.0f; s.tickClock = 0.0f;
            if (s.placedIndex < placedRef.size() && s.liveModel != SIZE_MAX) placedRef[s.placedIndex].modelIndex = s.liveModel;
            g_stationModelWriteTag = (int)si;
            checkpointf("M469 station REBUILT: #%u %s \"%s\"", (unsigned)si, s.cls.c_str(), s.name.c_str());
            CampFireObjectRepair(s.name, 0);
        }
        return true;
    }
    if (healAmount <= 0.0f || s.hitPoints >= s.maxHealth) return false;
    s.hitPoints = fminf(s.maxHealth, s.hitPoints + healAmount);
    if (s.hitPoints >= s.maxHealth) CampFireObjectRepair(s.name, 0);
    return true;
}

static void UpdateStationPoses(float dt, const Vector3& camPos, std::vector<ModelData>& uniqueModels)
{
    const float DEG = 0.017453293f;
    for (PowerupStationState& s : g_stations)
    {
        if (!s.alive || s.poseModel >= uniqueModels.size()) continue;
        const float cdx = s.position.m_X - camPos.m_X, cdz = s.position.m_Z - camPos.m_Z;
        if (cdx * cdx + cdz * cdz > 60.0f * 60.0f) continue;
        const ModelData& bm = uniqueModels[s.poseModel];
        bool turning = false;
        if (s.idleRotateSpeed > 0.0f)
        {
            if (s.idleWait > 0.0f)
            {
                s.idleWait -= dt;
                if (s.idleWait <= 0.0f) s.rootTargetYaw = (float)(rand() % 3600) * 0.1f * DEG;
            }
            else
            {
                float d = s.rootTargetYaw - s.rootYaw;
                while (d > 3.14159265f) d -= 6.2831853f;
                while (d < -3.14159265f) d += 6.2831853f;
                const float step = s.idleRotateSpeed * dt;
                if (fabsf(d) <= step) { s.rootYaw = s.rootTargetYaw; s.idleWait = fmaxf(0.1f, s.idleWaitTime); }
                else { s.rootYaw += (d > 0.0f) ? step : -step; turning = true; }
            }
        }
        s.wobbleAmt = turning ? fminf(1.0f, s.wobbleAmt + dt) : fmaxf(0.0f, s.wobbleAmt - dt);
        s.wobblePhase += dt * 4.0f;
        const float wob = sinf(s.wobblePhase);
        s.activeTimer = fmaxf(0.0f, s.activeTimer - dt);
        {
            s.spinAngle = fmodf(s.spinAngle + 360.0f * DEG * dt, 6.2831853f);
            for (size_t k = 0; k < s.activeAngle.size(); ++k)
            {
                const float d = s.activeTarget[k] - s.activeAngle[k], step = 100.0f * DEG * dt;
                if (fabsf(d) <= step) { s.activeAngle[k] = s.activeTarget[k]; s.activeTarget[k] = ((float)(rand() % 801) * 0.1f - 40.0f) * DEG; }
                else s.activeAngle[k] += (d > 0.0f) ? step : -step;
            }
        }
        List<Bone> bones = s.poseBones;
        auto rot = [&](int b, const Vector4& q) {
            if (b >= 0 && (size_t)b < bones.Size() && (size_t)b < bm.bindBones.Size())
                bones[(size_t)b].m_Rotation = QuatNormalize4(QuatMultiply(bm.bindBones[(size_t)b].m_Rotation, q));
        };
        rot(s.boneRoot, Vector4(0.0f, sinf(s.rootYaw * 0.5f), 0.0f, cosf(s.rootYaw * 0.5f)));
        if (s.boneWobble >= 0 && s.idleWobbleFactor > 0.0f)
        {
            const float a = wob * s.idleWobbleFactor * 45.0f * DEG * s.wobbleAmt;
            rot(s.boneWobble, Vector4(0.0f, 0.0f, sinf(a * 0.5f), cosf(a * 0.5f)));
            auto lift = [&](int b, float h) {
                if (b >= 0 && (size_t)b < bones.Size() && (size_t)b < bm.bindBones.Size())
                {
                    const Vector3& p0 = bm.bindBones[(size_t)b].m_Position;
                    bones[(size_t)b].m_Position = Vector3(p0.m_X, p0.m_Y + h, p0.m_Z);
                }
            };
            lift(s.boneFootL, (-wob * 0.02f + 0.02f) * s.wobbleAmt);
            lift(s.boneFootR, ( wob * 0.02f + 0.02f) * s.wobbleAmt);
        }
        for (size_t k = 0; k < s.boneActive.size() && k < s.activeAngle.size(); ++k)
            rot(s.boneActive[k], Vector4(sinf(s.activeAngle[k] * 0.5f), 0.0f, 0.0f, cosf(s.activeAngle[k] * 0.5f)));
        rot(s.boneSpin, Vector4(0.0f, 0.0f, sinf(s.spinAngle * 0.5f), cosf(s.spinAngle * 0.5f)));
        ReskinModelFromBones(uniqueModels[s.poseModel], bones, 0, nullptr, nullptr);
        static std::set<size_t> s_poseLogged;
        if (s_poseLogged.insert((size_t)(&s - &g_stations[0])).second)
        {
            const ModelData& pm = uniqueModels[s.poseModel];
            uint32_t skinned = 0, baked = 0, cpu = 0;
            for (const SegmentData& sd : pm.segments)
            {
                if (sd.interleavedVbo == 0 && pm.gpuSkin && sd.skinVbo != 0 && !pm.bonePalette.empty()) ++skinned;
                else if (sd.interleavedVbo != 0) ++baked;
                else ++cpu;
            }
            checkpointf("M471 station pose #%u %s: model %u gpuSkin %d palette %u | segments skinned %u baked %u cpu %u | yaw %.2f spin %.2f",
                (unsigned)(&s - &g_stations[0]), s.cls.c_str(), (unsigned)s.poseModel, (int)pm.gpuSkin, (unsigned)pm.bonePalette.size(),
                skinned, baked, cpu, s.rootYaw, s.spinAngle);
        }
    }
}

void ResolvePlacedDestructibles()
{
    if (g_placedDestructiblesResolved || g_sysDamageOldDbg) return;
    if (g_placedForScripts == nullptr || g_uniqueModelsForSpawn == nullptr) return;
    g_placedDestructiblesResolved = true;
    const std::vector<PlacedInstance>& pl = *g_placedForScripts;
    const std::vector<ModelData>* models = g_uniqueModelsForSpawn;
    for (size_t i = 0; i < pl.size(); ++i)
    {
        const PlacedInstance& pi = pl[i];
        if (pi.isVehicle || pi.isSoldier || pi.cpIndex >= 0 || pi.stationIndex >= 0) continue;
        if (pi.worldClass.empty()) continue;
        if (CriticalSystemByName(pi.instName) >= 0) continue;
        if (VehicleIndexForPlaced(i) >= 0) continue;
        if (StationIndexForPlaced(i) >= 0) continue;
        auto mh = g_classMaxHealth.find(pi.worldClass);
        if (mh == g_classMaxHealth.end() || mh->second <= 0.0f) continue;
        if (g_classDeadGeometry.find(pi.worldClass) == g_classDeadGeometry.end()
            && g_classDestructibleNoDead.find(pi.worldClass) == g_classDestructibleNoDead.end()) continue;
        if (models == nullptr || pi.modelIndex >= models->size() || pi.modelIndex == MODEL_LOAD_FAILED) continue;
        PlacedDestructibleState s;
        s.placed = i; s.name = pi.instName; s.lower = pi.instName;
        for (char& c : s.lower) c = (char)tolower((unsigned char)c);
        s.cls = pi.worldClass;
        s.team = (pi.team >= 1) ? pi.team : CriticalTeamFromClass(pi.worldClass, pi.instName);
        const auto at = g_instAuthoredTeam.find((int)i); const int authored = (at != g_instAuthoredTeam.end()) ? at->second : -1;
        if (authored >= 0 && !g_bldgTeamOldDbg) s.team = authored;
        s.maxHp = mh->second; s.hp = s.maxHp;
        auto dm = g_placedDestructibleDeadModel.find(pi.worldClass);
        if (dm != g_placedDestructibleDeadModel.end()) s.deadModel = dm->second;
        if (models != nullptr && pi.modelIndex < models->size())
        {
            const ModelData& md = (*models)[pi.modelIndex];
            const Vector3 c = QuatRotateVector(pi.rotation, md.boundCenter);
            s.colCenter = Vector3(pi.position.m_X + c.m_X, pi.position.m_Y + c.m_Y, pi.position.m_Z + c.m_Z);
            s.colRadius = md.boundRadius;
        }
        else { s.colCenter = pi.position; s.colRadius = 5.0f; }
        g_placedDestructibleByIndex[(int)i] = (int)g_placedDestructibles.size();
        checkpointf("SYSDAMAGE building \"%s\" (%s) authored team %d -> team %d, %.0f hp", s.name.c_str(), s.cls.c_str(), authored, s.team, s.maxHp);
        g_placedDestructibles.push_back(s);
    }
    checkpointf("SYSDAMAGE: %u placed building(s) with authored health registered (not critical systems/vehicles/stations)", (unsigned)g_placedDestructibles.size());
}
static bool ApplyPlacedDestructibleDamage(size_t placedIdx, float damage, int attackerTeam, const char* source, int* outTeam = nullptr, bool byPlayer = true)
{
    static int s_gOld = -1;
    if (s_gOld < 0) { s_gOld = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "grounddmgold")) s_gOld = 1; } }
    if ((!g_spaceAssaultOn && s_gOld == 1) || g_sysDamageOldDbg || damage <= 0.0f) return false;
    if (g_spaceAssaultOn && !byPlayer) return false;
    ResolvePlacedDestructibles();
    const int di = DestructibleIndexForPlaced(placedIdx);
    if (di < 0) return false;
    PlacedDestructibleState& s = g_placedDestructibles[(size_t)di];
    if (!s.alive) return false;
    if (attackerTeam >= 1 && s.team == attackerTeam) return false;
    if (outTeam != nullptr) *outTeam = s.team;
    s.hp -= damage;
    static uint32_t s_hitLog = 0;
    if (s_hitLog++ < 60)
        checkpointf("SYSDAMAGE \"%s\" (%s) hit for %.0f by team %d (%s): %.0f/%.0f", s.name.c_str(), s.cls.c_str(),
                    damage, attackerTeam, source, fmaxf(s.hp, 0.0f), s.maxHp);
    if (s.hp > 0.0f) return true;
    s.hp = 0.0f; s.alive = false;
    if (g_placedForScripts != nullptr && s.placed < g_placedForScripts->size())
    {
        std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
        pl[s.placed].modelIndex = (s.deadModel != SIZE_MAX) ? s.deadModel : MODEL_LOAD_FAILED;
        g_rscWorld.SetObjectCollision((int32_t)s.placed, false);
    }
    g_killedObjectNames.insert(s.lower);
    checkpointf("SYSDAMAGE \"%s\" (%s) DESTROYED by team %d (%s) - model -> %s", s.name.c_str(), s.cls.c_str(), attackerTeam, source,
                s.deadModel != SIZE_MAX ? "its DestroyedGeometryName" : "removed (none authored)");
    FireObjectKillName(s.name, byPlayer ? 0 : -1);
    CampFireObjectKill(s.cls, s.name, s.team, byPlayer ? 0 : -1, source);
    return true;
}

bool SpaceSystemDamageHit(size_t placedIdx, float damage, int attackerTeam, const char* source, int* outTeam, bool byPlayer)
{
    g_sysHitByPlayer = byPlayer;
    const bool hit = ApplyCriticalSystemDamage(placedIdx, damage, attackerTeam, source, nullptr, outTeam);
    g_sysHitByPlayer = false;
    return hit;
}
bool SpaceBuildingDamageHit(size_t placedIdx, float damage, int attackerTeam, const char* source, bool byPlayer)
{
    return ApplyPlacedDestructibleDamage(placedIdx, damage, attackerTeam, source, nullptr, byPlayer);
}

static bool g_splashDbg = false;
static bool g_splashOldDbg = false;
static int g_splashHits = 0, g_splashDeaths = 0, g_splashCredited = 0, g_splashVehHits = 0;

static void ApplyBlastToVehicles(const Vector3& centre, const WeaponStats& wpn, std::vector<PlacedInstance>& placedRef)
{
    if (wpn.explVehicleScale <= 0.0f || wpn.explRadiusOuter <= 0.0f) return;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.placedIndex >= placedRef.size()) continue;
        const Vector3& p = placedRef[v.placedIndex].position;
        float dist;
        if (g_blastModels != nullptr) dist = BlastDistanceToInstance(centre, placedRef[v.placedIndex], *g_blastModels, 1.0f, wpn.explRadiusOuter);
        else { const float dx = p.m_X - centre.m_X, dy = p.m_Y + 1.0f - centre.m_Y, dz = p.m_Z - centre.m_Z; dist = sqrtf(dx * dx + dy * dy + dz * dz); }
        const float t = RealExplosionFalloff(dist, wpn.explRadiusInner, wpn.explRadiusOuter);
        if (t > 0.0f && BlastOccluded(centre, BlastTargetPoint(placedRef[v.placedIndex]), placedRef, v.placedIndex)) continue;
        if (t > 0.0f)
        {
            const float hp0 = v.hitPoints;
            ApplyDamageToVehicle(vi, wpn.explDamage * t * wpn.explVehicleScale, placedRef, wpn.name.c_str());
            if (!g_splashOldDbg && g_vehicleShooter == -1 && v.hitPoints < hp0) PlayerHitMarker(VehicleHitTeam(vi, placedRef), false);
            if (g_splashDbg)
            {
                checkpointf("SPLASHVEH veh %u \"%s\" team %d dist %.2f dmg %.0f hp %.0f->%.0f died %d shooter %d marker %.2f",
                            (unsigned)vi, v.cls.c_str(), v.team, dist, wpn.explDamage * t * wpn.explVehicleScale,
                            hp0, v.hitPoints, (int)!v.alive, g_vehicleShooter, g_reticuleHitTimer);
                ++g_splashVehHits;
            }
        }
    }
}

static bool ExplosionEffectVisible(const Vector3& at, float visibleRadius = 60.0f)
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0; char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "expfxold")) s_old = 1; }
    }
    if (s_old == 1 || !g_listenerValid) return true;
    const float dx = at.m_X - g_listenerPos.m_X, dy = at.m_Y - g_listenerPos.m_Y, dz = at.m_Z - g_listenerPos.m_Z;
    const float d = sqrtf(dx * dx + dy * dy + dz * dz);
    if (d - visibleRadius > 1.0f * 8.0f + 400.0f) return false;
    if (d <= visibleRadius) return true;
    const float c = (dx * g_listenerFwd.m_X + dy * g_listenerFwd.m_Y + dz * g_listenerFwd.m_Z) / d;
    const float ang = acosf(fmaxf(-1.0f, fminf(1.0f, c))) - asinf(visibleRadius / d);
    return ang <= 42.0f * 0.01745329f;
}
static bool BlastCreditOldRule()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0; char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "blastcreditold")) s_old = 1; }
    }
    return s_old == 1;
}
static void FlagNearbyMinesForChainReaction(const Vector3& centre, float radiusSq);

static bool HurtOwnerOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "hurtownerold")) s = 1; } }
    return s == 1;
}
void ApplyRealExplosion(const Vector3& centre, const WeaponStats& wpn,
                               std::vector<PlacedInstance>& placedRef,
                               size_t shooterAiIndex, bool excludePlayerOwner = false)
{
    struct SpaceMulScope { SpaceMulScope(const Vector3& c) { g_soundSpaceMul = SoundSpaceGain(c); } ~SpaceMulScope() { g_soundSpaceMul = 1.0f; } } spaceMul(centre);
    if (!wpn.hasExplosion || wpn.explRadiusOuter <= 0.0f)
    {
        static int s_zeroOld = -1;
        if (s_zeroOld < 0)
        {
            s_zeroOld = 0; char tb[256] = {};
            if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "zeroexpold")) s_zeroOld = 1; }
        }
        const RealExplosion& zx = wpn.explImpact.valid ? wpn.explImpact : wpn.explExpire;
        if (wpn.hasExplosion && zx.valid && s_zeroOld == 0)
        {
            if (g_listenerValid && zx.soundDef >= 0)
            {
                const float dx = g_listenerPos.m_X - centre.m_X, dy = g_listenerPos.m_Y - centre.m_Y, dz = g_listenerPos.m_Z - centre.m_Z;
                static uint32_t s_zp = 0;
                if (PlayExplosionSound(zx.soundDef, sqrtf(dx * dx + dy * dy + dz * dz)) && s_zp++ < 6)
                    checkpointf("HITSOUND %s impact: explosion \"%s\" sound def %d at %.0f m", wpn.name.c_str(), zx.name.c_str(), zx.soundDef,
                                sqrtf(dx * dx + dy * dy + dz * dz));
            }
            if (ExplosionEffectVisible(centre)) SpawnEffect(zx.effect, centre);
            return;
        }
        checkpointf("M151 blast REFUSED: weapon=\"%s\" hasExpl=%d outer=%.1f dmg=%.1f",
            wpn.name.c_str(), (int)wpn.hasExplosion, wpn.explRadiusOuter, wpn.explDamage);
        return;
    }
    const RealExplosion& rx = wpn.explImpact.valid ? wpn.explImpact : wpn.explExpire;
    if (ExplosionEffectVisible(centre)) SpawnEffect(rx.effect, centre);

    const float pushOuterTop = rx.valid ? rx.pushRadiusOuter : wpn.explPushRadius;
    const float broadOuter = fmaxf(wpn.explRadiusOuter, pushOuterTop);
    const float outerSq = broadOuter * broadOuter;

    FlagNearbyMinesForChainReaction(centre, outerSq);

    int blastHits = 0;
    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        AIUnitState& au = g_aiUnits[ui];
        if (au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& pi = placedRef[au.placedIndex];
        if (pi.team < 0) continue;
        if (au.life != AI_LIFE_ALIVE) continue;
        if (ui == shooterAiIndex && !rx.hurtOwner && !HurtOwnerOldToken()) continue;
        if (pi.inVehicle && !pi.riderExposed) continue;
        const float qx = pi.position.m_X - centre.m_X;
        const float qy = (pi.position.m_Y + 0.9f) - centre.m_Y;
        const float qz = pi.position.m_Z - centre.m_Z;
        if (qx*qx + qy*qy + qz*qz > outerSq) continue;

        const BlastEffect e = EvaluateBlastAt(centre, wpn, rx, pi.position,
                                              pi.isDroideka,  false);
        if (!e.hit) continue;
        if (BlastOccluded(centre, Vector3(pi.position.m_X, pi.position.m_Y + 0.9f, pi.position.m_Z), placedRef, au.placedIndex)) continue;
        if (e.damage > 0.0f)
        {
            const bool playerBlast = g_splashOldDbg ? (shooterAiIndex == SIZE_MAX && excludePlayerOwner) : g_blastByPlayer;
            g_damageByPlayer = playerBlast;
            const bool blastCreditOld = BlastCreditOldRule();
            const char* const savedSrc = g_damageSource;
            g_damageSource = wpn.name.c_str();
            const float hp0 = au.health;
            if (!blastCreditOld && !playerBlast && shooterAiIndex < g_aiUnits.size())
                g_damageByAi = (int)shooterAiIndex;
            ApplyDamageToAIUnit(ui, e.damage, placedRef);
            if (JetRocketTrace())
                checkpointf("JETROCKET damage t=%.3f weapon=\"%s\" ai %u hp %.0f -> %.0f (dmg %.0f)",
                            MissionClockSec(), wpn.name.c_str(), (unsigned)ui, hp0, au.health, e.damage);
            g_damageByAi = -2;
            g_damageSource = savedSrc;
            g_damageByPlayer = false; blastHits++;
            if (!g_splashOldDbg && g_blastByPlayer && au.health < hp0) PlayerHitMarker(pi.team, false);
            if (g_splashDbg)
            {
                checkpointf("SPLASHHIT ai %u team %d dist %.2f dmg %.0f hp %.0f->%.0f died %d byPlayer %d marker %.2f",
                            (unsigned)ui, pi.team, sqrtf(qx*qx + qy*qy + qz*qz), e.damage, hp0, au.health,
                            (int)(au.life != AI_LIFE_ALIVE), (int)playerBlast, g_reticuleHitTimer);
                ++g_splashHits;
                if (au.life != AI_LIFE_ALIVE) ++g_splashDeaths;
                if (au.life != AI_LIFE_ALIVE && playerBlast) ++g_splashCredited;
            }
        }
        if (e.push.m_X != 0.0f || e.push.m_Y != 0.0f || e.push.m_Z != 0.0f)
        {
            au.pushVelX += e.push.m_X;
            au.pushVelY += e.push.m_Y;
            au.pushVelZ += e.push.m_Z;
            const bool throws = PushThrows(au.pushVelX, au.pushVelY, au.pushVelZ);
            if (throws) AIBeginThrown(au, placedRef[au.placedIndex], e.push);
            checkpointf("M454 blast push AI %u: push (%.1f,%.1f,%.1f) vel (%.1f,%.1f,%.1f) life %d -> %s", (unsigned)ui,
                e.push.m_X, e.push.m_Y, e.push.m_Z, au.pushVelX, au.pushVelY, au.pushVelZ, (int)au.life, throws ? "THROWN" : "shoved");
        }
    }

    const bool blastByPlayer = g_splashOldDbg ? (shooterAiIndex == SIZE_MAX && excludePlayerOwner) : g_blastByPlayer;
    g_vehicleShooter = (shooterAiIndex < g_aiUnits.size()) ? (int)shooterAiIndex : (blastByPlayer ? -1 : (g_blastCreditTeam > 0 ? -(100 + g_blastCreditTeam) : -2));
    { const uint64_t t0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
    ApplyBlastToVehicles(centre, wpn, placedRef);
      if (g_ordProf) g_ordRestUs[0] += sceKernelGetProcessTimeWide() - t0; }
    g_vehicleShooter = -2;
    ApplyBlastToStations(centre, wpn, placedRef);

    if (g_spaceAssaultOn)
    {
        const int attackerTeam = blastByPlayer ? g_playerTeamForScripts
            : ((shooterAiIndex < g_aiUnits.size()) ? g_aiUnits[shooterAiIndex].homeTeam : -1);
        for (size_t si = 0; si < g_criticalSystems.size(); ++si)
        {
            CriticalSystemState& s = g_criticalSystems[si];
            if (!s.alive || s.team < 1) continue;
            if (attackerTeam >= 1 && !IsHostile(attackerTeam, s.team)) continue;
            const float bdx = s.colCenter.m_X - centre.m_X, bdy = s.colCenter.m_Y - centre.m_Y, bdz = s.colCenter.m_Z - centre.m_Z;
            const float raw = sqrtf(bdx * bdx + bdy * bdy + bdz * bdz);
            if (raw - s.colRadius > broadOuter) continue;
            const float eff = RealExplosionFalloff(raw - s.colRadius * 0.5f * s.radiusDamageSizeScale,
                                                   rx.dmgRadiusInner, rx.dmgRadiusOuter);
            if (eff <= 0.0f) continue;
            const float dmg = wpn.explDamage * eff * rx.buildingScale;
            if (dmg <= 0.0f && (g_shieldScaleOldDbg || wpn.explDamage * eff * rx.shieldScale <= 0.0f)) continue;
            if (g_spaceBombDbg)
            {
                Vector3 cp = s.aimPos; float sd = 0.0f;
                if (!SystemClosestSurface((int)si, centre, cp, sd))
                { const float dx = s.aimPos.m_X - centre.m_X, dy = s.aimPos.m_Y - centre.m_Y, dz = s.aimPos.m_Z - centre.m_Z; sd = sqrtf(dx * dx + dy * dy + dz * dz); }
                const BlastEffect oldE = EvaluateBlastAt(centre, wpn, rx, cp, false, false);
                checkpointf("SPACEDMG bomb \"%s\" from \"%s\": applied %.0f (d %.1f - 0.5r %.1f = %.1f, eff %.2f x bldg %.2f x %.0f) | old rule %.0f (surface %.1f m, person scale %.2f)",
                            s.name.c_str(), wpn.name.c_str(), dmg, raw, s.colRadius * 0.5f * s.radiusDamageSizeScale,
                            raw - s.colRadius * 0.5f * s.radiusDamageSizeScale, eff, rx.buildingScale, wpn.explDamage,
                            oldE.damage, sd, wpn.explPersonScale);
            }
            if (blastByPlayer) PlayerHitMarker(s.team, false);
            {
                static std::map<std::string, std::pair<unsigned, unsigned>> s_sys;
                Vector3 tp = s.colCenter; float tsd = 0.0f;
                SystemClosestSurface((int)si, centre, tp, tsd);
                const bool occ = BlastOccluded(centre, tp, placedRef, s.placed);
                auto& c = s_sys[s.name]; (occ ? c.first : c.second)++;
                const unsigned n = c.first + c.second;
                if ((n & (n - 1)) == 0 && n >= 4)
                    checkpointf("INTERIORDEATH system \"%s\": blast hits %u, occluded %u, applied %u", s.name.c_str(), n, c.first, c.second);
                if (occ) { ++g_blastSysOccluded; continue; }
                ++g_blastSysApplied;
            }
            g_sysHitByPlayer = blastByPlayer;
            const SysShieldDamageScope shieldScope(wpn.explDamage * eff * rx.shieldScale);
            DamageCriticalSystemIndex(si, dmg, attackerTeam, wpn.name.c_str());
            g_sysHitByPlayer = false;
        }
        if (!g_sysDamageOldDbg)
        {
            ResolvePlacedDestructibles();
            for (PlacedDestructibleState& s : g_placedDestructibles)
            {
                if (!s.alive || s.team < 1) continue;
                if (attackerTeam >= 1 && !IsHostile(attackerTeam, s.team)) continue;
                const float bdx = s.colCenter.m_X - centre.m_X, bdy = s.colCenter.m_Y - centre.m_Y, bdz = s.colCenter.m_Z - centre.m_Z;
                const float raw = sqrtf(bdx * bdx + bdy * bdy + bdz * bdz);
                if (raw - s.colRadius > broadOuter) continue;
                const float eff = RealExplosionFalloff(raw - s.colRadius * 0.5f, rx.dmgRadiusInner, rx.dmgRadiusOuter);
                if (eff <= 0.0f) continue;
                const float dmg = wpn.explDamage * eff * rx.buildingScale;
                if (dmg <= 0.0f) continue;
                if (BlastOccluded(centre, s.colCenter, placedRef, s.placed)) continue;
                if (blastByPlayer) PlayerHitMarker(s.team, false);
                ApplyPlacedDestructibleDamage(s.placed, dmg, attackerTeam, wpn.name.c_str(), nullptr, blastByPlayer);
            }
        }
    }
    else if (!g_sysDamageOldDbg)
    {
        const int attackerTeam = blastByPlayer ? g_playerTeamForScripts
            : ((shooterAiIndex < g_aiUnits.size()) ? g_aiUnits[shooterAiIndex].homeTeam : -1);
        ResolvePlacedDestructibles();
        for (PlacedDestructibleState& s : g_placedDestructibles)
        {
            if (!s.alive) continue;
            if (s.team >= 1 && attackerTeam >= 1 && !IsHostile(attackerTeam, s.team)) continue;
            const float bdx = s.colCenter.m_X - centre.m_X, bdy = s.colCenter.m_Y - centre.m_Y, bdz = s.colCenter.m_Z - centre.m_Z;
            const float raw = sqrtf(bdx * bdx + bdy * bdy + bdz * bdz);
            const float eff = RealExplosionFalloff(raw - s.colRadius * 0.5f, rx.dmgRadiusInner, rx.dmgRadiusOuter);
            if (eff <= 0.0f) continue;
            const float dmg = wpn.explDamage * eff * rx.buildingScale;
            if (dmg <= 0.0f) continue;
            if (BlastOccluded(centre, s.colCenter, placedRef, s.placed)) continue;
            if (blastByPlayer) PlayerHitMarker(s.team, false);
            ApplyPlacedDestructibleDamage(s.placed, dmg, attackerTeam, wpn.name.c_str(), nullptr, blastByPlayer);
        }
    }

    bool playerHit = false;
    if (g_playerBlastPosValid && !excludePlayerOwner)
    {
        const BlastEffect e = EvaluateBlastAt(centre, wpn, rx, g_playerBlastPos,
                                               false,  false);
        if (e.hit && !BlastOccluded(centre, Vector3(g_playerBlastPos.m_X, g_playerBlastPos.m_Y + 0.9f, g_playerBlastPos.m_Z), placedRef, SIZE_MAX))
        {
            playerHit = true;
            g_playerBlastDamagePending += e.damage;
            g_lastPlayerAttackerAi = (shooterAiIndex == SIZE_MAX) ? -1 : (int)shooterAiIndex;
            g_lastPlayerKilledSelf = (shooterAiIndex == SIZE_MAX) && g_blastByPlayer;
            if (shooterAiIndex != SIZE_MAX) NoteAttackerHint((int)shooterAiIndex, centre);
            g_playerBlastPushPending.m_X += e.push.m_X;
            g_playerBlastPushPending.m_Y += e.push.m_Y;
            g_playerBlastPushPending.m_Z += e.push.m_Z;
        }
    }

    if (rx.valid && rx.shake > 0.0f && g_playerBlastPosValid)
    {
        const float dx = g_playerBlastPos.m_X - centre.m_X, dy = g_playerBlastPos.m_Y - centre.m_Y, dz = g_playerBlastPos.m_Z - centre.m_Z;
        const float k = RealExplosionFalloff(sqrtf(dx * dx + dy * dy + dz * dz), rx.shakeRadiusInner, rx.shakeRadiusOuter);
        if (k > 0.0f) AddCameraShake(rx.shake * k, rx.shakeLength > 0.05f ? rx.shakeLength : 0.5f);
    }
    if (rx.valid && rx.lightRadius > 0.0f && rx.lightColor[3] > 0.0f)
        AddDynLight(Vector3(centre.m_X, centre.m_Y + 1.0f, centre.m_Z), rx.lightRadius, rx.lightColor,
                    rx.lightDuration > 0.05f ? rx.lightDuration : 0.5f);
    else if (wpn.explRadiusOuter > 0.0f)
    {
        if (g_blastFlashes.size() >= MAX_BLAST_FLASHES) g_blastFlashes.erase(g_blastFlashes.begin());
        const float life = (rx.valid && rx.shakeLength > 0.05f) ? rx.shakeLength : 0.35f;
        g_blastFlashes.push_back(BlastFlash{ centre, wpn.explRadiusOuter, 0.0f, life, 1.0f, 0.75f, 0.35f });
    }

    bool expSoundPlayed = false;
    if (g_listenerValid && rx.valid && rx.soundDef >= 0)
    {
        const float dx = g_listenerPos.m_X - centre.m_X, dy = g_listenerPos.m_Y - centre.m_Y, dz = g_listenerPos.m_Z - centre.m_Z;
        expSoundPlayed = PlayExplosionSound(rx.soundDef, sqrtf(dx * dx + dy * dy + dz * dz));
    }
    if (!expSoundPlayed && wpn.name == "rep_weap_inf_rocket_launcher" && g_listenerValid)
    {
        const float dx = g_listenerPos.m_X - centre.m_X;
        const float dy = g_listenerPos.m_Y - centre.m_Y;
        const float dz = g_listenerPos.m_Z - centre.m_Z;
        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        const float kRealMinDist = 40.0f;
        const float kRealMaxDist = 450.0f;
        const float kRealRollOff = 4.0f;
        if (dist < kRealMaxDist)
        {
            const float gain = (dist <= kRealMinDist) ? 1.0f
                : kRealMinDist / (kRealMinDist + kRealRollOff * (dist - kRealMinDist));
            PlayRandomRocketExplosionSound(gain);
        }
    }

    const bool blastFromPlayer = (shooterAiIndex == SIZE_MAX);
    const float playerDist = g_playerBlastPosValid
        ? sqrtf((g_playerBlastPos.m_X-centre.m_X)*(g_playerBlastPos.m_X-centre.m_X)
              + (g_playerBlastPos.m_Y-centre.m_Y)*(g_playerBlastPos.m_Y-centre.m_Y)
              + (g_playerBlastPos.m_Z-centre.m_Z)*(g_playerBlastPos.m_Z-centre.m_Z))
        : -1.0f;
    checkpointf("M151 blast FIRED: weapon=\"%s\" fromPlayer=%d at (%.1f,%.1f,%.1f) "
                "dmg=%.0f dmgRinner=%.1f dmgRouter=%.1f pushR=%.1f -> %d unit(s) "
                "player=%d playerDist=%.2f",
        wpn.name.c_str(), (int)blastFromPlayer, centre.m_X, centre.m_Y, centre.m_Z,
        wpn.explDamage, wpn.explRadiusInner, wpn.explRadiusOuter, pushOuterTop, blastHits,
        (int)playerHit, playerDist);
    if (JetRocketTrace())
        checkpointf("JETROCKET blast t=%.3f weapon=\"%s\" fromPlayer=%d units=%d at (%.1f,%.1f,%.1f)",
                    MissionClockSec(), wpn.name.c_str(), (int)blastFromPlayer, blastHits,
                    centre.m_X, centre.m_Y, centre.m_Z);
}

