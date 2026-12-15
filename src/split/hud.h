
enum { SPACE_TEAM_ATT = 1, SPACE_TEAM_DEF = 2 };
static const std::string& SpaceHudSystemImage(const CriticalSystemState& s)
{
    return (s.team == SPACE_TEAM_ATT) ? g_spaceHudCrit[1] : g_spaceHudCrit[2];
}
static const char* SpaceHudSystemSlot(const CriticalSystemState& s, int playerTeam)
{
    return (s.team == playerTeam) ? "friendly/right" : "enemy/left";
}
static void DrawSpaceAssaultHud()
{
    if (!g_spaceAssaultOn || g_criticalSystems.empty()) return;
    if (g_playerTeamForScripts != 1 && g_playerTeamForScripts != 2) return;
    const int pt = g_playerTeamForScripts;
    const int et = (pt == 1) ? 2 : 1;
    const float x0 = 0.731210f, y0 = 0.075674f, gw = 0.200751f, gh = 0.201064f, half = gw * 0.5f;
    const int artFriendly = (pt == SPACE_TEAM_ATT) ? 1 : 2;
    const int artEnemy = (artFriendly == 1) ? 2 : 1;
    auto texOf = [](const std::string& n) -> GLuint { return n.empty() ? 0 : LvlTex(n.c_str()); };
    auto hasShield = [](int t) { for (const CriticalSystemState& s : g_criticalSystems) if (s.team == t && s.sysMaxShield > 0.0f) return true; return false; };
    auto tint = [](int t, float& r, float& g, float& b) {
        if (t == 1) { r = 0.55f; g = 0.72f; b = 1.0f; }
        else        { r = 1.00f; g = 0.42f; b = 0.32f; }
    };
    {
        static bool s_logged = false;
        if (!s_logged)
        {
            s_logged = true;
            checkpointf("SPACE HUD draw: player team %d (mTeamATT %d) - ship friendly \"%s\"=%u enemy \"%s\"=%u | shields %u/%u | crit %u/%u | %u system(s)",
                        pt, SPACE_TEAM_ATT,
                        g_spaceHudShip[artFriendly].c_str(), LvlTex(g_spaceHudShip[artFriendly].c_str()),
                        g_spaceHudShip[artEnemy].c_str(), LvlTex(g_spaceHudShip[artEnemy].c_str()),
                        LvlTex(g_spaceHudShield[artFriendly].c_str()), LvlTex(g_spaceHudShield[artEnemy].c_str()),
                        LvlTex(g_spaceHudCrit[1].c_str()), LvlTex(g_spaceHudCrit[2].c_str()), (unsigned)g_criticalSystems.size());
            for (size_t i = 0; i < g_criticalSystems.size(); ++i)
            {
                const CriticalSystemState& s = g_criticalSystems[i];
                if (!s.showMarker || s.markerSuppressed || s.hudX < 0.0f) continue;
                const float mx = x0 + (s.team == pt ? half : 0.0f) + s.hudX * half;
                checkpointf("SPACE HUD system \"%s\": team %d image \"%s\" slot %s hud %.2f,%.2f x %.3f y %.3f",
                            s.name.c_str(), s.team, SpaceHudSystemImage(s).c_str(), SpaceHudSystemSlot(s, pt),
                            s.hudX, s.hudY, mx, y0 + s.hudY * gh);
            }
        }
    }
    auto shieldCol = [](int t, float& r, float& g, float& b) {
        const float f = g_spaceShieldFrac[t];
        const float fl = g_spaceShieldFlash[t];
        r = 1.0f - 1.0f * f; g = (200.0f / 255.0f) * f; b = (150.0f / 255.0f) * f;
        r += (1.0f - r) * fl; g += (1.0f - g) * fl; b += (1.0f - b) * fl;
    };

    for (int pass = 0; pass < 2; ++pass)
    {
        auto drawHalf = [&](int t, int art, float x) {
            if (pass == 0 && !hasShield(t)) return;
            float r, g, b;
            if (pass == 0) shieldCol(t, r, g, b); else tint(t, r, g, b);
            const std::string& nm = (pass == 0) ? g_spaceHudShield[art] : g_spaceHudShip[art];
            DrawHudBar(texOf(nm), x, y0, half, gh, 1.0f, r, g, b, pass == 0 ? 0.9f : 1.0f);
        };
        drawHalf(et, artEnemy, x0);
        drawHalf(pt, artFriendly, x0 + half);
    }
    for (size_t i = 0; i < g_criticalSystems.size(); ++i)
    {
        const CriticalSystemState& s = g_criticalSystems[i];
        if (s.markerSuppressed || !s.showMarker || s.team < 1 || s.team > 2) continue;
        if (s.hudX < 0.0f || s.hudY < 0.0f) continue;
        const float mx = x0 + (s.team == pt ? half : 0.0f) + s.hudX * half;
        const float my = y0 + s.hudY * gh;
        const float mw = gw * 0.15f, mh = gh * 0.15f;
        float r = 0.0f, g = 0.0f, b = 0.0f;
        if (s.alive)
        {
            const float hf = CriticalHealthFraction((int)i);
            if (hf <= 0.5f) { const float k = hf * 2.0f; r = 1.0f; g = k; b = 0.0f; }
            else            { const float k = (hf - 0.5f) * 2.0f; r = 1.0f - k; g = 1.0f; b = 0.0f; }
            const float fl = s.hudFlash; r += (1.0f - r) * fl; g += (1.0f - g) * fl; b += (1.0f - b) * fl;
        }
        DrawHudBar(texOf(SpaceHudSystemImage(s)), mx - mw * 0.5f, my - mh * 0.5f, mw, mh, 1.0f, r, g, b, 1.0f);
    }
}

static size_t HudPlayerHullPlaced()
{
    if (g_playerVehicle < 0 || (size_t)g_playerVehicle >= g_vehicles.size()) return SIZE_MAX;
    return g_vehicles[(size_t)g_playerVehicle].placedIndex;
}

static int HudPickVehicleTarget(const Vector3& start, const Vector3& dir, float angleRad, float range, bool allowFriendly,
                                int playerTeam, int playerVehicle, const std::vector<ModelData>& models,
                                const std::vector<PlacedInstance>& placedRef, bool requireLos, float* outPrio = nullptr,
                                size_t mePlaced = SIZE_MAX)
{
    int best = -1; float bestPrio = 1e30f;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if ((!v.alive && !v.isTurret) || (int)vi == playerVehicle || v.placedIndex >= placedRef.size()) continue;
        if (!allowFriendly && v.team == playerTeam) continue;
        const PlacedInstance& vpi = placedRef[v.placedIndex];
        if (vpi.modelIndex >= models.size()) continue;
        const ModelData& vmd = models[vpi.modelIndex];
        const Vector3 c0 = QuatRotateVector(vpi.rotation, vmd.boundCenter);
        const Vector3 c(vpi.position.m_X + c0.m_X, vpi.position.m_Y + c0.m_Y, vpi.position.m_Z + c0.m_Z);
        const float radius = fmaxf(vmd.boundRadius, 0.5f);
        const float tx = c.m_X - start.m_X, ty = c.m_Y - start.m_Y, tz = c.m_Z - start.m_Z;
        const float along = tx * dir.m_X + ty * dir.m_Y + tz * dir.m_Z;
        if (along < 0.0f || along > radius + range) continue;
        const float ox = tx - dir.m_X * along, oy = ty - dir.m_Y * along, oz = tz - dir.m_Z * along;
        const float off2 = ox * ox + oy * oy + oz * oz;
        const float cone = along * angleRad + radius;
        if (off2 > cone * cone) continue;
        const float prio = off2 * 16.0f + along;
        if (prio >= bestPrio) continue;
        if (requireLos)
        {
            const float len = sqrtf(tx * tx + ty * ty + tz * tz);
            if (len > radius + 0.05f)
            {
                const Vector3 d(tx / len, ty / len, tz / len);
                float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
                const bool blocked = FireRayHitTest(start, d, len - radius, models, placedRef, hd, hp, SIZE_MAX, true, &hitPlaced);
                if (blocked && hitPlaced != v.placedIndex && hitPlaced != mePlaced) continue;
            }
        }
        bestPrio = prio; best = (int)vi;
    }
    if (outPrio) *outPrio = (best >= 0) ? bestPrio : -1.0f;
    return best;
}

static bool HudTargetStillValid(int veh, const Vector3& start, const Vector3& dir, float angleRad, float range,
                                const std::vector<ModelData>& models, const std::vector<PlacedInstance>& placedRef,
                                float* outPrio = nullptr, int playerVehicle = -1, size_t mePlaced = SIZE_MAX)
{
    if (veh < 0 || (size_t)veh >= g_vehicles.size()) return false;
    if (veh == playerVehicle) return false;
    const VehicleState& v = g_vehicles[(size_t)veh];
    if ((!v.alive && !v.isTurret) || v.placedIndex >= placedRef.size()) return false;
    const PlacedInstance& vpi = placedRef[v.placedIndex];
    if (vpi.modelIndex >= models.size()) return false;
    const ModelData& vmd = models[vpi.modelIndex];
    const Vector3 c0 = QuatRotateVector(vpi.rotation, vmd.boundCenter);
    const Vector3 c(vpi.position.m_X + c0.m_X, vpi.position.m_Y + c0.m_Y, vpi.position.m_Z + c0.m_Z);
    const float radius = fmaxf(vmd.boundRadius, 0.5f);
    const float tx = c.m_X - start.m_X, ty = c.m_Y - start.m_Y, tz = c.m_Z - start.m_Z;
    const float along = tx * dir.m_X + ty * dir.m_Y + tz * dir.m_Z;
    if (along < 0.0f || along > radius + range) return false;
    const float ox = tx - dir.m_X * along, oy = ty - dir.m_Y * along, oz = tz - dir.m_Z * along;
    const float off2 = ox * ox + oy * oy + oz * oz;
    const float cone = along * angleRad + radius;
    if (off2 > cone * cone) return false;
    const float len = sqrtf(tx * tx + ty * ty + tz * tz);
    if (len > radius + 0.05f)
    {
        const Vector3 d(tx / len, ty / len, tz / len);
        float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
        const bool blocked = FireRayHitTest(start, d, len - radius, models, placedRef, hd, hp, SIZE_MAX, true, &hitPlaced);
        if (blocked && hitPlaced != v.placedIndex && hitPlaced != mePlaced) return false;
    }
    if (outPrio) *outPrio = off2 * 16.0f + along;
    return true;
}

struct HudSpaceTarget { int kind = 0; int index = -1; float prio = -1.0f; };
struct HudSpaceReject { int kind = 0; int index = -1; float prio = 1e30f; size_t blockedBy = SIZE_MAX; };
static std::string HudClassNameLabel(const std::string& cls)
{
    std::string tn = cls;
    for (const char* pre : { "rep_", "cis_", "imp_", "all_" })
        if (tn.compare(0, strlen(pre), pre) == 0) { tn = tn.substr(strlen(pre)); break; }
    for (char& c : tn) { if (c == '_') c = ' '; else c = (char)toupper((unsigned char)c); }
    return LocString(LocKeyForClass(cls, false), tn);
}
static bool HudTargetPrioOk(const Vector3& start, const Vector3& dir, float angleRad, float range,
                            const Vector3& c, float radius, float& outPrio)
{
    const float tx = c.m_X - start.m_X, ty = c.m_Y - start.m_Y, tz = c.m_Z - start.m_Z;
    const float along = tx * dir.m_X + ty * dir.m_Y + tz * dir.m_Z;
    if (along < 0.0f || along > radius + range) return false;
    const float ox = tx - dir.m_X * along, oy = ty - dir.m_Y * along, oz = tz - dir.m_Z * along;
    const float off2 = ox * ox + oy * oy + oz * oz;
    const float cone = along * angleRad + radius;
    if (off2 > cone * cone) return false;
    outPrio = off2 * 16.0f + along;
    return true;
}
static bool HudTargetLineClear(const Vector3& start, const Vector3& c, float radius,
                               const std::vector<ModelData>& models, const std::vector<PlacedInstance>& placedRef,
                               size_t ownerPlaced, size_t* outBlockedBy = nullptr, size_t mePlaced = SIZE_MAX)
{
    const float tx = c.m_X - start.m_X, ty = c.m_Y - start.m_Y, tz = c.m_Z - start.m_Z;
    const float len = sqrtf(tx * tx + ty * ty + tz * tz);
    if (!(len > radius + 0.05f)) return true;
    const Vector3 d(tx / len, ty / len, tz / len);
    float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
    const bool blocked = FireRayHitTest(start, d, len - radius, models, placedRef, hd, hp, SIZE_MAX, true, &hitPlaced);
    if (blocked && hitPlaced != ownerPlaced && hitPlaced != mePlaced)
    {
        if (outBlockedBy != nullptr) *outBlockedBy = hitPlaced;
        return false;
    }
    return true;
}
static HudSpaceTarget HudPickSpaceTarget(const Vector3& start, const Vector3& dir, float angleRad, float range,
                                         const std::vector<ModelData>& models, const std::vector<PlacedInstance>& placedRef,
                                         bool buildings, bool systems, HudSpaceReject* outReject = nullptr,
                                         size_t mePlaced = SIZE_MAX)
{
    if (buildings) ResolvePlacedDestructibles();
    HudSpaceTarget best;
    float bestRej = 1e30f;
    auto consider = [&](const Vector3& c, float radius, int kind, int index, size_t ownerPlaced)
    {
        if (!(radius > 0.0f)) return;
        float prio = -1.0f;
        if (!HudTargetPrioOk(start, dir, angleRad, range, c, radius, prio)) return;
        if (best.index >= 0 && prio >= best.prio) return;
        size_t blockedBy = SIZE_MAX;
        if (!HudTargetLineClear(start, c, radius, models, placedRef, ownerPlaced, &blockedBy, mePlaced))
        {
            if (outReject != nullptr && prio < bestRej)
            {
                bestRej = prio;
                outReject->kind = kind; outReject->index = index; outReject->prio = prio;
                outReject->blockedBy = blockedBy;
            }
            return;
        }
        best.kind = kind; best.index = index; best.prio = prio;
    };
    if (buildings)
    {
        for (size_t i = 0; i < g_placedDestructibles.size(); ++i)
        {
            const PlacedDestructibleState& s = g_placedDestructibles[i];
            if (s.placed == SIZE_MAX || s.maxHp <= 0.0f) continue;
            consider(s.colCenter, s.colRadius, 1, (int)i, s.placed);
        }
    }
    if (systems)
    {
        for (size_t i = 0; i < g_criticalSystems.size(); ++i)
        {
            const CriticalSystemState& s = g_criticalSystems[i];
            if (!s.alive || s.placed == SIZE_MAX || s.geomRadius <= 0.0f) continue;
            consider(s.aimPos, fmaxf(s.geomRadius, s.colRadius), 2, (int)i, s.placed);
        }
    }
    return best;
}

struct HudBarWeaponInfo { const WeaponStats* w = nullptr; float range = 0.0f; float angleRad = 0.0f; bool seat = false; };

static float HudExtremeRange(const WeaponStats& w)
{
    float r = 0.0f;
    if (w.boltVelocity > 0.0f && w.ordLifeSpan > 0.0f) r = w.boltVelocity * w.ordLifeSpan;
    if (!(r > 0.0f)) r = w.maxRange;
    if (w.lockOnRange > r) r = w.lockOnRange;
    return r;
}

static HudBarWeaponInfo HudBarWeapon(const std::vector<VehicleState>& vehicles)
{
    HudBarWeaponInfo out;
    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < vehicles.size())
    {
        out.w = VehicleSlotWeapon(vehicles[(size_t)g_playerVehicle], SeatWeaponSlot(g_playerSeat));
        out.seat = (out.w != nullptr);
    }
    if (out.w == nullptr && g_playerWeaponValid) out.w = &PlayerWeapon();
    if (out.w == nullptr) return out;
    out.range = HudExtremeRange(*out.w);
    out.angleRad = out.w->lockOnAngle * 0.017453292f;
    return out;
}

static void DrawCtfFlagHud();
static void DrawCtfCarrierHints(const Vector3& camPos, float camYaw, float camPitch);
static bool CtfHudFlagMode();
static bool g_teamPtsOld = false;
static void DrawCampObjectiveHud(const Vector3& camPos, float camYaw, float camPitch, const std::vector<PlacedInstance>& placed,
                                 const std::vector<ModelData>& uniqueModels);
static void ObjMarkerZoomRig(float& soldierYaw, float& soldierPitch, const Vector3& camPos, float camYaw, float camPitch,
                             const std::vector<PlacedInstance>& placed);
static float ObjMarkerZoomNow();
static bool ObjMarkerZOld();
static void DrawTargetMgrHud(const Vector3& camPos, float camYaw, float camPitch, const std::vector<PlacedInstance>& placed,
                             const std::vector<ModelData>& uniqueModels)
{
    if (!g_tmgr.active || g_targetMgrOldDbg || g_playerVehicle != g_tmgr.ownVeh || g_playerSeat != 0) return;
    const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
    const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);
    const bool zOld = ObjMarkerZOld();
    const float tanV = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f) / (zOld ? 1.0f : ObjMarkerZoomNow());
    const float tanH = tanV * (float)SCREEN_W / (float)SCREEN_H;
    const float w43Marker = zOld ? 1.0f : HudW43();
    const float rc = cosf(CamRollNow()), rs = sinf(CamRollNow());
    const float kSafe = 0.9f;
    const GLuint texHint = LvlTex("hud_target_hint_onscreen"), texLock = LvlTex("hud_target_onscreen"), texPtr = LvlTex("hud_target_pointer_solid");
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glEnable(GL_TEXTURE_2D);
    auto quad = [&](GLuint tex, float px, float py, float x0, float y0, float x1, float y1, float rot, float sc,
                    float u0, float v0, float u1, float v1, float r, float g, float b, float a) {
        if (tex == 0) return;
        glBindTexture(GL_TEXTURE_2D, tex);
        glColor4f(r, g, b, a);
        const float c = cosf(rot), sn = sinf(rot);
        auto P = [&](float x, float y, float u, float v) { x *= sc; y *= sc; glTexCoord2f(u, v); glVertex2f(px + x * c - y * sn, py + x * sn + y * c); };
        glBegin(GL_TRIANGLES);
        P(x0, y0, u0, v0); P(x1, y0, u1, v0); P(x1, y1, u1, v1);
        P(x0, y0, u0, v0); P(x1, y1, u1, v1); P(x0, y1, u0, v1);
        glEnd();
    };
    const float mt = fmodf(MissionClockSec(), 1.0f);
    int drawn = 0;
    for (const TargetMgrSlot& sl : g_tmgr.slot)
    {
        if (sl.veh < 0 || !TmgrIdValid(sl.veh)) continue;
        const Vector3 c = TmgrCenter(sl.veh, placed, uniqueModels);
        const Vector3 d(c.m_X - camPos.m_X, c.m_Y - camPos.m_Y, c.m_Z - camPos.m_Z);
        const float dist = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
        const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
        const float vx = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z, vy = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
        float nx = (vx * rc - vy * rs) / (fmaxf(fabsf(z), 0.01f) * tanH), ny = (vx * rs + vy * rc) / (fmaxf(fabsf(z), 0.01f) * tanV);
        if (z < 0.0f) { nx = -nx; ny = -ny; }
        bool off = false;
        if (z <= 0.0f || fabsf(nx) > kSafe || fabsf(ny) > kSafe)
        {
            const float k = (fabsf(nx) >= fabsf(ny)) ? kSafe / fmaxf(fabsf(nx), 1e-4f) : kSafe / fmaxf(fabsf(ny), 1e-4f);
            nx *= k; ny *= k; off = true;
        }
        const float sx = (0.5f + 0.5f * nx) * SCREEN_W, sy = (0.5f - 0.5f * ny) * SCREEN_H;
        float ft = (dist - 200.0f) / 1500.0f; ft = fmaxf(0.0f, fminf(1.0f, ft));
        if (sl.locked)
        {
            if (off)
            {
                float t2 = fmaxf(0.0f, fminf(1.0f, (dist - 100.0f) / 400.0f));
                const float sc = 1.6f + (1.4f - 1.6f) * t2;
                const float w = 0.05f * w43Marker * SCREEN_W, h = 0.06f * SCREEN_H;
                quad(texPtr, sx, sy, -0.5f * w, -0.5f * h, 0.5f * w, 0.5f * h, atan2f(nx, ny), sc, 0, 0, 1, 1, 1.0f, 50 / 255.0f, 50 / 255.0f, 1.0f);
            }
            else
            {
                const float vs = (1.0f - ft) * 1.5f + 0.1f * ft;
                const float ls = fmaxf(0.9f, fminf(1.4f, vs));
                const float w = 0.025f * w43Marker * SCREEN_W, h = 0.030f * SCREEN_H;
                const float hw = w * vs, hh = h * vs;
                const float blend = fabsf(mt - 0.5f) * 2.0f, pc = sl.visible ? 1.0f : 0.25f;
                const float r = 1.0f * blend + pc * (1.0f - blend), g = (50 / 255.0f) * blend + pc * (1.0f - blend), b = g;
                const float cx[4] = { sx - hw, sx + hw, sx + hw, sx - hw }, cy[4] = { sy - hh, sy - hh, sy + hh, sy + hh };
                for (int q = 0; q < 4; ++q)
                    quad(texLock, cx[q], cy[q], -w, -h, 0.0f, 0.0f, q * 1.5707964f, ls, 0.0f, 0.0f, 0.5f, 0.5f, r, g, b, 1.0f);
            }
            ++drawn; continue;
        }
        if (off) continue;
        const float sc = (1.0f - ft) * 0.7f + 0.25f * ft;
        const float w = 0.05f * w43Marker * SCREEN_W, h = 0.06f * SCREEN_H;
        const float r = sl.friendly ? 0.0f : 175 / 255.0f, g = sl.friendly ? 86 / 255.0f : 0.0f, b = sl.friendly ? 213 / 255.0f : 0.0f;
        quad(texHint, sx, sy, -0.5f * w, -h, 0.5f * w, 0.0f, 0.0f, sc, 0, 0, 1, 1, r, g, b, sl.visible ? 1.0f : 0.4f);
        ++drawn;
    }
    struct LockInfo { bool on = false; std::string name, pilot; float frac = 0.0f, dist = 0.0f, r = 1, g = 1, b = 1; int dir = 0; };
    LockInfo li;
    const int lk = g_tmgr.lockedVeh;
    if (lk >= 0 && TmgrIdValid(lk) && (size_t)g_playerVehicle < g_vehicles.size())
    {
        const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
        const Vector3 c = TmgrCenter(lk, placed, uniqueModels);
        Vector3 me = camPos, up(0.0f, 1.0f, 0.0f);
        if (pv.placedIndex < placed.size()) { me = placed[pv.placedIndex].position; up = QuatRotateVector(placed[pv.placedIndex].rotation, Vector3(0.0f, 1.0f, 0.0f)); }
        const Vector3 d(c.m_X - me.m_X, c.m_Y - me.m_Y, c.m_Z - me.m_Z);
        li.dist = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
        const float dot = li.dist > 1e-3f ? (d.m_X * up.m_X + d.m_Y * up.m_Y + d.m_Z * up.m_Z) / li.dist : 0.0f;
        li.dir = fabsf(dot) > 0.2f ? (dot > 0.0f ? 1 : -1) : 0;
        int team = 0;
        if (lk >= kTmgrSys)
        {
            const int si = lk - kTmgrSys;
            const CriticalSystemState& cs = g_criticalSystems[(size_t)si];
            team = cs.team; li.name = HudClassNameLabel(cs.className);
            const float sh = CriticalShieldFraction(cs.team);
            li.frac = sh > 0.0001f ? sh : (cs.sysMaxHealth > 0.0f ? fmaxf(0.0f, cs.sysHealth) / cs.sysMaxHealth : 0.0f);
        }
        else
        {
            const VehicleState& tv = g_vehicles[(size_t)lk];
            auto tdit = g_vehicleClassDefs.find(tv.cls);
            team = tv.team; li.name = HudClassNameLabel(tv.cls);
            if (!g_lockNameOld)
                for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
                    if (g_aiUnits[ui].vehicle == lk && g_aiUnits[ui].vehicleSeat == 0)
                    { li.pilot = AiDisplayName(ui, g_aiUnits[ui].homeTeam); break; }
            li.frac = fmaxf(0.0f, tv.hitPoints) / fmaxf(1.0f, tdit != g_vehicleClassDefs.end() ? tdit->second.maxHealth : 1.0f);
        }
        li.frac = fmaxf(0.0f, fminf(1.0f, li.frac));
        if (team < 1)                       { li.r = 0.85f; li.g = 0.85f; li.b = 0.85f; }
        else if (IsHostile(g_tmgr.myTeam, team)) { li.r = 150 / 255.0f; li.g = 30 / 255.0f; li.b = 30 / 255.0f; }
        else                                { li.r = 1 / 255.0f; li.g = 86 / 255.0f; li.b = 213 / 255.0f; }
        li.on = true;
    }
    const float w43 = HudW43();
    const float kLk = g_lockHudOld ? 1.0f : 1.25f;
    const float gX = 0.771629f, gY = 0.741757f, gA = 0.5f;
    auto X = [&](float f) { return g_lockHudOld ? (0.5f + (gX + f - 0.5f) * w43) * SCREEN_W : (gX + f * w43 * kLk) * SCREEN_W; };
    auto Y = [&](float f) { return gY + f * kLk; };
    if (li.on && li.dir != 0)
    {
        const float pulse = 0.5f + 0.5f * cosf(MissionClockSec() * 0.75f * 6.2831853f);
        const float w = 0.05f * 0.59f * w43 * kLk * SCREEN_W, h = 0.05f * 0.59f * kLk * SCREEN_H;
        quad(LvlTex("player_icon"), X(-0.031620f), Y(0.109253f) * SCREEN_H, -0.5f * w, -0.5f * h, 0.5f * w, 0.5f * h,
             li.dir > 0 ? 0.0f : 3.14159265f, 1.0f, 0, 0, 1, 1, li.r, li.g, li.b, gA * (0.4f + 0.6f * pulse));
    }
    glColor4f(1, 1, 1, 1);
    ApplyPass(PASS_WORLD_BASELINE);
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    if (li.on)
    {
        const float bw = 0.293620f * w43 * kLk, bh = 0.042034f * 0.474493f * kLk, fw = 0.275464f * w43 * kLk, fh = 0.020224f * 0.474493f * kLk;
        DrawHudBar(g_hudBarTexId, X(0.0f) / SCREEN_W - bw * 0.5f, Y(0.036624f), bw, bh, 1.0f, 0.0f, 0.0f, 0.0f, gA, 0.0f, 0.5f, 1.0f, 1.0f);
        DrawHudBar(g_hudBarTexId, X(0.0f) / SCREEN_W - fw * 0.5f, Y(0.041337f), fw, fh, li.frac, li.r, li.g, li.b, gA, 0.0f, 0.5f, 1.0f, 1.0f);
        const float sc = g_lockHudOld ? 0.5f : 0.55f * kLk, cap = 0.0208f * sc / 0.6f;
        std::string up = li.name; for (char& ch : up) ch = (char)toupper((unsigned char)ch);
        const float tw = RealTextWidth(g_uiFont, up.c_str(), sc);
        DrawHudText(up.c_str(), X(0.009839f) - tw * 0.5f, (Y(0.008252f) + cap) * SCREEN_H, sc, 0.0f, 0.0f, 0.0f, gA);
        DrawHudText(up.c_str(), X(0.006355f) - tw * 0.5f, (Y(0.004276f) + cap) * SCREEN_H, sc, 1.0f, 1.0f, 1.0f, gA);
        if (!li.pilot.empty())
        {
            std::string pn = li.pilot; for (char& ch : pn) ch = (char)toupper((unsigned char)ch);
            const float pw = RealTextWidth(g_uiFont, pn.c_str(), sc);
            DrawHudText(pn.c_str(), X(0.011889f) - pw * 0.5f, (Y(0.061957f) + cap) * SCREEN_H, sc, 0.0f, 0.0f, 0.0f, gA);
            DrawHudText(pn.c_str(), X(0.007546f) - pw * 0.5f, (Y(0.057666f) + cap) * SCREEN_H, sc, 1.0f, 1.0f, 1.0f, gA);
        }
        char db[24]; snprintf(db, sizeof db, "%.0f", li.dist);
        DrawHudText(db, X(-0.011560f), (Y(0.094487f) + cap) * SCREEN_H, sc, 0.0f, 0.0f, 0.0f, gA);
        DrawHudText(db, X(-0.015466f), (Y(0.089712f) + cap) * SCREEN_H, sc, 1.0f, 1.0f, 1.0f, gA);
    }
    if ((size_t)g_playerVehicle < g_vehicles.size())
    {
        const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
        if (pv.lockTarget >= 0 && (size_t)pv.lockTarget < g_vehicles.size())
        {
            const Vector3 c = TmgrCenter(pv.lockTarget, placed, uniqueModels);
            const Vector3 d(c.m_X - camPos.m_X, c.m_Y - camPos.m_Y, c.m_Z - camPos.m_Z);
            const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
            if (z > 0.01f)
            {
                const float vx = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z, vy = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
                const float nx = (vx * rc - vy * rs) / (z * tanH), ny = (vx * rs + vy * rc) / (z * tanV);
                DrawReticulePiece(g_reticuleRocketLock, 0.26f, 1.0f, 1.0f, 1.0f, 1.0f, (0.5f + 0.5f * nx) * SCREEN_W, (0.5f - 0.5f * ny) * SCREEN_H);
            }
        }
    }
    static float s_logT = -100.0f;
    if (g_targetMgrDbg && MissionClockSec() - s_logT > 1.0f)
    {
        s_logT = MissionClockSec();
        int n = 0, vis = 0, fr = 0; for (const TargetMgrSlot& sl : g_tmgr.slot) if (sl.veh >= 0) { ++n; vis += sl.visible; fr += sl.friendly; }
        checkpointf("TARGETMGR hud t=%.1f slots %d (seen %d, friendly %d) drawn %d locked %d mask 0x%x lock %.0f m",
                    MissionClockSec(), n, vis, fr, drawn, g_tmgr.lockedVeh, (unsigned)g_tmgr.mask, g_tmgr.lockDist);
    }
}
static void DrawItemTimers(const Vector3& camPos, float camYaw, float camPitch, const std::vector<ModelData>& uniqueModels)
{
    if (g_itemTimerOld || g_missionOver) return;
    const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
    const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);
    const float tanV = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f);
    const float tanH = tanV * (float)SCREEN_W / (float)SCREEN_H;
    const float rc = cosf(CamRollNow()), rs = sinf(CamRollNow());
    const float kTiny = 0.55f;
    int drawn = 0, seen = 0;
    for (const ActiveOrdnance& o : g_activeOrdnance)
    {
        if (drawn >= 8) break;
        if (!o.stuck || o.weaponIndex < 0 || (size_t)o.weaponIndex >= g_weaponTable.size()) continue;
        const WeaponStats& iw = g_weaponTable[(size_t)o.weaponIndex];
        if (iw.ordClassLabel != "mine") continue;
        if (!o.fromPlayer) continue;
        if (!(o.lifeRemaining > 0.0f) || o.lifeRemaining > 1.0e6f) continue;
        const size_t mi = iw.ordModelIndex;
        if (mi >= uniqueModels.size() || uniqueModels[mi].boundRadius <= 0.0f) continue;
        const Vector3 wp(o.pos.m_X, o.pos.m_Y + uniqueModels[mi].boundRadius * 1.2f, o.pos.m_Z);
        const Vector3 d(wp.m_X - camPos.m_X, wp.m_Y - camPos.m_Y, wp.m_Z - camPos.m_Z);
        const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
        if (z <= 0.0f) continue;
        const float dist = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
        float a = 1.0f;
        if (dist > 20.0f) { const int ia = 255 - ((int)dist - 20) * 4; if (ia <= 0) continue; a = (float)ia / 255.0f; }
        const float vx = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z, vy = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
        const float nx = (vx * rc - vy * rs) / (z * tanH), ny = (vx * rs + vy * rc) / (z * tanV);
        if (fabsf(nx) > 1.0f || fabsf(ny) > 1.0f) continue;
        const float sx = (0.5f + 0.5f * nx) * SCREEN_W, sy = (0.5f - 0.5f * ny) * SCREEN_H;
        char num[16]; snprintf(num, sizeof(num), "%d", (int)ceilf(o.lifeRemaining));
        const float tw = RealTextWidth(g_uiFont, num, kTiny);
        DrawHudText(num, sx - tw * 0.5f + 1.0f, sy + 1.0f, kTiny, 0.0f, 0.0f, 0.0f, a);
        DrawHudText(num, sx - tw * 0.5f, sy, kTiny, 67.0f / 255.0f, 167.0f / 255.0f, 242.0f / 255.0f, a);
        ++drawn; ++seen;
        if (g_itemTimerLog)
        {
            static int s_itLast[8] = { -1, -1, -1, -1, -1, -1, -1, -1 };
            static uint32_t s_itId[8] = { 0, 0, 0, 0, 0, 0, 0, 0 };
            const int slot = drawn - 1;
            if (s_itId[slot] != o.id || s_itLast[slot] != (int)ceilf(o.lifeRemaining))
            {
                s_itId[slot] = o.id; s_itLast[slot] = (int)ceilf(o.lifeRemaining);
                checkpointf("ITEMTIMER \"%s\" id %u: \"%d\" at (%.1f,%.1f) screen, %.1f m, alpha %.2f, fuse %.2f s (T1d ItemTimerDisplay)",
                            iw.name.c_str(), (unsigned)o.id, (int)ceilf(o.lifeRemaining), sx, sy, dist, a, o.lifeRemaining);
            }
        }
    }
    if (g_itemTimerLog && drawn > 0)
    {
        static float s_itClock = 0.0f;
        if (MissionClockSec() - s_itClock >= 1.0f) { s_itClock = MissionClockSec(); checkpointf("ITEMTIMER t=%.1f: %d numeral(s) drawn", MissionClockSec(), drawn); }
    }
    (void)seen;
}
template <class C> static void DrawHudPhase(C& c)
{
    auto& camPitch = c.camPitch_;
    auto& camPos = c.camPos_;
    auto& camYaw = c.camYaw_;
    auto& currentFPS = c.currentFPS_;
    auto& deltaSec = c.deltaSec_;
    auto& phaseT0 = c.phaseT0_;
    auto& placed = c.placed_;
    auto& soldier = c.soldier_;
    auto& soldierControlMode = c.soldierControlMode_;
    auto& uniqueModels = c.uniqueModels_;
    auto& usOverlay = c.usOverlay_;
    {
        phaseT0 = sceKernelGetProcessTimeWide();

        { const uint64_t tpf = sceKernelGetProcessTimeWide();
          DrawWorldPostFx();
          g_postFxUs += sceKernelGetProcessTimeWide() - tpf; }
        if (g_hudHiddenForPopup) return;
        if (g_staticSmDebugDraw && g_staticSmOn && g_postCopyProg != 0)
        {
            glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
            glViewport(0, SCREEN_H - 320, 320, 320);
            glUseProgram(g_postCopyProg);
            if (g_uPyAlpha >= 0) glUniform1f(g_uPyAlpha, 1.0f);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_staticSmTex);
            PostQuad();
            glUseProgram(0); glBindTexture(GL_TEXTURE_2D, 0);
            glViewport(0, 0, SCREEN_W, SCREEN_H);
        }
        if (g_smDebugDraw && g_smOk && g_postCopyProg != 0)
        {
            glDisable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
            glViewport(0, SCREEN_H - 256, 256, 256);
            glUseProgram(g_postCopyProg);
            if (g_uPyAlpha >= 0) glUniform1f(g_uPyAlpha, 1.0f);
            glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, g_smTex);
            PostQuad();
            glUseProgram(0); glBindTexture(GL_TEXTURE_2D, 0);
            glViewport(0, 0, SCREEN_W, SCREEN_H);
        }
        ApplyPass(PASS_HUD_2D);
        if ((g_scopeView || (g_vehScope && g_playerVehicle >= 0)) && g_camZoomFactor > 1.0f) DrawScopeOverlay();
        if (g_largeMapOn && (g_missionOver || soldier.dying || UiIsActive())) g_largeMapOn = false;
        if (g_largeMapOn)
        {
            Vector3 lp = soldier.position; float ly = soldier.yaw;
            if (g_playerVehicle >= 0 && g_vehicles[(size_t)g_playerVehicle].placedIndex < placed.size())
            { lp = placed[g_vehicles[(size_t)g_playerVehicle].placedIndex].position; ly = g_vehicles[(size_t)g_playerVehicle].yaw; }
            CampHudUpdate(UiPausesGame() ? 0.0f : deltaSec);
            DrawLargeMap(lp, ly);
            usOverlay += sceKernelGetProcessTimeWide() - phaseT0;
            return;
        }

        if (!g_shotRequestPreHud.empty()) { SaveScreenshotTGA(g_shotRequestPreHud); g_shotRequestPreHud.clear(); }
        if (soldierControlMode && !UiSpawnFlowActive())
        {
            if (g_playerDamageFlashT > 0.0f && !SpaceHitFxOldToken())
            {
                const float f = (g_playerDamageFlashDur > 0.0f) ? (g_playerDamageFlashT / g_playerDamageFlashDur) : 0.0f;
                DrawHudBar(0, 0.0f, 0.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, g_playerDamageFlashAlpha * f);
                g_playerDamageFlashT -= deltaSec;
                if (g_playerDamageFlashT <= 0.0f) { g_playerDamageFlashT = 0.0f; g_playerDamageFlashDur = 0.0f; g_playerDamageFlashAlpha = 0.0f; }
            }
            if (!soldier.dying && !g_missionOver) {
            const float HB_X = HUD_HEALTH_BAR_X, HB_Y = HUD_HEALTH_BAR_Y, HB_GROUP_ALPHA = HUD_BAR_GROUP_ALPHA;
            static int s_heroBarOld = -1;
            if (s_heroBarOld < 0) { s_heroBarOld = 0; char hb[512] = {}; if (FILE* hf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t hn = fread(hb, 1, sizeof(hb) - 1, hf); hb[hn] = 0; fclose(hf); if (strstr(hb, "hudbarold")) s_heroBarOld = 1; } }
            const bool heroBarOnly = g_playerIsHero && s_heroBarOld == 0;
            {
                static bool s_hbLogged = false;
                if (g_playerIsHero && !s_hbLogged)
                {
                    s_hbLogged = true;
                    checkpointf("HEROBAR %s (T1d HUD::GameEvents::UpdateHealth healthDisable on a hero)", heroBarOnly ? "hero: normal healthbar HIDDEN, saber bar only" : "hudbarold: BOTH bars drawn");
                }
                else if (!g_playerIsHero) s_hbLogged = false;
            }
            float healthFrac = (PlayerMaxHealthFor(soldier.isDroideka) > 0.0f) ? (soldier.health / PlayerMaxHealthFor(soldier.isDroideka)) : 0.0f;
            const VehicleClassDef* hudVeh = nullptr;
            if (g_playerVehicle >= 0)
            {
                auto hit = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls);
                if (hit != g_vehicleClassDefs.end()) hudVeh = &hit->second;
            }
            if (hudVeh != nullptr && hudVeh->maxHealth > 0.0f)
                healthFrac = fmaxf(0.0f, g_vehicles[(size_t)g_playerVehicle].hitPoints / hudVeh->maxHealth);
            const float kBarBig = 1.25f;
            const float kW43 = HudW43() * kBarBig;
            const float barAX = HB_X + HUD_HEALTH_BACKDROP_DX, barAY = HB_Y - 0.007543f;
            auto bx = [&](float x) { return barAX + (x - barAX) * kBarBig; };
            auto by = [&](float y) { return barAY + (y - barAY) * kBarBig; };
            if (!heroBarOnly)
            {
            DrawHudBar(g_hudBarTexId, bx(HB_X + HUD_HEALTH_BACKDROP_DX), by(HB_Y - 0.007543f), HUD_HEALTH_BACKDROP_W * kW43, 0.029295f * kBarBig,
                1.0f, 0.0f, 0.0f, 0.0f, 0.600000f * HB_GROUP_ALPHA,
                0.0f, 0.5f, 1.0f, 1.0f);
            {
                float hc[3] = { 0.0f, 150.0f, 213.0f };
                if (healthFrac < 0.3f) { hc[0] = 200.0f; hc[1] = 0.0f; hc[2] = 0.0f; }
                else if (healthFrac < 0.6f) { hc[0] = 255.0f; hc[1] = 200.0f; hc[2] = 50.0f; }
                DrawHudBar(g_hudBarTexId, bx(HB_X), by(HB_Y), 0.201996f * kW43, 0.014658f * kBarBig,
                    healthFrac, hc[0] / 255.0f, hc[1] * (231.0f / 255.0f) / 255.0f, hc[2] / 255.0f, HB_GROUP_ALPHA,
                    0.0f, 0.5f, 1.0f, 1.0f);
            }
            }

            {
                auto jl = g_unitClassLoadout.find(soldier.loadoutClass);
                const UnitLoadout* jb = (g_playerVehicle < 0 && jl != g_unitClassLoadout.end() && jl->second.hasJet && jl->second.jetShowHud) ? &jl->second : nullptr;
                static float s_fullFor = 99.0f;
                if (jb != nullptr)
                {
                    if (soldier.jetFuel >= 0.999f && !soldier.jetting) s_fullFor += deltaSec; else s_fullFor = 0.0f;
                    const float a = (s_fullFor < 2.0f) ? 1.0f : fmaxf(0.0f, 1.0f - (s_fullFor - 2.0f) / 1.0f);
                    if (a > 0.0f)
                    {
                        const float len = 0.182f, thick = 0.0197f * (float)SCREEN_H / (float)SCREEN_W;
                        const float x = 0.063165f * HudW43() - thick * 0.5f, y = 0.475520f - len * 0.5f;
                        DrawHudBarV(0, x - 0.003f, y - 0.006f, thick + 0.006f, len + 0.012f, 1.0f, 49.0f / 255.0f, 66.0f / 255.0f, 53.0f / 255.0f, 0.75f * a);
                        DrawHudBarV(g_hudBarTexId, x, y, thick, len, jb->jetFuelMin, 132.0f / 255.0f, 0.0f, 0.0f, 0.9f * a, 0.0f, 0.5f, 1.0f, 1.0f);
                        const bool low = soldier.jetFuel < jb->jetFuelMin && !soldier.jetting;
                        DrawHudBarV(g_hudBarTexId, x, y, thick, len, soldier.jetFuel, low ? 0.55f : 200.0f / 255.0f, low ? 0.55f : 200.0f / 255.0f, low ? 0.55f : 200.0f / 255.0f, a, 0.0f, 0.5f, 1.0f, 1.0f);
                    }
                }
                else s_fullFor = 99.0f;
            }

            const float EB_X = HUD_ENERGY_BAR_X, EB_Y = HUD_ENERGY_BAR_Y, EB_GROUP_ALPHA = HUD_BAR_GROUP_ALPHA;
            float energyFrac = (PlayerEnergyBarFor(soldier.isDroideka) > 0.0f) ? (soldier.energy / PlayerEnergyBarFor(soldier.isDroideka)) : 0.0f;
            if (hudVeh != nullptr && hudVeh->energyBar > 0.0f)
                energyFrac = g_vehicles[(size_t)g_playerVehicle].boostEnergy / hudVeh->energyBar;
            DrawHudBar(g_hudBarTexId, bx(EB_X - 0.005518f), by(EB_Y - 0.003194f), 0.212315f * kW43, 0.016690f * kBarBig,
                1.0f, 0.0f, 0.0f, 0.0f, 0.750000f * EB_GROUP_ALPHA);
            {
                const bool low = energyFrac <= 0.25f;
                DrawHudBar(g_hudBarTexId, bx(EB_X + 0.000031f), by(EB_Y + 0.000026f), 0.201996f * kW43, 0.007658f * kBarBig,
                    energyFrac, low ? 1.0f : 209.0f / 255.0f, low ? 0.0f : 168.0f / 255.0f, low ? 0.0f : 41.0f / 255.0f, 0.750000f * EB_GROUP_ALPHA);
            }

            {
                char ammoText[24];
                {
                    auto slotTotal = [&](int slot) -> int {
                        if (slot < 0) return -1;
                        int total = 0;
                        if ((size_t)slot < soldier.slotClip.size())
                            total += (slot == soldier.weaponSlot)
                                   ? soldier.ammoInClip : soldier.slotClip[(size_t)slot];
                        if ((size_t)slot < soldier.slotReserve.size())
                            total += soldier.slotReserve[(size_t)slot];
                        return total;
                    };
                    const float kAmmoScale = 0.78f;
                    char t[32];

                    {
                        const float pxPerUnit = 0.0271f * SCREEN_H * 1.45f, xm = 1.0f / 1.45f;
                        const float r0 = 5.1306f * pxPerUnit, r1 = 3.0875f * pxPerUnit;
                        if (g_hudWeaponBackdropModel[0] != (size_t)-1)
                            DrawHudWeaponModel(uniqueModels, g_hudWeaponBackdropModel[0], 0.0767f + r0 * xm / SCREEN_W, 0.791f, r0, true, xm);
                        if (g_hudWeaponBackdropModel[1] != (size_t)-1)
                            DrawHudWeaponModel(uniqueModels, g_hudWeaponBackdropModel[1], 0.0767f + r1 * xm / SCREEN_W, 0.727f, r1, true, xm);
                    }

                    if (g_playerVehicle >= 0)
                    {
                        const VehicleState& av = g_vehicles[(size_t)g_playerVehicle];
                        auto adit = g_vehicleClassDefs.find(av.cls);
                        auto drawAmmo = [&](int vslot, float cxF, float cyF, float tx, float ty) {
                            if (adit == g_vehicleClassDefs.end()) return;
                            const VehicleClassDef::WeaponSection* sec = (vslot >= 2)
                                ? ((size_t)(vslot - 2) < adit->second.gunSeats.size() ? &adit->second.gunSeats[(size_t)(vslot - 2)].weapon : nullptr)
                                : ((size_t)vslot < adit->second.weapons.size() ? &adit->second.weapons[(size_t)vslot] : nullptr);
                            const WeaponStats* w = VehicleSlotWeapon(av, vslot);
                            if (sec == nullptr || w == nullptr) return;
                            if (sec->weaponAmmo <= 0 || w->roundsPerClip <= 0.0f)
                            {
                                DrawHudWeaponModel(uniqueModels, g_hudInfiniteAmmoModel, cxF, cyF, 12.0f * (SCREEN_W / 960.0f), true);
                            }
                            else
                            {
                                snprintf(t, sizeof(t), "%d", sec->weaponAmmo * (int)w->roundsPerClip);
                                DrawHudText(t, tx * SCREEN_W, ty * SCREEN_H, kAmmoScale, 0.1f, 0.1f, 0.1f, 1.0f);
                            }
                        };
                        drawAmmo(SeatWeaponSlot(g_playerSeat), 0.096f, 0.789f, 0.0836f, 0.806f);
                        if (g_playerSeat == 0 && adit != g_vehicleClassDefs.end() && adit->second.weapons.size() > 1)
                            drawAmmo(1, 0.096f, 0.731f, 0.0836f, 0.742f);
                    }
                    else
                    {
                    const int primaryTotal = slotTotal(soldier.weaponSlot);
                    if (primaryTotal >= 0 && g_playerWeaponValid && g_playerWeapon.roundsPerClip <= 0.0f && g_hudInfiniteAmmoModel != (size_t)-1)
                        DrawHudWeaponModel(uniqueModels, g_hudInfiniteAmmoModel, 0.096f, 0.789f, 12.0f * (SCREEN_W / 960.0f), true);
                    else if (primaryTotal >= 0)
                    {
                        snprintf(t, sizeof(t), "%d", primaryTotal);
                        DrawHudText(t, 0.0836f * SCREEN_W, 0.806f * SCREEN_H, kAmmoScale, 0.1f, 0.1f, 0.1f, 1.0f);
                    }
                    const int secTotal = slotTotal(soldier.offhandSlot);
                    if (secTotal >= 0)
                    {
                        const WeaponStats* ow = nullptr;
                        auto olit = g_unitClassLoadout.find(soldier.loadoutClass);
                        if (olit != g_unitClassLoadout.end() && soldier.offhandSlot >= 0
                            && (size_t)soldier.offhandSlot < olit->second.slotWeapon.size())
                        {
                            const int owi = olit->second.slotWeapon[(size_t)soldier.offhandSlot];
                            if (owi >= 0 && (size_t)owi < g_weaponTable.size()) ow = &g_weaponTable[(size_t)owi];
                        }
                        if (ow != nullptr && ow->roundsPerClip <= 0.0f && g_hudInfiniteAmmoModel != (size_t)-1)
                            DrawHudWeaponModel(uniqueModels, g_hudInfiniteAmmoModel, 0.096f, 0.742f, 12.0f * (SCREEN_W / 960.0f), true);
                        else
                        {
                            snprintf(t, sizeof(t), "%d", secTotal);
                            DrawHudText(t, 0.0836f * SCREEN_W, 0.742f * SCREEN_H, kAmmoScale, 0.1f, 0.1f, 0.1f, 1.0f);
                        }
                    }
                    }
                }
            }

            {
                static bool s_iconsLogged = false;
                const GLuint iconKills = LvlTex("stats_kills");
                const GLuint iconPoints = LvlTex("points");
                if (!s_iconsLogged)
                {
                    s_iconsLogged = true;
                    checkpointf("SCORE HUD: icons stats_kills %u points %u", (unsigned)iconKills, (unsigned)iconPoints);
                }
                if (g_scoreTfDbg)
                {
                    static char s_tfLast[96] = {};
                    GLfloat pj[16] = {}, mv[16] = {};
                    glGetFloatv(GL_PROJECTION_MATRIX, pj);
                    glGetFloatv(GL_MODELVIEW_MATRIX, mv);
                    char tf[96];
                    snprintf(tf, sizeof(tf), "P[%.4f %.4f %.4f %.4f] M[%.4f %.4f %.4f %.4f]", pj[0], pj[5], pj[10], pj[15], mv[0], mv[5], mv[10], mv[15]);
                    if (strcmp(tf, s_tfLast) != 0)
                    {
                        strcpy(s_tfLast, tf);
                        auto screenOf = [&](float x, float y, float& sx, float& sy) {
                            const float ex = mv[0] * x + mv[4] * y + mv[12], ey = mv[1] * x + mv[5] * y + mv[13];
                            const float ez = mv[2] * x + mv[6] * y + mv[14], ew = mv[3] * x + mv[7] * y + mv[15];
                            const float cx = pj[0] * ex + pj[4] * ey + pj[8] * ez + pj[12] * ew;
                            const float cy = pj[1] * ex + pj[5] * ey + pj[9] * ez + pj[13] * ew;
                            const float cw = pj[3] * ex + pj[7] * ey + pj[11] * ez + pj[15] * ew;
                            sx = (0.5f + 0.5f * (cw != 0.0f ? cx / cw : 0.0f)) * SCREEN_W;
                            sy = (0.5f - 0.5f * (cw != 0.0f ? cy / cw : 0.0f)) * SCREEN_H;
                        };
                        const float iconS2 = 0.042f * SCREEN_H, iconX2 = 0.058f * SCREEN_W, base2 = 0.487f * SCREEN_H;
                        float ax, ay, bx, by;
                        screenOf(iconX2, base2 - iconS2 * 0.82f, ax, ay);
                        screenOf(iconX2 + iconS2, base2 - iconS2 * 0.82f + iconS2, bx, by);
                        checkpointf("SCOREPOP icons: stats_kills %u points %u, kill icon inherited-matrices (%.1f,%.1f)-(%.1f,%.1f) px | own 2D block (%.1f,%.1f)-(%.1f,%.1f) px, screen %dx%d [%s] %s",
                                    (unsigned)iconKills, (unsigned)iconPoints, ax, ay, bx, by, iconX2, base2 - iconS2 * 0.82f, iconX2 + iconS2,
                                    base2 - iconS2 * 0.82f + iconS2, SCREEN_W, SCREEN_H, tf, g_uiBlitOldDbg ? "old rule: inherited matrices" : "own 2D block");
                    }
                }
                g_scorePopup.t += deltaSec;
                {
                    static int s_lastAwardPts = 0;
                    const int now = PlayerScoreTotal();
                    if (now > s_lastAwardPts && !g_playerIsHero)
                    {
                        const std::string& cls = soldier.loadoutClass;
                        auto lit = g_unitClassLoadout.find(cls);
                        bool hasAward = false, anyAward = false;
                        if (lit != g_unitClassLoadout.end())
                            for (size_t si = 0; si < lit->second.slotName.size(); ++si)
                                if (IsAwardSlot(lit->second, si))
                                {
                                    anyAward = true;
                                    if (!g_awardUnlocked[cls]) hasAward = true;
                                }
                        if (anyAward)
                        {
                            g_classPoints[cls] += now - s_lastAwardPts;
                            if (hasAward && g_classPoints[cls] >= kAwardUnlockPoints)
                            {
                                g_awardUnlocked[cls] = true;
                                std::string label = "AWARD";
                                for (size_t si = 0; si < lit->second.slotName.size(); ++si)
                                    if (IsAwardSlot(lit->second, si) && lit->second.slotWeapon[si] >= 0
                                        && (size_t)lit->second.slotWeapon[si] < g_weaponTable.size())
                                    {
                                        const std::string& an = g_weaponTable[(size_t)lit->second.slotWeapon[si]].name;
                                        if (an.find("pistol") != std::string::npos) label = "GUNSLINGER";
                                        else if (an.find("shotgun") != std::string::npos) label = "FRENZY";
                                        else if (an.find("rocket") != std::string::npos) label = "DEMOLITION";
                                        else if (an.find("sniper") != std::string::npos) label = "MARKSMAN";
                                        else if (an.find("rifle") != std::string::npos) label = "REGULATOR";
                                        else if (an.find("blaster") != std::string::npos) label = "TECHNICIAN";
                                        break;
                                    }
                                std::string mkey = label;
                                for (char& ch : mkey) ch = (char)tolower((unsigned char)ch);
                                g_awardToast = LocString("game.awards.medal." + mkey, label);
                                for (char& ch : g_awardToast) ch = (char)toupper((unsigned char)ch);
                                g_awardToastT = 0.0f;
                                checkpointf("SCORE unlock: class \"%s\" earned its award weapon at %d points (%s)",
                                            cls.c_str(), g_classPoints[cls], label.c_str());
                            }
                        }
                    }
                    s_lastAwardPts = now;
                }
                if (g_awardToastT < 4.0f)
                {
                    g_awardToastT += deltaSec;
                    const float ta = (g_awardToastT < 3.0f) ? 1.0f : fmaxf(0.0f, 1.0f - (g_awardToastT - 3.0f));
                    const float tw = RealTextWidth(g_uiFont, g_awardToast.c_str(), 0.8f);
                    const float tx = g_medalRightDbg ? SCREEN_W - tw - 0.035f * SCREEN_W : kFeedX * SCREEN_W;
                    const float ty = g_medalRightDbg ? SCREEN_H * 0.20f : kFeedY * SCREEN_H;
                    {
                        static std::string s_loggedToast;
                        if (s_loggedToast != g_awardToast)
                        {
                            s_loggedToast = g_awardToast;
                            checkpointf("SCOREPOP toast \"%s\" at viewport (%.4f, %.4f) - %s", g_awardToast.c_str(),
                                        tx / SCREEN_W, ty / SCREEN_H,
                                        g_medalRightDbg ? "old rule: top right" : "T1 player1systemMessages: top left");
                        }
                    }
                    DrawHudText(g_awardToast.c_str(), tx + 1.0f, ty + 1.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.7f * ta);
                    DrawHudText(g_awardToast.c_str(), tx, ty, 0.8f, 32.0f / 255.0f, 223.0f / 255.0f, 223.0f / 255.0f, ta);
                }
                {
                    static float s_bA = -1.0f, s_bRate = 0.0f;
                    if (g_boundsWarnT >= 0.0f && !soldier.dying)
                    {
                        if (s_bA < 0.0f) { s_bA = 254.0f; s_bRate = 0.0f; }
                        else if (!UiPausesGame()) { s_bA += deltaSec * s_bRate; s_bRate += deltaSec * (128.0f - s_bA) * 500.0f; s_bA = fmaxf(2.0f, fminf(255.0f, s_bA)); }
                        static const std::string s_bTxt = LocString("game.tooltips.leaving_battlefield", "Leaving Battlefield");
                        const float bw = RealTextWidth(g_uiFont, s_bTxt.c_str(), 1.0f);
                        const float bx = (SCREEN_W - bw) * 0.5f, by = SCREEN_H * 0.5f;
                        DrawHudText(s_bTxt.c_str(), bx + 1.0f, by + 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.7f * s_bA / 255.0f);
                        DrawHudText(s_bTxt.c_str(), bx, by, 1.0f, 1.0f, 1.0f, 1.0f, s_bA / 255.0f);
                        static bool s_bLogged = false;
                        if (!s_bLogged) { s_bLogged = true; checkpointf("BOUNDS HUD: \"%s\" shown (timer %.2f)", s_bTxt.c_str(), g_boundsWarnT); }
                    }
                    else s_bA = -1.0f;
                }
                {
                    const int killsNow = PlayerKillsTotal(), ptsNow = PlayerScoreTotal();
                    if (killsNow != g_scorePopup.lastKills || ptsNow != g_scorePopup.lastPoints)
                    {
                        if (!g_scorePopupOldDbg)
                        {
                            g_scorePopup.dKills = killsNow - g_scorePopup.lastKills;
                            g_scorePopup.dPoints = ptsNow - g_scorePopup.lastPoints;
                        }
                        if (g_scorePopupSampleDbg)
                        {
                            char lk[24], lp[24];
                            if (g_scorePopup.dKills != 0) snprintf(lk, sizeof(lk), "%+d", g_scorePopup.dKills); else lk[0] = 0;
                            if (g_scorePopup.dPoints != 0) snprintf(lp, sizeof(lp), "%+d", g_scorePopup.dPoints); else lp[0] = 0;
                            checkpointf("SCOREPOP row: kills %d \"%s\" | points %d \"%s\" (%s)", killsNow, lk, ptsNow, lp,
                                        g_scorePopupOldDbg ? "old rule: delta accumulates" : "retail: delta = new - last");
                        }
                        g_scorePopup.lastKills = killsNow; g_scorePopup.lastPoints = ptsNow;
                    }
                }
                if (g_scorePopup.t < 6.0f)
                {
                    const float a = (g_scorePopup.t <= 5.0f) ? 1.0f : fmaxf(0.0f, 1.0f - (g_scorePopup.t - 5.0f));
                    const float pulse = 0.55f + 0.45f * sinf(g_scorePopup.t * 6.2831853f * 0.75f);
                    const float sc = 0.78f * (SCREEN_W / 960.0f);
                    const float iconS = 0.042f * SCREEN_H;
                    const float iconX = 0.058f * SCREEN_W;
                    const float numX = 0.095f * SCREEN_W;
                    const float delX = numX + 0.048f * SCREEN_W;
                    char nb[32], db[32];
                    const float killBase = 0.487f * SCREEN_H, pointBase = 0.549f * SCREEN_H;
                    if (iconKills != 0) UiBlit(iconKills, iconX, killBase - iconS * 0.82f, iconS, iconS, 1, 1, 1, a);
                    if (iconPoints != 0) UiBlit(iconPoints, iconX, pointBase - iconS * 0.82f, iconS, iconS, 1, 1, 1, a);
                    const int kills = g_scorePopup.lastKills, pts = g_scorePopup.lastPoints;
                    snprintf(nb, sizeof(nb), "%d", kills);
                    DrawHudText(nb, numX + 1.0f, killBase + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.7f * a);
                    DrawHudText(nb, numX, killBase, sc, 1.0f, 1.0f, 1.0f, a);
                    snprintf(nb, sizeof(nb), "%d", pts);
                    DrawHudText(nb, numX + 1.0f, pointBase + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.7f * a);
                    DrawHudText(nb, numX, pointBase, sc, 1.0f, 1.0f, 1.0f, a);
                    if (g_scorePopup.dKills != 0)
                    {
                        snprintf(db, sizeof(db), "%+d", g_scorePopup.dKills);
                        DrawHudText(db, delX, killBase, sc, 0.745f, 0.745f, 0.745f, a * (0.55f + 0.45f * pulse));
                    }
                    if (g_scorePopup.dPoints != 0)
                    {
                        snprintf(db, sizeof(db), "%+d", g_scorePopup.dPoints);
                        DrawHudText(db, delX, pointBase, sc, 0.745f, 0.745f, 0.745f, a * (0.55f + 0.45f * pulse));
                    }
                }
            }

            int hudTgtVeh = -1;
            Vector3 hudLook = GetForward(soldier.yaw, soldier.pitch);
            Vector3 hudAimStart(soldier.position.m_X, soldier.position.m_Y + 1.5f, soldier.position.m_Z);
            if (g_playerVehicle >= 0) hudAimStart = camPos;
            else
            {
                const float skip = (hudAimStart.m_X - camPos.m_X) * hudLook.m_X + (hudAimStart.m_Y - camPos.m_Y) * hudLook.m_Y
                                 + (hudAimStart.m_Z - camPos.m_Z) * hudLook.m_Z;
                if (skip > 0.0f) hudAimStart = Vector3(camPos.m_X + hudLook.m_X * skip, camPos.m_Y + hudLook.m_Y * skip, camPos.m_Z + hudLook.m_Z * skip);
            }
            const bool hudFireDown = g_playerFireHeld;
            const size_t hudMePlaced = HudPlayerHullPlaced();
            const HudBarWeaponInfo hudBarW = HudBarWeapon(g_vehicles);
            const float hudLockAng = g_hudPickOldDbg
                ? ((g_playerWeaponValid ? PlayerWeapon().lockOnAngle : 0.0f) * 0.017453292f)
                : hudBarW.angleRad;
            const float hudPickRange = g_hudPickOldDbg
                ? ((g_playerWeaponValid && PlayerWeapon().maxRange > 1.0f) ? PlayerWeapon().maxRange : 150.0f)
                : ((hudBarW.range > 1.0f) ? hudBarW.range : 150.0f);
            if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
            {
                const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                auto pdit = g_vehicleClassDefs.find(pv.cls);
                const int ppg = g_playerSeat - 1;
                if (pdit != g_vehicleClassDefs.end() && ppg >= 0 && (size_t)ppg < pdit->second.gunSeats.size() && ppg < MAX_GUN_SEATS)
                    hudLook = GetForward(pv.yaw + pv.gunYaw[ppg], pv.gunPitch[ppg]);
                else hudLook = GetForward(pv.yaw + pv.aimYawOff, pv.aimPitch);
                g_hudTargetAI = -1;
                float bestA = 1e9f;
                for (size_t i = 0; i < g_aiUnits.size(); ++i)
                {
                    const AIUnitState& au = g_aiUnits[i];
                    if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size() || placed[au.placedIndex].inVehicle) continue;
                    const Vector3 tp = placed[au.placedIndex].position;
                    const float dx = tp.m_X - camPos.m_X, dy = tp.m_Y + 1.0f - camPos.m_Y, dz = tp.m_Z - camPos.m_Z;
                    const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (dist < 1.0f || dist > 120.0f) continue;
                    const float ang = acosf(fmaxf(-1.0f, fminf(1.0f, (dx * hudLook.m_X + dy * hudLook.m_Y + dz * hudLook.m_Z) / dist)));
                    if (ang < 3.0f * 3.14159265f / 180.0f && ang < bestA) { bestA = ang; g_hudTargetAI = (int)i; }
                }
            }
            {
                const Vector3 look = hudLook;
                if (g_targetHoldOldDbg)
                {
                    float bestAng = 1e9f;
                    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
                    {
                        const VehicleState& v = g_vehicles[vi];
                        if ((!v.alive && !v.isTurret) || (int)vi == g_playerVehicle || v.placedIndex >= placed.size()) continue;
                        const PlacedInstance& vpi = placed[v.placedIndex];
                        if (vpi.modelIndex >= uniqueModels.size()) continue;
                        const ModelData& vmd = uniqueModels[vpi.modelIndex];
                        const Vector3 c0 = QuatRotateVector(vpi.rotation, vmd.boundCenter);
                        const float dx = vpi.position.m_X + c0.m_X - camPos.m_X, dy = vpi.position.m_Y + c0.m_Y - camPos.m_Y,
                                    dz = vpi.position.m_Z + c0.m_Z - camPos.m_Z;
                        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
                        if (dist < 1.0f || dist > 150.0f) continue;
                        const float cosA = (dx * look.m_X + dy * look.m_Y + dz * look.m_Z) / dist;
                        const float ang = acosf(fmaxf(-1.0f, fminf(1.0f, cosA)));
                        const float allow = fmaxf(0.05f, atanf(vmd.boundRadius * 0.6f / dist));
                        if (ang < allow && ang < bestAng) { bestAng = ang; hudTgtVeh = (int)vi; }
                    }
                }
                else
                {
                    static int s_hudHoldVeh = -1;
                    const float keepAng = hudLockAng + (hudFireDown ? 0.78539819f : 0.0f);
                    if (g_turbarLiveOldDbg)
                    {
                        if (s_hudHoldVeh >= 0)
                            if (!HudTargetStillValid(s_hudHoldVeh, hudAimStart, look, keepAng, hudPickRange, uniqueModels, placed, nullptr, g_hudPickOldDbg ? -999 : g_playerVehicle, hudMePlaced))
                                s_hudHoldVeh = -1;
                        if (s_hudHoldVeh < 0)
                            s_hudHoldVeh = HudPickVehicleTarget(hudAimStart, look, hudLockAng, hudPickRange, true, soldier.team,
                                                                g_hudPickOldDbg ? -999 : g_playerVehicle, uniqueModels, placed, true, nullptr, hudMePlaced);
                    }
                    else
                    {
                        float heldPrio = 1e30f;
                        const bool held = s_hudHoldVeh >= 0
                                       && HudTargetStillValid(s_hudHoldVeh, hudAimStart, look, keepAng, hudPickRange, uniqueModels, placed, &heldPrio, g_hudPickOldDbg ? -999 : g_playerVehicle, hudMePlaced);
                        float bestPrio = 1e30f;
                        const int best = HudPickVehicleTarget(hudAimStart, look, hudLockAng, hudPickRange, true, soldier.team,
                                                              g_hudPickOldDbg ? -999 : g_playerVehicle, uniqueModels, placed, true, &bestPrio, hudMePlaced);
                        if (!(held && (best < 0 || heldPrio <= bestPrio))) s_hudHoldVeh = best;
                    }
                    hudTgtVeh = s_hudHoldVeh;
                }
            }
            int hudTgtSt = -1;
            if (hudTgtVeh < 0)
            {
                float bestAng = 1e9f, stDist = 1e9f;
                for (size_t si = 0; si < g_stations.size(); ++si)
                {
                    const PowerupStationState& st = g_stations[si];
                    if (st.placedIndex >= placed.size() || st.maxHealth <= 0.0f) continue;
                    const PlacedInstance& spi = placed[st.placedIndex];
                    if (spi.modelIndex >= uniqueModels.size()) continue;
                    const ModelData& smd = uniqueModels[spi.modelIndex];
                    const Vector3 c0 = QuatRotateVector(spi.rotation, smd.boundCenter);
                    const float dx = spi.position.m_X + c0.m_X - camPos.m_X, dy = spi.position.m_Y + c0.m_Y - camPos.m_Y,
                                dz = spi.position.m_Z + c0.m_Z - camPos.m_Z;
                    const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (dist < 0.5f || dist > 120.0f) continue;
                    const float ang = acosf(fmaxf(-1.0f, fminf(1.0f, (dx * hudLook.m_X + dy * hudLook.m_Y + dz * hudLook.m_Z) / dist)));
                    const float allow = fmaxf(0.05f, atanf(fmaxf(0.6f, smd.boundRadius) * 0.8f / dist));
                    if (ang < allow && ang < bestAng) { bestAng = ang; hudTgtSt = (int)si; stDist = dist; }
                }
                if (hudTgtSt >= 0 && g_hudTargetAI >= 0 && (size_t)g_hudTargetAI < g_aiUnits.size()
                    && g_aiUnits[(size_t)g_hudTargetAI].placedIndex < placed.size())
                {
                    const Vector3& ap = placed[g_aiUnits[(size_t)g_hudTargetAI].placedIndex].position;
                    const float ax = ap.m_X - camPos.m_X, ay = ap.m_Y + 1.0f - camPos.m_Y, az = ap.m_Z - camPos.m_Z;
                    if (ax * ax + ay * ay + az * az < stDist * stDist) hudTgtSt = -1;
                }
            }
            int hudTgtSys = -1, hudTgtBld = -1;
            HudSpaceReject hudRej;
            float hudSpacePrio = -1.0f;
            if (g_spaceAssaultOn && !SpaceHitFxOldToken() && hudTgtVeh < 0 && hudTgtSt < 0)
            {
                const HudSpaceTarget sp = HudPickSpaceTarget(hudAimStart, hudLook, hudLockAng, hudPickRange,
                                                             uniqueModels, placed, true, true, &hudRej, hudMePlaced);
                hudSpacePrio = sp.prio;
                if (sp.index >= 0 && g_hudTargetAI >= 0 && (size_t)g_hudTargetAI < g_aiUnits.size())
                {
                    const AIUnitState& uu = g_aiUnits[(size_t)g_hudTargetAI];
                    float uprio = -1.0f;
                    bool uok = false;
                    if (uu.placedIndex < placed.size() && placed[uu.placedIndex].modelIndex < uniqueModels.size())
                    {
                        const PlacedInstance& upi = placed[uu.placedIndex];
                        const float urad = fmaxf(uniqueModels[upi.modelIndex].boundRadius, 0.5f);
                        Vector3 uc = upi.position; uc.m_Y += 1.0f;
                        uok = HudTargetPrioOk(hudAimStart, hudLook, hudLockAng, hudPickRange, uc, urad, uprio)
                           && HudTargetLineClear(hudAimStart, uc, urad, uniqueModels, placed, uu.placedIndex, nullptr, hudMePlaced);
                    }
                    if (!uok || uprio > hudSpacePrio) g_hudTargetAI = -1;
                }
                if (g_hudTargetAI < 0)
                {
                    if (sp.kind == 2) hudTgtSys = sp.index;
                    else if (sp.kind == 1) hudTgtBld = sp.index;
                }
            }
            if (g_hudPickDbg)
            {
                static int s_hpSelf = 0;
                int pk = 0, pidx = -1;
                if (hudTgtSt >= 0) { pk = 4; pidx = hudTgtSt; }
                else if (hudTgtVeh >= 0) { pk = 3; pidx = hudTgtVeh; }
                else if (g_hudTargetAI >= 0) { pk = 5; pidx = g_hudTargetAI; }
                else if (hudTgtSys >= 0) { pk = 2; pidx = hudTgtSys; }
                else if (hudTgtBld >= 0) { pk = 1; pidx = hudTgtBld; }
                auto shape = [&](int kind, int idx, Vector3& c, float& r, std::string& cls) -> bool
                {
                    if (kind == 3 && idx >= 0 && (size_t)idx < g_vehicles.size()
                        && g_vehicles[(size_t)idx].placedIndex < placed.size())
                    {
                        const PlacedInstance& vpi2 = placed[g_vehicles[(size_t)idx].placedIndex];
                        if (vpi2.modelIndex >= uniqueModels.size()) return false;
                        const ModelData& vmd2 = uniqueModels[vpi2.modelIndex];
                        const Vector3 c02 = QuatRotateVector(vpi2.rotation, vmd2.boundCenter);
                        c = Vector3(vpi2.position.m_X + c02.m_X, vpi2.position.m_Y + c02.m_Y, vpi2.position.m_Z + c02.m_Z);
                        r = fmaxf(vmd2.boundRadius, 0.5f);
                        cls = g_vehicles[(size_t)idx].cls;
                        return true;
                    }
                    if (kind == 5 && idx >= 0 && (size_t)idx < g_aiUnits.size() && g_aiUnits[(size_t)idx].placedIndex < placed.size())
                    {
                        const PlacedInstance& upi2 = placed[g_aiUnits[(size_t)idx].placedIndex];
                        if (upi2.modelIndex >= uniqueModels.size()) return false;
                        c = upi2.position; c.m_Y += 1.0f;
                        r = fmaxf(uniqueModels[upi2.modelIndex].boundRadius, 0.5f);
                        cls = upi2.unitClass;
                        return true;
                    }
                    if (kind == 4 && idx >= 0 && (size_t)idx < g_stations.size() && g_stations[(size_t)idx].placedIndex < placed.size())
                    {
                        const PlacedInstance& spi2 = placed[g_stations[(size_t)idx].placedIndex];
                        if (spi2.modelIndex >= uniqueModels.size()) return false;
                        const ModelData& smd2 = uniqueModels[spi2.modelIndex];
                        const Vector3 c02 = QuatRotateVector(spi2.rotation, smd2.boundCenter);
                        c = Vector3(spi2.position.m_X + c02.m_X, spi2.position.m_Y + c02.m_Y, spi2.position.m_Z + c02.m_Z);
                        r = fmaxf(smd2.boundRadius, 0.5f);
                        cls = g_stations[(size_t)idx].cls;
                        return true;
                    }
                    if (kind == 1 && idx >= 0 && (size_t)idx < g_placedDestructibles.size())
                    {
                        const PlacedDestructibleState& b2 = g_placedDestructibles[(size_t)idx];
                        c = b2.colCenter; r = b2.colRadius; cls = b2.cls;
                        return r > 0.0f;
                    }
                    if (kind == 2 && idx >= 0 && (size_t)idx < g_criticalSystems.size())
                    {
                        const CriticalSystemState& s2 = g_criticalSystems[(size_t)idx];
                        c = s2.aimPos; r = fmaxf(s2.geomRadius, s2.colRadius); cls = s2.className;
                        return r > 0.0f;
                    }
                    return false;
                };
                Vector3 pc; float pr = 0.0f; std::string pcls;
                float pdist = 0.0f, pang = 0.0f, pcone = 0.0f, prad = 0.0f;
                bool pok = false;
                if (pk != 0 && shape(pk, pidx, pc, pr, pcls))
                {
                    const float tx = pc.m_X - hudAimStart.m_X, ty = pc.m_Y - hudAimStart.m_Y, tz = pc.m_Z - hudAimStart.m_Z;
                    pdist = sqrtf(tx * tx + ty * ty + tz * tz);
                    const float along = tx * hudLook.m_X + ty * hudLook.m_Y + tz * hudLook.m_Z;
                    const float off = sqrtf(fmaxf(0.0f, pdist * pdist - along * along));
                    pang = atan2f(off, fmaxf(along, 1e-3f)) * 57.29578f;
                    const float cone = fmaxf(along, 0.0f) * hudBarW.angleRad + pr;
                    pcone = atan2f(cone, fmaxf(along, 1e-3f)) * 57.29578f;
                    prad = pr;
                    pok = (along >= 0.0f && along <= pr + hudBarW.range && off <= cone);
                }
                const int rveh = HudPickVehicleTarget(hudAimStart, hudLook, hudBarW.angleRad, hudBarW.range, true,
                                                     soldier.team, g_playerVehicle, uniqueModels, placed, true, nullptr,
                                                     HudPlayerHullPlaced());
                bool pickIsOwn = false;
                if (pk == 3 && pidx >= 0 && (size_t)pidx < g_vehicles.size())
                {
                    const VehicleState& ovf = g_vehicles[(size_t)pidx];
                    pickIsOwn = (pidx == g_playerVehicle) || (hudMePlaced != SIZE_MAX && ovf.placedIndex == hudMePlaced);
                }
                if (pickIsOwn) ++s_hpSelf;
                static int s_hpK = -2, s_hpI = -2, s_hpR = -2;
                if (pk != s_hpK || pidx != s_hpI || (pk == 3 && rveh != s_hpR))
                {
                    s_hpK = pk; s_hpI = pidx; s_hpR = (pk == 3) ? rveh : -2;
                    const char* kn2 = pk == 1 ? "placed-building" : pk == 2 ? "critical-system" : pk == 3 ? "vehicle"
                                    : pk == 4 ? "station" : pk == 5 ? "unit" : "none";
                    std::string rvs = "none";
                    if (rveh >= 0 && (size_t)rveh < g_vehicles.size())
                    {
                        const VehicleState& rv = g_vehicles[(size_t)rveh];
                        float rd = 0.0f, ra = 0.0f;
                        Vector3 rc; float rr = 0.0f; std::string rc2;
                        if (rv.placedIndex < placed.size() && shape(3, rveh, rc, rr, rc2))
                        {
                            const float rtx = rc.m_X - hudAimStart.m_X, rty = rc.m_Y - hudAimStart.m_Y, rtz = rc.m_Z - hudAimStart.m_Z;
                            rd = sqrtf(rtx * rtx + rty * rty + rtz * rtz);
                            const float ral = rtx * hudLook.m_X + rty * hudLook.m_Y + rtz * hudLook.m_Z;
                            ra = atan2f(sqrtf(fmaxf(0.0f, rd * rd - ral * ral)), fmaxf(ral, 1e-3f)) * 57.29578f;
                        }
                        char rb[200];
                        snprintf(rb, sizeof(rb), "#%d \"%s\" dist %.1f m angle %.2f deg", rveh, rv.cls.c_str(), rd, ra);
                        rvs = rb;
                    }
                    char ownb[160];
                    if (pk == 3 && pidx >= 0 && (size_t)pidx < g_vehicles.size())
                    {
                        const VehicleState& ov = g_vehicles[(size_t)pidx];
                        bool manned3 = ov.pilot >= 0;
                        for (int gq = 0; gq < MAX_GUN_SEATS; ++gq) if (ov.gunner[gq] >= 0) manned3 = true;
                        snprintf(ownb, sizeof(ownb), " | own %s (pilot %d gunner0 %d) fill %s name \"%s\"",
                                 pickIsOwn ? "OWN-VEHICLE" : "no", ov.pilot, ov.gunner[0],
                                 manned3 ? (ov.team == soldier.team ? "friendly/blue" : "enemy/red") : "neutral/white",
                                 HudClassNameLabel(ov.cls).c_str());
                    }
                    else snprintf(ownb, sizeof(ownb), " | own no");
                    checkpointf("HUDPICK pick %s #%d \"%s\": dist %.1f m, angle %.2f deg off the aim (cone allowed %.3f: radius %.1f) "
                                "| weapon \"%s\" %s range %.0f cone %.3f deg | retail gate %s | T1d vehicle pick %s | player veh %d seat %d%s",
                                kn2, pidx, pcls.c_str(), pdist, pang, pcone, prad,
                                hudBarW.w ? hudBarW.w->name.c_str() : "-", hudBarW.seat ? "(seat)" : "(held)",
                                hudBarW.range, hudBarW.angleRad * 57.29578f,
                                pk == 0 ? "no pick" : (pok ? "PASS" : "BEYOND range/cone"),
                                rvs.c_str(), g_playerVehicle, g_playerSeat, ownb);
                }
                static float s_hpT = 0.0f, s_hpWall = 0.0f; static int s_hpN = 0, s_hpBad = 0, s_hpNone = 0, s_hpDiff = 0;
                s_hpT += deltaSec; s_hpWall += deltaSec;
                if (pk != 0) { ++s_hpN; if (!pok) ++s_hpBad; if (pk == 3 && rveh != pidx) ++s_hpDiff; } else ++s_hpNone;
                if (s_hpT >= 1.0f)
                {
                    if (g_hudPickSubject >= 0 && (size_t)g_hudPickSubject < g_vehicles.size() && g_playerVehicle >= 0)
                    {
                        const VehicleState& sv = g_vehicles[(size_t)g_hudPickSubject];
                        Vector3 sc; float sr = 0.0f; std::string scl;
                        if (sv.placedIndex < placed.size() && sv.placedIndex < uniqueModels.size()
                            && placed[sv.placedIndex].modelIndex < uniqueModels.size() && shape(3, g_hudPickSubject, sc, sr, scl))
                        {
                            const float sx = sc.m_X - hudAimStart.m_X, sy = sc.m_Y - hudAimStart.m_Y, sz = sc.m_Z - hudAimStart.m_Z;
                            const float sal = sx * hudLook.m_X + sy * hudLook.m_Y + sz * hudLook.m_Z;
                            const float sd2 = sqrtf(fmaxf(0.0f, (sx * sx + sy * sy + sz * sz) - sal * sal));
                            const float sdist = sqrtf(sx * sx + sy * sy + sz * sz);
                            const float scone = fmaxf(sal, 0.0f) * hudBarW.angleRad + sr;
                            size_t sby = SIZE_MAX;
                            const bool sclr = HudTargetLineClear(hudAimStart, sc, sr, uniqueModels, placed, sv.placedIndex, &sby, hudMePlaced);
                            checkpointf("HUDPICK diag subject #%d \"%s\": dist %.1f m along %.1f off %.1f radius %.1f cone %.1f -> %s | LOS %s%s | aim (%.3f,%.3f,%.3f) | bar veh %d",
                                        g_hudPickSubject, scl.c_str(), sdist, sal, sd2, sr, scone,
                                        (sal >= 0.0f && sal <= sr + hudBarW.range && sd2 <= scone) ? "in cone+range" : "OUTSIDE",
                                        sclr ? "clear" : "blocked", sclr ? "" : " by a placed instance",
                                        hudLook.m_X, hudLook.m_Y, hudLook.m_Z, hudTgtVeh);
                            if (!sclr && sby < placed.size())
                                checkpointf("HUDPICK diag subject: the ray is blocked by placed #%u \"%s\" (model \"%s\")",
                                            (unsigned)sby, placed[sby].instName.c_str(),
                                            placed[sby].modelIndex < uniqueModels.size() ? uniqueModels[placed[sby].modelIndex].debugName.c_str() : "-");
                            if (sdist > 0.01f)
                            {
                                float rd = 0.0f; Vector3 rp; size_t rh = SIZE_MAX;
                                const Vector3 rdir(sx / sdist, sy / sdist, sz / sdist);
                                const bool rhit = FireRayHitTest(hudAimStart, rdir, fmaxf(0.1f, sdist - sr), uniqueModels, placed,
                                                                 rd, rp, SIZE_MAX, true, &rh);
                                checkpointf("HUDPICK diag raw ray (no exclusion): %s%s%s", rhit ? "hits" : "clear",
                                            (rhit && rh < placed.size()) ? " placed " : "",
                                            (rhit && rh < placed.size()) ? placed[rh].instName.c_str() : "");
                            }
                        }
                    }
                    checkpointf("HUDPICK census t %.1f: picks %d, beyond retail's range/cone %d, differing from the T1d vehicle pick %d, none %d, "
                                "own-hull frames %d | weapon \"%s\" %s range %.0f cone %.3f deg",
                                s_hpWall, s_hpN, s_hpBad, s_hpDiff, s_hpNone, s_hpSelf,
                                hudBarW.w ? hudBarW.w->name.c_str() : "-", hudBarW.seat ? "(seat)" : "(held)",
                                hudBarW.range, hudBarW.angleRad * 57.29578f);
                    s_hpT = 0.0f; s_hpN = s_hpBad = s_hpNone = s_hpDiff = 0; s_hpSelf = 0;
                }
            }
            if (g_hudNameDbg)
            {
                static int s_hnKind = -2, s_hnIdx = -2, s_hnView = -2;
                const int kindN = (hudTgtBld >= 0) ? 1 : (hudTgtSys >= 0) ? 2 : (hudTgtVeh >= 0) ? 3 : (hudTgtSt >= 0) ? 4
                                : (g_hudTargetAI >= 0) ? 5 : 0;
                const int idxN = (hudTgtBld >= 0) ? hudTgtBld : (hudTgtSys >= 0) ? hudTgtSys : (hudTgtVeh >= 0) ? hudTgtVeh
                               : (hudTgtSt >= 0) ? hudTgtSt : g_hudTargetAI;
                if (kindN != s_hnKind || idxN != s_hnIdx || g_lifeSupView != s_hnView)
                {
                    const char* kn = kindN == 1 ? "placed-building" : kindN == 2 ? "critical-system" : kindN == 3 ? "vehicle"
                                   : kindN == 4 ? "station" : kindN == 5 ? "unit" : "none";
                    std::string cls = "-", inst = "-", drawn = "-";
                    if (kindN == 1) { const PlacedDestructibleState& b = g_placedDestructibles[(size_t)idxN]; cls = b.cls; inst = b.name; drawn = HudClassNameLabel(b.cls); }
                    else if (kindN == 2) { const CriticalSystemState& s = g_criticalSystems[(size_t)idxN]; cls = s.className; inst = s.name; drawn = HudClassNameLabel(s.className); }
                    else if (kindN == 3) { cls = g_vehicles[(size_t)idxN].cls; drawn = HudClassNameLabel(cls); }
                    std::string rejCls = "-", rejInst = "-", rejBy = "-";
                    if (hudRej.index >= 0)
                    {
                        if (hudRej.kind == 1) { const PlacedDestructibleState& b = g_placedDestructibles[(size_t)hudRej.index]; rejCls = b.cls; rejInst = b.name; }
                        else if (hudRej.kind == 2) { const CriticalSystemState& s = g_criticalSystems[(size_t)hudRej.index]; rejCls = s.className; rejInst = s.name; }
                        if (hudRej.blockedBy < placed.size()) rejBy = placed[hudRej.blockedBy].instName;
                    }
                    checkpointf("HUDNAME pose pick (view %d): kind %s #%d class \"%s\" placed \"%s\" drawn \"%s\" prio %.2f | refused by the ray: kind %d #%d class \"%s\" placed \"%s\" (blocked by \"%s\")",
                                g_lifeSupView, kn, idxN, cls.c_str(), inst.c_str(), drawn.c_str(), hudSpacePrio,
                                hudRej.index >= 0 ? hudRej.kind : 0, hudRej.index, rejCls.c_str(), rejInst.c_str(), rejBy.c_str());
                    s_hnKind = kindN; s_hnIdx = idxN; s_hnView = g_lifeSupView;
                }
            }
            if (g_turretHpDbg) { g_thpDbgHudVeh = -1; g_thpDbgHudKind = 0; g_thpDbgHudFrac = -1.0f; g_thpDbgHudHp = g_thpDbgHudMaxHp = 0.0f; }
            if (hudTgtSt >= 0)
            {
                const PowerupStationState& ts = g_stations[(size_t)hudTgtSt];
                const float frac = fmaxf(0.0f, fminf(1.0f, (ts.alive ? ts.hitPoints : ts.rebuild) / ts.maxHealth));
                if (g_turretHpDbg) { g_thpDbgHudKind = 1; g_thpDbgHudFrac = frac; g_thpDbgHudHp = ts.hitPoints; g_thpDbgHudMaxHp = ts.maxHealth; }
                std::string tn = (ts.soldierHealth > 0.0f) ? "HEALTH DROID" : "AMMO DROID";
                tn = LocString(LocKeyForClass(ts.cls, false), tn);
                DrawTargetHealthBar(frac, 0.85f, 0.85f, ts.alive ? 0.85f : 0.45f, tn, 200000L + hudTgtSt, deltaSec);
                static int s_lastBarSt = -2;
                if (s_lastBarSt != hudTgtSt)
                    checkpointf("M471 droid target bar: #%d %s \"%s\" %s %.0f/%.0f", hudTgtSt, ts.cls.c_str(), tn.c_str(),
                        ts.alive ? "health" : "rebuild", ts.alive ? ts.hitPoints : ts.rebuild, ts.maxHealth);
                s_lastBarSt = hudTgtSt;
            }
            else if (hudTgtVeh >= 0)
            {
                const VehicleState& tv = g_vehicles[(size_t)hudTgtVeh];
                auto tdit = g_vehicleClassDefs.find(tv.cls);
                const float maxH = (tdit != g_vehicleClassDefs.end()) ? tdit->second.maxHealth : 1.0f;
                const float frac = fmaxf(0.0f, fminf(1.0f, (tv.alive ? tv.hitPoints : tv.rebuild) / fmaxf(1.0f, maxH)));
                float fr = 0.85f, fg = 0.85f, fb = 0.85f;
                bool manned = tv.pilot >= 0;
                for (int gq = 0; gq < MAX_GUN_SEATS; ++gq) if (tv.gunner[gq] >= 0) manned = true;
                if (manned && tv.team == soldier.team) { fr = 1.0f/255.0f; fg = 86.0f/255.0f; fb = 213.0f/255.0f; }
                else if (manned)                       { fr = 150.0f/255.0f; fg = 30.0f/255.0f; fb = 30.0f/255.0f; }
                std::string tn = tv.cls;
                for (const char* pre : { "rep_", "cis_", "imp_", "all_" })
                    if (tn.compare(0, strlen(pre), pre) == 0) { tn = tn.substr(strlen(pre)); break; }
                for (char& c : tn) { if (c == '_') c = ' '; else c = (char)toupper((unsigned char)c); }
                tn = LocString(LocKeyForClass(tv.cls, false), tn);
                DrawTargetHealthBar(frac, fr, fg, fb, tn, 100000L + hudTgtVeh, deltaSec);
                if (tv.isTurret)
                {
                    static float s_tnT = 0.0f; static int s_tnVeh = -2; s_tnT += deltaSec;
                    if (s_tnVeh != hudTgtVeh || s_tnT >= 2.0f)
                    {
                        s_tnT = 0.0f; s_tnVeh = hudTgtVeh;
                        checkpointf("TURNAME bar: veh #%d \"%s\" placed \"%s\" team %d hp %.0f/%.0f frac %.2f label \"%s\" | player veh %d",
                                    hudTgtVeh, tv.cls.c_str(), tv.placedIndex < placed.size() ? placed[tv.placedIndex].instName.c_str() : "-",
                                    tv.team, tv.hitPoints, maxH, frac, tn.c_str(), g_playerVehicle);
                    }
                }
                if (g_turretHpDbg) { g_thpDbgHudKind = 2; g_thpDbgHudVeh = hudTgtVeh; g_thpDbgHudFrac = frac; g_thpDbgHudHp = tv.hitPoints; g_thpDbgHudMaxHp = maxH; }
                if (g_turretHpDbg && tv.isTurret)
                {
                    static int s_lastBarThp = -2;
                    if (s_lastBarThp != hudTgtVeh)
                        checkpointf("TURRETHP bar: picked #%d \"%s\" team %d %s, hp %.0f/%.0f -> frac %.2f, %s",
                                    hudTgtVeh, tv.cls.c_str(), tv.team, tv.alive ? "alive" : "wreck", tv.alive ? tv.hitPoints : tv.rebuild, maxH, frac,
                                    tv.team == soldier.team ? "friendly/blue" : (tv.team < 1 || tv.team > 2 ? "neutral/grey" : "enemy/red"));
                    s_lastBarThp = hudTgtVeh;
                }
            }
            else if (g_hudTargetAI >= 0 && (size_t)g_hudTargetAI < g_aiUnits.size())
            {
                const AIUnitState& tau = g_aiUnits[(size_t)g_hudTargetAI];
                if (tau.life == AI_LIFE_ALIVE && tau.maxHealth > 0.0f)
                {
                    float frac = fmaxf(0.0f, fminf(1.0f, tau.health / tau.maxHealth));
                    const bool enemy = IsHostile(soldier.team, tau.homeTeam);
                    float fr = enemy ? 150.0f/255.0f : 1.0f/255.0f;
                    float fg = enemy ?  30.0f/255.0f : 86.0f/255.0f;
                    float fb = enemy ?  30.0f/255.0f : 213.0f/255.0f;
                    bool tgtShielded = false;
                    if (tau.shieldRaised && tau.shieldPool > 0.0f
                        && tau.placedIndex < placed.size())
                    {
                        const int tsw = placed[tau.placedIndex].shieldWeaponIdx;
                        if (tsw >= 0 && (size_t)tsw < g_weaponTable.size()
                            && g_weaponTable[(size_t)tsw].shieldMax > 0.0f)
                        {
                            frac = fmaxf(0.0f, fminf(1.0f, tau.shieldPool / g_weaponTable[(size_t)tsw].shieldMax));
                            if (g_shieldBarOld) { fr = 13.0f / 255.0f; fg = 83.0f / 255.0f; fb = 255.0f / 255.0f; }
                            tgtShielded = true;
                        }
                    }

                    std::string tn;
                    if (tau.placedIndex < placed.size())
                    {
                        const size_t mi2 = placed[tau.placedIndex].modelIndex;
                        if (mi2 < uniqueModels.size()) tn = uniqueModels[mi2].debugName;
                    }
                    const char* kUnitPre[] = { "rep_inf_", "cis_inf_", "geo_inf_",
                                               "all_inf_", "imp_inf_", "gen_inf_" };
                    for (const char* pre : kUnitPre)
                    {
                        const size_t pl = strlen(pre);
                        if (tn.compare(0, pl, pre) == 0) { tn = tn.substr(pl); break; }
                    }
                    for (char& c : tn) { if (c == '_') c = ' '; else c = (char)toupper((unsigned char)c); }
                    if (tau.placedIndex < placed.size() && !placed[tau.placedIndex].unitClass.empty())
                        tn = LocString(LocKeyForClass(placed[tau.placedIndex].unitClass, false), tn);
                    DrawTargetHealthBar(frac, fr, fg, fb, tn, (long)g_hudTargetAI, deltaSec, tgtShielded);
                    if (g_turretHpDbg) { g_thpDbgHudKind = 3; g_thpDbgHudFrac = frac; g_thpDbgHudHp = tau.health; g_thpDbgHudMaxHp = tau.maxHealth; }
                }
            }
            else if (hudTgtSys >= 0)
            {
                const CriticalSystemState& tsys = g_criticalSystems[(size_t)hudTgtSys];
                float frac = CriticalHealthFraction(hudTgtSys);
                const bool sysShielded = !g_shieldBarOld && tsys.sysMaxShield > 0.0f && tsys.sysShield > 0.0001f;
                if (sysShielded) frac = fmaxf(0.0f, fminf(1.0f, tsys.sysShield / tsys.sysMaxShield));
                float fr = 150.0f/255.0f, fg = 30.0f/255.0f, fb = 30.0f/255.0f;
                if (tsys.team == soldier.team)             { fr = 1.0f/255.0f;   fg = 86.0f/255.0f; fb = 213.0f/255.0f; }
                else if (tsys.team < 1 || tsys.team > 2)   { fr = 0.85f;         fg = 0.85f;         fb = 0.85f; }
                std::string tn = HudClassNameLabel(tsys.className);
                DrawTargetHealthBar(frac, fr, fg, fb, tn, 300000L + hudTgtSys, deltaSec, sysShielded);
                if (g_turretHpDbg) { g_thpDbgHudKind = 4; g_thpDbgHudFrac = frac; g_thpDbgHudHp = tsys.sysHealth; g_thpDbgHudMaxHp = tsys.sysMaxHealth; }
                static int s_lastBarSys = -2;
                if (s_lastBarSys != hudTgtSys)
                    checkpointf("SPACEHITFX system target bar: #%d \"%s\" team %d %s %.0f/%.0f (chain %.2f) colour %s | class \"%s\" loc \"%s\"",
                                hudTgtSys, tn.c_str(), tsys.team, tsys.alive ? "alive" : "dead",
                                tsys.sysHealth, tsys.sysMaxHealth, frac,
                                tsys.team == soldier.team ? "friendly/blue" : (tsys.team < 1 || tsys.team > 2 ? "neutral/grey" : "enemy/red"),
                                tsys.className.c_str(), LocKeyForClass(tsys.className, false).c_str());
                s_lastBarSys = hudTgtSys;
            }
            else if (hudTgtBld >= 0)
            {
                const PlacedDestructibleState& tb = g_placedDestructibles[(size_t)hudTgtBld];
                const float frac = (tb.maxHp > 0.0f) ? fmaxf(0.0f, fminf(1.0f, tb.hp / tb.maxHp)) : 0.0f;
                float fr = 150.0f/255.0f, fg = 30.0f/255.0f, fb = 30.0f/255.0f;
                if (tb.team == soldier.team)           { fr = 1.0f/255.0f;   fg = 86.0f/255.0f; fb = 213.0f/255.0f; }
                else if (tb.team < 1 || tb.team > 2)   { fr = 0.85f;         fg = 0.85f;         fb = 0.85f; }
                const std::string tn = HudClassNameLabel(tb.cls);
                DrawTargetHealthBar(frac, fr, fg, fb, tn, 400000L + hudTgtBld, deltaSec);
                static int s_lastBarBld = -2;
                if (s_lastBarBld != hudTgtBld)
                    checkpointf("HUDNAME building target bar: #%d \"%s\" (placed \"%s\" class \"%s\") team %d %s %.0f/%.0f colour %s | prio %.2f loc \"%s\"",
                                hudTgtBld, tn.c_str(), tb.name.c_str(), tb.cls.c_str(), tb.team,
                                tb.alive ? "alive" : "dead", tb.hp, tb.maxHp,
                                tb.team == soldier.team ? "friendly/blue" : (tb.team < 1 || tb.team > 2 ? "neutral/grey" : "enemy/red"),
                                hudSpacePrio, LocKeyForClass(tb.cls, false).c_str());
                s_lastBarBld = hudTgtBld;
            }

            if (!g_scopeView) {
            {
                static int lastShownSlot = -999;
                static float nameTimer = 0.0f;
                if (soldier.weaponSlot != lastShownSlot)
                {
                    lastShownSlot = soldier.weaponSlot;
                    nameTimer = 3.5f;
                }
                if (nameTimer > 0.0f && !UiPausesGame()) nameTimer -= deltaSec;
                if (nameTimer > 0.0f && g_playerWeaponValid)
                {
                    const float alpha = (nameTimer > 1.0f) ? 1.0f : nameTimer;
                    std::string wn = g_playerWeapon.name;
                    const char* kPrefixes[] = { "rep_weap_inf_", "cis_weap_inf_", "all_weap_inf_",
                                                "imp_weap_inf_", "com_weap_inf_", "geo_weap_inf_",
                                                "rep_weap_", "cis_weap_", "com_weap_" };
                    for (const char* pre : kPrefixes)
                    {
                        const size_t pl = strlen(pre);
                        if (wn.compare(0, pl, pre) == 0) { wn = wn.substr(pl); break; }
                    }
                    for (char& c : wn) { if (c == '_') c = ' '; else c = (char)toupper((unsigned char)c); }
                    wn = LocString(LocKeyForClass(g_playerWeapon.name, true), wn);
                    DrawHudText(wn.c_str(), 0.0882f * SCREEN_W, 0.6549f * SCREEN_H + 0.02f * SCREEN_H, 0.55f, 1.0f, 1.0f, 1.0f, 0.75f * alpha);
                }
            }

            if (g_playerVehicle >= 0)
            {
                const VehicleState& hudV = g_vehicles[(size_t)g_playerVehicle];
                const WeaponStats* w0 = VehicleSlotWeapon(hudV, SeatWeaponSlot(g_playerSeat));
                auto drawSlot = [&](const WeaponStats* w, float cx2, float cy2, float px) {
                    if (w == nullptr) return;
                    const bool useHudIcon = (w->modelIndex == (size_t)-1 && w->hudIconModelIndex != (size_t)-1);
                    const size_t iconModel = useHudIcon ? w->hudIconModelIndex
                                           : (w->modelIndex != (size_t)-1) ? w->modelIndex : w->ordModelIndex;
                    if (iconModel == (size_t)-1) return;
                    DrawHudWeaponModel(uniqueModels, iconModel, cx2, cy2, px * (SCREEN_W / 960.0f),
                                       w->modelIsIconOnly || useHudIcon);
                };
                drawSlot(w0, 0.2087f, 0.8003f, 77.0f);
                if (g_playerSeat == 0) drawSlot(VehicleSlotWeapon(hudV, 1), 0.1223f, 0.7203f, 25.5f);
                if (g_playerSeat > 0 && w0 != nullptr)
                {
                    std::string wn = LocString(LocKeyForClass(w0->name, true), w0->name);
                    for (char& ch : wn) ch = (char)toupper((unsigned char)ch);
                    DrawHudText(wn.c_str(), 0.070f * SCREEN_W, 0.700f * SCREEN_H, 0.78f, 1.0f, 1.0f, 1.0f, 1.0f);
                }
            }
            else
            {
            if (g_playerWeaponValid)
            {
                const bool useHudIcon = ((g_playerWeapon.modelIndex == (size_t)-1 || g_playerWeapon.isMelee)
                                         && g_playerWeapon.hudIconModelIndex != (size_t)-1);
                float slot1Px = 77.0f;
                if (useHudIcon && g_playerWeapon.hudIconModelIndex < uniqueModels.size())
                {
                    const float iconScale = g_playerWeapon.isMelee ? 1.0f : 0.653289f;
                    slot1Px = 77.0f * (uniqueModels[g_playerWeapon.hudIconModelIndex].boundRadius * iconScale) / (0.808f * 0.8f);
                }
                DrawHudWeaponModel(uniqueModels,
                                   useHudIcon ? g_playerWeapon.hudIconModelIndex : g_playerWeapon.modelIndex,
                                   0.2087f, 0.8003f,
                                   slot1Px * (SCREEN_W / 960.0f),
                                   useHudIcon, 1.0f, g_playerWeapon.modelIsIconOnly ? kHudSlotK1 : 0.0f);
            }
            if (soldier.isDroideka && soldier.shieldWeaponIdx >= 0 && (size_t)soldier.shieldWeaponIdx < g_weaponTable.size()
                && g_weaponTable[(size_t)soldier.shieldWeaponIdx].modelIndex != (size_t)-1)
                DrawHudWeaponModel(uniqueModels, g_weaponTable[(size_t)soldier.shieldWeaponIdx].modelIndex,
                                   0.1223f, 0.7203f, 25.5f * (SCREEN_W / 960.0f), true);
            if (soldier.offhandSlot >= 0)
            {
                auto lit2 = g_unitClassLoadout.find(soldier.loadoutClass);
                if (lit2 != g_unitClassLoadout.end()
                    && (size_t)soldier.offhandSlot < lit2->second.slotWeapon.size())
                {
                    const int owi = lit2->second.slotWeapon[(size_t)soldier.offhandSlot];
                    if (owi >= 0 && (size_t)owi < g_weaponTable.size())
                    {
                        const WeaponStats& ows = g_weaponTable[(size_t)owi];
                        const bool offHudIcon = (ows.modelIndex == (size_t)-1 && ows.hudIconModelIndex != (size_t)-1);
                        const size_t iconModel = offHudIcon ? ows.hudIconModelIndex
                                               : (ows.modelIndex != (size_t)-1) ? ows.modelIndex : ows.ordModelIndex;
                        DrawHudWeaponModel(uniqueModels, iconModel,
                                           0.1223f, 0.7203f,
                                           25.5f * (SCREEN_W / 960.0f),
                                           ows.modelIsIconOnly || offHudIcon,
                                           1.0f, ows.modelIsIconOnly ? kHudSlotK2 : 0.0f);
                    }
                }
            }
            }
            }

            DrawReticulePiece(g_reticuleOutline,   0.260000f, 0.0f, 0.0f, 0.0f, 0.500000f);
            DrawReticulePiece(g_reticuleShape,     0.260000f, 1.0f, 1.0f, 1.0f, 0.520000f);
            DrawReticulePiece(g_reticuleBullseye,  0.350000f, 1.0f, 1.0f, 1.0f, 0.800000f);
            if (g_reticuleHitTimer > 0.0f)
            {
                DrawReticulePiece(g_reticuleHit, 0.260000f,
                    g_reticuleHitR, g_reticuleHitG, g_reticuleHitB, 0.900000f);
            }
            if (g_reticuleCritTimer > 0.0f)
            {
                DrawReticulePiece(g_reticuleCriticalHit, 0.260000f,
                    g_reticuleHitR, g_reticuleHitG, g_reticuleHitB, 0.900000f);
            }
            if (soldier.lockOn && soldier.lockTarget >= 0 && (size_t)soldier.lockTarget < g_aiUnits.size()
                && g_aiUnits[(size_t)soldier.lockTarget].life == AI_LIFE_ALIVE
                && g_aiUnits[(size_t)soldier.lockTarget].placedIndex < placed.size() && LvlTex("hud_target_onscreen") != 0)
            {
                const Vector3 tp = placed[g_aiUnits[(size_t)soldier.lockTarget].placedIndex].position;
                const Vector3 d(tp.m_X - camPos.m_X, tp.m_Y + 1.0f - camPos.m_Y, tp.m_Z - camPos.m_Z);
                const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
                const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);
                const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
                if (z > 0.5f)
                {
                    const float zf = (soldier.zoomFactor > 0.01f) ? soldier.zoomFactor : 1.0f;
                    const float tanV = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f) / zf;
                    const float tanH = tanV * (float)SCREEN_W / (float)SCREEN_H;
                    const float vxr = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z, vyr = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
                    const float rc = cosf(CamRollNow()), rs = sinf(CamRollNow());
                    const float sx = (0.5f + 0.5f * (vxr * rc - vyr * rs) / (z * tanH)) * SCREEN_W;
                    const float sy = (0.5f - 0.5f * (vxr * rs + vyr * rc) / (z * tanV)) * SCREEN_H;
                    const float lockT = (PlayerWeapon().lockTime > 0.0f) ? PlayerWeapon().lockTime : 0.25f;
                    const float prog = fminf(1.0f, soldier.lockHeldTime / lockT);
                    const float scale = 3.0f + (0.0f - 3.0f) * prog;
                    const float pw = 0.025f * HudW43() * SCREEN_W, ph = 0.030f * SCREEN_H;
                    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
                    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
                    ApplyPass(PASS_HUD_2D);
                    glEnable(GL_TEXTURE_2D);
                    glBindTexture(GL_TEXTURE_2D, LvlTex("hud_target_onscreen"));
                    glColor4f(1.0f, 50.0f / 255.0f, 50.0f / 255.0f, 1.0f);
                    glBegin(GL_TRIANGLES);
                    for (int q = 0; q < 4; ++q)
                    {
                        const int qx = q & 1, qy = q >> 1;
                        const float ox = qx ? pw * scale : -pw * (1.0f + scale), oy = qy ? ph * scale : -ph * (1.0f + scale);
                        const float x0 = sx + ox, y0 = sy + oy, x1 = x0 + pw, y1 = y0 + ph;
                        const float u0 = qx * 0.5f, v0 = qy * 0.5f, u1 = u0 + 0.5f, v1 = v0 + 0.5f;
                        glTexCoord2f(u0, v0); glVertex2f(x0, y0); glTexCoord2f(u1, v0); glVertex2f(x1, y0); glTexCoord2f(u1, v1); glVertex2f(x1, y1);
                        glTexCoord2f(u0, v0); glVertex2f(x0, y0); glTexCoord2f(u1, v1); glVertex2f(x1, y1); glTexCoord2f(u0, v1); glVertex2f(x0, y1);
                    }
                    glEnd();
                    glColor4f(1, 1, 1, 1);
                    ApplyPass(PASS_WORLD_BASELINE);
                    glMatrixMode(GL_MODELVIEW); glPopMatrix();
                    glMatrixMode(GL_PROJECTION); glPopMatrix();
                    glMatrixMode(GL_MODELVIEW);
                }
            }
            ObjMarkerZoomRig(soldier.yaw, soldier.pitch, camPos, camYaw, camPitch, placed);
            DrawCampObjectiveHud(camPos, camYaw, camPitch, placed, uniqueModels);
            if (!g_missionOver) DrawCtfFlagHud();
            if (!g_missionOver) DrawCtfCarrierHints(camPos, camYaw, camPitch);
            DrawItemTimers(camPos, camYaw, camPitch, uniqueModels);
            if (g_tmgr.active && !g_targetMgrOldDbg && g_playerVehicle == g_tmgr.ownVeh && g_playerSeat == 0)
                DrawTargetMgrHud(camPos, camYaw, camPitch, placed, uniqueModels);
            else if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size() && LvlTex("hud_target_onscreen") != 0)
            {
                const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                if (pv.lockTarget >= 0 && (size_t)pv.lockTarget < g_vehicles.size()
                    && g_vehicles[(size_t)pv.lockTarget].alive
                    && g_vehicles[(size_t)pv.lockTarget].placedIndex < placed.size())
                {
                    const Vector3& tp = placed[g_vehicles[(size_t)pv.lockTarget].placedIndex].position;
                    const Vector3 d(tp.m_X - camPos.m_X, tp.m_Y + 1.5f - camPos.m_Y, tp.m_Z - camPos.m_Z);
                    const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
                    const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);
                    const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
                    if (z > 0.5f)
                    {
                        const float tanV = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f) / (ObjMarkerZOld() ? 1.0f : ObjMarkerZoomNow());
                        const float tanH = tanV * (float)SCREEN_W / (float)SCREEN_H;
                        const float vxr = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z, vyr = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
                        const float rc = cosf(CamRollNow()), rs = sinf(CamRollNow());
                        const float sx = (0.5f + 0.5f * (vxr * rc - vyr * rs) / (z * tanH)) * SCREEN_W;
                        const float sy = (0.5f - 0.5f * (vxr * rs + vyr * rc) / (z * tanV)) * SCREEN_H;
                        const WeaponStats* lw = VehicleSlotWeapon(pv, 0);
                        const float lockT = (lw != nullptr && lw->lockTime > 0.0f) ? lw->lockTime : 0.25f;
                        const float prog = fminf(1.0f, pv.lockTimer / lockT);
                        const float scale = 3.0f + (0.0f - 3.0f) * prog;
                        const float pw = 0.025f * HudW43() * SCREEN_W, ph = 0.030f * SCREEN_H;
                        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
                        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
                        ApplyPass(PASS_HUD_2D);
                        glEnable(GL_TEXTURE_2D);
                        glBindTexture(GL_TEXTURE_2D, LvlTex("hud_target_onscreen"));
                        if (prog >= 1.0f) glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
                        else glColor4f(1.0f, 50.0f / 255.0f, 50.0f / 255.0f, 1.0f);
                        glBegin(GL_TRIANGLES);
                        for (int q = 0; q < 4; ++q)
                        {
                            const int qx = q & 1, qy = q >> 1;
                            const float ox = qx ? pw * scale : -pw * (1.0f + scale), oy = qy ? ph * scale : -ph * (1.0f + scale);
                            const float x0 = sx + ox, y0 = sy + oy, x1 = x0 + pw, y1 = y0 + ph;
                            const float u0 = qx * 0.5f, v0 = qy * 0.5f, u1 = u0 + 0.5f, v1 = v0 + 0.5f;
                            glTexCoord2f(u0, v0); glVertex2f(x0, y0); glTexCoord2f(u1, v0); glVertex2f(x1, y0); glTexCoord2f(u1, v1); glVertex2f(x1, y1);
                            glTexCoord2f(u0, v0); glVertex2f(x0, y0); glTexCoord2f(u1, v1); glVertex2f(x1, y1); glTexCoord2f(u0, v1); glVertex2f(x0, y1);
                        }
                        glEnd();
                        glColor4f(1, 1, 1, 1);
                        ApplyPass(PASS_WORLD_BASELINE);
                        glMatrixMode(GL_MODELVIEW); glPopMatrix();
                        glMatrixMode(GL_PROJECTION); glPopMatrix();
                        glMatrixMode(GL_MODELVIEW);
                    }
                }
            }
            if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
            {
                float inbDist = -1.0f;
                for (const ActiveOrdnance& o : g_activeOrdnance)
                    if (o.targetVehicle == (int)g_playerVehicle)
                    {
                        const VehicleState& tv = g_vehicles[(size_t)g_playerVehicle];
                        const Vector3& tc = (tv.placedIndex < placed.size()) ? placed[tv.placedIndex].position
                                                                             : camPos;
                        const float dx = o.pos.m_X - tc.m_X, dy = o.pos.m_Y - (tc.m_Y + 1.5f), dz = o.pos.m_Z - tc.m_Z;
                        const float dd = sqrtf(dx * dx + dy * dy + dz * dz);
                        if (inbDist < 0.0f || dd < inbDist) inbDist = dd;
                    }
                if (g_missileWarnDbg) inbDist = 350.0f;
                if (inbDist >= 0.0f)
                {
                    static float s_warnPhase = 0.0f;
                    s_warnPhase += deltaSec * 6.2831853f * 0.7f;
                    const float a = 0.72f + 0.28f * sinf(s_warnPhase);
                    static const std::string s_missileMsg = LocString("game.missilelock", "Incoming Missile!");
                    char distTxt[16];
                    snprintf(distTxt, sizeof(distTxt), "%u", (unsigned)(int)inbDist);
                    const float mx = (SCREEN_W - RealTextWidth(g_uiFont, s_missileMsg.c_str(), 0.8f)) * 0.5f;
                    const float dx2 = (SCREEN_W - RealTextWidth(g_uiFont, distTxt, 1.0f)) * 0.5f;
                    DrawHudText(distTxt, dx2 + 1.0f, SCREEN_H * 0.55f + 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 0.7f * a);
                    DrawHudText(distTxt, dx2, SCREEN_H * 0.55f, 1.0f, 1.0f, 0.0f, 0.0f, a);
                    DrawHudText(s_missileMsg.c_str(), mx + 1.0f, SCREEN_H * 0.60f + 1.0f, 0.8f, 0.0f, 0.0f, 0.0f, 0.7f * a);
                    DrawHudText(s_missileMsg.c_str(), mx, SCREEN_H * 0.60f, 0.8f, 1.0f, 0.0f, 0.0f, a);
                    static bool s_warnLogged = false;
                    if (!s_warnLogged)
                    {
                        s_warnLogged = true;
                        checkpointf("LOCKON2 missile warning ON: \"%s\" (game.missilelock) + \"%s\" at viewport (0.500,0.600)/(0.500,0.550), colour 255,0,0, nearest missile %.1f m from the hull centre",
                                    s_missileMsg.c_str(), distTxt, inbDist);
                    }
                }
                else
                {
                    static bool s_warnOff = false;
                    if (!s_warnOff) { s_warnOff = true; checkpoint("LOCKON2 missile warning OFF (no live round targets the player's vehicle)"); }
                }
            }
            if (g_attackerHintTimer > 0.0f)
            {
                g_attackerHintTimer -= deltaSec;
                Vector3 ap = g_attackerHintPos;
                if (g_attackerHintAi >= 0 && (size_t)g_attackerHintAi < g_aiUnits.size()
                    && g_aiUnits[(size_t)g_attackerHintAi].placedIndex < placed.size())
                    ap = placed[g_aiUnits[(size_t)g_attackerHintAi].placedIndex].position;
                const Vector3 me = g_playerBlastPosValid ? g_playerBlastPos : camPos;
                const float dx = ap.m_X - me.m_X, dz = ap.m_Z - me.m_Z;
                if (dx * dx + dz * dz > 0.01f)
                {
                    const Vector3 cf = GetForward(camYaw, 0.0f), cr = GetRight(camYaw);
                    const float fwd = dx * cf.m_X + dz * cf.m_Z, rgt = dx * cr.m_X + dz * cr.m_Z;
                    const float l = sqrtf(fwd * fwd + rgt * rgt);
                    const float bf = fwd / l, br = rgt / l;
                    const float fade = fminf(1.0f, g_attackerHintTimer / 0.6f) * 0.6f;
                    const float W = (float)SCREEN_W, H = (float)SCREEN_H;
                    const float depthX = 0.055f * W, depthY = 0.075f * H;
                    struct Side { float weight; float ax, ay, bx, by, cx, cy, dx, dy; };
                    const Side sides[4] = {
                        { br,  W, H * 0.25f, W, H * 0.75f, W - depthX, H * 0.65f, W - depthX, H * 0.35f },
                        { -br, 0, H * 0.25f, 0, H * 0.75f, depthX,     H * 0.65f, depthX,     H * 0.35f },
                        { bf,  W * 0.30f, 0, W * 0.70f, 0, W * 0.62f, depthY, W * 0.38f, depthY },
                        { -bf, W * 0.30f, H, W * 0.70f, H, W * 0.62f, H - depthY, W * 0.38f, H - depthY },
                    };
                    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
                    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
                    ApplyPass(PASS_HUD_2D);
                    glDisable(GL_TEXTURE_2D);
                    for (const Side& sd : sides)
                    {
                        const float a = (sd.weight > 0.25f) ? fade * fminf(1.0f, (sd.weight - 0.25f) / 0.5f) : 0.0f;
                        if (a <= 0.01f) continue;
                        const float v[12] = { sd.ax, sd.ay, sd.bx, sd.by, sd.cx, sd.cy,  sd.ax, sd.ay, sd.cx, sd.cy, sd.dx, sd.dy };
                        const float c[24] = { 0.85f, 0.05f, 0.05f, a,  0.85f, 0.05f, 0.05f, a,  0.85f, 0.05f, 0.05f, 0.0f,
                                              0.85f, 0.05f, 0.05f, a,  0.85f, 0.05f, 0.05f, 0.0f,  0.85f, 0.05f, 0.05f, 0.0f };
                        glEnableClientState(GL_VERTEX_ARRAY); glVertexPointer(2, GL_FLOAT, 0, v);
                        glEnableClientState(GL_COLOR_ARRAY); glColorPointer(4, GL_FLOAT, 0, c);
                        glDrawArrays(GL_TRIANGLES, 0, 6);
                        glDisableClientState(GL_COLOR_ARRAY);
                    }
                    glColor4f(1, 1, 1, 1);
                    ApplyPass(PASS_WORLD_BASELINE);
                    glMatrixMode(GL_MODELVIEW); glPopMatrix();
                    glMatrixMode(GL_PROJECTION); glPopMatrix();
                    glMatrixMode(GL_MODELVIEW);
                }
            }
            {
                float heatV = 0.0f; bool hot = false; bool show = false;
                if (g_playerVehicle >= 0)
                {
                    const VehicleState& hv = g_vehicles[(size_t)g_playerVehicle];
                    const int hs = SeatWeaponSlot(g_playerSeat);
                    const WeaponStats* hw = VehicleSlotWeapon(hv, hs);
                    if (hw != nullptr && hw->heatPerShot > 0.0f) { heatV = hv.heat[hs]; hot = hv.overheated[hs]; show = true; }
                }
                else if (g_playerWeaponValid && g_playerWeapon.heatPerShot > 0.0f)
                { heatV = soldier.weaponHeat; hot = soldier.overheated; show = true; }
                {
                    static float s_lastFrac = -1.0f, s_sinceChange = 1e9f;
                    const float clip = PlayerClipSize();
                    if (g_playerVehicle < 0 && g_playerWeaponValid && clip > 0.0f && !soldier.dying)
                    {
                        const float frac = fmaxf(0.0f, (float)soldier.ammoInClip) / clip;
                        if (frac != s_lastFrac) { s_lastFrac = frac; s_sinceChange = 0.0f; } else s_sinceChange += deltaSec;
                        const float fade = s_sinceChange <= 6.030002f ? 1.0f : fmaxf(0.0f, 1.0f - (s_sinceChange - 6.030002f) / 0.5f);
                        DrawClipRing(frac, fade);
                    }
                    else { s_lastFrac = -1.0f; s_sinceChange = 1e9f; }
                }
                if (show)
                {
                    DrawHeatRing(heatV, hot);
                    if (hot)
                    {
                        static float s_pulse = 0.0f; s_pulse += deltaSec;
                        const float a2 = 0.6f + 0.4f * fabsf(sinf(s_pulse * 3.14159265f / 0.75f));
                        const float tw = RealTextWidth(g_uiFont, "OVERHEATED!", 0.8f);
                        DrawHudText("OVERHEATED!", SCREEN_W * 0.5f - tw * 0.5f, SCREEN_H * 0.75f, 0.8f, 230.0f / 255.0f, 70.0f / 255.0f, 0.0f, a2);
                    }
                }
            }

            DrawCpCaptureIndicator(soldier.position, g_playerVehicle < 0, deltaSec);

            if (g_playerIsHero && g_playerHeroMaxHealth > 0.0f)
            {
                const float gs = 0.539993f, w43 = HudW43();
                const float gx = 0.077446f * w43, gy = 0.826381f;
                const float frac = fmaxf(0.0f, fminf(1.0f, soldier.health / g_playerHeroMaxHealth));
                const GLuint glow = LvlTex("hud_herobar_saberglow"), hilt = LvlTex("hud_herobar_saberhilt");
                DrawHudBar(glow, gx + 0.147668f * gs * w43, gy - 0.009484f * gs, 0.3f * 1.903298f * gs * w43, 0.03f * 1.674797f * gs,
                    frac, 40.0f / 255.0f, 126.0f / 255.0f, 1.0f, 0.8f);
                DrawHudBar(glow, gx + 0.145533f * gs * w43, gy + 0.009719f * gs, 0.3f * 1.903298f * gs * w43, 0.03f * 0.471231f * gs,
                    frac, 1.0f, 1.0f, 1.0f, 0.8f);
                DrawHudBar(hilt, gx + 0.000034f * gs * w43, gy - 0.013004f * gs, 0.4f * 0.37f * gs * w43, 0.133f * 0.37f * gs,
                    1.0f, 1.0f, 1.0f, 1.0f, 0.5f);
            }
            {
                const int ht = soldier.team;
                const std::string* hc = (ht >= 1 && ht < 8) ? HeroClassForTeam(ht) : nullptr;
                if (hc != nullptr && g_heroTeam[ht].offered)
                {
                    const float w43 = HudW43();
                    auto x43 = [&](float f) { return (0.5f + (f - 0.5f) * w43) * SCREEN_W; };
                    const std::string name = LocString(LocKeyForClass(*hc, false), *hc);
                    std::string msg = "Play as %s?";
                    const size_t ps = msg.find("%s");
                    if (ps != std::string::npos) msg = msg.substr(0, ps) + name + msg.substr(ps + 2);
                    auto shadowed = [&](const char* t, float x, float cy, float cap, float r, float g, float b)
                    {
                        const float sc = 0.6f * cap / 0.0208f, base = (cy + cap * 0.5f) * SCREEN_H;
                        DrawHudText(t, x + 1.0f, base + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.8f);
                        DrawHudText(t, x, base, sc, r, g, b, 1.0f);
                    };
                    auto width = [&](const char* t, float cap) { return RealTextWidth(g_uiFont, t, 0.6f * cap / 0.0208f); };
                    const int left = (int)ceilf(fmaxf(0.0f, kHeroOfferSec - g_heroTeam[ht].offerSec));
                    char tbuf[16]; snprintf(tbuf, sizeof(tbuf), "%d", left);
                    shadowed(tbuf, x43(0.511f) - width(tbuf, 0.042f) * 0.5f, 0.765f, 0.042f, 244.0f / 255.0f, 244.0f / 255.0f, 162.0f / 255.0f);
                    shadowed(msg.c_str(), x43(0.4994f) - width(msg.c_str(), 0.023f) * 0.5f, 0.822f, 0.023f, 1.0f, 1.0f, 1.0f);
                    static GLuint s_dpadLR = 0;
                    if (s_dpadLR == 0)
                    {
                        glGenTextures(1, &s_dpadLR);
                        glBindTexture(GL_TEXTURE_2D, s_dpadLR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
                        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
                        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, kGlyphDpadLRW, kGlyphDpadLRH, 0, GL_RGBA, GL_UNSIGNED_BYTE, kGlyphDpadLR);
                    }
                    DrawHudBar(s_dpadLR, (x43(0.4997f) / SCREEN_W) - 0.019920f * w43, 0.865f - 0.026584f, 0.039840f * w43, 0.053168f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f);
                    const std::string yes = LocString("common.yes", "Yes"), no = LocString("common.no", "No");
                    shadowed(yes.c_str(), x43(0.4775f) - width(yes.c_str(), 0.023f), 0.866f, 0.023f, 1.0f, 1.0f, 1.0f);
                    shadowed(no.c_str(), x43(0.5315f), 0.866f, 0.023f, 1.0f, 1.0f, 1.0f);
                }
            }
            }
            {
                Vector3 mmPos = soldier.position; float mmYaw = soldier.yaw;
                if (g_playerVehicle >= 0 && g_vehicles[(size_t)g_playerVehicle].placedIndex < placed.size())
                {
                    mmPos = placed[g_vehicles[(size_t)g_playerVehicle].placedIndex].position;
                    mmYaw = g_vehicles[(size_t)g_playerVehicle].yaw;
                }
                if (!g_missionOver && !(g_dbgSkip & 4) && !g_smallMapDisabled) DrawMiniMap(mmPos, mmYaw);
            }
            if (!g_missionOver) DrawSpaceAssaultHud();
            CampHudUpdate(UiPausesGame() ? 0.0f : deltaSec);
            if (g_campCenterOld) DrawCampCenterMessage();
            else if (!g_campCenterText.empty() && g_campCenterT > 0.0f)
            {
                std::string t = g_campCenterText, line;
                for (size_t i = 0; i <= t.size(); ++i)
                {
                    const char c = i < t.size() ? t[i] : '\n';
                    if (c == '\r') continue;
                    if (c == '\n') { if (!line.empty()) { EventLine el; el.text = line; el.r = 1.0f; el.g = 1.0f; el.b = 0.0f; el.t = 0.0f; g_eventLines.push_back(el); } line.clear(); }
                    else line += c;
                }
                g_campCenterText.clear(); g_campCenterT = 0.0f;
            }
            {
                const float now = MissionClockSec();
                if (g_campObjUpdatedOn >= 0.0f && now >= g_campObjUpdatedOn && now < g_campObjUpdatedOff + 1.01f)
                {
                    float a = fminf(1.0f, (now - g_campObjUpdatedOn) / 0.2f);
                    if (now > g_campObjUpdatedOff) a = fmaxf(0.0f, 1.0f - (now - g_campObjUpdatedOff) / 1.01f);
                    const std::string txt = LocString("game.objectives.updated", "Objectives updated");
                    const float w43 = (4.0f / 3.0f) / ((float)SCREEN_W / (float)SCREEN_H);
                    const float sc = 0.8f;
                    const float right = (0.502503f + 0.432813f * w43) * SCREEN_W;
                    const float tw = RealTextWidth(g_uiFont, txt.c_str(), sc);
                    const float y = 0.826078f * SCREEN_H + (float)g_uiFont.lineHeight * sc;
                    const float p = 0.5f + 0.5f * cosf(now * 0.304f * 6.2831853f);
                    const float r = 1.0f + (150.0f / 255.0f - 1.0f) * p, g = r, b = 1.0f - p;
                    DrawHudText(txt.c_str(), right - tw + 1.0f, y + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.8f * a);
                    DrawHudText(txt.c_str(), right - tw, y, sc, r, g, b, a);
                }
            }
            {
                for (size_t i = 0; i < g_eventLines.size(); )
                {
                    EventLine& el = g_eventLines[i];
                    if (i == 0) el.t += UiPausesGame() ? 0.0f : deltaSec;
                    else if (el.t < 0.5f) el.t += UiPausesGame() ? 0.0f : deltaSec;
                    if (el.t >= 4.0f) { g_eventLines.erase(g_eventLines.begin()); continue; }
                    const float a = (el.t < 0.5f) ? el.t / 0.5f : (el.t > 3.5f ? fmaxf(0.0f, (4.0f - el.t) / 0.5f) : 1.0f);
                    const float lx = 0.079938f * SCREEN_W, ly = 0.191374f * SCREEN_H + 0.02f * SCREEN_H + (float)i * 0.034f * SCREEN_H;
                    DrawHudText(el.text.c_str(), lx + 1.0f, ly + 1.0f, 0.55f, 0.0f, 0.0f, 0.0f, 0.8f * a);
                    DrawHudText(el.text.c_str(), lx, ly, 0.55f, el.r, el.g, el.b, a);
                    ++i;
                }
            }
            if (g_missionOver)
            {
                static bool s_hudEndLogged = false;
                if (!s_hudEndLogged) { s_hudEndLogged = true; checkpointf("HUD: mission over - tickets and minimap hidden"); }
            }
            if (!g_missionOver)
            for (int slot = 1; slot <= 2; ++slot)
            {
                const int own = (soldier.team == 2) ? 2 : 1;
                const int t = (slot == 1) ? own : (3 - own);
                if ((size_t)t >= g_teams.size()) continue;
                if (CtfHudFlagMode() && g_teams[t].showPoints && !g_teamPtsOld)
                {
                    const float w43 = (4.0f / 3.0f) / ((float)SCREEN_W / (float)SCREEN_H);
                    const float gx = (slot == 1) ? 0.5f - 0.174945f : 0.5f + 0.173132f;
                    const float gy = 0.099208f + ((slot == 1) ? 0.027542f : 0.030501f);
                    const float iw = 0.07f * 0.75f * w43 * SCREEN_W, ih = 0.09f * 0.75f * SCREEN_H;
                    const GLuint ic = LvlTex("flag_icon");
                    if (ic != 0)
                    {
                        glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
                        glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
                        ApplyPass(PASS_HUD_2D);
                        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
                        glDisable(GL_CULL_FACE);
                        const bool mirror = (slot == 1);
                        auto icon = [&](float ox, float oy, float r, float g, float b) {
                            const float x0 = (gx + ox) * SCREEN_W - iw * 0.5f, y0 = (gy + oy) * SCREEN_H - ih * 0.5f;
                            if (mirror) UiBlit(ic, x0 + iw, y0, -iw, ih, r, g, b, 0.75f * 0.8f);
                            else        UiBlit(ic, x0, y0, iw, ih, r, g, b, 0.75f * 0.8f);
                        };
                        icon((slot == 1) ? 0.003118f : 0.002929f, (slot == 1) ? 0.002940f : 0.003887f, 0.0f, 0.0f, 0.0f);
                        if (slot == 1) icon(0.0f, 0.0f, 1.0f / 255.0f, 86.0f / 255.0f, 213.0f / 255.0f);
                        else           icon(0.0f, 0.0f, 150.0f / 255.0f, 15.0f / 255.0f, 25.0f / 255.0f);
                        glMatrixMode(GL_PROJECTION); glPopMatrix();
                        glMatrixMode(GL_MODELVIEW); glPopMatrix();
                        ApplyPass(PASS_WORLD_BASELINE);
                    }
                    char pt[16]; snprintf(pt, sizeof pt, "%d", g_teams[t].score);
                    const float kS = 0.85f;
                    const float px = (gx + ((slot == 1) ? 0.004896f : 0.004050f)) * SCREEN_W - RealTextWidth(g_uiFont, pt, kS) * 0.5f;
                    const float py = (gy + ((slot == 1) ? 0.030506f : 0.030949f)) * SCREEN_H + (float)g_uiFont.lineHeight * kS;
                    DrawHudText(pt, px + 2.0f, py + 2.0f, kS, 0.0f, 0.0f, 0.0f, 0.8f);
                    if (slot == 1) DrawHudText(pt, px, py, kS, 1.0f / 255.0f, 86.0f / 255.0f, 213.0f / 255.0f, 0.8f);
                    else           DrawHudText(pt, px, py, kS, 133.0f / 255.0f, 32.0f / 255.0f, 32.0f / 255.0f, 0.8f);
                    static bool s_logged = false;
                    if (!s_logged) { s_logged = true; checkpointf("CTFHUDPTS team counters: CTF icon \"flag_icon\" %s + points (team %d shows %d)", ic ? "loaded" : "MISSING", t, g_teams[t].score); }
                    continue;
                }
                const bool infinite = !g_teamScoreActive && g_teams[t].reinforcementCount < 0;
                if (infinite && g_ticketDashOld) continue;
                const float rx = (slot == 1) ? 0.2731f : 0.7256f;
                const float ry = 0.147f;
                const float cr = (slot == 1) ? 1.0f / 255.0f : 150.0f / 255.0f;
                const float cg = (slot == 1) ? 86.0f / 255.0f : 30.0f / 255.0f;
                const float cb = (slot == 1) ? 213.0f / 255.0f : 30.0f / 255.0f;
                char rText[24];
                if (g_teamScoreActive)
                {
                    const int scoreLimit = HudScoreLimit();
                    if (scoreLimit > 0) snprintf(rText, sizeof(rText), "%d/%d", g_teams[t].score, scoreLimit);
                    else                snprintf(rText, sizeof(rText), "%d", g_teams[t].score);
                }
                else if (infinite)     snprintf(rText, sizeof(rText), "--");
                else                   snprintf(rText, sizeof(rText), "%d", g_teams[t].reinforcementCount);
                {
                    const float kTicketScale = 0.85f;
                    const float tw2 = RealTextWidth(g_uiFont, rText, kTicketScale);
                    const float tx = rx * SCREEN_W - tw2 * 0.5f;
                    const float ty = ry * SCREEN_H;
                    DrawHudText(rText, tx + 2.0f, ty + 2.0f, kTicketScale, 0.0f, 0.0f, 0.0f, 0.7f);
                    DrawHudText(rText, tx, ty, kTicketScale, cr, cg, cb, 0.8f);
                }
            }

            if (!g_missionOver && !(g_dbgSkip & 4))
            {
                float secs = 0.0f; bool running = false;
                if (HudObjectiveTimerEvent(secs, running))
                {
                    const float fTime = secs + 0.5f;
                    const int whole = (int)fTime;
                    char num[24];
                    snprintf(num, sizeof(num), "%d:%02d", whole / 60, whole % 60);
                    const float kObjScale = 1.0625f;
                    const float lineH = (float)g_uiFont.lineHeight * kObjScale;
                    const float objX = 0.792697f * SCREEN_W, objTop = 0.306570f * SCREEN_H;
                    DrawHudText(num, (0.792697f + 0.002994f) * SCREEN_W, (0.306570f + 0.003211f) * SCREEN_H + lineH,
                                kObjScale, 0.0f, 0.0f, 0.0f, 0.5f);
                    DrawHudText(num, objX, objTop + lineH, kObjScale, 192.0f / 255.0f, 224.0f / 255.0f, 224.0f / 255.0f, 0.5f);
                    if (g_showTimerLogDbg)
                    {
                        static int s_showText = -1, s_showRunning = -1;
                        if (whole != s_showText || (int)running != s_showRunning)
                        {
                            s_showText = whole; s_showRunning = (int)running;
                            checkpointf("SHOWTIMER t=%.2f timer=\"%s\"/%d value=%.3f running=%d -> \"%s\"; element "
                                        "Group(\"objectivetimerGROUP\") Position(0.792697,0.306570) + shadow(0.002994,0.003211) "
                                        "TextFont gamefont_medium TextScale 1.25 (port 0.85x1.25=%.4f) Colour(192,224,224) Alpha 0.50; "
                                        "drawn at (%.1f,%.1f) screen",
                                        g_aiClock, g_timers[(size_t)g_hudObjectiveTimerIdx].name.c_str(), g_hudObjectiveTimerIdx,
                                        secs, (int)running, num, kObjScale, objX, objTop + lineH);
                        }
                    }
                }
            }

            if (!g_missionOver && !g_noVictoryTimerDbg && !(g_dbgSkip & 4))
            {
                float secs = 0.0f; bool running = false;
                const int ev = HudTimerEvent((soldier.team == 2) ? 2 : 1, secs, running);
                (void)running;
                if (ev != 0)
                {
                    const bool oldRule = g_hudTimerOldDbg;
                    const int whole = (int)secs;
                    char num[24];
                    snprintf(num, sizeof(num), "%d:%02d", whole / 60, whole % 60);
                    const char* labelKey = (ev > 0) ? "common.victoryin" : "common.defeatin";
                    const std::string label = LocString(labelKey, (ev > 0) ? "Victory In" : "Defeat In");
                    const float kNumScale = 1.0625f, kLabelScale = 0.55f;
                    const float numX = 0.803756f * SCREEN_W, numTop = 0.339050f * SCREEN_H;
                    const float lblX = ((oldRule && ev < 0) ? 0.657463f : 0.838633f) * SCREEN_W;
                    const float lblTop = ((oldRule && ev < 0) ? 0.358161f : 0.309905f) * SCREEN_H;
                    const int ascentPx = g_uiFont.ascender > 0 ? g_uiFont.ascender : 23;
                    const float numBase = numTop + (oldRule ? 0.0f : (float)ascentPx * kNumScale);
                    const float lblBase = lblTop + (oldRule ? 0.0f : (float)ascentPx * kLabelScale);
                    const float nr = (ev > 0) ? 0.0f : 230.0f / 255.0f;
                    const float ng = (ev > 0) ? 87.0f / 255.0f : 10.0f / 255.0f;
                    const float nb = (ev > 0) ? 213.0f / 255.0f : 0.0f;
                    const float na = (ev > 0) ? 1.0f : 0.4f;
                    const float sa = (ev > 0) ? 1.0f : 0.7f;
                    const float tw = RealTextWidth(g_uiFont, num, kNumScale);
                    const float lw = RealTextWidth(g_uiFont, label.c_str(), kLabelScale);
                    DrawHudText(num, numX + 2.0f, numBase + 2.0f, kNumScale, 0.0f, 0.0f, 0.0f, sa);
                    DrawHudText(num, numX, numBase, kNumScale, nr, ng, nb, na);
                    DrawHudText(label.c_str(), lblX - lw * 0.5f, lblBase, kLabelScale, 1.0f, 1.0f, 1.0f, 1.0f);
                    if (g_hudTimerLogDbg)
                    {
                        static int s_htWhole = -1, s_htEv = 99;
                        if (whole != s_htWhole || ev != s_htEv)
                        {
                            s_htWhole = whole; s_htEv = ev;
                            const float numInkTop = numBase - (float)ascentPx * kNumScale;
                            const float lblInkTop = lblBase - (float)ascentPx * kLabelScale;
                            const float gapPx = numInkTop - lblBase;
                            checkpointf("HUDTIMER ev=%s label=\"%s\" number=\"%s\" rule=%s ascent %d px | number x %.1f..%.1f y %.1f..%.1f | "
                                        "label x %.1f..%.1f y %.1f..%.1f (centre %.1f) | label-bottom -> number-top %.1f px (%s) | "
                                        "label centre - number left %.1f px",
                                        (ev > 0) ? "victory" : "defeat", label.c_str(), num, oldRule ? "old" : "new", ascentPx,
                                        numX, numX + tw, numInkTop, numBase, lblX - lw * 0.5f, lblX + lw * 0.5f, lblInkTop, lblBase, lblX,
                                        gapPx, gapPx >= 0.0f ? "clear" : "OVERLAP", lblX - numX);
                        }
                    }
                }
            }
        }

        {
            char fpsText[24];
            snprintf(fpsText, sizeof(fpsText), "FPS: %.1f", currentFPS);
            if (g_showFps && !(g_dbgSkip & 2)) DrawOverlayText(fpsText, 10.0f, 10.0f, 2.5f, 1.0f, 1.0f, 0.2f);
        }
        usOverlay += sceKernelGetProcessTimeWide() - phaseT0;
    }
}

