
#define private public
#define protected public
#include "Battlefront2/Source/Explosion.h"
#include "Battlefront2/Source/FLEffect.h"
#include "Battlefront2/Source/LightFlash.h"
#include "Battlefront2/Source/OrdnanceLaser.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#undef private
#undef protected
extern "C" void Stage4Log(const char* fmt, ...);
namespace FLRenderer { extern RedCamera* m_pViewCamera[1]; }
static unsigned s_first = 0, s_rate = 0, s_mask = 0, s_last = 0xFFFFFFFFu, s_n = 0, s_bolts = 0;
extern "C" void R0SetFxLoad(unsigned first, unsigned rate, unsigned mask, unsigned last) { s_first = first; s_rate = rate; s_mask = mask; s_last = last; }

static ExplosionClass* s_ex[128]; static int s_nEx = -1;
static OrdnanceClass* s_la[64]; static int s_nLa = 0;
static void Collect()
{
    s_nEx = 0;
    typedef Factory<Ordnance, ExplosionClass, OrdnanceDesc> FE;
    for (PblList<FE>::Node* n = FE::sList.GetFirst(); n && n->_pObject && s_nEx < 128; n = n->_pNext)
    {
        ExplosionClass* e = (ExplosionClass*)n->_pObject;
        if (e->mNumEffects > 0 && e->mEffects[0]) s_ex[s_nEx++] = e;
    }
    typedef Factory<Ordnance, OrdnanceClass, OrdnanceDesc> FO;
    for (PblList<FO>::Node* n = FO::sList.GetFirst(); n && n->_pObject && s_nLa < 64; n = n->_pNext)
    {
        OrdnanceClass* o = (OrdnanceClass*)n->_pObject;
        if (o->IsRtti(OrdnanceLaserClass::rttiHashOrdnanceLaserClass)) { OrdnanceLaserClass* l = (OrdnanceLaserClass*)o; if (l->mLaserLength > 0.0f && l->mLaserLength < 16.0f) s_la[s_nLa++] = o; }
    }
    int lit = 0; for (int i = 0; i < s_nEx; ++i) if (s_ex[i]->mLightRadius > 0.0f && s_ex[i]->mLightDuration > 0.0f) ++lit;
    Stage4Log("R0FXLOAD explosion classes with effects=%d (with light %d) laser classes=%d", s_nEx, lit, s_nLa);
}
static PblVector3 At(const PblMatrix& c, float x, float y, float d)
{
    const PblVector3 X(c.m[0][0], c.m[0][1], c.m[0][2]), Y(c.m[1][0], c.m[1][1], c.m[1][2]), Z(c.m[2][0], c.m[2][1], c.m[2][2]), T(c.m[3][0], c.m[3][1], c.m[3][2]);
    return T + X * x + Y * y - Z * d;
}
extern "C" void R0FxLoadTick(unsigned frame)
{
    if (!s_rate || frame < s_first || frame > s_last) return;
    RedCamera* cam = FLRenderer::m_pViewCamera[0];
    if (!cam) return;
    if (s_nEx < 0) Collect();
    const PblMatrix c = cam->GetMatrix();
    const unsigned k = frame - s_first;
    if ((s_mask & 3) && s_nEx > 0)
        for (unsigned m = (k * s_rate) / 30; m < ((k + 1) * s_rate) / 30; ++m)
        {
            ExplosionClass* e = s_ex[s_n % s_nEx];
            const PblVector3 p = At(c, -8.0f + 4.0f * (s_n * 7 % 5), -1.0f + 0.7f * (s_n % 3), 10.0f + 4.0f * (s_n * 3 % 5));
            if (s_mask & 1) { FLEffectObject* o = e->mEffects[0]->BuildEffect(); if (o) o->AttachEffectToVector(&p, false); }
            if ((s_mask & 2) && e->mLightRadius > 0.0f && e->mLightDuration > 0.0f)
            {
                PblSphere s; s.x = p.x; s.y = p.y + 3.0f; s.z = p.z; s.w = e->mLightRadius * 3.0f;
                #define F20(v) (unsigned char)((v) * 20 > 255 ? 255 : (v) * 20)
                new LightFlash(s, RedColor(F20(e->mLightColor.r), F20(e->mLightColor.g), F20(e->mLightColor.b), F20(e->mLightColor.a)), e->mLightDuration);
            }
            ++s_n;
        }
    if ((s_mask & 4) && s_nLa > 0 && k % 2 == 0)
    {
        OrdnanceDesc d;
        const float side = (s_bolts & 1) ? 1.0f : -1.0f;
        d.mPosition = At(c, side * 14.0f, 0.3f * (s_bolts % 5), 14.0f + 5.0f * (s_bolts % 4));
        d.mDirection = PblVector3(c.m[0][0], c.m[0][1], c.m[0][2]) * -side;
        s_la[s_bolts % s_nLa]->Build(d);
        ++s_bolts;
    }
    if (k % 300 == 299) Stage4Log("R0FXLOAD frame=%u effects=%u bolts=%u", frame, s_n, s_bolts);
}
