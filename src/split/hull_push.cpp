#include "port_state.h"
#include "collision_zero.h"
#include "ai_aim.h"
#include "hull_push.h"

Vector3 g_playerVehiclePush = Vector3(0.0f, 0.0f, 0.0f);
void PlayerHitMarker(int targetTeam, bool critical)
{
    { static int s_hmLog = 0; if (s_hmLog < 40) { ++s_hmLog; checkpointf("HITMARK team %d (player team %d) source \"%s\"", targetTeam, g_playerTeam, g_damageSource ? g_damageSource : "-"); } }
    if (JetRocketTrace())
        checkpointf("JETROCKET marker t=%.3f team=%d critical=%d source=\"%s\"",
                    MissionClockSec(), targetTeam, (int)critical, g_damageSource ? g_damageSource : "-");
    SetReticuleHitColorForTeam(targetTeam);
    if (critical) g_reticuleCritTimer = 0.600000f;
    else          g_reticuleHitTimer  = 0.330000f;
}

bool g_hullPushWallOld = false;
uint32_t g_hullPushWallStops = 0;

void UpdateVehicleContacts(float dt, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    static int s_spiderColOld = -1;
    if (s_spiderColOld < 0) s_spiderColOld = AutotestHas("spidercolold") ? 1 : 0;
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive || v.placedIndex >= placedRef.size()) continue;
        const float spd = sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
        if (spd < 0.3f && v.pilot == -1) continue;
        const PlacedInstance& vpi = placedRef[v.placedIndex];
        if (vpi.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[vpi.modelIndex];
        const Vector3 c0 = QuatRotateVector(vpi.rotation, md.boundCenter);
        const float cx = vpi.position.m_X + c0.m_X, cz = vpi.position.m_Z + c0.m_Z, cy = vpi.position.m_Y;
        const float R = md.boundRadius * 0.6f + 0.4f;
        const bool hasHullBody = !md.solidTris.empty() && !s_spiderColOld;
        auto contact = [&](Vector3& pos, bool enemy, float& outDamage, Vector3& outFling) -> bool {
            float nx = 0.0f, nz = 0.0f, vn = 0.0f, pen = 0.0f;
            Vector3 want = pos;
            if (hasHullBody)
            {
                if (fabsf(pos.m_Y - (cy + 2.0f)) > 8.0f) return false;
                const float ys[2] = { 0.57f, 1.48f };
                Vector3 bn; float best = 0.0f; bool hit = false;
                for (int s = 0; s < 2; ++s)
                {
                    Vector3 nn; float dd = 0.0f;
                    if (DeepestVehicleContact((int)vi, Vector3(pos.m_X, pos.m_Y + ys[s], pos.m_Z), 0.57f, nn, dd) && dd > best)
                    { best = dd; bn = nn; hit = true; }
                }
                if (!hit) return false;
                if (bn.m_Y > 0.6f) return false;
                const float hl = sqrtf(bn.m_X * bn.m_X + bn.m_Z * bn.m_Z);
                if (hl < 1e-3f) return false;
                nx = bn.m_X / hl; nz = bn.m_Z / hl; pen = best;
                want = Vector3(pos.m_X + nx * pen, pos.m_Y, pos.m_Z + nz * pen);
            }
            else
            {
                float dx = pos.m_X - cx, dz = pos.m_Z - cz;
                if (fabsf(pos.m_Y - cy) > 3.0f) return false;
                float d = sqrtf(dx * dx + dz * dz);
                if (d >= R) return false;
                if (d < 0.01f) { dx = 1.0f; dz = 0.0f; d = 1.0f; }
                nx = dx / d; nz = dz / d; pen = R - d;
                want = Vector3(cx + nx * R, pos.m_Y, cz + nz * R);
            }
            vn = v.driveVelX * nx + v.driveVelZ * nz;
            {
                const float mx = want.m_X - pos.m_X, mz = want.m_Z - pos.m_Z, ml = sqrtf(mx * mx + mz * mz);
                if (ml > 1e-3f)
                {
                    const Vector3 o(pos.m_X, pos.m_Y + 1.0f, pos.m_Z), dir(mx / ml, 0.0f, mz / ml);
                    float hd = 0.0f; Vector3 hp;
                    if (FireRayHitTest(o, dir, ml + 0.3f, uniqueModels, placedRef, hd, hp, SIZE_MAX, true, nullptr,
                                       false,  true))
                    {
                        ++g_hullPushWallStops;
                        if (!g_hullPushWallOld)
                        {
                            const float ok = fmaxf(0.0f, hd - 0.3f);
                            want = Vector3(pos.m_X + dir.m_X * ok, pos.m_Y, pos.m_Z + dir.m_Z * ok);
                            if (vn > 0.0f) { VehicleState& mv = g_vehicles[vi]; mv.driveVelX -= nx * vn; mv.driveVelZ -= nz * vn; }
                        }
                    }
                }
            }
            pos.m_X = want.m_X; pos.m_Z = want.m_Z;
            outDamage = (enemy && vn > 7.5f) ? 1.0f * (vn - 7.5f) * (vn - 7.5f) : 0.0f;
            auto rdit = g_vehicleClassDefs.find(v.cls);
            const float topSpd = (rdit != g_vehicleClassDefs.end() && rdit->second.forwardSpeed > 0.1f) ? rdit->second.forwardSpeed : 9.0f;
            if (enemy && vn > 4.0f && vn > 0.5f * topSpd) outDamage = fmaxf(outDamage, 10000.0f);
            outFling = (vn > 3.0f) ? Vector3(nx * vn + v.driveVelX * 0.3f, 2.0f + vn * 0.3f, nz * vn + v.driveVelZ * 0.3f)
                                   : Vector3(0.0f, 0.0f, 0.0f);
            return true;
        };
        for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
        {
            AIUnitState& au = g_aiUnits[ui];
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size() || (int)ui == v.pilot) continue;
            PlacedInstance& upi = placedRef[au.placedIndex];
            if (upi.inVehicle || upi.team < 0) continue;
            float dmg = 0.0f; Vector3 fling;
            if (!contact(upi.position, upi.team != v.team, dmg, fling)) continue;
            if (fling.m_X != 0.0f || fling.m_Y != 0.0f || fling.m_Z != 0.0f)
            { au.pushVelX += fling.m_X; au.pushVelY += fling.m_Y; au.pushVelZ += fling.m_Z;
              if (PushThrows(au.pushVelX, au.pushVelY, au.pushVelZ)) AIBeginThrown(au, upi, fling); }
            if (dmg > 0.0f)
            {
                checkpointf("M440 vehicle #%u ran down AI unit %u: %.0f damage", (unsigned)vi, (unsigned)ui, dmg);
                if ((int)vi == g_playerVehicle) PlayerHitMarker(upi.team, dmg >= 1000.0f);
                g_damageSource = ((int)vi == g_playerVehicle) ? "player ram" : "vehicle ram";
                ApplyDamageToAIUnit(ui, dmg, placedRef);
                g_damageSource = nullptr;
            }
        }
        if (g_playerBlastPosValid && (int)vi != g_playerVehicle)
        {
            Vector3 pp = g_playerBlastPos;
            float dmg = 0.0f; Vector3 fling;
            if (contact(pp, v.team != g_playerTeamForScripts && v.pilot != -1, dmg, fling))
            {
                g_playerVehiclePush = Vector3(g_playerVehiclePush.m_X + pp.m_X - g_playerBlastPos.m_X, 0.0f,
                                              g_playerVehiclePush.m_Z + pp.m_Z - g_playerBlastPos.m_Z);
                g_playerBlastPushPending.m_X += fling.m_X; g_playerBlastPushPending.m_Y += fling.m_Y; g_playerBlastPushPending.m_Z += fling.m_Z;
                if (dmg > 0.0f) { g_playerBlastDamagePending += dmg; checkpointf("M440 vehicle #%u ran down the player: %.0f damage", (unsigned)vi, dmg); }
            }
        }
    }
    (void)dt;
    static float s_hpwT = 0.0f; s_hpwT += dt;
    if (s_hpwT >= 30.0f) { checkpointf("HULLPUSHWALL pushes into a wall in the last 30 s: %u (%s)", g_hullPushWallStops, g_hullPushWallOld ? "old: pushed through" : "stopped at the wall"); g_hullPushWallStops = 0; s_hpwT = 0.0f; }
}

bool g_vehCollOldDbg = false;
bool g_vehPerfOld = false;
bool g_vehCollDbg = false;
bool g_vehCollAiDbg = false;
bool g_vehCollAabbDbg = false;
bool g_walkNoRecDbg = false;
bool g_walkYieldDbg = false;
bool g_walkTurnClockDbg = false;
unsigned g_vehCollN = 0, g_vehCollWinN = 0;
unsigned g_vehCollPlayerHits = 0;
float g_vehCollPlayerDmg = 0.0f;
float g_vehCollDmg = 0.0f, g_vehCollWinDmg = 0.0f, g_vehCollWinT = 0.0f;

static bool VehCollBox(const VehicleState& v, const PlacedInstance& pi, const std::vector<ModelData>& models,
                       Vector3& c, Vector3 ax[3], float h[3], const ModelData** outMd = nullptr)
{
    const ModelData* md = nullptr;
    if (v.poseModel < models.size() && models[v.poseModel].collValid) md = &models[v.poseModel];
    else if (pi.modelIndex < models.size() && models[pi.modelIndex].collValid) md = &models[pi.modelIndex];
    Vector3 off, half;
    if (md != nullptr)
    {
        off = Vector3(md->collOffX, md->collOffY, md->collOffZ);
        half = Vector3(md->collHalfX, md->collHalfY, md->collHalfZ);
    }
    else
    {
        if (pi.modelIndex >= models.size() || models[pi.modelIndex].boundRadius <= 0.0f) return false;
        const ModelData& bm = models[pi.modelIndex];
        off = bm.boundCenter;
        half = Vector3(fmaxf(bm.boundHalfX, 0.3f), fmaxf(bm.boundHalfY, 0.3f), fmaxf(bm.boundHalfZ, 0.3f));
    }
    if (half.m_X < 0.05f) half.m_X = 0.05f;
    if (half.m_Y < 0.05f) half.m_Y = 0.05f;
    if (half.m_Z < 0.05f) half.m_Z = 0.05f;
    c = Vec3Add(pi.position, QuatRotateVector(pi.rotation, off));
    ax[0] = QuatRotateVector(pi.rotation, Vector3(1, 0, 0));
    ax[1] = QuatRotateVector(pi.rotation, Vector3(0, 1, 0));
    ax[2] = QuatRotateVector(pi.rotation, Vector3(0, 0, 1));
    h[0] = half.m_X; h[1] = half.m_Y; h[2] = half.m_Z;
    if (outMd) *outMd = md;
    return true;
}

static bool TriTouchObb(const Vector3& ta, const Vector3& tb, const Vector3& tc,
                        const Vector3& cl, const Vector3 bl[3], const float hb[3])
{
    float p[3][3];
    const Vector3* tv[3] = { &ta, &tb, &tc };
    for (int i = 0; i < 3; ++i)
    {
        const Vector3 d = Vec3Sub(*tv[i], cl);
        for (int j = 0; j < 3; ++j)
            p[i][j] = (j == 0) ? Vec3Dot(d, bl[0]) : (j == 1) ? Vec3Dot(d, bl[1]) : Vec3Dot(d, bl[2]);
    }
    for (int j = 0; j < 3; ++j)
    {
        float mn = p[0][j], mx = p[0][j];
        for (int i = 1; i < 3; ++i) { mn = fminf(mn, p[i][j]); mx = fmaxf(mx, p[i][j]); }
        if (mn > hb[j] || mx < -hb[j]) return false;
    }
    const float e0[3] = { p[1][0] - p[0][0], p[1][1] - p[0][1], p[1][2] - p[0][2] };
    const float e1[3] = { p[2][0] - p[0][0], p[2][1] - p[0][1], p[2][2] - p[0][2] };
    const float nrm[3] = { e0[1] * e1[2] - e0[2] * e1[1], e0[2] * e1[0] - e0[0] * e1[2], e0[0] * e1[1] - e0[1] * e1[0] };
    const float planeD = nrm[0] * p[0][0] + nrm[1] * p[0][1] + nrm[2] * p[0][2];
    const float planeR = hb[0] * fabsf(nrm[0]) + hb[1] * fabsf(nrm[1]) + hb[2] * fabsf(nrm[2]);
    if (fabsf(planeD) > planeR) return false;
    float ed[3][3] = { { e0[0], e0[1], e0[2] }, { p[2][0] - p[1][0], p[2][1] - p[1][1], p[2][2] - p[1][2] },
                       { p[0][0] - p[2][0], p[0][1] - p[2][1], p[0][2] - p[2][2] } };
    for (int e = 0; e < 3; ++e)
        for (int k = 0; k < 3; ++k)
        {
            float a[3];
            if (k == 0)      { a[0] = 0.0f;    a[1] = -ed[e][2]; a[2] = ed[e][1]; }
            else if (k == 1) { a[0] = ed[e][2]; a[1] = 0.0f;      a[2] = -ed[e][0]; }
            else             { a[0] = -ed[e][1]; a[1] = ed[e][0]; a[2] = 0.0f; }
            const float r = hb[0] * fabsf(a[0]) + hb[1] * fabsf(a[1]) + hb[2] * fabsf(a[2]);
            float mn = p[0][0] * a[0] + p[0][1] * a[1] + p[0][2] * a[2];
            float mx = mn;
            for (int i = 1; i < 3; ++i)
            {
                const float pr = p[i][0] * a[0] + p[i][1] * a[1] + p[i][2] * a[2];
                mn = fminf(mn, pr); mx = fmaxf(mx, pr);
            }
            if (mn > r || mx < -r) return false;
        }
    return true;
}

static bool CollTrisTouchBox(const ModelData& md, const PlacedInstance& pi, const Vector3 axa[3],
                             const Vector3& cb, const Vector3 axb[3], const float hb[3])
{
    const Vector3 d = Vec3Sub(cb, pi.position);
    const Vector3 cl(Vec3Dot(axa[0], d), Vec3Dot(axa[1], d), Vec3Dot(axa[2], d));
    Vector3 bl[3];
    for (int j = 0; j < 3; ++j)
        bl[j] = Vector3(Vec3Dot(axa[0], axb[j]), Vec3Dot(axa[1], axb[j]), Vec3Dot(axa[2], axb[j]));
    Vector3 rb(0.0f, 0.0f, 0.0f);
    for (int j = 0; j < 3; ++j)
    {
        rb.m_X += hb[j] * fabsf(bl[j].m_X);
        rb.m_Y += hb[j] * fabsf(bl[j].m_Y);
        rb.m_Z += hb[j] * fabsf(bl[j].m_Z);
    }
    for (const CollisionFloorTri& t : md.solidTris)
    {
        const float mnx = fminf(t.localA.m_X, fminf(t.localB.m_X, t.localC.m_X));
        const float mxx = fmaxf(t.localA.m_X, fmaxf(t.localB.m_X, t.localC.m_X));
        if (mnx > cl.m_X + rb.m_X || mxx < cl.m_X - rb.m_X) continue;
        const float mny = fminf(t.localA.m_Y, fminf(t.localB.m_Y, t.localC.m_Y));
        const float mxy = fmaxf(t.localA.m_Y, fmaxf(t.localB.m_Y, t.localC.m_Y));
        if (mny > cl.m_Y + rb.m_Y || mxy < cl.m_Y - rb.m_Y) continue;
        const float mnz = fminf(t.localA.m_Z, fminf(t.localB.m_Z, t.localC.m_Z));
        const float mxz = fmaxf(t.localA.m_Z, fmaxf(t.localB.m_Z, t.localC.m_Z));
        if (mnz > cl.m_Z + rb.m_Z || mxz < cl.m_Z - rb.m_Z) continue;
        if (g_vehCollAabbDbg)
        {
            const float hx = (mxx - mnx) * 0.5f, hy = (mxy - mny) * 0.5f, hz = (mxz - mnz) * 0.5f;
            bool separated = false;
            for (int j = 0; j < 3 && !separated; ++j)
            {
                const float ra = hx * fabsf(bl[j].m_X) + hy * fabsf(bl[j].m_Y) + hz * fabsf(bl[j].m_Z);
                if (fabsf(Vec3Dot(cl, bl[j])) > ra + hb[j]) separated = true;
            }
            if (!separated) return true;
        }
        else if (TriTouchObb(t.localA, t.localB, t.localC, cl, bl, hb)) return true;
    }
    return false;
}

static bool TriSetsTouch(const ModelData& mA, const PlacedInstance& piA, const Vector3 axa[3],
                         const ModelData& mB, const PlacedInstance& piB, const Vector3 axb[3])
{
    const Vector3 d = Vec3Sub(piB.position, piA.position);
    const Vector3 off(Vec3Dot(axa[0], d), Vec3Dot(axa[1], d), Vec3Dot(axa[2], d));
    Vector3 col[3];
    for (int j = 0; j < 3; ++j)
        col[j] = Vector3(Vec3Dot(axa[0], axb[j]), Vec3Dot(axa[1], axb[j]), Vec3Dot(axa[2], axb[j]));
    auto toA = [&](const Vector3& v) {
        return Vector3(off.m_X + col[0].m_X * v.m_X + col[1].m_X * v.m_Y + col[2].m_X * v.m_Z,
                       off.m_Y + col[0].m_Y * v.m_X + col[1].m_Y * v.m_Y + col[2].m_Y * v.m_Z,
                       off.m_Z + col[0].m_Z * v.m_X + col[1].m_Z * v.m_Y + col[2].m_Z * v.m_Z);
    };
    auto segTri = [](const Vector3& p, const Vector3& q, const Vector3& a, const Vector3& b, const Vector3& c) -> bool {
        const Vector3 n = Vec3Cross(Vec3Sub(b, a), Vec3Sub(c, a));
        const float dp = Vec3Dot(n, Vec3Sub(p, a)), dq = Vec3Dot(n, Vec3Sub(q, a));
        if ((dp > 0.0f && dq > 0.0f) || (dp < 0.0f && dq < 0.0f)) return false;
        const float den = dp - dq;
        if (fabsf(den) < 1e-9f) return false;
        const float t = dp / den;
        if (t < 0.0f || t > 1.0f) return false;
        const Vector3 x = Vec3Add(p, Vec3Scale(Vec3Sub(q, p), t));
        const float anx = fabsf(n.m_X), any = fabsf(n.m_Y), anz = fabsf(n.m_Z);
        auto cr = [](float ux, float uy, float vx, float vy) { return ux * vy - uy * vx; };
        float e = 0.0f; bool pos = false, neg = false;
        for (int k = 0; k < 3; ++k)
        {
            const Vector3& s0 = (k == 0) ? a : (k == 1) ? b : c;
            const Vector3& s1 = (k == 0) ? b : (k == 1) ? c : a;
            float u0, v0, u1, v1, ux, vx;
            if (anx >= any && anx >= anz)      { u0 = s0.m_Z; v0 = s0.m_Y; u1 = s1.m_Z; v1 = s1.m_Y; ux = x.m_Z; vx = x.m_Y; }
            else if (any >= anz)               { u0 = s0.m_X; v0 = s0.m_Z; u1 = s1.m_X; v1 = s1.m_Z; ux = x.m_X; vx = x.m_Z; }
            else                               { u0 = s0.m_X; v0 = s0.m_Y; u1 = s1.m_X; v1 = s1.m_Y; ux = x.m_X; vx = x.m_Y; }
            e = cr(u1 - u0, v1 - v0, ux - u0, vx - v0);
            if (e > 0.0f) pos = true; else if (e < 0.0f) neg = true;
        }
        return !(pos && neg);
    };
    struct TriA { Vector3 v0, v1, v2; float x0, x1, y0, y1, z0, z1; };
    auto boxOf = [](const Vector3& p, const Vector3& q, const Vector3& r, TriA& o) {
        o.v0 = p; o.v1 = q; o.v2 = r;
        o.x0 = fminf(p.m_X, fminf(q.m_X, r.m_X)); o.x1 = fmaxf(p.m_X, fmaxf(q.m_X, r.m_X));
        o.y0 = fminf(p.m_Y, fminf(q.m_Y, r.m_Y)); o.y1 = fmaxf(p.m_Y, fmaxf(q.m_Y, r.m_Y));
        o.z0 = fminf(p.m_Z, fminf(q.m_Z, r.m_Z)); o.z1 = fmaxf(p.m_Z, fmaxf(q.m_Z, r.m_Z));
    };
    auto overl = [](const TriA& a, const TriA& b) {
        return !(a.x0 > b.x1 || a.x1 < b.x0 || a.y0 > b.y1 || a.y1 < b.y0 || a.z0 > b.z1 || a.z1 < b.z0);
    };
    if (!g_vehPerfOld)
    {
        static std::vector<TriA> sa, sb; sa.clear(); sb.clear();
        TriA allA, allB; bool haveA = false, haveB = false;
        auto grow = [](TriA& all, bool& have, const TriA& t) {
            if (!have) { all = t; have = true; return; }
            all.x0 = fminf(all.x0, t.x0); all.x1 = fmaxf(all.x1, t.x1); all.y0 = fminf(all.y0, t.y0);
            all.y1 = fmaxf(all.y1, t.y1); all.z0 = fminf(all.z0, t.z0); all.z1 = fmaxf(all.z1, t.z1);
        };
        sa.reserve(mA.solidTris.size()); sb.reserve(mB.solidTris.size());
        for (const CollisionFloorTri& t : mA.solidTris) { TriA o; boxOf(t.localA, t.localB, t.localC, o); sa.push_back(o); grow(allA, haveA, o); }
        for (const CollisionFloorTri& s2 : mB.solidTris) { TriA o; boxOf(toA(s2.localA), toA(s2.localB), toA(s2.localC), o); sb.push_back(o); grow(allB, haveB, o); }
        if (!haveA || !haveB || !overl(allA, allB)) return false;
        static std::vector<uint32_t> ka, kb; ka.clear(); kb.clear();
        for (uint32_t i = 0; i < (uint32_t)sa.size(); ++i) if (overl(sa[i], allB)) ka.push_back(i);
        for (uint32_t i = 0; i < (uint32_t)sb.size(); ++i) if (overl(sb[i], allA)) kb.push_back(i);
        for (uint32_t ia : ka)
        {
            const TriA& t = sa[ia];
            for (uint32_t ib : kb)
            {
                const TriA& o = sb[ib];
                if (!overl(t, o)) continue;
                if (segTri(t.v0, t.v1, o.v0, o.v1, o.v2) || segTri(t.v1, t.v2, o.v0, o.v1, o.v2)
                    || segTri(t.v2, t.v0, o.v0, o.v1, o.v2)
                    || segTri(o.v0, o.v1, t.v0, t.v1, t.v2) || segTri(o.v1, o.v2, t.v0, t.v1, t.v2)
                    || segTri(o.v2, o.v0, t.v0, t.v1, t.v2)) return true;
            }
        }
        return false;
    }
    for (const CollisionFloorTri& t : mA.solidTris)
    {
        const float ax0 = fminf(t.localA.m_X, fminf(t.localB.m_X, t.localC.m_X)), ax1 = fmaxf(t.localA.m_X, fmaxf(t.localB.m_X, t.localC.m_X));
        const float ay0 = fminf(t.localA.m_Y, fminf(t.localB.m_Y, t.localC.m_Y)), ay1 = fmaxf(t.localA.m_Y, fmaxf(t.localB.m_Y, t.localC.m_Y));
        const float az0 = fminf(t.localA.m_Z, fminf(t.localB.m_Z, t.localC.m_Z)), az1 = fmaxf(t.localA.m_Z, fmaxf(t.localB.m_Z, t.localC.m_Z));
        for (const CollisionFloorTri& s : mB.solidTris)
        {
            const Vector3 b0 = toA(s.localA), b1 = toA(s.localB), b2 = toA(s.localC);
            const float bx0 = fminf(b0.m_X, fminf(b1.m_X, b2.m_X)), bx1 = fmaxf(b0.m_X, fmaxf(b1.m_X, b2.m_X));
            if (ax0 > bx1 || ax1 < bx0) continue;
            const float by0 = fminf(b0.m_Y, fminf(b1.m_Y, b2.m_Y)), by1 = fmaxf(b0.m_Y, fmaxf(b1.m_Y, b2.m_Y));
            if (ay0 > by1 || ay1 < by0) continue;
            const float bz0 = fminf(b0.m_Z, fminf(b1.m_Z, b2.m_Z)), bz1 = fmaxf(b0.m_Z, fmaxf(b1.m_Z, b2.m_Z));
            if (az0 > bz1 || az1 < bz0) continue;
            if (segTri(t.localA, t.localB, b0, b1, b2) || segTri(t.localB, t.localC, b0, b1, b2)
                || segTri(t.localC, t.localA, b0, b1, b2)
                || segTri(b0, b1, t.localA, t.localB, t.localC) || segTri(b1, b2, t.localA, t.localB, t.localC)
                || segTri(b2, b0, t.localA, t.localB, t.localC)) return true;
        }
    }
    return false;
}

static bool VehCollBoxOverlap(const Vector3& ca, const Vector3 axa[3], const float ha[3],
                              const Vector3& cb, const Vector3 axb[3], const float hb[3],
                              Vector3& n, float& depth)
{
    const Vector3 t = Vec3Sub(ca, cb);
    float best = 1e30f; Vector3 bestAx(0.0f, 0.0f, 0.0f);
    bool separated = false;
    auto test = [&](const Vector3& axis) {
        const float l = sqrtf(Vec3Dot(axis, axis));
        if (l < 1e-5f) return;
        const Vector3 a = Vec3Scale(axis, 1.0f / l);
        const float ra = ha[0] * fabsf(Vec3Dot(a, axa[0])) + ha[1] * fabsf(Vec3Dot(a, axa[1])) + ha[2] * fabsf(Vec3Dot(a, axa[2]));
        const float rb = hb[0] * fabsf(Vec3Dot(a, axb[0])) + hb[1] * fabsf(Vec3Dot(a, axb[1])) + hb[2] * fabsf(Vec3Dot(a, axb[2]));
        const float proj = Vec3Dot(t, a), ap = fabsf(proj);
        if (ap > ra + rb) { separated = true; return; }
        const float ov = ra + rb - ap;
        if (ov < best) { best = ov; bestAx = (proj >= 0.0f) ? a : Vec3Scale(a, -1.0f); }
    };
    for (int i = 0; i < 3 && !separated; ++i) test(axa[i]);
    for (int i = 0; i < 3 && !separated; ++i) test(axb[i]);
    for (int i = 0; i < 3 && !separated; ++i)
        for (int j = 0; j < 3 && !separated; ++j) test(Vec3Cross(axa[i], axb[j]));
    if (separated || best > 1e29f) return false;
    n = bestAx; depth = fmaxf(best, 0.0f);
    return true;
}

static void FlyerCollideOne(size_t vi, size_t oi, const Vector3& n, float overlap, std::vector<PlacedInstance>& placedRef,
                            bool allowDamage)
{
    if (vi >= g_vehicles.size() || oi >= g_vehicles.size()) return;
    VehicleState& v = g_vehicles[vi];
    const VehicleState& o = g_vehicles[oi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    auto oit = g_vehicleClassDefs.find(o.cls);
    if (dit == g_vehicleClassDefs.end() || oit == g_vehicleClassDefs.end()) return;
    if (v.placedIndex >= placedRef.size()) return;
    const VehicleClassDef& d = dit->second;
    const VehicleClassDef& od = oit->second;
    PlacedInstance& pi = placedRef[v.placedIndex];
    const Vector3 up = QuatRotateVector(pi.rotation, Vector3(0, 1, 0));
    const Vector3 fwd = QuatRotateVector(pi.rotation, Vector3(0, 0, 1));
    const Vector3 myV = v.flyVel, oV = o.flyVel;

    float dmg = 0.0f;
    float approach = 0.0f;
    bool bounce = false;
    if (!allowDamage)
    {
    }
    else if (v.flyState == 0 && od.IsFlyer())
    {
        dmg = (o.flyState != 0) ? d.maxHealth * 0.2f : fmaxf(d.maxHealth, od.maxHealth);
    }
    else
    {
        const Vector3 rel = Vec3Sub(myV, oV);
        approach = Vec3Dot(n, rel);
        if (approach < 0.0f)
        {
            const float fUp = Vec3Dot(up, n);
            const float fFront = Vec3Dot(fwd, n);
            const float thr = d.collThreshold[1] * fUp + d.collThreshold[0] + d.collThreshold[2] * fFront;
            float excess = thr + approach;
            if (excess > 0.0f) excess = 0.0f;
            dmg = (d.collScale[1] * fUp + d.collScale[0] + d.collScale[2] * fFront) * excess * excess;
            dmg *= od.collInflict;
            if (v.flyState == 2)
            {
                float headOn = Vec3Dot(fwd, Vec3Scale(n, -1.0f));
                if (headOn > 0.0f) dmg += d.maxHealth * 0.5f * headOn;
            }
            if (d.label != "commandflyer" && od.IsFlyer()) dmg = d.maxHealth * 0.2f;
            else dmg = fminf(dmg, od.maxHealth * 0.5f);
            bounce = true;
        }
    }
    if (dmg > 0.0f)
    {
        const float before = v.hitPoints;
        ApplyDamageToVehicle(vi, dmg, placedRef, "collision");
        g_vehCollDmg += dmg; ++g_vehCollWinN; ++g_vehCollN; g_vehCollWinDmg += dmg;
        if ((int)vi == g_playerVehicle || (int)oi == g_playerVehicle) ++g_vehCollPlayerHits;
        if ((int)vi == g_playerVehicle) g_vehCollPlayerDmg += dmg;
        if (g_vehCollDbg)
            checkpointf("VEHCOLL contact t=%.2f \"%s\" (team %d%s hp %.0f) x \"%s\" (team %d%s hp %.0f): approach %.1f m/s, up %.2f front %.2f, hp %.0f -> %.0f (-%.0f)",
                        MissionClockSec(), v.cls.c_str(), v.team, (v.pilot == -2 ? " PLAYER" : ""), before,
                        o.cls.c_str(), o.team, (o.pilot == -2 ? " PLAYER" : ""), o.hitPoints,
                        -approach, Vec3Dot(up, n), Vec3Dot(fwd, n), before, fmaxf(v.hitPoints, 0.0f), dmg);
    }
    pi.position = Vec3Add(pi.position, Vec3Scale(n, overlap * 0.5f));
    if (!v.alive) return;
    if (bounce)
    {
        const Vector3 rel = Vec3Sub(myV, oV);
        float fBounce = approach * -1.4f * 0.5f;
        Vector3 vel = Vec3Sub(rel, Vec3Scale(n, approach));
        const float vl = sqrtf(Vec3Dot(vel, vel));
        float drag = (vl > 1e-6f) ? (fBounce * 0.125f / vl) : 1.0f;
        if (drag > 1.0f) drag = 1.0f;
        vel = Vec3Sub(vel, Vec3Scale(vel, drag));
        vel = Vec3Add(vel, Vec3Scale(n, fBounce + approach));
        vel = Vec3Add(vel, oV);
        v.flyVel = vel;
    }
}

void ResolveVehicleVehicleContacts(float dt, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    if (!g_vehCollOldDbg)
    {
        for (size_t i = 0; i < g_vehicles.size(); ++i)
        {
            if (!g_vehicles[i].alive || g_vehicles[i].placedIndex >= placedRef.size()) continue;
            auto ait = g_vehicleClassDefs.find(g_vehicles[i].cls);
            if (ait == g_vehicleClassDefs.end() || !ait->second.IsFlyer()) continue;
            for (size_t j = i + 1; j < g_vehicles.size(); ++j)
            {
                if (!g_vehicles[j].alive || g_vehicles[j].placedIndex >= placedRef.size()) continue;
                auto bit = g_vehicleClassDefs.find(g_vehicles[j].cls);
                if (bit == g_vehicleClassDefs.end() || !bit->second.IsFlyer()) continue;
                Vector3 ca, cb, na[3], nb[3]; float ha[3], hb[3];
                const ModelData* mda = nullptr; const ModelData* mdb = nullptr;
                if (!VehCollBox(g_vehicles[i], placedRef[g_vehicles[i].placedIndex], uniqueModels, ca, na, ha, &mda)) continue;
                if (!VehCollBox(g_vehicles[j], placedRef[g_vehicles[j].placedIndex], uniqueModels, cb, nb, hb, &mdb)) continue;
                Vector3 n; float overlap = 0.0f;
                if (!VehCollBoxOverlap(ca, na, ha, cb, nb, hb, n, overlap)) continue;
                const bool touching = g_vehCollAabbDbg
                    ? ((mda != nullptr && CollTrisTouchBox(*mda, placedRef[g_vehicles[i].placedIndex], na, cb, nb, hb))
                       || (mdb != nullptr && CollTrisTouchBox(*mdb, placedRef[g_vehicles[j].placedIndex], nb, ca, na, ha)))
                    : (mda != nullptr && mdb != nullptr
                       && TriSetsTouch(*mda, placedRef[g_vehicles[i].placedIndex], na,
                                       *mdb, placedRef[g_vehicles[j].placedIndex], nb));
                if (!touching) continue;
                const bool playerPair = ((int)i == g_playerVehicle || (int)j == g_playerVehicle);
                const bool dmgOk = playerPair || g_vehCollAiDbg;
                if (g_vehCollDbg)
                {
                    const Vector3 dd = Vec3Sub(ca, cb);
                    const Vector3& pa = placedRef[g_vehicles[i].placedIndex].position;
                    const Vector3& pb = placedRef[g_vehicles[j].placedIndex].position;
                    checkpointf("VEHCOLL pair t=%.2f \"%s\"(st%d) x \"%s\"(st%d): centres %.2f m apart, box A %.2fx%.2fx%.2f m, box B %.2fx%.2fx%.2f m, min-overlap axis %.2f m | origins (%.1f,%.1f,%.1f) (%.1f,%.1f,%.1f) %.2f m%s",
                                MissionClockSec(), g_vehicles[i].cls.c_str(), g_vehicles[i].flyState, g_vehicles[j].cls.c_str(), g_vehicles[j].flyState,
                                sqrtf(Vec3Dot(dd, dd)),
                                ha[0] * 2, ha[1] * 2, ha[2] * 2, hb[0] * 2, hb[1] * 2, hb[2] * 2, overlap,
                                pa.m_X, pa.m_Y, pa.m_Z, pb.m_X, pb.m_Y, pb.m_Z,
                                sqrtf(Vec3Dot(Vec3Sub(pa, pb), Vec3Sub(pa, pb))),
                                dmgOk ? "" : " - AI pair: SEPARATE ONLY (INTERIM; replace: retail's flyer takeoff path, then vehcollai)");
                }
                FlyerCollideOne(i, j, n, overlap, placedRef, dmgOk);
                if (g_vehicles[j].alive) FlyerCollideOne(j, i, Vec3Scale(n, -1.0f), overlap, placedRef, dmgOk);
            }
        }
    }
    if (g_walkYieldDbg)
    {
        auto isWalkerLbl = [](const std::string& l) { return l == "walker" || l == "commandwalker"; };
        auto isHoverLbl  = [](const std::string& l) { return l == "hover" || l == "commandhover"; };
        auto massOf = [&](const VehicleState& v) -> float {
            const size_t mi = (v.poseModel < uniqueModels.size()) ? v.poseModel : v.placedIndex < placedRef.size() ? placedRef[v.placedIndex].modelIndex : (size_t)-1;
            if (mi >= uniqueModels.size()) return 1.0f;
            const ModelData& m = uniqueModels[mi];
            const float x = 2.0f * m.boundHalfX, y = 2.0f * m.boundHalfY, z = 2.0f * m.boundHalfZ;
            if (x <= 0.0f || y <= 0.0f || z <= 0.0f) return 1.0f;
            return x * y * z + 0.0001f;
        };
        for (size_t i = 0; i < g_vehicles.size(); ++i)
        {
            VehicleState& A = g_vehicles[i];
            if (!A.alive || A.placedIndex >= placedRef.size() || A.pilot < 0) continue;
            auto ait = g_vehicleClassDefs.find(A.cls);
            if (ait == g_vehicleClassDefs.end() || !isWalkerLbl(ait->second.label)) continue;
            Vector3 ca, na[3], cb, nb[3]; float ha[3], hb[3];
            if (!VehCollBox(A, placedRef[A.placedIndex], uniqueModels, ca, na, ha)) continue;
            for (size_t j = 0; j < g_vehicles.size(); ++j)
            {
                if (j == i) continue;
                VehicleState& B = g_vehicles[j];
                if (!B.alive || B.placedIndex >= placedRef.size()) continue;
                auto bit = g_vehicleClassDefs.find(B.cls);
                if (bit == g_vehicleClassDefs.end()) continue;
                if (!isWalkerLbl(bit->second.label) && !isHoverLbl(bit->second.label)) continue;
                if (!VehCollBox(B, placedRef[B.placedIndex], uniqueModels, cb, nb, hb)) continue;
                Vector3 n; float overlap = 0.0f;
                if (!VehCollBoxOverlap(ca, na, ha, cb, nb, hb, n, overlap)) continue;
                const float mMe = massOf(A), mOther = massOf(B);
                bool lose;
                if (mMe > mOther * 3.0f) lose = false;
                else if (mOther > mMe * 3.0f) lose = true;
                else
                {
                    lose = false;
                    const Vector3 vMe(A.driveVelX, 0.0f, A.driveVelZ), vOther(B.driveVelX, 0.0f, B.driveVelZ);
                    if (Vec3Dot(vMe, vMe) > 0.0001f && Vec3Dot(vOther, vOther) > 0.0001f)
                    {
                        const Vector3 myDir = Vec3Scale(vMe, 1.0f / sqrtf(Vec3Dot(vMe, vMe)));
                        const Vector3 otherDir = Vec3Scale(vOther, 1.0f / sqrtf(Vec3Dot(vOther, vOther)));
                        const Vector3 toOther = Vec3Sub(cb, ca);
                        const float tl = sqrtf(Vec3Dot(toOther, toOther));
                        if (tl > 1e-4f)
                        {
                            const Vector3 nToOther = Vec3Scale(toOther, 1.0f / tl);
                            const float myDot = Vec3Dot(myDir, Vec3Scale(nToOther, -1.0f));
                            const float otherDot = Vec3Dot(otherDir, nToOther);
                            lose = otherDot > myDot;
                        }
                    }
                }
                if (!lose) continue;
                if (A.pilot >= 0 && (size_t)A.pilot < g_aiUnits.size())
                {
                    AIUnitState& au = g_aiUnits[(size_t)A.pilot];
                    au.walkStopT = MissionClockSec();
                    if (g_vehCollDbg || g_walkYieldDbg)
                        checkpointf("WALKWATCH t=%.2f walker #%u \"%s\" YIELDS to \"%s\" (mass %.0f vs %.0f): stopped for 7.5 s (T1d EntityWalker::mStopTime)",
                                    MissionClockSec(), (unsigned)i, A.cls.c_str(), B.cls.c_str(), mMe, mOther);
                }
            }
        }
    }
    if (g_vehCollDbg && dt > 0.0f)
    {
        g_vehCollWinT += dt;
        if (g_vehCollWinT >= 10.0f)
        {
            checkpointf("VEHCOLL t=%.1f: %u flyer-flyer contact(s) in the last %.0f s, %.0f damage (run total %u / %.0f)",
                        MissionClockSec(), g_vehCollWinN, g_vehCollWinT, g_vehCollWinDmg, g_vehCollN, g_vehCollDmg);
            g_vehCollWinT = 0.0f; g_vehCollWinN = 0; g_vehCollWinDmg = 0.0f;
        }
    }
}

