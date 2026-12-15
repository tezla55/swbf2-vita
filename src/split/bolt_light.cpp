#include "port_state.h"
#include "collision_zero.h"
#include "engine_sound.h"
#include "chatter.h"
#include "bolt_light.h"

int CollectTracerLights(float out[][8], int maxN)
{
    int n = 0;
    for (const std::array<float, 8>& L : g_boltImpactLights)
    {
        if (n >= maxN) break;
        float* o = out[n++];
        for (int k = 0; k < 8; ++k) o[k] = L[k];
    }
    g_boltImpactLights.clear();
    for (const ActiveTracer& tr : g_activeTracers)
    {
        if (n >= maxN) break;
        if (tr.isRocket || tr.lightR <= 0.0f) continue;
        const float front = tr.vel * tr.elapsed;
        if (front >= tr.totalDist) continue;
        float p[3];
        const float mid = 0.5f * (front + fmaxf(0.0f, tr.vel * tr.prevElapsed));
        p[0] = tr.origin.m_X + tr.dir.m_X * mid; p[1] = tr.origin.m_Y + tr.dir.m_Y * mid; p[2] = tr.origin.m_Z + tr.dir.m_Z * mid;
        const float t = tr.fadeLight ? fminf(1.0f, tr.elapsed / fmaxf(0.01f, tr.life)) : 0.0f;
        float* o = out[n++];
        o[0] = p[0]; o[1] = p[1]; o[2] = p[2];
        o[3] = tr.lightR;
        for (int k = 0; k < 3; ++k) o[4 + k] = tr.light[k] + (tr.endLight[k] - tr.light[k]) * t;
        const float al = tr.lightA + (tr.endLightA - tr.lightA) * t;
        o[7] = al > 0.0f ? 1.0f / al : 1.0f;
    }
    return n;
}

void UpdateBoltHums()
{
    static const int SLOTS = 3, OWNER0 = -3000;
    static uint32_t slotSerial[SLOTS] = { 0, 0, 0 };
    static int slotClip[SLOTS] = { -1, -1, -1 };
    struct Cand { uint32_t serial; int clip; float gain, pitch, d; };
    Cand c[MAX_ACTIVE_TRACERS]; int nc = 0;
    if (g_listenerValid && !UiPausesGame())
        for (const ActiveTracer& tr : g_activeTracers)
        {
            if (tr.hum <= 0 || tr.isRocket || tr.playerAnchor || nc >= (int)MAX_ACTIVE_TRACERS) continue;
            const float ox = g_listenerPos.m_X - tr.origin.m_X, oy = g_listenerPos.m_Y - tr.origin.m_Y, oz = g_listenerPos.m_Z - tr.origin.m_Z;
            if (ox * ox + oy * oy + oz * oz < 9.0f) continue;
            const float front = tr.vel * tr.elapsed;
            if (front >= tr.totalDist) continue;
            const float px = ox - tr.dir.m_X * front, py = oy - tr.dir.m_Y * front, pz = oz - tr.dir.m_Z * front;
            float d = sqrtf(px * px + py * py + pz * pz);
            if (g_playerBlastPosValid)
            {
                const float qx = g_playerBlastPos.m_X - tr.origin.m_X, qy = g_playerBlastPos.m_Y + 1.2f - tr.origin.m_Y, qz = g_playerBlastPos.m_Z - tr.origin.m_Z;
                if (qx * qx + qy * qy + qz * qz < 4.0f) continue;
                const float rx = qx - tr.dir.m_X * front, ry = qy - tr.dir.m_Y * front, rz = qz - tr.dir.m_Z * front;
                d = fminf(d, sqrtf(rx * rx + ry * ry + rz * rz));
            }
            const bool lg = (tr.hum == 2);
            const float minD = lg ? 4.0f : 2.0f, maxD = lg ? 60.0f : 30.0f, roll = lg ? 5.0f : 4.0f;
            if (d >= maxD) continue;
            const int clip = g_ordHumClip[lg ? 1 : 0][tr.serial & 1];
            if (clip < 0) continue;
            c[nc++] = Cand{ tr.serial, clip, 0.5f * ((d <= minD) ? 1.0f : minD / (minD + roll * (d - minD))), tr.humPitch, d };
        }
    std::sort(c, c + nc, [](const Cand& a, const Cand& b) { return a.d < b.d; });
    {
        static float s_logClock = 0.0f; static uint32_t s_frames = 0, s_withCand = 0; static float s_minD = 1e9f, s_maxGain = 0.0f; static uint32_t s_lines = 0;
        s_logClock += 1.0f / 30.0f; ++s_frames;
        if (nc > 0) { ++s_withCand; s_minD = fminf(s_minD, c[0].d); s_maxGain = fmaxf(s_maxGain, c[0].gain); }
        if (s_logClock >= 5.0f) { if (s_lines < 60 && s_withCand > 0) { ++s_lines; checkpointf("M495 bolt hum: %u/%u frames had a bolt within range, nearest %.1f m, loudest gain %.2f, clips sm %d/%d lg %d/%d",
            s_withCand, s_frames, s_minD, s_maxGain, g_ordHumClip[0][0], g_ordHumClip[0][1], g_ordHumClip[1][0], g_ordHumClip[1][1]); }
            s_logClock = 0.0f; s_frames = 0; s_withCand = 0; s_minD = 1e9f; s_maxGain = 0.0f; }
    }
    nc = std::min(nc, SLOTS);
    bool taken[SLOTS] = { false, false, false };
    for (int s = 0; s < SLOTS; ++s)
    {
        int k = -1; for (int i = 0; i < nc; ++i) if (c[i].serial == slotSerial[s]) { k = i; break; }
        if (k < 0) { if (slotSerial[s]) StopOwnerVoices(OWNER0 - s); slotSerial[s] = 0; slotClip[s] = -1; continue; }
        taken[s] = true;
        SetOwnerVoice(OWNER0 - s, slotClip[s], c[k].gain, c[k].pitch, true);
        c[k].serial = 0;
    }
    for (int i = 0; i < nc; ++i)
    {
        if (c[i].serial == 0) continue;
        for (int s = 0; s < SLOTS; ++s)
            if (!taken[s]) { taken[s] = true; slotSerial[s] = c[i].serial; slotClip[s] = c[i].clip; SetOwnerVoice(OWNER0 - s, c[i].clip, c[i].gain, c[i].pitch, true); break; }
    }
}

static float   g_immXyz[64 * 3], g_immUv[64 * 2];
static uint8_t g_immRgba[64 * 4];
static int     g_immN = 0;
static uint8_t g_immCol[4] = { 255, 255, 255, 255 };
void ImmColor(float r, float g, float b, float a)
{
    auto c = [](float v) { return (uint8_t)(fmaxf(0.0f, fminf(1.0f, v)) * 255.0f + 0.5f); };
    g_immCol[0] = c(r); g_immCol[1] = c(g); g_immCol[2] = c(b); g_immCol[3] = c(a);
    glColor4f(r, g, b, a);
}
void ImmBegin() { g_immN = 0; }
static float g_immU = 0.0f, g_immV = 0.0f;
void ImmTex(float u, float v) { g_immU = u; g_immV = v; }
void ImmVert(float x, float y, float z)
{
    if (g_immN >= 64) return;
    g_immXyz[g_immN * 3] = x; g_immXyz[g_immN * 3 + 1] = y; g_immXyz[g_immN * 3 + 2] = z;
    g_immUv[g_immN * 2] = g_immU; g_immUv[g_immN * 2 + 1] = g_immV;
    memcpy(&g_immRgba[g_immN * 4], g_immCol, 4);
    ++g_immN;
}
void ImmEnd()
{
    if (g_immN < 3) return;
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, g_immXyz);
    glTexCoordPointer(2, GL_FLOAT, 0, g_immUv);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, g_immRgba);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, g_immN);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    g_immN = 0;
}

void DrawBeamQuad(const Vector3& a, const Vector3& b, const Vector3& camPos, GLuint texId, float r, float g, float bl, float width, float glow)
{
    if (texId == 0) return;
    if (!isfinite(a.m_X) || !isfinite(a.m_Y) || !isfinite(a.m_Z)
        || !isfinite(b.m_X) || !isfinite(b.m_Y) || !isfinite(b.m_Z)
        || !isfinite(camPos.m_X) || !isfinite(camPos.m_Y) || !isfinite(camPos.m_Z)
        || !isfinite(width) || !isfinite(r) || !isfinite(g) || !isfinite(bl) || !isfinite(glow)
        || width <= 0.0f || width > 50.0f) return;
    float dx = b.m_X - a.m_X, dy = b.m_Y - a.m_Y, dz = b.m_Z - a.m_Z;
    const float len = sqrtf(dx * dx + dy * dy + dz * dz);
    if (len < 0.01f) return;
    dx /= len; dy /= len; dz /= len;
    float vx = camPos.m_X - (a.m_X + b.m_X) * 0.5f, vy = camPos.m_Y - (a.m_Y + b.m_Y) * 0.5f, vz = camPos.m_Z - (a.m_Z + b.m_Z) * 0.5f;
    float rx = dy * vz - dz * vy, ry = dz * vx - dx * vz, rz = dx * vy - dy * vx;
    const float rl = sqrtf(rx * rx + ry * ry + rz * rz);
    if (rl < 1e-4f) { rx = 1; ry = 0; rz = 0; } else { rx /= rl; ry /= rl; rz /= rl; }
    if (rl < 0.20f)
    {
        float ux = dz * 1.0f, uy = 0.0f, uz = -dx;
        const float ul = sqrtf(ux * ux + uz * uz);
        if (ul > 1e-4f) { rx = ux / ul; ry = 0.0f; rz = uz / ul; }
    }
    ApplyPass(PASS_TRACER);
    glBindTexture(GL_TEXTURE_2D, texId);
    const float scales[3] = { 1.0f, 3.0f, 6.0f }, alphas[3] = { 1.0f, 0.5f, 0.2f };
    for (int p = 0; p < 3; ++p)
    {
        const float hw = width * scales[p] * 0.5f;
        ImmColor(r, g, bl, (p == 0 ? 1.0f : alphas[p] * glow));
        ImmBegin();
        ImmTex(0.0f, 0.0f); ImmVert(a.m_X - rx * hw, a.m_Y - ry * hw, a.m_Z - rz * hw);
        ImmTex(0.0f, 1.0f); ImmVert(a.m_X + rx * hw, a.m_Y + ry * hw, a.m_Z + rz * hw);
        ImmTex(1.0f, 0.0f); ImmVert(b.m_X - rx * hw, b.m_Y - ry * hw, b.m_Z - rz * hw);
        ImmTex(1.0f, 1.0f); ImmVert(b.m_X + rx * hw, b.m_Y + ry * hw, b.m_Z + rz * hw);
        ImmEnd();
    }
}

static const RenderPass PASS_TOW_CABLE =
    { false, true, true, false, false, true, false,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 0.145f, 0.145f, 0.15f, 1.0f, GL_MODELVIEW };
static void DrawTowCableRibbon(const Vector3* pts, int n, const Vector3& camPos)
{
    ImmColor(0.145f, 0.145f, 0.15f, 1.0f);
    ImmBegin();
    for (int i = 0; i < n && i < 32; ++i)
    {
        const Vector3& p = pts[i];
        if (!isfinite(p.m_X) || !isfinite(p.m_Y) || !isfinite(p.m_Z)) { g_immN = 0; return; }
        const Vector3& p0 = pts[i > 0 ? i - 1 : i]; const Vector3& p1 = pts[i + 1 < n ? i + 1 : i];
        Vector3 t = Vec3Sub(p1, p0), v = Vec3Sub(camPos, p);
        Vector3 r(t.m_Y * v.m_Z - t.m_Z * v.m_Y, t.m_Z * v.m_X - t.m_X * v.m_Z, t.m_X * v.m_Y - t.m_Y * v.m_X);
        const float rl = sqrtf(Vec3Dot(r, r)), dist = sqrtf(Vec3Dot(v, v));
        if (rl < 1e-5f) continue;
        const float hw = 0.5f * fmaxf(0.035f, 0.0035f * dist) / rl;
        ImmTex(0.0f, 0.0f); ImmVert(p.m_X - r.m_X * hw, p.m_Y - r.m_Y * hw, p.m_Z - r.m_Z * hw);
        ImmTex(0.0f, 1.0f); ImmVert(p.m_X + r.m_X * hw, p.m_Y + r.m_Y * hw, p.m_Z + r.m_Z * hw);
    }
    ImmEnd();
}
void DrawTowCable(const TowCableState& g_towCable, const Vector3& camPos)
{
    ApplyPass(PASS_TOW_CABLE);
    glBindTexture(GL_TEXTURE_2D, 0);
    const Vector3 a = g_towCable.a, c = g_towCable.miss ? g_towCable.b : g_towCable.wraps.back();
    const Vector3 ctl = Vec3Add(a, Vec3Scale(g_towCable.aim, 15.0f / 3.0f));
    Vector3 pts[20];
    for (int i = 0; i < 20; ++i)
    {
        const float t = i / 19.0f, u = 1.0f - t;
        const float w0 = u * u * u, w1 = 3 * u * u * t, w23 = 3 * u * t * t + t * t * t;
        pts[i] = Vector3(w0 * a.m_X + w1 * ctl.m_X + w23 * c.m_X, w0 * a.m_Y + w1 * ctl.m_Y + w23 * c.m_Y,
                         w0 * a.m_Z + w1 * ctl.m_Z + w23 * c.m_Z);
    }
    DrawTowCableRibbon(pts, 20, camPos);
    for (size_t i = 1; !g_towCable.miss && i < g_towCable.wraps.size(); ++i)
    { const Vector3 seg[2] = { g_towCable.wraps[i - 1], g_towCable.wraps[i] }; DrawTowCableRibbon(seg, 2, camPos); }
}

void DrawBeamFlare(const Vector3& at, const Vector3& camPos, GLuint texId, float r, float g, float bl, float size)
{
    if (texId == 0) return;
    if (!isfinite(at.m_X) || !isfinite(at.m_Y) || !isfinite(at.m_Z)
        || !isfinite(camPos.m_X) || !isfinite(camPos.m_Y) || !isfinite(camPos.m_Z)
        || !isfinite(size) || size <= 0.0f || size > 100.0f) return;
    float vx = camPos.m_X - at.m_X, vy = camPos.m_Y - at.m_Y, vz = camPos.m_Z - at.m_Z;
    const float vl = sqrtf(vx * vx + vy * vy + vz * vz);
    if (vl < 0.01f) return;
    vx /= vl; vy /= vl; vz /= vl;
    float rx = vz, ry = 0.0f, rz = -vx;
    float rl = sqrtf(rx * rx + rz * rz); if (rl < 1e-4f) { rx = 1; rz = 0; rl = 1; }
    rx /= rl; rz /= rl;
    const float ux = ry * vz - rz * vy, uy = rz * vx - rx * vz, uz = rx * vy - ry * vx;
    const float h = size * 0.5f;
    ApplyPass(PASS_TRACER);
    glBindTexture(GL_TEXTURE_2D, texId);
    ImmColor(r, g, bl, 0.9f);
    ImmBegin();
    ImmTex(0.0f, 0.0f); ImmVert(at.m_X - rx * h - ux * h, at.m_Y - ry * h - uy * h, at.m_Z - rz * h - uz * h);
    ImmTex(0.0f, 1.0f); ImmVert(at.m_X + rx * h - ux * h, at.m_Y + ry * h - uy * h, at.m_Z + rz * h - uz * h);
    ImmTex(1.0f, 0.0f); ImmVert(at.m_X - rx * h + ux * h, at.m_Y - ry * h + uy * h, at.m_Z - rz * h + uz * h);
    ImmTex(1.0f, 1.0f); ImmVert(at.m_X + rx * h + ux * h, at.m_Y + ry * h + uy * h, at.m_Z + rz * h + uz * h);
    ImmEnd();
}

void DrawLaserBoltQuad(const Vector3& segStart, const Vector3& segEnd, const Vector3& boltDir,
    const Vector3& camPos, GLuint texId, float r, float g, float b, bool endOnGlow,
    float laserLen, float laserWid, float alphaK)
{
    if (texId == 0) return;

    float dirX = boltDir.m_X, dirY = boltDir.m_Y, dirZ = boltDir.m_Z;
    float dirLen = sqrtf(dirX * dirX + dirY * dirY + dirZ * dirZ);
    if (dirLen < 0.0001f) return;
    dirX /= dirLen; dirY /= dirLen; dirZ /= dirLen;

    float midX = (segStart.m_X + segEnd.m_X) * 0.5f, midY = (segStart.m_Y + segEnd.m_Y) * 0.5f, midZ = (segStart.m_Z + segEnd.m_Z) * 0.5f;
    float viewX = camPos.m_X - midX, viewY = camPos.m_Y - midY, viewZ = camPos.m_Z - midZ;
    float viewLen = sqrtf(viewX * viewX + viewY * viewY + viewZ * viewZ);
    if (viewLen < 0.0001f) { viewX = 0.0f; viewY = 1.0f; viewZ = 0.0f; viewLen = 1.0f; }
    viewX /= viewLen; viewY /= viewLen; viewZ /= viewLen;

    float rightX = dirY * viewZ - dirZ * viewY;
    float rightY = dirZ * viewX - dirX * viewZ;
    float rightZ = dirX * viewY - dirY * viewX;
    float rightLen = sqrtf(rightX * rightX + rightY * rightY + rightZ * rightZ);
    if (rightLen < 0.0001f) { rightX = 1.0f; rightY = 0.0f; rightZ = 0.0f; rightLen = 1.0f; }
    rightX /= rightLen; rightY /= rightLen; rightZ /= rightLen;

    ApplyPass(PASS_TRACER);
    glBindTexture(GL_TEXTURE_2D, texId);

    struct Pass { float scale; float alpha; };
    const Pass passes[3] = {
        { 1.0f, 0.9f },
        { REAL_GLOW_LENGTH, 0.45f },
        { REAL_BLUR_LENGTH, 0.2f },
    };

    for (int p = 0; p < 3; ++p)
    {
        float halfLen = (laserLen + REAL_LASER_LENGTH * (passes[p].scale - 1.0f)) * 0.5f;
        float halfWid = (laserWid * passes[p].scale) * 0.5f;
        float ax = midX - dirX * halfLen, ay = midY - dirY * halfLen, az = midZ - dirZ * halfLen;
        float bx = midX + dirX * halfLen, by = midY + dirY * halfLen, bz = midZ + dirZ * halfLen;

        ImmColor(r, g, b, passes[p].alpha * alphaK);
        ImmBegin();
        ImmTex(0.0f, 0.0f); ImmVert(ax - rightX * halfWid, ay - rightY * halfWid, az - rightZ * halfWid);
        ImmTex(0.0f, 1.0f); ImmVert(ax + rightX * halfWid, ay + rightY * halfWid, az + rightZ * halfWid);
        ImmTex(1.0f, 0.0f); ImmVert(bx - rightX * halfWid, by - rightY * halfWid, bz - rightZ * halfWid);
        ImmTex(1.0f, 1.0f); ImmVert(bx + rightX * halfWid, by + rightY * halfWid, bz + rightZ * halfWid);
        ImmEnd();
    }

    {
        const float endOn = fabsf(dirX * viewX + dirY * viewY + dirZ * viewZ);
        const float t = endOnGlow ? fminf(1.0f, fmaxf(0.0f, (endOn - 0.75f) / 0.2f)) : 0.0f;
        if (t > 0.0f)
        {
            float rx = viewZ, ry = 0.0f, rz = -viewX;
            float rl = sqrtf(rx * rx + rz * rz);
            if (rl < 0.001f) { rx = 1.0f; rz = 0.0f; rl = 1.0f; }
            rx /= rl; rz /= rl;
            const float tx = viewY * rz - viewZ * ry, ty = viewZ * rx - viewX * rz, tz = viewX * ry - viewY * rx;
            const float L = 0.9f * t, W2 = REAL_LASER_WIDTH * 2.0f;
            ImmColor(r, g, b, 0.8f * t);
            for (int k = 0; k < 2; ++k)
            {
                const float ax = (k == 0) ? rx : tx, ay = (k == 0) ? ry : ty, az = (k == 0) ? rz : tz;
                const float bx2 = (k == 0) ? tx : rx, by2 = (k == 0) ? ty : ry, bz2 = (k == 0) ? tz : rz;
                ImmBegin();
                ImmTex(0.0f, 0.0f); ImmVert(midX - ax * L - bx2 * W2, midY - ay * L - by2 * W2, midZ - az * L - bz2 * W2);
                ImmTex(0.0f, 1.0f); ImmVert(midX - ax * L + bx2 * W2, midY - ay * L + by2 * W2, midZ - az * L + bz2 * W2);
                ImmTex(1.0f, 0.0f); ImmVert(midX + ax * L - bx2 * W2, midY + ay * L - by2 * W2, midZ + az * L - bz2 * W2);
                ImmTex(1.0f, 1.0f); ImmVert(midX + ax * L + bx2 * W2, midY + ay * L + by2 * W2, midZ + az * L + bz2 * W2);
                ImmEnd();
            }
        }
    }
    ApplyPass(PASS_WORLD_BASELINE);
}

static const RenderPass PASS_WORLD_EFFECT_ADDITIVE =
    { false, true, false, true, false, true, false,
      GL_SRC_ALPHA, GL_ONE, 0.35f, 0.65f, 1.0f, 0.22f, GL_MODELVIEW };

void DrawShieldBubble(const Vector3& centre, float radius, float fill)
{
    static std::vector<float> verts;
    if (verts.empty())
    {
        const int RINGS = 10, SEGS = 16;
        auto pt = [&](int ring, int seg, float out[3])
        {
            const float th = 3.14159265f * (float)ring / (float)RINGS;
            const float ph = 2.0f * 3.14159265f * (float)seg / (float)SEGS;
            out[0] = sinf(th) * cosf(ph); out[1] = cosf(th); out[2] = sinf(th) * sinf(ph);
        };
        for (int ring = 0; ring < RINGS; ++ring)
        {
            for (int seg = 0; seg < SEGS; ++seg)
            {
                float a[3], b[3], c[3], d[3];
                pt(ring, seg, a); pt(ring + 1, seg, b); pt(ring + 1, seg + 1, c); pt(ring, seg + 1, d);
                for (float* v : { a, b, c, a, c, d }) { verts.push_back(v[0]); verts.push_back(v[1]); verts.push_back(v[2]); }
            }
        }
    }

    ApplyPass(PASS_WORLD_EFFECT_ADDITIVE);
    const float f = (fill < 0.0f) ? 0.0f : (fill > 1.0f ? 1.0f : fill);
    glColor4f(PASS_WORLD_EFFECT_ADDITIVE.r, PASS_WORLD_EFFECT_ADDITIVE.g, PASS_WORLD_EFFECT_ADDITIVE.b,
              PASS_WORLD_EFFECT_ADDITIVE.a * (0.35f + 0.65f * f));
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glPushMatrix();
    glTranslatef(centre.m_X, centre.m_Y, centre.m_Z);
    glScalef(radius, radius, radius);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, verts.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts.size() / 3));
    glDisableClientState(GL_VERTEX_ARRAY);
    glPopMatrix();
    ApplyPass(PASS_WORLD_BASELINE);
}

std::vector<FogCloudParticle> g_fogParts;
void DrawFogCloud(float dt, const Vector3& camPos, const float view[16], const TerrainData& td)
{
    FogCloudFx& fc = g_fogCloud;
    if (!fc.on || fc.count <= 0 || !g_fogCloudEnabled || fc.rMax <= 0.0f || (g_dbgSkip & 256)) return;
    if (fc.texId == 0) fc.texId = LvlTex(fc.tex.c_str());
    if (fc.texId == 0) return;
    if ((int)g_fogParts.size() != fc.count) g_fogParts.assign((size_t)fc.count, FogCloudParticle());
    static uint32_t rng = 0x9e3779b9u;
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f; };
    const float rMin = fminf(fc.rMin, fc.rMax), rMax = fc.rMax, band = fmaxf(1.0f, rMax - rMin);
    static float s_xyz[256 * 6 * 3], s_uv[256 * 6 * 2];
    static uint8_t s_rgba[256 * 6 * 4];
    float rx = view[0], rz = view[8];
    const float rl = sqrtf(rx * rx + rz * rz);
    if (rl < 1e-4f) { rx = 1.0f; rz = 0.0f; } else { rx /= rl; rz /= rl; }
    static uint32_t s_hint = 0;
    int n = 0;
    for (FogCloudParticle& p : g_fogParts)
    {
        float dx = p.x - camPos.m_X, dz = p.z - camPos.m_Z;
        float d = sqrtf(dx * dx + dz * dz);
        if (!p.live || d < rMin || d > rMax)
        {
            const float a = rnd() * 6.2831853f;
            const float r = sqrtf(rMin * rMin + rnd() * (rMax * rMax - rMin * rMin));
            p.x = camPos.m_X + cosf(a) * r; p.z = camPos.m_Z + sinf(a) * r;
            p.ang = rnd() * 6.2831853f; p.age = 0.0f; p.live = true;
            dx = p.x - camPos.m_X; dz = p.z - camPos.m_Z; d = r;
        }
        p.x += fc.vel[0] * dt; p.z += fc.vel[1] * dt;
        p.ang += fc.rot * dt; p.age += dt;
        const float edge = fminf(1.0f, fminf((d - rMin) / (0.25f * band), (rMax - d) / (0.25f * band)));
        const float alpha = fc.col[3] * fmaxf(0.0f, edge) * fminf(1.0f, p.age * 0.5f);
        if (alpha <= 0.004f) continue;
        float gy = camPos.m_Y; Vector3 gn;
        GetTerrainHeightAt(td, p.x, p.z, gy, gn, s_hint);
        const float cy = gy + fc.height, h = fc.size * 0.5f;
        const float ca = cosf(p.ang), sa = sinf(p.ang);
        const float cu[4] = { -h, h, h, -h }, cv[4] = { -h, -h, h, h }, tu[4] = { 0, 1, 1, 0 }, tv[4] = { 1, 1, 0, 0 };
        float px[4], py[4], pz[4];
        for (int k = 0; k < 4; ++k)
        {
            const float u = cu[k] * ca - cv[k] * sa, v = cu[k] * sa + cv[k] * ca;
            px[k] = p.x + rx * u; py[k] = cy + v; pz[k] = p.z + rz * u;
        }
        static const int tri[6] = { 0, 1, 2, 0, 2, 3 };
        const uint8_t c8[4] = { (uint8_t)(fminf(1.0f, fc.col[0]) * 255.0f), (uint8_t)(fminf(1.0f, fc.col[1]) * 255.0f),
                                (uint8_t)(fminf(1.0f, fc.col[2]) * 255.0f), (uint8_t)(fminf(1.0f, alpha) * 255.0f) };
        for (int t = 0; t < 6; ++t)
        {
            const int k = tri[t], o = n * 6 + t;
            s_xyz[o * 3] = px[k]; s_xyz[o * 3 + 1] = py[k]; s_xyz[o * 3 + 2] = pz[k];
            s_uv[o * 2] = tu[k]; s_uv[o * 2 + 1] = tv[k];
            memcpy(&s_rgba[o * 4], c8, 4);
        }
        ++n;
    }
    if (n == 0) return;
    ApplyPass(PASS_FOG_CLOUD);
    glBindTexture(GL_TEXTURE_2D, fc.texId);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, s_xyz);
    glTexCoordPointer(2, GL_FLOAT, 0, s_uv);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, s_rgba);
    glDrawArrays(GL_TRIANGLES, 0, n * 6);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
}

struct PrecipParticle { float x = 0, y = 0, z = 0, vx = 0, vy = 0, vz = 0, a = 0, ang = 0, spin = 0; bool live = false; };
static std::vector<PrecipParticle> g_precipParts;
static const char* kWaterVertCg = R"(
uniform float4x4 Umvp;
uniform float4 Uuv;      // xy: sheet UV per metre, zw: scroll
uniform float4 Usuv;     // xy: speckle-mask UV per metre, zw: scroll
uniform float Ubob;      // the sheet's bob (0.06 m sin, unless OscillationEnable(0))
uniform float3 Ucam;
uniform float4 Usun;     // xy: horizontal direction toward the sun (world x, z), zw: SpeckleCoordShift
uniform float4 Umin;     // MinDiffuseColor (0..255)
uniform float4 Umax;     // MaxDiffuseColor
uniform float4 Uspec;    // SpecularColor
uniform float4 UspkA;    // SpeckleAmbientColor
uniform float4 UspkS;    // SpeckleSpecularColor
void main(float4 aPos, float2 out vUV : TEXCOORD0, float2 out vSUV : TEXCOORD1, float3 out vW : TEXCOORD2,
          float4 out vCol : TEXCOORD3, float4 out vSpk : TEXCOORD4, float4 out gl_Position : POSITION)
{
    float3 p = aPos.xyz; p.y += Ubob;
    gl_Position = mul(float4(p, 1.0f), Umvp);
    vUV = p.xz * Uuv.xy + Uuv.zw;
    vSUV = p.xz * Usuv.xy + Usuv.zw;
    vW = p;
    // routine B: F = (1 - max(0, V.y))^3, V from the eye shifted 10 m toward the sun's azimuth
    float3 V = normalize(Ucam + float3(Usun.x, 0.0f, Usun.y) * 10.0f - p);
    float F = pow(1.0f - max(0.0f, V.y), 3.0f);
    float3 lut = Umin.rgb + 2.0f * (Umax.rgb - Umin.rgb) * aPos.w; // LUT entries 5..15 = Min .. 2*Max - Min
    vCol.rgb = min((lut + Uspec.rgb * F) / 255.0f, 255.0f / 128.0f);
    vCol.a = min((0.5f * (Umin.a + Umax.a) + Uspec.a * F) / 255.0f, 1.0f);
    // routine A: a cos^32 lobe around the sun's azimuth, from the eye shifted SpeckleCoordShift away from the sun
    float2 v = p.xz - Ucam.xz - Usun.xy * Usun.zw;
    float lobe = pow(max(0.0f, dot(Usun.xy, v / max(length(v), 0.001f))), 32.0f);
    vSpk.rgb = min((UspkA.rgb + UspkS.rgb * lobe) / 255.0f, 255.0f / 128.0f);
    vSpk.a = min((UspkA.a + UspkS.a * lobe) / 255.0f, 1.0f);
}
)";
static const char* kWaterFragCg = R"(
uniform sampler2D Umain  : TEXUNIT0; // the sheet: texel x colour, texel.a x alpha (the GS's MODULATE, TCC on)
uniform sampler2D Uspec0 : TEXUNIT1; // speckle mask frame i
uniform sampler2D Uspec1 : TEXUNIT2; // speckle mask frame i+1 (the near speckle cross-fades)
//RIPPLE_DECL
uniform float4 Uanim;    // x: normal frame mix, y: speckle frame mix, z: sheet alpha scale (PS2 sheet / PC sheet)
uniform float3 Ucam;
uniform float3 UsheetRgb; // M541: the PS2 sheet's mean colour / the PC sheet's, per channel
uniform float4 UfogColor;
uniform float2 Ufog;     // x far, y range (0 = off)
uniform float2 UfogBand; // M541: the far-scene fog's near/far band (g_fogBand)
uniform float Udbg;      // autotest waterdbg=N
uniform sampler2D UskyTex : TEXUNIT7; // M541 (FOG): the sky behind - see g_skyFarU
uniform float4 UskyFar;
float4 main(float2 vUV : TEXCOORD0, float2 vSUV : TEXCOORD1, float3 vW : TEXCOORD2, float4 vCol : TEXCOORD3, float4 vSpk : TEXCOORD4, float4 coords : WPOS) : COLOR
{
    float2 uv = vUV, suv = vSUV;
    float2 nn = float2(0.0f, 0.0f);
//RIPPLE_UV
    float4 t = tex2D(Umain, uv);
    float3 m = lerp((float3)tex2D(Uspec0, suv).rgb, (float3)tex2D(Uspec1, suv).rgb, (float3)Uanim.y); // explicit float3: the Vita compiler rejects lerp(half3, half3, float)
    float3 c = t.rgb * UsheetRgb * vCol.rgb;
    float a = saturate(t.a * Uanim.z) * vCol.a;
    float3 s = m * vSpk.rgb * vSpk.a; // the speckle: additive, its weight from the vertex alone (TCC off)
    if (Udbg > 0.5f)
    {
        if (Udbg < 1.5f) return float4(frac(vUV.x * 0.5f), frac(vUV.y * 0.5f), 0.0f, 1.0f);
        if (Udbg < 2.5f) return float4(t.rgb, 1.0f);
        if (Udbg < 3.5f) return float4(nn * 0.5f + 0.5f, 0.0f, 1.0f);
        if (Udbg < 4.5f) return float4(s, 1.0f);
        return float4(vCol.a, a, 0.0f, 1.0f);
    }
    if (Ufog.y > 0.0f)
    {
        float k = saturate((Ufog.x - length(Ucam - vW)) / Ufog.y);
        if (UfogBand.y > 0.0f) k = 1.0f - (1.0f - k) * saturate((length(Ucam - vW) - UfogBand.x) * UfogBand.y);
        float3 fogc = UfogColor.rgb;
        if (UskyFar.x > 0.5f) fogc = tex2D(UskyTex, coords.xy * UskyFar.yz).rgb; // M541: the sky behind
        c = lerp(fogc, c, k); s *= k;
    }
    return float4(c * a + s, a); // premultiplied: the body source-over and the speckle added, in one pass
}
)";
static const char* kWaterRippleDecl = R"(
uniform sampler2D Unrm0 : TEXUNIT3;
uniform sampler2D Unrm1 : TEXUNIT4;
uniform float4 Unuv;     // xy: normal-map UV per metre, z: UV distortion (OURS)
)";
static const char* kWaterRippleUv = R"(
    nn = lerp((float2)tex2D(Unrm0, vW.xz * Unuv.xy).xy, (float2)tex2D(Unrm1, vW.xz * Unuv.xy).xy, (float2)Uanim.x) * 2.0f - 1.0f;
    uv += nn * Unuv.z; suv += nn * (2.0f * Unuv.z);
)";
bool g_waterRipples = false;
struct WaterProg
{
    GLuint prog = 0;
    GLint mvp = -1, uv = -1, suv = -1, bob = -1, cam = -1, sun = -1, mn = -1, mx = -1, spec = -1, spkA = -1, spkS = -1,
          main = -1, spec0 = -1, spec1 = -1, nrm0 = -1, nrm1 = -1, nuv = -1, anim = -1, cam2 = -1, fogC = -1, fog = -1, dbg = -1,
          skyFar = -1, skyTex = -1, sheetRgb = -1, fogBand = -1;
};
static WaterProg g_waterProgs[2];
static GLuint g_waterBlack = 0;
static bool BuildWaterProg(WaterProg& p, bool ripples)
{
    std::string fs = kWaterFragCg;
    auto put = [&](const char* marker, const char* code) { const size_t at = fs.find(marker); fs.replace(at, strlen(marker), ripples ? code : ""); };
    put("//RIPPLE_DECL", kWaterRippleDecl); put("//RIPPLE_UV", kWaterRippleUv);
    GLuint vs = glCreateShader(GL_VERTEX_SHADER), f = glCreateShader(GL_FRAGMENT_SHADER);
    if (!CompileSkinShader(vs, kWaterVertCg, "water vertex") || !CompileSkinShader(f, fs.c_str(), ripples ? "water fragment (ripples)" : "water fragment"))
    { p.prog = (GLuint)-1; return false; }
    p.prog = glCreateProgram(); glAttachShader(p.prog, vs); glAttachShader(p.prog, f);
    glBindAttribLocation(p.prog, 0, "aPos"); glLinkProgram(p.prog);
    auto U = [&](const char* n) { return glGetUniformLocation(p.prog, n); };
    p.mvp = U("Umvp"); p.uv = U("Uuv"); p.suv = U("Usuv"); p.bob = U("Ubob"); p.cam = U("Ucam"); p.sun = U("Usun");
    p.mn = U("Umin"); p.mx = U("Umax"); p.spec = U("Uspec"); p.spkA = U("UspkA"); p.spkS = U("UspkS");
    p.main = U("Umain"); p.spec0 = U("Uspec0"); p.spec1 = U("Uspec1"); p.nrm0 = U("Unrm0"); p.nrm1 = U("Unrm1"); p.nuv = U("Unuv");
    p.anim = U("Uanim"); p.fogC = U("UfogColor"); p.fog = U("Ufog"); p.dbg = U("Udbg");
    p.skyFar = U("UskyFar"); p.skyTex = U("UskyTex"); p.sheetRgb = U("UsheetRgb"); p.fogBand = U("UfogBand");
    checkpointf("WATERV water program%s: mvp %d min %d spec %d spkS %d main %d spec0 %d nrm0 %d anim %d",
        ripples ? " (ripples)" : "", p.mvp, p.mn, p.spec, p.spkS, p.main, p.spec0, p.nrm0, p.anim);
    return p.mvp >= 0;
}
std::vector<GLuint> g_mipTextures;
float g_mipTexAniso = 1.0f;
void RecordMipTexture()
{
    GLint id = 0; glGetIntegerv(GL_TEXTURE_BINDING_2D, &id);
    if (id > 0) g_mipTextures.push_back((GLuint)id);
}
bool g_ps2TexFilter = false;
void SetPs2TextureFilter(bool ps2)
{
    if (ps2 == g_ps2TexFilter) return;
    g_ps2TexFilter = ps2;
    glActiveTexture(GL_TEXTURE0);
    for (GLuint t : g_mipTextures)
    {
        glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, ps2 ? GL_LINEAR_MIPMAP_NEAREST : GL_LINEAR_MIPMAP_LINEAR);
        if (g_mipTexAniso > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, ps2 ? 1.0f : g_mipTexAniso);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}
bool g_terrainWrap = true;
void ApplyTerrainTextureFilter(const TerrainData& td, bool pc)
{
    glActiveTexture(GL_TEXTURE0);
    auto set = [&](GLuint t)
    {
        if (t == 0) return;
        glBindTexture(GL_TEXTURE_2D, t);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, pc ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR_MIPMAP_NEAREST);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, pc ? -0.75f : 0.0f);
        if (g_mipTexAniso > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, pc ? g_mipTexAniso : 1.0f);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, g_terrainWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, g_terrainWrap ? GL_REPEAT : GL_CLAMP_TO_EDGE);
    };
    for (int i = 0; i < td.numBlendLayers; ++i) set(td.layerTexId[i]);
    set(td.texId);
    glBindTexture(GL_TEXTURE_2D, 0);
}
static bool g_waterSkip = false;
void DrawWater(const Vector3& camPos, const float view[16], bool fogOn, bool farPass)
{
    WaterFx& w = g_water;
    if (!w.on || w.nVerts == 0 || g_waterSkip) return;
    if (g_waterProgs[0].prog == 0)
    {
        BuildWaterProg(g_waterProgs[0], false); BuildWaterProg(g_waterProgs[1], true);
        glGenBuffers(1, &w.vbo); glBindBuffer(GL_ARRAY_BUFFER, w.vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(w.verts.size() * sizeof(float)), w.verts.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        if (w.texId == 0 && !w.tex.empty()) w.texId = LvlTex(w.tex.c_str());
        auto resolve = [](const std::vector<std::string>& names, std::vector<GLuint>& ids)
        {
            ids.clear();
            for (const auto& n : names) { const GLuint id = LvlTex(n.c_str()); if (id != 0) ids.push_back(id); }
        };
        resolve(w.nrmNames, w.nrmIds); resolve(w.specNames, w.specIds);
        if (g_waterBlack == 0)
        {
            const uint8_t black[4] = { 0, 0, 0, 255 };
            glGenTextures(1, &g_waterBlack); glBindTexture(GL_TEXTURE_2D, g_waterBlack);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, 1, 1, 0, GL_RGBA, GL_UNSIGNED_BYTE, black);
        }
        checkpointf("WATERV water: texture %u, %d vertices, normal %u frame(s), speckle %u frame(s) @ %.0f fps, ripples %d",
            (unsigned)w.texId, w.nVerts, (unsigned)w.nrmIds.size(), (unsigned)w.specIds.size(), w.specFps, (int)g_waterRipples);
    }
    const bool ripples = !farPass && g_waterRipples && w.nrmIds.size() > 0 && g_waterProgs[1].prog != (GLuint)-1;
    const WaterProg& p = g_waterProgs[ripples ? 1 : 0];
    if (p.prog == (GLuint)-1) return;
    float P[16], mvp[16]; glGetFloatv(GL_PROJECTION_MATRIX, P); Mat4MultiplySm(P, view, mvp);
    const float t = (float)(sceKernelGetProcessTimeWide() % 1000000000ull) / 1e6f;
    const float bob = w.bob ? 0.06f * sinf(1.885f * t) : 0.0f;
    const float inv5 = 1.0f / fmaxf(w.info5, 1.0f);
    const float uv[4] = { w.uvPerM[0], w.uvPerM[1], fmodf(w.vel[0] * inv5 * t, 1.0f), fmodf(w.vel[1] * inv5 * t, 1.0f) };
    const float cellM = w.tile[0] > 0.0f ? w.tile[0] * w.info5 / w.uvPerM[0] : 16.0f;
    const float suv[4] = { w.specTile[0] * w.info5 / cellM, w.specTile[1] * w.info5 / cellM,
                           fmodf(w.specScroll[0] * inv5 * t, 1.0f), fmodf(w.specScroll[1] * inv5 * t, 1.0f) };
    const float nuv[4] = { w.uvPerM[0], w.uvPerM[1], 0.03f, 0.0f };
    int ni0 = 0, ni1 = 0, si0 = 0, si1 = 0; float nmix = 0.0f, smix = 0.0f;
    auto pick = [&](const std::vector<GLuint>& v, float fps, int& i0, int& i1, float& mix)
    {
        const int n = (int)v.size(); if (n <= 0) return;
        const float ph = t * fps; const int i = (int)floorf(ph);
        mix = ph - floorf(ph);
        i0 = ((i % n) + n) % n; i1 = (i0 + 1) % n;
    };
    pick(w.nrmIds, w.nrmFps, ni0, ni1, nmix); pick(w.specIds, w.specFps, si0, si1, smix);
    const GLuint spc0 = (farPass || w.specIds.empty()) ? g_waterBlack : w.specIds[si0];
    const GLuint spc1 = (farPass || w.specIds.empty()) ? g_waterBlack : w.specIds[si1];
    const float anim[4] = { nmix, smix, w.sheetAlphaScale, 0.0f };
    const float cam[3] = { camPos.m_X, camPos.m_Y, camPos.m_Z };
    float hx = g_sunWorldDir[0], hz = g_sunWorldDir[2]; const float hl = sqrtf(hx * hx + hz * hz);
    if (hl > 1e-4f) { hx /= hl; hz /= hl; } else { hx = 1.0f; hz = 0.0f; }
    const float sun[4] = { hx, hz, w.spkShift[0], w.spkShift[1] };
    const float fog[2] = { g_fogEnd, fogOn ? (g_fogEnd - g_fogStart) : 0.0f };
    glUseProgram(p.prog);
    glUniformMatrix4fv(p.mvp, 1, GL_FALSE, mvp); glUniform4fv(p.uv, 1, uv); glUniform4fv(p.suv, 1, suv); glUniform1f(p.bob, bob);
    glUniform3fv(p.cam, 1, cam); glUniform4fv(p.sun, 1, sun);
    glUniform4fv(p.mn, 1, w.minD); glUniform4fv(p.mx, 1, w.maxD); glUniform4fv(p.spec, 1, w.spec);
    glUniform4fv(p.spkA, 1, w.spkAmb); glUniform4fv(p.spkS, 1, w.spkSpec);
    glUniform4fv(p.anim, 1, anim); glUniform4fv(p.fogC, 1, g_fogColor); glUniform2fv(p.fog, 1, fog);
    if (p.nuv >= 0) glUniform4fv(p.nuv, 1, nuv);
    if (p.dbg >= 0) glUniform1f(p.dbg, (float)g_waterDbg);
    if (p.skyFar >= 0) glUniform4fv(p.skyFar, 1, g_skyFarU);
    if (p.skyTex >= 0) glUniform1i(p.skyTex, 7);
    if (p.sheetRgb >= 0) glUniform3fv(p.sheetRgb, 1, w.sheetRgbScale);
    if (p.fogBand >= 0) glUniform2fv(p.fogBand, 1, g_fogBand);
    if (p.main >= 0) glUniform1i(p.main, 0);
    if (p.spec0 >= 0) glUniform1i(p.spec0, 1); if (p.spec1 >= 0) glUniform1i(p.spec1, 2);
    if (p.nrm0 >= 0) glUniform1i(p.nrm0, 3); if (p.nrm1 >= 0) glUniform1i(p.nrm1, 4);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE); glDisable(GL_CULL_FACE);
    glEnable(GL_BLEND); glBlendFunc(GL_ONE, GL_ONE_MINUS_SRC_ALPHA);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, g_worldAlphaMask ? GL_FALSE : GL_TRUE);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, w.texId);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, spc0);
    glActiveTexture(GL_TEXTURE2); glBindTexture(GL_TEXTURE_2D, spc1);
    if (ripples)
    {
        glActiveTexture(GL_TEXTURE3); glBindTexture(GL_TEXTURE_2D, w.nrmIds[ni0]);
        glActiveTexture(GL_TEXTURE4); glBindTexture(GL_TEXTURE_2D, w.nrmIds[ni1]);
    }
    glBindBuffer(GL_ARRAY_BUFFER, w.vbo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 4, GL_FLOAT, GL_FALSE, 16, (const void*)0);
    float cap = 1.0e9f;
    if (!farPass)
    {
        if (g_skyScene.nearSceneN >= 3 && g_skyScene.nearScene[2] > 1.0f) cap = fminf(cap, g_skyScene.nearScene[2]);
        if (fogOn && g_fogEnd > 1.0f) cap = fminf(cap, g_fogEnd);
        cap += 24.0f;
    }
    if (!w.cells.empty() && cap < 1.0e8f)
    {
        uint32_t runFirst = 0, runCount = 0;
        for (const WaterFx::Cell& wc : w.cells)
        {
            const float dx = wc.cx - camPos.m_X, dz = wc.cz - camPos.m_Z;
            const float lim = cap + wc.r;
            if (dx * dx + dz * dz > lim * lim) continue;
            if (runCount > 0 && wc.first == runFirst + runCount) { runCount += wc.count; continue; }
            if (runCount > 0) glDrawArrays(GL_TRIANGLES, (GLint)runFirst, (GLsizei)runCount);
            runFirst = wc.first; runCount = wc.count;
        }
        if (runCount > 0) glDrawArrays(GL_TRIANGLES, (GLint)runFirst, (GLsizei)runCount);
    }
    else glDrawArrays(GL_TRIANGLES, 0, w.nVerts);
    glDisableVertexAttribArray(0); glBindBuffer(GL_ARRAY_BUFFER, 0);
    for (int u = 4; u >= 1; --u) { glActiveTexture(GL_TEXTURE0 + u); glBindTexture(GL_TEXTURE_2D, 0); }
    glActiveTexture(GL_TEXTURE0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glUseProgram(0);
    ApplyPass(PASS_WORLD_BASELINE);
}
void DrawGodrays(const Vector3& camPos, const float view[16])
{
    GodrayFx& g = g_godray;
    if (!g.on || g.insts.empty() || (g_dbgSkip & 1024)) return;
    if (g.texId == 0) g.texId = LvlTex(g.tex.c_str());
    if (g.texId == 0) { static bool s_warned = false; if (!s_warned) { s_warned = true; checkpointf("M530 Godray texture \"%s\" not loaded - no godrays", g.tex.c_str()); } return; }
    const float fx = -view[2], fy = -view[6], fz = -view[10];
    std::vector<std::pair<float, size_t>> near;
    for (size_t i = 0; i < g.insts.size(); ++i)
    {
        const Vector3& p = g.insts[i].pos; const float dx = p.m_X - camPos.m_X, dy = p.m_Y - camPos.m_Y, dz = p.m_Z - camPos.m_Z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > g.maxView * g.maxView || dx * fx + dy * fy + dz * fz < -g.maxLen) continue;
        near.push_back({ d2, i });
    }
    { static float s_gl = -100.0f; const float now = (float)(sceKernelGetProcessTimeWide() / 1000000ull);
      if (now - s_gl > 5.0f) { float gd[3]; GodrayDir(gd); s_gl = now; checkpointf("M530 godrays: %u in world, %u near, nearest %.1f m, shaft dir (%.2f %.2f %.2f)", (unsigned)g.insts.size(), (unsigned)near.size(),
          near.empty() ? -1.0f : sqrtf(std::min_element(near.begin(), near.end())->first), gd[0], gd[1], gd[2]); } }
    if (near.empty()) return;
    std::sort(near.begin(), near.end());
    if ((int)near.size() > g.maxOnScreen) near.resize((size_t)g.maxOnScreen);
    const float t = (float)(sceKernelGetProcessTimeWide() % 1000000000ull) / 1e6f;
    float sd[3]; GodrayDir(sd);
    static std::vector<float> xyz, uv; static std::vector<uint8_t> rgba; xyz.clear(); uv.clear(); rgba.clear();
    for (const auto& n : near)
    {
        const GodrayInst& gi = g.insts[n.second];
        if (g_godCover && !gi.cover) continue;
        const float dist = sqrtf(n.first);
        const float fade = (dist <= g.fadeView) ? 1.0f : fmaxf(0.0f, (g.maxView - dist) / fmaxf(1.0f, g.maxView - g.fadeView));
        const int rays = std::max(1, std::min(gi.numRays, 16));
        for (int r = 0; r < rays; ++r)
        {
            uint32_t seed = (uint32_t)n.second * 0x9e3779b9u + (uint32_t)r * 0x85ebca6bu + 0x165667b1u;
            auto rnd01 = [](uint32_t& x) { x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
                                           return (float)(x >> 8) * (1.0f / 16777216.0f); };
            const float ux = rnd01(seed), uy = rnd01(seed), uz = rnd01(seed), ula = rnd01(seed), uph = rnd01(seed);
            const float o[3] = { (ux - 0.5f) * 2.0f * gi.spread, (uy - 0.5f) * 2.0f * gi.spread, (uz - 0.5f) * 2.0f * gi.spread };
            const float s0[3] = { gi.pos.m_X + o[0], gi.pos.m_Y + o[1], gi.pos.m_Z + o[2] };
            float len = fminf(g.maxLen, gi.losLen - (o[0] * sd[0] + o[1] * sd[1] + o[2] * sd[2]));
            if (len < 1.5f) continue;
            const float s1[3] = { s0[0] + sd[0] * len, s0[1] + sd[1] * len, s0[2] + sd[2] * len };
            const float tc[3] = { camPos.m_X - s0[0], camPos.m_Y - s0[1], camPos.m_Z - s0[2] };
            float w[3] = { sd[1] * tc[2] - sd[2] * tc[1], sd[2] * tc[0] - sd[0] * tc[2], sd[0] * tc[1] - sd[1] * tc[0] };
            const float wl = sqrtf(w[0] * w[0] + w[1] * w[1] + w[2] * w[2]); if (wl < 1e-4f) continue;
            const float hw = gi.radius * 0.45f;
            for (float& v : w) v = v / wl * hw;
            const float v0 = t * g.texVel[1], v1 = v0 + len / (8.0f * g.texScale[1]), u0 = ux, u1 = ux + 1.0f / g.texScale[0];
            const float life = gi.life0 + (gi.life1 - gi.life0) * ula;
            const float a = (gi.a0 + (gi.a1 - gi.a0) * (0.5f - 0.5f * cosf(6.2831853f * (t / fmaxf(0.1f, life) + uph)))) * fade;
            const float P[4][3] = { { s0[0] - w[0], s0[1] - w[1], s0[2] - w[2] }, { s0[0] + w[0], s0[1] + w[1], s0[2] + w[2] },
                                    { s1[0] + w[0], s1[1] + w[1], s1[2] + w[2] }, { s1[0] - w[0], s1[1] - w[1], s1[2] - w[2] } };
            const float U[4][2] = { { u0, v0 }, { u1, v0 }, { u1, v1 }, { u0, v1 } };
            const float A[4] = { a, a, 0.0f, 0.0f };
            static const int tri[6] = { 0, 1, 2, 0, 2, 3 };
            for (int k : tri)
            {
                xyz.insert(xyz.end(), { P[k][0], P[k][1], P[k][2] }); uv.insert(uv.end(), { U[k][0], U[k][1] });
                rgba.insert(rgba.end(), { (uint8_t)(gi.col[0] * 255), (uint8_t)(gi.col[1] * 255), (uint8_t)(gi.col[2] * 255), (uint8_t)(fminf(1.0f, A[k]) * 255) });
            }
        }
    }
    if (xyz.empty()) return;
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glDisable(GL_LIGHTING); glDisable(GL_ALPHA_TEST); glColor4f(1, 1, 1, 1);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, g_worldAlphaMask ? GL_FALSE : GL_TRUE);
    glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, g.texId);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, xyz.data()); glTexCoordPointer(2, GL_FLOAT, 0, uv.data()); glColorPointer(4, GL_UNSIGNED_BYTE, 0, rgba.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(xyz.size() / 3));
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
}
static bool WeatherOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "weatherold")) s = 1; } }
    return s == 1;
}
static bool SplashTerrainOnlyToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "splashterrain")) s = 1; } }
    return s == 1;
}
struct WxPart { float px, py, pz, vx, vy, vz, a, rr, rot; };
static std::vector<WxPart> g_wx;
static uint32_t s_splashTotal = 0;
static uint32_t s_splashTries = 0, s_splashNoSurf = 0, s_splashShadow = 0;
static float g_wxDensity = 0.0f, g_wxDrift = 0.0f;
static float g_windVel[2] = { 0, 0 }, g_windPrev[2] = { 0, 0 }, g_windTgt[2] = { 0, 0 }, g_windT = 0.0f; static bool g_windInit = false;
static uint32_t g_wxRng = 0x2545f491u;
static float WxRnd() { g_wxRng = g_wxRng * 1664525u + 1013904223u; return (float)(g_wxRng >> 8) / 16777216.0f; }
static float WxSign() { g_wxRng = g_wxRng * 1664525u + 1013904223u; return ((g_wxRng >> 16) & 1) ? 1.0f : -1.0f; }
static bool WxInShadow(const Vector3& c, float pad)
{
    for (const RainShadow& r : g_rainShadows)
    {
        const Vector4 inv(-r.rot.m_X, -r.rot.m_Y, -r.rot.m_Z, r.rot.m_W);
        const Vector3 l = QuatRotateVector(inv, Vector3(c.m_X - r.pos.m_X, c.m_Y - r.pos.m_Y, c.m_Z - r.pos.m_Z));
        if (r.cyl) { if (fabsf(l.m_Y) <= r.size.m_Y + pad && sqrtf(l.m_X * l.m_X + l.m_Z * l.m_Z) <= r.size.m_X + pad) return true; }
        else if (fabsf(l.m_X) <= r.size.m_X + pad && fabsf(l.m_Y) <= r.size.m_Y + pad && fabsf(l.m_Z) <= r.size.m_Z + pad) return true;
    }
    return false;
}
static void DrawPrecipitationOld(float dt, const Vector3& camPos, const float view[16]);
void DrawPrecipitation(float dt, const Vector3& camPos, const float view[16],
                       const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
                       const TerrainData& terrainData)
{
    if (WeatherOldToken()) { DrawPrecipitationOld(dt, camPos, view); return; }    PrecipFx& pr = g_precip;
    if (!pr.on || pr.count <= 0 || pr.range <= 0.0f || (g_dbgSkip & 256)) return;
    if (!pr.streaks && pr.texId == 0) pr.texId = LvlTex(pr.tex.c_str());
    if (!pr.streaks && pr.texId == 0) return;
    const float B = 5.0f, BI = 0.2f;
    const int MAXP = std::max(1, std::min(512, (int)(pr.count + pr.densityRange)));
    if ((int)g_wx.size() != MAXP)
    {
        g_wx.assign((size_t)MAXP, WxPart());
        for (WxPart& p : g_wx)
        {
            p.px = WxRnd(); p.py = WxRnd(); p.pz = WxRnd();
            if (pr.velRange > 0.0f) { p.vx = (WxRnd() * 2 - 1) * pr.velRange; p.vy = (WxRnd() * 2 - 1) * pr.velRange; p.vz = (WxRnd() * 2 - 1) * pr.velRange; }
            else p.vx = p.vy = p.vz = 0.0f;
            p.a = pr.alphaMax > pr.alphaMin ? pr.alphaMin + (pr.alphaMax - pr.alphaMin) * WxRnd() : pr.alphaMin;
            p.rr = pr.streaks ? 0.0f : (pr.rotRange > 0.0f ? (WxRnd() - 0.5f) * pr.rotRange + pr.rotMean : pr.rotMean);
            p.rot = pr.streaks ? 0.0f : WxRnd();
        }
        g_wxDensity = (float)pr.count; g_wxDrift = 0.0f;
    }
    if (!g_windInit) { g_windInit = true; for (int k = 0; k < 2; ++k) g_windVel[k] = g_windPrev[k] = g_windTgt[k] = g_wind.on ? g_wind.base[k] : 0.0f; g_windT = 0.0f; }
    if (g_wind.on && dt > 0.0f)
    {
        g_windT += g_wind.changeRate * dt;
        if (g_windT < 1.0f) for (int k = 0; k < 2; ++k) g_windVel[k] = (g_windTgt[k] - g_windPrev[k]) * g_windT + g_windPrev[k];
        else
        {
            for (int k = 0; k < 2; ++k) { g_windPrev[k] = g_windTgt[k]; g_windVel[k] = g_windTgt[k]; }
            if (g_windT > 1.5f)
            {
                const float L = sqrtf(g_wind.base[0] * g_wind.base[0] + g_wind.base[1] * g_wind.base[1]);
                if (L <= g_wind.range * 0.01f) { g_windTgt[0] = g_wind.base[0] + (WxRnd() * 2 - 1) * g_wind.range; g_windTgt[1] = g_wind.base[1] + (WxRnd() * 2 - 1) * g_wind.range; }
                else
                {
                    const float sc = g_wind.range / L, side = g_wind.range * g_wind.range / (g_wind.range + L) / L;
                    const float rs = WxRnd() * 2 - 1, ra = WxRnd() * 2 - 1;
                    g_windTgt[0] = g_wind.base[0] + g_wind.base[0] * sc * ra + g_wind.base[1] * side * rs;
                    g_windTgt[1] = g_wind.base[1] + g_wind.base[1] * sc * ra - g_wind.base[0] * side * rs;
                }
                g_windT = 0.0f;
            }
        }
    }
    if (dt > 0.0f)
    {
        g_wxDrift += 0.4f * dt;
        if (g_wxDrift > 0.2f)
        {
            if (g_wxDrift > 1.0f) g_wxDrift = 1.0f;
            const float m = g_wxDrift;
            if (pr.densityRange > 0.0f) { const float t = WxSign() * pr.densityRange + pr.count; g_wxDensity += (t - g_wxDensity) * m; }
            for (WxPart& p : g_wx)
            {
                if (pr.velRange > 0.0f) { p.vx += (pr.velRange * WxSign() - p.vx) * m; p.vy += (pr.velRange * WxSign() - p.vy) * m; p.vz += (pr.velRange * WxSign() - p.vz) * m; }
                if (pr.alphaMax > pr.alphaMin) { const float t = (pr.alphaMax - pr.alphaMin) * (WxSign() > 0 ? 1.0f : 0.0f) + pr.alphaMin; p.a += (t - p.a) * m; }
                if (!pr.streaks && pr.rotRange > 0.0f) { const float t = ((WxSign() > 0 ? 1.0f : 0.0f) - 0.5f) * pr.rotRange + pr.rotMean; p.rr += (t - p.rr) * m; }
            }
            g_wxDrift -= 0.2f;
        }
        const float st = BI * dt;
        const float ox = g_windVel[0] * st + 1000.0f, oy = -pr.vel * st + 1000.0f, oz = g_windVel[1] * st + 1000.0f;
        for (WxPart& p : g_wx)
        {
            p.px += p.vx * st + ox; p.py += p.vy * st + oy; p.pz += p.vz * st + oz;
            p.px -= (float)(int)p.px; p.py -= (float)(int)p.py; p.pz -= (float)(int)p.pz;
            if (!pr.streaks) { p.rot += p.rr * dt; p.rot -= floorf(p.rot); }
        }
    }
    static Vector3 s_prevCam; static bool s_prevOk = false;
    Vector3 camVel(0, 0, 0);
    if (s_prevOk && dt > 0.0f) camVel = Vector3((camPos.m_X - s_prevCam.m_X) / dt, (camPos.m_Y - s_prevCam.m_Y) / dt, (camPos.m_Z - s_prevCam.m_Z) / dt);
    if (camVel.m_X * camVel.m_X + camVel.m_Y * camVel.m_Y + camVel.m_Z * camVel.m_Z > 2500.0f) camVel = Vector3(0, 0, 0);
    s_prevCam = camPos; s_prevOk = true;
    const float rx = view[0], ry = view[4], rz = view[8], ux = view[1], uy = view[5], uz = view[9];
    const float fx = -view[2], fy = -view[6], fz = -view[10];
    const int n = std::max(0, std::min(MAXP, (int)ceilf(g_wxDensity)));
    if (n == 0) return;
    static std::vector<float> s_xyz, s_uv; static std::vector<uint8_t> s_rgba[4];
    const uint8_t cr = (uint8_t)(pr.col[0] * 255.0f), cg = (uint8_t)(pr.col[1] * 255.0f), cb = (uint8_t)(pr.col[2] * 255.0f);
    const float hb = -0.5f * B;
    int vpp;
    if (pr.streaks)
    {
        vpp = 2;
        Vector3 cv = camVel;
        if (pr.camCross != 1.0f || pr.camAxial != 1.0f)
        {
            const float lx = cv.m_X * rx + cv.m_Y * ry + cv.m_Z * rz, ly = cv.m_X * ux + cv.m_Y * uy + cv.m_Z * uz, lz = cv.m_X * fx + cv.m_Y * fy + cv.m_Z * fz;
            const float sx = lx * pr.camCross, sy = ly * pr.camCross, sz = lz * pr.camAxial;
            cv = Vector3(sx * rx + sy * ux + sz * fx, sx * ry + sy * uy + sz * fy, sx * rz + sy * uz + sz * fz);
        }
        const float sc = -pr.streakTime;
        float sx = (g_windVel[0] - cv.m_X) * sc, sy = sc * (-pr.vel - cv.m_Y), sz = sc * (g_windVel[1] - cv.m_Z);
        const float l2 = sx * sx + sy * sy + sz * sz;
        if (l2 > B * B) { const float r = B / sqrtf(l2); sx *= r; sy *= r; sz *= r; }
        s_xyz.resize((size_t)n * 6);
        for (int k = 0; k < 4; ++k) s_rgba[k].resize((size_t)n * 8);
        for (int i = 0; i < n; ++i)
        {
            const WxPart& p = g_wx[(size_t)i];
            const float hx = hb + p.px * B, hy = hb + p.py * B, hz = hb + p.pz * B;
            float* v = &s_xyz[(size_t)i * 6];
            v[0] = hx; v[1] = hy; v[2] = hz;
            v[3] = hx + sx + p.vx * sc; v[4] = hy + sy + p.vy * sc; v[5] = hz + sz + p.vz * sc;
            for (int k = 0; k < 4; ++k)
            {
                uint8_t* c = &s_rgba[k][(size_t)i * 8];
                const float f = (4 - k) / 4.0f;
                c[0] = cr; c[1] = cg; c[2] = cb; c[3] = (uint8_t)fminf(255.0f, p.a * pr.colA * f * 255.0f);
                c[4] = cr; c[5] = cg; c[6] = cb; c[7] = 0;
            }
        }
    }
    else
    {
        vpp = 6;
        s_xyz.resize((size_t)n * 18); s_uv.resize((size_t)n * 12);
        for (int k = 0; k < 4; ++k) s_rgba[k].resize((size_t)n * 24);
        static const int tri[6] = { 0, 1, 3, 1, 2, 3 };
        static const float U[4][2] = { { 1, 1 }, { 0, 1 }, { 0, 0 }, { 1, 0 } };
        for (int i = 0; i < n; ++i)
        {
            const WxPart& p = g_wx[(size_t)i];
            const float cx = hb + p.px * B, cy = hb + p.py * B, cz = hb + p.pz * B;
            const float sn = sinf(p.rot * 6.2831855f), cs = cosf(p.rot * 6.2831855f);
            const float A = (cs + sn) * pr.size, Bb = (sn - cs) * pr.size, C = (cs - sn) * pr.size;
            const float da[3] = { Bb * rx + A * ux, Bb * ry + A * uy, Bb * rz + A * uz };
            const float db[3] = { A * rx + C * ux, A * ry + C * uy, A * rz + C * uz };
            const float P[4][3] = { { cx - da[0], cy - da[1], cz - da[2] }, { cx - db[0], cy - db[1], cz - db[2] },
                                    { cx + da[0], cy + da[1], cz + da[2] }, { cx + db[0], cy + db[1], cz + db[2] } };
            for (int t = 0; t < 6; ++t)
            {
                const int q = tri[t]; const size_t o = (size_t)i * 6 + t;
                s_xyz[o * 3] = P[q][0]; s_xyz[o * 3 + 1] = P[q][1]; s_xyz[o * 3 + 2] = P[q][2];
                s_uv[o * 2] = U[q][0]; s_uv[o * 2 + 1] = U[q][1];
                for (int k = 0; k < 4; ++k)
                {
                    uint8_t* c = &s_rgba[k][o * 4];
                    c[0] = cr; c[1] = cg; c[2] = cb; c[3] = (uint8_t)fminf(255.0f, p.a * pr.colA * ((4 - k) / 4.0f) * 255.0f);
                }
            }
        }
    }
    const float R = pr.range, fadeStart = R * 0.66f;
    const float half = 0.5f * B, cellRad = half * 1.7320508f;
    const int i0 = (int)floorf((camPos.m_X - R) * BI), i1 = (int)floorf((camPos.m_X + R) * BI);
    const int j0 = (int)floorf((camPos.m_Y - R) * BI), j1 = (int)floorf((camPos.m_Y + R) * BI);
    const int k0 = (int)floorf((camPos.m_Z - R) * BI), k1 = (int)floorf((camPos.m_Z + R) * BI);
    if (pr.streaks) { ApplyPass(PASS_FOG_CLOUD); glDisable(GL_TEXTURE_2D); }
    else { ApplyPass(PASS_FOG_CLOUD); glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, pr.texId); }
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
    if (!pr.streaks) glEnableClientState(GL_TEXTURE_COORD_ARRAY); else glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, s_xyz.data());
    if (!pr.streaks) glTexCoordPointer(2, GL_FLOAT, 0, s_uv.data());
    glMatrixMode(GL_MODELVIEW);
    int cells = 0, lastBucket = -1;
    static uint32_t s_wxLog = 0;
    for (int j = j0; j <= j1; ++j)
    for (int i = i0; i <= i1; ++i)
    for (int k = k0; k <= k1; ++k)
    {
        if (cells >= 96) break;
        const float ccx = (i + 0.5f) * B, ccy = (j + 0.5f) * B, ccz = (k + 0.5f) * B;
        const float dx = ccx - camPos.m_X, dy = ccy - camPos.m_Y, dz = ccz - camPos.m_Z;
        const float depth = dx * fx + dy * fy + dz * fz;
        if (depth >= R + cellRad || depth < -cellRad) continue;
        const float dl = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dl > cellRad && acosf(fmaxf(-1.0f, fminf(1.0f, depth / dl))) > 0.80f + asinf(fminf(1.0f, cellRad / dl))) continue;
        if (!g_rainShadows.empty() && WxInShadow(Vector3(ccx, ccy, ccz), half)) continue;
        const float fa = depth <= fadeStart ? 1.0f : fmaxf(0.0f, (R - depth) / (R - fadeStart));
        if (fa <= 0.02f) continue;
        const int bucket = fa > 0.875f ? 0 : fa > 0.625f ? 1 : fa > 0.375f ? 2 : 3;
        if (bucket != lastBucket) { glColorPointer(4, GL_UNSIGNED_BYTE, 0, s_rgba[bucket].data()); lastBucket = bucket; }
        glPushMatrix(); glTranslatef(ccx, ccy, ccz);
        glDrawArrays(pr.streaks ? GL_LINES : GL_TRIANGLES, 0, n * vpp);
        glPopMatrix();
        ++cells;
    }
    if (++s_wxLog == 120)
        checkpointf("WEATHER draw: %s, %d particle(s) per cell, %d cell(s), cam (%.1f %.1f %.1f), wind %.2f %.2f, rain shadows %u | ground effects: %u spawns of %u tries, %u no surface, %u in a rain shadow",
                    pr.streaks ? "streaks" : "quads", n, cells, camPos.m_X, camPos.m_Y, camPos.m_Z, g_windVel[0], g_windVel[1], (unsigned)g_rainShadows.size(),
                    s_splashTotal, s_splashTries, s_splashNoSurf, s_splashShadow);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
    if (!pr.groundFx.empty() && dt > 0.0f)
    {
        static float s_gt = 0.0f; static uint32_t s_gh = 0;
        const float reach = pr.groundSpread + 3.0f;
        const float cx = camPos.m_X + fx * reach, cz = camPos.m_Z + fz * reach;
        const float sxw = reach * 0.577f, uyw = reach * 0.433f;
        float mnx = camPos.m_X, mxx = camPos.m_X, mnz = camPos.m_Z, mxz = camPos.m_Z;
        for (int a = -1; a <= 1; a += 2) for (int b = -1; b <= 1; b += 2)
        {
            const float px = cx + a * sxw * rx + b * uyw * ux, pz = cz + a * sxw * rz + b * uyw * uz;
            mnx = fminf(mnx, px); mxx = fmaxf(mxx, px); mnz = fminf(mnz, pz); mxz = fmaxf(mxz, pz);
        }
        const float dens = pr.groundPerSec / (pr.groundSpread * pr.groundSpread * 0.65f);
        const float area = (mxx - mnx) * (mxz - mnz);
        if (area > 1.0f && dens > 0.0f)        {
            const float interval = 1.0f / (area * dens);
            int spawned = 0;
            for (s_gt += dt; s_gt > interval; s_gt -= interval)
            {
                if (++spawned > 6) { s_gt = 0.0f; break; }
                Vector3 at(mnx + WxRnd() * (mxx - mnx), camPos.m_Y, mnz + WxRnd() * (mxz - mnz));
                ++s_splashTries;
                float top = at.m_Y + 50.0f, surf = -1e30f;
                if (SplashTerrainOnlyToken())
                {
                    float gy = 0.0f; Vector3 gn;
                    if (g_rscTerrain != nullptr && GetTerrainHeightAt(*g_rscTerrain, at.m_X, at.m_Z, gy, gn, s_gh)) surf = gy;
                }
                else
                {
                    float hd = 0.0f; Vector3 hp;
                    if (FireRayHitTest(Vector3(at.m_X, top, at.m_Z), Vector3(0.0f, -1.0f, 0.0f), 100.0f,
                                       uniqueModels, placed, hd, hp, SIZE_MAX, true))
                        surf = top - hd;
                    if (surf < -1e29f)
                    {
                        Vector3 gn; float gy = 0.0f;
                        for (float y = top; y > top - 100.0f && surf < -1e29f; y -= 8.0f)
                            if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, at.m_X, y, at.m_Z, s_gh, gy, gn)
                                && gy <= y + 1.8f && gy >= y - 8.0f) surf = gy;
                    }
                    if (s_splashNoSurf < 3)
                        checkpointf("WEATHER splash probe: at (%.1f %.1f) from y %.1f -> ray %d surf %.1f (cam y %.1f, terrain %d, placed %u)",
                                    at.m_X, at.m_Z, top, surf > -1e29f ? 1 : 0, surf, camPos.m_Y, g_rscTerrain ? 1 : 0, (unsigned)placed.size());
                }
                if (surf < -1e29f) { ++s_splashNoSurf; if (s_splashNoSurf <= 3) checkpointf("WEATHER splash probe: no surface under (%.1f %.1f %.1f) ray from y %.1f, terrain %d", at.m_X, at.m_Y, at.m_Z, top, g_rscTerrain ? 1 : 0); continue; }
                at.m_Y = surf;
                if (WxInShadow(at, 1.0f)) { ++s_splashShadow; continue; }
                SpawnEffect(pr.groundFx, at, 48);
                ++s_splashTotal;
            }
        }
    }
}
static void DrawPrecipitationOld(float dt, const Vector3& camPos, const float view[16])
{
    PrecipFx& pr = g_precip;
    if (!pr.on || pr.count <= 0 || pr.range <= 0.0f || (g_dbgSkip & 256)) return;
    if (pr.texId == 0) pr.texId = LvlTex(pr.tex.c_str());
    if (pr.texId == 0) return;
    if ((int)g_precipParts.size() != pr.count) g_precipParts.assign((size_t)pr.count, PrecipParticle());
    static uint32_t rng = 0x51ed270bu;
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f; };
    const float R = pr.range;
    const float rx = view[0], ry = view[4], rz = view[8], ux = view[1], uy = view[5], uz = view[9];
    const float fx = -view[2], fy = -view[6], fz = -view[10];
    const int MAXQ = 2048;
    static float s_xyz[MAXQ * 6 * 3], s_uv[MAXQ * 6 * 2];
    static uint8_t s_rgba[MAXQ * 6 * 4];
    int n = 0;
    auto wrapLocal = [&](float& v) { v = fmodf(v, R); if (v < 0.0f) v += R; };
    for (PrecipParticle& p : g_precipParts)
    {
        if (!p.live)
        {
            p.x = rnd() * R; p.y = rnd() * R; p.z = rnd() * R;
            p.vx = (rnd() * 2.0f - 1.0f) * pr.velRange; p.vz = (rnd() * 2.0f - 1.0f) * pr.velRange;
            p.vy = -pr.vel + (rnd() * 2.0f - 1.0f) * pr.velRange;
            p.a = pr.alphaMin + rnd() * (pr.alphaMax - pr.alphaMin);
            p.ang = rnd() * 6.2831853f; p.spin = (rnd() * 2.0f - 1.0f) * pr.rotRange;
            p.live = true;
        }
        p.x += p.vx * dt; p.y += p.vy * dt; p.z += p.vz * dt; p.ang += p.spin * dt;
        wrapLocal(p.x); wrapLocal(p.y); wrapLocal(p.z);
    }
    const float bx0 = floorf(camPos.m_X / R) * R, by0 = floorf(camPos.m_Y / R) * R, bz0 = floorf(camPos.m_Z / R) * R;
    const float maxD2 = (1.5f * R) * (1.5f * R);
    static const int tri[6] = { 0, 1, 2, 0, 2, 3 };
    const float tu[4] = { 0, 1, 1, 0 }, tv[4] = { 1, 1, 0, 0 };
    for (int ti = -1; ti <= 1 && n < MAXQ; ++ti)
    for (int tj = -1; tj <= 1 && n < MAXQ; ++tj)
    for (int tk = -1; tk <= 1 && n < MAXQ; ++tk)
    for (const PrecipParticle& p : g_precipParts)
    {
        if (n >= MAXQ) break;
        const float wx = bx0 + ti * R + p.x, wy = by0 + tj * R + p.y, wz = bz0 + tk * R + p.z;
        const float dx = wx - camPos.m_X, dy = wy - camPos.m_Y, dz = wz - camPos.m_Z;
        if (dx * dx + dy * dy + dz * dz > maxD2 || dx * fx + dy * fy + dz * fz < 0.2f) continue;
        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        const float h = pr.size * dist * 0.5f, ca = cosf(p.ang) * h, sa = sinf(p.ang) * h;
        const float cx[4] = { -ca + sa, ca + sa, ca - sa, -ca - sa }, cy[4] = { -sa - ca, sa - ca, sa + ca, -sa + ca };
        const uint8_t c8[4] = { (uint8_t)(pr.col[0] * 255.0f), (uint8_t)(pr.col[1] * 255.0f), (uint8_t)(pr.col[2] * 255.0f), (uint8_t)(fminf(1.0f, p.a) * 255.0f) };
        for (int t = 0; t < 6; ++t)
        {
            const int k = tri[t], o = n * 6 + t;
            s_xyz[o * 3] = wx + rx * cx[k] + ux * cy[k]; s_xyz[o * 3 + 1] = wy + ry * cx[k] + uy * cy[k]; s_xyz[o * 3 + 2] = wz + rz * cx[k] + uz * cy[k];
            s_uv[o * 2] = tu[k]; s_uv[o * 2 + 1] = tv[k];
            memcpy(&s_rgba[o * 4], c8, 4);
        }
        ++n;
    }
    if (n == 0) return;
    ApplyPass(PASS_FOG_CLOUD);
    if (pr.texId != 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, pr.texId); } else glDisable(GL_TEXTURE_2D);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, s_xyz);
    glTexCoordPointer(2, GL_FLOAT, 0, s_uv);
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, s_rgba);
    glDrawArrays(GL_TRIANGLES, 0, n * 6);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
}

