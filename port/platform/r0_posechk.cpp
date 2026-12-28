#include <stdio.h>

#define private public
#define protected public
#include "RedEngineFL/Graphics/RedPose.h"
#include "RedEngineFL/Graphics/RedSkeleton.h"
#include "Battlefront2/Source/EntityBuildingArmed.h"
#include "Battlefront2/Source/MountedTurret.h"
#include <stddef.h>
#undef private
#undef protected

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" unsigned R0FrameNo(void);

static int g_r0PoseChk = 0;
static void R0TurretProbe(const RedPose* pose, int bad);
extern "C" void R0SetPoseChk(int on) { g_r0PoseChk = on; }

extern "C" void __real__ZNK7RedPose15GetSkinMatricesEP9PblMatrixPKhj(const RedPose*, PblMatrix*, const unsigned char*, unsigned);
extern "C" void __real__ZNK7RedPose19GetHardSkinMatricesEP9PblMatrixPKhj(const RedPose*, PblMatrix*, const unsigned char*, unsigned);

static void R0PaletteCheck(const RedPose* pose, const PblMatrix* m, const unsigned char* idx, unsigned n, int hard, void* caller)
{
    static unsigned s_logs = 0, s_hits = 0, s_lastRep = 0;
    const RedSkeleton* sk = pose ? pose->m_pSkeleton : 0;
    unsigned nWorld = 0, nOrigin = 0;
    for (unsigned i = 0; i < n; ++i)
    {
        const float* t = &m[i].m[3][0];
        const float l2 = t[0] * t[0] + t[1] * t[1] + t[2] * t[2];
        if (l2 > 25.0f) ++nWorld; else if (l2 < 1e-6f) ++nOrigin;
    }
    const unsigned f = R0FrameNo();
    if (sk && sk->m_uiNameHash == 0x0a95f845u) R0TurretProbe(pose, (nWorld && nOrigin) ? 1 : 0);
    if (nWorld && nOrigin)
    {
        ++s_hits;
        if (s_logs < 200)
        {
            ++s_logs;
            Stage4Log("R0PALORIGIN frame=%u hard=%d skel=%08x bones=%u n=%u world=%u origin=%u poseEntries=%d pose=%p caller=%p",
                      f, hard, sk ? sk->m_uiNameHash : 0u, sk ? sk->m_uiNumBones : 0u, n, nWorld, nOrigin,
                      pose ? pose->GetNumEntries() : -1, (const void*)pose, caller);
            for (unsigned i = 0; i < n && i < 12; ++i)
            {
                const unsigned b = idx[i];
                const unsigned h = (sk && sk->m_auiNameHash && b < sk->m_uiNumBones) ? sk->m_auiNameHash[b] : 0u;
                const PblMatrix* pm = (pose && h) ? pose->Find(h) : 0;
                const float* t = &m[i].m[3][0];
                Stage4Log("R0PALORIGIN  slot=%u bone=%u hash=%08x found=%d src=%p t=%.2f,%.2f,%.2f x=%.3f,%.3f,%.3f",
                          i, b, h, pm ? 1 : 0, (const void*)pm, t[0], t[1], t[2], m[i].m[0][0], m[i].m[0][1], m[i].m[0][2]);
            }
        }
    }
    if (f >= s_lastRep + 1800) { s_lastRep = f; Stage4Log("R0PALSTAT frame=%u hits=%u", f, s_hits); }
}

static void R0TurretProbe(const RedPose* pose, int bad)
{
    static const void* s_seen[16]; static unsigned s_sig[16]; static int s_n = 0; static unsigned s_logs = 0;
    const EntityBuildingArmed* b = (const EntityBuildingArmed*)((const char*)pose - offsetof(EntityBuildingArmed, mPose));
    const EntityBuildingClass* bc = b->EntityBuilding::mClass;
    const GameModel* cur = b->EntityGeometry::mModel;
    const int which = !bc ? -1 : cur == bc->EntityGeometryClass::mModel ? 0 : cur == bc->mUnbuiltModel ? 1 : cur == bc->mDestroyedModel ? 2 : 3;
    const MountedTurret* t = b->mNumTurrets > 0 ? b->mTurret[0] : 0;
    const int tAct = t ? (t->IsThreadActive() ? 1 : 0) : -1;
    const float* rt = t ? &t->mRootMatrix.m[3][0] : 0;
    const float* rx = t ? &t->mRootMatrix.m[0][0] : 0;
    const unsigned sig = (unsigned)b->mState | ((unsigned)(which + 1) << 4) | ((unsigned)(tAct + 1) << 8) | ((unsigned)pose->GetNumEntries() << 12);
    int k = 0; for (; k < s_n; ++k) if (s_seen[k] == b) break;
    if (k == s_n && s_n < 16) { s_seen[s_n] = b; s_sig[s_n] = ~0u; ++s_n; }
    const bool changed = k < 16 && s_sig[k] != sig;
    if (k < 16) s_sig[k] = sig;
    if ((changed || bad) && s_logs < 300)
    {
        ++s_logs;
        Stage4Log("R0TURRET frame=%u bld=%p bad=%d state=%d model=%d(0=built 1=unbuilt 2=destroyed) turrets=%d tThread=%d poseEntries=%d root.t=%.2f,%.2f,%.2f root.x=%.3f,%.3f,%.3f bldpos=%.2f,%.2f,%.2f",
                  R0FrameNo(), (const void*)b, bad, (int)b->mState, which, b->mNumTurrets, tAct, pose->GetNumEntries(),
                  rt ? rt[0] : 0.f, rt ? rt[1] : 0.f, rt ? rt[2] : 0.f, rx ? rx[0] : 0.f, rx ? rx[1] : 0.f, rx ? rx[2] : 0.f,
                  b->mMatrix.m[3][0], b->mMatrix.m[3][1], b->mMatrix.m[3][2]);
    }
}

static void R0PoseCheck(const RedPose* pose, const unsigned char* idx, unsigned n, int hard, void* caller)
{
    static unsigned s_logs = 0, s_misses = 0, s_partial = 0, s_calls = 0, s_lastRep = 0;
    ++s_calls;
    const RedSkeleton* sk = pose ? pose->m_pSkeleton : 0;
    if (!sk || !sk->m_auiNameHash) return;
    for (unsigned i = 0; i < n; ++i)
    {
        const unsigned b = idx[i];
        if (b >= sk->m_uiNumBones) continue;
        const unsigned h = sk->m_auiNameHash[b];
        if (pose->Find(h)) continue;
        ++s_misses;

        if (pose->GetNumEntries() == 0) continue;
        ++s_partial;
        if (s_logs < 300)
        {
            ++s_logs;
            Stage4Log("R0POSEMISS frame=%u hard=%d skel=%08x bones=%u slot=%u bone=%u hash=%08x poseEntries=%d pose=%p caller=%p",
                      R0FrameNo(), hard, sk->m_uiNameHash, sk->m_uiNumBones, i, b, h, pose->GetNumEntries(),
                      (const void*)pose, caller);
            if (s_logs <= 40)
            {

                char line[512]; int o = 0;
                for (unsigned k = 0; k < sk->m_uiNumBones && o < 480; ++k)
                    o += snprintf(line + o, sizeof(line) - o, " %08x:%d", sk->m_auiNameHash[k], pose->Find(sk->m_auiNameHash[k]) ? 1 : 0);
                Stage4Log("R0POSEMISS  skel %08x:%s", sk->m_uiNameHash, line);
            }
        }
    }
    const unsigned f = R0FrameNo();
    if (f >= s_lastRep + 1800) { s_lastRep = f; Stage4Log("R0POSESTAT frame=%u calls=%u misses=%u partial=%u", f, s_calls, s_misses, s_partial); }
}

extern "C" void __wrap__ZNK7RedPose15GetSkinMatricesEP9PblMatrixPKhj(const RedPose* pose, PblMatrix* m, const unsigned char* idx, unsigned n)
{
    __real__ZNK7RedPose15GetSkinMatricesEP9PblMatrixPKhj(pose, m, idx, n);
    if (g_r0PoseChk) { R0PoseCheck(pose, idx, n, 0, __builtin_return_address(0)); R0PaletteCheck(pose, m, idx, n, 0, __builtin_return_address(0)); }
}

extern "C" void __wrap__ZNK7RedPose19GetHardSkinMatricesEP9PblMatrixPKhj(const RedPose* pose, PblMatrix* m, const unsigned char* idx, unsigned n)
{
    __real__ZNK7RedPose19GetHardSkinMatricesEP9PblMatrixPKhj(pose, m, idx, n);
    if (g_r0PoseChk) { R0PoseCheck(pose, idx, n, 1, __builtin_return_address(0)); R0PaletteCheck(pose, m, idx, n, 1, __builtin_return_address(0)); }
}

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" void R0RigidSegCheck(unsigned bone, unsigned numBones, const void* cached, const void* model, int seg)
{
    static unsigned s_calls = 0, s_bad = 0, s_logs = 0;
    ++s_calls;
    if (bone >= numBones)
    {
        ++s_bad;
        if (s_logs < 60) { ++s_logs; Stage4Log("R0RIGIDBAD model=%p seg=%d bone=%u numBones=%u cachedPtr=%p calls=%u bad=%u", model, seg, bone, numBones, cached, s_calls, s_bad); }
    }
    if ((s_calls & 0xFFFF) == 0) Stage4Log("R0RIGIDSTAT calls=%u bad=%u", s_calls, s_bad);
}
