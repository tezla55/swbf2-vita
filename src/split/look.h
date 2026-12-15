
enum PlayerCtrlMode { CTRL_MODE_SOLDIER = 0, CTRL_MODE_VEHICLE, CTRL_MODE_FLYER, CTRL_MODE_JEDI, CTRL_MODE_TURRET, CTRL_MODE_COUNT };
static const char* const kCtrlModeName[CTRL_MODE_COUNT] = { "Soldier", "Vehicle", "Flyer", "Jedi", "Turret" };
static int  g_optLookScaleX[CTRL_MODE_COUNT] = { 4, 4, 4, 4, 4 };
static int  g_optLookScaleY[CTRL_MODE_COUNT] = { 4, 4, 4, 4, 4 };
static bool g_optFlipY[CTRL_MODE_COUNT]      = { false, false, true, false, false };
static const bool kRetailFlipY[CTRL_MODE_COUNT] = { false, false, true, false, false };
static int  g_optGyroMode = 1;
static int  g_optGyroScale = 5;
static const char* const kGyroModeName[3] = { "Off", "While Zoomed", "Always" };
static float g_lookBuildup = 0.0f;
static bool g_lookRampLog = false;
static bool g_lookOldRule = getenv("SWBF2_LOOKOLD") != nullptr;

static float RetailLookSensitivity(float v, int n)
{
    const float below = ((float)n + 1.0f) * 0.2f;
    float knee = 0.85f;
    if (below > 1.0f && below * knee > 1.0f) knee = 1.0f / below;
    const float a = fabsf(v);
    float scale;
    if (a < knee) scale = below;
    else
    {
        float t = (a - knee) / (1.0f - knee);
        t = t < 0.0f ? 0.0f : t > 1.0f ? 1.0f : t;
        scale = below * (1.0f - t) + t;
    }
    const float r = scale * v;
    return r > 1.0f ? 1.0f : r < -1.0f ? -1.0f : r;
}
static float Ps2LookStick(uint8_t raw, uint8_t centre)
{
    if (centre < 96 || centre > 160) centre = 128;
    const float span = (raw >= centre) ? (255.0f - (float)centre) : (float)centre;
    float v = ((float)raw - (float)centre) / span;
    v = v > 1.0f ? 1.0f : v < -1.0f ? -1.0f : v;
    const float dz = 0.30f;
    const float a = fabsf(v);
    if (a <= dz) return 0.0f;
    const float w = (a - dz) / (1.0f - dz);
    return v > 0.0f ? fminf(w, 1.0f) : -fminf(w, 1.0f);
}
static void PlayerLookStick(uint8_t rx, uint8_t ry, uint8_t cx, uint8_t cy, int mode, float& lookX, float& lookY)
{
    if (mode < 0 || mode >= CTRL_MODE_COUNT) mode = CTRL_MODE_SOLDIER;
    if (g_lookOldRule) { lookX = -ReadAxisFrom(rx, cx); lookY = -ReadAxisFrom(ry, cy); return; }
    lookX = -RetailLookSensitivity(Ps2LookStick(rx, cx), g_optLookScaleX[mode]);
    lookY = -RetailLookSensitivity(Ps2LookStick(ry, cy), g_optLookScaleY[mode]);
    if (g_optFlipY[mode] != kRetailFlipY[mode]) lookY = -lookY;
}
static void UpdateLookBuildup(float lookX, float lookY, float dt)
{
    if (lookX * lookX + lookY * lookY >= 0.9f) g_lookBuildup = fminf(g_lookBuildup + dt, 1.0f);
    else g_lookBuildup = 0.0f;
}
static float PlayerYawOmega(float maxTurn, float maxPitch)
{
    if (g_lookOldRule) return maxTurn;
    return (maxTurn - maxPitch) * g_lookBuildup + maxPitch;
}

static bool g_gyroStarted = false;
static bool g_gyroLog = false;
static float g_gyroRigYawRate = 0.0f, g_gyroRigPitchRate = 0.0f;
static bool g_gyroZoomOldDbg = false;
static float GyroZoomGain(float zoom)
{
    if (g_gyroZoomOldDbg || !(zoom > 1.0f)) return 1.0f;
    return 1.0f / zoom;
}
static void GyroStart()
{
#ifndef SWBF2_HEADLESS
    if (g_gyroStarted) return;
    const int r = sceMotionStartSampling();
    g_gyroStarted = (r >= 0);
    checkpointf("AIMPS2 gyro: sceMotionStartSampling -> 0x%08x", (unsigned)r);
#endif
}
static void GyroLookDelta(float dt, bool zoomed, float zoom, float& dYaw, float& dPitch)
{
    dYaw = dPitch = 0.0f;
    if (g_optGyroMode == 0 || (g_optGyroMode == 1 && !zoomed)) return;
    const float zGain = GyroZoomGain(zoom);
    if (g_gyroRigYawRate != 0.0f || g_gyroRigPitchRate != 0.0f)
    {
        dYaw = g_gyroRigYawRate * zGain * dt;
        dPitch = g_gyroRigPitchRate * zGain * dt;
        return;
    }
#ifndef SWBF2_HEADLESS
    if (!g_gyroStarted) GyroStart();
    if (!g_gyroStarted) return;
    SceMotionSensorState st;
    memset(&st, 0, sizeof(st));
    if (sceMotionGetSensorState(&st, 1) < 0) return;
    float gy = st.gyro.y, gx = st.gyro.x;
    if (fabsf(gy) < 0.02f) gy = 0.0f;
    if (fabsf(gx) < 0.02f) gx = 0.0f;
    const float gain = (float)g_optGyroScale / 5.0f * zGain;
    dYaw = gy * gain * dt;
    dPitch = gx * gain * dt;
    if (g_gyroLog)
    {
        static float s_acc = 0.0f, s_yaw = 0.0f, s_pitch = 0.0f;
        s_acc += dt; s_yaw += gy * dt; s_pitch += gx * dt;
        if (s_acc >= 0.5f)
        {
            checkpointf("AIMPS2 gyro: raw x %+.3f y %+.3f z %+.3f rad/s | integrated yaw %+.3f pitch %+.3f rad",
                        st.gyro.x, st.gyro.y, st.gyro.z, s_yaw, s_pitch);
            s_acc = 0.0f;
        }
    }
#else
    (void)dt;
#endif
}

static std::string OptOnOff(bool b) { return b ? LocString("common.on", "On") : LocString("common.off", "Off"); }
static UiScreenState UiBuildOptionsTop(bool withDebug = false)
{
    UiScreenState o; o.id = UI_SCREEN_OPTIONS; o.title = LocString("ifs.main.options", "Options"); o.pausesGame = true;
    UiRow r;
    r = UiRow{}; r.label = "Controls";                                   r.action = UI_ACT_OPEN_OPT_CTRLMODES; o.rows.push_back(r);
    r = UiRow{}; r.label = LocString("ifs.GameOpt.title", "Game Options"); r.action = UI_ACT_OPEN_OPT_GAME;    o.rows.push_back(r);
    if (withDebug) { r = UiRow{}; r.label = "Debug Options"; r.action = UI_ACT_OPEN_DEBUG; o.rows.push_back(r); }
    r = UiRow{}; r.label = "Back";                                       r.action = UI_ACT_BACK;               o.rows.push_back(r);
    return o;
}
static UiScreenState UiBuildOptCtrlModes()
{
    static const char* const kKey[CTRL_MODE_COUNT] = { "ifs.Controls.Soldier.title", "ifs.Controls.Vehicle.title",
        "ifs.Controls.Flyer.title", "ifs.Controls.Jedi.title", "ifs.Controls.Turret.title" };
    UiScreenState o; o.id = UI_SCREEN_OPTIONS; o.title = LocString("ifs.controls.controlmodes", "Control Modes"); o.pausesGame = true;
    for (int m = 0; m < CTRL_MODE_COUNT; ++m)
    { UiRow r; r.label = LocString(kKey[m], kCtrlModeName[m]); r.action = UI_ACT_OPEN_OPT_CTRL; o.rows.push_back(r); }
    UiRow r; r.label = "Back"; r.action = UI_ACT_BACK; o.rows.push_back(r);
    return o;
}
static UiScreenState UiBuildOptCtrl(int m)
{
    UiScreenState o; o.id = UI_SCREEN_OPTIONS; o.title = std::string(kCtrlModeName[m]) + " Controls"; o.pausesGame = true;
    o.prompt = "Left / Right to change. Sensitivity 4 is the console default.";
    UiRow r;
    r = UiRow{}; r.label = "Look Sensitivity X"; r.detail = std::to_string(g_optLookScaleX[m]); r.action = UI_ACT_OPT_LOOKX; r.adjust = true; o.rows.push_back(r);
    r = UiRow{}; r.label = "Look Sensitivity Y"; r.detail = std::to_string(g_optLookScaleY[m]); r.action = UI_ACT_OPT_LOOKY; r.adjust = true; o.rows.push_back(r);
    r = UiRow{}; r.label = "Invert Y Axis";      r.detail = OptOnOff(g_optFlipY[m]);           r.action = UI_ACT_OPT_FLIPY; r.adjust = true; o.rows.push_back(r);
    if (m == CTRL_MODE_SOLDIER || m == CTRL_MODE_JEDI)
    {
        r = UiRow{}; r.label = "Gyro Aim";       r.detail = kGyroModeName[g_optGyroMode];      r.action = UI_ACT_OPT_GYROMODE; r.adjust = true; o.rows.push_back(r);
        r = UiRow{}; r.label = "Gyro Sensitivity"; r.detail = std::to_string(g_optGyroScale);  r.action = UI_ACT_OPT_GYROSCALE; r.adjust = true; o.rows.push_back(r);
    }
    r = UiRow{}; r.label = "Reset to Defaults"; r.action = UI_ACT_OPT_CTRL_RESET; o.rows.push_back(r);
    r = UiRow{}; r.label = "Back";              r.action = UI_ACT_BACK;           o.rows.push_back(r);
    return o;
}
static UiScreenState UiBuildOptGame()
{
    UiScreenState o; o.id = UI_SCREEN_OPTIONS; o.title = LocString("ifs.GameOpt.title", "Game Options"); o.pausesGame = true;
    UiRow r;
    r = UiRow{}; r.label = "Auto Aim";        r.detail = OptOnOff(g_optAutoAim);        r.action = UI_ACT_OPT_AUTOAIM;   r.adjust = true; o.rows.push_back(r);
    r = UiRow{}; r.label = "Aim Assist";      r.detail = OptOnOff(g_optAimAssist);      r.action = UI_ACT_OPT_AIMASSIST; r.adjust = true; o.rows.push_back(r);
    r = UiRow{}; r.label = "Sticky Reticule"; r.detail = OptOnOff(g_optStickyReticule); r.action = UI_ACT_OPT_STICKY;    r.adjust = true; o.rows.push_back(r);
    r = UiRow{}; r.label = "Back";            r.action = UI_ACT_BACK;                   o.rows.push_back(r);
    return o;
}
static void UiRefreshOptions(const UiScreenState& fresh)
{
    UiScreenState* t = UiTop();
    if (t == nullptr || t->id != UI_SCREEN_OPTIONS) return;
    const int c = t->cursor;
    t->rows = fresh.rows;
    t->cursor = (c >= 0 && c < (int)t->rows.size()) ? c : 0;
}
static float assistFrictionY = 1.0f;
static bool g_aimRangeOldDbg = getenv("SWBF2_RNGOLD") != nullptr;
static float ReticuleScreenYOffset()
{
    const float fovY = CurrentThirdPersonFovDeg() * 3.14159265f / 180.0f;
    const float zf = (g_camZoomFactor > 0.01f) ? g_camZoomFactor : 1.0f;
    const float halfTan = tanf(fovY * 0.5f) / zf;
    const float ndcY = tanf(g_camTiltDeg * 3.14159265f / 180.0f) / halfTan;
    return -0.5f * ndcY;
}

static float HudW43() { return (4.0f / 3.0f) / ((float)SCREEN_W / (float)SCREEN_H); }
static bool g_barFlashOldDbg = false;
static bool g_shieldBarOld = false;
static void DrawTargetHealthBar(float frac, float r, float g, float b, const std::string& name, long key, float dt, bool shieldLabel = false)
{
    static long s_key = -1; static float s_shown = 1.0f, s_flashFrom = 1.0f, s_flashT = 0.0f;
    frac = fmaxf(0.0f, fminf(1.0f, frac));
    if (key != s_key) { s_key = key; s_shown = frac; s_flashFrom = frac; s_flashT = 0.0f; }
    if (frac < s_shown - 1e-4f) { s_flashFrom = g_barFlashOldDbg ? fmaxf(s_flashFrom, s_shown) : s_shown; s_flashT = 1.0f; }
    s_shown = frac;
    if (s_flashT > 0.0f) { s_flashT -= dt; if (s_flashT <= 0.0f) s_flashFrom = frac; }
    const float kTargetBig = 1.3f;
    const float k = HudW43() * kTargetBig, gy = 0.059272f, sx = 0.263237f, sy = 0.23f * kTargetBig, ga = 0.8f;
    const float tr = 192.0f / 255.0f, tg = 224.0f / 255.0f, tb = 224.0f / 255.0f;
    const float bw = 1.18923f * 0.924622f * sx * k, bh = 0.181946f * 0.498552f * sy;
    const float bcy = gy + 0.253896f * 0.23f;
    DrawHudBar(g_hudBarTexId, 0.5f - bw * 0.5f, bcy - bh * 0.5f, bw, bh, 1.0f,
               39.0f / 255.0f * tr, 40.0f / 255.0f * tg, 46.0f / 255.0f * tb, ga, 0.0f, 0.5f, 1.0f, 1.0f);
    const float fw = 1.18923f * 0.890714f * sx * k, fh = 0.181946f * 0.222995f * sy, fy = bcy - (0.253896f - 0.227078f) * sy;
    const float fx = 0.5f - fw * 0.5f;
    if (s_flashT > 0.0f && s_flashFrom > frac)
        DrawHudBar(g_hudBarTexId, fx + fw * frac, fy, fw * (s_flashFrom - frac), fh, 1.0f, tr, tg, tb, ga * s_flashT, 0.0f, 0.5f, 1.0f, 1.0f);
    DrawHudBar(g_hudBarTexId, fx, fy, fw, fh, frac, r * tr, g * tg, b * tb, ga, 0.0f, 0.5f, 1.0f, 1.0f);
    if (!name.empty())
    {
        std::string up = name; for (char& c : up) c = (char)toupper((unsigned char)c);
        const float sc = 0.5f;
        const float track = floorf(0.0135f * SCREEN_H * 0.35f + 0.5f);
        auto glyphW = [&](char ch) { const char b2[2] = { ch, 0 }; return RealTextWidth(g_uiFont, b2, sc); };
        float tw = 0.0f; for (char ch : up) tw += glyphW(ch) + track; tw -= track;
        const float tx = floorf(0.5f * SCREEN_W - tw * 0.5f);
        const float base = floorf(bcy * SCREEN_H - bh * SCREEN_H * 0.5f - 0.012f * SCREEN_H);
        for (int pass = 0; pass < 2; ++pass)
        {
            float x = tx;
            for (char ch : up)
            {
                const char b2[2] = { ch, 0 };
                if (pass == 0) DrawHudText(b2, x + 1.0f, base + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.6f);
                else           DrawHudText(b2, x, base, sc, 0.92f, 0.92f, 0.92f, 0.8f);
                x += glyphW(ch) + track;
            }
        }
    }
    if (shieldLabel && !g_shieldBarOld)
    {
        const std::string lab = LocString("entity.com.shield", "Shield");
        const float sc = 0.45f;
        const float tw = RealTextWidth(g_uiFont, lab.c_str(), sc);
        const float tx = floorf(0.5f * SCREEN_W - tw * 0.5f);
        const float ty = floorf((bcy + bh * 0.5f) * SCREEN_H + 0.004f * SCREEN_H);
        DrawHudText(lab.c_str(), tx + 1.0f, ty + 1.0f, sc, 0.0f, 0.0f, 0.0f, 0.5f);
        DrawHudText(lab.c_str(), tx, ty, sc, 40.0f / 255.0f, 1.0f, 1.0f, 0.6f);
    }
}

static void DrawHeatRing(float heat, bool overheated)
{
    const int N = 30;
    const int lit = (int)ceilf(fmaxf(0.0f, fminf(1.0f, heat)) * (float)N);
    if (lit <= 0) return;
    const float RETICULE_POS_X = 0.500000f, RETICULE_POS_Y = 0.500000f;
    const float cx = RETICULE_POS_X * SCREEN_W;
    const float cy = (RETICULE_POS_Y + ReticuleScreenYOffset()) * SCREEN_H;
    const float radius = 0.120721f * SCREEN_H * 0.5f;
    const float segH = 0.012504f * SCREEN_H;
    const float pitchDeg = 300.0f / (float)N;
    const float maxHalfWidth = radius * tanf(pitchDeg * 0.5f * 0.65f * 0.01745329f);
    const float segW = fminf(0.016252f * (SCREEN_H * 4.0f / 3.0f), maxHalfWidth * 2.0f);
    const float heatClamped = fmaxf(0.0f, fminf(1.0f, heat));
    float cr = 239.0f / 255.0f, cg, cb = 41.0f / 255.0f;
    if (heatClamped <= 0.5f) { const float t = heatClamped / 0.5f; cg = (255.0f + (174.0f - 255.0f) * t) / 255.0f; }
    else                     { const float t = (heatClamped - 0.5f) / 0.5f; cg = (174.0f + (106.0f - 174.0f) * t) / 255.0f; }
    std::vector<float> v; v.reserve((size_t)lit * 12);
    for (int i = 0; i < lit; ++i)
    {
        const float deg = -150.0f + 300.0f * ((float)i + 0.5f) / (float)N;
        const float a = deg * 0.01745329f;
        const float px = cx + sinf(a) * radius, py = cy - cosf(a) * radius;
        const float tx = cosf(a), ty = sinf(a);
        const float nx = sinf(a), ny = -cosf(a);
        const float hw = segW * 0.5f, hh = segH * 0.5f;
        const float q[8] = { px - tx * hw - nx * hh, py - ty * hw - ny * hh,  px + tx * hw - nx * hh, py + ty * hw - ny * hh,
                             px + tx * hw + nx * hh, py + ty * hw + ny * hh,  px - tx * hw + nx * hh, py - ty * hw + ny * hh };
        const float t[12] = { q[0],q[1], q[2],q[3], q[4],q[5],  q[0],q[1], q[4],q[5], q[6],q[7] };
        v.insert(v.end(), t, t + 12);
    }
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glDisable(GL_TEXTURE_2D);
    glColor4f(cr, cg, cb, 0.6f * 0.75f);
    (void)overheated;
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, v.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(v.size() / 2));
    ApplyPass(PASS_WORLD_BASELINE);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

static void DrawClipRing(float fraction, float alphaMul)
{
    const int N = 30;
    const float segs = fmaxf(0.0f, fminf(1.0f, fraction)) * (float)N;
    const int full = (int)floorf(segs + 0.001f);
    const float partA = (full < N) ? fmaxf(0.0f, segs - (float)full) : 0.0f;
    const int lit = full + (partA > 0.02f ? 1 : 0);
    if (lit <= 0 || alphaMul <= 0.0f) return;
    const float kClipRingOut = 1.16f, kClipTickLen = 0.75f;
    const float tickIn = (kClipTickLen - 0.56f) * 0.5f * 0.014606f * SCREEN_H;
    static GLuint s_tex = 0; static bool s_tried = false;
    if (!s_tried) { s_tried = true; s_tex = LvlTex("hud_clipbar_segment"); }
    const float vw = SCREEN_H * 4.0f / 3.0f;
    const float cx = (0.5f - 0.000581f) * SCREEN_W;
    const float cy = (0.5f - 0.001564f + ReticuleScreenYOffset()) * SCREEN_H;
    const float rx = 0.087831f * vw * 0.5f * kClipRingOut - tickIn, ry = 0.111404f * SCREEN_H * 0.5f * kClipRingOut - tickIn;
    const float hw = 0.003122f * vw * 0.5f, hh = 0.014606f * SCREEN_H * 0.5f * kClipTickLen;
    std::vector<float> v, uv; v.reserve((size_t)lit * 12); uv.reserve((size_t)lit * 12);
    for (int i = 0; i < lit; ++i)
    {
        const float deg = -135.296936f + (144.795883f + 135.296936f) * ((float)i + 0.5f) / (float)N;
        const float a = deg * 0.01745329f;
        const float px = cx + sinf(a) * rx, py = cy - cosf(a) * ry;
        const float tx = cosf(a), ty = sinf(a);
        const float nx = sinf(a), ny = -cosf(a);
        const float q[8] = { px - tx * hw + nx * hh, py - ty * hw + ny * hh,  px + tx * hw + nx * hh, py + ty * hw + ny * hh,
                             px + tx * hw - nx * hh, py + ty * hw - ny * hh,  px - tx * hw - nx * hh, py - ty * hw - ny * hh };
        const float t[12] = { q[0],q[1], q[2],q[3], q[4],q[5],  q[0],q[1], q[4],q[5], q[6],q[7] };
        const float u[12] = { 0,0, 1,0, 1,1,  0,0, 1,1, 0,1 };
        v.insert(v.end(), t, t + 12); uv.insert(uv.end(), u, u + 12);
    }
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    if (s_tex != 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, s_tex); } else glDisable(GL_TEXTURE_2D);
    std::vector<float> vs(v);
    for (size_t q = 0; q < vs.size(); q += 2) { vs[q] += 1.0f; vs[q + 1] += 1.0f; }
    glEnableClientState(GL_VERTEX_ARRAY);
    if (s_tex != 0) { glEnableClientState(GL_TEXTURE_COORD_ARRAY); glTexCoordPointer(2, GL_FLOAT, 0, uv.data()); }
    const GLsizei nFull = (GLsizei)full * 6, nAll = (GLsizei)(v.size() / 2);
    for (int pass = 0; pass < 2; ++pass)
    {
        const float* src = pass == 0 ? vs.data() : v.data();
        const float c = pass == 0 ? 0.0f : 1.0f;
        glVertexPointer(2, GL_FLOAT, 0, src);
        if (nFull > 0)
        {
            glColor4f(c * 160.0f / 255.0f, c * 160.0f / 255.0f, c * 224.0f / 255.0f, 0.75f * alphaMul);
            glDrawArrays(GL_TRIANGLES, 0, nFull);
        }
        if (nAll > nFull)
        {
            glColor4f(c * 160.0f / 255.0f, c * 160.0f / 255.0f, c * 224.0f / 255.0f, 0.75f * alphaMul * partA);
            glDrawArrays(GL_TRIANGLES, nFull, nAll - nFull);
        }
    }
    if (s_tex != 0) glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

static void DrawReticulePiece(const ReticulePiece& piece, float pieceScale,
    float r, float g, float b, float alpha, float atX = -1.0f, float atY = -1.0f)
{
    if (!piece.valid || alpha <= 0.0f) return;

    const float RETICULE_POS_X = 0.500000f;
    const float RETICULE_POS_Y = 0.500000f;
    const float RETICULE_GROUP_SCALE = 0.800000f;
    const float RETICULE_PIXELS_PER_UNIT = 150.0f;

    const float cx = (atX >= 0.0f) ? atX : RETICULE_POS_X * SCREEN_W;
    const float cy = (atY >= 0.0f) ? atY : (RETICULE_POS_Y + ReticuleScreenYOffset()) * SCREEN_H;
    const float sc = ((atX >= 0.0f) ? 1.0f : RETICULE_GROUP_SCALE) * pieceScale * RETICULE_PIXELS_PER_UNIT;

    std::vector<float> screen;
    screen.reserve(piece.tris2D.size());
    for (size_t i = 0; i + 1 < piece.tris2D.size(); i += 2)
    {
        screen.push_back(cx + piece.tris2D[i] * sc);
        screen.push_back(cy - piece.tris2D[i + 1] * sc);
    }

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    ApplyPass(PASS_HUD_2D);

    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_COLOR_ARRAY);

    glColor4f(r, g, b, alpha);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, screen.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(screen.size() / 2));

    ApplyPass(PASS_WORLD_BASELINE);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

static void ResolveHudAssets()
{
    if (!FileExists(INGAME_LVL_PATH.c_str())) return;
    List<String> subLvls;
    subLvls.Add(String("hud_jetpack_and_energybar_fill"));
    subLvls.Add(String("hud_main_reticule"));
    subLvls.Add(String("hud_main_reticule_bullseye"));
    subLvls.Add(String("hud_main_reticule_outline"));
    subLvls.Add(String("hud_main_reticule_hit"));
    subLvls.Add(String("hud_main_reticule_criticalhit"));
    Level* lvl = nullptr;
    try { lvl = TimedLevelFromFile(INGAME_LVL_PATH.c_str(), &subLvls); }
    catch (const std::exception& e)
    {
        logf("ResolveHudAssets: Level::FromFile threw: %s - HUD bars will draw untextured\n", e.what());
        return;
    }
    if (lvl == nullptr)
    {
        logf("ResolveHudAssets: Level::FromFile returned null - HUD bars will draw untextured\n");
        return;
    }
    const Texture* tex = lvl->GetTexture(String("hud_jetpack_and_energybar_fill"));
    if (tex != nullptr)
    {
        const uint8_t* px = nullptr;
        uint16_t w = 0, h = 0;
        tex->GetImageData(ETextureFormat::R8_G8_B8_A8, 0, w, h, px);
        if (px != nullptr && w > 0 && h > 0)
        {
            size_t bytes = (size_t)w * h * 4;
            uint8_t* owned = new uint8_t[bytes];
            memcpy(owned, px, bytes);
            g_hudBarPixels = owned;
            g_hudBarW = w;
            g_hudBarH = h;
            logf("ResolveHudAssets: real HUD bar texture \"hud_jetpack_and_energybar_fill\" %ux%u loaded\n",
                (unsigned)w, (unsigned)h);
        }
    }
    else
    {
        logf("ResolveHudAssets: real HUD bar texture not found - HUD bars will draw untextured\n");
    }

    for (const char* n : { "hud_flag_icon", "hud_flag_timer",
                          "hud_map_northpointer", "troop_icon", "map_mask",
                           "com_sfx_laser_red", "com_sfx_laser_blue",
                           "hud_target_onscreen",
                           "hud_target_hint_onscreen", "hud_target_pointer_solid",
                           "player_icon",
                           "player_shadow",
                           "weapon_scope",
                           "hud_herobar_saberglow", "hud_herobar_saberhilt",
                           "tauntaun_kaadu_icon", "turret_icon", "combatspeeder_icon",
                           "hud_objective_icon", "hud_objective_icon_circle",
                           "imp_icon", "rep_icon", "cis_icon", "all_icon",
                           "rep_icon_ass", "cis_icon_ass", "imp_icon_ass", "all_icon_ass",
                           "rep_icon_ass_shield", "cis_icon_ass_shield", "imp_icon_ass_shield", "all_icon_ass_shield",
                           "spa_icon_critsys",
                           "flag_icon", "flag_carried", "flag_team_carried", "flag_dropped",
                           "hud_target_flag_onscreen" })
        GrabLvlTexture(lvl, n);
    LoadReticulePiece(lvl, "hud_main_reticule", g_reticuleShape);
    LoadReticulePiece(lvl, "hud_main_reticule_bullseye", g_reticuleBullseye);
    LoadReticulePiece(lvl, "hud_main_reticule_outline", g_reticuleOutline);
    LoadReticulePiece(lvl, "hud_main_reticule_hit", g_reticuleHit);
    LoadReticulePiece(lvl, "hud_main_reticule_criticalhit", g_reticuleCriticalHit);
    LoadReticulePiece(lvl, "hud_main_reticule_rocketlockon_active", g_reticuleRocketLock);
    LoadEffectDefs(lvl, "ingame.lvl", nullptr);
    LoadConsoleEffects();
    GrabLvlTexture(lvl, "fx_godray");

    ReleaseLevel(lvl);

    Level* common = nullptr;
    try { common = Level::FromFile(String(CookedLevelPath((std::string(GAME_DATA_ROOT) + "common.lvl").c_str()).c_str())); } catch (...) { common = nullptr; }
    if (common != nullptr)
    {
        for (const char* n : { "hud_icon_flash", "points", "stats_kills",
                               "bf2_buttons_topleft", "bf2_buttons_topright", "bf2_buttons_upleft",
                               "bf2_buttons_upright", "bf2_buttons_midleft", "bf2_buttons_midright", "bf2_buttons_botleft",
                               "bf2_buttons_botright", "bf2_buttons_items_center", "bf2_buttons_title_center", "border_3_pieces",
                               "_localize_english_ig_victory_defeat" })
            GrabLvlTexture(common, n);
        Level::Destroy(common);
    }
    logf("MILESTONE 454: %u game textures copied from ingame.lvl/common.lvl\n", (unsigned)g_lvlTexPixels.size());
}

static void ResolveWeaponProperties()
{
    const std::string t1 = Team1PrimaryClass();
    const std::string pre = t1.substr(0, t1.find('_'));
    const std::string sidePath = std::string(GAME_DATA_ROOT) + "side/" + pre + ".lvl";
    const std::string rifle = pre + "_weap_inf_rifle", rifleOrd = rifle + "_ord";
    if (!FileExists(sidePath.c_str())) return;
    List<String> subLvls;
    subLvls.Add(String(t1.c_str()));
    Level* lvl = nullptr;
    try { lvl = TimedLevelFromFile(sidePath.c_str(), &subLvls); }
    catch (const std::exception& e)
    {
        logf("ResolveWeaponProperties: Level::FromFile threw: %s - using real fallback values\n", e.what());
        return;
    }
    if (lvl == nullptr)
    {
        logf("ResolveWeaponProperties: Level::FromFile returned null - using real fallback values\n");
        return;
    }
    const EntityClass* wc = lvl->GetEntityClass(String(rifle.c_str()));
    if (wc != nullptr)
    {
        String v;
        if (wc->GetProperty(String("RoundsPerClip"), v)) g_baseWeaponDefaults.roundsPerClip = (float)atof(v.Buffer());
        if (wc->GetProperty(String("ReloadTime"), v)) g_baseWeaponDefaults.reloadTime = (float)atof(v.Buffer());
        if (wc->GetProperty(String("ShotDelay"), v)) g_baseWeaponDefaults.shotDelay = (float)atof(v.Buffer());
        if (wc->GetProperty(String("MaxRange"), v)) g_baseWeaponDefaults.maxRange = (float)atof(v.Buffer());
        if (wc->GetProperty(String("YawSpread"), v)) g_baseWeaponDefaults.yawSpread = (float)atof(v.Buffer());
        if (wc->GetProperty(String("PitchSpread"), v)) g_baseWeaponDefaults.pitchSpread = (float)atof(v.Buffer());
        if (wc->GetProperty(String("SpreadPerShot"), v)) g_weaponSpreadPerShot = (float)atof(v.Buffer());
        if (wc->GetProperty(String("SpreadRecoverRate"), v)) g_weaponSpreadRecoverRate = (float)atof(v.Buffer());
        if (wc->GetProperty(String("SpreadThreshold"), v)) g_weaponSpreadThreshold = (float)atof(v.Buffer());
        if (wc->GetProperty(String("SpreadLimit"), v)) g_weaponSpreadLimit = (float)atof(v.Buffer());
    }
    else
    {
        logf("ResolveWeaponProperties: rep_weap_inf_rifle EntityClass not found - using real fallback values\n");
    }
    const EntityClass* oc = lvl->GetEntityClass(String(rifleOrd.c_str()));
    if (oc != nullptr)
    {
        String v;
        if (oc->GetProperty(String("MaxDamage"), v)) g_baseWeaponDefaults.maxDamage = (float)atof(v.Buffer());
        if (oc->GetProperty(String("DamageFinalDamage"), v)) g_baseWeaponDefaults.finalDamage = (float)atof(v.Buffer());
    }
    else
    {
        logf("ResolveWeaponProperties: rep_weap_inf_rifle_ord EntityClass not found - using real fallback values\n");
    }
    logf("ResolveWeaponProperties: real RoundsPerClip=%.0f ReloadTime=%.2f ShotDelay=%.2f MaxRange=%.1f MaxDamage=%.1f FinalDamage=%.1f\n",
        PlayerWeapon().roundsPerClip, PlayerWeapon().reloadTime, PlayerWeapon().shotDelay, PlayerWeapon().maxRange, PlayerWeapon().maxDamage, PlayerWeapon().finalDamage);
    ReleaseLevel(lvl);
}

static CommandPostState MakeCommandPostState(const CommandPostInfo& cp)
{
    CommandPostState st;
    st.name = cp.name;
    st.position = cp.position;
    st.hasCaptureRegion = cp.hasCaptureRegion;
    st.captureRegionPos = cp.captureRegionPos;
    st.captureRegionRot = cp.captureRegionRot;
    st.captureRegionSize = cp.captureRegionSize;
    st.captureRegionType = cp.captureRegionType;
    st.spawnPath = cp.spawnPath;
    st.allyPath = cp.allyPath;
    st.allyCount = cp.allyCount;
    st.hudIndex = cp.hudIndex;
    st.team = cp.team;
    st.valueAtk = cp.valueAtk; st.valueDef = cp.valueDef;
    st.strategicBan = cp.strategicBan;
    st.captureTime = cp.captureTime; st.neutralizeTime = cp.neutralizeTime;
    st.mapIcon = cp.mapIcon; st.holo = cp.holo;
    return st;
}
static void InitCommandPostStates(const std::vector<CommandPostInfo>& commandPosts)
{
    g_commandPosts.clear();
    g_commandPosts.reserve(commandPosts.size());
    for (const CommandPostInfo& cp : commandPosts)
    {
        CommandPostState st = MakeCommandPostState(cp);
        {
            auto pit = g_instanceProps.find(LowerStr(cp.name));
            if (pit != g_instanceProps.end())
                for (const auto& kv : pit->second)
                    if (strcasecmp(kv.first.c_str(), "Team") == 0)
                    {
                        const int pending = atoi(kv.second.value.c_str());
                        if (pending != st.team)
                            logf("CAMP4PEND post \"%s\": SetProperty Team %d applied when the post was created (authored %d)\n",
                                 cp.name.c_str(), pending, st.team);
                        st.team = pending;
                    }
        }
        g_commandPosts.push_back(st);
    }
    logf("InitCommandPostStates: %u real command post(s) ready for capture simulation\n", (unsigned)g_commandPosts.size());
    if (!g_boundaryShapes.empty())
    {
        unsigned out = 0;
        for (const CommandPostState& cp : g_commandPosts)
            if (IsOutsideBattlefield(cp.position.m_X, cp.position.m_Z)) ++out;
        logf("BOUNDS: %u/%u command post(s) outside the boundary%s\n",
            out, (unsigned)g_commandPosts.size(), out != 0 ? " - CHECK the winding" : " (openbf D2 agrees)");
    }
}
bool RespawnKilledObject(const std::string& name)
{
    std::string l = name; for (char& c : l) c = (char)tolower((unsigned char)c);
    if (g_killedObjectNames.count(l) == 0) return false;
    g_killedObjectNames.erase(l);
    unsigned models = 0;
    int postIndex = -1;
    {
        auto pit0 = g_scriptKilledPosts.find(l);
        if (pit0 != g_scriptKilledPosts.end()) postIndex = (int)g_commandPosts.size();
    }
    if (g_placedForScripts != nullptr)
        for (auto it = g_killedPlacedModel.begin(); it != g_killedPlacedModel.end(); )
        {
            if (it->first < g_placedForScripts->size() && strcasecmp((*g_placedForScripts)[it->first].instName.c_str(), name.c_str()) == 0)
            {
                const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts)[it->first].modelIndex = it->second;
                if (postIndex >= 0) const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts)[it->first].cpIndex = postIndex;
                g_rscWorld.SetObjectCollision((int32_t)it->first, true);
                ++models; it = g_killedPlacedModel.erase(it);
            }
            else ++it;
        }
    bool post = false;
    auto pit = g_scriptKilledPosts.find(l);
    if (pit != g_scriptKilledPosts.end())
    {
        g_commandPosts.push_back(MakeCommandPostState(pit->second));
        g_scriptKilledPosts.erase(pit);
        post = true;
    }
    checkpointf("CPRESPAWN RespawnObject(\"%s\"): %s, %u placed model(s) back", name.c_str(), post ? "command post back (team as authored)" : "no post", models);
    return post || models > 0;
}

static bool CpTimerOldToken()
{
    static int s = -1;
    if (s < 0) s = AutotestHas("cptimerold") ? 1 : 0;
    return s == 1;
}

static void UpdateCommandPost(CommandPostState& cp, const std::vector<PlacedInstance>& placed, float deltaSec)
{
    if (!cp.hasCaptureRegion)
    {
        cp.captureCount = 0;
        cp.captureTeam = 0;
        cp.captureDisputed = false;
        return;
    }

    static const int MAX_TEAMS = 16;
    int teamCounts[MAX_TEAMS] = {};
    for (const PlacedInstance& pi : placed)
    {
        if (pi.team < 0 || pi.team >= MAX_TEAMS) continue;
        if (pi.isVehicle || pi.inVehicle) continue;
        if (pi.corpse) continue;
        if (!IsCapturingTeam(pi.team)) continue;
        if (!(cp.aiCanCaptureMask & (1u << (pi.team & 31))) && CampIsAIUnitPlaced((size_t)(&pi - placed.data()))) continue;
        if (!PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, pi.position)) continue;
        teamCounts[pi.team]++;
    }
    int majorityTeam = 0;
    for (int t = 1; t < MAX_TEAMS; ++t)
    {
        if (teamCounts[t] > teamCounts[majorityTeam]) majorityTeam = t;
    }
    bool disputed = false;
    if (majorityTeam > 0)
    {
        for (int t = 1; t < MAX_TEAMS; ++t)
        {
            if (t == majorityTeam || teamCounts[t] == 0) continue;
            if (!IsFriend(t, majorityTeam)) { disputed = true; break; }
        }
    }
    cp.captureTeam = majorityTeam;
    cp.captureDisputed = disputed;
    cp.captureCount = teamCounts[majorityTeam];

    if (AutotestHas("cpcount"))
    {
        static int s_cpCountFrame = 0;
        ++s_cpCountFrame;
        if (s_cpCountFrame % 15 == 0)
            checkpointf("CPCOUNT %s team %d ct %d cnt %d disp %d timer %.2f counts %d/%d/%d/%d",
                        cp.name.c_str(), cp.team, cp.captureTeam, cp.captureCount, (int)cp.captureDisputed,
                        cp.captureTimer, teamCounts[1], teamCounts[2], teamCounts[3], teamCounts[4]);
    }

    int oldTeam = cp.team;
    if (cp.captureCount > 0)
    {
        if (!cp.captureDisputed)
        {
            float captureMultiplier = sqrtf((float)cp.captureCount);
            if (cp.team == 0)
            {
                cp.captureTimer += deltaSec * captureMultiplier;
                if (cp.captureTimer >= (cp.captureTime >= 0.0f ? cp.captureTime : g_commandPostCaptureTime))
                {
                    cp.team = cp.captureTeam;
                    cp.captureTimer = 0.0f;
                    checkpointf("CPFLIP %s captured by team %d", cp.name.c_str(), cp.team);
                }
                cp.captureToNeutral = false;
            }
            else if (cp.captureTeam != cp.team)
            {
                cp.captureTimer += deltaSec * captureMultiplier;
                if (cp.captureTimer >= (cp.neutralizeTime >= 0.0f ? cp.neutralizeTime : g_commandPostNeutralizeTime))
                {
                    checkpointf("CPFLIP %s neutralized (was team %d)", cp.name.c_str(), cp.team);
                    cp.team = 0;
                    cp.captureTimer = 0.0f;
                }
                cp.captureToNeutral = true;
            }
            else if (!CpTimerOldToken())
            {
                cp.captureTimer = 0.0f;
                cp.captureToNeutral = false;
            }
            else
            {
                cp.captureTimer += deltaSec * captureMultiplier;
            }
        }
    }
    else
    {
        cp.captureTimer = fmaxf(cp.captureTimer - deltaSec * 0.1f, 0.0f);
    }

    if (cp.team != oldTeam && oldTeam > 0)
        g_cpLostEvents.push_back({ (int)(&cp - g_commandPosts.data()), oldTeam });
    if (cp.team != oldTeam && g_playerTeamForScripts >= 1 && (cp.team == g_playerTeamForScripts || oldTeam == g_playerTeamForScripts))
    {
        if (!g_commandPostVoEnabled)
        {
            checkpointf("CAMP4 announcer: \"%s\" %s -> officer VO off (ScriptCB_EnableCommandPostVO(0))",
                        cp.name.c_str(), cp.team == g_playerTeamForScripts ? "taken" : "lost");
        }
        else
        {
        std::string side;
        for (const BleedingVoReg& r : g_bleedingVoRegs)
            if (r.listenTeam == g_playerTeamForScripts && r.cue.size() > 4 && r.cue[3] == '_') { side = r.cue.substr(0, 3); break; }
        if (!side.empty())
        {
            const bool ours = cp.team == g_playerTeamForScripts;
            RequestVoiceOver(side + (ours ? "_off_com_report_captured_commandpost" : "_off_com_report_lost_commandpost"));
            checkpointf("M493 announcer: \"%s\" %s -> %s_off_com_report_%s_commandpost", cp.name.c_str(), ours ? "taken" : "lost", side.c_str(), ours ? "captured" : "lost");
        }
        }
    }
    if (cp.team != oldTeam)
    {
        logf("CommandPost \"%s\": real capture state change - team %d -> %d (captureTeam=%d count=%d)\n",
            cp.name.c_str(), oldTeam, cp.team, cp.captureTeam, cp.captureCount);
        checkpoint(("checkpoint: MILESTONE 38 - CommandPost \"" + cp.name + "\" captured: team "
            + std::to_string(oldTeam) + " -> " + std::to_string(cp.team)).c_str());

        if (cp.team == 0) FireCommandPostEvent(g_onFinishNeutralizeRefs, cp.name.c_str());
        else              FireCommandPostEvent(g_onFinishCaptureRefs, cp.name.c_str());
        if (cp.team > 0) g_cpCapturedEvents.push_back((int)(&cp - g_commandPosts.data()));
    }
}

