
bool FireRayHitAIUnit(const Vector3& origin, const Vector3& dir, float maxRange,
    std::vector<PlacedInstance>& placedRef, size_t& outAIUnitIndex, float& outHitDist, bool& outHeadshot,
    size_t skipAIUnitIndex);
void ApplyDamageToAIUnit(size_t aiUnitIndex, float damage, std::vector<PlacedInstance>& placedRef);

static const float THROWN_FLIGHT_SAFETY_SEC = 10.0f;
static const float GRENADE_CONTACT_FUSE_SEC = 2.4f;
static bool g_grenStickNoFuseDbg = false;

bool FireRayHitPlayer(const Vector3& origin, const Vector3& dir, float maxRange,
    const Vector3& playerPos, float& outHitDist, bool& outHeadshot);
void CutTracerBySerial(uint32_t serial, const Vector3& at);
std::vector<ActiveOrdnance> g_activeOrdnance;
static void OrdTraceRemoved(const ActiveOrdnance& o, const char* why)
{
    if (o.weaponIndex < 0 || (size_t)o.weaponIndex >= g_weaponTable.size()) return;
    if (g_weaponTable[(size_t)o.weaponIndex].name.find("timebomb") == std::string::npos) return;
    checkpointf("ORDTRACE timebomb id %u removed: %s (stuck %d, visualOnly %d, fuse %.2f, health %.0f, at %.1f,%.1f,%.1f)",
                (unsigned)o.id, why, (int)o.stuck, (int)o.visualOnly, o.lifeRemaining, o.health,
                o.pos.m_X, o.pos.m_Y, o.pos.m_Z);
}
static uint32_t g_grnTraceId = 0;
static bool OrdnancePosById(uint32_t id, float out[3])
{
    for (const ActiveOrdnance& o : g_activeOrdnance)
        if (o.id == id) { out[0] = o.pos.m_X; out[1] = o.pos.m_Y; out[2] = o.pos.m_Z; return true; }
    return false;
}

int CollectTracerLights(float out[][8], int maxN);
struct TerrLight { float pos[3]; float r; float col[3]; float score; };
static std::vector<TerrLight> g_terrLights;
static void UpdateDynLights(float dt, const Vector3& cam)
{
    struct Cand { float pos[4]; float col[4]; float score; };
    Cand best[DYN_LIGHTS]; int n = 0;
    g_terrLights.clear();
    auto offer = [&](const Vector3& p, float radius, float r, float g, float b, float raw = 1.0f)
    {
        {
            const float ex = p.m_X - cam.m_X, ey = p.m_Y - cam.m_Y, ez = p.m_Z - cam.m_Z;
            const float tr = r * raw, tg = g * raw, tb = b * raw;
            const float lum = 0.3f * tr + 0.45f * tg + 0.25f * tb;
            if (radius > 0.0f && lum > 0.0f)
                g_terrLights.push_back(TerrLight{ { p.m_X, p.m_Y, p.m_Z }, radius, { tr, tg, tb }, lum / fmaxf(1.0f, (ex * ex + ey * ey + ez * ez) / 3600.0f) });
        }
        const float dx = p.m_X - cam.m_X, dy = p.m_Y - cam.m_Y, dz = p.m_Z - cam.m_Z;
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        const float score = (r + g + b) * radius / fmaxf(1.0f, d);
        if (d > 120.0f + radius) return;
        Cand c{ { p.m_X, p.m_Y, p.m_Z, radius }, { r, g, b, 1.0f }, score };
        if (n < DYN_LIGHTS) { best[n++] = c; return; }
        int w = 0; for (int i = 1; i < n; ++i) if (best[i].score < best[w].score) w = i;
        if (score > best[w].score) best[w] = c;
    };
    for (size_t i = 0; i < g_dynLights.size(); )
    {
        DynLight& L = g_dynLights[i];
        L.age += dt;
        if (L.age >= L.life) { g_dynLights.erase(g_dynLights.begin() + (long)i); continue; }
        const float k = 1.0f - L.age / L.life;
        offer(L.pos, L.radius, L.r * k, L.g * k, L.b * k, L.raw);
        ++i;
    }
    for (const ActiveOrdnance& o : g_activeOrdnance)
    {
        if ((size_t)o.weaponIndex >= g_weaponTable.size()) continue;
        const WeaponStats& w = g_weaponTable[(size_t)o.weaponIndex];
        if (w.ordLightRadius <= 0.0f || w.ordLightColor[3] <= 0.0f) continue;
        const float a = w.ordLightColor[3] / 255.0f;
        offer(Vector3(o.pos.m_X, o.pos.m_Y + 0.5f, o.pos.m_Z)  , w.ordLightRadius, w.ordLightColor[0] / 255.0f * a, w.ordLightColor[1] / 255.0f * a, w.ordLightColor[2] / 255.0f * a, 1.0f / a);
    }
    {
        struct LC { const LevelOmniLight* L; float score; float d; };
        std::vector<LC> cand;
        cand.reserve(g_levelOmniLights.size());
        for (const LevelOmniLight& L : g_levelOmniLights)
        {
            const float dx = L.pos.m_X - cam.m_X, dy = L.pos.m_Y - cam.m_Y, dz = L.pos.m_Z - cam.m_Z;
            const float d = sqrtf(dx * dx + dy * dy + dz * dz);
            const float lum = 0.3f * L.r + 0.45f * L.g + 0.25f * L.b;
            const float nearW = fminf(1.0f, (L.radius * L.radius) / fmaxf(4.0f * d * d, 0.0001f));
            cand.push_back(LC{ &L, lum * nearW / fmaxf(1.0f, (d * d) / 3600.0f), d });
        }
        std::stable_sort(cand.begin(), cand.end(), [](const LC& a, const LC& b) { return a.score > b.score; });
        for (int i = 0; i < LVL_LIGHTS; ++i)
        {
            const bool on = (size_t)i < cand.size() && cand[(size_t)i].d < cand[(size_t)i].L->radius;
            for (int j = 0; j < 4; ++j) { g_lvlWorld[i][j] = 0.0f; g_lvlCol[i][j] = 0.0f; }
            if (!on) continue;
            const LevelOmniLight& L = *cand[(size_t)i].L;
            g_lvlWorld[i][0] = L.pos.m_X; g_lvlWorld[i][1] = L.pos.m_Y; g_lvlWorld[i][2] = L.pos.m_Z; g_lvlWorld[i][3] = L.radius;
            g_lvlCol[i][0] = L.r; g_lvlCol[i][1] = L.g; g_lvlCol[i][2] = L.b;
        }
    }
    {
        static float s_tl[48][8];
        const int nt = CollectTracerLights(s_tl, 48);
        for (int i = 0; i < nt; ++i) offer(Vector3(s_tl[i][0], s_tl[i][1], s_tl[i][2]), s_tl[i][3], s_tl[i][4], s_tl[i][5], s_tl[i][6], s_tl[i][7]);
    }
    if (g_cpHoloEnabled && g_cpHolo.read && g_cpHolo.lightRadius > 0.0f && g_cpHolo.lightI > 0.0f)
        for (size_t i = 0; i < g_commandPosts.size(); ++i)
        {
            const float on = CpHoloOnFraction(i) * g_cpHolo.lightI;
            if (on <= 0.0f) continue;
            float c[3]; CpHoloColour(g_commandPosts[i].team, c);
            const Vector3& p = g_commandPosts[i].position;
            offer(Vector3(p.m_X, p.m_Y + g_cpHolo.height, p.m_Z), g_cpHolo.lightRadius, c[0] * on, c[1] * on, c[2] * on);
        }
    for (int i = 0; i < DYN_LIGHTS; ++i)
    {
        for (int j = 0; j < 4; ++j) { g_dynWorld[i][j] = (i < n) ? best[i].pos[j] : 0.0f; g_dynCol[i][j] = (i < n) ? best[i].col[j] : 0.0f; }
    }
    std::sort(g_terrLights.begin(), g_terrLights.end(), [](const TerrLight& a, const TerrLight& b) { return a.score > b.score; });
}
static uint32_t g_nextOrdnanceId = 1;

static const size_t MAX_ACTIVE_ORDNANCE = 64;
static bool g_ordPoolOldDbg = false;
static unsigned g_ordEvictions = 0;
static unsigned g_ordDetonations = 0;
static size_t g_ordPeak = 0;

static void FlagNearbyMinesForChainReaction(const Vector3& centre, float radiusSq)
{
    for (ActiveOrdnance& co : g_activeOrdnance)
    {
        if (!co.stuck || co.pendingChainDetonate) continue;
        if (co.weaponIndex < 0 || (size_t)co.weaponIndex >= g_weaponTable.size()) continue;
        const WeaponStats& cw = g_weaponTable[(size_t)co.weaponIndex];
        if (!cw.triggerContact || !cw.explTrigger.valid) continue;
        const float cx = co.pos.m_X - centre.m_X, cy = co.pos.m_Y - centre.m_Y, cz = co.pos.m_Z - centre.m_Z;
        if (cx*cx + cy*cy + cz*cz <= radiusSq) co.pendingChainDetonate = true;
    }
}

static uint32_t SpawnRealOrdnance(const Vector3& origin, const Vector3& dir, int weaponIndex,
                              bool fromPlayer, size_t ownerAiIndex, float chargeStrength)
{
    if (weaponIndex < 0 || (size_t)weaponIndex >= g_weaponTable.size()) return 0;
    if (fromPlayer) g_playerFiredSince = true;
    else if (ownerAiIndex < g_aiUnits.size()) g_aiUnits[ownerAiIndex].firedSinceThink = true;
    const WeaponStats& w = g_weaponTable[(size_t)weaponIndex];
    if (g_ordPoolOldDbg && g_activeOrdnance.size() >= MAX_ACTIVE_ORDNANCE)
    {
        const ActiveOrdnance& old = g_activeOrdnance.front();
        const char* oldName = (old.weaponIndex >= 0 && (size_t)old.weaponIndex < g_weaponTable.size())
                            ? g_weaponTable[(size_t)old.weaponIndex].name.c_str() : "?";
        ++g_ordEvictions;
        if (g_ordEvictions <= 20)
            checkpointf("ORD POOL full (%u): evicting live id %u \"%s\" (stuck %d, fuse %.2fs left) for \"%s\"",
                        (unsigned)g_activeOrdnance.size(), (unsigned)old.id, oldName, (int)old.stuck,
                        old.lifeRemaining, w.name.c_str());
        g_activeOrdnance.erase(g_activeOrdnance.begin());
    }

    ActiveOrdnance o;
    o.id = g_nextOrdnanceId++;
    o.health = w.ordMaxHealth;
    o.pos = origin;
    float vel = w.boltVelocity;
    if (w.hasNextCharge && w.nextChargeVelocity > 0.0f && chargeStrength > 0.0f)
    {
        const float t = (w.nextChargeLevel > 0.0001f)
                      ? fminf(1.0f, chargeStrength / w.nextChargeLevel) : 1.0f;
        vel = w.boltVelocity + (w.nextChargeVelocity - w.boltVelocity) * t;
    }
    if (w.ordAcceleration > 0.0f && w.ordMinSpeed > 0.0f) vel = w.ordMinSpeed;
    if (w.isDispenserToss)
    {
        static const float INTERIM_TOSS_BASE_VELOCITY = 6.0f;
        vel = INTERIM_TOSS_BASE_VELOCITY * w.maxStrength;
    }
    o.vel = Vector3(dir.m_X * vel, dir.m_Y * vel, dir.m_Z * vel);
    o.gravity = w.ordGravity;
    o.accel = w.ordAcceleration;
    o.maxSpeed = w.boltVelocity;
    if (w.isDispenserToss)
    {
        o.maxSpeed = vel; o.accel = 0.0f;
        if (o.gravity <= 0.0f) o.gravity = 1.0f;
    }
    o.rebound = w.ordRebound;
    o.friction = w.ordFriction;
    o.bf2Sticky = (w.ordClassLabel == "sticky" || w.ordClassLabel == "grenade") && !w.isDetonatorType;
    o.stickTerrain = w.ordStickTerrain;
    o.stickBuilding = w.ordStickBuilding;
    o.stickPerson = w.ordStickPerson;
    o.stickVehicle = w.ordStickVehicle;
    o.isThrown = w.ordIsThrown;
    if (o.isThrown)
    {
        o.flightCap = THROWN_FLIGHT_SAFETY_SEC;
        o.lifeRemaining = o.flightCap;
    }
    if (!o.isThrown)
        o.lifeRemaining = (w.ordLifeSpan > 0.0001f)
                        ? w.ordLifeSpan
                        : ((vel > 0.1f) ? (w.maxRange / vel) : 1.0f);
    o.weaponIndex = weaponIndex;
    o.fromPlayer = fromPlayer;
    o.ownerAiIndex = ownerAiIndex;
    o.chargeStrength = chargeStrength;

    checkpointf("M195 ord spawn: \"%s\" thrown=%d at (%.1f,%.1f,%.1f) dir(%.2f,%.2f,%.2f) vel=%.0f life=%.2f",
        w.name.c_str(), (int)o.isThrown, origin.m_X, origin.m_Y, origin.m_Z,
        dir.m_X, dir.m_Y, dir.m_Z, vel, o.lifeRemaining);
    if (JetRocketTrace() && (w.hasExplosion || w.ordIsThrown))
        checkpointf("JETROCKET spawn t=%.3f id=%u \"%s\" fromPlayer=%d ownerAi=%u at (%.1f,%.1f,%.1f) vel=%.1f life=%.2f",
                    MissionClockSec(), (unsigned)o.id, w.name.c_str(), (int)fromPlayer, (unsigned)ownerAiIndex,
                    origin.m_X, origin.m_Y, origin.m_Z, vel, o.lifeRemaining);

    const uint32_t newId = o.id;
    g_activeOrdnance.push_back(o);
    if (g_activeOrdnance.size() > g_ordPeak) g_ordPeak = g_activeOrdnance.size();
    SpawnEffectAttached(w.ordTrailEffect, origin, newId);
    return newId;
}

static void EndRemoteDroid(std::vector<PlacedInstance>& placedRef, bool destroyed)
{
    if (!g_remoteDroid.active) return;
    if (g_remoteDroid.placedIndex >= 0 && (size_t)g_remoteDroid.placedIndex < placedRef.size())
    {
        placedRef[(size_t)g_remoteDroid.placedIndex].team = -1;
        placedRef[(size_t)g_remoteDroid.placedIndex].position.m_Y -= 1000.0f;
    }
    checkpointf("REMOTE DROID %s at (%.1f,%.1f,%.1f)", destroyed ? "DESTROYED" : "returned",
                g_remoteDroid.pos.m_X, g_remoteDroid.pos.m_Y, g_remoteDroid.pos.m_Z);
    g_remoteDroid.active = false;
}

static bool DeployRemoteDroid(const WeaponStats& ow, const Vector3& eye, float soldierYaw, const Vector3& soldierPos,
                              int team, const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                              std::vector<PlacedInstance>& placedRef)
{
    size_t mi = SIZE_MAX;
    for (size_t i = 0; i < uniqueModels.size(); ++i)
        if (uniqueModels[i].debugName == "com_weap_probedroid") { mi = i; break; }
    if (mi == SIZE_MAX) { checkpoint("REMOTE DROID: com_weap_probedroid model not loaded - not deployed"); return false; }
    if (g_remoteDroid.active) EndRemoteDroid(placedRef, false);
    const Vector3 dir = GetForward(soldierYaw, 0.0f);
    Vector3 p(eye.m_X + dir.m_X * 1.8f, eye.m_Y - 0.2f, eye.m_Z + dir.m_Z * 1.8f);
    float gy = p.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
    if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, p.m_X, p.m_Y + 0.5f, p.m_Z, hint, gy, gn) && p.m_Y < gy + 0.6f)
        p.m_Y = gy + 0.6f;
    PlacedInstance pi;
    pi.modelIndex = mi; pi.position = p; pi.rotation = ModelQuatFromFacingYaw(soldierYaw);
    pi.team = team; pi.isVehicle = false;
    placedRef.push_back(pi);
    g_remoteDroid = RemoteDroidState();
    g_remoteDroid.active = true; g_remoteDroid.placedIndex = (int)placedRef.size() - 1;
    g_remoteDroid.pos = p; g_remoteDroid.yaw = soldierYaw; g_remoteDroid.pitch = 0.0f;
    g_remoteDroid.team = team; g_remoteDroid.weaponClass = ow.name;
    g_remoteDroid.soldierPos = soldierPos; g_remoteDroid.soldierYaw = soldierYaw;
    auto bit = g_remoteBlaster.find(ow.name); if (bit != g_remoteBlaster.end()) g_remoteDroid.blaster = bit->second;
    auto dit = g_remoteDestruct.find(ow.name); if (dit != g_remoteDestruct.end()) g_remoteDroid.destruct = dit->second;
    checkpointf("REMOTE DROID deployed from \"%s\" at (%.1f,%.1f,%.1f) - blaster %d destruct %d",
                ow.name.c_str(), p.m_X, p.m_Y, p.m_Z, g_remoteDroid.blaster, g_remoteDroid.destruct);
    return true;
}

static void UpdateRemoteDroid(float dt, float moveX, float moveY, float lookX, float lookY, unsigned buttons, bool soldierDying,
                              const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                              std::vector<PlacedInstance>& placedRef, Vector3& camPos, float& camYaw, float& camPitch)
{
    if (!g_remoteDroid.active) return;
    if (g_remoteDroid.placedIndex < 0 || (size_t)g_remoteDroid.placedIndex >= placedRef.size()) { g_remoteDroid.active = false; return; }
    if (soldierDying) { EndRemoteDroid(placedRef, false); return; }
    g_remoteDroid.yaw += lookX * 1.5f * dt;
    g_remoteDroid.pitch = fmaxf(-1.05f, fminf(1.05f, g_remoteDroid.pitch + lookY * 2.0f * dt));
    const float len = sqrtf(moveX * moveX + moveY * moveY);
    const Vector3 fwd = GetForward(g_remoteDroid.yaw, 0.0f), rgt = GetRight(g_remoteDroid.yaw);
    float vx = 0.0f, vz = 0.0f;
    if (len > 0.01f)
    {
        const float k = 3.5f * fminf(1.0f, len) / len;
        vx = (fwd.m_X * moveY + rgt.m_X * moveX) * k;
        vz = (fwd.m_Z * moveY + rgt.m_Z * moveX) * k;
    }
    {
        const float sl = sqrtf(vx * vx + vz * vz) * dt;
        float hd = 0.0f; Vector3 hp;
        const bool blocked = sl > 1e-4f && FireRayHitTest(g_remoteDroid.pos, Vector3(vx * dt / sl, 0.0f, vz * dt / sl), sl + 0.4f,
                                                          uniqueModels, placedRef, hd, hp, (size_t)g_remoteDroid.placedIndex);
        if (!blocked) { g_remoteDroid.pos.m_X += vx * dt; g_remoteDroid.pos.m_Z += vz * dt; }
    }
    float gy = g_remoteDroid.pos.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
    if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, g_remoteDroid.pos.m_X, g_remoteDroid.pos.m_Y + 0.5f,
                                  g_remoteDroid.pos.m_Z, hint, gy, gn))
        g_remoteDroid.pos.m_Y += ((gy + 2.0f) - g_remoteDroid.pos.m_Y) * fminf(1.0f, 4.0f * dt);
    if (g_mapBoundsValid)
    {
        const float m = 6.0f;
        g_remoteDroid.pos.m_X = fmaxf(g_mapMinX + m, fminf(g_mapMinX + g_mapSizeX - m, g_remoteDroid.pos.m_X));
        g_remoteDroid.pos.m_Z = fmaxf(g_mapMinZ + m, fminf(g_mapMinZ + g_mapSizeZ - m, g_remoteDroid.pos.m_Z));
    }
    PlacedInstance& dp = placedRef[(size_t)g_remoteDroid.placedIndex];
    dp.position = g_remoteDroid.pos; dp.rotation = ModelQuatFromFacingYaw(g_remoteDroid.yaw); dp.team = g_remoteDroid.team;
    g_remoteDroid.fireCooldown = fmaxf(0.0f, g_remoteDroid.fireCooldown - dt);
    const Vector3 aim = GetForward(g_remoteDroid.yaw, g_remoteDroid.pitch);
    if ((buttons & SCE_CTRL_RTRIGGER) && g_remoteDroid.fireCooldown <= 0.0f && g_remoteDroid.blaster >= 0
        && (size_t)g_remoteDroid.blaster < g_weaponTable.size())
    {
        SpawnRealOrdnance(Vector3(g_remoteDroid.pos.m_X, g_remoteDroid.pos.m_Y + 0.2f, g_remoteDroid.pos.m_Z), aim,
                          g_remoteDroid.blaster,  true, SIZE_MAX, 0.0f);
        g_remoteDroid.fireCooldown = fmaxf(0.1f, g_weaponTable[(size_t)g_remoteDroid.blaster].shotDelay);
    }
    if ((buttons & SCE_CTRL_SQUARE) && g_remoteDroid.destruct >= 0 && (size_t)g_remoteDroid.destruct < g_weaponTable.size())
    {
        g_blastByPlayer = true;
        ApplyRealExplosion(g_remoteDroid.pos, g_weaponTable[(size_t)g_remoteDroid.destruct], placedRef, SIZE_MAX, false);
        g_blastByPlayer = false;
        EndRemoteDroid(placedRef, true);
        return;
    }
    if (buttons & SCE_CTRL_TRIANGLE) { EndRemoteDroid(placedRef, false); return; }
    camYaw = g_remoteDroid.yaw; camPitch = g_remoteDroid.pitch;
    {
        static const Vector3 kTC(0.0f, 0.5f, 0.0f), kTO(0.0f, -0.25f, 1.8f);
        const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
        camPos = Vector3(g_remoteDroid.pos.m_X + kTC.m_X - cf.m_X * kTO.m_Z + cr.m_X * kTO.m_X,
                         g_remoteDroid.pos.m_Y + kTC.m_Y + kTO.m_Y - cf.m_Y * kTO.m_Z,
                         g_remoteDroid.pos.m_Z + kTC.m_Z - cf.m_Z * kTO.m_Z + cr.m_Z * kTO.m_X);
        g_camTiltDeg = 5.0f;
    }
    float cgy = camPos.m_Y; Vector3 cgn(0.0f, 1.0f, 0.0f); uint32_t chint = 0;
    if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, camPos.m_X, camPos.m_Y + 0.5f, camPos.m_Z, chint, cgy, cgn)
        && camPos.m_Y < cgy + 0.4f) camPos.m_Y = cgy + 0.4f;
    static float s_rdl = 0.0f; s_rdl += dt;
    if (s_rdl > 1.0f)
    {
        s_rdl = 0.0f;
        checkpointf("REMOTE DROID at (%.1f,%.1f,%.1f) ground %.1f | camera y %.1f", g_remoteDroid.pos.m_X, g_remoteDroid.pos.m_Y,
                    g_remoteDroid.pos.m_Z, gy, camPos.m_Y);
    }
}

float MeleeSegSegDist2(const Vector3& p1, const Vector3& q1, const Vector3& p2, const Vector3& q2);
struct GuidedRocketState
{
    bool active = false, exploded = false;
    int weapon = -1, placedIndex = -1, team = 0;
    Vector3 pos; float yaw = 0.0f, pitch = 0.0f, speed = 0.0f, fuel = 0.0f, t = 0.0f, endT = 0.0f;
    int hits = 0;
    VehChaseCam cam;
};
static GuidedRocketState g_guided;
float g_guidedFovHDeg = 0.0f;
static bool GuidedOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "guidedold")) s = 1; } }
    return s == 1;
}
static bool LaunchGuidedRocket(int weaponIdx, const Vector3& origin, const Vector3& dir, int team,
                               const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    if (weaponIdx < 0 || (size_t)weaponIdx >= g_weaponTable.size() || g_guided.active) return false;
    const WeaponStats& w = g_weaponTable[(size_t)weaponIdx];
    size_t mi = SIZE_MAX;
    for (size_t i = 0; i < uniqueModels.size(); ++i) if (uniqueModels[i].debugName == w.gmGeometry) { mi = i; break; }
    g_guided = GuidedRocketState();
    g_guided.active = true; g_guided.weapon = weaponIdx; g_guided.team = team;
    g_guided.pos = origin; g_guided.yaw = atan2f(-dir.m_X, -dir.m_Z); g_guided.pitch = asinf(fmaxf(-1.0f, fminf(1.0f, dir.m_Y)));
    g_guided.speed = w.gmMidSpeed > 0.0f ? w.gmMidSpeed : w.gmMinSpeed; g_guided.fuel = w.gmEnergy > 0.0f ? w.gmEnergy : 200.0f;
    if (mi != SIZE_MAX)
    {
        PlacedInstance pi; pi.modelIndex = mi; pi.position = origin; pi.rotation = ModelQuatFromFacingYaw(g_guided.yaw); pi.team = team;
        placedRef.push_back(pi);
        g_guided.placedIndex = (int)placedRef.size() - 1;
    }
    checkpointf("GUIDED launch \"%s\" at (%.1f,%.1f,%.1f) yaw %.0f pitch %.0f, model \"%s\" %s, energy %.0f",
                w.name.c_str(), origin.m_X, origin.m_Y, origin.m_Z, g_guided.yaw * 57.2958f, g_guided.pitch * 57.2958f,
                w.gmGeometry.c_str(), mi != SIZE_MAX ? "drawn" : "NOT LOADED", g_guided.fuel);
    return true;
}
static void EndGuidedRocket(std::vector<PlacedInstance>& placedRef, const char* why)
{
    if (!g_guided.active || g_guided.exploded) return;
    const WeaponStats& w = g_weaponTable[(size_t)g_guided.weapon];
    const bool crit = w.gmBoostSpeed > 0.0f && g_guided.speed >= w.gmBoostExpThreshold * w.gmBoostSpeed && w.gmExpCritical.valid;
    const RealExplosion& rx = crit ? w.gmExpCritical : w.gmExpDestruct;
    if (rx.valid)
    {
        WeaponStats xw = w;
        xw.explImpact = rx; xw.explExpire = RealExplosion(); xw.hasExplosion = true;
        xw.explDamage = rx.damage; xw.explRadiusInner = rx.dmgRadiusInner; xw.explRadiusOuter = rx.dmgRadiusOuter;
        xw.explPersonScale = rx.personScale; xw.explDroidScale = rx.droidScale; xw.explVehicleScale = rx.vehicleScale;
        xw.explBuildingScale = rx.buildingScale; xw.explPush = rx.push; xw.explPushRadius = rx.pushRadiusOuter;
        g_blastByPlayer = true;
        ApplyRealExplosion(g_guided.pos, xw, placedRef, SIZE_MAX, false);
        g_blastByPlayer = false;
    }
    if (g_guided.placedIndex >= 0 && (size_t)g_guided.placedIndex < placedRef.size())
    {
        placedRef[(size_t)g_guided.placedIndex].team = -1;
        placedRef[(size_t)g_guided.placedIndex].position.m_Y -= 1000.0f;
    }
    checkpointf("GUIDED end (%s) after %.2f s at (%.1f,%.1f,%.1f) speed %.1f - %s explosion, %d direct hit(s), energy %.0f",
                why, g_guided.t, g_guided.pos.m_X, g_guided.pos.m_Y, g_guided.pos.m_Z, g_guided.speed,
                crit ? "critical" : "destruct", g_guided.hits, g_guided.fuel);
    g_guided.exploded = true; g_guided.endT = 0.0f;
}
static bool GuidedCamOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "guidedcamold")) s = 1; } }
    return s == 1;
}
static bool GuidedSteerTraceToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "guidedsteer")) s = 1; } }
    return s == 1;
}
static void UpdateGuidedRocket(float dt, float moveX, float moveY, float lookX, float lookY, unsigned buttons, bool soldierDying,
                               const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                               std::vector<PlacedInstance>& placedRef, Vector3& camPos, float& camYaw, float& camPitch)
{
    if (!g_guided.active) return;
    if (g_guided.weapon < 0 || (size_t)g_guided.weapon >= g_weaponTable.size()) { g_guided.active = false; return; }
    const WeaponStats& w = g_weaponTable[(size_t)g_guided.weapon];
    static float s_gcLog = 0.0f;
    auto camTrace = [&](float b, const Vector3& F, const Vector3& U)
    {
        if (!GuidedSteerTraceToken()) return;
        s_gcLog += dt;
        if (s_gcLog < 0.25f) return;
        s_gcLog = 0.0f;
        const Vector3 rel = Vec3Sub(g_guided.pos, camPos);
        checkpointf("GUIDED cam t %.2f yaw %.1f pitch %.1f speed %.1f lens %.1f b %.2f | camera (%.2f,%.2f,%.2f) "
                    "missile (%.2f,%.2f,%.2f) | behind %.2f above %.2f",
                    g_guided.t, g_guided.yaw * 57.29578f, g_guided.pitch * 57.29578f, g_guided.speed, g_guidedFovHDeg, b,
                    camPos.m_X, camPos.m_Y, camPos.m_Z, g_guided.pos.m_X, g_guided.pos.m_Y, g_guided.pos.m_Z,
                    Vec3Dot(rel, F), Vec3Dot(rel, U));
    };
    auto oldChase = [&]()
    {
        camYaw = g_guided.yaw; camPitch = g_guided.pitch;
        const Vector3 cf = GetForward(camYaw, camPitch);
        camPos = Vector3(g_guided.pos.m_X - cf.m_X * 9.0f, g_guided.pos.m_Y + 3.0f - cf.m_Y * 9.0f, g_guided.pos.m_Z - cf.m_Z * 9.0f);
        g_camTiltDeg = 0.0f;
        const Vector3 R = GetRight(g_guided.yaw);
        camTrace(0.0f, cf, V3Norm(Vec3Cross(R, cf)));
    };
    auto chase = [&]()
    {
        if (GuidedCamOldToken()) { oldChase(); return; }
        const Vector3 F = GetForward(g_guided.yaw, g_guided.pitch);
        const Vector3 R = GetRight(g_guided.yaw);
        const Vector3 U = V3Norm(Vec3Cross(R, F));
        const float top = fmaxf(w.gmMaxSpeed, w.gmBoostSpeed);
        const float b = top > 0.1f ? fmaxf(0.0f, fminf(1.0f, g_guided.speed / top)) : 0.0f;
        VcTrackIn in;
        in.center = Vec3Add(g_guided.pos, Vec3Add(Vec3Add(Vec3Scale(R, w.gmTrackCenter.m_X), Vec3Scale(U, w.gmTrackCenter.m_Y)),
                                                  Vec3Scale(F, w.gmTrackCenter.m_Z)));
        in.safe = Vec3Add(g_guided.pos, Vec3Add(Vec3Add(Vec3Scale(R, w.gmSafePoint.m_X), Vec3Scale(U, w.gmSafePoint.m_Y)),
                                                Vec3Scale(F, w.gmSafePoint.m_Z)));
        in.targetUp = U; in.aim = F;
        Vector3 off(w.gmCamOffMin.m_X * (1.0f - b) + w.gmCamOffMax.m_X * b,
                    w.gmCamOffMin.m_Y * (1.0f - b) + w.gmCamOffMax.m_Y * b,
                    w.gmCamOffMin.m_Z * (1.0f - b) + w.gmCamOffMax.m_Z * b);
        if (off.m_X == 0.0f && off.m_Y == 0.0f && off.m_Z == 0.0f) off = w.gmTrackOffset;
        in.offset = off;
        in.tilt = 0.087665f;
        in.aimTension = 3.4e38f;
        in.move[0] = in.move[1] = w.gmMoveTx;
        in.move[2] = w.gmMoveTyU; in.move[3] = w.gmMoveTyD;
        in.move[4] = in.move[5] = w.gmMoveTz;
        in.nearDist = 0.1f;
        const size_t ignore = g_guided.placedIndex >= 0 ? (size_t)g_guided.placedIndex : SIZE_MAX;
        auto ray = [&](const Vector3& a, const Vector3& c) -> float
        {
            const Vector3 d(c.m_X - a.m_X, c.m_Y - a.m_Y, c.m_Z - a.m_Z);
            const float len = sqrtf(Vec3Dot(d, d));
            if (len < 1e-5f) return 1.0f;
            const Vector3 n(d.m_X / len, d.m_Y / len, d.m_Z / len);
            float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
            if (FireRayHitTest(a, n, len, uniqueModels, placedRef, hd, hp, ignore, true, &hitPlaced))
                return fmaxf(0.0f, fminf(1.0f, hd / len));
            return 1.0f;
        };
        VcSetupCameraTrackMatrix(g_guided.cam, in, dt, ray);
        float cy = 0.0f, cp = 0.0f, cr = 0.0f;
        VcToYawPitchRoll(g_guided.cam.q, cy, cp, cr);
        camPos = g_guided.cam.pos; camYaw = cy; camPitch = cp;
        g_camRoll = cr; g_camRollAt = g_aiClock; g_camTiltDeg = 0.087665f * 57.29578f;
        g_guidedFovHDeg = (w.gmFovFx3 > 0.0f) ? w.gmThirdFov * (1.0f - b) + w.gmFovFx3 * b : w.gmThirdFov;
        camTrace(b, F, U);
    };
    if (g_guided.exploded)
    {
        g_guided.endT += dt;
        if (GuidedCamOldToken()) oldChase();
        else
        {
            const Vector3 F = GetForward(g_guided.yaw, g_guided.pitch);
            const Vector3 back(-F.m_X, -F.m_Y, -F.m_Z);
            const float behind = Vec3Dot(Vec3Sub(camPos, g_guided.pos), back);
            if (behind - w.gmDeathMinDist < 0.0f)
            {
                const float step = w.gmDeathPullSpeed * dt;
                float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
                const size_t ignore = g_guided.placedIndex >= 0 ? (size_t)g_guided.placedIndex : SIZE_MAX;
                const bool blocked = FireRayHitTest(camPos, back, step + 0.05f, uniqueModels, placedRef, hd, hp, ignore, true, &hitPlaced);
                camPos = Vec3Add(camPos, Vec3Scale(back, blocked ? fmaxf(0.0f, hd - 0.05f) : step));
            }
            g_camTiltDeg = 0.0f;
        }
        if (g_guided.endT >= w.gmDeathCamPause || soldierDying) { g_guided.active = false; g_guidedFovHDeg = 0.0f; checkpoint("GUIDED view back to the soldier"); }
        return;
    }
    g_guided.t += dt;
    if (soldierDying) { EndGuidedRocket(placedRef, "pilot died"); return; }
    if (buttons & (SCE_CTRL_TRIANGLE | SCE_CTRL_RTRIGGER)) { if (g_guided.t > 0.3f) { EndGuidedRocket(placedRef, "pilot left"); return; } }
    const bool boost = (buttons & SCE_CTRL_LTRIGGER) != 0 && w.gmBoostSpeed > 0.0f;
    g_guided.yaw += lookX * w.gmTurnRate * dt;
    g_guided.pitch = fmaxf(-1.4f, fminf(1.4f, g_guided.pitch + lookY * w.gmPitchRate * dt));
    const float cruise = moveY > 0.05f ? w.gmMidSpeed + (w.gmMaxSpeed - w.gmMidSpeed) * fminf(1.0f, moveY)
                       : moveY < -0.05f ? w.gmMidSpeed + (w.gmMinSpeed - w.gmMidSpeed) * fminf(1.0f, -moveY) : w.gmMidSpeed;
    const float want = boost ? w.gmBoostSpeed : cruise;
    const float acc = boost ? w.gmBoostAccel : w.gmAccel;
    if (g_guided.speed < want) g_guided.speed = fminf(want, g_guided.speed + acc * dt);
    else g_guided.speed = fmaxf(want, g_guided.speed - acc * dt);
    g_guided.fuel += (w.gmAutoRestore - (boost ? w.gmBoostDrain : 0.0f)) * dt;
    if (g_guided.fuel <= 0.0f) { g_guided.fuel = 0.0f; EndGuidedRocket(placedRef, "energy empty"); return; }
    const Vector3 dir = GetForward(g_guided.yaw, g_guided.pitch);
    const float step = g_guided.speed * dt;
    const Vector3 next(g_guided.pos.m_X + dir.m_X * step, g_guided.pos.m_Y + dir.m_Y * step, g_guided.pos.m_Z + dir.m_Z * step);
    float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
    bool contact = FireRayHitTest(g_guided.pos, dir, step + 0.5f, uniqueModels, placedRef, hd, hp,
                                  g_guided.placedIndex >= 0 ? (size_t)g_guided.placedIndex : SIZE_MAX, true, &hitPlaced);
    {
        float gy = next.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, next.m_X, next.m_Y + 0.5f, next.m_Z, hint, gy, gn) && next.m_Y < gy + 0.3f)
            contact = true;
    }
    float fBoost = 0.0f;
    if (w.gmBoostSpeed > w.gmMaxSpeed) fBoost = fmaxf(0.0f, fminf(1.0f, (g_guided.speed - w.gmMaxSpeed) / (w.gmBoostSpeed - w.gmMaxSpeed)));
    const float directDmg = (1.0f - fBoost) * w.gmDamage + w.gmDamageBoost * fBoost;
    for (size_t ai = 0; ai < g_aiUnits.size(); ++ai)
    {
        const AIUnitState& o = g_aiUnits[ai];
        if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& op = placedRef[o.placedIndex];
        if (op.team < 0 || op.inVehicle) continue;
        const Vector3 lo(op.position.m_X, op.position.m_Y + 0.4f, op.position.m_Z), hi(op.position.m_X, op.position.m_Y + 1.45f, op.position.m_Z);
        if (MeleeSegSegDist2(g_guided.pos, next, lo, hi) > 0.9f * 0.9f) continue;
        g_damageByPlayer = true; ApplyDamageToAIUnit(ai, directDmg, placedRef); g_damageByPlayer = false;
        if (IsHostile(g_guided.team, op.team)) PlayerHitMarker(op.team, false);
        ++g_guided.hits; contact = true;
        checkpointf("GUIDED direct hit AI %u \"%s\" for %.0f (boost %.2f)", (unsigned)ai, op.unitClass.c_str(), directDmg, fBoost);
        break;
    }
    if (!contact || g_guided.hits == 0)
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& v = g_vehicles[vi];
            if (!v.alive || v.placedIndex >= placedRef.size()) continue;
            auto dit = g_vehicleClassDefs.find(v.cls);
            const float r = (dit != g_vehicleClassDefs.end() ? dit->second.hullRadius : 2.0f) + 0.5f;
            const Vector3& vp = placedRef[v.placedIndex].position;
            if (MeleeSegSegDist2(g_guided.pos, next, vp, Vector3(vp.m_X, vp.m_Y + 1.0f, vp.m_Z)) > r * r) continue;
            ApplyDamageToVehicle(vi, directDmg, placedRef, w.name.c_str());
            ++g_guided.hits; contact = true;
            checkpointf("GUIDED direct hit vehicle #%u \"%s\" for %.0f (boost %.2f)", (unsigned)vi, v.cls.c_str(), directDmg, fBoost);
            break;
        }
    if (contact)
    {
        if (hd > 0.0f && hd < step + 0.5f) g_guided.pos = hp; else g_guided.pos = next;
        EndGuidedRocket(placedRef, "contact");
        chase();
        return;
    }
    g_guided.pos = next;
    if (g_guided.placedIndex >= 0 && (size_t)g_guided.placedIndex < placedRef.size())
    {
        PlacedInstance& gp = placedRef[(size_t)g_guided.placedIndex];
        gp.position = g_guided.pos;
        gp.rotation = QuatMultiply(ModelQuatFromFacingYaw(g_guided.yaw), Vector4(sinf(-0.5f * g_guided.pitch), 0.0f, 0.0f, cosf(-0.5f * g_guided.pitch)));
        gp.team = g_guided.team;
    }
    chase();
}

static void DeployAutoturret(const std::string& cls, const Vector3& at, int team, float yaw,
                             std::vector<PlacedInstance>& placedRef)
{
    auto dit = g_vehicleClassDefs.find(cls);
    if (dit == g_vehicleClassDefs.end()) { checkpointf("AUTOTURRET: class \"%s\" not parsed - pod lost", cls.c_str()); return; }
    if (g_autoturretModel == SIZE_MAX) { checkpoint("AUTOTURRET: com_weap_inf_dropturret model not loaded - pod lost"); return; }
    PlacedInstance pi;
    pi.modelIndex = g_autoturretModel; pi.position = at; pi.rotation = ModelQuatFromFacingYaw(yaw);
    pi.team = team; pi.isVehicle = true;
    placedRef.push_back(pi);
    VehicleState v;
    v.spawn = -1; v.team = team; v.cls = cls; v.placedIndex = placedRef.size() - 1;
    v.hitPoints = dit->second.maxHealth; v.alive = true; v.awake = true;
    v.isTurret = dit->second.isTurret; v.autoTurret = true; v.autoLifeSec = dit->second.lifeTime;
    v.yaw = yaw; v.boostEnergy = dit->second.energyBar;
    for (size_t g = 0; g < dit->second.gunSeats.size() && g < (size_t)MAX_GUN_SEATS; ++g) v.gunYaw[g] = dit->second.gunSeats[g].RestYawRad();
    g_vehicles.push_back(v);
    checkpointf("AUTOTURRET deployed \"%s\" team %d at (%.1f,%.1f,%.1f), health %.0f, %u gun seat(s)",
                cls.c_str(), team, at.m_X, at.m_Y, at.m_Z, dit->second.maxHealth, (unsigned)dit->second.gunSeats.size());
}

static void DetonateRealOrdnance(const ActiveOrdnance& o, bool impact,
                                 std::vector<PlacedInstance>& placedRef,
                                 const RealExplosion* forceExplosion = nullptr)
{
    if (o.weaponIndex < 0 || (size_t)o.weaponIndex >= g_weaponTable.size()) return;
    const WeaponStats& w = g_weaponTable[(size_t)o.weaponIndex];
    {
        auto at = g_autoturretClass.find(w.name);
        if (at != g_autoturretClass.end())
        {
            const int turretTeam = o.fromPlayer ? g_playerTeamForScripts : (o.ownerTeam >= 0 ? o.ownerTeam : 0);
            DeployAutoturret(at->second, o.pos, turretTeam, atan2f(-o.vel.m_X, -o.vel.m_Z), placedRef);
            return;
        }
    }
    const RealExplosion& rx = forceExplosion ? *forceExplosion : (impact ? w.explImpact : w.explExpire);
    if (!rx.valid)
    {
        return;
    }
    ++g_ordDetonations;
    if (JetRocketTrace())
        checkpointf("JETROCKET impact t=%.3f id=%u \"%s\" trigger=%s at (%.1f,%.1f,%.1f)",
                    MissionClockSec(), (unsigned)o.id, w.name.c_str(), impact ? "impact" : "expire",
                    o.pos.m_X, o.pos.m_Y, o.pos.m_Z);
    WeaponStats tmp = w;
    tmp.hasExplosion    = true;
    tmp.explDamage      = rx.damage;
    tmp.explRadiusInner = rx.dmgRadiusInner;
    tmp.explRadiusOuter = rx.dmgRadiusOuter;
    tmp.explPersonScale = rx.personScale;
    tmp.explDroidScale  = rx.droidScale;
    tmp.explVehicleScale = rx.vehicleScale;
    tmp.explBuildingScale = rx.buildingScale;
    tmp.explPush        = rx.push;
    tmp.explPushRadius  = rx.pushRadiusOuter;
    tmp.explImpact      = rx;
    tmp.explExpire      = RealExplosion();
    const bool excludePlayer = o.fromPlayer && w.triggerContact;
    g_blastByPlayer = o.fromPlayer;
    const uint64_t detT0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
    g_blastCreditTeam = o.creditTeam;
    ApplyRealExplosion(o.pos, tmp, placedRef, o.ownerAiIndex, excludePlayer);
    g_blastCreditTeam = 0;
    if (g_ordProf) { g_ordUs[3] += sceKernelGetProcessTimeWide() - detT0; ++g_ordDetN; }
    g_blastByPlayer = false;
}

static bool FireRayHitOrdnance(const Vector3& origin, const Vector3& dir, float maxRange,
    const std::vector<ModelData>& uniqueModels, size_t& outOrdIndex, float& outHitDist)
{
    outHitDist = maxRange;
    bool hitAnything = false;
    for (size_t oi = 0; oi < g_activeOrdnance.size(); ++oi)
    {
        const ActiveOrdnance& o = g_activeOrdnance[oi];
        if (!o.stuck || o.health < 0.0f) continue;
        float radius = 0.3f;
        if (o.weaponIndex >= 0 && (size_t)o.weaponIndex < g_weaponTable.size())
        {
            const size_t omi = g_weaponTable[(size_t)o.weaponIndex].ordModelIndex;
            if (omi != (size_t)-1 && omi < uniqueModels.size() && uniqueModels[omi].boundRadius > 0.001f)
                radius = uniqueModels[omi].boundRadius;
        }
        const float toX = o.pos.m_X - origin.m_X, toY = o.pos.m_Y - origin.m_Y, toZ = o.pos.m_Z - origin.m_Z;
        float t = toX*dir.m_X + toY*dir.m_Y + toZ*dir.m_Z;
        if (t < 0.0f) t = 0.0f;
        if (t > maxRange) t = maxRange;
        const float cx = origin.m_X + dir.m_X*t, cy = origin.m_Y + dir.m_Y*t, cz = origin.m_Z + dir.m_Z*t;
        const float dx = cx - o.pos.m_X, dy = cy - o.pos.m_Y, dz = cz - o.pos.m_Z;
        if (dx*dx + dy*dy + dz*dz > radius*radius) continue;
        if (t < outHitDist) { outHitDist = t; outOrdIndex = oi; hitAnything = true; }
    }
    return hitAnything;
}

static bool g_hullCollProbe = false;
static uint32_t g_hullRounds = 0, g_hullCross = 0, g_hullBlockedHull = 0, g_hullHitOther = 0;
static std::vector<size_t> g_hullPlaced;
static std::vector<std::vector<float>> g_hullTriBox;
static bool g_hullBuilt = false;
static void HullCollBuild(const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels)
{
    g_hullBuilt = true;
    g_hullPlaced.clear(); g_hullTriBox.clear();
    for (size_t i = 0; i < placed.size(); ++i)
    {
        if (placed[i].modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[placed[i].modelIndex];
        if (md.solidTris.empty()) continue;
        const std::string& n = md.debugName;
        if (n.find("fedcruiser") == std::string::npos && n.find("assultship") == std::string::npos
            && n.find("frigate") == std::string::npos) continue;
        std::vector<float> boxes; boxes.reserve(md.solidTris.size() * 6);
        for (const CollisionFloorTri& t : md.solidTris)
            boxes.insert(boxes.end(), { fminf(t.localA.m_X, fminf(t.localB.m_X, t.localC.m_X)), fminf(t.localA.m_Y, fminf(t.localB.m_Y, t.localC.m_Y)),
                                        fminf(t.localA.m_Z, fminf(t.localB.m_Z, t.localC.m_Z)), fmaxf(t.localA.m_X, fmaxf(t.localB.m_X, t.localC.m_X)),
                                        fmaxf(t.localA.m_Y, fmaxf(t.localB.m_Y, t.localC.m_Y)), fmaxf(t.localA.m_Z, fmaxf(t.localB.m_Z, t.localC.m_Z)) });
        g_hullPlaced.push_back(i); g_hullTriBox.push_back(std::move(boxes));
        checkpointf("HULLCOLL hull \"%s\" class \"%s\" model \"%s\": %u collision tri(s), %u circle(s), bound r %.1f at (%.1f,%.1f,%.1f)",
                    placed[i].instName.c_str(), placed[i].worldClass.c_str(), md.debugName.c_str(),
                    (unsigned)md.solidTris.size(), (unsigned)md.collisionCircles.size(), md.boundRadius,
                    placed[i].position.m_X, placed[i].position.m_Y, placed[i].position.m_Z);
    }
    checkpointf("HULLCOLL autotest: %u capital-ship hull instance(s) with collision", (unsigned)g_hullPlaced.size());
}
static void HullCollProbeRound(const Vector3& start, const Vector3& dir, float segLen,
                               bool hitWorld, float worldDist, size_t worldPlaced,
                               const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels)
{
    if (!g_hullBuilt) HullCollBuild(placed, uniqueModels);
    ++g_hullRounds;
    float bestT = 1e9f; int bestHull = -1;
    for (size_t h = 0; h < g_hullPlaced.size(); ++h)
    {
        const PlacedInstance& pi = placed[g_hullPlaced[h]];
        const ModelData& md = uniqueModels[pi.modelIndex];
        {
            const float rx = pi.position.m_X - start.m_X, ry = pi.position.m_Y - start.m_Y, rz = pi.position.m_Z - start.m_Z;
            float t = rx * dir.m_X + ry * dir.m_Y + rz * dir.m_Z;
            t = fmaxf(0.0f, fminf(segLen, t));
            const float cx = rx - dir.m_X * t, cy = ry - dir.m_Y * t, cz = rz - dir.m_Z * t;
            if (cx * cx + cy * cy + cz * cz > md.boundRadius * md.boundRadius) continue;
        }
        const Vector4 invRot(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
        const Vector3 lo = QuatRotateVector(invRot, Vector3(start.m_X - pi.position.m_X, start.m_Y - pi.position.m_Y, start.m_Z - pi.position.m_Z));
        const Vector3 ld = QuatRotateVector(invRot, dir);
        const Vector3 le(lo.m_X + ld.m_X * segLen, lo.m_Y + ld.m_Y * segLen, lo.m_Z + ld.m_Z * segLen);
        const float sMinX = fminf(lo.m_X, le.m_X), sMaxX = fmaxf(lo.m_X, le.m_X);
        const float sMinY = fminf(lo.m_Y, le.m_Y), sMaxY = fmaxf(lo.m_Y, le.m_Y);
        const float sMinZ = fminf(lo.m_Z, le.m_Z), sMaxZ = fmaxf(lo.m_Z, le.m_Z);
        const std::vector<float>& boxes = g_hullTriBox[h];
        for (size_t ti = 0; ti < md.solidTris.size(); ++ti)
        {
            const float* b = &boxes[ti * 6];
            if (b[3] < sMinX || b[0] > sMaxX || b[4] < sMinY || b[1] > sMaxY || b[5] < sMinZ || b[2] > sMaxZ) continue;
            const CollisionFloorTri& tr = md.solidTris[ti];
            const float p0[3] = { tr.localA.m_X, tr.localA.m_Y, tr.localA.m_Z };
            const float e1[3] = { tr.localB.m_X - p0[0], tr.localB.m_Y - p0[1], tr.localB.m_Z - p0[2] };
            const float e2[3] = { tr.localC.m_X - p0[0], tr.localC.m_Y - p0[1], tr.localC.m_Z - p0[2] };
            const float d3[3] = { ld.m_X, ld.m_Y, ld.m_Z };
            const float pv[3] = { d3[1]*e2[2] - d3[2]*e2[1], d3[2]*e2[0] - d3[0]*e2[2], d3[0]*e2[1] - d3[1]*e2[0] };
            const float det = e1[0]*pv[0] + e1[1]*pv[1] + e1[2]*pv[2];
            if (fabsf(det) < 1e-7f) continue;
            const float invDet = 1.0f / det;
            const float tv[3] = { lo.m_X - p0[0], lo.m_Y - p0[1], lo.m_Z - p0[2] };
            const float u = (tv[0]*pv[0] + tv[1]*pv[1] + tv[2]*pv[2]) * invDet;
            if (u < 0.0f || u > 1.0f) continue;
            const float qv[3] = { tv[1]*e1[2] - tv[2]*e1[1], tv[2]*e1[0] - tv[0]*e1[2], tv[0]*e1[1] - tv[1]*e1[0] };
            const float v = (d3[0]*qv[0] + d3[1]*qv[1] + d3[2]*qv[2]) * invDet;
            if (v < 0.0f || u + v > 1.0f) continue;
            const float tHit = (e2[0]*qv[0] + e2[1]*qv[1] + e2[2]*qv[2]) * invDet;
            if (tHit < 0.0001f || tHit > segLen - 0.05f) continue;
            if (tHit < bestT) { bestT = tHit; bestHull = (int)g_hullPlaced[h]; }
        }
    }
    if (bestHull < 0) return;
    if (hitWorld && worldDist <= bestT + 0.05f)
    {
        if ((size_t)bestHull == worldPlaced) ++g_hullBlockedHull; else ++g_hullHitOther;
        return;
    }
    ++g_hullCross;
    static uint32_t s_examples = 0;
    if (s_examples++ < 10)
        checkpointf("HULLCOLL example: a round crossed \"%s\" hull tri at %.2f m of its %.2f m step and flew on (world %s at %.2f m)",
                    placed[(size_t)bestHull].instName.c_str(), bestT, segLen, hitWorld ? "hit" : "no hit", hitWorld ? worldDist : -1.0f);
}

static void UpdateRealOrdnance(float deltaSec,
                               const std::vector<ModelData>& uniqueModels,
                               std::vector<PlacedInstance>& placedRef,
                               const TerrainData& terrainData)
{
    TickDelayedSounds(deltaSec);
    static uint32_t terrainHint = 0;
    for (size_t i = 0; i < g_activeOrdnance.size(); )
    {
        ActiveOrdnance& o = g_activeOrdnance[i];
        const Vector3 startPos = o.pos;
        if (o.visualOnly)
        {
            o.pos = Vector3(o.pos.m_X + o.vel.m_X * deltaSec, o.pos.m_Y + o.vel.m_Y * deltaSec, o.pos.m_Z + o.vel.m_Z * deltaSec);
            o.lifeRemaining -= deltaSec;
            if (o.lifeRemaining <= 0.0f) { OrdTraceRemoved(o, "visual-only life expiry (no blast by design)"); g_activeOrdnance.erase(g_activeOrdnance.begin() + (long)i); continue; }
            ++i; continue;
        }

        if (o.pendingChainDetonate)
        {
            if (o.weaponIndex >= 0 && (size_t)o.weaponIndex < g_weaponTable.size())
            {
                const WeaponStats& cw = g_weaponTable[(size_t)o.weaponIndex];
                DetonateRealOrdnance(o,  false, placedRef, &cw.explTrigger);
            }
            OrdTraceRemoved(o, "chain reaction");
            g_activeOrdnance.erase(g_activeOrdnance.begin() + (long)i);
            continue;
        }

        if (o.stuck)
        {
            o.flightSec += deltaSec;
            o.lifeRemaining -= deltaSec;
            if (o.stuckVehicle >= 0 && (size_t)o.stuckVehicle < g_vehicles.size())
            {
                const VehicleState& sv = g_vehicles[(size_t)o.stuckVehicle];
                if (sv.alive && sv.placedIndex < placedRef.size())
                {
                    const PlacedInstance& vp = placedRef[sv.placedIndex];
                    const Vector3 w = QuatRotateVector(vp.rotation, o.stuckLocal);
                    o.pos = Vector3(vp.position.m_X + w.m_X, vp.position.m_Y + w.m_Y, vp.position.m_Z + w.m_Z);
                }
                else o.stuckVehicle = -1;
            }
            bool contactDetonated = false;
            if (o.weaponIndex >= 0 && (size_t)o.weaponIndex < g_weaponTable.size())
            {
                const WeaponStats& tw = g_weaponTable[(size_t)o.weaponIndex];
                const int ownerTeam = o.fromPlayer ? g_playerTeam
                    : ((o.ownerAiIndex < g_aiUnits.size() && g_aiUnits[o.ownerAiIndex].placedIndex < placedRef.size())
                       ? placedRef[g_aiUnits[o.ownerAiIndex].placedIndex].team : -1);
                if (tw.triggerContact && tw.triggerRadius > 0.0f && ownerTeam >= 1)
                {
                    const float rSq = tw.triggerRadius * tw.triggerRadius;
                    bool triggered = false;
                    for (const AIUnitState& au : g_aiUnits)
                    {
                        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
                        const PlacedInstance& api = placedRef[au.placedIndex];
                        if (api.team == ownerTeam) continue;
                        const Vector3& ap = api.position;
                        const float dx = ap.m_X - o.pos.m_X;
                        const float dy = ap.m_Y - o.pos.m_Y;
                        const float dz = ap.m_Z - o.pos.m_Z;
                        if (dx*dx + dy*dy + dz*dz <= rSq) { triggered = true; break; }
                    }
                    if (triggered)
                    {
                        DetonateRealOrdnance(o,  false, placedRef, &tw.explTrigger);
                        OrdTraceRemoved(o, "proximity trigger");
                        g_activeOrdnance.erase(g_activeOrdnance.begin() + (long)i);
                        contactDetonated = true;
                    }
                }
            }
            if (contactDetonated) continue;
            if (o.lifeRemaining <= 0.0f)
            {
                DetonateRealOrdnance(o,  false, placedRef);
                OrdTraceRemoved(o, "fuse ran out (ExplosionExpire)");
                g_activeOrdnance.erase(g_activeOrdnance.begin() + (long)i);
            }
            else ++i;
            continue;
        }

        if (o.targetVehicle >= 0)
        {
            const VehicleState& tv = g_vehicles[(size_t)o.targetVehicle];
            if (!tv.alive || tv.placedIndex >= placedRef.size()) o.targetVehicle = -1;
            else
            {
                o.scale = fminf(1.0f, o.scale + o.scaleRate * deltaSec);
                const Vector3 tp(placedRef[tv.placedIndex].position.m_X, placedRef[tv.placedIndex].position.m_Y + 1.5f,
                                 placedRef[tv.placedIndex].position.m_Z);
                float ax = tp.m_X - o.pos.m_X, ay = tp.m_Y - o.pos.m_Y, az = tp.m_Z - o.pos.m_Z;
                const float al = sqrtf(ax * ax + ay * ay + az * az);
                const float sp2 = sqrtf(o.vel.m_X * o.vel.m_X + o.vel.m_Y * o.vel.m_Y + o.vel.m_Z * o.vel.m_Z);
                if (al > 0.01f && sp2 > 0.01f)
                {
                    ax /= al; ay /= al; az /= al;
                    const float vx = o.vel.m_X / sp2, vy = o.vel.m_Y / sp2, vz = o.vel.m_Z / sp2;
                    const float dot = fmaxf(-1.0f, fminf(1.0f, vx * ax + vy * ay + vz * az));
                    float cx = vy * az - vz * ay, cy = vz * ax - vx * az, cz = vx * ay - vy * ax;
                    const float cl = sqrtf(cx * cx + cy * cy + cz * cz);
                    const float maxTurn = o.turnRate * o.scale * deltaSec;
                    if (cl > 1e-6f && maxTurn > 1e-6f)
                    {
                        const float ang = acosf(dot);
                        const float t = fminf(ang, maxTurn);
                        cx /= cl; cy /= cl; cz /= cl;
                        const Vector4 q(cx * sinf(t * 0.5f), cy * sinf(t * 0.5f), cz * sinf(t * 0.5f), cosf(t * 0.5f));
                        const Vector3 nd = QuatRotateVector(q, Vector3(vx, vy, vz));
                        o.vel = Vector3(nd.m_X * sp2, nd.m_Y * sp2, nd.m_Z * sp2);
                        if (!o.lockLogged)
                        {
                            o.lockLogged = true;
                            checkpointf("LOCKON ordnance id %u \"%s\" is steering at vehicle #%d (TurnRate %.2f rad/s, "
                                        "ScaleTime %.2f s, off-axis %.1f deg at spawn)",
                                        (unsigned)o.id, (o.weaponIndex >= 0 && (size_t)o.weaponIndex < g_weaponTable.size())
                                            ? g_weaponTable[(size_t)o.weaponIndex].name.c_str() : "?",
                                        o.targetVehicle, o.turnRate, (o.scaleRate > 0.0f ? 1.0f / o.scaleRate : 1.0f),
                                        ang * 57.29578f);
                        }
                    }
                }
            }
        }
        if (o.accel > 0.0f)
        {
            float sp = sqrtf(o.vel.m_X*o.vel.m_X + o.vel.m_Y*o.vel.m_Y + o.vel.m_Z*o.vel.m_Z);
            if (sp > 0.0001f)
            {
                float ns = sp + o.accel * deltaSec;
                if (o.maxSpeed > 0.0f && ns > o.maxSpeed) ns = o.maxSpeed;
                const float k = ns / sp;
                o.vel = Vector3(o.vel.m_X*k, o.vel.m_Y*k, o.vel.m_Z*k);
            }
        }
        if (!o.bf2Sticky && o.contactSec > 0.0f && o.friction > 0.0f)
        {
            o.contactSec -= deltaSec;
            const float hs = sqrtf(o.vel.m_X * o.vel.m_X + o.vel.m_Z * o.vel.m_Z);
            if (hs > 1e-4f)
            {
                const float ns = fmaxf(0.0f, hs - o.friction * 9.81f * deltaSec);
                o.vel.m_X *= ns / hs; o.vel.m_Z *= ns / hs;
            }
        }
        o.vel.m_Y -= 9.8f * o.gravity * deltaSec;
        o.pos = Vector3(o.pos.m_X + o.vel.m_X * deltaSec,
                        o.pos.m_Y + o.vel.m_Y * deltaSec,
                        o.pos.m_Z + o.vel.m_Z * deltaSec);
        o.flightSec += deltaSec;
        o.lifeRemaining -= deltaSec;
        if (o.id == g_grnTraceId && o.bf2Sticky)
            checkpointf("GRNTRACE t=%.3f pos=%.4f,%.4f,%.4f vel=%.4f,%.4f,%.4f b=%d",
                        o.flightSec, o.pos.m_X, o.pos.m_Y, o.pos.m_Z,
                        o.vel.m_X, o.vel.m_Y, o.vel.m_Z, o.bounceCount);

        const Vector3 seg(o.pos.m_X - startPos.m_X, o.pos.m_Y - startPos.m_Y, o.pos.m_Z - startPos.m_Z);
        const float segLen = sqrtf(seg.m_X*seg.m_X + seg.m_Y*seg.m_Y + seg.m_Z*seg.m_Z);
        bool detonated = false;
        if (segLen > 0.0001f)
        {
            const Vector3 dir(seg.m_X/segLen, seg.m_Y/segLen, seg.m_Z/segLen);

            const uint64_t ordT0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
            float aiDist = segLen; size_t aiIdx = SIZE_MAX; bool headshot = false;
            const bool hitAI = FireRayHitAIUnit(startPos, dir, segLen, placedRef, aiIdx, aiDist, headshot,
                                                o.fromPlayer ? SIZE_MAX : o.ownerAiIndex);
            const uint64_t ordT1 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
            float worldDist = segLen; Vector3 worldPt;
            size_t worldPlaced = SIZE_MAX;
            const bool hitWorld = FireRayHitTest(startPos, dir, segLen, uniqueModels, placedRef, worldDist, worldPt,
                                                 o.ignorePlaced, true, &worldPlaced, false, false, true);
            const uint64_t ordT2 = g_ordProf ? sceKernelGetProcessTimeWide() : 0;
            if (g_hullCollProbe)
                HullCollProbeRound(startPos, dir, segLen, hitWorld, worldDist, worldPlaced, placedRef, uniqueModels);
            float groundDist = RayTerrainImpactDist(startPos, dir, segLen, terrainData, terrainHint);
            if (g_ordProf) { const uint64_t t3 = sceKernelGetProcessTimeWide(); g_ordUs[0] += ordT1 - ordT0; g_ordUs[1] += ordT2 - ordT1; g_ordUs[2] += t3 - ordT2; ++g_ordN; }
            if (o.bf2Sticky)
            {
                const float pd = Ps2TerrainImpactDist(startPos, o.pos, dir, segLen, terrainData, terrainHint);
                if (pd >= 0.0f) groundDist = pd; else groundDist = segLen;
            }

            float plDist = segLen; bool plHead = false, hitPl = false;
            if (!o.fromPlayer && !o.visualOnly && g_playerBlastPosValid && g_playerTeamForScripts >= 1)
            {
                const int ot = o.ownerTeam >= 0 ? o.ownerTeam
                    : ((o.ownerAiIndex < g_aiUnits.size() && g_aiUnits[o.ownerAiIndex].placedIndex < placedRef.size())
                       ? placedRef[g_aiUnits[o.ownerAiIndex].placedIndex].team : -1);
                if (ot >= 0 && IsHostile(ot, g_playerTeamForScripts))
                    hitPl = FireRayHitPlayer(startPos, dir, segLen, g_playerBlastPos, plDist, plHead);
            }
            float best = segLen; bool any = false;
            if (hitPl    && plDist    < best) { best = plDist;    any = true; }
            if (hitAI    && aiDist    < best) { best = aiDist;    any = true; }
            if (hitWorld && worldDist < best) { best = worldDist; any = true; }
            if (groundDist < best)            { best = groundDist; any = true; }

            if (any)
            {
                o.pos = Vector3(startPos.m_X + dir.m_X * best,
                                startPos.m_Y + dir.m_Y * best,
                                startPos.m_Z + dir.m_Z * best);
                const WeaponStats& w = g_weaponTable[(size_t)o.weaponIndex];
                if (g_atteLogDbg && o.fromPlayer && g_playerVehicle >= 0 && g_atteAimValid)
                {
                    static int s_atImpactN = 0;
                    if (s_atImpactN++ < 24)
                    {
                        const Vector3 toP(o.pos.m_X - g_atteAimCam.m_X, o.pos.m_Y - g_atteAimCam.m_Y, o.pos.m_Z - g_atteAimCam.m_Z);
                        const float along = Vec3Dot(toP, g_atteAimDir);
                        Vector3 upP(0.0f, 1.0f, 0.0f);
                        upP = Vector3(upP.m_X - g_atteAimDir.m_X * Vec3Dot(upP, g_atteAimDir),
                                      upP.m_Y - g_atteAimDir.m_Y * Vec3Dot(upP, g_atteAimDir),
                                      upP.m_Z - g_atteAimDir.m_Z * Vec3Dot(upP, g_atteAimDir));
                        const float ul = sqrtf(Vec3Dot(upP, upP));
                        const float upDot = (ul > 1e-4f) ? Vec3Dot(toP, upP) / ul : 0.0f;
                        const float ang = atan2f(upDot, along) * 57.29578f;
                        checkpointf("ATTAIM impact \"%s\": (%.1f,%.1f,%.1f) %.1f m from the eye, flight %.2f s | %.2f deg %s the fire-time reticle ray",
                                    w.name.c_str(), o.pos.m_X, o.pos.m_Y, o.pos.m_Z,
                                    sqrtf(Vec3Dot(toP, toP)), o.flightSec, ang, ang < 0.0f ? "BELOW" : "above");
                    }
                }
                const BonusDamageScope bonusScopeOrd(o.fromPlayer ? g_playerTeamForScripts
                    : (o.ownerTeam >= 0 ? o.ownerTeam : ((o.ownerAiIndex < g_aiUnits.size() && g_aiUnits[o.ownerAiIndex].placedIndex < placedRef.size())
                                                         ? placedRef[g_aiUnits[o.ownerAiIndex].placedIndex].team : -1)));
                const bool directHits = !o.isThrown;
                if (directHits && hitPl && plDist <= best + 0.001f && w.maxDamage > 0.0f
                    && PlayerDeflects(Vector3(o.pos.m_X - o.vel.m_X, o.pos.m_Y - o.vel.m_Y, o.pos.m_Z - o.vel.m_Z)))
                {}
                else if (directHits && hitPl && plDist <= best + 0.001f && w.maxDamage > 0.0f)
                {
                    const float pdmg = ApplyHitLocation(RealDamageAtFlightTime(w, o.flightSec), plHead, o.fromPlayer);
                    g_playerBlastDamagePending += pdmg;
                    if (o.ownerAiIndex < g_aiUnits.size()) { g_lastPlayerAttackerAi = (int)o.ownerAiIndex; NoteAttackerHint((int)o.ownerAiIndex, o.pos); }
                    static uint32_t s_opLog = 0;
                    if (s_opLog++ < 8) checkpointf("M488 %s ordnance hit the player directly: %.0f damage", w.name.c_str(), pdmg);
                }
                else if (directHits && hitAI && aiIdx != SIZE_MAX && aiDist <= best + 0.001f && w.maxDamage > 0.0f)
                {
                    float dmg = RealDamageAtFlightTime(w, o.flightSec);
                    dmg = ApplyHitLocation(dmg, headshot, o.fromPlayer);
                    if (o.fromPlayer && g_aiUnits[aiIdx].placedIndex < placedRef.size())
                        PlayerHitMarker(placedRef[g_aiUnits[aiIdx].placedIndex].team, headshot && HitLocationMult(true, true) > 1.0f);
                    g_damageByPlayer = o.fromPlayer;
                    if (!o.fromPlayer && o.ownerAiIndex < g_aiUnits.size()) g_damageByAi = (int)o.ownerAiIndex;
                    {
                        const char* const savedSrc = g_damageSource;
                        g_damageSource = w.name.c_str();
                        ApplyDamageToAIUnit(aiIdx, dmg, placedRef);
                        g_damageSource = savedSrc;
                    }
                    g_damageByPlayer = false; g_damageByAi = -2;
                }
                else if (directHits && hitWorld && worldDist <= best + 0.001f && w.maxDamage > 0.0f && VehicleIndexForPlaced(worldPlaced) >= 0)
                {
                    const int hv = VehicleIndexForPlaced(worldPlaced);
                    const int shooterTeam = o.fromPlayer ? g_playerTeamForScripts
                        : (o.ownerTeam >= 0 ? o.ownerTeam
                           : ((o.ownerAiIndex < g_aiUnits.size() && g_aiUnits[o.ownerAiIndex].placedIndex < placedRef.size())
                              ? placedRef[g_aiUnits[o.ownerAiIndex].placedIndex].team : -1));
                    if (g_vehicles[(size_t)hv].team != shooterTeam)
                    {
                        if (o.fromPlayer) PlayerHitMarker(VehicleHitTeam((size_t)hv, placedRef), false);
                        g_vehicleShooter = o.fromPlayer ? -1 : (o.ownerAiIndex < g_aiUnits.size() ? (int)o.ownerAiIndex : (o.creditTeam > 0 ? -(100 + o.creditTeam) : -2));
                        ApplyDamageToVehicle((size_t)hv, RealDamageAtFlightTime(w, o.flightSec) * VehicleHitScale(g_vehicles[(size_t)hv], w), placedRef, w.name.c_str());
                        g_vehicleShooter = -2;
                    }
                }
                else if (directHits && hitWorld && worldDist <= best + 0.001f && w.maxDamage > 0.0f)
                {
                    const int shooterTeam = o.fromPlayer ? g_playerTeamForScripts
                        : (o.ownerTeam >= 0 ? o.ownerTeam
                           : ((o.ownerAiIndex < g_aiUnits.size() && g_aiUnits[o.ownerAiIndex].placedIndex < placedRef.size())
                              ? placedRef[g_aiUnits[o.ownerAiIndex].placedIndex].team : -1));
                    int hitSysTeam = 0;
                    const SysShieldDamageScope shieldScope(RealDamageAtFlightTime(w, o.flightSec) * w.ordShieldScale);
                    g_sysHitByPlayer = o.fromPlayer;
                    const bool sysHit = ApplyCriticalSystemDamage(worldPlaced, RealDamageAtFlightTime(w, o.flightSec) * w.ordBuildingScale, shooterTeam, w.name.c_str(), &o.pos, &hitSysTeam);
                    g_sysHitByPlayer = false;
                    if (sysHit)
                    { if (o.fromPlayer) PlayerHitMarker(hitSysTeam, false); }
                    else
                    {
                        int hitObjTeam = 0;
                        if (ApplyPlacedShieldDamage(worldPlaced, RealDamageAtFlightTime(w, o.flightSec) * w.ordBuildingScale,
                                                    shooterTeam, w.name.c_str()))
                        { if (o.fromPlayer) PlayerHitMarker(ShieldCarrierTeamForPlaced(worldPlaced, worldPlaced < placedRef.size() ? placedRef[worldPlaced].team : 0), false); }
                        else if (ApplyPlacedDestructibleDamage(worldPlaced, RealDamageAtFlightTime(w, o.flightSec) * w.ordBuildingScale,
                                                          shooterTeam, w.name.c_str(), &hitObjTeam, o.fromPlayer))
                        { if (o.fromPlayer) PlayerHitMarker(hitObjTeam, false); }
                    }
                }
                else if (directHits && hitWorld && worldDist <= best + 0.001f && w.maxDamage > 0.0f && StationIndexForPlaced(worldPlaced) >= 0)
                {
                    if (o.fromPlayer) PlayerHitMarker(0, false);
                    DirectHitStation(worldPlaced, RealDamageAtFlightTime(w, o.flightSec), w.ordBuildingScale, placedRef, w.name.c_str());
                }
                {
                    static float bAcc = 0.0f; bAcc += deltaSec;
                    checkpointf("M195 ord IMPACT: thrown=%d at (%.1f,%.1f,%.1f) hitAI=%d hitWorld=%d ground=%.2f segLen=%.2f",
                        (int)o.isThrown, o.pos.m_X, o.pos.m_Y, o.pos.m_Z,
                        (int)hitAI, (int)hitWorld, groundDist, segLen);
                }
                bool hsPlayed = false;
                if (!o.isThrown && w.ordCollisionSnd >= 0 && g_listenerValid)
                {
                    static int s_hsOld = -1;
                    if (s_hsOld < 0)
                    {
                        s_hsOld = 0; char tb[256] = {};
                        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "hitsndold")) s_hsOld = 1; }
                    }
                    if (s_hsOld == 0)
                    {
                        const float ix = o.pos.m_X - g_listenerPos.m_X, iy = o.pos.m_Y - g_listenerPos.m_Y, iz = o.pos.m_Z - g_listenerPos.m_Z;
                        const float id = sqrtf(ix * ix + iy * iy + iz * iz);
                        static uint32_t s_hsN = 0, s_hsPlayed = 0; ++s_hsN;
                        if (PlayExplosionSound(w.ordCollisionSnd, id)) { ++s_hsPlayed; hsPlayed = true; }
                        if ((s_hsN & (s_hsN - 1)) == 0 && s_hsN >= 16)
                            checkpointf("HITSOUND travelling-bolt impacts: %u, CollisionSound played %u (%s; the rest past its MaxDistance)",
                                        s_hsN, s_hsPlayed, w.name.c_str());
                    }
                }
                if (g_hitVehSndDbg && worldPlaced != SIZE_MAX)
                {
                    const int hvO = VehicleIndexForPlaced(worldPlaced);
                    if (hvO >= 0)
                    {
                        const float ix = o.pos.m_X - g_listenerPos.m_X, iy = o.pos.m_Y - g_listenerPos.m_Y, iz = o.pos.m_Z - g_listenerPos.m_Z;
                        static uint32_t s_hvN = 0, s_hvPlayed = 0; ++s_hvN; if (hsPlayed) ++s_hvPlayed;
                        checkpointf("HITSND travelling round hit veh #%d \"%s\" at %.1f m: \"%s\" (%s) played %d | %u of %u rounds on a vehicle played",
                                    hvO, ((size_t)hvO < g_vehicles.size() ? g_vehicles[(size_t)hvO].cls.c_str() : "?"),
                                    sqrtf(ix * ix + iy * iy + iz * iz), (w.ordCollisionSnd >= 0 ? kExpSoundDefs[w.ordCollisionSnd].name : "NONE"),
                                    w.name.c_str(), (int)hsPlayed, s_hvPlayed, s_hvN);
                    }
                }
                if (o.isThrown)
                {
                    const bool terrainWasHit = (groundDist < segLen - 0.001f);
                    const bool hitTerrain = terrainWasHit && (groundDist <= best + 0.001f);
                    const bool alwaysSticksOrd = ((size_t)o.weaponIndex < g_weaponTable.size())
                        && g_weaponTable[(size_t)o.weaponIndex].alwaysSticksOnContact;
                    const int stickVeh = (o.stickVehicle && hitWorld && worldDist <= best + 0.001f) ? VehicleIndexForPlaced(worldPlaced) : -1;
                    const bool hitAINearest = hitAI && aiDist <= best + 0.001f;
                    const bool sticksHere = alwaysSticksOrd || (hitAINearest && o.stickPerson) || stickVeh >= 0;
                    if (!o.fuseLit && !o.bf2Sticky)
                    {
                        o.fuseLit = true;
                        const WeaponStats& fw = g_weaponTable[(size_t)o.weaponIndex];
                        o.lifeRemaining = (fw.ordLifeSpan > 0.0001f) ? fw.ordLifeSpan : 0.6f;
                        if ((fw.ordClassLabel == "grenade" || fw.ordClassLabel == "sticky") && !fw.isDetonatorType)
                            o.lifeRemaining = GRENADE_CONTACT_FUSE_SEC;
                        checkpointf("M198 fuse lit: %.2fs at (%.1f,%.1f,%.1f) sticks=%d",
                            o.lifeRemaining, o.pos.m_X, o.pos.m_Y, o.pos.m_Z, (int)sticksHere);
                    }
                    if (sticksHere)
                    {
                        o.vel = Vector3(0.0f, 0.0f, 0.0f);
                        o.stuck = true;
                        if (o.bf2Sticky && !o.fuseLit && !g_grenStickNoFuseDbg
                            && (size_t)o.weaponIndex < g_weaponTable.size())
                        {
                            const WeaponStats& sw = g_weaponTable[(size_t)o.weaponIndex];
                            o.fuseLit = true;
                            o.lifeRemaining = (sw.ordLifeSpan > 0.0001f) ? sw.ordLifeSpan : 0.6f;
                            checkpointf("GRENSTICK stuck ordnance %u (%s) armed: fuse %.2fs (LifeSpan) at (%.1f,%.1f,%.1f)",
                                        (unsigned)o.id, sw.name.c_str(), o.lifeRemaining,
                                        o.pos.m_X, o.pos.m_Y, o.pos.m_Z);
                        }
                        if (stickVeh >= 0 && g_vehicles[(size_t)stickVeh].placedIndex < placedRef.size())
                        {
                            const PlacedInstance& vp = placedRef[g_vehicles[(size_t)stickVeh].placedIndex];
                            const Vector4 inv(-vp.rotation.m_X, -vp.rotation.m_Y, -vp.rotation.m_Z, vp.rotation.m_W);
                            o.stuckVehicle = stickVeh;
                            o.stuckLocal = QuatRotateVector(inv, Vector3(o.pos.m_X - vp.position.m_X, o.pos.m_Y - vp.position.m_Y, o.pos.m_Z - vp.position.m_Z));
                            checkpointf("M485 grenade stuck to vehicle #%d \"%s\"", stickVeh, g_vehicles[(size_t)stickVeh].cls.c_str());
                        }
                        if (hitTerrain && (size_t)o.weaponIndex < g_weaponTable.size())
                        {
                            const size_t omi = g_weaponTable[(size_t)o.weaponIndex].ordModelIndex;
                            if (omi != (size_t)-1 && omi < uniqueModels.size())
                                o.pos.m_Y -= uniqueModels[omi].boundMinY;
                        }
                    }
                    else
                    {
                        Vector3 nrm(0.0f, 1.0f, 0.0f);
                        bool haveNrm = false;
                        if (!hitTerrain)
                        {
                            Vector3 cp2, n2;
                            if (FindClosestCollisionZero(o.pos, dir, 0.6f, uniqueModels, placedRef,
                                                         SIZE_MAX, cp2, n2))
                            { nrm = n2; haveNrm = true; }
                        }
                        else haveNrm = true;

                        if (o.bf2Sticky)
                        {
                            if (hitTerrain)
                            {
                                float gh = 0.0f; Vector3 gn;
                                if (GetTerrainHeightAt(terrainData, o.pos.m_X, o.pos.m_Z, gh, gn, terrainHint))
                                    nrm = gn;
                            }
                            const float vn = o.vel.m_X*nrm.m_X + o.vel.m_Y*nrm.m_Y + o.vel.m_Z*nrm.m_Z;
                            if (!(vn < 0.0f)) o.bounceCount = 4;
                            else
                            {
                                o.pos = Vector3(o.pos.m_X + nrm.m_X * 0.1f,
                                                o.pos.m_Y + nrm.m_Y * 0.1f,
                                                o.pos.m_Z + nrm.m_Z * 0.1f);
                                const float vtx = o.vel.m_X - vn*nrm.m_X;
                                const float vty = o.vel.m_Y - vn*nrm.m_Y;
                                const float vtz = o.vel.m_Z - vn*nrm.m_Z;
                                const float vtl = sqrtf(vtx*vtx + vty*vty + vtz*vtz);
                                const float fr = (vtl > 1.0e-6f) ? fminf(1.0f, (-vn) * (1.15f * 1.37f) / vtl) : 1.0f;
                                const float kn = vn * 0.37f;
                                o.vel = Vector3(vtx * (1.0f - fr) - nrm.m_X * kn,
                                                vty * (1.0f - fr) - nrm.m_Y * kn,
                                                vtz * (1.0f - fr) - nrm.m_Z * kn);
                                if (o.vel.m_X*o.vel.m_X + o.vel.m_Y*o.vel.m_Y + o.vel.m_Z*o.vel.m_Z < 1.0f)
                                    ++o.bounceCount;
                            }
                            if (o.bounceCount >= 4)
                            {
                                const WeaponStats& rw = g_weaponTable[(size_t)o.weaponIndex];
                                o.vel = Vector3(0.0f, 0.0f, 0.0f);
                                o.stuck = true;
                                o.fuseLit = true;
                                o.lifeRemaining = (rw.ordLifeSpan > 0.0001f) ? rw.ordLifeSpan : 0.6f;
                                checkpointf("M198 sticky rest: %d bounces, fuse %.2fs at (%.1f,%.1f,%.1f)",
                                            o.bounceCount, o.lifeRemaining, o.pos.m_X, o.pos.m_Y, o.pos.m_Z);
                            }
                        }
                        else if (haveNrm)
                        {
                            const float vn = o.vel.m_X*nrm.m_X + o.vel.m_Y*nrm.m_Y + o.vel.m_Z*nrm.m_Z;
                            if (vn < 0.0f)
                            {
                                const float k = (1.0f + o.rebound) * vn;
                                o.vel = Vector3(o.vel.m_X - nrm.m_X * k,
                                                o.vel.m_Y - nrm.m_Y * k,
                                                o.vel.m_Z - nrm.m_Z * k);
                            }
                            if (nrm.m_Y > 0.5f) o.contactSec = 0.15f;
                            o.pos = Vector3(o.pos.m_X + nrm.m_X * 0.25f,
                                            o.pos.m_Y + nrm.m_Y * 0.25f,
                                            o.pos.m_Z + nrm.m_Z * 0.25f);
                        }
                        else
                        {
                            o.pos = Vector3(o.pos.m_X - dir.m_X * 0.25f,
                                            o.pos.m_Y - dir.m_Y * 0.25f,
                                            o.pos.m_Z - dir.m_Z * 0.25f);
                        }
                    }
                }
                else
                {
                    DetonateRealOrdnance(o,  true, placedRef);
                    detonated = true;
                }
            }
        }

        if (!detonated && o.lifeRemaining <= 0.0f)
        {
            DetonateRealOrdnance(o,  false, placedRef);
            detonated = true;
        }

        if (detonated && o.tracerSerial != 0) CutTracerBySerial(o.tracerSerial, o.pos);
        if (detonated) { OrdTraceRemoved(o, "detonated (impact/expire)"); const uint64_t erT0 = g_ordProf ? sceKernelGetProcessTimeWide() : 0; g_activeOrdnance.erase(g_activeOrdnance.begin() + (long)i); if (g_ordProf) g_ordEraseUs += sceKernelGetProcessTimeWide() - erT0; }
        else ++i;
    }
}

static std::map<std::string, int> g_deathTally;
static unsigned g_teamLodDeaths = 0;
static std::map<std::string, int> g_killPairs;

