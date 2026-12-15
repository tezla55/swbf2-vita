#include <unordered_map>
#include "port_state.h"
#include "vehicles_live.h"
#include "respawn.h"
#include "collision_zero.h"

bool g_padKillOld = false;
float VehicleBoardingGap(size_t vi, const Vector3& p, const std::vector<ModelData>& uniqueModels,
                                const std::vector<PlacedInstance>& placedRef)
{
    const VehicleState& v = g_vehicles[vi];
    if (v.placedIndex >= placedRef.size()) return 1e9f;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    if (pi.modelIndex >= uniqueModels.size()) return 1e9f;
    const ModelData& md = uniqueModels[pi.modelIndex];
    const Vector3 c = QuatRotateVector(pi.rotation, md.boundCenter);
    const float dx = pi.position.m_X + c.m_X - p.m_X, dz = pi.position.m_Z + c.m_Z - p.m_Z;
    const float dy = pi.position.m_Y + c.m_Y - p.m_Y;
    if (fabsf(dy) > md.boundRadius + 2.0f) return 1e9f;
    return sqrtf(dx * dx + dz * dz) - md.boundRadius * 0.6f;
}

bool RetailSeatContact(size_t vi, const Vector3& p, const std::vector<ModelData>& uniqueModels,
                              const std::vector<PlacedInstance>& placedRef)
{
    const VehicleState& v = g_vehicles[vi];
    if (v.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    if (pi.modelIndex >= uniqueModels.size()) return false;
    const ModelData& md = uniqueModels[pi.modelIndex];
    const Vector3 c = QuatRotateVector(pi.rotation, md.boundCenter);
    const float dx = pi.position.m_X + c.m_X - p.m_X;
    const float dy = pi.position.m_Y + c.m_Y - p.m_Y;
    const float dz = pi.position.m_Z + c.m_Z - p.m_Z;
    const float r = rsc::kRadius + md.boundRadius + 1.5f;
    return dx * dx + dy * dy + dz * dz < r * r;
}

static float VehicleCollisionRadius(const ModelData& md)
{
    static std::unordered_map<const ModelData*, float> s_cache;
    auto it = s_cache.find(&md);
    if (it != s_cache.end()) return it->second;
    float r2 = 0.0f; bool any = false;
    auto grow = [&](const Vector3& v) {
        const float dx = v.m_X - md.boundCenter.m_X, dy = v.m_Y - md.boundCenter.m_Y, dz = v.m_Z - md.boundCenter.m_Z;
        r2 = fmaxf(r2, dx * dx + dy * dy + dz * dz); any = true;
    };
    for (const CollisionFloorTri& t : md.solidTris) { grow(t.localA); grow(t.localB); grow(t.localC); }
    for (const CollisionCircle& c : md.collisionCircles)
    {
        const float dx = c.localCenter.m_X - md.boundCenter.m_X, dz = c.localCenter.m_Z - md.boundCenter.m_Z;
        const float hy = fmaxf(fabsf(c.localMinY - md.boundCenter.m_Y), fabsf(c.localMaxY - md.boundCenter.m_Y));
        const float h = sqrtf(dx * dx + dz * dz) + c.radius;
        r2 = fmaxf(r2, h * h + hy * hy); any = true;
    }
    const float r = any ? sqrtf(r2) : md.boundRadius;
    s_cache[&md] = r;
    return r;
}
bool RetailBoardContact(size_t vi, const Vector3& p, const std::vector<ModelData>& uniqueModels,
                        const std::vector<PlacedInstance>& placedRef)
{
    const VehicleState& v = g_vehicles[vi];
    if (v.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& pi = placedRef[v.placedIndex];
    if (pi.modelIndex >= uniqueModels.size()) return false;
    const ModelData& md = uniqueModels[pi.modelIndex];
    const Vector3 c = QuatRotateVector(pi.rotation, md.boundCenter);
    const float dx = pi.position.m_X + c.m_X - p.m_X, dy = pi.position.m_Y + c.m_Y - p.m_Y, dz = pi.position.m_Z + c.m_Z - p.m_Z;
    const float r = rsc::kRadius + VehicleCollisionRadius(md) + 1.5f;
    return dx * dx + dy * dy + dz * dz < r * r;
}

int VehicleIndexForPlaced(size_t placedIdx){
    if (placedIdx == SIZE_MAX) return -1;
    for (size_t i = 0; i < g_vehicles.size(); ++i)
        if (g_vehicles[i].placedIndex == placedIdx && g_vehicles[i].alive) return (int)i;
    return -1;
}

static const char* const g_vehicleDeathClips[5] = { "exp_sub01", "exp_sub02", "exp_sub03", "exp_sub05", "exp_sub06" };

void DestroyVehicle(size_t vi, std::vector<PlacedInstance>& placedRef, const char* why)
{
    VehicleState& v = g_vehicles[vi];
    if (!v.alive || v.placedIndex >= placedRef.size()) return;
    const Vector3 at = placedRef[v.placedIndex].position;
    v.alive = false; v.hitPoints = 0.0f; v.decaying = false; v.enemyIdleSec = 0.0f;
    RespawnNoteVehicleDeath(vi);
    bool playerAboard = (v.pilot == -2), anyGunner = false;
    for (int g = 0; g < MAX_GUN_SEATS; ++g) { if (v.gunner[g] == -2) playerAboard = true; if (v.gunner[g] != -1) anyGunner = true; }
    if (playerAboard)
    {
        g_playerVehicleKilled = true;
        g_lastPlayerAttackerAi = (v.lastHitBy >= 0) ? v.lastHitBy : -1;
    }
    AwardVehicleKill(v, v.pilot == -1 && !anyGunner);
    CampFireObjectKill(v.cls, placedRef[v.placedIndex].instName, v.team, v.lastHitBy == -1 ? 0 : (v.lastHitBy >= 0 ? v.lastHitBy + 1 : -1), v.lastHitWeapon.c_str());
    FireObjectKillNameExternal(placedRef[v.placedIndex].instName, v.lastHitBy == -1 ? 0 : (v.lastHitBy >= 0 ? v.lastHitBy + 1 : -1));
    auto seatDeletes = [&](int seat) -> bool {
        if (g_pilotDeleteOldDbg) return false;
        auto sdit = g_vehicleClassDefs.find(v.cls);
        if (sdit == g_vehicleClassDefs.end()) return false;
        if (seat == 0) return !sdit->second.drvPilotExposed || !sdit->second.drvHasPilotAnim;
        if ((size_t)seat > sdit->second.gunSeats.size()) return false;
        const VehicleClassDef::GunSeat& sgs = sdit->second.gunSeats[(size_t)seat - 1];
        return !sgs.pilotExposed || (sgs.pilotAnimation.empty() && sgs.pilot9Pose.empty());
    };
    if (playerAboard)
    {
        int pseat = -1;
        if (v.pilot == -2) pseat = 0;
        for (int g = 0; g < MAX_GUN_SEATS && pseat < 0; ++g) if (v.gunner[g] == -2) pseat = g + 1;
        if (pseat >= 0 && seatDeletes(pseat)) { g_playerPilotDeleted = true; g_playerPilotDeletedAt = at; }
    }
    int aiRiders[1 + MAX_GUN_SEATS];
    bool aiDeleted[1 + MAX_GUN_SEATS];
    for (int k = 0; k < 1 + MAX_GUN_SEATS; ++k) aiDeleted[k] = seatDeletes(k);
    aiRiders[0] = v.pilot; v.pilot = -1;
    for (int g = 0; g < MAX_GUN_SEATS; ++g) { aiRiders[1 + g] = v.gunner[g]; v.gunner[g] = -1; }
    v.claimedBy = -1;
    int pilotsDeleted = 0;
    for (int k = 0; k < 1 + MAX_GUN_SEATS; ++k)
        if (const int aiPilot = aiRiders[k]; aiPilot >= 0 && (size_t)aiPilot < g_aiUnits.size())
        {
            AIUnitState& au = g_aiUnits[(size_t)aiPilot];
            if (au.life != AI_LIFE_ALIVE)
                checkpointf("STALESEAT vehicle %d \"%s\" rider AI %d is already %d (the old rule kept the seat after its death; nothing to kill)", (unsigned)vi, v.cls.c_str(), aiPilot, (int)au.life);
            au.vehicle = -1;
            if (au.placedIndex < placedRef.size()) { placedRef[au.placedIndex].inVehicle = false; placedRef[au.placedIndex].riderVisible = false; placedRef[au.placedIndex].riderExposed = false; }
            const bool pb = g_damageByPlayer; const int pa = g_damageByAi; const char* const ps = g_damageSource;
            g_damageByPlayer = (v.lastHitBy == -1); g_damageByAi = (v.lastHitBy >= 0 || v.lastHitBy <= -100) ? v.lastHitBy : -2;   g_damageSource = nullptr;
            ApplyDamageToAIUnit((size_t)aiPilot, 1.0e6f, placedRef);
            g_damageByPlayer = pb; g_damageByAi = pa; g_damageSource = ps;
            if (aiDeleted[k] && au.life == AI_LIFE_DYING && au.placedIndex < placedRef.size())
            {
                placedRef[au.placedIndex].position.m_Y = -10000.0f;
                au.pushVelX = au.pushVelY = au.pushVelZ = 0.0f; au.thrown = false; au.thrownPhase = 0;
                ++pilotsDeleted;
            }
        }
    if (pilotsDeleted > 0 || g_playerPilotDeleted)
        checkpointf("PILOTGONE \"%s\" destroyed: %d AI pilot(s)%s deleted with it (T1d Controllable pilot release: IsPilotExposed 0 -> not attached -> delete)",
                    v.cls.c_str(), pilotsDeleted, (playerAboard && g_playerPilotDeleted) ? " + the player" : "");
    if (v.isTurret)
    {
        if (v.deadModel != SIZE_MAX) placedRef[v.placedIndex].modelIndex = v.deadModel;
        v.respawnClock = 0.0f; v.rebuild = 0.0f; v.team = 0;
    }
    else
    {
        auto wdit = g_vehicleClassDefs.find(v.cls);
        if (wdit != g_vehicleClassDefs.end() && wdit->second.hasWalk && wdit->second.noDeathExplosions
            && wdit->second.walk[VehicleClassDef::WALK_DEATH].frames > 0)
        { v.walkDeathSec = 0.0f; v.walkClip = VehicleClassDef::WALK_DEATH; v.walkFrame = 0.0f; v.driveVelX = v.driveVelZ = 0.0f; }
        else placedRef[v.placedIndex].position.m_Y = VEHICLE_PARK_Y;
    }
    if (v.spawn >= 0 && (size_t)v.spawn < g_vehicleSpawns.size())
    {
        VehicleSpawnState& sp = g_vehicleSpawns[(size_t)v.spawn];
        if (sp.active == (int)vi) sp.active = -1;
        sp.respawnClock = 0.0f;
    }
    auto dit = g_vehicleClassDefs.find(v.cls);
    const Vector3 centre(at.m_X, at.m_Y + 1.0f, at.m_Z);
    float flashR = 6.0f;
    const bool noExpl = dit != g_vehicleClassDefs.end() && dit->second.noDeathExplosions;
    if (dit != g_vehicleClassDefs.end() && dit->second.explosion.valid && !noExpl)
    {
        const RealExplosion& rx = dit->second.explosion;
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
        flashR = fmaxf(flashR, rx.dmgRadiusOuter);
    }
    if (!noExpl && g_blastFlashes.size() >= MAX_BLAST_FLASHES) g_blastFlashes.erase(g_blastFlashes.begin());
    if (!noExpl) g_blastFlashes.push_back(BlastFlash{ centre, flashR, 0.0f, 0.8f, 1.0f, 0.6f, 0.25f });
    if (g_playerBlastPosValid)
    {
        const float dx = g_playerBlastPos.m_X - centre.m_X, dy = g_playerBlastPos.m_Y - centre.m_Y, dz = g_playerBlastPos.m_Z - centre.m_Z;
        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist < 450.0f)
        {
            auto it = g_soundClipIndexByName.find(g_vehicleDeathClips[rand() % 5]);
            if (noExpl) PlayExplosionSound(FindExpSoundDef(dit->second.deathSound), dist);
            else if (it != g_soundClipIndexByName.end())
                PlaySoundClip(it->second, 0.8f * (dist <= 15.0f ? 1.0f : 15.0f / (15.0f + 2.0f * (dist - 15.0f))));
        }
    }
    checkpointf("M432 vehicle DESTROYED: #%u \"%s\" team %d (%s) at (%.1f,%.1f,%.1f) last hit by %d", (unsigned)vi, v.cls.c_str(), v.team, why,
        at.m_X, at.m_Y, at.m_Z, v.lastHitBy);
}

bool SpaceHitFxOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "hitfxold")) s_read = 1; }
    }
    return s_read == 1;
}
float g_playerDamageFlashT = 0.0f, g_playerDamageFlashDur = 0.0f, g_playerDamageFlashAlpha = 0.0f;
static void PlayerHullHitFeedback(const VehicleState& v, float healthLost, float healthAfter, bool byCharacter)
{
    if (healthLost <= 0.0f) return;
    const float remain = fmaxf(healthAfter, 1.0f);
    if (healthLost <= remain * 0.02f) return;
    float amount = healthLost / (remain * 0.2f);
    if (amount > 1.0f) amount = 1.0f;
    const float dur = amount * 0.15f + 0.15f;
    const float alpha = (amount * 96.0f + 32.0f) / 255.0f;
    if (dur > g_playerDamageFlashT) { g_playerDamageFlashT = dur; g_playerDamageFlashDur = dur; }
    if (alpha > g_playerDamageFlashAlpha) g_playerDamageFlashAlpha = alpha;
    auto cdit = g_vehicleClassDefs.find(v.cls);
    const std::string snd = (cdit == g_vehicleClassDefs.end()) ? std::string()
                          : (byCharacter ? cdit->second.hurtSound : cdit->second.hurtFallSound);
    PlayVehicleHurtSound(snd, Vector3(0, 0, 0));
    checkpointf("SPACEHITFX player hull hit: \"%s\" -%.0f health %.0f, big hit, flash a=%.2f %.2fs, HurtSound \"%s\" t=%.2f (T1 PlayInterval 0.5 / one attached voice; `flyerhitold` = the old rule)",
                v.cls.c_str(), healthLost, remain, alpha, dur, snd.empty() ? "-" : snd.c_str(), MissionClockSec());
}
static float FlyerAiSkill01()
{
    return AiFloatSkill(false);
}
std::map<std::string, unsigned> g_flyHitsBySrc;
std::map<std::string, float> g_playerDmgBySrc; std::map<int, float> g_playerDmgByShooter;
void ApplyDamageToVehicle(size_t vi, float damage, std::vector<PlacedInstance>& placedRef, const char* source)
{
    if (vi >= g_vehicles.size() || damage <= 0.0f) return;
    VehicleState& v = g_vehicles[vi];
    if (!v.alive) return;
    if ((v.flyState == 2 || v.flying) && source) ++g_flyHitsBySrc[source];
    if ((int)vi == g_playerVehicle && source) { g_playerDmgBySrc[source] += damage; g_playerDmgByShooter[g_vehicleShooter] += damage; }
    const float healthBefore = v.hitPoints;
    v.hitPoints -= damage;
    const bool keepOwner = (strcmp(source, "decay") == 0) || (strcmp(source, "crash") == 0 && !g_pilotSwapOldDbg);
    if (!keepOwner) { v.lastHitBy = g_vehicleShooter; v.lastHitWeapon = source; }
    if (strcmp(source, "decay") != 0)
        checkpointf("M432 vehicle hit: #%u \"%s\" -%.1f from %s, health %.0f", (unsigned)vi, v.cls.c_str(), damage, source, fmaxf(v.hitPoints, 0.0f));
    const bool byCharacter = !(strstr(source, "ram") != nullptr || strstr(source, "bounds") != nullptr
                            || strstr(source, "collision") != nullptr || strstr(source, "fall") != nullptr
                            || strcmp(source, "decay") == 0 || strcmp(source, "crash") == 0);
    bool playerAboardHit = (v.pilot == -2);
    for (int g = 0; g < MAX_GUN_SEATS; ++g) if (v.gunner[g] == -2) playerAboardHit = true;
    if (playerAboardHit && strcmp(source, "decay") != 0 && !SpaceHitFxOldToken())
        PlayerHullHitFeedback(v, healthBefore - fmaxf(v.hitPoints, 0.0f), fmaxf(v.hitPoints, 0.0f), byCharacter);
    if (!g_aiEvadeOldDbg && byCharacter && v.pilot >= 0 && v.aiFreeFlyT <= 0.0001f && v.flyState == 2)
    {
        auto cdit = g_vehicleClassDefs.find(v.cls);
        if (cdit != g_vehicleClassDefs.end() && cdit->second.IsFlyer() && cdit->second.flyerVsFlyer)
        {
            const float pFreeFly = FlyerAiSkill01() * 0.2f;
            const float roll = (float)rand() / (float)RAND_MAX;
            int shVeh0 = -1;
            {
                const int sh = g_vehicleShooter;
                if (sh == -1) shVeh0 = g_playerVehicle;
                else if (sh >= 0 && (size_t)sh < g_aiUnits.size()) shVeh0 = g_aiUnits[(size_t)sh].vehicle;
            }
            float shDist0 = -1.0f, shAng0 = 0.0f;
            if (g_aiEvadeDbg && shVeh0 >= 0 && (size_t)shVeh0 < g_vehicles.size() && g_vehicles[(size_t)shVeh0].placedIndex < placedRef.size()
                && v.placedIndex < placedRef.size())
            {
                const Vector3 d = Vec3Sub(placedRef[g_vehicles[(size_t)shVeh0].placedIndex].position, placedRef[v.placedIndex].position);
                shDist0 = sqrtf(Vec3Dot(d, d));
                if (shDist0 > 1e-3f) shAng0 = acosf(fmaxf(-1.0f, fminf(1.0f, Vec3Dot(d, v.flyF) / shDist0))) * 57.29578f;
            }
            if (g_aiEvadeDbg)
                checkpointf("AIEVADE t=%.2f ROLL \"%s\" #%u (team %d) by %s: roll %.4f >= p %.4f -> no reaction | speed %.1f m/s, state %d, shooter %d %.0f m, %.0f deg off the nose",
                            MissionClockSec(), v.cls.c_str(), (unsigned)vi, v.team, source, roll, pFreeFly,
                            v.flySpeed, v.flyState, shVeh0, shDist0, shAng0);
            if (g_aiEvadeDbg) v.aiEvadeTraceT = 3.0f;
            if (roll < pFreeFly)
            {
                const float speedBefore = v.flySpeed;
                v.aiFreeFlyT = 2.0f;
                bool trickArmed = false;
                if (v.flyTrickRem == 0.0f && v.flyFlipTarget == 0.0f && v.aiNextTrickT <= 0.0f)
                {
                    const float trickMax = FlyerAiSkill01() * 1.5f;
                    v.aiTrickT = (((float)rand() / (float)RAND_MAX) - 0.5f) * trickMax + 2.25f;
                    v.aiNextTrickT = 10.0f;
                    trickArmed = true;
                }
                if (g_aiEvadeDbg)
                    checkpointf("AIEVADE t=%.2f HIT \"%s\" #%u (team %d) by %s: roll %.4f < p %.4f -> FREE FLY 2.0 s%s | speed %.1f m/s, state %d, shooter %d %.0f m, %.0f deg off the nose",
                                MissionClockSec(), v.cls.c_str(), (unsigned)vi, v.team, source, roll, pFreeFly,
                                trickArmed ? ", random trick scheduled" : " (trick suppressed: in a roll/flip or inside the 10 s lockout)",
                                speedBefore, v.flyState, shVeh0, shDist0, shAng0);
            }
        }
    }
    if (v.hitPoints <= 0.0f) DestroyVehicle(vi, placedRef, source);
}

void RestoreTurret(size_t vi, std::vector<PlacedInstance>& placedRef, const char* why)
{
    VehicleState& v = g_vehicles[vi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    v.alive = true; v.lastHitBy = -2; v.rebuild = 0.0f; v.respawnClock = 0.0f; v.team = 0; v.pilot = -1; v.claimedBy = -1;
    for (int g = 0; g < MAX_GUN_SEATS; ++g) { v.gunner[g] = -1; v.gunPitch[g] = 0.0f; v.gunYaw[g] = 0.0f; }
    v.hitPoints = (dit != g_vehicleClassDefs.end()) ? dit->second.maxHealth : 1000.0f;
    if (v.placedIndex < placedRef.size() && v.liveModel != SIZE_MAX) placedRef[v.placedIndex].modelIndex = v.liveModel;
    checkpointf("M472 turret #%u \"%s\" back in service (%s)", (unsigned)vi, v.cls.c_str(), why);
}

std::vector<TowCableState> g_towCables;
TowCableState& TowCableFor(int vehicle)
{
    for (TowCableState& c : g_towCables) if (c.fromVehicle == vehicle) return c;
    for (TowCableState& c : g_towCables) if (!c.active) return c;
    g_towCables.emplace_back();
    return g_towCables.back();
}
static void TowCableRefreshAim(TowCableState& g_towCable, const VehicleState& v)
{
    if (g_towCable.seat >= 0 && g_towCable.seat < MAX_GUN_SEATS)
        g_towCable.aim = GetForward(v.yaw + v.gunYaw[g_towCable.seat], v.gunPitch[g_towCable.seat]);
}
bool TowLegColumns(const VehicleState& w, const PlacedInstance& wp, const std::vector<ModelData>& uniqueModels, Vector3 legs[4], float& topY)
{
    if (wp.modelIndex >= uniqueModels.size()) return false;
    const List<Bone>& bones = (w.poseBones.Size() > 0) ? w.poseBones : uniqueModels[wp.modelIndex].bindBones;
    if (bones.Size() == 0) return false;
    const std::vector<BoneWorldTransform> bw = ComputeBoneWorldTransforms(bones);
    static const char* const kLeg[4] = { "fl", "fr", "br", "bl" };
    bool foot[4] = { false, false, false, false }; float top = -1e9f;
    for (size_t b = 0; b < bones.Size() && b < bw.size(); ++b)
    {
        std::string bn = bones[b].m_BoneName.Buffer();
        for (char& ch : bn) ch = (char)tolower((unsigned char)ch);
        for (int q = 0; q < 4; ++q)
        {
            const std::string pre = std::string("bone_") + kLeg[q] + "_";
            if (bn == pre + "foot") { legs[q] = Vec3Add(wp.position, QuatRotateVector(wp.rotation, bw[b].position)); foot[q] = true; }
            else if (bn == pre + "thigh") top = fmaxf(top, wp.position.m_Y + QuatRotateVector(wp.rotation, bw[b].position).m_Y);
        }
    }
    if (!foot[0] || !foot[1] || !foot[2] || !foot[3] || top < -1e8f) return false;
    topY = top;
    return true;
}
static int TowLegOrder(int cand, int cur, int prev)
{
    int st[4] = { 1, 1, 1, 1 };
    if (prev >= 0) st[prev] = -1;
    if (cur >= 0)
    {
        st[cur] = 0;
        if (st[(cur + 3) % 4] == -1) st[(cur + 2) % 4] = -1;
        else if (st[(cur + 1) % 4] == -1) st[(cur + 2) % 4] = -1;
    }
    return (cand >= 0 && cand < 4) ? st[cand] : -1;
}
void UpdateTowCableOne(TowCableState& g_towCable, float dt, std::vector<PlacedInstance>& placedRef, const std::vector<ModelData>& uniqueModels)
{
    if (!g_towCable.active) return;
    if (g_towCable.miss)
    {
        if (g_towCable.fromVehicle < 0 || (size_t)g_towCable.fromVehicle >= g_vehicles.size())
        { g_towCable.active = false; return; }
        VehicleState& mf = g_vehicles[(size_t)g_towCable.fromVehicle];
        if (!mf.alive || mf.placedIndex >= placedRef.size()) { g_towCable.active = false; return; }
        const PlacedInstance& fp = placedRef[mf.placedIndex];
        g_towCable.a = Vec3Add(fp.position, QuatRotateVector(fp.rotation, g_towCable.tipLocal));
        g_towCable.up = QuatRotateVector(fp.rotation, Vector3(0.0f, 1.0f, 0.0f));
        TowCableRefreshAim(g_towCable, mf);
        g_towCable.t += dt;
        g_towCable.headVel.m_Y -= 9.8f * g_towCable.gravity * dt;
        const Vector3 h0 = g_towCable.b;
        g_towCable.b = Vec3Add(g_towCable.b, Vec3Scale(g_towCable.headVel, dt));
        for (size_t ov = 0; ov < g_vehicles.size(); ++ov)
        {
            const VehicleState& tv = g_vehicles[ov];
            if ((int)ov == g_towCable.fromVehicle || !tv.alive || tv.team == g_towCable.team || tv.placedIndex >= placedRef.size()) continue;
            auto tdit = g_vehicleClassDefs.find(tv.cls);
            if (tdit == g_vehicleClassDefs.end() || tdit->second.towCableNodes.empty()) continue;
            Vector3 legs[4]; float topY = 0.0f;
            if (!TowLegColumns(tv, placedRef[tv.placedIndex], uniqueModels, legs, topY)) continue;
            const Vector3 d = Vec3Sub(g_towCable.b, h0);
            const float dd = d.m_X * d.m_X + d.m_Z * d.m_Z;
            for (int q = 0; q < 4; ++q)
            {
                const float t = dd > 1e-6f ? fmaxf(0.0f, fminf(1.0f, ((legs[q].m_X - h0.m_X) * d.m_X + (legs[q].m_Z - h0.m_Z) * d.m_Z) / dd)) : 0.0f;
                const float cx = h0.m_X + d.m_X * t - legs[q].m_X, cz = h0.m_Z + d.m_Z * t - legs[q].m_Z, y = h0.m_Y + d.m_Y * t;
                if (cx * cx + cz * cz > 1.6f * 1.6f || y > topY || y < legs[q].m_Y - 1.0f) continue;
                g_towCable.miss = false; g_towCable.toVehicle = (int)ov; g_towCable.t = 0.0f;
                g_towCable.wraps.assign(1, Vector3(legs[q].m_X, y, legs[q].m_Z)); g_towCable.wrapLegs.assign(1, q);
                checkpointf("TOW CABLE latched onto #%u \"%s\" leg %d at y %.1f (thigh top %.1f), %.0f m from the gun",
                            (unsigned)ov, tv.cls.c_str(), q, y, topY, sqrtf(Vec3Dot(Vec3Sub(g_towCable.b, g_towCable.a), Vec3Sub(g_towCable.b, g_towCable.a))));
                return;
            }
        }
        const Vector3 span = Vec3Sub(g_towCable.b, g_towCable.a);
        if (Vec3Dot(span, span) > g_towCable.initialLen * g_towCable.initialLen)
        {
            checkpointf("TOW CABLE miss: head %.0f m from the gun after %.2f s (> InitialCableLength %.0f) - removed",
                        sqrtf(Vec3Dot(span, span)), g_towCable.t, g_towCable.initialLen);
            g_towCable.active = false; return;
        }
        if (g_towCable.t > g_towCable.life) g_towCable.active = false;
        return;
    }
    if (g_towCable.fromVehicle < 0 || g_towCable.toVehicle < 0
        || (size_t)g_towCable.fromVehicle >= g_vehicles.size() || (size_t)g_towCable.toVehicle >= g_vehicles.size())
    { g_towCable.active = false; return; }
    VehicleState& from = g_vehicles[(size_t)g_towCable.fromVehicle];
    VehicleState& to = g_vehicles[(size_t)g_towCable.toVehicle];
    if (!from.alive || !to.alive || from.placedIndex >= placedRef.size() || to.placedIndex >= placedRef.size() || g_towCable.wraps.empty())
    {
        checkpointf("TOW CABLE gone: speeder alive %d, walker alive %d, %u wrap points", (int)from.alive, (int)to.alive, (unsigned)g_towCable.wraps.size());
        g_towCable.active = false; return;
    }
    g_towCable.t += dt;
    const Vector3 s = placedRef[from.placedIndex].position;
    {
        const PlacedInstance& fp = placedRef[from.placedIndex];
        g_towCable.a = Vec3Add(fp.position, QuatRotateVector(fp.rotation, g_towCable.tipLocal));
        g_towCable.up = QuatRotateVector(fp.rotation, Vector3(0.0f, 1.0f, 0.0f));
        TowCableRefreshAim(g_towCable, from);
    }
    Vector3 legs[4]; float topY = 0.0f;
    const bool haveLegs = TowLegColumns(to, placedRef[to.placedIndex], uniqueModels, legs, topY);
    if (haveLegs)
        for (size_t i = 0; i < g_towCable.wraps.size(); ++i)
            if (g_towCable.wrapLegs[i] >= 0) { g_towCable.wraps[i].m_X = legs[g_towCable.wrapLegs[i]].m_X; g_towCable.wraps[i].m_Z = legs[g_towCable.wrapLegs[i]].m_Z; }
    const Vector3 p = g_towCable.wraps.back();
    const float len = sqrtf(Vec3Dot(Vec3Sub(s, p), Vec3Sub(s, p)));
    if (len > (g_towCable.wraps.size() == 1 ? g_towCable.initialLen : g_towCable.cableLen))
    {
        checkpointf("TOW CABLE let go: span %.1f m over the cable length (%u wrap points) - speeder (%.1f %.1f %.1f) wrap (%.1f %.1f %.1f)",
                    len, (unsigned)g_towCable.wraps.size(), s.m_X, s.m_Y, s.m_Z, p.m_X, p.m_Y, p.m_Z);
        g_towCable.active = false; return;
    }
    if (haveLegs)
    {
        const int cur = g_towCable.wrapLegs.back();
        const int prev = g_towCable.wrapLegs.size() >= 2 ? g_towCable.wrapLegs[g_towCable.wrapLegs.size() - 2] : -1;
        const float kLegR = 1.6f;
        float bestT = 2.0f; int bestLeg = -1;
        const float dx = s.m_X - p.m_X, dz = s.m_Z - p.m_Z, dd = dx * dx + dz * dz;
        for (int q = 0; q < 4 && dd > 1e-4f; ++q)
        {
            if (q == cur) continue;
            const float t = fmaxf(0.0f, fminf(1.0f, ((legs[q].m_X - p.m_X) * dx + (legs[q].m_Z - p.m_Z) * dz) / dd));
            const float cx = p.m_X + dx * t - legs[q].m_X, cz = p.m_Z + dz * t - legs[q].m_Z;
            const float y = p.m_Y + (s.m_Y - p.m_Y) * t;
            if (t > 0.02f && t < 0.98f && cx * cx + cz * cz < kLegR * kLegR && y < topY && y > legs[q].m_Y - 1.0f && t < bestT) { bestT = t; bestLeg = q; }
        }
        if (bestLeg >= 0)
        {
            const int r = TowLegOrder(bestLeg, cur, prev);
            if (r < 0)
            {
                checkpointf("TOW CABLE let go: backtracked onto leg %d (from %d, before %d)", bestLeg, cur, prev);
                g_towCable.active = false; return;
            }
            if (r > 0)
            {
                g_towCable.wraps.push_back(Vector3(legs[bestLeg].m_X, p.m_Y + (s.m_Y - p.m_Y) * bestT, legs[bestLeg].m_Z));
                g_towCable.wrapLegs.push_back(bestLeg);
                checkpointf("TOW CABLE wrap %u: leg %d", (unsigned)g_towCable.wraps.size() - 1, bestLeg);
                if (g_towCable.wraps.size() > 12)
                {
                    checkpointf("TOW CABLE tripped \"%s\" (vehicle #%d): %u records after %.1f s", to.cls.c_str(), g_towCable.toVehicle,
                                (unsigned)g_towCable.wraps.size(), g_towCable.t);
                    DestroyVehicle((size_t)g_towCable.toVehicle, placedRef, "tow cable");
                    g_towCable.active = false; return;
                }
            }
        }
    }
    g_towCable.a = s; g_towCable.b = g_towCable.wraps.back();
}

bool g_spaceSpawnDbg = false;
static void SpaceSpawnTable(float dt, const std::vector<PlacedInstance>& placedRef)
{
    if (!g_spaceSpawnDbg) return;
    static float s_t = 0.0f;
    static int s_mark = 0;
    static const float kMarks[4] = { 0.5f, 2.0f, 8.0f, 20.0f };
    s_t += dt;
    if (s_mark >= 4 || s_t < kMarks[s_mark]) return;
    for (size_t i = 0; i < g_vehicles.size(); ++i)
    {
        const VehicleState& v = g_vehicles[i];
        if (v.placedIndex >= placedRef.size() || v.spawn < 0 || (size_t)v.spawn >= g_vehicleSpawns.size()) continue;
        const PlacedInstance& pi = placedRef[v.placedIndex];
        const VehicleSpawnState& sp = g_vehicleSpawns[(size_t)v.spawn];
        const float dx = pi.position.m_X - sp.position.m_X, dy = pi.position.m_Y - sp.position.m_Y, dz = pi.position.m_Z - sp.position.m_Z;
        checkpointf("SPACESPAWN t=%.2f #%u team %d %s %s at (%.1f,%.1f,%.1f) pad (%.1f,%.1f,%.1f) d=%.2f yaw %.1f/%.1f",
            s_t, (unsigned)i, v.team, v.alive ? "alive" : "parked", v.cls.c_str(),
            pi.position.m_X, pi.position.m_Y, pi.position.m_Z,
            sp.position.m_X, sp.position.m_Y, sp.position.m_Z,
            sqrtf(dx * dx + dy * dy + dz * dz), v.yaw * 57.2958f,
            2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W) * 57.2958f);
    }
    ++s_mark;
}

static bool PadClearAiToken()
{
    static int r = -1;
    if (r < 0) { r = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "padclearai")) r = 1; } }
    return r == 1;
}
static bool PadClearOldToken()
{
    static int r = -1;
    if (r < 0) { r = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "padclearold")) r = 1; } }
    return r == 1;
}
static bool PadRigidNewToken()
{
    static int r = -1;
    if (r < 0)
    {
        r = 0; char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); r = (strstr(b, "padrigid") && !strstr(b, "padrigidold")) ? 1 : 0; }
    }
    return r == 1;
}
static bool PadSpawnDbgToken()
{
    static int r = -1;
    if (r < 0) { r = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "padspawn2")) r = 1; } }
    return r == 1;
}
static float s_padSpawnClock = 0.0f;
static bool PadSpawnRegionClear(const VehicleSpawnState& sp, int padIndex, const std::vector<PlacedInstance>& placedRef)
{
    if (sp.regionHalfX <= 0.0f || sp.regionHalfZ <= 0.0f) return true;
    const float cy = cosf(-2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W));
    const float sy = sinf(-2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W));
    for (const VehicleState& v : g_vehicles)
    {
        if (!PadRigidNewToken() ? (v.spawn != padIndex || v.isTurret || !v.alive || v.placedIndex >= placedRef.size())
                                : (v.isTurret || !v.alive || v.placedIndex >= placedRef.size())) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        if (dit == g_vehicleClassDefs.end() || dit->second.barrierX <= 0.0f) continue;
        const PlacedInstance& pi = placedRef[v.placedIndex];
        const float cx = pi.position.m_X + dit->second.spawnOX;
        const float cz = pi.position.m_Z + dit->second.spawnOZ;
        const float dx = cx - sp.position.m_X, dz = cz - sp.position.m_Z;
        const float lx = dx * cy - dz * sy, lz = dx * sy + dz * cy;
        const float ex = fmaxf(0.0f, fabsf(lx) - sp.regionHalfX), ez = fmaxf(0.0f, fabsf(lz) - sp.regionHalfZ);
        float ey = 0.0f;
        if (!g_vehSpawnOld && sp.regionHalfY > 0.0f)
            ey = fmaxf(0.0f, fabsf(pi.position.m_Y + dit->second.spawnOY - (sp.position.m_Y + sp.regionCenterY)) - sp.regionHalfY);
        const float r = (dit->second.spawnRadius > 0.0f) ? dit->second.spawnRadius : fmaxf(0.5f, dit->second.barrierX * 0.5f);
        if (ex * ex + ey * ey + ez * ez < r * r) return false;
    }
    if (!PadClearOldToken())
    {
        auto inBox = [&](const Vector3& p) {
            const float dx = p.m_X - sp.position.m_X, dz = p.m_Z - sp.position.m_Z;
            if (fabsf(p.m_Y - sp.position.m_Y) > 4.0f) return false;
            const float lx = dx * cy - dz * sy, lz = dx * sy + dz * cy;
            return fabsf(lx) <= sp.regionHalfX + 0.4f && fabsf(lz) <= sp.regionHalfZ + 0.4f;
        };
        if (g_padPlayerOnFoot && inBox(g_padPlayerPos))
        {
            if (PadSpawnDbgToken())
            {
                static float s_padLogT[256] = {};
                const float now = s_padSpawnClock;
                if (padIndex >= 0 && padIndex < 256 && now - s_padLogT[padIndex] >= 1.0f)
                {
                    s_padLogT[padIndex] = now;
                    checkpointf("SPACESPAWN2 pad \"%s\": held by the PLAYER on foot at (%.1f,%.1f,%.1f), box %.2f x %.2f m, respawnClock %.2f/%.1f",
                                sp.name.c_str(), g_padPlayerPos.m_X, g_padPlayerPos.m_Y, g_padPlayerPos.m_Z,
                                sp.regionHalfX, sp.regionHalfZ, sp.respawnClock, sp.spawnTime);
                }
            }
            return false;
        }
        if (PadClearAiToken())
        for (const AIUnitState& au : g_aiUnits)
        {
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size() || placedRef[au.placedIndex].inVehicle) continue;
            if (inBox(placedRef[au.placedIndex].position)) return false;
        }
    }
    return true;
}

void UpdateVehicles(float deltaSec, std::vector<PlacedInstance>& placedRef)
{
    s_padSpawnClock += deltaSec;
    SpaceSpawnTable(deltaSec, placedRef);
    RespawnInstrument(deltaSec, placedRef);
    VehSpawnInstrument(deltaSec, placedRef);
    AiBoardInstrument(deltaSec);
    Board3Instrument(deltaSec, placedRef);
    LaatCrewInstrument(deltaSec, placedRef);
    SeatGunInstrument(deltaSec);

    for (VehicleState& v : g_vehicles)
    {
        if (v.alive || v.walkDeathSec < 0.0f) continue;
        v.walkDeathSec += deltaSec;
        auto dit = g_vehicleClassDefs.find(v.cls);
        const float clipSec = (dit != g_vehicleClassDefs.end()) ? (float)dit->second.walk[VehicleClassDef::WALK_DEATH].frames / 30.0f : 0.0f;
        if (v.walkDeathSec >= clipSec + 5.0f)
        { v.walkDeathSec = -1.0f; v.walkClip = VehicleClassDef::WALK_IDLE; if (v.placedIndex < placedRef.size()) placedRef[v.placedIndex].position.m_Y = VEHICLE_PARK_Y;
          checkpointf("WALKDEATH \"%s\": death clip done (%.2f s), parked", v.cls.c_str(), clipSec); }
    }
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.isTurret) continue;
        if (v.alive)
        {
            if (v.pilot == -1 && !VehicleHasGunnerAboard(v) && !v.autoTurret) v.team = 0;
            continue;
        }
        auto dit = g_vehicleClassDefs.find(v.cls);
        const float rt = (dit != g_vehicleClassDefs.end()) ? dit->second.respawnTime : 0.0f;
        v.respawnClock += deltaSec;
        if (rt > 0.0f && v.respawnClock >= rt) RestoreTurret(vi, placedRef, "RespawnTime");
    }
    for (size_t si = 0; si < g_vehicleSpawns.size(); ++si)
    {
        VehicleSpawnState& sp = g_vehicleSpawns[si];
        if (sp.cp == -2)
        {
            sp.cp = -1;
            for (size_t c = 0; c < g_commandPosts.size(); ++c)
                if (!sp.controlZone.empty() && strcasecmp(g_commandPosts[c].name.c_str(), sp.controlZone.c_str()) == 0) sp.cp = (int)c;
        }
        int owner = (sp.cp >= 0) ? g_commandPosts[(size_t)sp.cp].team : sp.fixedTeam;
        if (owner >= 1 && owner <= 2 && !sp.controlZone.empty() && !g_padKillOld)
        {
            std::string cz = sp.controlZone;
            for (char& c : cz) c = (char)tolower((unsigned char)c);
            if (g_killedObjectNames.count(cz) != 0) owner = 0;
        }
        if (owner < 1 || owner > 2) continue;
        if (!g_vehSpawnOld && sp.boxHalfX[owner] > 0.0f)
        { sp.regionHalfX = sp.boxHalfX[owner]; sp.regionHalfZ = sp.boxHalfZ[owner];
          sp.regionHalfY = sp.boxHalfY[owner]; sp.regionCenterY = sp.boxCenterY[owner]; }
        if (!g_vehSpawnOld && sp.lastOwner != owner) { sp.lastOwner = owner; sp.respawnClock = sp.spawnTime; }
        int aliveOwner = 0, tracked = 0, freeSlot = -1;
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            VehicleState& v = g_vehicles[vi];
            if (v.spawn != (int)si || v.isTurret) continue;
            if (!v.alive) { if ((g_vehSpawnOld ? v.team : v.homeTeam) == owner && freeSlot < 0) freeSlot = (int)vi; continue; }
            ++tracked;
            if (v.disableTime > 0.0f) v.disableTime = fmaxf(0.0f, v.disableTime - deltaSec);
            const auto bdit = g_vehicleClassDefs.find(v.cls);
            const bool flyerHull = bdit != g_vehicleClassDefs.end() && bdit->second.IsFlyer()
                                   && bdit->second.label != "commandflyer";
            if (flyerHull && !g_boardLiveOldDbg && v.pilot == -1 && !VehicleHasGunnerAboard(v))
            {
                const Vector3 hullPos = (v.placedIndex < placedRef.size()) ? placedRef[v.placedIndex].position : sp.position;
                bool inOwnRegion = false;
                if (sp.cp >= 0 && (size_t)sp.cp < g_commandPosts.size() && g_commandPosts[(size_t)sp.cp].hasCaptureRegion)
                {
                    const CommandPostState& cpx = g_commandPosts[(size_t)sp.cp];
                    inOwnRegion = PointInRegion(cpx.captureRegionPos, cpx.captureRegionRot, cpx.captureRegionSize,
                                                cpx.captureRegionType, hullPos);
                }
                float fExpire = -1.0f;
                bool onOwnPad = false;
                if (sp.regionHalfX > 0.0f && sp.regionHalfZ > 0.0f)
                {
                    const float py = -2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W);
                    const float pcy = cosf(py), psy = sinf(py);
                    const float pdx = hullPos.m_X - sp.position.m_X, pdz = hullPos.m_Z - sp.position.m_Z;
                    onOwnPad = fabsf(pdx * pcy - pdz * psy) <= sp.regionHalfX + 2.0f
                               && fabsf(pdx * psy + pdz * pcy) <= sp.regionHalfZ + 2.0f;
                }
                if (inOwnRegion || onOwnPad)
                {
                    if (v.team != owner) fExpire = sp.expireTimeEnemy;
                    else { v.emptySec = 0.0f; ++aliveOwner; continue; }
                }
                else fExpire = sp.expireTimeField;
                bool near = false;
                const float reach = bdit->second.hullRadius + 0.57f + 10.0f;
                for (const AIUnitState& o : g_aiUnits)
                {
                    if (o.life != AI_LIFE_ALIVE || o.vehicle >= 0 || o.placedIndex >= placedRef.size()) continue;
                    const Vector3& op = placedRef[o.placedIndex].position;
                    const float qx = op.m_X - hullPos.m_X, qy = op.m_Y - hullPos.m_Y, qz = op.m_Z - hullPos.m_Z;
                    if (qx * qx + qy * qy + qz * qz < reach * reach) { near = true; break; }
                }
                if (near) { v.emptySec = 0.0f; ++aliveOwner; continue; }
                v.emptySec += deltaSec;
                if (fExpire >= 0.0f && v.emptySec > fExpire)
                {
                    if (!v.decaying)
                    {
                        v.decaying = true;
                        v.emptyExpire = fExpire;
                        checkpointf("BOARDING2 vehicle #%u \"%s\" empty %.0fs outside %s's landing region - decaying over %.0fs (T1d VehicleSpawn::UpdateLive)",
                                    (unsigned)vi, v.cls.c_str(), v.emptySec, sp.controlZone.c_str(), sp.decayTime);
                    }
                    ApplyDamageToVehicle(vi, (v.hitPoints / fmaxf(sp.decayTime, 0.1f)) * deltaSec, placedRef, "decay");
                }
            }
            if (v.team != owner)
            {
                if (v.pilot == -1 && !VehicleHasGunnerAboard(v)) v.enemyIdleSec += deltaSec;
                else { v.enemyIdleSec = 0.0f; v.decaying = false; }
                if (!v.decaying && sp.expireTimeEnemy > 0.0f && v.enemyIdleSec >= sp.expireTimeEnemy)
                {
                    v.decaying = true;
                    v.decayRate = v.hitPoints / fmaxf(sp.decayTime, 0.1f);
                    checkpointf("M432 vehicle #%u \"%s\" idle %.0fs with the enemy holding %s - decaying over %.0fs",
                        (unsigned)vi, v.cls.c_str(), v.enemyIdleSec, sp.controlZone.c_str(), sp.decayTime);
                }
                if (v.decaying) ApplyDamageToVehicle(vi, v.decayRate * deltaSec, placedRef, "decay");
                continue;
            }
            ++aliveOwner;
        }
        if (sp.active >= 0 && ((size_t)sp.active >= g_vehicles.size() || !g_vehicles[(size_t)sp.active].alive ||
            g_vehicles[(size_t)sp.active].spawn != (int)si)) sp.active = -1;
        if (sp.active < 0)
            for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
                if (g_vehicles[vi].spawn == (int)si && g_vehicles[vi].alive && g_vehicles[vi].team == owner) { sp.active = (int)vi; break; }
        const int wantSlots = g_spawnCountOld ? 1 : sp.spawnCount;
        const int haveSlots = g_vehSpawnOld ? aliveOwner : tracked;
        if (freeSlot < 0 || haveSlots >= wantSlots) continue;
        if (!PadSpawnRegionClear(sp, (int)si, placedRef)) continue;
        if (g_vehSpawnOld)
        {
            sp.respawnClock += deltaSec;
            if (sp.respawnClock < sp.spawnTime) continue;
        }
        else
        {
            if (!sp.spawnTrigger)
            {
                sp.spawnTrigger = true;
                sp.respawnClock = fmaxf(0.0f, sp.spawnTime);
            }
            sp.respawnClock -= deltaSec;
            if (sp.respawnClock > 0.0f) continue;
        }
        const int want = freeSlot;
        VehicleState& v = g_vehicles[(size_t)want];
        if (v.placedIndex >= placedRef.size()) continue;
        auto dit = g_vehicleClassDefs.find(v.cls);
        v.alive = true; v.lastHitBy = -2; v.pilot = -1; v.decaying = false; v.enemyIdleSec = 0.0f;
        if (!placedRef[v.placedIndex].instName.empty() && strcasecmp(placedRef[v.placedIndex].instName.c_str(), sp.name.c_str()) != 0)
            CampFireObjectInit(placedRef[v.placedIndex].instName);
        CampFireObjectInit(sp.name);
        v.emptySec = 0.0f; v.emptyExpire = 0.0f;
        v.flySpeed = v.pitchVel = 0.0f; v.flying = false; v.landing = false; v.takeoffT = 0.0f; v.driveVelX = v.driveVelZ = 0.0f;
        for (int g = 0; g < MAX_GUN_SEATS; ++g)
        {
            v.gunner[g] = -1; v.gunPitch[g] = 0.0f;
            v.gunYaw[g] = (dit != g_vehicleClassDefs.end() && (size_t)g < dit->second.gunSeats.size()) ? dit->second.gunSeats[(size_t)g].RestYawRad() : 0.0f;
        }
        v.team = owner; v.awake = true; v.settleSec = 0.0f;
        v.hitPoints = (dit != g_vehicleClassDefs.end()) ? dit->second.maxHealth : 1000.0f;
        placedRef[v.placedIndex].position = sp.position;
        placedRef[v.placedIndex].rotation = sp.rotation;
        placedRef[v.placedIndex].position.m_Y += v.landedH;
        v.yaw = 2.0f * atan2f(sp.rotation.m_Y, sp.rotation.m_W) + 3.14159265f;
        v.driveVelX = v.driveVelZ = v.liftVelY = v.turnVel = v.tiltPitch = v.tiltRoll = v.aimPitch = 0.0f;
        v.flySpeed = v.pitchVel = 0.0f; v.flying = false; v.takeoffT = 0.0f;
        v.flyBasisOk = false; v.flyState = 0; v.flyFrac = 0.0f; v.flyCmdSpeed = 0.0f; v.flyTiltP = v.flyTiltR = 0.0f;
        v.boostEnergy = (dit != g_vehicleClassDefs.end()) ? dit->second.energyBar : 0.0f;
        sp.active = want;
        sp.respawnClock = 0.0f;
        sp.spawnTrigger = false;
        RespawnNoteVehicleSpawned(want);
        AiBoardNoteSpawn(want);
        checkpointf("M432 vehicle SPAWNED: #%d \"%s\" team %d at %s", want, v.cls.c_str(), v.team, sp.name.c_str());
    }
}

Vector4 VehicleYawQuat(float yaw)
{
    const float h = (yaw - 3.14159265f) * 0.5f;
    return Vector4(0.0f, sinf(h), 0.0f, cosf(h));
}

void CapResolvedVelocity(float& vx, float& vz, float wantX, float wantZ, float topSpeed)
{
    const float cap = fmaxf(sqrtf(wantX * wantX + wantZ * wantZ), topSpeed);
    const float sp = sqrtf(vx * vx + vz * vz);
    if (sp > cap && sp > 0.001f) { vx *= cap / sp; vz *= cap / sp; }
}

bool g_hoverCapOldDbg = false;
void DriveHoverVehicle(size_t vi, float moveX, float moveY, float turnIn, float pitchIn, bool boost, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    if (vi >= g_vehicles.size() || dt <= 0.0f) return;
    VehicleState& v = g_vehicles[vi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end() || v.placedIndex >= placedRef.size()) return;
    const VehicleClassDef& d = dit->second;
    PlacedInstance& pi = placedRef[v.placedIndex];
    const float DEG2RAD = 3.14159265f / 180.0f;

    const float speed = sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
    const float rate = (speed < 0.5f && d.spinRate > 0.0f) ? d.spinRate : d.turnRate;
    const float k = (d.turnFilter > 0.0f) ? fminf(1.0f, d.turnFilter * dt) : 1.0f;
    v.turnVel += (turnIn * rate - v.turnVel) * k;
    v.yaw += v.turnVel * dt;
    const float pRate = (d.pitchRate > 0.0f) ? d.pitchRate : 1.0f;
    v.aimPitch += pitchIn * pRate * dt;
    if ((int)(&v - &g_vehicles[0]) == g_playerVehicle) v.aimPitch += g_vehGyroPitch;
    v.aimPitch = fmaxf(d.pitchLimitMin * DEG2RAD, fminf(d.pitchLimitMax * DEG2RAD, v.aimPitch));

    v.throttleIn = moveY;
    const Vector3 f = GetForward(v.yaw, 0.0f), r = GetRight(v.yaw);
    float vf = v.driveVelX * f.m_X + v.driveVelZ * f.m_Z;
    float vr = v.driveVelX * r.m_X + v.driveVelZ * r.m_Z;
    float fwdMax = d.forwardSpeed, accel = d.acceleration;
    if (boost && moveY > 0.1f && d.boostSpeed > 0.0f && v.boostEnergy > 0.0f)
    {
        fwdMax = d.boostSpeed; accel = d.acceleration;
        v.boostEnergy = fmaxf(0.0f, v.boostEnergy - d.energyBoostDrain * dt);
    }
    else v.boostEnergy = fminf(d.energyBar, v.boostEnergy + d.energyAutoRestore * dt);
    auto approach = [dt](float cur, float want, float up, float down) {
        const bool speedingUp = (want * cur >= 0.0f) && fabsf(want) > fabsf(cur);
        const float step = (speedingUp ? up : down) * dt;
        return (want > cur) ? fminf(want, cur + step) : fmaxf(want, cur - step);
    };
    vf = approach(vf, moveY >= 0.0f ? moveY * fwdMax : moveY * d.reverseSpeed, accel, d.deceleration);
    vr = approach(vr, moveX * d.strafeSpeed, d.acceleration, fabsf(moveX) > 0.05f ? d.deceleration : fmaxf(d.traction, d.deceleration));
    v.driveVelX = f.m_X * vf + r.m_X * vr;
    v.driveVelZ = f.m_Z * vf + r.m_Z * vr;

    v.reqSpeed = sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
    const Vector3 pos = pi.position;
    Vector3 np(pos.m_X + v.driveVelX * dt, pos.m_Y, pos.m_Z + v.driveVelZ * dt);
    g_collideAsVehicle = true;
    ResolveSoldierCollision(np, pos.m_Y + 0.5f, pos.m_Y + 3.0f, uniqueModels, placedRef, nullptr, v.placedIndex, d.hullRadius, 0.5f);
    g_collideAsVehicle = false;
    {
        float g0 = 0.0f, g1 = 0.0f; Vector3 n0, n1;
        const float hd = sqrtf((np.m_X - pos.m_X) * (np.m_X - pos.m_X) + (np.m_Z - pos.m_Z) * (np.m_Z - pos.m_Z));
        if (hd > 0.001f
            && GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, pos.m_X, pos.m_Y + 2.0f, pos.m_Z, v.groundHint, g0, n0, v.placedIndex)
            && GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, np.m_X, pos.m_Y + 2.0f, np.m_Z, v.groundHint, g1, n1, v.placedIndex)
            && g1 - g0 > 0.15f && (g1 - g0) > hd * 0.85f)
        { np.m_X = pos.m_X; np.m_Z = pos.m_Z; }
    }
    {
        const float wantVX = v.driveVelX, wantVZ = v.driveVelZ;
        v.driveVelX = (np.m_X - pos.m_X) / dt;
        v.driveVelZ = (np.m_Z - pos.m_Z) / dt;
        const float rawSp = sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
        if (g_hoverCapOldDbg)
            CapResolvedVelocity(v.driveVelX, v.driveVelZ, wantVX, wantVZ, fmaxf(d.forwardSpeed, d.boostSpeed));
        else
        {
            const Vector3 bf = GetForward(v.yaw, 0.0f), br = GetRight(v.yaw);
            float rvf = v.driveVelX * bf.m_X + v.driveVelZ * bf.m_Z;
            float rvr = v.driveVelX * br.m_X + v.driveVelZ * br.m_Z;
            rvf = fmaxf(-d.reverseSpeed, fminf(fwdMax, rvf));
            rvr = fmaxf(-d.strafeSpeed, fminf(d.strafeSpeed, rvr));
            v.driveVelX = bf.m_X * rvf + br.m_X * rvr;
            v.driveVelZ = bf.m_Z * rvf + br.m_Z * rvr;
        }
        v.pushGain = rawSp - v.reqSpeed;
    }

    const Vector4 qYaw = VehicleYawQuat(v.yaw);
    float sum = 0.0f, fH = 0.0f, bH = 0.0f, lH = 0.0f, rH = 0.0f, fZ = 0.0f, bZ = 0.0f, lX = 0.0f, rX = 0.0f;
    int n = 0, nf = 0, nb = 0, nl = 0, nr = 0;
    for (const VehicleSpring& sp : d.springs)
    {
        const Vector3 o = QuatRotateVector(qYaw, Vector3(sp.x, 0.0f, sp.z));
        float gy = np.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f);
        if (!GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, np.m_X + o.m_X, np.m_Y + 2.0f, np.m_Z + o.m_Z,
                                       v.groundHint, gy, gn, v.placedIndex)) continue;
        const float h = gy + (sp.radius - sp.y);
        sum += h; ++n;
        if (sp.z > 0.1f) { fH += gy; fZ += sp.z; ++nf; } else if (sp.z < -0.1f) { bH += gy; bZ += sp.z; ++nb; }
        if (sp.x > 0.1f) { rH += gy; rX += sp.x; ++nr; } else if (sp.x < -0.1f) { lH += gy; lX += sp.x; ++nl; }
    }
    float targetY = np.m_Y;
    if (n > 0) targetY = sum / (float)n;
    else
    {
        float gy = np.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f);
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, np.m_X, np.m_Y + 2.0f, np.m_Z, v.groundHint, gy, gn, v.placedIndex))
            targetY = gy + d.setAltitude;
    }
    const float err = targetY - np.m_Y;
    if (err < -0.6f) v.liftVelY -= 9.81f * d.gravityScale * dt;
    else             v.liftVelY += (d.liftSpring * err - d.liftDamp * v.liftVelY) * dt;
    np.m_Y += v.liftVelY * dt;
    if (np.m_Y < targetY - 1.0f) { np.m_Y = targetY - 1.0f; v.liftVelY = 0.0f; }

    float wantPitch = 0.0f, wantRoll = 0.0f;
    if (nf > 0 && nb > 0) wantPitch = atan2f(fH / nf - bH / nb, fmaxf(0.5f, fZ / nf - bZ / nb));
    if (nr > 0 && nl > 0) wantRoll  = atan2f(rH / nr - lH / nl, fmaxf(0.5f, rX / nr - lX / nl));
    const float lk = fminf(1.0f, fmaxf(1.0f, d.liftSpring) * dt);
    v.tiltPitch += (wantPitch - v.tiltPitch) * lk;
    v.tiltRoll  += (wantRoll  - v.tiltRoll)  * lk;

    pi.position = np;
    const Vector4 qPitch(sinf(-v.tiltPitch * 0.5f), 0.0f, 0.0f, cosf(-v.tiltPitch * 0.5f));
    const Vector4 qRoll(0.0f, 0.0f, sinf(v.tiltRoll * 0.5f), cosf(v.tiltRoll * 0.5f));
    pi.rotation = QuatMultiply(qYaw, QuatMultiply(qPitch, qRoll));
}
