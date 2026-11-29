
#include "port_state.h"
#include "ai_aim.h"

const char* const kDifficultyName[4] = { "?", "(1: not offered)", "Normal", "Elite" };
AimBubble g_playerBubble;
uint32_t g_bubbleDiagShots = 0;
uint32_t g_smpShotsAtPlayer = 0, g_smpHitsOnPlayer = 0;
uint32_t g_cisInfShotsAtPlayer = 0;
float g_bubbleDiagOffSum = 0.0f;
bool g_dodgeBubOld = false;

float BubbleSkillF(bool ownerOnPlayerTeam)
{
    return AiFloatSkill(!ownerOnPlayerTeam);
}
static inline float BubbleLerp(float a, float b, float f) { return (b - a) * f + a; }

static void BubbleAdd(AimBubble& b, float a, float skillF)
{
    if (a > 0.0f) { if (a > b.budget) a = b.budget; b.budget -= a; }
    b.scale += a;
    const float minScale = fmaxf(0.0f, BubbleLerp(1.6f, 0.4f, skillF));
    if (b.scale < minScale) b.scale = minScale;
    else if (b.scale > 2.0f) b.scale = 2.0f;
}

void BubbleEvent(AimBubble& b, int ev, float skillF)
{
    static const float kAmount[5] = { 2.0f, 2.0f, 1.0f, 5.0f, 5.0f };
    if (ev >= 0 && ev < 5) BubbleAdd(b, kAmount[ev], skillF);
}

static float BubbleRand01() { return (float)rand() / (float)RAND_MAX; }

void BubbleUpdate(AimBubble& b, const Vector3& pos, float maxSpeed, float dt, float skillF, float width, bool flyer)
{
    if (dt <= 0.0f) return;
    const float rate = BubbleLerp(-0.1f, -1.1f, skillF) * dt;
    BubbleAdd(b, rate, skillF);
    b.budget = fminf(5.0f, fmaxf(0.0f, b.budget - rate * 0.5f));
    const float vmax = fmaxf(maxSpeed, 0.1f);
    float moved = 0.0f;
    if (b.havePrev)
    {
        const float dx = pos.m_X - b.prev.m_X, dy = pos.m_Y - b.prev.m_Y, dz = pos.m_Z - b.prev.m_Z;
        moved = sqrtf(dx * dx + dy * dy + dz * dz);
        if (moved > 20.0f) moved = 0.0f;
    }

    const Vector3 prevPos = b.prev;
    const bool hadPrev = b.havePrev;
    b.prev = pos; b.havePrev = true;
    if (flyer && !g_dodgeBubOld)
    {
        if (hadPrev && moved > 0.0f && dt > 0.0f)
        {
            const Vector3 v((pos.m_X - prevPos.m_X) / dt, (pos.m_Y - prevPos.m_Y) / dt, (pos.m_Z - prevPos.m_Z) / dt);
            if (b.haveVel)
            {
                const float dx = v.m_X - b.prevVel.m_X, dy = v.m_Y - b.prevVel.m_Y, dz = v.m_Z - b.prevVel.m_Z;
                BubbleAdd(b, sqrtf(dx * dx + dy * dy + dz * dz) * 0.455f / vmax, skillF);
            }
            b.prevVel = v; b.haveVel = true;
        }
        else b.haveVel = false;
    }
    else BubbleAdd(b, moved / vmax * 0.455f, skillF);
    b.speed = moved / dt;

    float rx = BubbleRand01() * 2.0f - 1.0f, ry = BubbleRand01() * 2.0f - 1.0f, rz = BubbleRand01() * 2.0f - 1.0f;
    b.ax += rx; b.ay += ry; b.az += rz;
    float al = sqrtf(b.ax * b.ax + b.ay * b.ay + b.az * b.az);
    if (al < 1e-4f) { b.ax = 1.0f; b.ay = 0.0f; b.az = 0.0f; al = 1.0f; }
    b.ax /= al; b.ay /= al; b.az /= al;
    const float th = 2.0f * dt, c = cosf(th), s = sinf(th);
    const float kd = b.ax * b.ux + b.ay * b.uy + b.az * b.uz;
    const float cx = b.ay * b.uz - b.az * b.uy, cy = b.az * b.ux - b.ax * b.uz, cz = b.ax * b.uy - b.ay * b.ux;
    b.ux = b.ux * c + cx * s + b.ax * kd * (1.0f - c);
    b.uy = b.uy * c + cy * s + b.ay * kd * (1.0f - c);
    b.uz = b.uz * c + cz * s + b.az * kd * (1.0f - c);
    const float ul = sqrtf(b.ux * b.ux + b.uy * b.uy + b.uz * b.uz);
    if (ul > 1e-4f) { b.ux /= ul; b.uy /= ul; b.uz /= ul; }

    const float maxSize = fmaxf(0.0f, (flyer && !g_flyBubbleOld) ? BubbleLerp(4.0f, 1.2f, skillF) : BubbleLerp(2.2f, 1.2f, skillF));
    const float s0 = fminf((b.speed / vmax * 0.6f + 1.0f) * b.scale, maxSize);
    b.size = s0 * width;
}

static Vector3 BubbleAimOffset(const AimBubble& b, const Vector3& eye, const Vector3& aim, float weaponMult)
{
    const float fx = aim.m_X - eye.m_X, fz = aim.m_Z - eye.m_Z;
    const float hl = sqrtf(fx * fx + fz * fz);
    if (hl < 1e-3f) return Vector3(0.0f, 0.0f, 0.0f);
    const float rx = -fz / hl, rz = fx / hl;
    const float lat = b.ux * b.size * weaponMult;
    float ver = b.uy * b.size * weaponMult;
    const float cap = 2.0f + BubbleRand01();
    ver = fmaxf(0.0f, fminf(cap, ver));
    return Vector3(rx * lat, ver, rz * lat);
}

Vector3 BubbleAimPointOffset(const AimBubble& b, const Vector3& eye, const Vector3& aim, float sizeMult, float distDiv, float clampK,
                                    bool targetCarriesHuman, bool shooterWithHuman)
{
    const float dx = aim.m_X - eye.m_X, dy = aim.m_Y - eye.m_Y, dz = aim.m_Z - eye.m_Z;
    const float k = retail_ai::BubbleK(sqrtf(dx * dx + dy * dy + dz * dz), distDiv, clampK, targetCarriesHuman, shooterWithHuman);
    if (k == 0.0f) return Vector3(0.0f, 0.0f, 0.0f);
    const Vector3 o = BubbleAimOffset(b, eye, aim, sizeMult);
    return Vector3(o.m_X * k, o.m_Y * k, o.m_Z * k);
}

std::vector<AIUnitState> g_aiUnits;
uint32_t g_faceFlipPair[16][16] = {};
uint32_t g_flip66By[8] = {};
uint32_t g_faceSnaps = 0, g_faceFlips = 0, g_faceFrames = 0, g_faceForeign = 0, g_faceAimReset = 0, g_faceSnapAim = 0;
uint32_t g_deadTgtSkipped = 0, g_deadTgtDropped = 0;

void AIBeginThrown(AIUnitState& au, const PlacedInstance& pi, const Vector3& push)
{
    const Vector3 fwd = QuatRotateVector(pi.rotation, Vector3(0.0f, 0.0f, 1.0f));
    au.thrown = true;
    au.thrownPhase = 1;
    au.thrownTimer = 0.0f;
    au.thrownFront = (push.m_X * fwd.m_X + push.m_Z * fwd.m_Z) >= 0.0f;
    au.thrownDir = ThrownDirFromPush(push, fwd);
    au.thrownSliding = false;
}

Vector3 AimDumbDown(Vector3& aim, Vector3& angVel, bool& on, const Vector3& want, float dt, float skillF, bool cannon)
{
    auto nrm = [](const Vector3& a) { const float l = sqrtf(a.m_X * a.m_X + a.m_Y * a.m_Y + a.m_Z * a.m_Z); return l > 1e-6f ? Vector3(a.m_X / l, a.m_Y / l, a.m_Z / l) : Vector3(0, 0, 1); };
    const Vector3 w = nrm(want);
    if (!on) { aim = w; angVel = Vector3(0, 0, 0); on = true; return aim; }
    float maxAcc = (14.0f - 0.8f) * skillF * skillF * skillF + 0.8f;
    float damp = (2.4f - 0.8f) * skillF + 0.8f;
    if (!cannon) { maxAcc *= 0.5f; damp *= 0.5f; }
    const float dot = aim.m_X * w.m_X + aim.m_Y * w.m_Y + aim.m_Z * w.m_Z;
    if (dot < 0.8660254f)
    {

        Vector3 perp(aim.m_X - w.m_X * dot, aim.m_Y - w.m_Y * dot, aim.m_Z - w.m_Z * dot);
        const float pl = sqrtf(perp.m_X * perp.m_X + perp.m_Y * perp.m_Y + perp.m_Z * perp.m_Z);
        if (pl > 1e-5f) { perp = Vector3(perp.m_X / pl, perp.m_Y / pl, perp.m_Z / pl); aim = nrm(Vector3(w.m_X * 0.8660254f + perp.m_X * 0.5f, w.m_Y * 0.8660254f + perp.m_Y * 0.5f, w.m_Z * 0.8660254f + perp.m_Z * 0.5f)); }
        else aim = w;
        angVel = Vector3(0, 0, 0);
    }
    if (dt > 0.0f)
    {
        const float inv = 1.0f / dt;
        const Vector3 vWant((w.m_X - aim.m_X) * inv, (w.m_Y - aim.m_Y) * inv, (w.m_Z - aim.m_Z) * inv);
        const Vector3 vAcc((vWant.m_X - angVel.m_X) * inv, (vWant.m_Y - angVel.m_Y) * inv, (vWant.m_Z - angVel.m_Z) * inv);
        const float acc = sqrtf(vAcc.m_X * vAcc.m_X + vAcc.m_Y * vAcc.m_Y + vAcc.m_Z * vAcc.m_Z);
        const float sc = (acc > maxAcc && acc > 1e-6f) ? maxAcc / acc : 1.0f;
        angVel = Vector3(angVel.m_X + (vAcc.m_X * sc - angVel.m_X * damp) * dt,
                         angVel.m_Y + (vAcc.m_Y * sc - angVel.m_Y * damp) * dt,
                         angVel.m_Z + (vAcc.m_Z * sc - angVel.m_Z * damp) * dt);
    }
    aim = nrm(Vector3(angVel.m_X * dt + aim.m_X, angVel.m_Y * dt + aim.m_Y, angVel.m_Z * dt + aim.m_Z));
    return aim;
}
