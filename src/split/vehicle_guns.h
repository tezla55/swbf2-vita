
static std::map<size_t, int> g_turretTargetVeh;
static std::map<size_t, unsigned> g_turretScans, g_turretCand, g_turretAcq, g_turretTgtFrames, g_turretAimFrames;
static uint64_t g_turUs[3] = {}; static uint32_t g_turShotsN = 0, g_turRaysN = 0;
static bool g_tankLogDbg = false;
static std::map<size_t, unsigned> g_tankLogShots;
static std::vector<int> g_turretTgtKind; static std::vector<size_t> g_turretTgtIdx;
static std::map<size_t, float> g_turretLastDy;
static float VehicleCombatGatherRange(const VehicleClassDef& d)
{
    float best = 0.0f;
    for (size_t si = 0; si < d.weapons.size() && si < 2; ++si)
    {
        if (d.weapons[si].weaponIdx < 0) continue;
        const WeaponStats& w = g_weaponTable[(size_t)d.weapons[si].weaponIdx];
        const float r = w.maxRange + fmaxf(d.walkMaxSpeed, 0.0f) * 5.0f;
        if (r > best) best = r;
    }
    return best;
}
static bool StapAimOld() { static const bool v = SpaceVehOldToken("stapfireold"); return v; }
static bool StapAimDbg() { static const bool v = SpaceVehOldToken("stapcensus"); return v; }
struct StapAimTally
{
    unsigned shots = 0, over = 0;
    float maxDeg = 0.0f;
    unsigned playerShots = 0, playerOver = 0;
    float maxPlayerDeg = 0.0f;
};
static std::map<std::string, StapAimTally> g_stapAim;
static unsigned g_stapAimRigShots[12] = {};
static int g_stapAimRigVeh = -1;
static void StapAimNote(const std::string& cls, float boltDeg, bool atPlayer, float dist, bool rig)
{
    StapAimTally& t = g_stapAim[cls];
    ++t.shots;
    if (boltDeg > t.maxDeg) t.maxDeg = boltDeg;
    if (boltDeg > 22.5f) ++t.over;
    if (atPlayer)
    {
        ++t.playerShots;
        if (boltDeg > t.maxPlayerDeg) t.maxPlayerDeg = boltDeg;
        if (boltDeg > 22.5f) ++t.playerOver;
    }
    if (rig) ++g_stapAimRigShots[(int)(g_aiClock / 5.0f) % 11];
    static unsigned s_logged = 0;
    if (s_logged < 400)
    {
        ++s_logged;
        checkpointf("STAPAIM shot \"%s\" t %.2f: bolt %.1f deg off the hull's forward, target %s at %.1f m%s",
                    cls.c_str(), g_aiClock, boltDeg, atPlayer ? "PLAYER" : "AI", dist, rig ? " (rig)" : "");
    }
}
static void StapAimDump(const char* when)
{
    for (auto& kv : g_stapAim)
        checkpointf("STAPAIM %s \"%s\": %u shot(s), worst bolt %.1f deg off the hull's forward, %u outside retail's 22.5 deg eye cone (%.0f %%); on the player %u shot(s), worst %.1f deg, %u outside",
                    when, kv.first.c_str(), kv.second.shots, kv.second.maxDeg, kv.second.over,
                    kv.second.shots ? 100.0f * (float)kv.second.over / (float)kv.second.shots : 0.0f,
                    kv.second.playerShots, kv.second.maxPlayerDeg, kv.second.playerOver);
    if (g_stapAimRigVeh >= 0)
    {
        std::string row;
        for (int k = 0; k < 11; ++k) row += " " + std::to_string(k * 15) + ":" + std::to_string(g_stapAimRigShots[k]);
        checkpointf("STAPAIM %s rig sweep (target bearing deg : shots from the armed hull):%s", when, row.c_str());
    }
}
static bool StapAimRigOn() { static const bool v = SpaceVehOldToken("staprig"); return v; }
static const std::string& StapAimRigClass()
{
    static std::string s;
    static bool s_read = false;
    if (!s_read)
    {
        s_read = true;
        char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        const std::string a = b;
        const size_t p = a.find("staprig=");
        if (p != std::string::npos)
            for (size_t q = p + 11; q < a.size() && (isalnum((unsigned char)a[q]) || a[q] == '_'); ++q) s += a[q];
        if (s.empty()) s = "cis_hover_stap";
    }
    return s;
}

static bool g_vehClipOldDbg = false;
static bool g_vehWepSelOldDbg = false;
static bool g_vehWeapOldDbg = false;
static bool g_vehWeapDbg = false;
static bool g_heatClampOldDbg = false;
static std::map<uint64_t, int> g_vehClipLeft;
static std::map<uint64_t, float> g_vehClipNext;
static void FireVehicleSection(size_t vi, const VehicleClassDef::WeaponSection& sec, float& cooldown, int& barrel,
                               const Vector3& camPos, const Vector3& aimDir,
                               const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef, int shooterTeam,
                               float listenerDist, float* heat = nullptr, bool* overheated = nullptr, int salvoShot = 0,
                               int lockVehicle = -1,
                               bool triggerHeld = true,
                               const TerrainData* aimTerrain = nullptr)
{
    const BonusDamageScope bonusScopeVeh(shooterTeam);
    VehicleState& v = g_vehicles[vi];
    if (sec.weaponIdx < 0 || (size_t)sec.weaponIdx >= g_weaponTable.size()) return;
    int crewAi = -2;
    if (!g_spacePointsOld)
    {
        auto cdit = g_vehicleClassDefs.find(v.cls);
        bool gunnerSec = false;
        if (cdit != g_vehicleClassDefs.end())
            for (size_t g = 0; g < cdit->second.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g)
                if (&sec == &cdit->second.gunSeats[g].weapon) { gunnerSec = true; crewAi = v.gunner[g] >= 0 ? v.gunner[g] : -2; }
        if (!gunnerSec && v.pilot >= 0) crewAi = v.pilot;
        if (crewAi >= 0 && (size_t)crewAi >= g_aiUnits.size()) crewAi = -2;
        if (crewAi == -2 && v.autoTurret && v.team > 0) crewAi = -(100 + v.team);
    }
    if (!SpaceVehOldToken("landfireold"))
    {
        auto ldit = g_vehicleClassDefs.find(v.cls);
        if (ldit != g_vehicleClassDefs.end() && ldit->second.IsFlyer() && v.flyLandFactor != 0.0f)
        {
            if (g_laatBallDbg && (int)vi == g_playerVehicle)
                checkpointf("LAATBALL fire BLOCKED: \"%s\" is a flyer in a landing region (factor %.3f) - T1d EntityFlyer::Update clears its fire controls there", v.cls.c_str(), v.flyLandFactor);
            return;
        }
    }
    const bool vehWeapOld = g_vehWeapOldDbg;
    if (vehWeapOld && salvoShot == 0 && cooldown > 0.0f) return;
    const WeaponStats& w = g_weaponTable[(size_t)sec.weaponIdx];
    const int wslot = (heat != nullptr) ? (int)(heat - v.heat) : 0;
    const bool humanSeat = ((int)vi == g_playerVehicle && wslot == SeatWeaponSlot(g_playerSeat));
    auto vcdit = g_vehicleClassDefs.find(v.cls);
    const bool overheatApplies = humanSeat || vcdit == g_vehicleClassDefs.end() || !vcdit->second.IsFlyer();
    if (salvoShot == 0 && vehWeapOld && !g_vehClipOldDbg && w.roundsPerClip > 0.0f)
    {
        const uint64_t ck = ((uint64_t)vi << 8) ^ (uint64_t)(w.name.size() * 131u + (size_t)sec.weaponIdx);
        int& left = g_vehClipLeft[ck];
        float& nextOk = g_vehClipNext[ck];
        if (nextOk > g_aiClock) return;
        if (left <= 0) left = (int)(w.roundsPerClip + 0.5f);
        --left;
        if (left <= 0)
        {
            left = (int)(w.roundsPerClip + 0.5f);
            nextOk = g_aiClock + fmaxf(0.0f, w.reloadTime);
        }
    }
    if (salvoShot == 0 && vehWeapOld)
    {
        if (heat != nullptr && overheated != nullptr && w.heatPerShot > 0.0f)
        {
            if (*overheated) return;
            *heat += w.heatPerShot;
            if (*heat >= 1.0f) { *heat = 1.0f; *overheated = true; }
        }
        cooldown = fmaxf(0.05f, w.shotDelay);
        if (g_vehWeapDbg)
            checkpointf("VEHWEAP shotold t %.3f v %u slot %d group %d \"%s\" heat %.3f hot %d salvo %d cool %.2f",
                        g_aiClock, (unsigned)vi, wslot, 1, w.name.c_str(), heat ? *heat : -1.0f,
                        (overheated && *overheated) ? 1 : 0, w.salvoCount, cooldown);
        for (int k = 1; k < w.salvoCount && k < 8; ++k)
            FireVehicleSection(vi, sec, cooldown, barrel, camPos, aimDir, uniqueModels, placedRef, shooterTeam, listenerDist, nullptr, nullptr, k, lockVehicle, triggerHeld, aimTerrain);
    }
    if (salvoShot == 0 && !vehWeapOld)
    {
        VehicleState::FireRuntime& rt = v.fireRt[wslot];
        const float now = g_aiClock;
        const int group = (w.shotsPerSalvo > 0) ? w.shotsPerSalvo : 1;
        const float salvoDelay = fmaxf(0.0f, w.salvoDelay);
        if (now < rt.reloadUntil) return;
        if (rt.reloadUntil > 0.0f)
        {
            rt.reloadUntil = 0.0f;
            rt.clipLeft = (int)(w.roundsPerClip + 0.5f);
        }
        int roundsNow = 0;
        for (int guard = 0; guard < 16; ++guard)
        {
            if (rt.pending <= 0)
            {
                if (!triggerHeld) { rt.latch = false; break; }
                if (rt.latch) break;
                if (cooldown > 0.0f) break;
                if (overheatApplies && overheated != nullptr && *overheated) break;
                if (w.roundsPerClip > 0.0f)
                {
                    if (rt.clipLeft < 0) rt.clipLeft = (int)(w.roundsPerClip + 0.5f);
                    if (rt.clipLeft < group)
                    {
                        rt.reloadUntil = now + fmaxf(0.0f, w.reloadTime);
                        if (g_vehWeapDbg)
                            checkpointf("VEHWEAP reload t %.3f v %u slot %d \"%s\": clip empty, %.2f s", now, (unsigned)vi, wslot,
                                        w.name.c_str(), w.reloadTime);
                        break;
                    }
                }
                rt.pending = (w.salvoCount >= 1) ? w.salvoCount : 1;
                rt.nextRoundAt = now + fmaxf(0.0f, w.initialSalvoDelay);
                if (w.triggerSingle && humanSeat) rt.latch = true;
            }
            if (now < rt.nextRoundAt) break;
            if (overheatApplies && overheated != nullptr && *overheated) { rt.pending = 0; break; }
            --rt.pending;
            rt.nextRoundAt = now + salvoDelay;
            if (w.roundsPerClip > 0.0f) rt.clipLeft -= group;
            if (heat != nullptr && overheated != nullptr && w.heatPerShot > 0.0f)
            {
                *heat += w.heatPerShot * (float)group;
                if (*heat > 1.0f)
                {
                    if (overheatApplies) *overheated = true;
                    if (g_heatClampOldDbg)
                    {
                        if (*heat > 1.0f + w.heatPerShot * (float)group) *heat = 1.0f + w.heatPerShot * (float)group;
                    }
                    else
                    {
                        *heat = 1.0f + w.heatPerShot;
                    }
                }
            }
            ++roundsNow;
            if (rt.pending <= 0) cooldown = fmaxf(0.05f, w.shotDelay + salvoDelay);
            if (now < rt.nextRoundAt) break;
        }
        if (roundsNow == 0) return;
        if (g_vehWeapDbg)
            checkpointf("VEHWEAP shot t %.3f v %u slot %d rounds %d group %d \"%s\" heat %.3f hot %d clip %d pend %d cool %.2f",
                        now, (unsigned)vi, wslot, roundsNow, group, w.name.c_str(), heat ? *heat : -1.0f,
                        (overheated && *overheated) ? 1 : 0, rt.clipLeft, rt.pending, cooldown);
        for (int k = 1; k < roundsNow * group && k < 8; ++k)
            FireVehicleSection(vi, sec, cooldown, barrel, camPos, aimDir, uniqueModels, placedRef, shooterTeam, listenerDist, nullptr, nullptr, k, lockVehicle, triggerHeld, aimTerrain);
    }
    static int s_shots = 0;
    if (v.isTurret)
    {
        ++g_turretShots[vi];
        auto tv = g_turretTargetVeh.find(vi);
        if (tv != g_turretTargetVeh.end() && tv->second >= 0) ++g_turretShotsVeh[vi];
    }
    if (++s_shots % 10 == 1)
        checkpointf("M436 vehicle #%u fired %s (shot %d) clip %d travels %d", (unsigned)vi, w.name.c_str(), s_shots,
                    w.fireSoundClip, (int)(w.hasExplosion || w.ordIsThrown));
    const PlacedInstance& pi = placedRef[v.placedIndex];

    Vector3 origin(pi.position.m_X, pi.position.m_Y + 1.5f, pi.position.m_Z);
    const std::vector<std::string>& pts = sec.firePoints.empty() ? sec.aimers : sec.firePoints;
    if (!pts.empty() && pi.modelIndex < uniqueModels.size())
    {
        const std::string& want = pts[(size_t)barrel % pts.size()];
        barrel = (barrel + 1) % (int)pts.size();
        auto gdit = g_vehicleClassDefs.find(v.cls);
        int gseat = -1;
        if (gdit != g_vehicleClassDefs.end())
            for (size_t g = 0; g < gdit->second.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g)
                if (&sec == &gdit->second.gunSeats[g].weapon) gseat = (int)g;
        Vector3 pivot(0.0f, 0.0f, 0.0f); bool havePivot = false;
        float swing = 0.0f;
        if (gseat >= 0)
        {
            const VehicleClassDef::GunSeat& gs = gdit->second.gunSeats[(size_t)gseat];
            std::string pivotNode = gs.turretNode;
            swing = v.gunYaw[gseat];
            if (pivotNode.empty())
            {
                const size_t k = (size_t)((barrel + (int)pts.size() - 1) % (int)pts.size());
                if (k < gs.aimers.size())
                {
                    float po; SeatAimerOffsets(gs, gs.aimers[k], v.gunYaw[gseat], v.gunPitch[gseat], swing, po);
                    pivotNode = gs.aimers[k].node;
                }
            }
            if (!pivotNode.empty())
                for (const auto& nd : uniqueModels[pi.modelIndex].nodes)
                    if (strcasecmp(nd.first.c_str(), pivotNode.c_str()) == 0) { pivot = nd.second; havePivot = true; break; }
        }
        bool foundPt = false;
        for (const auto& hp : uniqueModels[pi.modelIndex].hardpoints)
            if (strcasecmp(hp.first.c_str(), want.c_str()) == 0)
            {
                Vector3 local = hp.second;
                if (havePivot)
                {
                    const Vector4 qy(0.0f, sinf(swing * 0.5f), 0.0f, cosf(swing * 0.5f));
                    const Vector3 rel = QuatRotateVector(qy, Vector3(local.m_X - pivot.m_X, local.m_Y - pivot.m_Y, local.m_Z - pivot.m_Z));
                    local = Vector3(pivot.m_X + rel.m_X, pivot.m_Y + rel.m_Y, pivot.m_Z + rel.m_Z);
                }
                const Vector3 o = QuatRotateVector(pi.rotation, local);
                origin = Vector3(pi.position.m_X + o.m_X, pi.position.m_Y + o.m_Y, pi.position.m_Z + o.m_Z);
                foundPt = true;
                break;
            }
        if (!foundPt && pi.modelIndex < uniqueModels.size())
            for (const auto& nd : uniqueModels[pi.modelIndex].nodes)
                if (strcasecmp(nd.first.c_str(), want.c_str()) == 0)
                {
                    const Vector3 o = QuatRotateVector(pi.rotation, nd.second);
                    origin = Vector3(pi.position.m_X + o.m_X, pi.position.m_Y + o.m_Y, pi.position.m_Z + o.m_Z);
                    break;
                }
        if (g_laatSeatsDbg && (int)vi == g_playerVehicle && gseat >= 0)
        {
            const Vector4 qinv(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
            const Vector3 lo = QuatRotateVector(qinv, Vec3Sub(origin, pi.position));
            checkpointf("LAATSEATS fire: seat %d weapon \"%s\" point \"%s\" %s | muzzle hull-local (%.2f,%.2f,%.2f)",
                        gseat + 1, w.name.c_str(), want.c_str(), foundPt ? "resolved" : "FALLBACK (hull origin +1.5)",
                        lo.m_X, lo.m_Y, lo.m_Z);
        }
    }

    float aimDist = w.maxRange; Vector3 aimPt;
    if (!FireRayHitTest(camPos, aimDir, w.maxRange, uniqueModels, placedRef, aimDist, aimPt, v.placedIndex, true, nullptr,
                        v.isTurret && !g_turretEyeOld)) aimDist = w.maxRange;
    {
        static int s_vcOld = -1;
        if (s_vcOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_vcOld = strstr(ab, "vehconvergeold") ? 1 : 0; }
        size_t hitAi = SIZE_MAX; float aiD = aimDist; bool head = false;
        if (!s_vcOld && FireRayHitAIUnit(camPos, aimDir, aimDist, placedRef, hitAi, aiD, head) && hitAi < g_aiUnits.size()
            && g_aiUnits[hitAi].vehicle != (int)vi && aiD < aimDist)
            aimDist = aiD;
    }
    if (aimTerrain != nullptr && !g_atteTerOldDbg)
    {
        static uint32_t s_vcAimTerrHint = 0;
        const float gd = RayTerrainImpactDist(camPos, aimDir, aimDist, *aimTerrain, s_vcAimTerrHint);
        if (gd < aimDist) aimDist = gd;
    }
    const Vector3 tgt(camPos.m_X + aimDir.m_X * aimDist, camPos.m_Y + aimDir.m_Y * aimDist, camPos.m_Z + aimDir.m_Z * aimDist);
    Vector3 dir(tgt.m_X - origin.m_X, tgt.m_Y - origin.m_Y, tgt.m_Z - origin.m_Z);
    const float dl = sqrtf(dir.m_X * dir.m_X + dir.m_Y * dir.m_Y + dir.m_Z * dir.m_Z);
    dir = (dl > 0.001f) ? Vector3(dir.m_X / dl, dir.m_Y / dl, dir.m_Z / dl) : aimDir;
    if (g_atteLogDbg && aimTerrain != nullptr && (int)vi == g_playerVehicle)
    {
        static uint32_t s_aiAimHint = 0, s_aiFireHint = 0;
        float surf = w.maxRange; Vector3 sp;
        FireRayHitTest(camPos, aimDir, w.maxRange, uniqueModels, placedRef, surf, sp, v.placedIndex, true, nullptr);
        size_t sai = SIZE_MAX; float said = surf; bool ahead = false;
        if (FireRayHitAIUnit(camPos, aimDir, surf, placedRef, sai, said, ahead) && said < surf) surf = said;
        const float st = RayTerrainImpactDist(camPos, aimDir, surf, *aimTerrain, s_aiAimHint);
        if (st < surf) surf = st;
        const Vector3 rp(camPos.m_X + aimDir.m_X * surf, camPos.m_Y + aimDir.m_Y * surf, camPos.m_Z + aimDir.m_Z * surf);
        float fdist = w.maxRange; Vector3 fp;
        bool fh = FireRayHitTest(origin, dir, w.maxRange, uniqueModels, placedRef, fdist, fp, v.placedIndex, true, nullptr);
        const float ft = RayTerrainImpactDist(origin, dir, fh ? fdist : w.maxRange, *aimTerrain, s_aiFireHint);
        if (ft < fdist || !fh) { fdist = ft; fp = Vector3(origin.m_X + dir.m_X * ft, origin.m_Y + dir.m_Y * ft, origin.m_Z + dir.m_Z * ft); }
        const Vector3 toF(fp.m_X - camPos.m_X, fp.m_Y - camPos.m_Y, fp.m_Z - camPos.m_Z);
        const float along = Vec3Dot(toF, aimDir);
        Vector3 upP(0.0f, 1.0f, 0.0f);
        upP = Vector3(upP.m_X - aimDir.m_X * Vec3Dot(upP, aimDir), upP.m_Y - aimDir.m_Y * Vec3Dot(upP, aimDir), upP.m_Z - aimDir.m_Z * Vec3Dot(upP, aimDir));
        const float ul = sqrtf(Vec3Dot(upP, upP));
        const float upDot = (ul > 1e-4f) ? Vec3Dot(toF, upP) / ul : 0.0f;
        const float angDeg = atan2f(upDot, along) * 57.29578f;
        const Vector3& hpv = placedRef[v.placedIndex].position;
        checkpointf("ATTAIM fire \"%s\" (seat %d): reticle ray %.1f m from the eye, point (%.1f,%.1f,%.1f) %.1f m from the hull | "
                    "muzzle line hits (%.1f,%.1f,%.1f) %.1f m from the hull | impact %+.2f deg %s the reticle%s",
                    w.name.c_str(), g_playerSeat, surf, rp.m_X, rp.m_Y, rp.m_Z,
                    sqrtf((rp.m_X - hpv.m_X) * (rp.m_X - hpv.m_X) + (rp.m_Z - hpv.m_Z) * (rp.m_Z - hpv.m_Z)),
                    fp.m_X, fp.m_Y, fp.m_Z,
                    sqrtf((fp.m_X - hpv.m_X) * (fp.m_X - hpv.m_X) + (fp.m_Z - hpv.m_Z) * (fp.m_Z - hpv.m_Z)),
                    angDeg, angDeg < 0.0f ? "BELOW" : "above", g_atteTerOldDbg ? " [atteterrold]" : "");
        g_atteAimCam = camPos; g_atteAimDir = aimDir; g_atteAimValid = true;
    }
    if (sec.barrelLength > 0.01f)
        origin = Vector3(origin.m_X + dir.m_X * sec.barrelLength, origin.m_Y + dir.m_Y * sec.barrelLength,
                         origin.m_Z + dir.m_Z * sec.barrelLength);

    if (w.weaponClassLabel == "towcableweapon")
    {
        TowCableState& g_towCable = TowCableFor((int)vi);
        {
            const PlacedInstance& hp = placedRef[v.placedIndex];
            const Vector4 qi(-hp.rotation.m_X, -hp.rotation.m_Y, -hp.rotation.m_Z, hp.rotation.m_W);
            g_towCable.tipLocal = QuatRotateVector(qi, Vec3Sub(origin, hp.position));
        }
        g_towCable.active = true; g_towCable.fromVehicle = (int)vi; g_towCable.toVehicle = -1; g_towCable.team = v.team;
        g_towCable.miss = true; g_towCable.t = 0.0f; g_towCable.a = origin; g_towCable.b = origin; g_towCable.dir = dir;
        g_towCable.aim = dir; g_towCable.seat = -1;
        {
            auto dit = g_vehicleClassDefs.find(v.cls);
            for (size_t g = 0; dit != g_vehicleClassDefs.end() && g < dit->second.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g)
                if (&dit->second.gunSeats[g].weapon == &sec) g_towCable.seat = (int)g;
        }
        g_towCable.wraps.clear(); g_towCable.wrapLegs.clear();
        g_towCable.headVel = Vec3Scale(dir, w.boltVelocity > 1.0f ? w.boltVelocity : 250.0f);
        g_towCable.life = w.ordLifeSpan > 0.0f ? w.ordLifeSpan : 2.5f;
        g_towCable.gravity = w.ordGravity;
        g_towCable.initialLen = 60.0f; g_towCable.cableLen = 60.0f;
        if (w.ordInitialCableLength > 0.0f) g_towCable.initialLen = w.ordInitialCableLength;
        if (w.ordCableLength > 0.0f) g_towCable.cableLen = w.ordCableLength;
        checkpointf("TOW CABLE from vehicle #%u fired (head %.0f m/s, %.1f s)", (unsigned)vi, sqrtf(Vec3Dot(g_towCable.headVel, g_towCable.headVel)),
                    g_towCable.life);
        if (w.fireSoundClip >= 0) PlaySoundClip(w.fireSoundClip, 1.0f, SOUND_OWNER_PLAYER_THROW);
        return;
    }

    const bool atteRear = (w.name == "rep_weap_walk_atte_rear_gun");
    const bool spaTurretBarrel = !g_spaTurretSndOldDbg && (w.name == "tur_weap_spa_cannon" || w.name == "tur_weap_spa_chaingun");
    if (w.name == "cis_weap_tread_hailfire_chaingun" || atteRear || spaTurretBarrel)
    {
        auto lc = g_soundClipIndexByName.find((atteRear || spaTurretBarrel) ? "vehicle_chaingun_fire" : "wpn_chaingun_fire01");
        if (lc != g_soundClipIndexByName.end())
        {
            v.loopFireClip = lc->second;
            v.loopFireSec = w.shotDelay + 0.1f;
            v.loopFirePitch = (atteRear || spaTurretBarrel) ? 0.7f : 1.0f;
            v.loopFireGain = ((atteRear || spaTurretBarrel) ? 1.0f : 0.9f) * ((listenerDist < 0.0f) ? 1.0f : (listenerDist < 20.0f ? 1.0f : 20.0f / fmaxf(20.0f, listenerDist))) * (v.placedIndex < placedRef.size() ? SoundSpaceGain(placedRef[v.placedIndex].position) : 1.0f);
            if (g_rdSpaceVehDbg && spaTurretBarrel)
                checkpointf("RDSPACEVEH turret sound \"%s\": BarrelSound tur_weap_fly_chaingun_fire -> clip %d (vehicle_chaingun_fire), pitch 0.70, looping - owner vehicle #%d",
                            w.name.c_str(), v.loopFireClip, (int)vi);
        }
        else if (g_rdSpaceVehDbg && spaTurretBarrel)
            checkpointf("RDSPACEVEH turret sound \"%s\": sample vehicle_chaingun_fire IS NOT in the loaded bank (silent)", w.name.c_str());
    }
    else if (w.fireSoundClip >= 0)
    {
        if (listenerDist < 0.0f) PlaySoundClip(w.fireSoundClip, 1.0f, SOUND_OWNER_PLAYER, RandomWeaponFirePitchRate());
        else if (listenerDist < 200.0f)
            PlaySoundClip(w.fireSoundClip, 20.0f / (20.0f + 2.0f * fmaxf(0.0f, listenerDist - 20.0f))
                          * (v.placedIndex < placedRef.size() ? SoundSpaceGain(placedRef[v.placedIndex].position) : 1.0f),
                          SOUND_OWNER_NONE, RandomWeaponFirePitchRate());
    }

    if (g_laatBallDbg && (int)vi == g_playerVehicle)
    {
        static float s_lbRoundT = -1.0e9f;
        if (g_aiClock - s_lbRoundT > 0.5f)
        {
            s_lbRoundT = g_aiClock;
            checkpointf("LAATBALL round \"%s\": muzzle (%.1f,%.1f,%.1f) dir (%.3f,%.3f,%.3f) camPos (%.1f,%.1f,%.1f) maxRange %.0f | player seat %d",
                        w.name.c_str(), origin.m_X, origin.m_Y, origin.m_Z, dir.m_X, dir.m_Y, dir.m_Z,
                        camPos.m_X, camPos.m_Y, camPos.m_Z, w.maxRange, g_playerSeat);
        }
    }
    if (w.ordIsBeam)
    {
        float bd = w.maxRange; Vector3 bp; size_t bPlaced = SIZE_MAX;
        const bool bWorld = FireRayHitTest(origin, dir, w.maxRange, uniqueModels, placedRef, bd, bp, v.placedIndex, true, &bPlaced);
        ActiveBeam beam;
        beam.a = origin; beam.b = Vector3(origin.m_X + dir.m_X * bd, origin.m_Y + dir.m_Y * bd, origin.m_Z + dir.m_Z * bd);
        beam.life = fmaxf(0.1f, w.beamLife); beam.width = w.beamWidth;
        beam.r = w.r; beam.g = w.g; beam.bl = w.b; beam.tex = w.laserTexIsBlue ? g_laserTexBlue : g_laserTexRed;
        beam.dps = (w.maxDamage > 0.0f) ? (w.maxDamage / beam.life) : 0.0f;
        beam.origin = origin; beam.dir = dir;
        beam.range = bWorld ? bd : w.maxRange;
        beam.ownerTeam = shooterTeam; beam.ownerVehicle = (int)vi;
        beam.ownerAi = crewAi;
        beam.byPlayer = listenerDist < 0.0f;
        beam.vehicleScale = w.ordVehicleScale; beam.buildingScale = w.ordBuildingScale;
        beam.hitPlaced = bPlaced;
        beam.hitVehicle = (bPlaced != SIZE_MAX) ? VehicleIndexForPlaced(bPlaced) : -1;
        snprintf(beam.weapon, sizeof(beam.weapon), "%s", w.name.c_str());
        if (g_beams.size() >= 16) g_beams.erase(g_beams.begin());
        g_beams.push_back(beam);
        g_beamLastFired = beam.b;
        return;
    }
    if (w.secPeriod > 0 && !w.secIsFatRay && ++v.secShots >= w.secPeriod)
    {
        v.secShots = 0;
        const bool byP = listenerDist < 0.0f;
        float hd = w.secRange; Vector3 hp; size_t hpl = SIZE_MAX;
        const bool hitW = FireRayHitTest(origin, dir, w.secRange, uniqueModels, placedRef, hd, hp, v.placedIndex, true, &hpl);
        size_t ai = SIZE_MAX; float ad = w.secRange; bool head = false;
        const bool hitA = FireRayHitAIUnit(origin, dir, hitW ? hd : w.secRange, placedRef, ai, ad, head, SIZE_MAX)
                       && IsHostile(shooterTeam, placedRef[g_aiUnits[ai].placedIndex].team);
        float endD = hitA ? ad : (hitW ? hd : -1.0f);
        const char* what = "nothing";
        bool hitPlayer = false;
        if (!byP && g_playerBlastPosValid && g_playerVehicle < 0 && g_playerTeamForScripts >= 1 && IsHostile(shooterTeam, g_playerTeamForScripts))
        {
            const float cx = g_playerBlastPos.m_X - origin.m_X, cy = g_playerBlastPos.m_Y + 1.0f - origin.m_Y, cz = g_playerBlastPos.m_Z - origin.m_Z;
            const float t = cx * dir.m_X + cy * dir.m_Y + cz * dir.m_Z;
            const float px = cx - dir.m_X * t, py = cy - dir.m_Y * t, pz = cz - dir.m_Z * t;
            if (t > 0.0f && (endD < 0.0f || t < endD) && t < w.secRange && px * px + py * py + pz * pz < 0.6f * 0.6f)
            { hitPlayer = true; endD = t; g_playerBlastDamagePending += w.secMaxDamage * w.secPersonScale; what = "player"; }
        }
        if (!hitPlayer && hitA)
        {
            const bool droid = placedRef[g_aiUnits[ai].placedIndex].isDroideka;
            if (byP) PlayerHitMarker(placedRef[g_aiUnits[ai].placedIndex].team, false);
            g_damageSource = byP ? "player turret" : "turret";
            ApplyDamageToAIUnit(ai, w.secMaxDamage * (droid ? w.secDroidScale : w.secPersonScale), placedRef);
            g_damageSource = nullptr;
            what = "unit";
        }
        else if (!hitPlayer && hitW)
        {
            const Vector3 hpSec(origin.m_X + dir.m_X * endD, origin.m_Y + dir.m_Y * endD, origin.m_Z + dir.m_Z * endD);
            int hitSysTeam = 0;
            g_sysHitByPlayer = byP;
            const bool sysHit = ApplyCriticalSystemDamage(hpl, w.secMaxDamage * w.secBuildingScale, shooterTeam, w.name.c_str(), &hpSec, &hitSysTeam);
            g_sysHitByPlayer = false;
            if (sysHit)
            { if (byP) PlayerHitMarker(hitSysTeam, false); what = "critical system"; }
            else {
            const int hv = VehicleIndexForPlaced(hpl);
            if (hv >= 0 && g_vehicles[(size_t)hv].team != shooterTeam)
            {
                if (byP) PlayerHitMarker(g_vehicles[(size_t)hv].team, false);
                g_vehicleShooter = byP ? -1 : crewAi;
                ApplyDamageToVehicle((size_t)hv, w.secMaxDamage * (g_vehicles[(size_t)hv].isTurret ? w.secBuildingScale : w.secVehicleScale), placedRef, w.name.c_str());
                g_vehicleShooter = -2;
                what = "vehicle";
            }
            else if (hv < 0 && DirectHitStation(hpl, w.secMaxDamage, w.secBuildingScale, placedRef, w.name.c_str()))
            { if (byP) PlayerHitMarker(0, false); what = "station"; }
            else what = "world";
            }
        }
        if (endD > 0.0f)
        {
            const Vector3 ip(origin.m_X + dir.m_X * endD, origin.m_Y + dir.m_Y * endD, origin.m_Z + dir.m_Z * endD);
            if (!w.secImpactEffect.empty()) SpawnEffect(w.secImpactEffect, ip);
            if (!w.secExpEffect.empty()) SpawnEffect(w.secExpEffect, ip);
            if (g_listenerValid && !byP)
            {
                const float dx = g_listenerPos.m_X - ip.m_X, dy = g_listenerPos.m_Y - ip.m_Y, dz = g_listenerPos.m_Z - ip.m_Z;
                const float ld = sqrtf(dx * dx + dy * dy + dz * dz);
                if (w.secExpSoundIsFire && w.fireSoundClip >= 0 && ld < 200.0f)
                    PlaySoundClip(w.fireSoundClip, 20.0f / (20.0f + 2.0f * fmaxf(0.0f, ld - 20.0f)) * SoundSpaceGain(ip), SOUND_OWNER_NONE, RandomWeaponFirePitchRate());
                else if (!w.secExpSoundIsFire && !w.secExpSound.empty())
                    PlayExplosionSound(FindExpSoundDef(w.secExpSound), ld);
            }
        }
        static uint32_t s_secLog = 0;
        if (s_secLog++ < 12 || byP) checkpointf("M475 secondary %s from vehicle #%u%s: hit %s at %.1f m", w.name.c_str(), (unsigned)vi, byP ? " (player)" : "", what, endD);
    }
    if (w.ordIsFatRay)
    {
        const float vel = (w.boltVelocity > 0.1f) ? w.boltVelocity : 100.0f;
        const float len = ((w.ordLifeSpan > 0.0f) ? w.ordLifeSpan : 0.45f) * vel;
        float rayEnd = len; Vector3 rhp; size_t rpl = SIZE_MAX;
        FireRayHitTest(origin, dir, len, uniqueModels, placedRef, rayEnd, rhp, v.placedIndex, true, &rpl);
        const bool byP = listenerDist < 0.0f;
        auto inRay = [&](const Vector3& body, float& tOut) -> bool {
            const float cx = body.m_X - origin.m_X, cy = body.m_Y - origin.m_Y, cz = body.m_Z - origin.m_Z;
            const float t = cx * dir.m_X + cy * dir.m_Y + cz * dir.m_Z;
            if (t < 0.0f || t > rayEnd) return false;
            const float px = cx - dir.m_X * t, py = cy - dir.m_Y * t, pz = cz - dir.m_Z * t;
            const float r = fmaxf(0.75f, w.rayRadius * t / len);
            tOut = t;
            return px * px + py * py + pz * pz <= r * r;
        };
        int hits = 0;
        for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
        {
            const AIUnitState& au = g_aiUnits[ui];
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& up = placedRef[au.placedIndex];
            if (up.team < 1 || !IsHostile(shooterTeam, up.team) || (up.inVehicle && !up.riderExposed)) continue;
            float t = 0.0f;
            if (!inRay(Vector3(up.position.m_X, up.position.m_Y + 1.0f, up.position.m_Z), t)) continue;
            if (byP) PlayerHitMarker(up.team, false);
            g_damageSource = byP ? "player turret" : "turret";
            ApplyDamageToAIUnit(ui, RealDamageAtFlightTime(w, t / vel), placedRef);
            g_damageSource = nullptr;
            ++hits;
        }
        if (!byP && g_playerBlastPosValid && g_playerVehicle < 0 && g_playerTeamForScripts >= 1 && IsHostile(shooterTeam, g_playerTeamForScripts))
        {
            float t = 0.0f;
            if (inRay(Vector3(g_playerBlastPos.m_X, g_playerBlastPos.m_Y + 1.0f, g_playerBlastPos.m_Z), t))
            {
                const float wd = RealDamageAtFlightTime(w, t / vel);
                g_playerBlastDamagePending += wd; ++hits;
                NoteAttackerHint(-1, origin);
                checkpointf("M487 %s wave hit the player at %.1f m: %.0f damage", w.name.c_str(), t, wd);
            }
        }
        if (byP) checkpointf("M487 player %s wave: %d hit(s), ray %.1f m", w.name.c_str(), hits, rayEnd);
        const uint32_t id = SpawnRealOrdnance(origin, dir, sec.weaponIdx, byP, SIZE_MAX, 0.0f);
        for (ActiveOrdnance& o : g_activeOrdnance)
            if (o.id == id)
            {
                o.visualOnly = true; o.ignorePlaced = v.placedIndex;
                o.vel = Vector3(dir.m_X * vel, dir.m_Y * vel, dir.m_Z * vel);
                o.lifeRemaining = rayEnd / vel;
            }
        static uint32_t s_frLog = 0;
        if (s_frLog++ < 6) checkpointf("M474 fatray %s from vehicle #%u: ray %.1f of %.1f m, %d hit(s)", w.name.c_str(), (unsigned)vi, rayEnd, len, hits);
        return;
    }
    if (w.hasExplosion || w.ordIsThrown)
    {
        const uint32_t id = SpawnRealOrdnance(origin, dir, sec.weaponIdx,  listenerDist < 0.0f, crewAi >= 0 ? (size_t)crewAi : SIZE_MAX, 0.0f);
        for (ActiveOrdnance& o : g_activeOrdnance) if (o.id == id)
        {
            o.ignorePlaced = v.placedIndex; o.ownerTeam = shooterTeam;
            if (lockVehicle >= 0 && w.ordTurnRate > 0.0f && (size_t)lockVehicle < g_vehicles.size())
            {
                o.targetVehicle = lockVehicle;
                o.turnRate = w.ordTurnRate; o.scaleRate = w.ordScaleRate; o.scale = 0.0f;
                const bool atPlayer = (lockVehicle == g_playerVehicle);
                checkpointf("LOCKON seeker \"%s\" launched from vehicle #%u at vehicle #%d%s (TurnRate %.2f rad/s)",
                            w.name.c_str(), (unsigned)vi, lockVehicle, atPlayer ? " = THE PLAYER" : "", w.ordTurnRate);
                if (atPlayer)
                {
                    const Vector3& tp = placedRef[g_vehicles[(size_t)lockVehicle].placedIndex].position;
                    const float dx = tp.m_X - origin.m_X, dy = tp.m_Y - origin.m_Y, dz = tp.m_Z - origin.m_Z;
                    checkpointf("LOCKON INCOMING: the player's vehicle #%d is targeted at %.1f m", lockVehicle,
                                sqrtf(dx * dx + dy * dy + dz * dz));
                }
            }
        }
        if (!g_spacePointsOld && crewAi < 0 && v.autoTurret && v.team > 0) for (ActiveOrdnance& o : g_activeOrdnance) if (o.id == id) { o.creditTeam = v.team; break; }
        if (id != 0 && w.ordClassLabel == "bolt" && w.ordModelIndex == (size_t)-1 && !g_boltDrawOld)
        {
            const float vel = (w.boltVelocity > 0.1f) ? w.boltVelocity : 300.0f;
            const float life = (w.ordLifeSpan > 0.0001f) ? w.ordLifeSpan : ((vel > 0.1f) ? w.maxRange / vel : 1.0f);
            AddActiveTracer(origin, dir, vel * life, w.r, w.g, w.b, w.laserTexIsBlue ? g_laserTexBlue : g_laserTexRed, false, std::string());
            SetNewestTracerShape(w);
            g_activeTracers.back().impactSnd = -1;
            if (listenerDist < 0.0f) g_activeTracers.back().endOnGlow = true;
            for (ActiveOrdnance& o : g_activeOrdnance) if (o.id == id) { o.tracerSerial = g_activeTracers.back().serial; break; }
            { static std::map<std::string, unsigned> s_bd; const unsigned n = ++s_bd[w.name]; if ((n & (n - 1)) == 0 && n >= 4) checkpointf("BOLTDRAW %s: %u travelling bolt(s) drawn as lasers (vel %.0f, len %.1f, width %.2f)", w.name.c_str(), n, w.boltVelocity, w.laserLength, w.laserWidth); }
        }
        return;
    }
    float hitDist = w.maxRange; Vector3 hitPt; size_t hitPlaced = SIZE_MAX;
    bool hit = FireRayHitTest(origin, dir, w.maxRange, uniqueModels, placedRef, hitDist, hitPt, v.placedIndex, true, &hitPlaced);
    size_t aiIdx = SIZE_MAX; float aiDist = w.maxRange; bool head = false;
    const bool hitAI = FireRayHitAIUnit(origin, dir, hit ? hitDist : w.maxRange, placedRef, aiIdx, aiDist, head, SIZE_MAX);
    const float boltVel = (w.boltVelocity > 0.1f) ? w.boltVelocity : 300.0f;
    if (hitAI) hitDist = aiDist;
    bool hitPlayer = false, playerHead = false;
    const bool byPlayer = listenerDist < 0.0f;
    if (!byPlayer && g_playerBlastPosValid && g_playerTeamForScripts >= 1 && IsHostile(shooterTeam, g_playerTeamForScripts))
    {
        float pd = hitDist;
        if (FireRayHitPlayer(origin, dir, (hit || hitAI) ? hitDist : w.maxRange, g_playerBlastPos, pd, playerHead))
        { hitPlayer = true; hitDist = pd; }
    }
    if (g_aibeamDbg)
        checkpointf("AIBeamDBG v%u bolt %s: hit %d at %.1f, hitAI %d at %.1f, byPlayer %d, playerTest %d, pValid %d, maxRange %.0f, origin (%.1f,%.1f,%.1f) dir (%.2f,%.2f,%.2f) player (%.1f,%.1f,%.1f)",
                    (unsigned)vi, w.name.c_str(), (int)hit, hitDist, (int)hitAI, aiDist, (int)byPlayer, (int)hitPlayer, (int)g_playerBlastPosValid, w.maxRange,
                    origin.m_X, origin.m_Y, origin.m_Z, dir.m_X, dir.m_Y, dir.m_Z,
                    g_playerBlastPos.m_X, g_playerBlastPos.m_Y, g_playerBlastPos.m_Z);
    AddActiveTracer(origin, dir, hitDist, w.r, w.g, w.b, w.laserTexIsBlue ? g_laserTexBlue : g_laserTexRed, false, w.ordImpactEffect);
    SetNewestTracerShape(w);
    if (listenerDist < 0.0f && !g_activeTracers.empty()) g_activeTracers.back().endOnGlow = true;
    const float dmg = RealDamageAtFlightTime(w, hitDist / boltVel);
    if (hitPlayer)
    {
        g_playerBlastDamagePending += ApplyHitLocation(dmg, playerHead, byPlayer);
        NoteAttackerHint(-1, origin);
        static uint32_t s_vpLog = 0;
        if (s_vpLog++ < 8) checkpointf("M488 %s from vehicle #%u hit the player at %.1f m: %.0f damage", w.name.c_str(), (unsigned)vi, hitDist, ApplyHitLocation(dmg, playerHead, byPlayer));
    }
    else if (hitAI)
    {
        if (byPlayer && g_aiUnits[aiIdx].placedIndex < placedRef.size()) PlayerHitMarker(placedRef[g_aiUnits[aiIdx].placedIndex].team, head && HitLocationMult(true, true) > 1.0f);
        const float before = g_aiUnits[aiIdx].health;
        g_damageSource = byPlayer ? "player vehicle gun" : "vehicle gun";
        if (!byPlayer && crewAi != -2) g_damageByAi = crewAi;
        ApplyDamageToAIUnit(aiIdx, ApplyHitLocation(dmg, head, byPlayer), placedRef);
        if (!byPlayer && crewAi != -2) g_damageByAi = -2;
        g_damageSource = nullptr;
        if (byPlayer)
            checkpointf("M447 player %s hit AI unit %u: %.0f damage, health %.0f -> %.0f", w.name.c_str(), (unsigned)aiIdx,
                ApplyHitLocation(dmg, head, byPlayer), before, g_aiUnits[aiIdx].health);
    }
    else if (hit)
    {
        int hitSysTeam = 0;
        const SysShieldDamageScope shieldScope(dmg * w.ordShieldScale);
        g_sysHitByPlayer = byPlayer;
        const bool sysHit = ApplyCriticalSystemDamage(hitPlaced, dmg * w.ordBuildingScale, shooterTeam, w.name.c_str(), &hitPt, &hitSysTeam);
        g_sysHitByPlayer = false;
        if (sysHit)
        { if (byPlayer) PlayerHitMarker(hitSysTeam, false); }
        else {
        const int hv = VehicleIndexForPlaced(hitPlaced);
        if (hv >= 0 && g_vehicles[(size_t)hv].team != shooterTeam)
        {
            if (byPlayer) PlayerHitMarker(g_vehicles[(size_t)hv].team, false);
            g_vehicleShooter = byPlayer ? -1 : crewAi;
            const float beforeHp = g_vehicles[(size_t)hv].hitPoints;
            ApplyDamageToVehicle((size_t)hv, dmg * VehicleHitScale(g_vehicles[(size_t)hv], w), placedRef, w.name.c_str());
            g_vehicleShooter = -2;
            if (g_fireConeDbg && listenerDist >= 0.0f && hv == g_playerVehicle)
            {
                ++g_fireCone.playerHits;
                g_fireCone.playerDmg += fmaxf(0.0f, beforeHp - g_vehicles[(size_t)hv].hitPoints);
            }
        }
        else if (hv < 0 && DirectHitStation(hitPlaced, dmg, w.ordBuildingScale, placedRef, w.name.c_str()) && byPlayer)
            PlayerHitMarker(0, false);
        else if (hv < 0 && !g_laatBallOldDbg
                 && SpaceBuildingDamageHit(hitPlaced, dmg * w.ordBuildingScale, shooterTeam, w.name.c_str(), byPlayer))
        {
            if (byPlayer) PlayerHitMarker(0, false);
        }
        }
    }
}

static void FireVehicleWeapon(size_t vi, int slot, const Vector3& camPos, const Vector3& aimDir, float dt,
                              const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef, int shooterTeam,
                              float listenerDist = -1.0f,
                              int lockVehicle = -1,
                              bool triggerHeld = true,
                              const TerrainData* aimTerrain = nullptr)
{
    if (vi >= g_vehicles.size() || slot < 0 || slot > 1) return;
    VehicleState& v = g_vehicles[vi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end() || (size_t)slot >= dit->second.weapons.size()) return;
    if (g_tankLogDbg) ++g_tankLogShots[vi];
    FireVehicleSection(vi, dit->second.weapons[(size_t)slot], v.fireCooldown[slot], v.nextBarrel[slot], camPos, aimDir,
                       uniqueModels, placedRef, shooterTeam, listenerDist, &v.heat[slot], &v.overheated[slot], 0, lockVehicle, triggerHeld, aimTerrain);
    (void)dt;
}

static const WeaponStats* VehicleSlotWeapon(const VehicleState& v, int slot)
{
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end()) return nullptr;
    const VehicleClassDef::WeaponSection* sec = (slot >= 2)
        ? ((size_t)(slot - 2) < dit->second.gunSeats.size() ? &dit->second.gunSeats[(size_t)(slot - 2)].weapon : nullptr)
        : ((size_t)slot < dit->second.weapons.size() ? &dit->second.weapons[(size_t)slot] : nullptr);
    if (sec == nullptr || sec->weaponIdx < 0 || (size_t)sec->weaponIdx >= g_weaponTable.size()) return nullptr;
    return &g_weaponTable[(size_t)sec->weaponIdx];
}
static bool LockTargetPos(int t, const std::vector<PlacedInstance>& placedRef, Vector3& out)
{
    if (t >= 3000)
    {
        const size_t si = (size_t)(t - 3000);
        if (si >= g_criticalSystems.size() || !g_criticalSystems[si].alive) return false;
        out = g_criticalSystems[si].aimPos; return true;
    }
    if (t >= 1000)
    {
        const size_t vi = (size_t)(t - 1000);
        if (vi >= g_vehicles.size() || !g_vehicles[vi].alive || g_vehicles[vi].placedIndex >= placedRef.size()) return false;
        out = placedRef[g_vehicles[vi].placedIndex].position; out.m_Y += 1.5f; return true;
    }
    if (t < 0 || (size_t)t >= g_aiUnits.size() || g_aiUnits[(size_t)t].life != AI_LIFE_ALIVE) return false;
    const size_t pi = g_aiUnits[(size_t)t].placedIndex;
    if (pi >= placedRef.size() || placedRef[pi].inVehicle) return false;
    out = placedRef[pi].position; out.m_Y += 1.0f; return true;
}
static void UpdatePlayerVehicleLock(VehicleState& v, int slot, const Vector3& camPos, const Vector3& aimDir, float dt,
                                    const std::vector<PlacedInstance>& placedRef)
{
    const WeaponStats* w = VehicleSlotWeapon(v, slot);
    if (w == nullptr || w->lockOnRange <= 0.0f || (!w->targetVehicle && !w->targetPerson && !w->targetDroid)) { v.lockTarget = -1; v.lockTimer = 0.0f; return; }
    const float cone = cosf(6.0f * 0.01745329f);
    int best = -1; float bestDot = cone;
    auto consider = [&](int t, const Vector3& tp) {
        const float dx = tp.m_X - camPos.m_X, dy = tp.m_Y - camPos.m_Y, dz = tp.m_Z - camPos.m_Z;
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d < 1.0f || d > w->lockOnRange) return;
        const float dot = (dx * aimDir.m_X + dy * aimDir.m_Y + dz * aimDir.m_Z) / d;
        if (dot > bestDot) { bestDot = dot; best = t; }
    };
    if (w->targetVehicle)
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            if (&g_vehicles[vi] == &v || !g_vehicles[vi].alive || g_vehicles[vi].team == v.team) continue;
            Vector3 tp; if (LockTargetPos(1000 + (int)vi, placedRef, tp)) consider(1000 + (int)vi, tp);
        }
    if (w->targetPerson || w->targetDroid)
        for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
        {
            const size_t pi = g_aiUnits[ui].placedIndex;
            if (pi >= placedRef.size() || placedRef[pi].team == v.team || placedRef[pi].team < 1) continue;
            Vector3 tp; if (LockTargetPos((int)ui, placedRef, tp)) consider((int)ui, tp);
        }
    if (g_spaceAssaultOn)
        for (size_t si = 0; si < g_criticalSystems.size(); ++si)
        {
            const CriticalSystemState& s = g_criticalSystems[si];
            if (!s.alive || s.team == v.team || s.team < 1) continue;
            if (g_spaceLockOnNames.find(s.lower) == g_spaceLockOnNames.end()) continue;
            Vector3 tp; if (LockTargetPos(3000 + (int)si, placedRef, tp)) consider(3000 + (int)si, tp);
        }
    if (best != v.lockTarget) { v.lockTarget = best; v.lockTimer = 0.0f; }
    else if (best >= 0) v.lockTimer += dt;
}
static bool g_lockKeyOld = false;
static unsigned VehLockBtn() { return g_lockKeyOld ? SCE_CTRL_DOWN : SCE_CTRL_SQUARE; }
static unsigned VehFire2Btn() { return g_lockKeyOld ? SCE_CTRL_SQUARE : SCE_CTRL_DOWN; }
static bool VehFire2Touch()
{
    if (g_lockKeyOld) return false;
    SceTouchData td; memset(&td, 0, sizeof(td));
    if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &td, 1) >= 0)
        for (uint32_t ti = 0; ti < td.reportNum; ++ti)
            if (td.report[ti].x < 960 && td.report[ti].y > 544) return true;
    return false;
}
static bool g_lockOnOldDbg = false;
static bool g_missileWarnDbg = false;
static void UpdatePlayerVehicleLockRetail(VehicleState& v, int slot, const Vector3& eye, const Vector3& aimDir, float dt,
                                          const std::vector<PlacedInstance>& placedRef, bool firing,
                                          const std::vector<ModelData>& uniqueModels)
{
    const WeaponStats* w = VehicleSlotWeapon(v, slot);
    if (w == nullptr || w->lockOnRange <= 0.0f || !w->targetVehicle)
    {
        if (v.lockTarget >= 0) checkpointf("LOCKON player lock released: weapon \"%s\" cannot lock a vehicle", w ? w->name.c_str() : "-");
        v.lockTarget = -1; v.lockTimer = 0.0f; return;
    }
    const bool held = (v.lockTarget >= 0 && (size_t)v.lockTarget < g_vehicles.size()
                       && g_vehicles[(size_t)v.lockTarget].alive);
    float angleDeg = (held && w->lockOffAngle > 0.0f) ? w->lockOffAngle
                                                     : (w->lockOnAngle + (firing ? 45.0f : 0.0f));
    if (angleDeg < 0.001f) angleDeg = 45.0f;
    const float fAngle = angleDeg * 0.017453292f;
    const float range = (w->maxRange > 0.0f) ? w->maxRange : 2000.0f;
    int best = -1; float bestPrio = FLT_MAX;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& t = g_vehicles[vi];
        if (&t == &v || !t.alive || t.team == v.team || t.team < 1 || t.placedIndex >= placedRef.size()) continue;
        auto tdit = g_vehicleClassDefs.find(t.cls);
        const float radius = (tdit != g_vehicleClassDefs.end() && tdit->second.hullRadius > 0.1f)
                           ? tdit->second.hullRadius : 2.0f;
        const Vector3& c = placedRef[t.placedIndex].position;
        const float tx = c.m_X - eye.m_X, ty = (c.m_Y + 1.5f) - eye.m_Y, tz = c.m_Z - eye.m_Z;
        const float along = tx * aimDir.m_X + ty * aimDir.m_Y + tz * aimDir.m_Z;
        if (along < 0.0f || along > radius + range) continue;
        const float ox = tx - aimDir.m_X * along, oy = ty - aimDir.m_Y * along, oz = tz - aimDir.m_Z * along;
        const float off2 = ox * ox + oy * oy + oz * oz;
        const float cone = along * fAngle + radius;
        if (off2 > cone * cone) continue;
        const float dist = sqrtf(tx * tx + ty * ty + tz * tz);
        if (radius + w->lockOnRange < dist) continue;
        const float prio = off2 * 16.0f + along;
        if (prio >= bestPrio) continue;
        float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
        const bool blocked = FireRayHitTest(eye, aimDir, fmaxf(0.1f, along - radius - 0.5f), uniqueModels, placedRef,
                                            hd, hp, v.placedIndex, true, &hitPlaced);
        if (blocked && hitPlaced != t.placedIndex) continue;
        bestPrio = prio; best = (int)vi;
    }
    if (best != v.lockTarget)
    {
        v.lockTarget = best; v.lockTimer = 0.0f;
        if (best >= 0)
        {
            const float d = sqrtf((placedRef[g_vehicles[(size_t)best].placedIndex].position.m_X - eye.m_X) *
                                  (placedRef[g_vehicles[(size_t)best].placedIndex].position.m_X - eye.m_X) +
                                  (placedRef[g_vehicles[(size_t)best].placedIndex].position.m_Y + 1.5f - eye.m_Y) *
                                  (placedRef[g_vehicles[(size_t)best].placedIndex].position.m_Y + 1.5f - eye.m_Y) +
                                  (placedRef[g_vehicles[(size_t)best].placedIndex].position.m_Z - eye.m_Z) *
                                  (placedRef[g_vehicles[(size_t)best].placedIndex].position.m_Z - eye.m_Z));
            checkpointf("LOCKON player lock ACQUIRED: vehicle #%d \"%s\" at %.1f m (weapon \"%s\" LockOnRange %.0f, cone %.1f deg, LockTime %.1f s)",
                        best, g_vehicles[(size_t)best].cls.c_str(), d, w->name.c_str(), w->lockOnRange, angleDeg, w->lockTime);
        }
        else checkpointf("LOCKON player lock dropped (no target inside %.1f deg / %.0f m)", angleDeg, w->lockOnRange);
    }
    else if (best >= 0) v.lockTimer += dt;
}
static Vector3 LockedAimDir(const VehicleState& v, int slot, const Vector3& camPos, const Vector3& aimDir,
                            const std::vector<PlacedInstance>& placedRef)
{
    const WeaponStats* w = VehicleSlotWeapon(v, slot);
    if (w == nullptr || v.lockTarget < 0 || v.lockTimer < w->lockTime || w->lockOnRange <= 0.0f) return aimDir;
    Vector3 tp;
    if (!LockTargetPos(v.lockTarget, placedRef, tp)) return aimDir;
    Vector3 d(tp.m_X - camPos.m_X, tp.m_Y - camPos.m_Y, tp.m_Z - camPos.m_Z);
    const float l = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
    return (l > 0.1f) ? Vector3(d.m_X / l, d.m_Y / l, d.m_Z / l) : aimDir;
}
static void UpdateVehicleHeat(float dt)
{
    for (VehicleState& v : g_vehicles)
        for (int s2 = 0; s2 < 2 + MAX_GUN_SEATS; ++s2)
        {
            const WeaponStats* w = VehicleSlotWeapon(v, s2);
            if (w == nullptr) continue;
            v.heat[s2] = fmaxf(0.0f, v.heat[s2] - w->heatRecoverRate * dt);
            if (v.overheated[s2] && v.heat[s2] <= w->heatThreshold) v.overheated[s2] = false;
        }
}

static bool GunLosBlocked(const Vector3& from, const Vector3& dir, float dist, int targetVeh,
                          const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
                          size_t selfIdx, float& outHitDist)
{
    outHitDist = dist;
    float losShort = 0.2f;
    size_t tVehPlaced = SIZE_MAX;
    if (targetVeh >= 0 && (size_t)targetVeh < g_vehicles.size())
    {
        auto tdit = g_vehicleClassDefs.find(g_vehicles[(size_t)targetVeh].cls);
        if (tdit != g_vehicleClassDefs.end()) losShort = tdit->second.hullRadius + 0.5f;
        tVehPlaced = g_vehicles[(size_t)targetVeh].placedIndex;
    }
    float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
    const bool hit = FireRayHitTest(from, dir, fmaxf(0.1f, dist - losShort), uniqueModels, placed, hd, hp, selfIdx, true, &hitPlaced);
    outHitDist = hd;
    if (!hit) return false;
    if (tVehPlaced != SIZE_MAX && hitPlaced == tVehPlaced) return false;
    return true;
}
static bool g_turSelfHitOld = false;
static bool g_aimDumbOld = false; static uint32_t g_aimDumbFrames = 0; static float g_aimDumbOffSum = 0.0f;
static std::map<size_t, unsigned> g_turDiagRays, g_turDiagBlk; static std::map<size_t, std::string> g_turDiagBlkBy; static std::map<size_t, float> g_turDiagBlkAt;
static void UpdateAutoTurrets(float dt, std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels,
                              const Vector3& playerPos)
{
    const int kAutoScanRays = 5, kAutoFrameRays = 20;
    int frameRays = 0;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.alive || !v.autoTurret || !v.isTurret) continue;
        if (v.autoLifeSec > 0.0f)
        {
            v.autoLifeSec -= dt;
            if (v.autoLifeSec <= 0.0f)
            {
                checkpointf("AUTOTURRET %u \"%s\" expired (real LifeTime)", (unsigned)vi, v.cls.c_str());
                DestroyVehicle(vi, placedRef, "lifetime");
                continue;
            }
        }
        if (v.pilot >= 0 || v.gunner[0] >= 0) continue;
        if (v.placedIndex >= placedRef.size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || dit->second.gunSeats.empty()) continue;
        const VehicleClassDef::GunSeat& gs = dit->second.gunSeats[0];
        if (gs.weapon.weaponIdx < 0 || (size_t)gs.weapon.weaponIdx >= g_weaponTable.size()) continue;
        const WeaponStats& gw = g_weaponTable[(size_t)gs.weapon.weaponIdx];
        const Vector3& vp = placedRef[v.placedIndex].position;
        Vector3 eye(vp.m_X, vp.m_Y + 2.5f, vp.m_Z);
        if (!g_turretEyeOld && !gs.turretNode.empty() && placedRef[v.placedIndex].modelIndex < uniqueModels.size())
        {
            const PlacedInstance& tpi = placedRef[v.placedIndex];
            for (const auto& nd : uniqueModels[tpi.modelIndex].nodes)
                if (strcasecmp(nd.first.c_str(), gs.turretNode.c_str()) == 0)
                {
                    const Vector4 qy(0.0f, sinf(v.gunYaw[0] * 0.5f), 0.0f, cosf(v.gunYaw[0] * 0.5f));
                    const Vector3 off = QuatRotateVector(qy, gs.eyePointOffset);
                    const Vector3 o = QuatRotateVector(tpi.rotation, Vector3(nd.second.m_X + off.m_X, nd.second.m_Y + off.m_Y, nd.second.m_Z + off.m_Z));
                    eye = Vector3(vp.m_X + o.m_X, vp.m_Y + o.m_Y, vp.m_Z + o.m_Z);
                    break;
                }
        }
        v.gunCooldown[0] = fmaxf(0.0f, v.gunCooldown[0] - dt);
        v.autoScanSec -= dt;
        const bool pod = v.autoLifeSec > 0.0f;
        const float range = pod ? fminf(120.0f, gw.maxRange > 0.0f ? gw.maxRange : 60.0f)
                                : (gw.maxRange > 0.0f ? gw.maxRange : 60.0f);
        const uint64_t turScanT0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
        if (v.autoScanSec <= 0.0f && frameRays < kAutoFrameRays)
        {
            static const int kTurRays[5] = { 1, 1, 2, 4, 5 };
            const int lod = g_turLodOld ? 4 : AiLodTier(eye, playerPos, g_playerBlastPosValid);
            const int scanRayCap = g_turLodOld ? kAutoScanRays : kTurRays[lod];
            v.autoScanSec = g_turLodOld ? 0.3f : 0.4f * kAiTierInterval[lod];
            int scanRays = 0;
            v.autoHasTarget = false;
            ++g_turretScans[vi];
            bool anyCand = false;
            const float maxD2 = range * range;
            int targetVeh = -1;
            float lastD2 = -1.0f; unsigned long lastKey = 0;
            for (;;)
            {
                float bestD2 = FLT_MAX; int bestKind = 0; size_t bestIdx = 0; Vector3 bestPos;
                auto consider = [&](const Vector3& pos, int kind, size_t idx, int prio = 5) {
                    const float dx = pos.m_X - eye.m_X, dz = pos.m_Z - eye.m_Z;
                    const float h2 = dx * dx + dz * dz;
                    if (h2 >= maxD2) return;
                    float d2 = h2;
                    if (!g_turLodOld)
                    {
                        if (!AIWeaponTargets(gw, kind == 1)) return;
                        const float dy = pos.m_Y - eye.m_Y;
                        d2 = fminf(sqrtf(h2 + dy * dy), 1500.0f) * (float)(21 - prio);
                    }
                    const unsigned long key = (unsigned long)kind * 1000000ul + (unsigned long)idx;
                    if (d2 < lastD2 - 1e-3f) return;
                    if (d2 <= lastD2 + 1e-3f && key <= lastKey) return;
                    if (d2 < bestD2) { bestD2 = d2; bestKind = kind; bestIdx = idx; bestPos = pos; }
                };
                for (size_t tj = 0; tj < g_aiUnits.size(); ++tj)
                {
                    const AIUnitState& o = g_aiUnits[tj];
                    if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
                    const PlacedInstance& op = placedRef[o.placedIndex];
                    if (op.team < 1 || !IsHostile(v.team, op.team)) continue;
                    consider(op.position, 0, tj);
                }
                for (size_t vj = 0; vj < g_vehicles.size(); ++vj)
                {
                    if (vj == vi) continue;
                    const VehicleState& o = g_vehicles[vj];
                    if (!o.alive || o.team < 1 || !IsHostile(v.team, o.team) || o.placedIndex >= placedRef.size()) continue;
                    int prio = 10;
                    if (!g_turLodOld)
                    {
                        auto odit = g_vehicleClassDefs.find(o.cls);
                        if (odit != g_vehicleClassDefs.end() && odit->second.label == "walker") prio = 20;
                    }
                    consider(placedRef[o.placedIndex].position, 1, vj, prio);
                }
                if (g_playerTeamForScripts >= 1 && IsHostile(v.team, g_playerTeamForScripts) && (g_playerBlastPosValid || g_turretEyeOld))
                    consider(playerPos, 2, 0);
                if (bestD2 >= FLT_MAX) break;
                anyCand = true;
                lastD2 = bestD2; lastKey = (unsigned long)bestKind * 1000000ul + (unsigned long)bestIdx;
                const float dx = bestPos.m_X - eye.m_X, dy = bestPos.m_Y + 1.0f - eye.m_Y, dz = bestPos.m_Z - eye.m_Z;
                const float dd = sqrtf(dx * dx + dy * dy + dz * dz);
                if (dd < 0.5f) continue;
                if (scanRays >= scanRayCap || frameRays >= kAutoFrameRays) break;
                ++scanRays; ++frameRays; ++g_turRaysN; ++g_turDiagRays[vi];
                const Vector3 dir(dx / dd, dy / dd, dz / dd);
                float hd; Vector3 hp;
                size_t blockedBy = SIZE_MAX;
                size_t tgtPlaced = SIZE_MAX;
                if (bestKind == 1 && bestIdx < g_vehicles.size()) tgtPlaced = g_vehicles[bestIdx].placedIndex;
                else if (bestKind == 0 && bestIdx < g_aiUnits.size())
                {
                    const AIUnitState& ou = g_aiUnits[bestIdx];
                    tgtPlaced = (ou.vehicle >= 0 && (size_t)ou.vehicle < g_vehicles.size()) ? g_vehicles[(size_t)ou.vehicle].placedIndex : ou.placedIndex;
                }
                else if (bestKind == 2 && g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()) tgtPlaced = g_vehicles[(size_t)g_playerVehicle].placedIndex;
                bool rayBlocked = FireRayHitTest(eye, dir, dd - 0.4f, uniqueModels, placedRef, hd, hp, v.placedIndex, true, &blockedBy, !g_turretEyeOld, false, false,  false,  !g_turPerfOld);
                if (rayBlocked && !g_turSelfHitOld && tgtPlaced != SIZE_MAX && blockedBy == tgtPlaced)
                {
                    size_t nb = SIZE_MAX;
                    rayBlocked = FireRayHitTest(eye, dir, dd - 0.4f, uniqueModels, placedRef, hd, hp, v.placedIndex, true, &nb, !g_turretEyeOld, false, false, false, false)
                                 && nb != tgtPlaced;
                    if (rayBlocked) blockedBy = nb;
                }
                if (rayBlocked)
                {
                    ++g_turDiagBlk[vi]; g_turDiagBlkBy[vi] = blockedBy < placedRef.size() ? (placedRef[blockedBy].instName + "/" + (placedRef[blockedBy].modelIndex < uniqueModels.size() ? uniqueModels[placedRef[blockedBy].modelIndex].debugName : std::string("-"))) : std::string("?"); g_turDiagBlkAt[vi] = hd;
                    static std::map<size_t, unsigned> s_blkLog;
                    if (g_turretScans[vi] <= 3 && ++s_blkLog[vi] <= 2)
                        checkpointf("AUTOTURRET blocked #%u \"%s\" by \"%s\" at %.1f m (of %.1f m to the target)",
                                    (unsigned)vi, placedRef[v.placedIndex].instName.c_str(),
                                    blockedBy < placedRef.size() ? placedRef[blockedBy].instName.c_str() : "?", hd, dd);
                    continue;
                }
                v.autoHasTarget = true; v.autoTarget = bestPos;
                { if (g_turretTgtKind.size() < g_vehicles.size()) { g_turretTgtKind.resize(g_vehicles.size(), -1); g_turretTgtIdx.resize(g_vehicles.size(), 0); }
                  g_turretTgtKind[vi] = bestKind; g_turretTgtIdx[vi] = bestIdx; }
                targetVeh = (bestKind == 1) ? (int)bestIdx : -1;
                break;
            }
            g_turretTargetVeh[vi] = targetVeh;
            if (anyCand) ++g_turretCand[vi];
            if (v.autoHasTarget) ++g_turretAcq[vi];
        }
        if (g_ordProf) g_turUs[0] += sceKernelGetProcessTimeWide() - turScanT0;
        if (!v.autoHasTarget) { v.autoTrig.state = 0; continue; }
        ++g_turretTgtFrames[vi];
        const float wantYaw = atan2f(-(v.autoTarget.m_X - eye.m_X), -(v.autoTarget.m_Z - eye.m_Z)) - v.yaw;
        float dy = wantYaw - v.gunYaw[0];
        while (dy > 3.14159265f) dy -= 6.2831853f;
        while (dy < -3.14159265f) dy += 6.2831853f;
        const float step = gs.turnRate * dt;
        v.gunYaw[0] += fmaxf(-step, fminf(step, dy));
        if (gs.YawLimited()) v.gunYaw[0] = gs.ClampYawRad(v.gunYaw[0]);
        const float hd = sqrtf((v.autoTarget.m_X - eye.m_X) * (v.autoTarget.m_X - eye.m_X) + (v.autoTarget.m_Z - eye.m_Z) * (v.autoTarget.m_Z - eye.m_Z));
        v.gunPitch[0] = gs.ClampPitchRad(atan2f(v.autoTarget.m_Y + 1.0f - eye.m_Y, fmaxf(0.1f, hd)));
        g_turretLastDy[vi] = dy;
        if (fabsf(dy) < 0.15f) ++g_turretAimFrames[vi];
        bool tgtIsPlayer = false;
        if (vi < g_turretTgtKind.size())
        {
            const int k = g_turretTgtKind[vi]; const size_t ix = g_turretTgtIdx[vi];
            tgtIsPlayer = (k == 2) || (k == 1 && ix < g_vehicles.size() && ((int)ix == g_playerVehicle || g_vehicles[ix].pilot == -2));
        }
        Vector3 trueLine(v.autoTarget.m_X - eye.m_X, v.autoTarget.m_Y + 1.0f - eye.m_Y, v.autoTarget.m_Z - eye.m_Z);
        { const float tl = sqrtf(Vec3Dot(trueLine, trueLine)); trueLine = tl > 1e-4f ? Vec3Scale(trueLine, 1.0f / tl) : Vector3(0, 0, 1); }
        Vector3 lagOff(0.0f, 0.0f, 0.0f);
        if (tgtIsPlayer && !g_aimDumbOld)
        {
            const Vector3 da = AimDumbDown(v.dumbAim[0], v.dumbVel[0], v.dumbOn[0], trueLine, dt,
                                           BubbleSkillF(!(g_playerTeam >= 1 && v.team == g_playerTeam)), gw.weaponClassLabel == "cannon");
            lagOff = Vec3Sub(da, trueLine);
            ++g_aimDumbFrames; g_aimDumbOffSum += sqrtf(Vec3Dot(lagOff, lagOff));
        }
        else v.dumbOn[0] = false;
        if (fabsf(dy) < 0.15f && v.gunCooldown[0] <= 0.0f
            && AiTriggerAllows(v.autoTrig, gw, BubbleSkillF(!(g_playerTeam >= 1 && v.team == g_playerTeam))))
        {
            const float err = ((float)rand() / (float)RAND_MAX * 2.0f - 1.0f) * gw.yawSpread;
            Vector3 dir = GetForward(v.yaw + v.gunYaw[0] + err, v.gunPitch[0]);
            if (!g_turretBubbleOld && vi < g_turretTgtKind.size() && g_turretTgtKind[vi] >= 0)
            {
                const AimBubble* tb = nullptr; bool human = false;
                const int k = g_turretTgtKind[vi]; const size_t ix = g_turretTgtIdx[vi];
                if (k == 2) { tb = &g_playerBubble; human = true; }
                else if (k == 0 && ix < g_aiUnits.size()) tb = &g_aiUnits[ix].bubble;
                else if (k == 1 && ix < g_vehicles.size())
                {
                    const int pl = g_vehicles[ix].pilot;
                    if (pl == -2) { tb = &g_playerBubble; human = true; }
                    else if (pl >= 0 && (size_t)pl < g_aiUnits.size()) tb = &g_aiUnits[(size_t)pl].bubble;
                }
                if (tb != nullptr)
                {
                    const Vector3 aimP(v.autoTarget.m_X, v.autoTarget.m_Y + 1.0f, v.autoTarget.m_Z);
                    const Vector3 off = BubbleAimPointOffset(*tb, eye, aimP, gw.aiBubbleSizeMult, gw.aiBubbleDistDiv, gw.aiBubbleClamp, human, false);
                    Vector3 d2(aimP.m_X + off.m_X - eye.m_X, aimP.m_Y + off.m_Y - eye.m_Y, aimP.m_Z + off.m_Z - eye.m_Z);
                    const float l2 = sqrtf(d2.m_X * d2.m_X + d2.m_Y * d2.m_Y + d2.m_Z * d2.m_Z);
                    if (l2 > 0.5f)
                    {
                        d2 = Vector3(d2.m_X / l2, d2.m_Y / l2, d2.m_Z / l2);
                        const float ce = cosf(err), se = sinf(err);
                        dir = Vector3(d2.m_X * ce + d2.m_Z * se, d2.m_Y, -d2.m_X * se + d2.m_Z * ce);
                    }
                }
            }
            if (lagOff.m_X != 0.0f || lagOff.m_Y != 0.0f || lagOff.m_Z != 0.0f) dir = V3Norm(Vec3Add(dir, lagOff));
            const uint64_t turFireT0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
            FireVehicleSection(vi, gs.weapon, v.gunCooldown[0], v.gunBarrel[0], eye, dir, uniqueModels, placedRef, v.team,
                               fmaxf(4.0f, hd), &v.heat[2], &v.overheated[2]);
            if (g_ordProf) { g_turUs[1] += sceKernelGetProcessTimeWide() - turFireT0; ++g_turShotsN; }
        }
    }
}

static bool g_flyAiRetail = false;
static void HoverSpdSample(size_t n, AIUnitState& au, const VehicleState& v, const VehicleClassDef& d,
                           const Vector3& vp, float throttle, float strafe, float turn, float dt)
{
    au.vehSpdSec -= dt;
    if (au.vehSpdSec > 0.0f) return;
    au.vehSpdSec = 0.2f;
    const float sp = sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
    const Vector3 f = GetForward(v.yaw, 0.0f);
    const float vf = v.driveVelX * f.m_X + v.driveVelZ * f.m_Z;
    const float plane = sqrtf(d.forwardSpeed * d.forwardSpeed + d.strafeSpeed * d.strafeSpeed);
    const bool overMax = sp > plane + 0.15f, overFwd = fabsf(vf) > d.forwardSpeed + 0.15f;
    const bool wall = throttle > 0.3f && sp < 0.8f;
    const bool havePos = au.vehSpdLastPos.m_X < 1e29f;
    const float moved = havePos ? sqrtf((vp.m_X - au.vehSpdLastPos.m_X) * (vp.m_X - au.vehSpdLastPos.m_X)
                                     + (vp.m_Z - au.vehSpdLastPos.m_Z) * (vp.m_Z - au.vehSpdLastPos.m_Z)) : 0.0f;
    au.vehSpdLastPos = vp;
    const bool stuck = havePos && throttle > 0.3f && moved < 0.2f;
    HoverSpdTally& t = g_hwTally;
    ++t.samples;
    if (overMax) ++t.overMax;
    if (overFwd) ++t.overFwd;
    if (v.pushGain > 0.5f) ++t.pushSamples;
    if (wall) { ++t.wallSamples; if (++t.wallRun > t.wallRunMax) t.wallRunMax = t.wallRun; } else t.wallRun = 0;
    if (stuck) { ++t.stuckSamples; if (++t.stuckRun > t.stuckRunMax) t.stuckRunMax = t.stuckRun; } else t.stuckRun = 0;
    if (sp > t.maxSpeed) { t.maxSpeed = sp; t.maxCls = v.cls; }
    if (v.pushGain > t.maxGain) t.maxGain = v.pushGain;
    checkpointf("HOVERSPD u%u \"%s\" (%s) speed %.2f fwd %.2f | class FS %.1f SS %.1f boost %.1f (plane %.2f)%s%s | thr %.2f str %.2f turn %.2f rev %.2f avoid %.2f stuck %.2f | moved %.2f%s | push %.2f",
                (unsigned)n, v.cls.c_str(), d.label.c_str(), sp, vf, d.forwardSpeed, d.strafeSpeed, d.boostSpeed, plane,
                overMax ? " OVERMAX" : "", overFwd ? " OVERFWD" : "", throttle, strafe, turn,
                au.vehReverseSec, au.vehAvoidSec, au.vehStuckSec, moved, stuck ? " STUCKMOVE" : "", v.pushGain);
    g_hwSumSec += 0.2f;
    if (g_hwSumSec >= 30.0f)
    {
        g_hwSumSec = 0.0f;
        checkpointf("HOVERSPD tally: %u samples, %u over the class plane (+0.15), %u with |fwd| over ForwardSpeed, %u push-outs over 0.5 m/s, %u wall-press samples (longest run %u), %u hull-not-moving samples (longest run %u) | max speed %.2f (%s), max push gain %.2f",
                    t.samples, t.overMax, t.overFwd, t.pushSamples, t.wallSamples, t.wallRunMax, t.stuckSamples, t.stuckRunMax,
                    t.maxSpeed, t.maxCls.c_str(), t.maxGain);
    }
}

static Vector3 FlyerStrafeGoal(AIUnitState& au, const Vector3& vp, const VehicleClassDef& d, const Vector3& target)
{
    const float maxS = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : 30.0f;
    const float tdx = target.m_X - au.vehStrafeTarget.m_X, tdy = target.m_Y - au.vehStrafeTarget.m_Y,
                tdz = target.m_Z - au.vehStrafeTarget.m_Z;
    if (au.vehStrafeIdx >= 3 || au.vehStrafeTarget.m_X == 0.0f || (tdx * tdx + tdy * tdy + tdz * tdz) > 25.0f * 25.0f)
    {
        float dx = target.m_X - vp.m_X, dz = target.m_Z - vp.m_Z;
        const float l = sqrtf(dx * dx + dz * dz);
        if (l < 0.01f) { dx = 0.0f; dz = -1.0f; } else { dx /= l; dz /= l; }
        const float fBack = fmaxf(160.0f, maxS * 4.0f), fSide = fmaxf(40.0f, maxS);
        au.vehStrafePt[0] = Vector3(target.m_X - dx * fBack, target.m_Y + 90.0f, target.m_Z - dz * fBack);
        au.vehStrafePt[1] = Vector3(target.m_X - dx * fSide, target.m_Y, target.m_Z - dz * fSide);
        au.vehStrafePt[2] = Vector3(target.m_X + dx * fSide, target.m_Y + 30.0f, target.m_Z + dz * fSide);
        for (int k = 0; k < 3; ++k) au.vehStrafePt[k].m_Y = fminf(au.vehStrafePt[k].m_Y, g_maxFlyHeight);
        au.vehStrafeIdx = 0; au.vehStrafeTarget = target;
        if (d.label == "flyer") { static uint32_t s_runLog = 0; if (s_runLog++ < 20) checkpointf("SPACEAI strafe run at (%.0f,%.0f,%.0f): behind (%.0f,%.0f,%.0f) near (%.0f,%.0f,%.0f) past (%.0f,%.0f,%.0f)", target.m_X, target.m_Y, target.m_Z,
            au.vehStrafePt[0].m_X, au.vehStrafePt[0].m_Y, au.vehStrafePt[0].m_Z, au.vehStrafePt[1].m_X, au.vehStrafePt[1].m_Y, au.vehStrafePt[1].m_Z, au.vehStrafePt[2].m_X, au.vehStrafePt[2].m_Y, au.vehStrafePt[2].m_Z); }
    }
    while (au.vehStrafeIdx < 3)
    {
        const Vector3& p = au.vehStrafePt[au.vehStrafeIdx];
        const float dx = p.m_X - vp.m_X, dy = p.m_Y - vp.m_Y, dz = p.m_Z - vp.m_Z;
        if (dx * dx + dy * dy + dz * dz < 8.0f * 8.0f) { ++au.vehStrafeIdx; continue; }
        return p;
    }
    return target;
}

struct HeavyReservation { int target = 0; int team = 0; int shooter = 0; float t = 0.0f; };
static std::vector<HeavyReservation> g_heavyRes;
static bool g_heavyResOldDbg = false;
static bool HeavyWeaponFireAllowed(int targetKey, int team, int shooterKey, float now)
{
    if (targetKey == 0) return true;
    for (auto it = g_heavyRes.begin(); it != g_heavyRes.end();)
    {
        if (now - it->t > 10.0f) it = g_heavyRes.erase(it); else ++it;
    }
    for (HeavyReservation& r : g_heavyRes)
        if (r.target == targetKey && r.team == team && r.shooter == shooterKey) { r.t = now; return true; }
    int used = 0;
    for (const HeavyReservation& r : g_heavyRes) if (r.target == targetKey && r.team == team) ++used;
    if (used >= 1) return false;
    g_heavyRes.push_back(HeavyReservation{ targetKey, team, shooterKey, now });
    return true;
}

static bool SeatTargetVisible(const Vector3& eye, const Vector3& tp, bool isPlayer, size_t placedIdx,
                              const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef)
{
    float r = 0.0f;
    if (placedIdx < placedRef.size())
    {
        const size_t mi = placedRef[placedIdx].modelIndex;
        if (mi < uniqueModels.size()) r = uniqueModels[mi].boundRadius;
    }
    float maxD = r * 20.0f + 30.0f;
    if (isPlayer) maxD *= 2.0f;
    const float dx = tp.m_X - eye.m_X, dy = tp.m_Y - eye.m_Y, dz = tp.m_Z - eye.m_Z;
    return dx * dx + dy * dy + dz * dz < maxD * maxD;
}

static Vector3 SeatAimLead(const Vector3& eye, const Vector3& tp, const Vector3& tv, const WeaponStats* sw, bool lead)
{
    Vector3 p(tp.m_X, tp.m_Y + 1.0f, tp.m_Z);
    if (!lead || sw == nullptr || sw->boltVelocity < 1.0f) return p;
    const float dx = p.m_X - eye.m_X, dy = p.m_Y - eye.m_Y, dz = p.m_Z - eye.m_Z;
    const float dsq = dx * dx + dy * dy + dz * dz;
    if (dsq < 0.25f) return p;
    const float b = -(tv.m_X * dx + tv.m_Y * dy + tv.m_Z * dz);
    const float vsq = tv.m_X * tv.m_X + tv.m_Y * tv.m_Y + tv.m_Z * tv.m_Z;
    const float disc = b * b - (vsq - sw->boltVelocity * sw->boltVelocity) * dsq;
    if (disc <= 0.0f) return p;
    const float denom = b + sqrtf(disc);
    if (denom <= 1e-6f) return p;
    const float tt = dsq / denom;
    if (tt <= 0.0f || tt > 5.0f) return p;
    p.m_X += tv.m_X * tt; p.m_Y += tv.m_Y * tt; p.m_Z += tv.m_Z * tt;
    return p;
}

struct TankLogState { Vector3 last; bool seeded = false; float moved = 0.0f; float stillSec = 0.0f; float jumps = 0.0f; };
static std::map<size_t, TankLogState> g_tankLogState;
static bool TankLogIsTank(const VehicleClassDef& d)
{
    return !d.IsFlyer() && (d.label == "hover" || d.label == "treaded" || d.label == "walker" || d.label == "commandwalker"
                            || d.label == "commandhover");
}
static void TankLogTick(float deltaSec, const std::vector<PlacedInstance>& placedRef)
{
    if (!g_tankLogDbg) return;
    static float sNextLog = -1.0f;
    if (sNextLog < 0.0f) sNextLog = g_aiClock;
    const bool doLog = (g_aiClock >= sNextLog);
    if (doLog) sNextLog = g_aiClock + 30.0f;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.isTurret || v.isRemoteTerminal || v.placedIndex >= placedRef.size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || !TankLogIsTank(dit->second)) continue;
        TankLogState& s = g_tankLogState[vi];
        const Vector3& p = placedRef[v.placedIndex].position;
        float step = 0.0f;
        if (s.seeded)
        {
            const float dx = p.m_X - s.last.m_X, dy = p.m_Y - s.last.m_Y, dz = p.m_Z - s.last.m_Z;
            step = sqrtf(dx * dx + dy * dy + dz * dz);
            if (step > 10.0f) { step = 0.0f; s.jumps += 1.0f; }
            else s.moved += step;
            if (v.pilot >= 0 && step < 0.02f) s.stillSec += deltaSec; else if (step >= 0.02f) s.stillSec = 0.0f;
        }
        s.seeded = true; s.last = p;
        if (!doLog) continue;
        int goal = -1;
        if (v.pilot >= 0 && (size_t)v.pilot < g_aiUnits.size())
        {
            const AIUnitState& dv = g_aiUnits[(size_t)v.pilot];
            goal = (dv.cachedTargetCpIndex >= 0) ? dv.cachedTargetCpIndex : dv.vehPathCp;
        }
        checkpointf("TANKLOG t=%.0f #%u \"%s\" driver %d hp %.0f pos (%.1f,%.1f,%.1f) moved %.1f m shots %u jumps %.0f goal %d%s still %.0f s",
                    g_aiClock, (unsigned)vi, v.cls.c_str(), v.pilot, v.hitPoints, p.m_X, p.m_Y, p.m_Z, s.moved,
                    g_tankLogShots.count(vi) ? g_tankLogShots[vi] : 0u, s.jumps, goal,
                    (goal >= 0 && (size_t)goal < g_commandPosts.size()) ? g_commandPosts[(size_t)goal].name.c_str() : "-",
                    s.stillSec);
    }
}

static void UpdateAIVehicle(size_t n, std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels,
    const TerrainData& terrainData, float deltaSec, const Vector3& playerPos)
{
    AIUnitState& au = g_aiUnits[n];
    PlacedInstance& pi = placedRef[au.placedIndex];
    if (au.vehicle < 0 || (size_t)au.vehicle >= g_vehicles.size()) { au.vehicle = -1; pi.inVehicle = false; return; }
    VehicleState& v = g_vehicles[(size_t)au.vehicle];
    struct DrvClock { uint64_t t0 = PerfRealUs(); int k = 0;
        ~DrvClock() { g_aiDrvUs[k] += PerfRealUs() - t0; } } drvClock;
    if (au.vehicleSeat >= 1) drvClock.k = 0; else drvClock.k = 1;
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end() || v.placedIndex >= placedRef.size()) return;
    const VehicleClassDef& d = dit->second;
    if (au.vehicleSeat >= 1)
    {
        const int g = au.vehicleSeat - 1;
        if (!v.alive || g >= MAX_GUN_SEATS || (size_t)g >= d.gunSeats.size() || v.gunner[g] != (int)n)
        { au.vehicle = -1; pi.inVehicle = false; pi.riderVisible = false; pi.riderExposed = false; return; }
        const VehicleClassDef::GunSeat& gs = d.gunSeats[(size_t)g];
        if (g_seatGunDbg && d.IsFlyer() && d.gunSeats.size() >= 2) g_seatGunGunSec += deltaSec;
        pi.position = placedRef[v.placedIndex].position;
        {
            Vector3 seatPos;
            pi.riderVisible = (gs.pilotExposed || g_seatVisOldDbg) && GunnerSeatWorld(v, d, au.vehicleSeat, uniqueModels, placedRef, seatPos);
            if (pi.riderVisible) { pi.position = seatPos; pi.rotation = GunnerSeatRotation(v, au.vehicleSeat, placedRef); }
        }
        if (v.pilot == -1 && !v.isTurret) { v.pilot = (int)n; v.gunner[g] = -1; au.vehicleSeat = 0; au.vehPath.clear(); au.vehPathCp = -1; pi.riderVisible = false; pi.riderExposed = false; return; }
        v.gunCooldown[g] = fmaxf(0.0f, v.gunCooldown[g] - deltaSec);
        au.vehFireThink -= deltaSec;
        const Vector3 eye(pi.position.m_X, pi.position.m_Y + 2.5f, pi.position.m_Z);
        auto inArc = [&](const Vector3& tp) {
            if (!gs.YawLimited()) return true;
            float rel = atan2f(-(tp.m_X - eye.m_X), -(tp.m_Z - eye.m_Z)) - v.yaw - gs.RestYawRad();
            while (rel > 3.14159265f) rel -= 6.2831853f;
            while (rel < -3.14159265f) rel += 6.2831853f;
            return fabsf(rel) <= 0.5f * (gs.yawMax - gs.yawMin) * 0.01745329f;
        };
        if (v.isTurret)
        {
            bool threat = false;
            const float sr = AiSightRange(1.0f, false), sr2 = sr * sr;
            for (size_t tj = 0; tj < g_aiUnits.size() && !threat; ++tj)
            {
                const AIUnitState& o = g_aiUnits[tj];
                if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
                const PlacedInstance& op = placedRef[o.placedIndex];
                if (op.team < 1 || !IsCombatTeam(op.team) || !IsHostile(v.team, op.team)) continue;
                const float dx = op.position.m_X - pi.position.m_X, dz = op.position.m_Z - pi.position.m_Z;
                threat = dx * dx + dz * dz < sr2;
            }
            if (!threat && g_playerTeamForScripts >= 1 && IsHostile(v.team, g_playerTeamForScripts) && (g_playerBlastPosValid || g_playerVehicle >= 0))
            {
                const float dx = playerPos.m_X - pi.position.m_X, dz = playerPos.m_Z - pi.position.m_Z;
                threat = dx * dx + dz * dz < 4.0f * sr2;
            }
            au.turretWaitSec = threat ? 0.0f : au.turretWaitSec + deltaSec;
            if (au.turretWaitSec > 10.0f)
            {
                v.gunner[g] = -1;
                au.vehicle = -1; au.vehicleSeat = 0; au.vehicleThinkSec = 10.0f;
                pi.position = au.boardFromPos;
                pi.inVehicle = false; pi.riderVisible = false; pi.riderExposed = false;
                checkpointf("TURRAI AI unit %u leaves turret \"%s\": no threat for 10 s", (unsigned)n, v.cls.c_str());
                return;
            }
        }
        if (au.vehFireThink <= 0.0f)
        {
            au.vehFireThink = 0.3f; au.vehHaveTarget = false; au.vehTargetVeh = -1;
            const bool seatRetail = !g_seatGunOldDbg && d.IsFlyer();
            const WeaponStats* sw = (gs.weapon.weaponIdx >= 0) ? &g_weaponTable[(size_t)gs.weapon.weaponIdx] : nullptr;
            float range = 60.0f;
            if (sw)
            {
                range = (sw->weaponClassLabel == "towcableweapon") ? fmaxf(1.0f, sw->maxRange) : fminf(120.0f, sw->maxRange);
                if (seatRetail) range = fmaxf(1.0f, sw->maxRange);
            }
            float bestD = range * range;
            auto seatSees = [&](const Vector3& tp, int tVeh) {
                if (!v.isTurret || g_gunLosOldDbg) return true;
                const Vector3 aimP(tp.m_X, tp.m_Y + 1.0f, tp.m_Z);
                const float ddx = aimP.m_X - eye.m_X, ddy = aimP.m_Y - eye.m_Y, ddz = aimP.m_Z - eye.m_Z;
                const float dd = sqrtf(ddx * ddx + ddy * ddy + ddz * ddz);
                if (dd < 0.5f) return true;
                float losHit = 0.0f;
                return !GunLosBlocked(eye, Vector3(ddx / dd, ddy / dd, ddz / dd), dd, tVeh, uniqueModels, placedRef,
                                      v.placedIndex, losHit);
            };
            for (size_t tj = 0; tj < g_aiUnits.size(); ++tj)
            {
                const AIUnitState& o = g_aiUnits[tj];
                if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
                const PlacedInstance& op = placedRef[o.placedIndex];
                if (op.team < 1 || !IsCombatTeam(op.team) || !IsHostile(v.team, op.team)) continue;
                if (seatRetail && sw && !(sw->aiTargetPerson || sw->aiTargetDroid)) continue;
                const float dx = op.position.m_X - eye.m_X, dz = op.position.m_Z - eye.m_Z;
                if (!(dx * dx + dz * dz < bestD) || !inArc(op.position) || !seatSees(op.position, o.vehicle)) continue;
                if (seatRetail && !SeatTargetVisible(eye, op.position, false, o.placedIndex, uniqueModels, placedRef)) continue;
                bestD = dx * dx + dz * dz;
                au.vehHaveTarget = true; au.vehTargetPos = op.position; au.vehTargetAi = (int)tj; au.vehTargetVeh = -1;
                au.vehAimPos = SeatAimLead(eye, op.position, Vector3(o.velX, 0.0f, o.velZ), sw, seatRetail);
            }
            if (seatRetail && (!sw || sw->aiTargetVehicle))
            {
                for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
                {
                    const VehicleState& tv = g_vehicles[vi];
                    if (!tv.alive || (int)vi == au.vehicle || tv.placedIndex >= placedRef.size()) continue;
                    const PlacedInstance& vp = placedRef[tv.placedIndex];
                    if (vp.team < 1 || !IsCombatTeam(vp.team) || !IsHostile(v.team, vp.team)) continue;
                    const float dx = vp.position.m_X - eye.m_X, dz = vp.position.m_Z - eye.m_Z;
                    if (!(dx * dx + dz * dz < bestD)) continue;
                    if (g_seatGunDbg && d.IsFlyer() && d.gunSeats.size() >= 2) ++g_seatGunCandVeh;
                    if (!inArc(vp.position) || !seatSees(vp.position, (int)vi)) continue;
                    if (!SeatTargetVisible(eye, vp.position, (int)vi == g_playerVehicle, tv.placedIndex, uniqueModels, placedRef)) continue;
                    bestD = dx * dx + dz * dz;
                    au.vehHaveTarget = true; au.vehTargetPos = vp.position; au.vehTargetAi = -1; au.vehTargetVeh = (int)vi;
                    au.vehAimPos = SeatAimLead(eye, vp.position,
                        (d.IsFlyer() ? tv.flyVel : Vector3(tv.driveVelX, 0.0f, tv.driveVelZ)), sw, seatRetail);
                    if (g_seatGunDbg && d.IsFlyer() && d.gunSeats.size() >= 2) ++g_seatGunAcqVeh;
                }
            }
            if (g_playerTeamForScripts >= 1 && IsHostile(v.team, g_playerTeamForScripts) && (g_playerBlastPosValid || g_playerVehicle >= 0))
            {
                const float dx = playerPos.m_X - eye.m_X, dz = playerPos.m_Z - eye.m_Z;
                if (dx * dx + dz * dz < bestD && inArc(playerPos) && seatSees(playerPos, g_playerVehicle))
                {
                    bestD = dx * dx + dz * dz;
                    au.vehHaveTarget = true; au.vehTargetPos = playerPos; au.vehTargetAi = -1; au.vehTargetVeh = -1;
                    au.vehAimPos = SeatAimLead(eye, playerPos, Vector3(0.0f, 0.0f, 0.0f), sw, seatRetail);
                }
            }
            if (g_seatGunDbg && d.IsFlyer() && d.gunSeats.size() >= 2)
            {
                ++g_seatGunThinks;
                if (au.vehHaveTarget) ++g_seatGunAcq;
            }
        }
        if (!au.vehHaveTarget) au.vehTrig.state = 0;
        if (au.vehHaveTarget)
        {
            const Vector3& tp = au.vehTargetPos;
            const Vector3& aim = au.vehAimPos;
            const float wantYaw = atan2f(-(aim.m_X - eye.m_X), -(aim.m_Z - eye.m_Z)) - v.yaw;
            float dy = wantYaw - v.gunYaw[g];
            while (dy > 3.14159265f) dy -= 6.2831853f;
            while (dy < -3.14159265f) dy += 6.2831853f;
            const float step = gs.turnRate * deltaSec;
            v.gunYaw[g] += fmaxf(-step, fminf(step, dy));
            if (au.vehHaveTarget && au.vehTargetAi < 0 && !g_aimDumbOld)
            {
                Vector3 tl(aim.m_X - eye.m_X, aim.m_Y - eye.m_Y, aim.m_Z - eye.m_Z);
                const float tll = sqrtf(Vec3Dot(tl, tl));
                if (tll > 1e-3f)
                {
                    const WeaponStats* sw = (gs.weapon.weaponIdx >= 0 && (size_t)gs.weapon.weaponIdx < g_weaponTable.size()) ? &g_weaponTable[(size_t)gs.weapon.weaponIdx] : nullptr;
                    AimDumbDown(v.dumbAim[g], v.dumbVel[g], v.dumbOn[g], Vec3Scale(tl, 1.0f / tll), deltaSec,
                                BubbleSkillF(!(g_playerTeam >= 1 && v.team == g_playerTeam)), sw && sw->weaponClassLabel == "cannon");
                }
            }
            else v.dumbOn[g] = false;
            if (gs.YawLimited())
                v.gunYaw[g] = gs.ClampYawRad(v.gunYaw[g]);
            const float hd = sqrtf((aim.m_X - eye.m_X) * (aim.m_X - eye.m_X) + (aim.m_Z - eye.m_Z) * (aim.m_Z - eye.m_Z));
            const float wantPitch = atan2f(aim.m_Y - eye.m_Y, fmaxf(0.1f, hd));
            v.gunPitch[g] = gs.ClampPitchRad(wantPitch);
            const bool pitchInLimits = !(d.IsFlyer() && !g_fireConeOldDbg)
                || fabsf(wantPitch - gs.ClampPitchRad(wantPitch)) < 1e-3f;
            const WeaponStats* tw = (gs.weapon.weaponIdx >= 0) ? &g_weaponTable[(size_t)gs.weapon.weaponIdx] : nullptr;
            if (fabsf(dy) < 0.1f && pitchInLimits && v.gunCooldown[g] <= 0.0f
                && (tw == nullptr || AiTriggerAllows(au.vehTrig, *tw, BubbleSkillF(!(g_playerTeam >= 1 && v.team == g_playerTeam)))))
            {
                const WeaponStats* gw = (gs.weapon.weaponIdx >= 0) ? &g_weaponTable[(size_t)gs.weapon.weaponIdx] : nullptr;
                float ey = 0.0f, ep = 0.0f;
                {
                    const AimBubble* tb = (au.vehTargetVeh >= 0) ? nullptr
                        : ((au.vehTargetAi < 0) ? &g_playerBubble
                        : ((size_t)au.vehTargetAi < g_aiUnits.size() ? &g_aiUnits[(size_t)au.vehTargetAi].bubble : nullptr));
                    const Vector3 aimP = au.vehAimPos;
                    const float tdx = aimP.m_X - eye.m_X, tdy = aimP.m_Y - eye.m_Y, tdz = aimP.m_Z - eye.m_Z;
                    const float td = sqrtf(tdx * tdx + tdy * tdy + tdz * tdz);
                    if (tb && td > 0.5f)
                    {
                        const Vector3 off = BubbleAimPointOffset(*tb, eye, aimP, gw ? gw->aiBubbleSizeMult : 1.0f, gw ? gw->aiBubbleDistDiv : 20.0f, gw ? gw->aiBubbleClamp : 10.0f,
                                                                 au.vehTargetAi < 0, g_playerVehicle == au.vehicle);
                        const float rx = -tdz, rz = tdx, rl = sqrtf(rx * rx + rz * rz);
                        const float lat = (rl > 1e-3f) ? (off.m_X * rx + off.m_Z * rz) / rl : 0.0f;
                        ey -= atan2f(lat, td);
                        ep += atan2f(off.m_Y, td);
                    }
                }
                Vector3 dir = GetForward(v.yaw + v.gunYaw[g] + ey, v.gunPitch[g] + ep);
                if (v.dumbOn[g] && !g_aimDumbOld)
                {
                    Vector3 tl(au.vehAimPos.m_X - eye.m_X, au.vehAimPos.m_Y - eye.m_Y, au.vehAimPos.m_Z - eye.m_Z);
                    const float tll = sqrtf(Vec3Dot(tl, tl));
                    if (tll > 1e-3f) { const Vector3 off = Vec3Sub(v.dumbAim[g], Vec3Scale(tl, 1.0f / tll)); dir = V3Norm(Vec3Add(dir, off)); ++g_aimDumbFrames; g_aimDumbOffSum += sqrtf(Vec3Dot(off, off)); }
                }
                const float lx = playerPos.m_X - eye.m_X, lz = playerPos.m_Z - eye.m_Z;
                const int slot = SeatWeaponSlot(au.vehicleSeat);
                const float aiBarrel = (gs.weapon.barrelLength > 0.01f) ? gs.weapon.barrelLength : 0.0f;
                const Vector3 muzzle(eye.m_X + dir.m_X * aiBarrel, eye.m_Y + dir.m_Y * aiBarrel, eye.m_Z + dir.m_Z * aiBarrel);
                bool losBlocked = false; float losHit = 0.0f; float losDist = 0.0f;
                if (v.isTurret || g_gunLosDbg)
                {
                    const Vector3 aimP = au.vehAimPos;
                    const float bdx = aimP.m_X - muzzle.m_X, bdy = aimP.m_Y - muzzle.m_Y, bdz = aimP.m_Z - muzzle.m_Z;
                    const float bd = sqrtf(bdx * bdx + bdy * bdy + bdz * bdz);
                    losDist = bd;
                    const int tVeh = (au.vehTargetVeh >= 0) ? au.vehTargetVeh
                        : ((au.vehTargetAi < 0) ? g_playerVehicle
                        : ((size_t)au.vehTargetAi < g_aiUnits.size() ? g_aiUnits[(size_t)au.vehTargetAi].vehicle : -1));
                    if (bd > 0.5f)
                        losBlocked = GunLosBlocked(muzzle, Vector3(bdx / bd, bdy / bd, bdz / bd), bd, tVeh,
                                                   uniqueModels, placedRef, v.placedIndex, losHit);
                }
                if (losBlocked && v.isTurret && !g_gunLosOldDbg)
                {
                    au.vehHaveTarget = false; au.vehTrig.state = 0;
                    if (g_gunLosDbg)
                    {
                        ++g_gunLos.holdFire;
                        checkpointf("GUNLOS HOLD \"%s\" isTurret=%d target %s at %.2fm blocked at %.2fm - no shot",
                                    v.cls.c_str(), (int)v.isTurret, au.vehTargetAi < 0 ? "player" : "ai", losDist, losHit);
                    }
                }
                else
                {
                    if (g_gunLosDbg)
                    {
                        if (v.isTurret) { ++g_gunLos.turretShots; if (losBlocked) ++g_gunLos.turretBlocked; }
                        else            { ++g_gunLos.vehShots;    if (losBlocked) ++g_gunLos.vehBlocked; }
                        checkpointf("GUNLOS SHOT \"%s\" isTurret=%d target %s at %.2fm %s",
                                    v.cls.c_str(), (int)v.isTurret, au.vehTargetAi < 0 ? "player" : "ai",
                                    sqrtf((tp.m_X - eye.m_X) * (tp.m_X - eye.m_X) + (tp.m_Z - eye.m_Z) * (tp.m_Z - eye.m_Z)),
                                    losBlocked ? "INTO GEOMETRY" : "clear");
                        if (((g_gunLos.turretShots + g_gunLos.vehShots) % 25u) == 0u)
                            checkpointf("GUNLOS tally: turret shots %u (%u into geometry), vehicle-seat shots %u (%u), hold-fire vetoes %u",
                                        g_gunLos.turretShots, g_gunLos.turretBlocked, g_gunLos.vehShots, g_gunLos.vehBlocked,
                                        g_gunLos.holdFire);
                    }
                    if (g_seatGunDbg && d.IsFlyer() && d.gunSeats.size() >= 2) ++g_seatGunShots;
                    FireVehicleSection((size_t)au.vehicle, gs.weapon, v.gunCooldown[g], v.gunBarrel[g], muzzle, dir, uniqueModels, placedRef, v.team, sqrtf(lx * lx + lz * lz),
                                       &v.heat[slot], &v.overheated[slot]);
                    if (g_laatCrewDbg && d.IsFlyer() && d.gunSeats.size() >= 2)
                    {
                        ++g_laatCrewShots[(v.team >= 1 && v.team <= 2) ? v.team : 0];
                        if (g_laatCrewShotLines < 24)
                        {
                            ++g_laatCrewShotLines;
                            checkpointf("LAATCREW shot \"%s\" team %d seat %d (seat %d of the class) weapon \"%s\" target %s at %.1f m%s",
                                        v.cls.c_str(), v.team, au.vehicleSeat, (int)g + 1, gs.weapon.weaponName.c_str(),
                                        au.vehTargetAi < 0 ? "player" : "ai", sqrtf((tp.m_X - eye.m_X) * (tp.m_X - eye.m_X) + (tp.m_Z - eye.m_Z) * (tp.m_Z - eye.m_Z)),
                                        gs.turretNode.empty() ? " (no TurretNodeName: fixed forward)" : "");
                        }
                    }
                }
            }
        }
        return;
    }
    if (!v.alive || v.pilot != (int)n) { au.vehicle = -1; pi.inVehicle = false; return; }
    const bool vehDisabled = v.disableTime > 0.0f && !g_vehDisableOld;
    const bool bailSeedOk = g_bailAlwaysOldDbg || ((au.ctrlSeed & 3) == 0);
    if (vehDisabled || (!v.isTurret && (!d.IsFlyer() || g_flyBailOldDbg) && bailSeedOk && d.maxHealth > 1.0f && v.hitPoints < 0.2f * d.maxHealth && g_aiClock - au.vehBailAt > 5.0f))
    {
        au.vehBailAt = g_aiClock;
        const Vector3 vb = placedRef[v.placedIndex].position;
        const Vector3 rgtB = GetRight(v.yaw);
        Vector3 outB(vb.m_X - rgtB.m_X * (d.hullRadius + 1.2f), vb.m_Y, vb.m_Z - rgtB.m_Z * (d.hullRadius + 1.2f));
        float gyB = outB.m_Y; Vector3 gnB(0.0f, 1.0f, 0.0f); uint32_t hintB = 0;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, outB.m_X, vb.m_Y + 2.0f, outB.m_Z, hintB, gyB, gnB)) outB.m_Y = gyB;
        v.pilot = -1; for (int gq = 0; gq < MAX_GUN_SEATS; ++gq) if (v.gunner[gq] == (int)n) v.gunner[gq] = -1;
        au.vehicle = -1; au.vehicleSeat = 0; au.vehicleThinkSec = 6.0f;
        pi.position = outB; pi.inVehicle = false; pi.riderVisible = false; pi.riderExposed = false;
        checkpointf("VEHNAV AI unit %u BAILS OUT of \"%s\" (%s; health %.0f, 20%% of %.0f) at (%.1f,%.1f,%.1f)",
                    (unsigned)n, v.cls.c_str(), vehDisabled ? "DisableTime" : "low health", v.hitPoints, d.maxHealth, outB.m_X, outB.m_Y, outB.m_Z);
        ++g_aidiffBail[1];
        return;
    }
    else if (!v.isTurret && (!d.IsFlyer() || g_flyBailOldDbg) && !bailSeedOk && d.maxHealth > 1.0f && v.hitPoints < 0.2f * d.maxHealth
             && g_aiClock - au.vehBailAt > 5.0f)
    {
        au.vehBailAt = g_aiClock; ++g_aidiffBail[0];
    }
    if (v.aiLanded)
    {
        v.aiLanded = false; v.aiLandReq = false; au.flyPostCp = -1;
        const Vector3 vb = placedRef[v.placedIndex].position;
        const Vector3 rgtB = GetRight(v.yaw);
        Vector3 outB(vb.m_X - rgtB.m_X * (d.hullRadius + 1.2f), vb.m_Y, vb.m_Z - rgtB.m_Z * (d.hullRadius + 1.2f));
        float gyB = outB.m_Y; Vector3 gnB(0.0f, 1.0f, 0.0f); uint32_t hintB = 0;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, outB.m_X, vb.m_Y + 2.0f, outB.m_Z, hintB, gyB, gnB)) outB.m_Y = gyB;
        if (d.IsFlyer()) { Vector3 ep; if (RetailExitPoint(v, uniqueModels, placedRef, 0, outB.m_Y, ep)) outB = ep; }
        for (int g = 0; g < MAX_GUN_SEATS; ++g)
        {
            const int gi = v.gunner[g];
            if (gi < 0 || gi == (int)n || (size_t)gi >= g_aiUnits.size()) continue;
            AIUnitState& ga = g_aiUnits[(size_t)gi];
            v.gunner[g] = -1; ga.vehicle = -1; ga.vehicleSeat = 0; ga.vehicleThinkSec = 15.0f;
            if (ga.placedIndex < placedRef.size())
            {
                PlacedInstance& gp = placedRef[ga.placedIndex];
                gp.position = Vector3(outB.m_X + rgtB.m_X * 1.5f * (float)(g + 1), outB.m_Y, outB.m_Z + rgtB.m_Z * 1.5f * (float)(g + 1));
                if (d.IsFlyer()) { Vector3 ep; if (RetailExitPoint(v, uniqueModels, placedRef, g + 1, outB.m_Y, ep)) gp.position = ep; }
                gp.inVehicle = false; gp.riderVisible = false; gp.riderExposed = false;
            }
            checkpointf("BOARDING AI unit %d (gunner) deployed from \"%s\"", gi, v.cls.c_str());
        }
        v.pilot = -1; for (int gq = 0; gq < MAX_GUN_SEATS; ++gq) if (v.gunner[gq] == (int)n) v.gunner[gq] = -1;
        au.vehicle = -1; au.vehicleSeat = 0; au.vehicleThinkSec = 15.0f;
        pi.position = outB; pi.inVehicle = false; pi.riderVisible = false; pi.riderExposed = false;
        ++g_boardExit[v.team <= 2 ? v.team : 0];
        if (BoardPosInEnemyShip(v.team, outB)) ++g_boardExitEnemy[v.team <= 2 ? v.team : 0];
        checkpointf("BOARDING AI unit %u gets out of \"%s\" at (%.1f,%.1f,%.1f)", (unsigned)n, v.cls.c_str(), outB.m_X, outB.m_Y, outB.m_Z);
        return;
    }
    const Vector3 vp = placedRef[v.placedIndex].position;
    const int team = v.team;
    const float vdx = vp.m_X - playerPos.m_X, vdz = vp.m_Z - playerPos.m_Z;
    const bool aiVehFar = g_aiVehicleLod && (int)au.vehicle != g_playerVehicle && (vdx * vdx + vdz * vdz) > 20.0f * 20.0f
                          && d.label != "walker" && d.label != "commandwalker";

    int cp = au.cachedTargetCpIndex;
    au.vehPostWhy = 0;
    const bool groundVehicle = !d.IsFlyer();
    bool vehNeedPick = cp < 0 || cp >= (int)g_commandPosts.size();
    bool vehWhyFriendly = false, vehWhyBan = false, vehWhyNoOrder = false;
    if (!vehNeedPick && groundVehicle && !g_vehPostOldDbg)
    {
        const CommandPostState& gcp0 = g_commandPosts[(size_t)cp];
        if (gcp0.team >= 1 && IsFriend(team, gcp0.team) && CpValue(gcp0.valueDef, FactionSuffixForTeam(team)) <= 0.0f)
        { vehNeedPick = true; vehWhyFriendly = true; }
        if (((uint32_t)d.aiSizeFlag & (uint32_t)gcp0.strategicBan) != 0) { vehNeedPick = true; vehWhyBan = true; }
    }
    if (groundVehicle && !g_vehPostOldDbg && au.aiGoalPick && !vehNeedPick)
    { vehNeedPick = true; vehWhyNoOrder = true; }
    if (vehNeedPick)
    {
        const int oldCp = cp;
        if (groundVehicle && !g_vehPostOldDbg)
        {
            bool vdef = false;
            cp = RetailConquestPost(team, vp, vdef, true, -1, (uint32_t)d.aiSizeFlag);
            au.aiGoalPick = false; au.forceRepick = false;
            if (cp >= 0)
            {
                au.cachedTargetCpIndex = cp; au.targetIsDefend = vdef; au.vehPostWhy = 1;
                if (g_vehPostDbg)
                    checkpointf("VPICK t=%.1f u%u #%d \"%s\" team %d: post %d \"%s\"%s%s%s -> %d \"%s\" (%s)",
                                g_aiClock, (unsigned)n, (int)au.vehicle, v.cls.c_str(), team, oldCp,
                                (oldCp >= 0 && oldCp < (int)g_commandPosts.size()) ? g_commandPosts[(size_t)oldCp].name.c_str() : "-",
                                vehWhyFriendly ? " became friendly with Value_DEF 0" : "",
                                vehWhyBan ? " banned for this class" : "",
                                vehWhyNoOrder ? " goal re-issued" : (oldCp < 0 ? " no order" : ""),
                                cp, g_commandPosts[(size_t)cp].name.c_str(), vdef ? "defend, pass 2" : "attack, sGenerateCP weighted");
            }
            else au.vehPostWhy = 3;
        }
        else
        {
            cp = -1; float bestD = 1e30f;
            for (size_t c = 0; c < g_commandPosts.size(); ++c)
            {
                if (g_commandPosts[c].team == team) continue;
                const float dx = g_commandPosts[c].position.m_X - vp.m_X, dz = g_commandPosts[c].position.m_Z - vp.m_Z;
                if (dx * dx + dz * dz < bestD) { bestD = dx * dx + dz * dz; cp = (int)c; }
            }
            au.vehPostWhy = cp >= 0 ? 2 : 3;
        }
    }

    const bool fighterPost = g_boardFighterDbg && !g_boardOldDbg && g_spaceAssaultOn && d.IsFlyer() && d.vehicleType != "transport";
    if (fighterPost && !g_commandPosts.empty())
    {
        if (au.flyPostCp < 0 || au.flyPostCp >= (int)g_commandPosts.size()) au.flyPostCp = rand() % (int)g_commandPosts.size();
        cp = au.flyPostCp;
    }
    const bool flyTour = !fighterPost && !g_flyTourOld && g_spaceAssaultOn && d.IsFlyer() && !g_commandPosts.empty() && !v.aiLandReq;
    if (flyTour)
    {
        if (au.flyPostCp < 0 || au.flyPostCp >= (int)g_commandPosts.size())
        {
            for (int tries = 0; tries < 10; ++tries)
            {
                au.flyPostCp = rand() % (int)g_commandPosts.size();
                const Vector3& pp = g_commandPosts[(size_t)au.flyPostCp].position;
                const float dx = pp.m_X - vp.m_X, dy = pp.m_Y + 20.0f - vp.m_Y, dz = pp.m_Z - vp.m_Z;
                if (dx * dx + dy * dy + dz * dz >= 10000.0f) break;
            }
        }
        cp = au.flyPostCp;
        const Vector3& pp = g_commandPosts[(size_t)cp].position;
        const float dxh = pp.m_X - vp.m_X, dyh = pp.m_Y + 20.0f - vp.m_Y, dzh = pp.m_Z - vp.m_Z;
        const float horiz = sqrtf(dxh * dxh + dzh * dzh);
        const Vector3 Fc = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
        const bool gonePast = horiz <= 10.0f && (dxh * Fc.m_X + dzh * Fc.m_Z) < 0.0f;
        const float arriveR = g_flyPostNew ? 4.0f : fmaxf(10.0f, 0.25f * fmaxf(d.forwardSpeed, 1.0f));
        const bool arrived = g_flyPostNew ? (horiz < arriveR || gonePast)
                                          : (dxh * dxh + dyh * dyh + dzh * dzh) < arriveR * arriveR;
        if (arrived) { au.flyPostCp = -1; ++g_flyTourArrivals; }
    }
    Vector3 cpGoal;
    if (cp >= 0)
    {
        const CommandPostState& g = g_commandPosts[(size_t)cp];
        cpGoal = (!g_vehHoldOldDbg && !d.IsFlyer() && g.hasCaptureRegion) ? g.captureRegionPos : g.position;
        if (!g_vehHoldOldDbg && !d.IsFlyer() && g.hasCaptureRegion && au.cpSpotFor == cp)
        {
            cpGoal.m_X = au.cpSpotX; cpGoal.m_Z = au.cpSpotZ;
        }
    }
    uint64_t drvLapT = PerfRealUs(); int drvLapK = 0;
    auto drvLap = [&](int k) { const uint64_t t = PerfRealUs(); g_aiDrvStageUs[drvLapK] += t - drvLapT; drvLapT = t; drvLapK = k; };
    if (cp >= 0 && cp != au.vehPathCp)
    {
        au.vehPathCp = cp; au.vehPathIdx = 0; au.vehPath.clear(); au.vehLegIdx = SIZE_MAX; au.vehLegCorners.clear(); au.vehLegCorner = 0;
        int vtype = 0;
        while (vtype < 4 && ((d.aiSizeFlag >> vtype) & 1u) == 0) ++vtype;
        auto usableT = [&](size_t h) { for (int k = 0; k < 8; ++k) if (g_navHubs[h].slotNext[vtype][k] >= 0) return true; return false; };
        auto nearestUsable = [&](const Vector3& at) {
            int best = -1; float bd = 1e30f;
            for (size_t h = 0; h < g_navHubs.size(); ++h)
            {
                if (!usableT(h) || (int)h == au.vehAvoidHub) continue;
                const float dx = g_navHubs[h].position.m_X - at.m_X, dz = g_navHubs[h].position.m_Z - at.m_Z;
                if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; best = (int)h; }
            }
            return best;
        };
        const int start = nearestUsable(vp);
        int goal = -1;
        if (start >= 0)
        {
            std::vector<uint8_t> seen(g_navHubs.size(), 0);
            std::vector<int> stack(1, start); seen[(size_t)start] = 1;
            float gd = 1e30f;
            const Vector3& cpp = cpGoal;
            while (!stack.empty())
            {
                const int h = stack.back(); stack.pop_back();
                const float dx = g_navHubs[(size_t)h].position.m_X - cpp.m_X, dz = g_navHubs[(size_t)h].position.m_Z - cpp.m_Z;
                if (dx * dx + dz * dz < gd) { gd = dx * dx + dz * dz; goal = h; }
                for (int k = 0; k < 8; ++k)
                {
                    const int nb = g_navHubs[(size_t)h].slotNext[vtype][k];
                    if (nb < 0 || (size_t)nb >= seen.size() || seen[(size_t)nb]) continue;
                    seen[(size_t)nb] = 1; stack.push_back(nb);
                }
            }
        }
        bool ok = false;
        if (start >= 0 && goal >= 0)
        {
            int cand[3] = { -1, -1, -1 }; float cd[3] = { 1e30f, 1e30f, 1e30f };
            for (size_t h = 0; h < g_navHubs.size(); ++h)
            {
                if (!usableT(h) || (int)h == au.vehAvoidHub) continue;
                const float dx = g_navHubs[h].position.m_X - vp.m_X, dz = g_navHubs[h].position.m_Z - vp.m_Z, dd = dx * dx + dz * dz;
                for (int k = 0; k < 3; ++k) if (dd < cd[k]) { for (int j = 2; j > k; --j) { cd[j] = cd[j - 1]; cand[j] = cand[j - 1]; } cd[k] = dd; cand[k] = (int)h; break; }
            }
            float best = 3.4e38f; std::vector<uint16_t> path;
            for (int k = 0; k < 3; ++k)
            {
                if (cand[k] < 0) continue;
                ++g_routeWalks;
                if (!RouteWalk(cand[k], goal, path, vtype)) continue;
                const float c = sqrtf(cd[k]) + RnRouteLen(path);
                if (c < best) { best = c; au.vehPath = path; ok = true; }
            }
        }
        const bool table = ok;
        if (!ok) { ++g_routeFallbacks; ok = NavFindPath(start, goal, au.vehPath, d.aiSizeFlag); }
        checkpointf("M438 AI unit %u driving \"%s\" to %s: %s (%u hubs, size flag %u, type %d %s)", (unsigned)n, v.cls.c_str(),
            g_commandPosts[(size_t)cp].name.c_str(), ok ? "route" : "NO ROUTE - straight at it", (unsigned)au.vehPath.size(), (unsigned)d.aiSizeFlag,
            vtype, table ? "route table" : "A* fallback");
        if (AITraceUnit(n) && ok)
        {
            char hb[512]; int hl = 0; hb[0] = 0;
            for (size_t hi2 = 0; hi2 < au.vehPath.size() && hl < 470; ++hi2)
            {
                const NavHub& nh = g_navHubs[(size_t)au.vehPath[hi2]];
                hl += snprintf(hb + hl, sizeof(hb) - (size_t)hl, " [%u (%.1f,%.1f,%.1f)]", (unsigned)au.vehPath[hi2], nh.position.m_X, nh.position.m_Y, nh.position.m_Z);
            }
            checkpointf("UTAPAUVEH route u%u goal (%.1f,%.1f,%.1f):%s", (unsigned)n, cpGoal.m_X, cpGoal.m_Y, cpGoal.m_Z, hb);
        }
        if (!ok) au.vehPath.clear();
    }

    drvLap(1);
    float throttle = 0.0f, turn = 0.0f, strafe = 0.0f;
    bool vehDriveNow = false;
    v.aiFlyRetail = false; au.vehFlyPitch = 0.0f;
    const bool flyTakeoffRun = d.IsFlyer() && v.aiTakeoffRun && !g_flyerNavOldDbg;
    v.aiHolding = false;
    if (cp >= 0)
    {
        const Vector3& cpPos = cpGoal;
        const float cdx = cpPos.m_X - vp.m_X, cdz = cpPos.m_Z - vp.m_Z;
        const float cpDist = sqrtf(cdx * cdx + cdz * cdz);
        Vector3 wp = cpPos;
        auto clearTo = [&](const Vector3& to) {
            const float lx = to.m_X - vp.m_X, lz = to.m_Z - vp.m_Z;
            const float ll = sqrtf(lx * lx + lz * lz);
            if (ll < 0.5f) return true;
            const Vector3 dir(lx / ll, 0.0f, lz / ll);
            const Vector3 side(-dir.m_Z * d.hullRadius * 0.7f, 0.0f, dir.m_X * d.hullRadius * 0.7f);
            for (int k = -1; k <= 1; ++k)
            {
                const Vector3 o(vp.m_X + side.m_X * k, vp.m_Y + 1.5f, vp.m_Z + side.m_Z * k);
                float hd; Vector3 hp2;
                if (FireRayHitTest(o, dir, ll, uniqueModels, placedRef, hd, hp2, v.placedIndex)) return false;
            }
            return true;
        };
        const bool flyFreeFly = d.IsFlyer() && !g_aiEvadeOldDbg && v.aiFreeFlyT > 0.0f && !flyTakeoffRun;
        if (d.IsFlyer() && !flyTakeoffRun && !flyFreeFly)
        {
            au.vehPullSec -= deltaSec;
            if (au.vehPullSec <= 0.0f && au.vehPathIdx + 1 < au.vehPath.size())
            {
                au.vehPullSec = aiVehFar ? 1.0f : 0.5f;
                if (clearTo(g_navHubs[au.vehPath[au.vehPathIdx + 1]].position)) { ++au.vehPathIdx; au.vehStallsHere = 0; }
            }
            while (au.vehPathIdx < au.vehPath.size())
            {
                const Vector3& hp = g_navHubs[au.vehPath[au.vehPathIdx]].position;
                const float hx = hp.m_X - vp.m_X, hz = hp.m_Z - vp.m_Z;
                if (hx * hx + hz * hz < 8.0f * 8.0f) { ++au.vehPathIdx; au.vehStallsHere = 0; continue; }
                wp = hp; break;
            }
        }
        if (flyFreeFly) wp = cpPos;
        if (d.IsFlyer() && !flyTakeoffRun && !flyFreeFly && !g_flyNoHubOld)
            wp = (flyTour && cp == au.flyPostCp) ? Vector3(cpPos.m_X, cpPos.m_Y + 20.0f, cpPos.m_Z) : cpPos;
        if (flyTakeoffRun) wp = v.aiTakeoffRunTo;
        const bool isWalker = (d.label == "walker" || d.label == "commandwalker");
        auto syncLeg = [&]() {
            if (au.vehLegIdx == au.vehPathIdx) return;
            au.vehLegFrom = (au.vehLegIdx == SIZE_MAX || au.vehPathIdx == 0) ? vp : g_navHubs[au.vehPath[au.vehPathIdx - 1]].position;
            au.vehLegIdx = au.vehPathIdx;
        };
        const bool hoverKind = (d.label == "hover" || d.label == "treaded" || d.label == "commandhover");
        const bool vehLegOn = !g_vehLegOldDbg && (isWalker || (hoverKind && g_hoverLegDbg)) && !v.isRemoteTerminal;
        const float vehLegR = vehLegOn ? VehAiCollisionRadius(d) : 0.0f;
        while (!d.IsFlyer() && au.vehPathIdx < au.vehPath.size())
        {
            const bool newLeg = au.vehLegIdx != au.vehPathIdx;
            syncLeg();
            const Vector3& hp = g_navHubs[au.vehPath[au.vehPathIdx]].position;
            const bool last = au.vehPathIdx + 1 == au.vehPath.size();
            if (vehLegOn)
            {
                if (newLeg)
                {
                    au.vehLegCorner = 0; au.vehLegAheadT = 0.25f;
                    if (!PlanVehicleLeg(d.aiSizeFlag, (int)au.vehicle, vehLegR, vp, hp, au.vehLegCorners))
                        au.vehLegCorners.clear();
                    else
                        SmoothLegCorners(au.vehLegCorners, vp.m_X, vp.m_Z, hp.m_X, hp.m_Z, vehLegR,
                                         true, d.aiSizeFlag, (int)au.vehicle);
                    if (hoverKind) { ++g_hvLegs; if (g_vlLastFail) ++g_hvFails; else if (!au.vehLegCorners.empty()) ++g_hvCornered; }
                    au.vehLegFrom = vp;
                    if (AITraceUnit(n)) checkpointf("PATHFIND leg u%u t=%.1f from (%.1f,%.1f) to hub %u/%u (%.1f,%.1f) r %.2f flag %u: %u corner(s)%s first (%.1f,%.1f)", (unsigned)n, g_aiClock, vp.m_X, vp.m_Z,
                        (unsigned)au.vehPathIdx, (unsigned)au.vehPath.size(), hp.m_X, hp.m_Z, vehLegR, (unsigned)d.aiSizeFlag, (unsigned)(au.vehLegCorners.size() / 2), "",
                        au.vehLegCorners.size() >= 2 ? au.vehLegCorners[0] : 0.0f, au.vehLegCorners.size() >= 2 ? au.vehLegCorners[1] : 0.0f);
                }
                while (au.vehLegCorner * 2 + 1 < au.vehLegCorners.size())
                {
                    const float cx = au.vehLegCorners[au.vehLegCorner * 2], cz = au.vehLegCorners[au.vehLegCorner * 2 + 1];
                    const float qx = cx - vp.m_X, qz = cz - vp.m_Z;
                    const float sx = cx - au.vehLegFrom.m_X, sz = cz - au.vehLegFrom.m_Z;
                    const float cr = isWalker ? 1.0f : fmaxf(1.0f, d.forwardSpeed * 0.5f);
                    const bool cPassed = (sx * sx + sz * sz) < 0.0001f || (-qx * sx - qz * sz) > 0.0f;
                    if (qx * qx + qz * qz > cr * cr && !cPassed) break;
                    au.vehLegFrom = Vector3(cx, vp.m_Y, cz); ++au.vehLegCorner; au.vehStallsHere = 0;
                }
                if (au.vehLegCorner * 2 + 1 < au.vehLegCorners.size())
                {
                    const Vector3 cp2(au.vehLegCorners[au.vehLegCorner * 2], hp.m_Y, au.vehLegCorners[au.vehLegCorner * 2 + 1]);
                    wp = cp2;
                    const float lx = cp2.m_X - au.vehLegFrom.m_X, lz = cp2.m_Z - au.vehLegFrom.m_Z, ll = sqrtf(lx * lx + lz * lz);
                    if (ll > 0.01f)
                    {
                        const float ux = lx / ll, uz = lz / ll;
                        const float ahead = (isWalker ? 20.0f : sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ)) + 0.2f;
                        const float L = ux * (vp.m_X - au.vehLegFrom.m_X) + uz * (vp.m_Z - au.vehLegFrom.m_Z) + ahead;
                        if (L < ll) wp = Vector3(au.vehLegFrom.m_X + ux * L, hp.m_Y, au.vehLegFrom.m_Z + uz * L);
                    }
                    au.vehLegAheadT -= deltaSec;
                    if (au.vehLegAheadT <= 0.0f)
                    {
                        au.vehLegAheadT = 0.25f;
                        if (VehicleBarrierAhead(d.aiSizeFlag, (int)au.vehicle, vehLegR, vp, cp2)) { ++g_vlBlockedAhead; if (hoverKind) ++g_hvBlocked; au.vehLegIdx = SIZE_MAX; continue; }
                    }
                    break;
                }
            }
            const float r = vehLegOn ? (isWalker ? (last ? 4.0f : 1.0f) : fmaxf(1.0f, d.forwardSpeed * 0.5f))
                                     : (last ? (isWalker ? 4.0f : fmaxf(0.5f, d.hullRadius * 0.5f)) : 1.0f);
            const float hx = hp.m_X - vp.m_X, hz = hp.m_Z - vp.m_Z;
            const float lx = hp.m_X - au.vehLegFrom.m_X, lz = hp.m_Z - au.vehLegFrom.m_Z;
            const bool passed = !last && (lx * lx + lz * lz) > 0.01f && (-hx * lx - hz * lz) > 0.0f;
            if (hx * hx + hz * hz < r * r || passed) { ++au.vehPathIdx; au.vehStallsHere = 0; continue; }
            wp = hp;
            if (vehLegOn)
            {
                au.vehLegAheadT -= deltaSec;
                if (au.vehLegAheadT <= 0.0f)
                {
                    au.vehLegAheadT = 0.25f;
                    if (VehicleBarrierAhead(d.aiSizeFlag, (int)au.vehicle, vehLegR, vp, hp)
                        && PlanVehicleLeg(d.aiSizeFlag, (int)au.vehicle, vehLegR, vp, hp, au.vehLegCorners) && !au.vehLegCorners.empty())
                    {
                        SmoothLegCorners(au.vehLegCorners, vp.m_X, vp.m_Z, hp.m_X, hp.m_Z, vehLegR, true, d.aiSizeFlag, (int)au.vehicle);
                        ++g_vlBlockedAhead; if (hoverKind) ++g_hvBlocked; au.vehLegCorner = 0; au.vehLegFrom = vp; continue;
                    }
                }
            }
            {
                const float ll = sqrtf(lx * lx + lz * lz);
                if (ll > 0.01f)
                {
                    const float ux = lx / ll, uz = lz / ll;
                    const float ahead = (isWalker ? 20.0f : d.IsFlyer() ? v.flySpeed : sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ)) + 0.2f;
                    const float L = ux * (vp.m_X - au.vehLegFrom.m_X) + uz * (vp.m_Z - au.vehLegFrom.m_Z) + ahead;
                    if (L < ll) wp = Vector3(au.vehLegFrom.m_X + ux * L, hp.m_Y, au.vehLegFrom.m_Z + uz * L);
                }
            }
            break;
        }
        const CommandPostState& gcp = g_commandPosts[(size_t)cp];
        const float regionR = gcp.hasCaptureRegion ? fmaxf(gcp.captureRegionSize.m_X, gcp.captureRegionSize.m_Z) : 10.0f;
        const float holdDist = fmaxf(25.0f, regionR + d.hullRadius + 5.0f);
        const bool nearPostRetail = !g_vehHoldOldDbg && !d.IsFlyer()
            && ((gcp.hasCaptureRegion && PointInRegion(gcp.captureRegionPos, gcp.captureRegionRot,
                                                       gcp.captureRegionSize, gcp.captureRegionType, vp))
                || [&] { const float mx = isWalker ? d.WalkDriveSpeed() : fmaxf(d.forwardSpeed, d.walkMaxSpeed);
                         const float r = 0.5f * fmaxf(mx, 0.1f);
                         return (cpPos.m_X - vp.m_X) * (cpPos.m_X - vp.m_X) + (cpPos.m_Z - vp.m_Z) * (cpPos.m_Z - vp.m_Z) < r * r; }());
        const bool latchArrived = au.vehHoldCp == cp && cpDist < holdDist + 25.0f && (g_vehHoldOldDbg || d.IsFlyer());
        const bool vehArrived = nearPostRetail || latchArrived;
        const bool driveNow = (g_vehHoldOldDbg || d.IsFlyer()) ? (cpDist > holdDist) : !vehArrived;
        vehDriveNow = driveNow;
        if (groundVehicle && !g_vehPostOldDbg && !vehArrived && au.vehPathIdx >= au.vehPath.size() && !g_navHubs.empty())
        {
            au.vehNavChkSec -= deltaSec;
            if (au.vehNavChkSec <= 0.0f)
            {
                au.vehNavChkSec = 0.5f;
                const float ndx = cpGoal.m_X - vp.m_X, ndz = cpGoal.m_Z - vp.m_Z;
                const float ndl = sqrtf(ndx * ndx + ndz * ndz);
                if (ndl > 1.0f)
                {
                    std::vector<float> scratch;
                    if (!PlanVehicleLeg(d.aiSizeFlag, (int)au.vehicle, VehAiCollisionRadius(d), vp, cpGoal, scratch))
                    {
                        au.cachedTargetCpIndex = -1;
                        au.aiGoalPick = true;
                        au.forceRepick = false;
                        if (g_vehPostDbg)
                            checkpointf("VPOST t=%.1f u%u #%d \"%s\": navigator BLOCKED %.1f m short of post %d \"%s\" - order done, asking for a new post",
                                        g_aiClock, (unsigned)n, (int)au.vehicle, v.cls.c_str(), ndl, cp, g_commandPosts[(size_t)cp].name.c_str());
                    }
                }
            }
        }
        bool flyNoPursue = false;
        bool flyDirect = false;
        if (d.IsFlyer() && !g_speedAiNoAttackDbg && au.vehHaveTarget && !flyTakeoffRun && !v.aiLandReq)
        {
            if (au.vehTargetIsBuilding && !g_flyStrafeOldDbg) wp = FlyerStrafeGoal(au, vp, d, au.vehTargetPos);
            else if (au.vehTargetIsVehicle || g_spaceAssaultOn)
            {
                bool pursue = true;
                if (au.vehTargetIsVehicle && g_dogfightNewDbg)
                {
                    const Vector3 to = Vec3Sub(au.vehTargetPos, vp);
                    const float d2 = Vec3Dot(to, to);
                    const Vector3 F = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
                    const float fl = sqrtf(Vec3Dot(F, F)), tl = sqrtf(d2);
                    const float cosOff = (fl > 1e-4f && tl > 1e-4f) ? Vec3Dot(Vec3Scale(F, 1.0f / fl), Vec3Scale(to, 1.0f / tl)) : 1.0f;
                    pursue = (d2 < 200.0f * 200.0f) && ((d2 < 40.0f * 40.0f) || cosOff < 0.9659258f);
                }
                if (pursue && g_spaceAssaultOn)
                {
                    if (!au.vehTargetIsVehicle) { if (!g_flyFootOldDbg) { pursue = false; ++g_flyAiFootSteerSkips; } }
                    else if (g_flyChaseOffDbg) pursue = false;
                    if (pursue && !g_flyHangarOldDbg)
                        for (const LandingRegionInfo& lr : g_landingRegions)
                            if (RegionIntersectionFactor(lr, au.vehTargetPos, 1.0f) > 0.0f) { pursue = false; ++g_flyAiHangarSteerSkips; break; }
                    if (!pursue) flyNoPursue = true;
                }
                if (pursue)
                {
                    if (g_flyDirectOldDbg || !g_spaceAssaultOn)
                    {
                        wp = au.vehTargetPos;
                    }
                    else
                    {
                        const Vector3 Fp = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
                        const float maxSp = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : 30.0f;
                        const Vector3 to = Vec3Sub(au.vehTargetPos, vp);
                        if (Vec3Dot(to, to) > (2.0f * maxSp) * (2.0f * maxSp))
                        {
                            Vector3 tv(0.0f, 0.0f, 0.0f);
                            if (au.vehTargetIsVehicle && au.vehTargetVeh >= 0 && (size_t)au.vehTargetVeh < g_vehicles.size())
                            {
                                const VehicleState& th = g_vehicles[(size_t)au.vehTargetVeh];
                                tv = th.flying ? th.flyVel : Vector3(th.driveVelX, th.liftVelY, th.driveVelZ);
                            }
                            wp = Vec3Add(au.vehTargetPos, tv);
                            if (wp.m_Y > g_maxFlyHeight) wp.m_Y = g_maxFlyHeight;
                        }
                        else
                        {
                            wp = Vec3Add(vp, Vec3Scale(Fp, 5.0f * maxSp));
                            const float midY = (g_minFlyHeight + g_maxFlyHeight) * 0.5f;
                            if (wp.m_Y > midY) wp.m_Y = midY;
                        }
                        flyDirect = true;
                    }
                }
            }
        }
        if (d.IsFlyer() && v.aiLandReq) wp = v.aiLandSpot;
        const bool boardDock = d.vehicleType == "transport" || !g_boardFightOldDbg;
        if (g_spaceAssaultOn && d.IsFlyer() && !flyTakeoffRun && boardDock && !g_boardOldDbg && !v.aiLandReq
            && cp >= 0 && cp < (int)g_commandPosts.size() && g_commandPosts[(size_t)cp].team != team)
        {
            const float kHintReach = 80.0f;
            bool docked = false;
            if (g_padLandOldDbg)
            {
                for (size_t bi = 0; bi < g_vehicleSpawns.size(); ++bi)
                {
                    const VehicleSpawnState& bsp = g_vehicleSpawns[bi];
                    if (bsp.cp != cp) continue;
                    const Vector3 land = BoardPadLandPos(bsp, d);
                    if (land.m_Y > vp.m_Y + 0.01f) continue;
                    const float bdx = land.m_X - vp.m_X, bdy = land.m_Y - vp.m_Y, bdz = land.m_Z - vp.m_Z;
                    if (bdx * bdx + bdy * bdy + bdz * bdz > kHintReach * kHintReach) continue;
                    const Vector3 fw = QuatRotateVector(bsp.rotation, Vector3(0.0f, 0.0f, 1.0f));
                    const float fl2 = sqrtf(fw.m_X * fw.m_X + fw.m_Z * fw.m_Z);
                    const float bMax = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : d.minSpeed;
                    const Vector3 back(fl2 > 1e-4f ? fw.m_X / fl2 : 0.0f, -0.2f, fl2 > 1e-4f ? fw.m_Z / fl2 : 0.0f);
                    v.aiLandReq = true; v.aiLandPad = (int)bi; v.aiLandSpot = land;
                    v.aiLandApproach = Vec3Sub(land, Vec3Scale(back, 2.0f * bMax));
                    docked = true;
                    ++g_boardLand[team <= 2 ? team : 0];
                    if (BoardPosInEnemyShip(team, land)) ++g_boardLandEnemy[team <= 2 ? team : 0];
                    checkpointf("BOARDING AI unit %u lands \"%s\" at the enemy post %d (pad \"%s\", %.0f m off, land (%.1f,%.1f,%.1f), approach (%.1f,%.1f,%.1f))",
                                (unsigned)n, v.cls.c_str(), cp, bsp.name.c_str(), sqrtf(bdx * bdx + bdz * bdz),
                                land.m_X, land.m_Y, land.m_Z, v.aiLandApproach.m_X, v.aiLandApproach.m_Y, v.aiLandApproach.m_Z);
                    break;
                }
            }
            else
            {
                for (int hi : g_landHintIdx)
                {
                    const HintNodeData& hn = g_hintNodes[(size_t)hi];
                    int hcp = -1; float hbest = 1e30f;
                    for (size_t c = 0; c < g_commandPosts.size(); ++c)
                    {
                        const Vector3 dp = Vec3Sub(g_commandPosts[c].position, hn.position);
                        const float dd = Vec3Dot(dp, dp);
                        if (dd < hbest) { hbest = dd; hcp = (int)c; }
                    }
                    if (hcp < 0 || g_commandPosts[(size_t)hcp].team == team) continue;
                    if (hn.position.m_Y > vp.m_Y + 0.01f) continue;
                    const Vector3 dh = Vec3Sub(hn.position, vp);
                    if (Vec3Dot(dh, dh) > kHintReach * kHintReach) continue;
                    const Vector3 hintZ = Vec3Scale(hn.forward, -1.0f);
                    const float minSp = d.minSpeed > 0.0f ? d.minSpeed : 1.0f;
                    const float offY = d.landingTime * 0.5f * d.landingSpeed + d.landedHeight;
                    const float offZ = d.landingTime * -0.5f * minSp;
                    const Vector3 land(hn.position.m_X + hintZ.m_X * offZ, hn.position.m_Y + offY,
                                       hn.position.m_Z + hintZ.m_Z * offZ);
                    const float bMax = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : d.minSpeed;
                    const Vector3 back(hintZ.m_X, -0.2f, hintZ.m_Z);
                    v.aiLandReq = true; v.aiLandPad = hi; v.aiLandSpot = land;
                    v.aiLandApproach = Vec3Sub(land, Vec3Scale(back, 2.0f * bMax));
                    docked = true;
                    ++g_boardLand[team <= 2 ? team : 0];
                    if (BoardPosInEnemyShip(team, land)) ++g_boardLandEnemy[team <= 2 ? team : 0];
                    checkpointf("BOARDING AI unit %u lands \"%s\" at the LAND hint %d (post %d, %.0f m off, land (%.1f,%.1f,%.1f), approach (%.1f,%.1f,%.1f))",
                                (unsigned)n, v.cls.c_str(), hi, hcp, sqrtf(dh.m_X * dh.m_X + dh.m_Z * dh.m_Z),
                                land.m_X, land.m_Y, land.m_Z, v.aiLandApproach.m_X, v.aiLandApproach.m_Y, v.aiLandApproach.m_Z);
                    break;
                }
            }
            if (!docked) ++g_boardNoPad;
        }
        if (!flyTakeoffRun && !v.aiLandReq && vehArrived) { v.aiHolding = true; }
        else if (driveNow || v.aiLandReq)
        {
            if (!d.IsFlyer() && !flyTakeoffRun && !v.isRemoteTerminal && !vehLegOn)
            {
                const float maxSp = isWalker ? d.WalkDriveSpeed() : fmaxf(d.forwardSpeed, d.walkMaxSpeed);
                wp = VehSlideDestination(au, d, (int)au.vehicle, vp, wp, maxSp);
            }
            else if (d.IsFlyer())
            {
                const Vector3 F = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
                const float maxSp = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : 30.0f;
                const Vector3 fwdXZ(F.m_X, 0.0f, F.m_Z);
                wp = FlyerSlideDestination(v, vp, wp, fwdXZ, maxSp, d.hullRadius, deltaSec, flyTakeoffRun, uniqueModels, placedRef);
                FlySlideReport(deltaSec);
            }
            const float want = atan2f(-(wp.m_X - vp.m_X), -(wp.m_Z - vp.m_Z));
            float diff = want - v.yaw;
            while (diff > 3.14159265f) diff -= 6.2831853f;
            while (diff < -3.14159265f) diff += 6.2831853f;
            if (d.label == "hover" || d.label == "commandhover")
            {
                float e = diff;
                float eFold = e;
                if (eFold > 1.5708f) eFold -= 3.14159265f;
                if (eFold < -1.5708f) eFold += 3.14159265f;
                const float FS = d.forwardSpeed, SS = d.strafeSpeed;
                float thr, str;
                if (FS > 0.05f && SS > 0.05f && fabsf(e) <= atan2f(SS, FS))
                { thr = 1.0f; str = -tanf(e) * FS / SS; }
                else if (FS > 0.05f && SS > 0.05f)
                { str = (e > 0.0f) ? -1.0f : 1.0f; thr = (SS / FS) / fmaxf(0.05f, fabsf(tanf(eFold))); }
                else { thr = cosf(e); str = 0.0f; }
                const float turnRate = fmaxf(1.0f, fminf(3.0f, d.turnRate));
                float u = sinf(e) * (4.5f - turnRate);
                u = fmaxf(-1.0f, fminf(1.0f, u));
                turn = u * fabsf(u);
                throttle = fmaxf(0.0f, fminf(1.0f, thr));
                strafe = fmaxf(-1.0f, fminf(1.0f, str));
            }
            else if (d.IsFlyer() && (g_flyAiRetail || g_spaceAssaultOn))
            {
                const float kMaxS = d.walkMaxSpeed > 0.1f ? d.walkMaxSpeed : 30.0f;
                const Vector3 F = (v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f));
                const float L = fmaxf(1.0f, v.flySpeed * 1.5f);
                const float fyaw = atan2f(-F.m_X, -F.m_Z);
                float top = -3.4e38f; uint32_t th = 0; Vector3 tn;
                bool anyTerrain = false;
                const float sa[5] = { 0.0f, 0.7853982f, -0.7853982f, 1.5707964f, -1.5707964f }, sl[5] = { 1.0f, 0.7f, 0.7f, 0.5f, 0.5f };
                for (int k = 0; k < 5; ++k)
                {
                    const Vector3 dir = GetForward(fyaw + sa[k], 0.0f);
                    float ty = g_minFlyHeight;
                    if (GetTerrainHeightAt(terrainData, vp.m_X + dir.m_X * L * sl[k], vp.m_Z + dir.m_Z * L * sl[k], ty, tn, th)) { anyTerrain = true; ty = fmaxf(ty, g_minFlyHeight); }
                    top = fmaxf(top, ty);
                }
                { float gy; if (GetTerrainHeightAt(terrainData, wp.m_X, wp.m_Z, gy, tn, th)) { anyTerrain = true; top = fmaxf(top, gy); } }
                const float gdx = wp.m_X - vp.m_X, gdz = wp.m_Z - vp.m_Z, gxz = sqrtf(gdx * gdx + gdz * gdz);
                Vector3 goal(wp.m_X, fmaxf(wp.m_Y, vp.m_Y + gxz * ((top + 25.0f) - vp.m_Y) / L), wp.m_Z);
                if (!anyTerrain)
                    goal.m_Y = (g_flyPostNew || v.aiLandReq || (g_spaceAssaultOn && au.vehHaveTarget && !flyNoPursue)) ? wp.m_Y : vp.m_Y;
                float raiseScale = 1.0f;
                if (!g_flyRaiseOld && !flyTakeoffRun && !v.aiLandReq && v.flyState == 2)
                {
                    Vector3 cc; float cr = 0.0f;
                    VehicleExitSphere(v, placedRef, uniqueModels, cc, cr);
                    if (cr <= 0.0f) cr = d.hullRadius;
                    const Vector3 st(vp.m_X, vp.m_Y - cr * 1.5f, vp.m_Z);
                    float hd = L; Vector3 hp; size_t hi = SIZE_MAX;
                    ++g_flyRaiseRays;
                    if (FireRayHitTest(st, F, L, uniqueModels, placedRef, hd, hp, v.placedIndex,
                                        true, &hi, false, false, false,  true)
                        && hi < placedRef.size() && !placedRef[hi].isSoldier)
                    {
                        const PlacedInstance& hpi = placedRef[hi];
                        float hTop = hp.m_Y;
                        if (hpi.modelIndex < uniqueModels.size() && uniqueModels[hpi.modelIndex].boundRadius > 0.0f)
                        {
                            const ModelData& hm = uniqueModels[hpi.modelIndex];
                            hTop = hpi.position.m_Y + QuatRotateVector(hpi.rotation, hm.boundCenter).m_Y + hm.boundRadius;
                        }
                        const float frac = fmaxf(hd / L, 1e-3f);
                        if (hTop - vp.m_Y > 0.0f) hTop = (hTop - vp.m_Y) / frac + vp.m_Y;
                        const float fY = vp.m_Y + gxz * ((fmaxf(top, hTop) + 25.0f) - vp.m_Y) / L;
                        if (fY > goal.m_Y) goal.m_Y = fY;
                        raiseScale = fminf(1.0f, 20.0f / kMaxS);
                        ++g_flyRaiseHits;
                        if (g_flyHullDbg && g_flyRouteTrace == (int)au.vehicle)
                            checkpointf("FLYROUTE raise t=%.2f #%d \"%s\": nose ray %.1f of %.1f m hit \"%s\" (sphere top %.1f), hull y %.1f, goal %.0f m off -> goal y %.1f, speed scale %.2f",
                                        MissionClockSec(), (int)au.vehicle, v.cls.c_str(), hd, L,
                                        hpi.modelIndex < uniqueModels.size() ? uniqueModels[hpi.modelIndex].debugName.c_str() : "?",
                                        hTop, vp.m_Y, gxz, fminf(goal.m_Y, g_maxFlyHeight), raiseScale);
                    }
                }
                goal.m_Y = fminf(goal.m_Y, g_maxFlyHeight);
                if (g_flyHullDbg && g_flyRouteTrace == (int)au.vehicle)
                    checkpointf("FLYROUTE trace t=%.2f #%d pos (%.1f,%.1f,%.1f) spd %.1f vel (%.1f,%.1f,%.1f) nose (%.2f,%.2f,%.2f) | wp (%.1f,%.1f,%.1f) goal y %.1f raise %.2f | tgt %d pursue %d direct %d slide %d cp %d cpDist %.0f",
                                MissionClockSec(), (int)au.vehicle, vp.m_X, vp.m_Y, vp.m_Z, v.flySpeed, v.flyVel.m_X, v.flyVel.m_Y, v.flyVel.m_Z,
                                F.m_X, F.m_Y, F.m_Z, wp.m_X, wp.m_Y, wp.m_Z, goal.m_Y, raiseScale,
                                au.vehHaveTarget ? 1 : 0, flyNoPursue ? 0 : 1, flyDirect ? 1 : 0, v.flySlide ? 1 : 0, cp, cpDist);
                if (flyTakeoffRun) goal = v.aiTakeoffRunTo;
                Vector3 gd = Vec3Sub(goal, vp); const float gl = sqrtf(Vec3Dot(gd, gd));
                if (gl > 1e-3f) gd = Vec3Scale(gd, 1.0f / gl);
                const float c3 = Vec3Dot(gd, F);
                float sp = raiseScale * (fmaxf(c3, 0.9f) - 0.9f) * 10.0f;
                const float dk = ((fminf(fmaxf(gl, kMaxS), 3.0f * kMaxS) - kMaxS) / (2.0f * kMaxS)) * 0.7f + 0.3f;
                const float cf = fmaxf(c3, 0.5f);
                sp *= dk + (1.0f - dk) * (cf + cf - 1.0f);
                if (sp < raiseScale) sp = fmaxf(sp, fminf(1.0f, 20.0f / kMaxS));
                sp = fmaxf(sp, fminf(1.0f, 5.0f / kMaxS));
                if (flyDirect) sp = fmaxf(sp, 0.5f);
                const float cflat = cosf(diff);
                throttle = (2.0f * sp - 1.0f) * fmaxf(0.0f, fminf(1.0f, cflat));
                float t = sinf(diff);
                if (cflat < 0.0f) t = (t < 0.0f) ? -1.0f : 1.0f;
                float u = fmaxf(-1.0f, fminf(1.0f, t * (4.5f - fmaxf(1.0f, fminf(3.0f, d.turnRate)))));
                turn = u * fabsf(u);
                {
                    const Vector3 up(0.0f, 1.0f, 0.0f);
                    Vector3 R = Vec3Cross(up, F); const float rl = sqrtf(Vec3Dot(R, R));
                    if (rl > 1e-4f) R = Vec3Scale(R, 1.0f / rl);
                    const Vector3 U2 = Vec3Cross(F, R);
                    float w = Vec3Dot(gd, U2) * (5.0f - fmaxf(1.0f, fminf(3.0f, d.pitchRate)));
                    w = fmaxf(-1.0f, fminf(1.0f, w));
                    if (Vec3Dot(U2, up) < 0.0f) w = -w;
                    au.vehFlyPitch = w * fabsf(w);
                }
                if (v.flyState != 2) throttle = 1.0f;
                if (g_arcTakeoffDbg && v.pilot >= 0)
                {
                    if (v.flyState == 0) s_arcTakeoff.erase((size_t)au.vehicle);
                    else
                    {
                        ArcTakeoffRec& r = s_arcTakeoff[(size_t)au.vehicle];
                        if (!r.live || r.pilot != v.pilot)
                        {
                            r = ArcTakeoffRec(); r.live = true; r.pilot = v.pilot; r.id = ++g_arcTakeoffN;
                            r.from = vp;
                            const Vector3 nf = V3Norm(Vector3(F.m_X, 0.0f, F.m_Z));
                            r.left = V3Norm(Vec3Cross(Vector3(0.0f, 1.0f, 0.0f), nf));
                            checkpointf("ARCTAKEOFF #%u t=%.2f \"%s\" LIFT-OFF at (%.1f,%.1f,%.1f) nose (%.3f,%.3f,%.3f) left (%.3f,%.3f,%.3f) state %d run %d runTo (%.1f,%.1f,%.1f) (T1d UnitFlyAgent state 2)",
                                        r.id, MissionClockSec(), v.cls.c_str(), vp.m_X, vp.m_Y, vp.m_Z, nf.m_X, nf.m_Y, nf.m_Z,
                                        r.left.m_X, r.left.m_Y, r.left.m_Z, v.flyState, v.aiTakeoffRun ? 1 : 0,
                                        v.aiTakeoffRunTo.m_X, v.aiTakeoffRunTo.m_Y, v.aiTakeoffRunTo.m_Z);
                        }
                        r.t += deltaSec; r.logT += deltaSec;
                        const Vector3 dpos = Vec3Sub(vp, r.from);
                        const float lat = Vec3Dot(dpos, r.left);
                        const float fwd = Vec3Dot(dpos, Vec3Cross(r.left, Vector3(0.0f, 1.0f, 0.0f)));
                        const float up = dpos.m_Y;
                        r.maxLat = fmaxf(r.maxLat, fabsf(lat)); r.maxFwd = fmaxf(r.maxFwd, fwd); r.maxUp = fmaxf(r.maxUp, up);
                        if (r.logT >= 0.1f)
                        {
                            r.logT = 0.0f;
                            float best = 1e9f; std::string bestCls = "-"; int bestSt = -1;
                            for (size_t k = 0; k < g_vehicles.size(); ++k)
                            {
                                if (!g_vehicles[k].alive || g_vehicles[k].pilot >= 0 || k == (size_t)au.vehicle) continue;
                                if (g_vehicles[k].flyState != 0 || g_vehicles[k].placedIndex >= placedRef.size()) continue;
                                const Vector3& op = placedRef[g_vehicles[k].placedIndex].position;
                                const float dx = op.m_X - vp.m_X, dz = op.m_Z - vp.m_Z;
                                const float dd = sqrtf(dx * dx + dz * dz);
                                if (dd < best) { best = dd; bestCls = g_vehicles[k].cls; bestSt = g_vehicles[k].flyState; }
                            }
                            if (best < r.nearM) { r.nearM = best; r.nearCls = bestCls; }
                            checkpointf("ARCTAKEOFF #%u t=%.2f st %d pos (%.1f,%.1f,%.1f) drift left %.1f fwd %.1f up %.1f | yaw %.0f want %.0f diff %.0f turn %.2f thr %.2f spd %.1f pitch %.2f | run %d aiTo (%.1f,%.1f,%.1f) | nearest parked \"%s\" st%d %.1f m",
                                        r.id, MissionClockSec(), v.flyState, vp.m_X, vp.m_Y, vp.m_Z, lat, fwd, up,
                                        v.yaw * 57.29578f, want * 57.29578f, diff * 57.29578f, turn, throttle, v.flySpeed, au.vehFlyPitch,
                                        v.aiTakeoffRun ? 1 : 0, v.aiTakeoffRunTo.m_X, v.aiTakeoffRunTo.m_Y, v.aiTakeoffRunTo.m_Z,
                                        bestCls.c_str(), bestSt, best);
                        }
                        if (r.t >= 8.0f)
                        {
                            checkpointf("ARCTAKEOFF #%u SUMMARY \"%s\": max drift left/right %.1f m, forward %.1f m, up %.1f m; nearest parked \"%s\" %.1f m (8 s window)",
                                        r.id, v.cls.c_str(), r.maxLat, r.maxFwd, r.maxUp, r.nearCls.c_str(), r.nearM);
                            r.live = false; r.t = -1e9f;
                        }
                    }
                }
                v.aiFlyRetail = true;
                au.vehFlyLogT -= deltaSec;
                if (au.vehFlyLogT <= 0.0f)
                {
                    au.vehFlyLogT = 5.0f;
                    float gy = vp.m_Y; uint32_t gh = 0; Vector3 gn; GetTerrainHeightAt(terrainData, vp.m_X, vp.m_Z, gy, gn, gh);
                    checkpointf("FLYER AI %u \"%s\": pos (%.0f,%.1f,%.0f) over ground %.1f m, speed %.1f, goal y %.1f (top %.1f) %.0f m away, err %.0f deg | thr %.2f turn %.2f pitch %.2f state %d",
                                (unsigned)n, v.cls.c_str(), vp.m_X, vp.m_Y, vp.m_Z, vp.m_Y - gy, v.flySpeed, goal.m_Y, top, gl, diff * 57.29578f,
                                throttle, turn, au.vehFlyPitch, v.flyState);
                }
                if (g_aiEvadeDbg && v.aiEvadeTraceT > 0.0f)
                {
                    static std::map<size_t, float> s_aeLog, s_aeYaw;
                    v.aiEvadeTraceT -= deltaSec;
                    float& lt = s_aeLog[au.vehicle];
                    lt -= deltaSec;
                    if (lt <= 0.0f)
                    {
                        lt = 0.1f;
                        const float yawDeg = atan2f(-v.flyF.m_X, -v.flyF.m_Z) * 57.29578f;
                        auto yit = s_aeYaw.find(au.vehicle);
                        const bool havePrev = (yit != s_aeYaw.end());
                        float dyaw = havePrev ? (yawDeg - yit->second) : 0.0f;
                        while (dyaw > 180.0f) dyaw -= 360.0f;
                        while (dyaw < -180.0f) dyaw += 360.0f;
                        const float rate = havePrev ? (dyaw / 0.1f) : 0.0f;
                        s_aeYaw[au.vehicle] = yawDeg;
                        int shVeh = -1;
                        {
                            const int sh = v.lastHitBy;
                            if (sh == -1) shVeh = g_playerVehicle;
                            else if (sh >= 0 && (size_t)sh < g_aiUnits.size()) shVeh = g_aiUnits[(size_t)sh].vehicle;
                        }
                        float shDist = -1.0f, shAng = 0.0f;
                        if (shVeh >= 0 && (size_t)shVeh < g_vehicles.size() && g_vehicles[(size_t)shVeh].placedIndex < placedRef.size())
                        {
                            const Vector3 dd2 = Vec3Sub(placedRef[g_vehicles[(size_t)shVeh].placedIndex].position, vp);
                            shDist = sqrtf(Vec3Dot(dd2, dd2));
                            if (shDist > 1e-3f)
                                shAng = acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(dd2, v.flyF) / shDist))) * 57.29578f;
                        }
                        checkpointf("AIEVADE t=%.2f \"%s\" #%u: free fly %.2f s, trick in %.2f s | speed %.1f m/s thr %.2f turn %.2f pitch %.2f | turn rate %.0f deg/s | roll left %.0f deg, flip %.0f deg | state %d target %d at %.0f m | shooter veh %d %.0f m, %.0f deg off the nose",
                                    MissionClockSec(), v.cls.c_str(), (unsigned)au.vehicle, v.aiFreeFlyT, v.aiTrickT,
                                    v.flySpeed, throttle, turn, au.vehFlyPitch, rate,
                                    v.flyTrickRem * 57.29578f, v.flyFlipTarget * 57.29578f,
                                    v.flyState, au.vehHaveTarget ? 1 : 0,
                                    au.vehHaveTarget ? sqrtf(Vec3Dot(Vec3Sub(au.vehTargetPos, vp), Vec3Sub(au.vehTargetPos, vp))) : 0.0f,
                                    shVeh, shDist, shAng);
                    }
                }
            }
            else if (isWalker)
            {
                const float tr = fmaxf(0.05f, d.walkMaxTurnSpeed > 0.0f ? d.walkMaxTurnSpeed : d.turnRate);
                turn = fmaxf(-1.0f, fminf(1.0f, sinf(diff) / (tr * fmaxf(deltaSec, 1e-3f))));
                const float c = cosf(diff);
                throttle = (c >= 0.9961935f) ? c : 0.0f;
            }
            else
            {
                turn = fmaxf(-1.0f, fminf(1.0f, diff * 1.5f));
                const float ad = fabsf(diff);
                throttle = (ad < 0.5f) ? 1.0f : (ad < 1.5f ? 0.4f : 0.0f);
            }
            if (d.movingTurnOnly && throttle < 0.4f) throttle = 0.4f;
        }
        else if (!flyTakeoffRun) v.aiHolding = true;
    }
    const float speed = d.IsFlyer() ? v.flySpeed
                                    : sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
    const bool groundUnstickOn = !d.IsFlyer() || (v.flyState == 2 && !v.aiTakeoffRun) || g_arcTakeoffOldDbg;
    const bool walkerKind = (d.label == "walker" || d.label == "commandwalker");
    const bool walkerNoRecovery = walkerKind && g_walkNoRecDbg;

    drvLap(2);
    au.vehProbeSec -= deltaSec;
    const bool probeOn = !(d.label == "walker" || d.label == "commandwalker") && !v.aiFlyRetail;
    if (!probeOn) { }
    else if (throttle > 0.1f && au.vehReverseSec <= 0.0f && au.vehAvoidSec <= 0.0f && au.vehProbeSec > 0.0f && au.vehProbeTurn != 0.0f)
    {
        turn = au.vehProbeTurn; throttle = fminf(throttle, au.vehProbeThrottle);
    }
    else if (throttle > 0.1f && au.vehReverseSec <= 0.0f && au.vehAvoidSec <= 0.0f)
    {
        au.vehProbeSec = aiVehFar ? 0.5f : 0.25f; au.vehProbeTurn = 0.0f;
        const float look = 6.0f + speed * 1.0f;
        auto blockedAt = [&](float yawOff) {
            const Vector3 dir = GetForward(v.yaw + yawOff, 0.0f);
            const Vector3 side(-dir.m_Z * d.hullRadius * 0.7f, 0.0f, dir.m_X * d.hullRadius * 0.7f);
            float nearest = look;
            for (int k = -1; k <= 1; ++k)
            {
                float hd; Vector3 hp2;
                if (FireRayHitTest(Vector3(vp.m_X + side.m_X * k, vp.m_Y + 1.5f, vp.m_Z + side.m_Z * k), dir, look, uniqueModels, placedRef, hd, hp2, v.placedIndex))
                    nearest = fminf(nearest, hd);
            }
            if (!PointBlockedByBarrierForSize(vp.m_X, vp.m_Z, d.hullRadius * 0.5f, d.aiSizeFlag))
                for (float sd = 2.0f; sd < nearest; sd += 2.0f)
                    if (PointBlockedByBarrierForSize(vp.m_X + dir.m_X * sd, vp.m_Z + dir.m_Z * sd, d.hullRadius * 0.5f, d.aiSizeFlag))
                    { nearest = sd; break; }
            return nearest;
        };
        const float ahead = blockedAt(0.0f);
        if (ahead < look)
        {
            const float l = blockedAt(0.6f), r = blockedAt(-0.6f);
            turn = (l >= r) ? 1.0f : -1.0f;
            throttle = fminf(throttle, ahead < 3.0f ? 0.2f : 0.5f);
            au.vehProbeTurn = turn; au.vehProbeThrottle = throttle;
        }
    }
    drvLap(3);
    if (au.vehReverseSec > 0.0f)
    {
        au.vehReverseSec -= deltaSec;
        float dy0 = v.yaw - au.vehReverseYaw0;
        while (dy0 > 3.14159265f) dy0 -= 6.2831853f;
        while (dy0 < -3.14159265f) dy0 += 6.2831853f;
        if (fabsf(dy0) > 1.5708f) au.vehReverseSec = 0.0f;
        throttle = -0.9f; turn = -0.5f * au.vehAvoidTurn;
    }
    else if (au.vehAvoidSec > 0.0f)
    {
        au.vehAvoidSec -= deltaSec;
        throttle = 0.7f; turn = au.vehAvoidTurn;
    }
    bool noProgress = false;
    if (cp >= 0 && groundUnstickOn && !walkerNoRecovery && au.vehReverseSec <= 0.0f && au.vehAvoidSec <= 0.0f && throttle > 0.05f)
    {
        Vector3 goalPt = cpGoal;
        if (au.vehPathIdx < au.vehPath.size()) goalPt = g_navHubs[au.vehPath[au.vehPathIdx]].position;
        const float gd = sqrtf((goalPt.m_X - vp.m_X) * (goalPt.m_X - vp.m_X) + (goalPt.m_Z - vp.m_Z) * (goalPt.m_Z - vp.m_Z));
        const float topSpeed = (d.label == "walker" || d.label == "commandwalker") ? d.WalkDriveSpeed() : d.forwardSpeed;
        if (au.vehProgressBest > 1e29f || gd > au.vehProgressBest + 5.0f) { au.vehProgressBest = gd; au.vehProgressSec = 0.0f; }
        else if ((au.vehProgressSec += deltaSec) > 4.0f)
        {
            if (au.vehProgressBest - gd < fmaxf(1.0f, 0.25f * topSpeed * 4.0f)) noProgress = true;
            au.vehProgressSec = 0.0f; au.vehProgressBest = gd;
        }
    }
    else { au.vehProgressSec = 0.0f; au.vehProgressBest = 1e30f; }
    if (cp >= 0 && groundUnstickOn && !walkerNoRecovery && au.vehHoldCp != cp && au.vehReverseSec <= 0.0f && au.vehAvoidSec <= 0.0f)
    {
        const float wdx = vp.m_X - au.vehWatchPos.m_X, wdz = vp.m_Z - au.vehWatchPos.m_Z;
        const float standTurn = (d.walkStoppedTurn > 0.0f) ? d.walkStoppedTurn : d.walkMaxTurnSpeed;
        const bool turning = g_walkTurnClockDbg && walkerKind && standTurn > 0.0f && fabsf(v.turnVel) >= standTurn;
        if (wdx * wdx + wdz * wdz > 4.0f || turning) { au.vehWatchPos = vp; au.vehWatchSec = 0.0f; }
        else if ((au.vehWatchSec += deltaSec) > 5.0f) { noProgress = true; au.vehWatchSec = 0.0f; }
    }
    else { au.vehWatchPos = vp; au.vehWatchSec = 0.0f; }
    if (au.vehReverseSec > 0.0f || au.vehAvoidSec > 0.0f) {   }
    else if (groundUnstickOn && !walkerNoRecovery && ((throttle > 0.3f && speed < 0.8f) || noProgress))
    {
        au.vehStuckSec += deltaSec;
        if ((au.vehStuckSec > 2.0f || noProgress) && g_aiClock - au.vehUnstickAt >= 15.0f)
        {
            au.vehStuckSec = 0.0f; au.vehReverseSec = 2.5f; au.vehAvoidSec = 3.0f;
            au.vehUnstickAt = g_aiClock; au.vehReverseYaw0 = v.yaw;
            float room[2] = { 12.0f, 12.0f };
            for (int sdn = 0; sdn < 2; ++sdn)
            {
                const Vector3 dir = GetForward(v.yaw + (sdn == 0 ? 0.785f : -0.785f), 0.0f);
                float hd; Vector3 hp2;
                if (FireRayHitTest(Vector3(vp.m_X, vp.m_Y + 1.5f, vp.m_Z), dir, 12.0f, uniqueModels, placedRef, hd, hp2, v.placedIndex)) room[sdn] = hd;
            }
            au.vehAvoidTurn = (room[0] >= room[1]) ? 1.0f : -1.0f;
            if (++au.vehStallsHere >= 3 && au.vehPathIdx < au.vehPath.size()) { ++au.vehPathIdx; au.vehStallsHere = 0; }
            if (cp >= 0 && (g_vehHoldOldDbg || d.IsFlyer()))
            {
                const float hx = g_commandPosts[(size_t)cp].position.m_X - vp.m_X, hz = g_commandPosts[(size_t)cp].position.m_Z - vp.m_Z;
                if (hx * hx + hz * hz < 45.0f * 45.0f) { au.vehHoldCp = cp; au.vehReverseSec = 0.8f; au.vehAvoidSec = 0.0f; }
            }
            const float sdx = vp.m_X - au.vehStallPos.m_X, sdz = vp.m_Z - au.vehStallPos.m_Z;
            if (sdx * sdx + sdz * sdz < 16.0f) ++au.vehStallsAtPos; else { au.vehStallsAtPos = 1; au.vehStallPos = vp; }
            if (au.vehStallsAtPos >= 3)
            {
                au.vehReverseSec = 2.5f; au.vehAvoidSec = 2.5f;
                if (!au.vehPath.empty()) au.vehAvoidHub = au.vehPath[au.vehPathIdx < au.vehPath.size() ? au.vehPathIdx : 0];
                au.vehPathCp = -1; au.vehStallsAtPos = 0;
                checkpointf("M448 AI unit %u re-routing away from (%.1f,%.1f,%.1f)", (unsigned)n, vp.m_X, vp.m_Y, vp.m_Z);
            }
            checkpointf("M438 AI unit %u vehicle stuck at (%.1f,%.1f,%.1f) - backing out, room L %.0f R %.0f", (unsigned)n,
                vp.m_X, vp.m_Y, vp.m_Z, room[0], room[1]);
        }
    }
    else au.vehStuckSec = 0.0f;
    const bool walkStopped = walkerKind && g_walkYieldDbg && MissionClockSec() < au.walkStopT + 7.5f;
    if (walkStopped) throttle = 0.0f;
    if (throttle == 0.0f && (g_vehHoldOldDbg || !vehDriveNow) && au.vehReverseSec <= 0.0f && au.vehHaveTarget)
    {
        const float want = atan2f(-(au.vehTargetPos.m_X - vp.m_X), -(au.vehTargetPos.m_Z - vp.m_Z));
        float diff = want - v.yaw;
        while (diff > 3.14159265f) diff -= 6.2831853f;
        while (diff < -3.14159265f) diff += 6.2831853f;
        turn = fmaxf(-1.0f, fminf(1.0f, diff * 1.5f));
    }
    if (g_vehPostDbg && !d.IsFlyer() && !v.isTurret && !v.isRemoteTerminal)
    {
        au.vehPostSec -= deltaSec;
        if (au.vehPostSec <= 0.0f)
        {
            au.vehPostSec = 1.0f;
            const float cpd = (cp >= 0) ? sqrtf((cpGoal.m_X - vp.m_X) * (cpGoal.m_X - vp.m_X)
                                              + (cpGoal.m_Z - vp.m_Z) * (cpGoal.m_Z - vp.m_Z)) : -1.0f;
            checkpointf("VPOST t=%.1f u%u #%d \"%s\" team %d pos=(%.1f,%.1f,%.1f) spd=%.1f thr=%.2f cp=%d \"%s\" dist=%.1f why=%s hold=%d stuck=%.2f hub=%u/%u",
                        g_aiClock, (unsigned)n, (int)au.vehicle, v.cls.c_str(), team, vp.m_X, vp.m_Y, vp.m_Z, speed, throttle, cp,
                        (cp >= 0) ? g_commandPosts[(size_t)cp].name.c_str() : "-", cpd,
                        au.vehPostWhy == 0 ? "cached" : au.vehPostWhy == 1 ? "sGenerateCP" : au.vehPostWhy == 2 ? "nearest" : "none",
                        au.vehHoldCp, au.vehStuckSec, (unsigned)au.vehPathIdx, (unsigned)au.vehPath.size());
        }
    }
    if (AITraceUnit(n))
    {
        au.vehTraceSec -= deltaSec;
        if (au.vehTraceSec <= 0.0f)
        {
            au.vehTraceSec = 1.0f;
            const Vector3 wpT = (au.vehPathIdx < au.vehPath.size()) ? g_navHubs[au.vehPath[au.vehPathIdx]].position
                                                                     : (cp >= 0 ? g_commandPosts[(size_t)cp].position : vp);
            const float wantT = atan2f(-(wpT.m_X - vp.m_X), -(wpT.m_Z - vp.m_Z));
            float diffT = wantT - v.yaw;
            while (diffT > 3.14159265f) diffT -= 6.2831853f;
            while (diffT < -3.14159265f) diffT += 6.2831853f;
            const float cpDistT = (cp >= 0) ? sqrtf((cpGoal.m_X - vp.m_X) * (cpGoal.m_X - vp.m_X)
                                                  + (cpGoal.m_Z - vp.m_Z) * (cpGoal.m_Z - vp.m_Z)) : -1.0f;
            checkpointf("M481 drive u%u pos=(%.1f,%.1f,%.1f) yaw=%.2f speed=%.2f | cp=%d dist=%.0f hold=%d | hub %u/%u wp=(%.1f,%.1f) diff=%.2f | throttle=%.2f turn=%.2f | rev=%.2f avoid=%.2f probe=%.2f/%.2f stuck=%.2f progress=%.1f@%.1f",
                        (unsigned)n, vp.m_X, vp.m_Y, vp.m_Z, v.yaw, speed, cp, cpDistT, au.vehHoldCp, (unsigned)au.vehPathIdx, (unsigned)au.vehPath.size(),
                        wpT.m_X, wpT.m_Z, diffT, throttle, turn, au.vehReverseSec, au.vehAvoidSec, au.vehProbeSec, au.vehProbeTurn,
                        au.vehStuckSec, au.vehProgressBest, au.vehProgressSec);
        }
    }
    {
      float driveDt = deltaSec;
      PlacedInstance& hull = placedRef[v.placedIndex];
      if (au.vehLeadOn)
      {
          const Vector3& p0 = hull.position;
          if (p0.m_X == au.vehLeadDrawn.m_X && p0.m_Y == au.vehLeadDrawn.m_Y && p0.m_Z == au.vehLeadDrawn.m_Z)
          { hull.position = au.vehLeadBase; hull.rotation = au.vehLeadRot; }
          au.vehLeadOn = false;
      }
      const Vector3 stepFrom = hull.position; const float stepYaw = v.yaw;
      if (aiVehFar)
      {
          au.vehPhysAcc += deltaSec;
          if (au.vehPhysAcc < (1.0f / 15.0f)) driveDt = 0.0f;
          else { driveDt = au.vehPhysAcc; au.vehPhysAcc = 0.0f; }
      }
      au.vehCmdStrafe = strafe; au.vehCmdThrottle = throttle; au.vehCmdTurn = turn;
      au.vehCmdPitch = v.aiFlyRetail ? au.vehFlyPitch : 0.0f; au.vehCmdAt = g_aiClock;
      if (g_vehCamDroveVeh >= 0 && g_vehCamDroveVeh == (int)au.vehicle) driveDt = 0.0f;
      if (driveDt > 0.0f)
      {
          const uint64_t td = PerfRealUs();
          if (g_arcTakeoffDbg && v.pilot >= 0 && fabsf(turn) > 0.3f && v.flyState != 0)
          {
              static std::map<size_t, float> s_callT;
              float& lt = s_callT[(size_t)au.vehicle]; lt += driveDt;
              if (lt >= 0.1f) { lt = 0.0f; checkpointf("ARCCALL u#%u \"%s\" turnIn %+.2f (port + = left) aiFly %d", (unsigned)au.vehicle, v.cls.c_str(), turn, v.aiFlyRetail ? 1 : 0); }
          }
          DriveVehicle((size_t)au.vehicle, strafe, throttle, turn, v.aiFlyRetail ? au.vehFlyPitch : 0.0f, false, driveDt, terrainData, uniqueModels, placedRef);
          g_aiDrvUs[2] += PerfRealUs() - td; ++g_aiDrvN;
          if (AITraceUnit(n) && throttle > 0.5f && au.vehTraceSec > 0.96f)
              checkpointf("PATHFIND hull u%u at (%.1f,%.1f,%.1f) throttle %.2f moved %.3f m: resolver first hit \"%s\" n(%.2f,%.2f,%.2f)", (unsigned)n, hull.position.m_X, hull.position.m_Y, hull.position.m_Z, throttle,
                          sqrtf((hull.position.m_X - stepFrom.m_X) * (hull.position.m_X - stepFrom.m_X) + (hull.position.m_Z - stepFrom.m_Z) * (hull.position.m_Z - stepFrom.m_Z)),
                          g_resolveFirstName ? g_resolveFirstName : "-", g_resolveSumN.m_X, g_resolveSumN.m_Y, g_resolveSumN.m_Z);
          const Vector3& p1 = hull.position;
          au.vehStepVel = Vector3((p1.m_X - stepFrom.m_X) / driveDt, (p1.m_Y - stepFrom.m_Y) / driveDt, (p1.m_Z - stepFrom.m_Z) / driveDt);
          float dy = v.yaw - stepYaw;
          while (dy > 3.14159265f) dy -= 6.2831853f;
          while (dy < -3.14159265f) dy += 6.2831853f;
          au.vehStepYawRate = dy / driveDt;
      }
      if (aiVehFar && au.vehPhysAcc > 0.0f && v.alive)
      {
          const float a = au.vehPhysAcc;
          au.vehLeadBase = hull.position; au.vehLeadRot = hull.rotation;
          hull.position = Vector3(hull.position.m_X + au.vehStepVel.m_X * a, hull.position.m_Y + au.vehStepVel.m_Y * a,
                                  hull.position.m_Z + au.vehStepVel.m_Z * a);
          hull.rotation = QuatMultiply(VehicleYawQuat(au.vehStepYawRate * a + 3.14159265f), hull.rotation);
          au.vehLeadDrawn = hull.position; au.vehLeadOn = true;
      }
    }
    if (g_hoverSpdDbg && !v.isTurret && !d.IsFlyer() && d.label != "walker" && d.label != "commandwalker")
        HoverSpdSample(n, au, v, d, placedRef[v.placedIndex].position, throttle, strafe, turn, deltaSec);
    if (g_vehSlideDbg && !v.isTurret && !v.isRemoteTerminal && !d.IsFlyer())
        VehSlideSample(n, au, v, d, uniqueModels, placedRef, placedRef[v.placedIndex].position, throttle, deltaSec);
    pi.position = placedRef[v.placedIndex].position;
    for (float& cd : v.fireCooldown) cd = fmaxf(0.0f, cd - deltaSec);

    if (StapAimRigOn() && !v.isTurret && !d.IsFlyer() && v.alive && v.pilot == (int)n && v.cls == StapAimRigClass()
        && (g_stapAimRigVeh < 0 || g_stapAimRigVeh == (int)au.vehicle
            || !g_vehicles[(size_t)g_stapAimRigVeh].alive))
    {
        if (g_stapAimRigVeh != (int)au.vehicle)
        {
            g_stapAimRigVeh = (int)au.vehicle;
            for (unsigned& c : g_stapAimRigShots) c = 0;
            checkpointf("STAPAIM rig: AI unit %u drives \"%s\" (vehicle #%u) - dummy-target bearing sweep armed",
                        (unsigned)n, v.cls.c_str(), (unsigned)au.vehicle);
        }
    }
    const Vector3 eye(pi.position.m_X, pi.position.m_Y + 2.0f, pi.position.m_Z);
    drvLap(4);
    au.vehFireThink -= deltaSec;
    if (au.vehFireThink <= 0.0f)
    {
        au.vehFireThink = 0.3f;
        au.vehHaveTarget = false;
        au.vehTargetIsBuilding = false;
        au.vehTargetSys = -1;
        float range = 60.0f;
        if (!d.weapons.empty() && d.weapons[0].weaponIdx >= 0) range = fminf(120.0f, g_weaponTable[(size_t)d.weapons[0].weaponIdx].maxRange);
        if (d.IsFlyer() && g_dogfightNewDbg) range = fmaxf(range, 200.0f);
        const bool retailVision = g_spaceAssaultOn && d.IsFlyer() && !g_visGatherOldDbg;
        if (retailVision) { const float gr = VehicleCombatGatherRange(d); if (gr > range) range = gr; }
        const float rangeSq = range * range;
        struct VehCand { float dsq; Vector3 tp; float hull; bool isVeh; int ai; float key; int sys; };
        const bool flyFootRetail = g_spaceAssaultOn && d.IsFlyer() && !g_flyFootOldDbg;
        bool flyMayTargetPerson = false;
        for (const auto& fw : d.weapons)
            if (fw.weaponIdx >= 0 && (size_t)fw.weaponIdx < g_weaponTable.size() && g_weaponTable[(size_t)fw.weaponIdx].aiTargetPerson) flyMayTargetPerson = true;
        static std::vector<VehCand> cands; cands.clear();
        auto modelBoundRadius = [&](size_t placedIdx) -> float {
            if (placedIdx >= placedRef.size()) return 0.0f;
            const size_t mi = placedRef[placedIdx].modelIndex;
            return (mi < uniqueModels.size()) ? uniqueModels[mi].boundRadius : 0.0f;
        };
        const bool fovCone = retailVision && g_visFovOnDbg;
        Vector3 eyeDir = v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f);
        { const float el = sqrtf(Vec3Dot(eyeDir, eyeDir)); eyeDir = el > 1e-4f ? Vec3Scale(eyeDir, 1.0f / el) : Vector3(0.0f, 0.0f, 1.0f); }
        auto inViewCone = [&](const Vector3& tp) -> bool {
            if (!fovCone) return true;
            const Vector3 to(tp.m_X - eye.m_X, tp.m_Y - eye.m_Y, tp.m_Z - eye.m_Z);
            const float d2 = Vec3Dot(to, to);
            if (d2 < 100.0f || d2 <= 0.0001f) return true;
            static const float kCosHalf = cosf(2.70526028f * 0.5f);
            const float dt = Vec3Dot(eyeDir, to);
            return dt > 0.0f && dt * dt > kCosHalf * kCosHalf * d2;
        };
        auto consider = [&](const Vector3& tp, float hull, bool isVeh, int ai, float visR, bool isPlayer) {
            const float dx = tp.m_X - eye.m_X, dz = tp.m_Z - eye.m_Z;
            const float dsq = dx * dx + dz * dz;
            if (dsq >= rangeSq) return;
            if (retailVision)
            {
                const float dy = tp.m_Y - eye.m_Y;
                const float d = sqrtf(dsq + dy * dy);
                if (d >= VisionMaxVisibleDist(true, visR, isPlayer)) return;
                if (!inViewCone(tp)) { ++g_flyFovCulled; return; }
            }
            float key = dsq;
            if (flyFootRetail)
            {
                if (!isVeh && !flyMayTargetPerson) { ++g_flyAiFootNoWeapon; return; }
                int prio = 5;
                if (isVeh)
                {
                    prio = 15;
                    const int tv = (ai < 0) ? g_playerVehicle : g_aiUnits[(size_t)ai].vehicle;
                    if (tv >= 0 && (size_t)tv < g_vehicles.size())
                    {
                        auto td = g_vehicleClassDefs.find(g_vehicles[(size_t)tv].cls);
                        if (td != g_vehicleClassDefs.end() && (td->second.IsFlyer() || td->second.label.compare(0, 6, "walker") == 0)) prio = 20;
                        else if (td != g_vehicleClassDefs.end() && td->second.label == "hover") prio = 10;
                    }
                }
                const float dy = tp.m_Y - eye.m_Y;
                key = fminf(sqrtf(dsq + dy * dy), 1500.0f) * (float)(21 - prio);
            }
            cands.push_back(VehCand{ dsq, tp, hull, isVeh, ai, key, -1 });
        };
        if (g_playerTeamForScripts >= 1 && g_playerTeamForScripts != team && g_playerBlastPosValid)
            consider(playerPos, 0.0f, false, -1, 0.0f, true);
        if (g_playerVehicle >= 0 && g_vehicles[(size_t)g_playerVehicle].team != team)
        {
            auto pd = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls);
            const float pr = modelBoundRadius(g_vehicles[(size_t)g_playerVehicle].placedIndex);
            consider(playerPos, pd != g_vehicleClassDefs.end() ? pd->second.hullRadius : 2.0f, true, -1, pr, true);
        }
        for (size_t tj = 0; tj < g_aiUnits.size(); ++tj)
        {
            const AIUnitState& o = g_aiUnits[tj];
            if (tj == n || o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& op = placedRef[o.placedIndex];
            if (op.team < 1 || !IsCombatTeam(op.team) || !IsHostile(team, op.team)) continue;
            if (fabsf(op.position.m_Y - eye.m_Y) > range) continue;
            float hull = 0.0f, visR = modelBoundRadius(o.placedIndex);
            if (o.vehicle >= 0)
            {
                auto od = g_vehicleClassDefs.find(g_vehicles[(size_t)o.vehicle].cls);
                hull = (od != g_vehicleClassDefs.end()) ? od->second.hullRadius : 2.0f;
                visR = modelBoundRadius(g_vehicles[(size_t)o.vehicle].placedIndex);
            }
            consider(op.position, hull, o.vehicle >= 0, (int)tj, visR, false);
        }
        if (flyFootRetail && retailVision && !g_sysVisionOldDbg)
            for (size_t si = 0; si < g_criticalSystems.size(); ++si)
            {
                const CriticalSystemState& cs = g_criticalSystems[si];
                if (!cs.alive || cs.team < 1 || cs.team > 2 || !IsHostile(team, cs.team) || cs.placed == SIZE_MAX) continue;
                const float dx = cs.aimPos.m_X - eye.m_X, dy = cs.aimPos.m_Y - eye.m_Y, dz = cs.aimPos.m_Z - eye.m_Z;
                const float dsq = dx * dx + dz * dz, d3 = sqrtf(dsq + dy * dy);
                if (d3 >= range || d3 >= VisionMaxVisibleDist(true, cs.colRadius, false)) continue;
                if (!inViewCone(cs.aimPos)) { ++g_flyFovCulled; continue; }
                const bool armed = strncasecmp(cs.className.c_str(), "spa2_prop_mini", 14) != 0;
                cands.push_back(VehCand{ dsq, cs.aimPos, cs.geomRadius, false, -1, fminf(d3, 1500.0f) * (float)(21 - (armed ? 15 : 10)), (int)si });
            }
        std::sort(cands.begin(), cands.end(), [](const VehCand& a, const VehCand& b) { return a.key < b.key; });
        if (cands.size() > 4) cands.resize(4);
        if (g_speedAiDbg && d.IsFlyer())
        {
            for (const VehCand& c : cands)
                if (c.isVeh && c.ai >= 0 && (size_t)c.ai < g_aiUnits.size() && g_aiUnits[(size_t)c.ai].vehicle >= 0
                    && IsAtAtClass(g_vehicles[(size_t)g_aiUnits[(size_t)c.ai].vehicle].cls))
                {
                    ++g_speedAi.cand;
                    const AIUnitState& oa = g_aiUnits[(size_t)c.ai];
                    const PlacedInstance& op = placedRef[oa.placedIndex];
                    auto od = g_vehicleClassDefs.find(g_vehicles[(size_t)oa.vehicle].cls);
                    g_speedAi.atatY = op.position.m_Y;
                    {
                        Vector3 body;
                        if (VehicleBodyAimPoint(g_vehicles[(size_t)oa.vehicle], placedRef, uniqueModels, body))
                            g_speedAi.atatBodyY = body.m_Y;
                        else g_speedAi.atatBodyY = op.position.m_Y + 1.0f;
                    }
                    g_speedAi.atatHull = (od != g_vehicleClassDefs.end()) ? od->second.hullRadius : 0.0f;
                    float gy = op.position.m_Y; Vector3 gnn; uint32_t gh = 0;
                    g_speedAi.atatGnd = GetTerrainHeightAt(terrainData, op.position.m_X, op.position.m_Z, gy, gnn, gh) ? gy : -9999.0f;
                    break;
                }
        }
        for (const VehCand& c : cands)
        {
            const float dx = c.tp.m_X - eye.m_X, dz = c.tp.m_Z - eye.m_Z, dy = c.tp.m_Y + 1.0f - eye.m_Y;
            const float dd = sqrtf(c.dsq + dy * dy);
            if (dd < 0.1f) continue;
            const Vector3 dir(dx / dd, dy / dd, dz / dd);
            float ld; Vector3 lp;
            if (c.sys >= 0)
            {
                const Vector3 sd(c.tp.m_X - eye.m_X, c.tp.m_Y - eye.m_Y, c.tp.m_Z - eye.m_Z);
                const float sl = sqrtf(Vec3Dot(sd, sd));
                if (sl < 0.1f) continue;
                size_t hpl = SIZE_MAX;
                if (FireRayHitTest(eye, Vec3Scale(sd, 1.0f / sl), sl, uniqueModels, placedRef, ld, lp, v.placedIndex, true, &hpl)
                    && hpl != g_criticalSystems[(size_t)c.sys].placed) { ++g_sysVisBlocked; continue; }
                au.vehHaveTarget = true; au.vehTargetPos = c.tp; au.vehTargetIsVehicle = false; au.vehTargetAi = -1;
                au.vehTargetIsBuilding = true; au.vehTargetSys = c.sys; ++g_sysVisPicked;
                break;
            }
            if (FireRayHitTest(eye, dir, fmaxf(0.1f, dd - c.hull - 0.2f), uniqueModels, placedRef, ld, lp, v.placedIndex)) continue;
            au.vehHaveTarget = true; au.vehTargetPos = c.tp; au.vehTargetIsVehicle = c.isVeh; au.vehTargetAi = c.ai;
            if (g_speedAiDbg && d.IsFlyer() && c.isVeh && c.ai >= 0 && (size_t)c.ai < g_aiUnits.size()
                && g_aiUnits[(size_t)c.ai].vehicle >= 0 && IsAtAtClass(g_vehicles[(size_t)g_aiUnits[(size_t)c.ai].vehicle].cls))
                ++g_speedAi.tgt;
            break;
        }
        if (!au.vehHaveTarget && g_spaceAssaultOn && d.IsFlyer())
        {
            Vector3 sp; int si = -1;
            const bool transportToPost = !g_boardOldDbg && (d.vehicleType == "transport" || (g_spaceAssaultOn && !g_boardFightOldDbg));
            if (!transportToPost && SpaceNearestEnemySystem(eye, team, sp, si, (int)n,
                    retailVision ? VehicleCombatGatherRange(d) : 0.0f, retailVision))
            {
                au.vehHaveTarget = true; au.vehTargetPos = sp; au.vehTargetIsVehicle = false; au.vehTargetAi = -1;
                au.vehTargetIsBuilding = true;
                au.vehTargetSys = si;
                static uint32_t s_tgtLog = 0;
                if (s_tgtLog++ < 40) checkpointf("SPACE AI %u targets critical system #%d at (%.0f,%.0f,%.0f)", (unsigned)n, si, sp.m_X, sp.m_Y, sp.m_Z);
            }
        }
    }
    if (StapAimRigOn() && (int)au.vehicle == g_stapAimRigVeh && !d.IsFlyer() && v.pilot == (int)n)
    {
        const int step = (int)(g_aiClock / 5.0f) % 11;
        const float rad = (float)step * 15.0f * 0.01745329f;
        const Vector3 rf = GetForward(v.yaw, 0.0f), rr = GetRight(v.yaw);
        const Vector3 tp(pi.position.m_X + (rf.m_X * cosf(rad) + rr.m_X * sinf(rad)) * 40.0f, pi.position.m_Y,
                         pi.position.m_Z + (rf.m_Z * cosf(rad) + rr.m_Z * sinf(rad)) * 40.0f);
        static int s_lastStep = -1;
        if (step != s_lastStep)
        {
            s_lastStep = step;
            checkpointf("STAPAIM rig t %.2f: dummy target %.0f deg off \"%s\"'s forward, 40 m out", g_aiClock,
                        (float)step * 15.0f, v.cls.c_str());
        }
        au.vehHaveTarget = true; au.vehTargetIsVehicle = false; au.vehTargetAi = -1;
        au.vehTargetIsBuilding = false; au.vehTargetSys = -1;
        au.vehTargetPos = tp;
    }
    if (!au.vehHaveTarget) au.vehTrig.state = au.vehTrig2.state = 0;
    {
        const Vector3& tp = au.vehTargetPos;
        Vector3 aimP(tp.m_X, tp.m_Y + 1.0f, tp.m_Z);
        if (d.IsFlyer() && au.vehTargetIsVehicle && !g_speedAiOldAimDbg && au.vehTargetAi >= 0
            && (size_t)au.vehTargetAi < g_aiUnits.size() && g_aiUnits[(size_t)au.vehTargetAi].vehicle >= 0)
        {
            const int tv = g_aiUnits[(size_t)au.vehTargetAi].vehicle;
            if ((size_t)tv < g_vehicles.size() && g_vehicles[(size_t)tv].placedIndex < placedRef.size())
            {
                Vector3 body;
                if (VehicleBodyAimPoint(g_vehicles[(size_t)tv], placedRef, uniqueModels, body)) aimP = body;
            }
        }
        {
            const AimBubble* tb = (au.vehTargetAi < 0) ? &g_playerBubble
                : ((size_t)au.vehTargetAi < g_aiUnits.size() ? &g_aiUnits[(size_t)au.vehTargetAi].bubble : nullptr);
            const WeaponStats* bw = (!d.weapons.empty() && d.weapons[0].weaponIdx >= 0) ? &g_weaponTable[(size_t)d.weapons[0].weaponIdx] : nullptr;
            if (tb)
                aimP = Vec3Add(aimP, BubbleAimPointOffset(*tb, eye, aimP, bw ? bw->aiBubbleSizeMult : 1.0f, bw ? bw->aiBubbleDistDiv : 20.0f,
                                                          bw ? bw->aiBubbleClamp : 10.0f, au.vehTargetAi < 0, g_playerVehicle == au.vehicle));
        }
        Vector3 dir(aimP.m_X - eye.m_X, aimP.m_Y - eye.m_Y, aimP.m_Z - eye.m_Z);
        const float dl = sqrtf(dir.m_X * dir.m_X + dir.m_Y * dir.m_Y + dir.m_Z * dir.m_Z);
        if (dl > 0.1f)
        {
            dir = Vector3(dir.m_X / dl, dir.m_Y / dl, dir.m_Z / dl);
            const float lx = playerPos.m_X - eye.m_X, lz = playerPos.m_Z - eye.m_Z;
            const float listener = sqrtf(lx * lx + lz * lz);
            const float tgtYaw = atan2f(-dir.m_X, -dir.m_Z);
            float off = tgtYaw - v.yaw;
            while (off > 3.14159265f) off -= 6.2831853f;
            while (off < -3.14159265f) off += 6.2831853f;
            const float offDeg = fabsf(off) * 57.29578f;
            Vector3 nose = v.flyBasisOk ? v.flyF : GetForward(v.yaw, 0.0f);
            {
                const float nl = sqrtf(Vec3Dot(nose, nose));
                nose = (nl > 1e-4f) ? Vec3Scale(nose, 1.0f / nl) : Vector3(0.0f, 0.0f, -1.0f);
            }
            const float tgtOffDeg = acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(nose, dir)))) * 57.29578f;
            Vector3 eyeSight = nose;
            if (!d.IsFlyer())
            {
                const float R2D = 0.01745329f;
                const float noseYawS = atan2f(-nose.m_X, -nose.m_Z);
                const float nosePitchS = asinf(fmaxf(-1.0f, fminf(1.0f, nose.m_Y)));
                float aimYaw = 0.0f;
                const bool aimYawSwing = (d.label == "walker" || d.label == "commandwalker");
                if (aimYawSwing)
                {
                    aimYaw = atan2f(-dir.m_X, -dir.m_Z) - noseYawS;
                    while (aimYaw > 3.14159265f) aimYaw -= 6.2831853f;
                    while (aimYaw < -3.14159265f) aimYaw += 6.2831853f;
                    aimYaw = fmaxf(d.driverYawMin * R2D, fminf(d.driverYawMax * R2D, aimYaw));
                }
                float aimPitch = asinf(fmaxf(-1.0f, fminf(1.0f, dir.m_Y))) - nosePitchS;
                aimPitch = fmaxf(d.pitchLimitMin * R2D, fminf(d.pitchLimitMax * R2D, aimPitch));
                eyeSight = GetForward(noseYawS + aimYaw, nosePitchS + aimPitch);
                const float el = sqrtf(Vec3Dot(eyeSight, eyeSight));
                eyeSight = (el > 1e-4f) ? Vec3Scale(eyeSight, 1.0f / el) : nose;
            }
            auto sectionRange = [&](size_t si) -> float {
                if (si >= d.weapons.size() || d.weapons[si].weaponIdx < 0) return 0.0f;
                return g_weaponTable[(size_t)d.weapons[si].weaponIdx].maxRange;
            };
            auto aimerDir = [&](size_t si) -> Vector3 {
                if (!d.IsFlyer() || g_fireConeOldDbg || si >= d.weapons.size()) return dir;
                const VehicleClassDef::WeaponSection& ws = d.weapons[si];
                if (!ws.hasAimYaw && !ws.hasAimPitch) return dir;
                const float noseYaw = atan2f(-nose.m_X, -nose.m_Z);
                const float npitch = asinf(fmaxf(-1.0f, fminf(1.0f, nose.m_Y)));
                const float tpitch = asinf(fmaxf(-1.0f, fminf(1.0f, dir.m_Y)));
                float yo = atan2f(-dir.m_X, -dir.m_Z) - noseYaw;
                while (yo > 3.14159265f) yo -= 6.2831853f;
                while (yo < -3.14159265f) yo += 6.2831853f;
                const float ayaw = ws.hasAimYaw ? fmaxf(ws.yawMin * 0.01745329f, fminf(ws.yawMax * 0.01745329f, yo)) : yo;
                const float apit = ws.hasAimPitch ? fmaxf(ws.pitchMin * 0.01745329f, fminf(ws.pitchMax * 0.01745329f, tpitch - npitch)) : (tpitch - npitch);
                if (ayaw == yo && apit == tpitch - npitch) return dir;
                return GetForward(noseYaw + ayaw, npitch + apit);
            };
            auto linedUp = [&](size_t si) -> bool {
                if (!(Vec3Dot(eyeSight, dir) > 0.9238795f)) return false;
                if (!(Vec3Dot(eyeSight, aimerDir(si)) > 0.9238795f)) return false;
                if (dl * dl < 2500.0f) return true;
                const Vector3 d3 = Vec3Scale(dir, dl);
                const Vector3 cx(eyeSight.m_Y * d3.m_Z - eyeSight.m_Z * d3.m_Y,
                                 eyeSight.m_Z * d3.m_X - eyeSight.m_X * d3.m_Z,
                                 eyeSight.m_X * d3.m_Y - eyeSight.m_Y * d3.m_X);
                const float tol = d.IsFlyer() ? 200.0f : 50.0f;
                if (!(tol * tol > Vec3Dot(cx, cx))) return false;
                const float wr = sectionRange(si);
                return wr <= 0.0f || dl <= wr;
            };
            auto inCone = [&](size_t si) {
                if (si >= d.weapons.size()) return false;
                if (d.IsFlyer() && !g_fireConeOldDbg) return linedUp(si);
                if (!d.IsFlyer() && !StapAimOld()) return linedUp(si);
                float lim = fmaxf(fmaxf(fabsf(d.weapons[si].yawMin), fabsf(d.weapons[si].yawMax)), 8.0f);
                if (d.IsFlyer() && g_dogfightConeDbg) lim = fmaxf(lim, 22.5f);
                return offDeg <= lim;
            };
            const bool strafeFire = d.IsFlyer() && au.vehTargetIsBuilding && !g_flyStrafeOldDbg
                && Vec3Dot(nose, dir) * dl > 0.5f;
            auto canFire = [&](size_t si) { return strafeFire || inCone(si); };
            const bool selAll = !g_vehWepSelVehOld;
            const int selSlot = [&]() -> int {
                if (g_vehWepSelOldDbg || d.weapons.empty() || (!au.vehTargetIsBuilding && !selAll)) return -2;
                int best = -1; float bestDmg = -1.0f;
                for (size_t si = 0; si < d.weapons.size() && si < 2; ++si)
                {
                    if (d.weapons[si].weaponIdx < 0) continue;
                    const WeaponStats& ws = g_weaponTable[(size_t)d.weapons[si].weaponIdx];
                    if (!(dl > ws.minRange && (ws.maxRange <= 0.0f || dl < ws.maxRange))) continue;
                    if (!au.vehTargetIsBuilding && !AIWeaponTargets(ws, au.vehTargetIsVehicle)) continue;
                    const float dmg = ws.maxDamage + ws.explDamage;
                    if (dmg > bestDmg) { bestDmg = dmg; best = (int)si; }
                }
                return best;
            }();
            auto sectionPicked = [&](size_t si) { return selSlot == -2 || selSlot == (int)si; };
            auto targetIsEnemyFlyer = [&]() -> bool {
                if (!au.vehTargetIsVehicle) return false;
                const int tv = (au.vehTargetAi < 0) ? g_playerVehicle
                    : ((size_t)au.vehTargetAi < g_aiUnits.size() ? g_aiUnits[(size_t)au.vehTargetAi].vehicle : -1);
                if (tv < 0 || (size_t)tv >= g_vehicles.size()) return false;
                auto td = g_vehicleClassDefs.find(g_vehicles[(size_t)tv].cls);
                return td != g_vehicleClassDefs.end() && td->second.IsFlyer();
            };
            auto heavyOk = [&](size_t slot) -> bool {
                if (g_heavyResOldDbg) return true;
                if (d.weapons.size() <= slot || d.weapons[slot].weaponIdx < 0) return true;
                const WeaponStats& hw = g_weaponTable[(size_t)d.weapons[slot].weaponIdx];
                const bool heavy = (hw.ordClassLabel == "missile" || hw.ordClassLabel == "grenade" || hw.ordClassLabel == "sticky");
                if (!heavy) return true;
                const int key = (au.vehTargetSys >= 0) ? (1000000 + au.vehTargetSys)
                              : (au.vehTargetAi >= 0) ? (2000000 + au.vehTargetAi)
                              : ((g_playerVehicle >= 0) ? (3000000 + g_playerVehicle) : 0);
                return HeavyWeaponFireAllowed(key, team, (int)n, g_aiClock);
            };
            if (g_fireConeDbg && d.IsFlyer())
            {
                static float s_fcT = 0.0f;
                s_fcT += deltaSec;
                if (s_fcT >= 30.0f) { s_fcT = 0.0f; FireConeDump("30 s"); }
            }
            if (StapAimDbg())
            {
                static float s_saT = 0.0f;
                s_saT += deltaSec;
                if (s_saT >= 30.0f) { s_saT = 0.0f; StapAimDump("30 s"); }
            }
            const float drvSkill = BubbleSkillF(!(g_playerTeam >= 1 && team == g_playerTeam));
            if (g_speedAiDbg && d.IsFlyer())
            {
                bool atat = false;
                if (au.vehTargetAi >= 0 && (size_t)au.vehTargetAi < g_aiUnits.size() && g_aiUnits[(size_t)au.vehTargetAi].vehicle >= 0)
                    atat = IsAtAtClass(g_vehicles[(size_t)g_aiUnits[(size_t)au.vehTargetAi].vehicle].cls);
                if (atat)
                {
                    if (inCone(0) && v.fireCooldown[0] <= 0.0f) ++g_speedAi.shots0;
                    if (au.vehTargetIsVehicle && inCone(1) && v.fireCooldown[1] <= 0.0f) ++g_speedAi.shots1;
                }
            }
            if (canFire(0) && sectionPicked(0) && heavyOk(0) && v.fireCooldown[0] <= 0.0f && (d.weapons.empty() || d.weapons[0].weaponIdx < 0
                || AiTriggerAllows(au.vehTrig, g_weaponTable[(size_t)d.weapons[0].weaponIdx], drvSkill)))
            {
                const Vector3 a0 = aimerDir(0);
                if (StapAimDbg() && !d.IsFlyer())
                    StapAimNote(v.cls, acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(nose, a0)))) * 57.29578f,
                                au.vehTargetIsVehicle && au.vehTargetAi < 0, dl,
                                StapAimRigOn() && (int)au.vehicle == g_stapAimRigVeh);
                if (g_dogfightDbg && targetIsEnemyFlyer())
                {
                    const int dt = (team >= 1 && team <= 2) ? team : 1;
                    ++g_dogShotsAtFlyer[dt]; g_dogLastShotT[dt] = g_aiClock; g_dogShotsByCls[v.cls] += 1.0;
                }
                if (g_fireConeDbg && d.IsFlyer())
                    FireConeNote(au.vehTargetIsBuilding ? 1 : 0, tgtOffDeg, acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(nose, a0)))) * 57.29578f);
                FireVehicleWeapon((size_t)au.vehicle, 0, eye, a0, deltaSec, uniqueModels, placedRef, team, listener);
            }
            if ((au.vehTargetIsVehicle || (g_spaceAssaultOn && au.vehHaveTarget)) && canFire(1) && sectionPicked(1) && heavyOk(1) && v.fireCooldown[1] <= 0.0f
                && (d.weapons.size() < 2 || d.weapons[1].weaponIdx < 0
                || AiTriggerAllows(au.vehTrig2, g_weaponTable[(size_t)d.weapons[1].weaponIdx], drvSkill)))
            {
                const int tVeh = (au.vehTargetAi < 0) ? g_playerVehicle
                    : ((size_t)au.vehTargetAi < g_aiUnits.size() ? g_aiUnits[(size_t)au.vehTargetAi].vehicle : -1);
                const Vector3 a1 = aimerDir(1);
                if (StapAimDbg() && !d.IsFlyer())
                    StapAimNote(v.cls, acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(nose, a1)))) * 57.29578f,
                                au.vehTargetIsVehicle && au.vehTargetAi < 0, dl,
                                StapAimRigOn() && (int)au.vehicle == g_stapAimRigVeh);
                if (g_dogfightDbg && targetIsEnemyFlyer())
                {
                    const int dt = (team >= 1 && team <= 2) ? team : 1;
                    ++g_dogShotsAtFlyer[dt]; g_dogLastShotT[dt] = g_aiClock; g_dogShotsByCls[v.cls] += 1.0;
                }
                if (g_fireConeDbg && d.IsFlyer())
                    FireConeNote(au.vehTargetIsBuilding ? 1 : 0, tgtOffDeg, acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(nose, a1)))) * 57.29578f);
                FireVehicleWeapon((size_t)au.vehicle, 1, eye, a1, deltaSec, uniqueModels, placedRef, team, listener,
                                  au.vehTargetIsVehicle ? tVeh : -1);
            }
        }
    }

    drvLap(5);
    static float s_log = 0.0f;
    s_log += deltaSec;
    if (s_log >= 5.0f)
    {
        s_log = 0.0f;
        checkpointf("M438 AI driver %u \"%s\": pos (%.1f,%.1f,%.1f) speed %.1f hub %u/%u target %d hp %.0f clear %.2f hold %d",
            (unsigned)n, v.cls.c_str(), vp.m_X, vp.m_Y, vp.m_Z, speed, (unsigned)au.vehPathIdx, (unsigned)au.vehPath.size(),
            (int)au.vehHaveTarget, v.hitPoints, v.walkClear, au.vehHoldCp);
        if (g_speedAiDbg && d.IsFlyer())
        {
            g_speedAiLogT += 5.0f;
            if (g_speedAiLogT >= 30.0f) { g_speedAiLogT = 0.0f; g_speedAi.dump("cumulative"); }
        }
    }
}

