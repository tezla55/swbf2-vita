
#include <stdio.h>
#include <string.h>
#include <math.h>
#define private public
#define protected public
#include "Battlefront2/Source/AmmoCounter.h"
#include "Battlefront2/Source/AILowLevel.h"
#include "Battlefront2/Source/UnitController.h"
#include "Battlefront2/Source/UnitAgent.h"
#include "Battlefront2/Source/Controllable.h"
#include "Battlefront2/Source/Character.h"
#include "Battlefront2/Source/GameObject.h"
#include "Battlefront2/Source/UnitAttackPatterns.h"
#include "Battlefront2/Source/WeaponCannonInstance.h"
#include "Battlefront2/Source/CombatUtil.h"
#include "Battlefront2/Source/AIUtil.h"
#include "Battlefront2/Source/AIDifficulty.h"
#undef private
#undef protected
namespace CombatUtil { bool SelectCombatResponse(Controllable* pMe, const GameObject* pTarget, AttackPatterns::State* pState, float* pTime, bool* pbFlag, bool bA, bool bB); }
extern "C" void Stage4Log(const char* fmt, ...);

namespace { struct Rec { UnitController* u; int rounds; float quiet, seen; }; Rec g_rec[24]; float g_lastLine; }

extern "C" void R0AiTraceReset(void) { memset(g_rec, 0, sizeof g_rec); g_lastLine = 0.0f; }

extern "C" void R0AiTraceUnit(void* pUnit, const void* pHuman, float dist, float now)
{
    UnitController* u = (UnitController*)pUnit; Controllable* me = u->mOwner; const GameObject* him = (const GameObject*)pHuman;
    int rounds = 0; char w[96]; int n = 0; w[0] = 0;
    for (int i = 0; i < me->GetWeaponCount() && i < 8; ++i)
        if (const Weapon* p = me->GetWeaponPtr(i))
        {
            const int r = p->m_pAmmoCounter->GetNumRounds(); rounds += r & 0xffffff;
            if (n < 80) n += snprintf(w + n, sizeof w - n, "%d/%d:%d ", i, (int)p->mState, r == 0x7fffffff ? -1 : r);
        }
    Rec* e = 0; Rec* old = &g_rec[0];
    for (Rec& r : g_rec) { if (r.u == u) e = &r; if (r.seen < old->seen) old = &r; }
    if (!e) { e = old; e->u = u; e->rounds = rounds; e->quiet = now; }

    if (now - e->seen > 1.5f || rounds != e->rounds) e->quiet = now;
    for (int i = 0; i < me->GetWeaponCount(); ++i) if (const Weapon* p = me->GetWeaponPtr(i)) if (p->mLastFireTime <= now && p->mLastFireTime > e->quiet) e->quiet = p->mLastFireTime;
    e->seen = now; e->rounds = rounds;
    if (now - e->quiet < 3.0f || now - g_lastLine < 1.0f) return;
    g_lastLine = now;
    AILowLevel& ll = u->mLowLevel; const GameObject* vis = u->mThreatManager.GetVisibleObject(); const GameObject* tgt = u->GetAttackHelperTarget();
    int st = -1; float pri = -1.0f;
    for (int i = 0; i < AI::UnitThreatManager::MAX_THREATS; ++i)
        if (u->mThreatManager.mThreats[i].mThreatObject == him) { st = u->mThreatManager.mThreats[i].mThreatStatus; pri = u->mThreatManager.mThreats[i].GetPriority(now, me); }
    AttackPatterns::State as = (AttackPatterns::State)0; float at = 0; bool fb = false;
    const bool resp = CombatUtil::SelectCombatResponse(me, him, &as, &at, &fb, false, false);
    float d2 = 0; const bool fov = AIUtil::CanPotentiallySee(me, him, &d2); PblVector3 p; const bool los = AIUtil::CanSee(me, him, &p);
    const bool valid = AIUtil::IsValidEnemy(me->GetGameObject(), him);
    const Weapon* cur = me->GetCurWpn();
    Stage4Log("R0AITRACE t=%.0f unit=%p team=%d dist=%.0f quiet=%.0f cmd=%d state=%d lod=%d skill=%d | human: valid=%d fov=%d los=%d threat=%d pri=%.0f resp=%d fallback=%d | sees=%s target=%s fireNow=%d fireAim=%d aimed=%d blocked=%d avoid=%d | cur=%d wpn(slot/state:rounds) %s",
              now, (void*)u, me->GetGameObject()->GetTeam(), dist, now - e->quiet, (int)u->GetCurCmd()->GetCommand(), (int)u->mCurState, (int)u->mLodState,
              AIDifficulty::GetIntSkill(u, false), valid, fov, los, st, pri, resp, fb, !vis ? "none" : vis == him ? "human" : "other",
              !tgt ? "none" : tgt == him ? "human" : "other", (int)ll.mImmediateFire, (int)ll.mFireUponAim, (int)CombatUtil::TestWpnConstraintsObj(me, him),
              (int)u->IsTargetLOSPossiblyBlocked(), (int)ll.AvoidPlayer(0.0f, cur), cur ? me->GetWeaponIndex(me->GetWpnChannel()) : -1, w);
}
