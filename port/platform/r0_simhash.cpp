
#include "Battlefront2/Source/CollisionManager.h"
#include "Battlefront2/Source/CollisionObject.h"
#include "Battlefront2/Source/GameObject.h"
#include "Battlefront2/Source/Damageable.h"
#include "Battlefront2/Source/EntitySoldier.h"
#include "Battlefront2/Source/UnitController.h"
#include <stdio.h>

#include "PebbleFL/Common/PblRandom.h"
#include <reent.h>
extern PblRandom netRandom;
extern "C" unsigned R0FixClkNow(void);
extern "C" void Stage4Log(const char* fmt, ...);

static int g_r0SimHash = 0;
extern "C" void R0SetSimHash(int v) { g_r0SimHash = v; }

static inline void R0SimMix(unsigned int* h, unsigned int v)
{
    *h ^= v;
    *h *= 16777619u;
}

static inline void R0SimEntity(unsigned int* h, GameObject* go)
{
    const PblMatrix& m = go->GetMatrix();
    R0SimMix(h, (unsigned int)(int)(m.m[3][0] * 64.0f));
    R0SimMix(h, (unsigned int)(int)(m.m[3][1] * 64.0f));
    R0SimMix(h, (unsigned int)(int)(m.m[3][2] * 64.0f));
    R0SimMix(h, (unsigned int)(int)(go->mCurHealth * 16.0f));
    R0SimMix(h, (unsigned int)((go->GetTeam() & 15) | (go->IsAlive() ? 16 : 0)));
}

static unsigned g_dump0 = 1, g_dump1 = 0;
extern "C" void R0SetSimDump(unsigned a, unsigned b) { g_dump0 = a; g_dump1 = b; }
static inline unsigned Bits(float f) { union { float f; unsigned u; } x; x.f = f; return x.u; }

static int g_raw = -1; extern "C" void R0SetSimRaw(int n) { g_raw = n; }
static void Raw(unsigned frame, const char* name, const void* p, unsigned bytes)
{
    const unsigned* w = (const unsigned*)p; char b[400];
    for (unsigned i = 0; i < bytes / 4; i += 32)
    {
        int o = 0; for (unsigned k = i; k < i + 32 && k < bytes / 4; ++k) o += snprintf(b + o, sizeof(b) - o, " %08x", w[k]);
        Stage4Log("R0RAW %u %s %08x %x%s", frame, name, (unsigned)p, i * 4, b);
    }
}
extern "C" void R0SimHashFrame(unsigned int frame, float missionTime)
{
    if (!g_r0SimHash) return;
    unsigned int h = 2166136261u;
    int n = 0; unsigned int e = 2166136261u;
    CollisionManager* cm = CollisionManager::sInstance;
    if (cm)
    {
        for (int pass = 0; pass < 2; ++pass)
        {
            PblList<CollisionObject>& list = (pass == 0) ? cm->mSoftBodies : cm->mRigidBodies;
            for (PblList<CollisionObject>::Itor it(list); it; ++it)
            {
                CollisionObject* co = it;
                GameObject* go = co ? co->GetGameObject() : 0;
                if (!go) continue;
                R0SimEntity(&h, go);
                const PblMatrix& m = go->GetMatrix();
                for (int i = 0; i < 4; ++i) for (int k = 0; k < 3; ++k) R0SimMix(&e, Bits(m.m[i][k]));
                R0SimMix(&e, Bits(go->mCurHealth));
                if (n == g_raw && pass == 0 && frame >= g_dump0 && frame <= g_dump1 && go->IsRtti(EntitySoldier::rttiHashEntitySoldier))
                {
                    EntitySoldier* so = static_cast<EntitySoldier*>(go); Raw(frame, "soldier", so, sizeof(EntitySoldier));
                    Controllable* c = go->GetControllable(); UnitController* u = c && c->mCtrl ? UnitControllerPtr(c->mCtrl) : 0; if (u) Raw(frame, "unitctrl", u, sizeof(UnitController));
                }
                if (frame >= g_dump0 && frame <= g_dump1)
                    Stage4Log("R0SIMD %u %d.%d pos=%08x,%08x,%08x fwd=%08x,%08x,%08x hp=%08x team=%d (%.3f %.3f %.3f)", frame, pass, n, Bits(m.m[3][0]), Bits(m.m[3][1]), Bits(m.m[3][2]),
                              Bits(m.m[2][0]), Bits(m.m[2][1]), Bits(m.m[2][2]), Bits(go->mCurHealth), (int)go->GetTeam(), (double)m.m[3][0], (double)m.m[3][1], (double)m.m[3][2]);
                ++n;
            }
        }
    }

    Stage4Log("R0SIMHASH frame=%u n=%d hash=%08x mt=%.3f exact=%08x rnd sim=%08x glob=%08x net=%08x libc=%08x clk=%u", frame, n, h, (double)missionTime, e,
              PblRandom::GetSim().GetSeed(), PblRandom::_Global._uiSeed, netRandom.GetSeed(), (unsigned)_REENT_RAND_NEXT(_REENT), R0FixClkNow());
}
