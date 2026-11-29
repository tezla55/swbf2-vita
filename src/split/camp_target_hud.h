
static int g_campTargetLog = 0;

static int g_objMarkerZTok = -1;
static void ObjMarkerZReadTokens()
{
    if (g_objMarkerZTok >= 0) return;
    g_objMarkerZTok = 0;
    char b[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    if (strstr(b, "markerzold")) g_objMarkerZTok |= 1;
    if (strstr(b, "markerzdbg")) g_objMarkerZTok |= 2;
}
static bool ObjMarkerZOld() { ObjMarkerZReadTokens(); return (g_objMarkerZTok & 1) != 0; }
static bool ObjMarkerZDbg() { ObjMarkerZReadTokens(); return (g_objMarkerZTok & 2) != 0; }

static float ObjMarkerZoomNow() { return (g_camZoomFactor > 0.01f) ? g_camZoomFactor : 1.0f; }
static const CtfFlagState* CampMarkerFlag(const CampMarker& m)
{
    return (m.kind == 0 && m.entityIndex < g_scriptEntities.size()) ? CtfFlagByName(g_scriptEntities[m.entityIndex].name.c_str()) : nullptr;
}

static Vector3 CampMarkerPoint(const Vector3& base, const CtfFlagState* mf)
{
    if (mf != nullptr && mf->carrier == nullptr)
        return Vector3(base.m_X + mf->boundCenter.m_X, base.m_Y + mf->boundCenter.m_Y + fminf(4.0f, mf->boundRadius * 0.7f), base.m_Z + mf->boundCenter.m_Z);
    return Vector3(base.m_X, base.m_Y + 1.4f, base.m_Z);
}

static void CampMarkerLivePositions(const CampMarker& m, const std::vector<PlacedInstance>& placed, std::vector<Vector3>& out);

static void ObjMarkerZoomRig(float& soldierYaw, float& soldierPitch, const Vector3& camPos, float camYaw, float camPitch,
                             const std::vector<PlacedInstance>& placed)
{
    if (!ObjMarkerZDbg() || g_playerVehicle >= 0) return;
    static float s_start = -1.0f;
    static bool s_sniper = false;
    static int s_shot = 0;
    std::vector<Vector3> pts;
    const CampMarker* hit = nullptr; Vector3 c;
    for (const CampMarker& m : g_campMarkers)
    {
        if (!m.showHud || m.kind == 1) continue;
        if ((m.teamMask & (1u << g_playerTeam)) == 0) continue;
        CampMarkerLivePositions(m, placed, pts);
        if (pts.empty()) continue;
        c = CampMarkerPoint(pts[0], CampMarkerFlag(m)); hit = &m; break;
    }
    if (hit == nullptr) return;

    {
        static float s_last = -1.0f, s_vt = 0.0f;
        const float now = MissionClockSec();
        const float dt = (s_last >= 0.0f && now > s_last) ? fminf(now - s_last, 0.1f) : 0.0f;
        s_last = now;
        if (UiIsActive() || g_missionOver) return;
        if (s_start < 0.0f) { s_start = 0.0f; s_vt = 0.0f; checkpointf("OBJMARKERZOOM rig starts: marker \"%s\" at t %.2f", hit->texture.c_str(), now); }
        s_vt += dt;
        s_start = s_vt;
    }
    const float el = s_start;

    const float wantYaw = ((el < 6.0f) ? 4.0f : 1.2f) * 3.14159265f / 180.0f;
    const float wantPitch = ((el < 6.0f) ? 2.0f : 0.6f) * 3.14159265f / 180.0f;
    const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
    const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);
    const Vector3 d(c.m_X - camPos.m_X, c.m_Y - camPos.m_Y, c.m_Z - camPos.m_Z);
    const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
    const float vx = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z;
    const float vy = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
    if (z > 0.5f)
    {
        const float yawOff = atan2f(vx, z), pitchOff = atan2f(vy, sqrtf(vx * vx + z * z));
        const float dy = wantYaw - yawOff, dp = wantPitch - pitchOff;

        soldierYaw += fmaxf(-0.03f, fminf(0.03f, dy * 0.35f));
        soldierPitch -= fmaxf(-0.03f, fminf(0.03f, dp * 0.35f));
    }

    if (el < 2.0f) g_testZoomHeld = false;
    else if (el < 6.0f) g_testZoomHeld = true;
    else if (el < 12.0f) g_testZoomHeld = (el >= 6.1f && fmodf(el - 6.1f, 1.5f) < 0.1f);
    else g_testZoomHeld = false;
    if (el >= 6.0f && !s_sniper)
    {
        s_sniper = true;
        for (size_t wi = 0; wi < g_weaponTable.size(); ++wi)
            if (g_weaponTable[wi].name.find("weap_inf_sniper_rifle") != std::string::npos && g_weaponTable[wi].zoomFirstPerson)
            {
                g_playerWeapon = g_weaponTable[wi]; g_playerWeaponValid = true; g_playerWeaponIndex = (int)wi;
                checkpointf("OBJMARKERZOOM rig equips %s: zoom %.1f..%.1f firstperson %d at t %.2f",
                            g_playerWeapon.name.c_str(), g_playerWeapon.zoomMin, g_playerWeapon.zoomMax, (int)g_playerWeapon.zoomFirstPerson, el);
                break;
            }
    }
    if (s_shot == 0 && el > 1.0f && g_shotRequest.empty()) { g_shotRequest = "markerz_a"; s_shot = 1; }
    else if (s_shot == 1 && el > 4.5f && g_shotRequest.empty()) { g_shotRequest = "markerz_b"; s_shot = 2; }
    else if (s_shot == 2 && el > 8.2f && g_shotRequest.empty()) { g_shotRequest = "markerz_c"; s_shot = 3; }
}

static void CampMarkerLivePositions(const CampMarker& m, const std::vector<PlacedInstance>& placed, std::vector<Vector3>& out)
{
    out.clear();
    if (m.kind == 0)
    {
        if (m.entityIndex >= g_scriptEntities.size()) return;
        const std::string& nm = g_scriptEntities[m.entityIndex].name;
        if (CtfFlagState* f = CtfFlagByName(nm.c_str()))
        {
            Vector3 cp; int ct = 0; bool alive = false, inV = false;
            if (f->carrier != nullptr && CtfCharState(f->carrier, cp, ct, alive, inV)) out.push_back(cp);
            else out.push_back(f->freePos);
            return;
        }
        for (size_t i = 0; i < placed.size(); ++i)
            if (placed[i].modelIndex != MODEL_LOAD_FAILED && strcasecmp(placed[i].instName.c_str(), nm.c_str()) == 0)
            { out.push_back(placed[i].position); return; }
        out.push_back(g_scriptEntities[m.entityIndex].position);
    }
    else if (m.kind == 2)
    {
        for (const AIUnitState& au : g_aiUnits)
            if (au.life == AI_LIFE_ALIVE && au.placedIndex < placed.size() && placed[au.placedIndex].unitClass == m.className)
                out.push_back(placed[au.placedIndex].position);
        std::vector<Vector3> st; CampMarkerPositions(m, st);
        out.insert(out.end(), st.begin(), st.end());
    }

}

static void DrawCampObjectiveHud(const Vector3& camPos, float camYaw, float camPitch, const std::vector<PlacedInstance>& placed,
                                 const std::vector<ModelData>& uniqueModels)
{
    if (g_campMarkers.empty()) return;
    const GLuint texOn = LvlTex("hud_objective_icon"), texHid = LvlTex("hud_objective_icon_hidden"),
                 texOff = LvlTex("hud_objective_icon_offscreen"), texFlag = LvlTex("hud_target_flag_onscreen");

    const bool flagRules = (g_gameRules != 2);
    if (texOn == 0 && texOff == 0) return;
    ObjMarkerZReadTokens();
    const bool zOld = ObjMarkerZOld();
    const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
    const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);

    const float tanV = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f) / (zOld ? 1.0f : ObjMarkerZoomNow());
    const float tanH = tanV * (float)SCREEN_W / (float)SCREEN_H;

    const float w43 = zOld ? 1.0f : HudW43();

    float mzProj[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 }, mzView[16] = { 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1 };
    if (ObjMarkerZDbg())
    {
        glGetFloatv(GL_PROJECTION_MATRIX, mzProj); glGetFloatv(GL_MODELVIEW_MATRIX, mzView);
        static float s_cal = -100.0f;
        if (MissionClockSec() >= s_cal)
        {
            s_cal = MissionClockSec() + 1.0f;
            const float tv = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f) / ObjMarkerZoomNow();
            const float cx = -(mzView[0] * mzView[12] + mzView[1] * mzView[13] + mzView[2] * mzView[14]);
            const float cy = -(mzView[4] * mzView[12] + mzView[5] * mzView[13] + mzView[6] * mzView[14]);
            const float cz = -(mzView[8] * mzView[12] + mzView[9] * mzView[13] + mzView[10] * mzView[14]);
            checkpointf("OBJMARKERZOOM calib t=%.2f zoom %.3f | proj m0 %.6f m5 %.6f | lens m0 %.6f m5 %.6f | view eye (%.2f,%.2f,%.2f) camPos (%.2f,%.2f,%.2f)",
                        MissionClockSec(), ObjMarkerZoomNow(), mzProj[0], mzProj[5],
                        1.0f / (tv * (float)SCREEN_W / (float)SCREEN_H), 1.0f / tv, cx, cy, cz, camPos.m_X, camPos.m_Y, camPos.m_Z);
        }
    }
    const float kSafe = 0.9f;
    bool inFlyer = false;
    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
    { auto dit = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls); inFlyer = dit != g_vehicleClassDefs.end() && dit->second.IsFlyer(); }
    const float mt = fmodf(MissionClockSec(), 1.0f);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glEnable(GL_TEXTURE_2D);
    auto quad = [&](GLuint tex, float px, float py, float x0, float y0, float x1, float y1, float rot, float sc, float r, float g, float b, float a) {
        if (tex == 0 || a <= 0.0f) return;
        glBindTexture(GL_TEXTURE_2D, tex);
        glColor4f(r, g, b, a);
        const float c = cosf(rot), sn = sinf(rot);
        auto P = [&](float x, float y, float u, float v) { x *= sc; y *= sc; glTexCoord2f(u, v); glVertex2f(px + x * c - y * sn, py + x * sn + y * c); };
        glBegin(GL_TRIANGLES);
        P(x0, y0, 0, 0); P(x1, y0, 1, 0); P(x1, y1, 1, 1);
        P(x0, y0, 0, 0); P(x1, y1, 1, 1); P(x0, y1, 0, 1);
        glEnd();
    };
    std::vector<Vector3> pts;
    int drawn = 0;
    for (const CampMarker& m : g_campMarkers)
    {
        if (!m.showHud || m.kind == 1) continue;
        if ((m.teamMask & (1u << g_playerTeam)) == 0) continue;
        CampMarkerLivePositions(m, placed, pts);
        const CtfFlagState* mf = CampMarkerFlag(m);
        const bool isFlag = flagRules && mf != nullptr && texFlag != 0;
        for (const Vector3& base : pts)
        {

            const Vector3 c = CampMarkerPoint(base, mf);
            const Vector3 d(c.m_X - camPos.m_X, c.m_Y - camPos.m_Y, c.m_Z - camPos.m_Z);
            const float dist = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
            if (dist > 10000.0f || dist < 0.01f) continue;
            const float z = d.m_X * cf.m_X + d.m_Y * cf.m_Y + d.m_Z * cf.m_Z;
            const float vx = d.m_X * cr.m_X + d.m_Y * cr.m_Y + d.m_Z * cr.m_Z, vy = d.m_X * cu.m_X + d.m_Y * cu.m_Y + d.m_Z * cu.m_Z;
            float nx = vx / (fmaxf(fabsf(z), 0.01f) * tanH), ny = vy / (fmaxf(fabsf(z), 0.01f) * tanV);
            if (z < 0.0f) { nx = -nx; ny = -ny; }
            const float dot = z / dist;
            if (!inFlyer && dot < 0.2f && fabsf(ny) > fabsf(nx) * 0.3f)
            {
                float lim = fabsf(nx) * 0.3f;
                if (dot > 0.0f) lim = lim + (fabsf(ny) - lim) * (dot / 0.2f);
                ny *= lim / fabsf(ny);
            }
            bool off = false;
            if (dot <= 0.0f || fabsf(nx) > kSafe || fabsf(ny) > kSafe)
            {
                const float k = (fabsf(nx) >= fabsf(ny)) ? kSafe / fmaxf(fabsf(nx), 1e-4f) : kSafe / fmaxf(fabsf(ny), 1e-4f);
                nx *= k; ny *= k; off = true;
            }

            float hd = 0.0f; Vector3 hp; size_t hitPlaced = SIZE_MAX;
            const Vector3 dir(d.m_X / dist, d.m_Y / dist, d.m_Z / dist);
            const bool hidden = FireRayHitTest(camPos, dir, fmaxf(0.1f, dist - 2.0f), uniqueModels, placed, hd, hp, SIZE_MAX, true, &hitPlaced);
            const float sx = (0.5f + 0.5f * nx) * SCREEN_W, sy = (0.5f - 0.5f * ny) * SCREEN_H;
            float ft = (dist - 100.0f) / (10000.0f - 100.0f); ft = fmaxf(0.0f, fminf(1.0f, ft));
            float sc = (1.0f - ft) * 1.0f + 0.5f * ft;
            if (m.pulse && !off) sc = (1.0f - mt) * sc + m.pulseStartScale;
            float a = m.flash ? (1.0f - mt) : 1.0f;
            const float w = 0.05f * w43 * SCREEN_W, h = 0.06f * SCREEN_H;

            if (ObjMarkerZDbg())
            {
                static float s_mzLog = -100.0f;
                if (MissionClockSec() >= s_mzLog)
                {
                    s_mzLog = MissionClockSec() + 0.5f;
                    const float zc = fmaxf(fabsf(z), 0.01f);
                    const float tx = (0.5f + 0.5f * (vx * mzProj[0]) / zc) * SCREEN_W;
                    const float ty = (0.5f - 0.5f * (vy * mzProj[5]) / zc) * SCREEN_H;
                    checkpointf("OBJMARKERZOOM t=%.2f tex \"%s\" zoom %.3f old %d dist %.1f m marker (%.1f, %.1f) target (%.1f, %.1f) d (%.1f, %.1f) icon %.1f x %.1f px aspect %.3f%s",
                                MissionClockSec(), m.texture.c_str(), ObjMarkerZoomNow(), (int)zOld, dist, sx, sy, tx, ty,
                                sx - tx, sy - ty, w, h, w / h, off ? " OFF" : "");
                }
            }

            if (off)
                quad(texOff, sx, sy, -0.5f * w, -0.5f * h, 0.5f * w, 0.5f * h, atan2f(nx, ny), sc, m.r, m.g, m.b, a);
            else if (isFlag)
                quad(texFlag, sx, sy, -0.5f * w, -h, 0.5f * w, 0.0f, 0.0f, sc, m.r, m.g, m.b, a);
            else
                quad(hidden && texHid ? texHid : texOn, sx, sy, -0.5f * w, -h, 0.5f * w, 0.0f, 0.0f, sc, m.r, m.g, m.b, a);
            ++drawn;
            if (g_campTargetLog < 24 && ++g_campTargetLog)
                checkpointf("CAMPTARGET %s at %.0f m: %s (%.0f, %.0f) scale %.2f%s", m.texture.c_str(), dist, off ? "OFF screen" : "on screen",
                            sx, sy, sc, hidden ? " hidden" : "");
        }
    }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    {
        static int s_on = -1; static float s_t = -1.0f; static int s_n = 0;
        if (s_on < 0) { s_on = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "campshot")) s_on = 1; } }
        if (s_on == 1 && drawn > 0)
        {
            if (s_t < 0.0f) s_t = MissionClockSec();
            const float el = MissionClockSec() - s_t;
            if (s_n == 0 && el > 3.0f && g_shotRequest.empty()) { g_shotRequest = "camptarget_a"; s_n = 1; }
            else if (s_n == 1 && el > 9.0f && g_shotRequest.empty()) { g_shotRequest = "camptarget_b"; s_n = 2; }
            else if (s_n == 2 && el > 10.0f) { g_largeMapOn = true; s_n = 3; }
        }
    }
}

static void DrawCtfCarrierHints(const Vector3& camPos, float camYaw, float camPitch)
{
    if (g_ctfGameplayType != CTF_GP_1FLAG && g_ctfGameplayType != CTF_GP_2FLAG) return;
    static int s_old = -1;
    if (s_old < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s_old = strstr(b, "ctfcarrierold") ? 1 : 0; }
    if (s_old) return;
    const GLuint tex = LvlTex("hud_target_flag_onscreen");
    if (tex == 0) return;
    const float W = (float)SCREEN_W, H = (float)SCREEN_H;
    const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
    const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);

    const float zf = (g_camZoomFactor > 0.01f) ? g_camZoomFactor : 1.0f;
    const float tanV = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f) / zf;
    const float tanH = tanV * W / H;
    bool begun = false;
    for (const CtfFlagState& f : g_ctfFlags)
    {
        if (f.team < 0 || f.carrier == nullptr || f.carrier == g_playerSoldierForScripts) continue;
        Vector3 p; int ct = 0; bool al = false, iv = false;
        if (!CtfCharState(f.carrier, p, ct, al, iv) || !al) continue;
        p.m_Y += 1.8f;
        const float dx = p.m_X - camPos.m_X, dy = p.m_Y - camPos.m_Y, dz = p.m_Z - camPos.m_Z;
        const float z = dx * cf.m_X + dy * cf.m_Y + dz * cf.m_Z;
        if (z < 0.5f) continue;
        const float sx = W * 0.5f + (dx * cr.m_X + dy * cr.m_Y + dz * cr.m_Z) / (z * tanH) * W * 0.5f;
        const float sy = H * 0.5f - (dx * cu.m_X + dy * cu.m_Y + dz * cu.m_Z) / (z * tanV) * H * 0.5f;
        if (sx < 0.0f || sx > W || sy < 0.0f || sy > H) continue;
        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        float t = (dist - 100.0f) / 400.0f; t = t < 0.0f ? 0.0f : (t > 1.0f ? 1.0f : t);
        const float sc = 1.5f * (1.0f - t) + 0.75f * t;
        const float w = 0.05f * HudW43() * W * sc, h = 0.06f * H * sc;
        const float by = sy - 0.05f * H;
        const bool friendly = (ct == g_playerTeam);
        if (!begun)
        {
            begun = true;
            glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
            glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
            ApplyPass(PASS_HUD_2D);
            glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        UiBlit(tex, sx - 0.5f * w, by - h, w, h, friendly ? 0.0f : 175.0f / 255.0f, friendly ? 86.0f / 255.0f : 0.0f, friendly ? 213.0f / 255.0f : 0.0f, 1.0f);
        static int s_log = 0;
        if (s_log < 8) { ++s_log; checkpointf("CTFFLAGS carrier hint: team %d (%s) at %.0f m, scale %.2f", ct, friendly ? "friendly" : "enemy", dist, sc); }
        { static int s_shot = 0; if (ProofShotsOn() && s_shot < 2 && g_shotRequest.empty()) { static int fr = 0; if (++fr == 10 || fr == 150) { g_shotRequest = fr == 10 ? "ctf_carrier_a" : "ctf_carrier_b"; ++s_shot; } } }
    }
    if (begun)
    {
        glMatrixMode(GL_PROJECTION); glPopMatrix();
        glMatrixMode(GL_MODELVIEW); glPopMatrix();
        ApplyPass(PASS_WORLD_BASELINE);
    }
}

static void DrawCtfFlagHud()
{
    if (g_ctfGameplayType == CTF_GP_NONE || g_ctfGameplayType == CTF_GP_CAMPAIGN || g_ctfFlags.empty()) return;
    int fc = 0, fd = 0, ec = 0, ed = 0;
    for (const CtfFlagState& f : g_ctfFlags)
    {
        if (f.team < 0) continue;
        int aff = (f.team == 0) ? 0 : (f.team == g_playerTeam ? 1 : (IsHostile(g_playerTeam, f.team) ? -1 : 0));
        if (f.carrier != nullptr)
        {
            if (aff == 0) { Vector3 p; int ct = 0; bool al = false, iv = false; if (CtfCharState(f.carrier, p, ct, al, iv)) aff = (ct == g_playerTeam) ? -1 : 1; }

            if (aff > 0) ++fc; else ++ec;
        }
        else if (f.moved) { if (aff > 0) ++fd; else ++ed; }
    }
    const float W = (float)SCREEN_W, H = (float)SCREEN_H, w43 = HudW43();
    const float gx = 0.865404f * W, gy = 0.295744f * H;
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, W, H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    auto bmp = [&](const char* tex, float ox, float oy, float rw, float rh, float sc, int r, int g, int b) {
        const GLuint t = LvlTex(tex); if (t == 0) return;
        UiBlit(t, gx + ox * w43 * W, gy + oy * H, rw * sc * w43 * W, rh * sc * H, r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
    };
    auto num = [&](int n, float ox, float oy, int r, int g, int b) {
        char s[8]; snprintf(s, sizeof(s), "%d", n);
        DrawHudText(s, gx + ox * w43 * W, gy + oy * H + (float)g_uiFont.lineHeight * 0.8f, 0.8f, r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
    };
    if (fc > 0)
    {
        bmp("flag_carried", 0.0f, 0.0f, 0.04f, 0.07f, 1.0f, 150, 10, 10);
        bmp("flag_team_carried", 0.017312f, -0.033098f, 0.04f, 0.07f, 0.7f, 0, 86, 213);
        if (fc > 1) num(fc, 0.045156f, 0.009f, 150, 0, 0);
    }
    if (fd > 0)
    {
        bmp("flag_dropped", -0.007348f, -0.00738f, 0.050026f, 0.056726f, 1.3f, 0, 86, 213);
        if (fd > 1) num(fd, 0.045156f, 0.089f, 150, 0, 0);
    }
    if (ec > 0)
    {
        bmp("flag_carried", 0.00293f, 0.116245f, 0.04f, 0.07f, 1.0f, 0, 86, 213);
        bmp("flag_team_carried", 0.019844f, 0.076532f, 0.04f, 0.07f, 0.7f, 150, 0, 0);
        if (ec > 1) num(ec, 0.045156f, 0.169f, 0, 86, 213);
    }
    if (ed > 0)
    {
        bmp("flag_dropped", -0.006854f, 0.103979f, 0.05f, 0.056335f, 1.3f, 150, 0, 0);
        if (ed > 1) num(ed, 0.045156f, 0.249f, 0, 86, 213);
    }
    static int s_log = 0;
    if ((fc || fd || ec || ed) && s_log < 6) { ++s_log; checkpointf("CTFHUD friend carried %d dropped %d | enemy carried %d dropped %d", fc, fd, ec, ed); }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    ApplyPass(PASS_WORLD_BASELINE);
}
