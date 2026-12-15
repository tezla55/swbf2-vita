#include "port_state.h"
#include "local_flyer.h"
#include "engine_sound.h"

void UpdateLocalFlyer(size_t n, AIUnitState& au, PlacedInstance& pi, std::vector<PlacedInstance>& placedRef,
                             const std::vector<ModelData>& uniqueModels, const TerrainData& terrainData, float dt, const Vector3& playerPos)
{
    au.movedThisFrame = true;
    const UnitLoadout* lo = nullptr;
    { auto lit = g_unitClassLoadout.find(pi.unitClass); if (lit != g_unitClassLoadout.end()) lo = &lit->second; }
    const float runSpeed = (lo && lo->maxSpeed > 0.0f) ? lo->maxSpeed : 6.0f;
    const float flySpeed = runSpeed * ((lo && lo->jetThrust > 0.0f) ? lo->jetThrust : 2.0f);
    const float flyTime  = (lo && lo->jetDuration > 0.0f) ? lo->jetDuration : 30.0f;
    const float restTime = (lo && lo->jetFuelRecharge > 0.0f) ? fmaxf(1.0f, lo->jetFuelMin / lo->jetFuelRecharge) : 3.0f;
    const float kMaxFlyHeight = g_maxFlyHeight;

    float groundY = pi.position.m_Y; Vector3 gn;
    const bool haveGround = GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, pi.position.m_X, pi.position.m_Y + 0.5f,
                                                      pi.position.m_Z, au.terrainHint, groundY, gn, au.placedIndex);
    const bool onGround = haveGround && pi.position.m_Y <= groundY + 0.05f;

    au.flyClock += dt;
    if (au.airborne && au.flyClock >= flyTime) { au.airborne = false; au.flyClock = 0.0f; }
    else if (!au.airborne && onGround && au.flyClock >= restTime) { au.airborne = true; au.flyClock = 0.0f; }
    if (!au.airborne && !onGround) au.flyClock = 0.0f;

    au.flyGoalTimer -= dt;
    if (au.flyGoalTimer <= 0.0f)
    {
        au.flyGoalTimer = 1.0f;
        au.flyHaveTarget = false;
        float bestD = 100.0f * 100.0f;
        for (const AIUnitState& o : g_aiUnits)
        {
            if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& op = placedRef[o.placedIndex];
            if (op.team < 1 || !IsHostile(pi.team, op.team)) continue;
            const float dx = op.position.m_X - pi.position.m_X, dz = op.position.m_Z - pi.position.m_Z;
            if (dx * dx + dz * dz < bestD) { bestD = dx * dx + dz * dz; au.flyLook = op.position; au.flyHaveTarget = true; }
        }
        if (g_playerTeamForScripts >= 1 && IsHostile(pi.team, g_playerTeamForScripts) && g_playerBlastPosValid)
        {
            const float dx = playerPos.m_X - pi.position.m_X, dz = playerPos.m_Z - pi.position.m_Z;
            if (dx * dx + dz * dz < bestD) { au.flyLook = playerPos; au.flyHaveTarget = true; }
        }
        if (!au.flyHaveTarget)
        {
            float bd = 1e18f;
            for (const CommandPostState& c : g_commandPosts)
            {
                if (c.team < 1 || !IsHostile(pi.team, c.team)) continue;
                const float dx = c.position.m_X - pi.position.m_X, dz = c.position.m_Z - pi.position.m_Z;
                if (dx * dx + dz * dz < bd) { bd = dx * dx + dz * dz; au.flyLook = c.position; }
            }
            if (bd > 1e17f) au.flyLook = pi.position;
        }
    }
    au.flyOrbit += 0.35f * dt;
    const float orbitR = au.flyHaveTarget ? 12.0f : 6.0f;
    const Vector3 goal(au.flyLook.m_X + cosf(au.flyOrbit) * orbitR, au.flyLook.m_Y, au.flyLook.m_Z + sinf(au.flyOrbit) * orbitR);

    float mx = goal.m_X - pi.position.m_X, mz = goal.m_Z - pi.position.m_Z;
    const float md = sqrtf(mx * mx + mz * mz);
    float speed = au.airborne ? flySpeed : (onGround ? 0.0f : runSpeed);
    if (md < 0.5f) speed = 0.0f;
    if (md > 0.001f) { mx /= md; mz /= md; }
    float step = fminf(md, speed * dt);
    if (step > 0.0f)
    {
        float hd = 0.0f; Vector3 hp;
        const Vector3 o(pi.position.m_X, pi.position.m_Y + 0.9f, pi.position.m_Z);
        auto blocked = [&](float dx, float dz) { return FireRayHitTest(o, Vector3(dx, 0.0f, dz), step + 2.0f, uniqueModels, placedRef, hd, hp, au.placedIndex); };
        if (blocked(mx, mz))
        {
            au.flyAlt = fminf(fmaxf(5.0f, kMaxFlyHeight - groundY), au.flyAlt + 8.0f * dt);
            bool found = false;
            const float side = (n & 1) ? 1.0f : -1.0f;
            const float tries[4] = { 0.61f * side, -0.61f * side, 1.22f * side, -1.22f * side };
            for (float a : tries)
            {
                const float c = cosf(a), s = sinf(a);
                const float tx = mx * c - mz * s, tz = mx * s + mz * c;
                if (!blocked(tx, tz)) { mx = tx; mz = tz; found = true; break; }
            }
            if (!found) step = 0.0f;
        }
        else if (au.flyAlt > 5.0f + (float)(n % 5)) au.flyAlt -= 3.0f * dt;
    }
    pi.position.m_X += mx * step;
    pi.position.m_Z += mz * step;

    float wantY = haveGround ? groundY : pi.position.m_Y;
    if (au.airborne)
    {
        wantY = (haveGround ? groundY : pi.position.m_Y) + au.flyAlt;
        if (au.flyHaveTarget) wantY = fmaxf(wantY, au.flyLook.m_Y + 4.0f);
        wantY = fminf(wantY, kMaxFlyHeight);
    }
    const float vy = au.airborne ? 4.0f : 5.0f;
    if (pi.position.m_Y < wantY) pi.position.m_Y = fminf(wantY, pi.position.m_Y + vy * dt);
    else pi.position.m_Y = fmaxf(wantY, pi.position.m_Y - vy * dt);
    if (haveGround && pi.position.m_Y < groundY) pi.position.m_Y = groundY;

    const float lx = au.flyLook.m_X - pi.position.m_X, lz = au.flyLook.m_Z - pi.position.m_Z;
    const float wantYaw = au.flyHaveTarget ? atan2f(-lx, -lz) : (md > 0.5f ? atan2f(-mx, -mz) : au.flyYaw);
    float dyaw = wantYaw - au.flyYaw;
    while (dyaw > 3.14159265f) dyaw -= 6.2831853f;
    while (dyaw < -3.14159265f) dyaw += 6.2831853f;
    const float turn = ((lo && lo->jetThrust > 0.0f) ? 2.25f : 2.25f) * dt;
    au.flyYaw += fmaxf(-turn, fminf(turn, dyaw));
    pi.rotation = ModelQuatFromFacingYaw(au.flyYaw);
    au.poseSpeed = au.airborne ? 0.0f : speed;

    static uint32_t s_flyLog = 0;
    static uint64_t s_flyLogUs = 0;
    const uint64_t nowUs = sceKernelGetProcessTimeWide();
    if (s_flyLog < 40 && nowUs - s_flyLogUs > 2000000ull)
    {
        s_flyLogUs = nowUs; ++s_flyLog;
        checkpointf("M476 flyer %u: %s at (%.1f,%.1f,%.1f) %.1f m over ground, target %d at %.0f m, clock %.1f",
            (unsigned)n, au.airborne ? "FLYING" : (onGround ? "resting" : "landing"), pi.position.m_X, pi.position.m_Y, pi.position.m_Z,
            pi.position.m_Y - groundY, (int)au.flyHaveTarget, sqrtf(lx * lx + lz * lz), au.flyClock);
    }
}

bool g_retailNav = true;
uint32_t g_rnStuckEvents = 0, g_rnBlockedEvents = 0, g_rnArrivals = 0;
uint32_t g_rwStarts = 0, g_rwDone = 0, g_rwTimeouts = 0;
void RandomWalkPick(AIUnitState& au)
{
    for (int k = 0; k < 20; ++k)
    {
        const float px = au.rwOX + (20.0f * (float)rand() / (float)RAND_MAX - 10.0f);
        const float pz = au.rwOZ + (20.0f * (float)rand() / (float)RAND_MAX - 10.0f);
        au.rwTX = px; au.rwTZ = pz;
        if (!PointBlockedByBarrier(px, pz, rsc::kRadius)) break;
    }
    au.rwRepick = 3.0f;
}
void RetailNavFail(AIUnitState& au, int hub, const char* why)
{
    (void)hub;
    if (au.pcTrace) checkpointf("M503 trace u%u: path failed (%s) at idx %u/%u hub %d wp=(%.1f,%.1f)", (unsigned)(&au - g_aiUnits.data()), why,
        (unsigned)au.navPathIndex, (unsigned)au.navPath.size(), hub, au.rnX, au.rnZ);
    au.navPath.clear(); au.navPathIndex = 0; au.navRepathTimer = 0.0f; au.navPathGoalCp = -1;
    au.rnHub = -1; au.rnHavePrev = false;
    au.rnAnchorSec = 0.0f; au.rnBestD2 = 1e30f; au.rnBestSec = 0.0f;
    au.rnLeg.clear(); au.rnLegIdx = 0;
}
bool CaptureAgentIgnoresCombat(const AIUnitState& au, const std::vector<PlacedInstance>& placedRef, const Vector3& playerPos)
{
    if (au.targetIsDefend || au.cachedTargetCpIndex < 0 || (size_t)au.cachedTargetCpIndex >= g_commandPosts.size()) return false;
    if (au.placedIndex >= placedRef.size()) return false;
    const int myTeam = placedRef[au.placedIndex].team;
    if (!IsCapturingTeam(myTeam)) return false;
    const Vector3& cp = g_commandPosts[(size_t)au.cachedTargetCpIndex].position;
    const float R2 = 8.0f * 8.0f;
    auto near = [&](const Vector3& p) { const float dx = p.m_X - cp.m_X, dy = p.m_Y - cp.m_Y, dz = p.m_Z - cp.m_Z; return dx * dx + dy * dy + dz * dz <= R2; };
    for (const AIUnitState& o : g_aiUnits)
    {
        if (o.life != AI_LIFE_ALIVE || o.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& op = placedRef[o.placedIndex];
        if (op.team <= 0 || IsFriend(op.team, myTeam)) continue;
        if (near(op.position)) return false;
    }
    if (g_playerTeam > 0 && !IsFriend(g_playerTeam, myTeam) && near(playerPos)) return false;
    return true;
}

DekaLow g_dekaLow[8]; int g_dekaLowN = 0;
void DekaLowNote(uint32_t crc, float lo, int loco)
{
    if (lo > 1e29f) return;
    int i = 0; while (i < g_dekaLowN && !(g_dekaLow[i].crc == crc && g_dekaLow[i].loco == loco)) ++i;
    if (i == g_dekaLowN) { if (g_dekaLowN == 8) return; g_dekaLow[g_dekaLowN++] = DekaLow{crc, loco}; }
    DekaLow& d = g_dekaLow[i]; d.lo = fminf(d.lo, lo); d.hi = fmaxf(d.hi, lo); ++d.n;
}
uint32_t g_aiFrameNo = 0;

static const int SOUND_OWNER_PLAYER_SABER = -11;
void UpdateSaberAmbient()
{
    static int hum = -2, on = -2, off = -2, missLogged = 0;
    static bool wasLit = false;
    if (hum == -2)
    {
        auto look = [](const char* n) { auto it = g_soundClipIndexByName.find(n); return it == g_soundClipIndexByName.end() ? -1 : it->second; };
        hum = look("saber_idle02"); on = look("saberon"); off = look("saberoff");
        if (hum < 0 && ++missLogged <= 3) checkpointf("HEROES saber ambient: \"saber_idle02\" not decoded (%d/%d/%d)", hum, on, off);
    }
    const bool lit = g_playerWeaponValid && g_playerWeapon.isMelee && g_playerWeapon.saberLength > 0.0f
                  && g_playerVehicle < 0 && g_playerAliveForAI;
    if (lit && hum >= 0)
    {
        if (!wasLit && on >= 0) PlaySoundClip(on, 0.6f);
        SetOwnerVoice(SOUND_OWNER_PLAYER_SABER, hum, 0.5f, 1.0f, true);
        wasLit = true;
    }
    else if (wasLit)
    {
        StopOwnerVoices(SOUND_OWNER_PLAYER_SABER);
        if (off >= 0) PlaySoundClip(off, 0.6f);
        wasLit = false;
    }
}

int AiEngageMode(int styleN, float dist, float range, float openRadius)
{
    static const int kW[2][4] = { { 2, 2, 1, 1 }, { 1, 1, 5, 1 } };
    const int* w = kW[AiDifficultyLevel() >= 3 ? 1 : 0];
    if (g_aiOpenRadOldDbg) openRadius = 0.0f;
    int total = 0;
    if (openRadius > -1.0f) total = w[0] + w[1];
    if (openRadius > 10.0f) total += w[2];
    if (openRadius > 5.0f) total += w[3];
    if (total <= 0) return 3;
    int r = styleN % total, mode = 2;
    for (int i = 0; i < 4; ++i) { r -= w[i]; if (r < 0) { mode = 2 + i; break; } }
    if (mode == 2 && dist > range) mode = 3;
    return mode;
}

void AiHearNoise(const Vector3& pos, int team, float r, size_t emitterAi, const std::vector<PlacedInstance>& placedRef)
{
    if (r <= 0.0f || team < 1) return;
    for (size_t hj = 0; hj < g_aiUnits.size(); ++hj)
    {
        if (hj == emitterAi) continue;
        AIUnitState& h = g_aiUnits[hj];
        if (h.life != AI_LIFE_ALIVE || h.vehicle >= 0 || h.haveCachedTarget || h.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& hp = placedRef[h.placedIndex];
        if (hp.team < 1 || !IsCombatTeam(hp.team) || !IsHostile(team, hp.team)) continue;
        const float dx = pos.m_X - hp.position.m_X, dz = pos.m_Z - hp.position.m_Z, d2 = dx * dx + dz * dz;
        if (d2 > r * r) continue;
        if (d2 < 9.0f)
        {
            h.haveCachedTarget = true; h.cachedTargetIsPlayer = emitterAi == SIZE_MAX; h.cachedTargetAiIdx = emitterAi == SIZE_MAX ? (size_t)-1 : emitterAi;
            h.cachedTargetPos = pos; h.noiseSec = 0.0f; h.lookSec = 0.0f;
        }
        else if (h.noiseSec <= 0.0f) { h.noiseSec = 10.0f; h.noiseX = pos.m_X; h.noiseZ = pos.m_Z; h.noiseStop = 2.0f; ++h.noiseSerial; ++g_whyTgt[6]; }
    }
}

bool  g_squadOldDbg = false;
bool  g_squadTrace = false;
float g_squadHoldSec = 0.0f;
bool  g_squadHoldDone = false;
int   g_squadCap = 1;
uint32_t g_autoFollowJoins = 0;
bool  g_dmHuntOldDbg = false;
uint32_t g_dmHuntOrders = 0, g_dmHuntEnds = 0;
bool  g_dmHuntTrace = false;

int SquadFollowerCount()
{
    int c = 0;
    for (const AIUnitState& u : g_aiUnits) if (u.follower && u.life == AI_LIFE_ALIVE) ++c;
    return c;
}
