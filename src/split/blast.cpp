
#include "port_state.h"
#include "blast.h"

static float Ps2TerrainBisect(const TerrainData& td, const Vector3& a, const Vector3& b, uint32_t& hint)
{
    Vector3 lo = a, hi = b;
    float f = 0.0f, h = 0.5f;
    for (int guard = 0; guard < 48; ++guard)
    {
        const float dx = hi.m_X - lo.m_X, dy = hi.m_Y - lo.m_Y, dz = hi.m_Z - lo.m_Z;
        if (dx * dx + dy * dy + dz * dz <= 0.01f) break;
        const Vector3 mid((lo.m_X + hi.m_X) * 0.5f, (lo.m_Y + hi.m_Y) * 0.5f, (lo.m_Z + hi.m_Z) * 0.5f);
        float gh = 0.0f; Vector3 gn;
        const bool ok = GetTerrainHeightAt(td, mid.m_X, mid.m_Z, gh, gn, hint);
        const float e = ok ? (gh - mid.m_Y) : -1.0e9f;
        if (e > 0.1f) hi = mid;
        else if (e >= -0.1f) break;
        else { f += h; lo = mid; }
        h *= 0.5f;
    }
    return f + h;
}
static float Ps2TerrainRayRec(const TerrainData& td, const Vector3& start, const Vector3& end,
                              bool& flag, uint32_t& hint)
{
    const float dx = end.m_X - start.m_X, dz = end.m_Z - start.m_Z;
    if (dx * dx + dz * dz > 9.0f)
    {
        const Vector3 mid((start.m_X + end.m_X) * 0.5f, (start.m_Y + end.m_Y) * 0.5f, (start.m_Z + end.m_Z) * 0.5f);
        const float f0 = Ps2TerrainRayRec(td, start, mid, flag, hint);
        if (f0 < 1.0f) return f0 * 0.5f;
        const float f1 = Ps2TerrainRayRec(td, mid, end, flag, hint);
        return f1 * 0.5f + 0.5f;
    }
    float gh = 0.0f; Vector3 gn;
    const bool endOk = GetTerrainHeightAt(td, end.m_X, end.m_Z, gh, gn, hint);
    const bool endUnder = endOk && (end.m_Y <= gh);
    if (endUnder && flag) return Ps2TerrainBisect(td, start, end, hint);

    flag = !endUnder;
    return 1.0f;
}

static float Ps2TerrainRayF(const TerrainData& td, const Vector3& start, const Vector3& end, uint32_t& hint)
{
    const float dx = end.m_X - start.m_X, dz = end.m_Z - start.m_Z;
    if (fabsf(dx) < 0.001f && fabsf(dz) < 0.001f)
    {
        float gh = 0.0f; Vector3 gn;
        if (!GetTerrainHeightAt(td, start.m_X, start.m_Z, gh, gn, hint)) return 1.0f;
        if (start.m_Y <= gh) return 1.0f;
        const float dy = end.m_Y - start.m_Y;
        if (fabsf(dy) < 1.0e-6f) return 1.0f;
        return (gh - start.m_Y) / dy;
    }
    bool flag = true;
    { float gh = 0.0f; Vector3 gn; if (GetTerrainHeightAt(td, start.m_X, start.m_Z, gh, gn, hint) && start.m_Y <= gh) flag = false; }
    return Ps2TerrainRayRec(td, start, end, flag, hint);
}

float Ps2TerrainImpactDist(const Vector3& prev, const Vector3& next, const Vector3& dir,
                                  float segLen, const TerrainData& td, uint32_t& hint)
{
    const Vector3 rayStart(prev.m_X - dir.m_X * 0.1f, prev.m_Y - dir.m_Y * 0.1f, prev.m_Z - dir.m_Z * 0.1f);
    const float rayLen = segLen + 0.2f;
    const Vector3 rayEnd(rayStart.m_X + dir.m_X * rayLen, rayStart.m_Y + dir.m_Y * rayLen, rayStart.m_Z + dir.m_Z * rayLen);
    const float f = Ps2TerrainRayF(td, rayStart, rayEnd, hint);
    if (!(f < 1.0f)) return -1.0f;
    const float d = f * rayLen - 0.1f;
    if (d < 0.0f) return 0.0f;
    if (d > segLen) return segLen;
    return d;
}

std::vector<BlastFlash> g_blastFlashes;

BlastEffect EvaluateBlastAt(const Vector3& centre, const WeaponStats& wpn,
                                   const RealExplosion& rx, const Vector3& targetPos,
                                   bool targetIsDroid, bool targetIsDead)
{
    BlastEffect out;
    const float dx = targetPos.m_X - centre.m_X;
    const float dy = (targetPos.m_Y + 0.9f) - centre.m_Y;
    const float dz = targetPos.m_Z - centre.m_Z;
    const float d = sqrtf(dx * dx + dy * dy + dz * dz);

    const float dt = RealExplosionFalloff(d, wpn.explRadiusInner, wpn.explRadiusOuter);
    if (dt > 0.0f)
    {
        const float scale = targetIsDroid ? wpn.explDroidScale : wpn.explPersonScale;
        out.damage = wpn.explDamage * dt * scale;
        out.hit = true;
    }

    const float pushInner = rx.valid ? rx.pushRadiusInner : 0.0f;
    const float pushOuter = rx.valid ? rx.pushRadiusOuter : wpn.explPushRadius;

    const bool pushAllowed = !(rx.valid && rx.pushDeadOnly && !targetIsDead);
    if (wpn.explPush > 0.0f && pushOuter > 0.0f && d < pushOuter && pushAllowed)
    {
        const float pt = RealExplosionFalloff(d, pushInner, pushOuter);
        if (pt > 0.0f)
        {
            float nx = dx, ny = dy, nz = dz;
            const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl > 0.001f) { nx /= nl; ny /= nl; nz /= nl; }
            else             { nx = 0.0f; ny = 1.0f; nz = 0.0f; }

            out.push = Vector3(nx * wpn.explPush * pt,
                               (ny * 0.5f + 0.4f) * wpn.explPush * pt,
                               nz * wpn.explPush * pt);
            out.hit = true;
        }
    }
    return out;
}
