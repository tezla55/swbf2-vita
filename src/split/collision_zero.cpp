
#include "port_state.h"
#include "collision_zero.h"

static bool ClosestPointOnTriangleZeroOneSided(const Vector3& p,
    const Vector3& v0, const Vector3& v1in, const Vector3& v2in,
    float bailDistance, Vector3& out, Vector3& outNormal)
{
    const Vector3 e10 = Vec3Sub(v1in, v0);
    const Vector3 e21first = Vec3Sub(v2in, v1in);
    const Vector3 normal = Vec3Cross(e10, e21first);

    const Vector3 p10 = Vec3Sub(p, v0);
    const float dist = Vec3Dot(normal, p10);
    if (dist < 0.0f) return false;

    const float mag2 = Vec3Dot(normal, normal);
    if (mag2 < 1e-12f) return false;
    const float bail2 = bailDistance * bailDistance;
    if ((dist * dist) > (mag2 * bail2)) return false;

    outNormal = Vec3Scale(normal, 1.0f / sqrtf(mag2));

    const Vector3 pointOut = Vec3Sub(p, Vec3Scale(normal, dist / mag2));

    const Vector3 Out0 = Vec3Sub(pointOut, v0);
    Vector3 Out1 = Vec3Sub(pointOut, v1in);

    const float side01 =  Vec3Dot(e10, Out0);
    float side10 = -Vec3Dot(e10, Out1);
    if (side01 >= 0.0f && side10 >= 0.0f)
    {
        const Vector3 perpend10 = Vec3Cross(normal, e10);
        if (Vec3Dot(perpend10, Out0) < 0.0f)
        {
            const Vector3 q = Vec3Add(v0, Vec3Scale(e10, side01 / Vec3Dot(e10, e10)));
            const Vector3 vd = Vec3Sub(p, q);
            if (Vec3Dot(vd, vd) > bail2) return false;
            out = q; return true;
        }
    }

    const Vector3 ring[3] = { v0, v1in, v2in };
    Vector3 vPrev = v1in;
    for (int i = 1; i < 3; ++i)
    {
        const Vector3 vNext = ring[(i + 1) % 3];
        const Vector3 e21 = Vec3Sub(vNext, vPrev);
        const Vector3 Out2 = Vec3Sub(pointOut, vNext);
        const float side12 =  Vec3Dot(e21, Out1);
        const float side21 = -Vec3Dot(e21, Out2);
        if (side12 >= 0.0f && side21 >= 0.0f)
        {
            const Vector3 perpend21 = Vec3Cross(normal, e21);
            if (Vec3Dot(perpend21, Out1) < 0.0f)
            {
                const Vector3 q = Vec3Add(vPrev, Vec3Scale(e21, side12 / Vec3Dot(e21, e21)));
                const Vector3 vd = Vec3Sub(p, q);
                if (Vec3Dot(vd, vd) > bail2) return false;
                out = q; return true;
            }
        }
        if (side10 <= 0.0f && side12 <= 0.0f)
        {
            const Vector3 vd = Vec3Sub(p, vPrev);
            if (Vec3Dot(vd, vd) > bail2) return false;
            out = vPrev; return true;
        }
        vPrev = vNext; Out1 = Out2; side10 = side21;
    }

    if (side10 <= 0.0f && side01 <= 0.0f)
    {
        const Vector3 vd = Vec3Sub(p, v0);
        if (Vec3Dot(vd, vd) > bail2) return false;
        out = v0; return true;
    }

    out = pointOut;
    return true;
}

static bool ClosestPointOnTriangleZero(const Vector3& p,
    const Vector3& v0, const Vector3& v1, const Vector3& v2,
    float bailDistance, Vector3& out, Vector3& outNormal)
{
    if (ClosestPointOnTriangleZeroOneSided(p, v0, v1, v2, bailDistance, out, outNormal))
        return true;

    return ClosestPointOnTriangleZeroOneSided(p, v0, v2, v1, bailDistance, out, outNormal);
}

uint32_t g_fccCalls = 0, g_fccInstQueries = 0, g_fccTriVisits = 0;
std::vector<uint32_t> g_fccModelVisits;
const char* g_resolveCandidateName = nullptr;
bool FindClosestCollisionZero(const Vector3& pos, const Vector3& moveDir, float radius,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    size_t selfIndex, Vector3& outPoint, Vector3& outNormal,
    const std::vector<uint32_t>* candidates,
    float ignoreBelowWorldY)
{
    bool found = false;
    float bestDistSq = 0.0f;
    ++g_fccCalls;

    const size_t iterCount = candidates ? candidates->size() : placed.size();
    for (size_t iter = 0; iter < iterCount; ++iter)
    {
        const size_t placedI = candidates ? (size_t)(*candidates)[iter] : iter;
        if (placedI == selfIndex) continue;
        const PlacedInstance& pi = placed[placedI];
        if (pi.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        if (md.solidTris.empty() || md.solidGrid.empty()) continue;

        Vector3 rc = QuatRotateVector(pi.rotation, md.boundCenter);
        float bx = pi.position.m_X + rc.m_X, by = pi.position.m_Y + rc.m_Y, bz = pi.position.m_Z + rc.m_Z;
        float dx = bx - pos.m_X, dy = by - pos.m_Y, dz = bz - pos.m_Z;
        float reach = md.boundRadius + radius + 1.0f;
        if (dx * dx + dy * dy + dz * dz > reach * reach) continue;

        const Vector4 invRot(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
        const Vector3 localPos = QuatRotateVector(invRot,
            Vector3(pos.m_X - pi.position.m_X, pos.m_Y - pi.position.m_Y, pos.m_Z - pi.position.m_Z));
        const Vector3 localDir = QuatRotateVector(invRot, moveDir);

        const int32_t cx0 = (int32_t)floorf((localPos.m_X - radius) / SEGMENT_GRID_CELL);
        const int32_t cx1 = (int32_t)floorf((localPos.m_X + radius) / SEGMENT_GRID_CELL);
        const int32_t cz0 = (int32_t)floorf((localPos.m_Z - radius) / SEGMENT_GRID_CELL);
        const int32_t cz1 = (int32_t)floorf((localPos.m_Z + radius) / SEGMENT_GRID_CELL);
        ++g_fccInstQueries;
        for (int32_t gcz = cz0; gcz <= cz1; ++gcz)
        for (int32_t gcx = cx0; gcx <= cx1; ++gcx)
        {
            auto cellIt = md.solidGrid.find(PackGridCell(gcx, gcz));
            if (cellIt == md.solidGrid.end()) continue;
            g_fccTriVisits += (uint32_t)cellIt->second.size();
            if (g_fccModelVisits.size() > pi.modelIndex) g_fccModelVisits[pi.modelIndex] += (uint32_t)cellIt->second.size();
            for (uint32_t ti : cellIt->second)
            {
                const CollisionFloorTri& tri = md.solidTris[ti];

                const float tminX = fminf(tri.localA.m_X, fminf(tri.localB.m_X, tri.localC.m_X));
                if (localPos.m_X + radius < tminX) continue;
                const float tmaxX = fmaxf(tri.localA.m_X, fmaxf(tri.localB.m_X, tri.localC.m_X));
                if (localPos.m_X - radius > tmaxX) continue;
                const float tminZ = fminf(tri.localA.m_Z, fminf(tri.localB.m_Z, tri.localC.m_Z));
                if (localPos.m_Z + radius < tminZ) continue;
                const float tmaxZ = fmaxf(tri.localA.m_Z, fmaxf(tri.localB.m_Z, tri.localC.m_Z));
                if (localPos.m_Z - radius > tmaxZ) continue;
                const float tminY = fminf(tri.localA.m_Y, fminf(tri.localB.m_Y, tri.localC.m_Y));
                if (localPos.m_Y + radius < tminY) continue;
                const float tmaxY = fmaxf(tri.localA.m_Y, fmaxf(tri.localB.m_Y, tri.localC.m_Y));
                if (localPos.m_Y - radius > tmaxY) continue;
                Vector3 cp, n;
                if (!ClosestPointOnTriangleZero(localPos, tri.localA, tri.localB, tri.localC,
                                                radius, cp, n)) continue;
                const Vector3 d = Vec3Sub(cp, localPos);
                const float dsq = Vec3Dot(d, d);
                if (dsq >= radius * radius) continue;
                if (Vec3Dot(localDir, n) >= 0.0f) continue;
                if (ignoreBelowWorldY > -1e29f
                    && pi.position.m_Y + QuatRotateVector(pi.rotation, cp).m_Y < ignoreBelowWorldY) continue;
                if (found && dsq >= bestDistSq) continue;
                bestDistSq = dsq;
                found = true;
                outPoint = Vec3Add(pi.position, QuatRotateVector(pi.rotation, cp));
                outNormal = QuatRotateVector(pi.rotation, n);
                g_resolveCandidateName = md.debugName.c_str();
            }
        }
    }
    return found;
}

uint32_t g_resolveHits = 0;
Vector3 g_resolveFirstN(0.0f, 0.0f, 0.0f);
Vector3 g_resolveSumN(0.0f, 0.0f, 0.0f);
const char* g_resolveFirstName = "?";
bool g_resolveReverted = false;
uint32_t g_resolveAntiLock = 0;
PlayerMoveTrace g_pmt;
