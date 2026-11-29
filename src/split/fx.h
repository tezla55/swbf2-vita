
#include "port_state.h"

float FxRand();
extern bool g_fxRandOld;
struct FxRange { float lo = 0.0f, hi = 0.0f; float Pick() const { return lo + (hi - lo) * FxRand(); } };
struct FxKey { float life = 0.0f; int kind = 0; float v[4] = { 0, 0, 0, 0 }; };
struct FxEmitterDef
{
    FxRange maxParticles{ 1, 1 }, startDelay, burstDelay, burstCount{ 1, 1 };
    float minLod = 0.0f, maxLod = 1e9f;
    float gSize = 1.0f, gAlpha = 1.0f;
    bool spread = false;
    FxRange px, py, pz, ox, oy, oz, posScale{ 1, 1 }, velScale, inheritVel;
    FxRange size{ 1, 1 }; bool hsv = false;
    FxRange c0{ 255, 255 }, c1{ 255, 255 }, c2{ 255, 255 }, alpha{ 255, 255 };
    FxRange startRot, rotVel; float fadeIn = 0.0f;
    float life = 1.0f; std::vector<FxKey> posKeys, sizeKeys, colKeys;
    bool additive = false; int type = 0;
    bool flat = false;
    std::string texName; GLuint tex = 0; bool texLooked = false; float sparkLen = 0.5f;
    bool rideAlong = false;
    float blur = 0.0f;

    int animFrames = 0, animCols = 1, animRows = 1; float animFrameTime = 0.05f; bool animLoop = false;
    std::vector<FxEmitterDef> children;
};
struct FxDef { std::vector<FxEmitterDef> emitters; };
extern std::unordered_map<uint32_t, FxDef> g_fxDefs;

namespace FxH {
static const uint32_t ParticleEmitter = 0xcebb215f, MaxParticles = 0x865d5c88, StartDelay = 0x826cd95e, BurstDelay = 0x78fc3314,
    BurstCount = 0x33cbb418, MaxLodDist = 0xb9d61dcc, MinLodDist = 0x6245ae9e, Size = 0x23a0d95c, Hue = 0xe38d6359, Saturation = 0xf5a2e289,
    Value = 0x425ed3ca, Alpha = 0x5d8b6dab, Spawner = 0x4936726f, Circle = 0x28217089, Spread = 0x494a00ce, Offset = 0x14c8d3ca,
    PositionX = 0x57d87d76, PositionY = 0x58d87f09, PositionZ = 0x55d87a50, PositionScale = 0x9ff363c0, VelocityScale = 0x983c4168,
    InheritVelocityFactor = 0xb9a4157c, Red = 0x40f480dc, Green = 0x011decbc, Blue = 0x82fbf5cd, StartRotation = 0x3d4cef81,
    RotationVelocity = 0x164b5138, FadeInTime = 0x5083ecd9, Transformer = 0xf1773bf8, LifeTime = 0x5212abee, Position = 0x934f4e0a,
    Color = 0x3d7e6258, Reach = 0x4cfd5078, Move = 0x184b0014, Scale = 0x82971c71, Next = 0x5cb68de8, Accelerate = 0x9d9f16f0,
    Geometry = 0x2a6d8591, BlendMode = 0xfa784eab, Type = 0x5127f14d, Texture = 0x3c6468f4, SparkLength = 0x530aaa4e,
    NoRegisterStep = 0xa7fc4de1,
    TimePerFrame = 0x413495b0, FrameSize = 0xfaf59ea7, TotalFrames = 0x55799c97, Looping = 0x7593992d;
}

struct FxTxtNode;
struct FxTxtStr { std::string s; const char* Buffer() const { return s.c_str(); } };
struct FxTxtList { std::vector<const FxTxtNode*> v; size_t Size() const { return v.size(); } const FxTxtNode* operator[](size_t i) const { return v[i]; } };
struct FxTxtScope { std::vector<FxTxtNode> kids; FxTxtList GetFields(uint32_t h) const; };
struct FxTxtNode
{
    uint32_t h = 0; std::vector<std::string> vals; FxTxtScope m_Scope;
    uint8_t GetNumValues() const { return (uint8_t)std::min<size_t>(vals.size(), 255); }
    float GetFloat(uint8_t i) const { return i < vals.size() ? (float)atof(vals[i].c_str()) : 0.0f; }
    FxTxtStr GetString(uint8_t i) const { return FxTxtStr{ i < vals.size() ? vals[i] : std::string() }; }
};

static const FxTxtNode* FxF(const FxTxtScope& s, uint32_t h) { for (const FxTxtNode& k : s.kids) if (k.h == h) return &k; return nullptr; }
static const Field* FxF(const LibSWBF2::Wrappers::Scope& s, uint32_t h)
{
    List<const Field*> f = s.GetFields(h);
    return f.Size() > 0 ? f[0] : nullptr;
}

static const Field* FxLast(const LibSWBF2::Wrappers::Scope& s, uint32_t h)
{
    List<const Field*> f = s.GetFields(h);
    return f.Size() > 0 ? f[f.Size() - 1] : nullptr;
}
template <class N> static FxRange FxR2(const N* f, FxRange def = FxRange())
{
    if (f == nullptr) return def;
    FxRange r; r.lo = f->GetFloat(0); r.hi = (f->GetNumValues() > 1) ? f->GetFloat(1) : r.lo; return r;
}
template <class N> static FxRange FxR3(const N* f, FxRange def = FxRange())
{
    if (f == nullptr || f->GetNumValues() < 3) return def;
    FxRange r; r.lo = f->GetFloat(1); r.hi = f->GetFloat(2); return r;
}
template <class N> static float FxF1(const N* f, float def) { return (f != nullptr && f->GetNumValues() > 0) ? f->GetFloat(0) : def; }
template <class N> static void FxKeys(const N* first, std::vector<FxKey>& out)
{
    for (const N* k = first; k != nullptr && out.size() < 16; )
    {
        const auto& s = k->m_Scope;
        FxKey key; key.life = FxF1(FxF(s, FxH::LifeTime), 0.0f);
        const N* f = nullptr;
        if ((f = FxF(s, FxH::Scale)) != nullptr)           { key.kind = 1; key.v[0] = FxF1(f, 1.0f); }
        else if ((f = FxF(s, FxH::Move)) != nullptr)       { key.kind = 2; for (int i = 0; i < 4 && i < f->GetNumValues(); ++i) key.v[i] = f->GetFloat((uint8_t)i); }
        else if ((f = FxF(s, FxH::Reach)) != nullptr)      { key.kind = 3; for (int i = 0; i < 4 && i < f->GetNumValues(); ++i) key.v[i] = f->GetFloat((uint8_t)i); }
        else if ((f = FxF(s, FxH::Accelerate)) != nullptr) { key.kind = 4; for (int i = 0; i < 3 && i < f->GetNumValues(); ++i) key.v[i] = f->GetFloat((uint8_t)i); }
        out.push_back(key);
        k = FxF(s, FxH::Next);
    }
}

template <class N> static void FxParseEmitter(const N& em, FxEmitterDef& d, const Level* lvl);
template <class L> static void FxParseEmitterList(const L& fields, std::vector<FxEmitterDef>& out, const Level* lvl)
{
    for (size_t i = 0; i < fields.Size() && out.size() < 16; ++i)
    {
        out.emplace_back();
        FxParseEmitter(*fields[i], out.back(), lvl);
        FxParseEmitterList(fields[i]->m_Scope.GetFields(FxH::ParticleEmitter), out, lvl);
    }
}
template <class N> static void FxParseEmitter(const N& em, FxEmitterDef& d, const Level* lvl)
{
    const auto& s = em.m_Scope;
    d.maxParticles = FxR2(FxF(s, FxH::MaxParticles), d.maxParticles);
    d.startDelay = FxR2(FxF(s, FxH::StartDelay));
    d.burstDelay = FxR2(FxF(s, FxH::BurstDelay));
    d.burstCount = FxR2(FxF(s, FxH::BurstCount), d.burstCount);
    d.maxLod = FxF1(FxF(s, FxH::MaxLodDist), 1e9f);
    d.rideAlong = FxF(s, FxH::NoRegisterStep) != nullptr;
    d.minLod = FxF1(FxF(s, FxH::MinLodDist), 0.0f);
    d.gSize = FxR2(FxF(s, FxH::Size), FxRange{ 1, 1 }).lo;
    d.gAlpha = FxR2(FxF(s, FxH::Alpha), FxRange{ 255, 255 }).lo / 255.0f;
    if (const auto* sp = FxF(s, FxH::Spawner))
    {
        const auto& ss = sp->m_Scope;
        const auto* shape = FxF(ss, FxH::Circle);
        if (shape == nullptr) { shape = FxF(ss, FxH::Spread); d.spread = (shape != nullptr); }
        if (shape) { d.px = FxR2(FxF(shape->m_Scope, FxH::PositionX)); d.py = FxR2(FxF(shape->m_Scope, FxH::PositionY)); d.pz = FxR2(FxF(shape->m_Scope, FxH::PositionZ)); }
        if (const auto* off = FxF(ss, FxH::Offset))
        { d.ox = FxR2(FxF(off->m_Scope, FxH::PositionX)); d.oy = FxR2(FxF(off->m_Scope, FxH::PositionY)); d.oz = FxR2(FxF(off->m_Scope, FxH::PositionZ)); }
        d.posScale = FxR2(FxF(ss, FxH::PositionScale), d.posScale);
        d.velScale = FxR2(FxF(ss, FxH::VelocityScale));
        d.inheritVel = FxR2(FxF(ss, FxH::InheritVelocityFactor));
        d.size = FxR3(FxF(ss, FxH::Size), d.size);
        if (FxF(ss, FxH::Hue) != nullptr) { d.hsv = true; d.c0 = FxR3(FxF(ss, FxH::Hue), d.c0); d.c1 = FxR3(FxF(ss, FxH::Saturation), d.c1); d.c2 = FxR3(FxF(ss, FxH::Value), d.c2); }
        else { d.c0 = FxR3(FxF(ss, FxH::Red), d.c0); d.c1 = FxR3(FxF(ss, FxH::Green), d.c1); d.c2 = FxR3(FxF(ss, FxH::Blue), d.c2); }
        d.alpha = FxR3(FxF(ss, FxH::Alpha), d.alpha);
        d.startRot = FxR3(FxF(ss, FxH::StartRotation));
        d.rotVel = FxR3(FxF(ss, FxH::RotationVelocity));
        d.fadeIn = FxF1(FxF(ss, FxH::FadeInTime), 0.0f);
    }
    if (const auto* tr = FxF(s, FxH::Transformer))
    {
        const auto& ts = tr->m_Scope;
        d.life = fmaxf(0.01f, FxF1(FxF(ts, FxH::LifeTime), 1.0f));
        FxKeys(FxF(ts, FxH::Position), d.posKeys);
        FxKeys(FxF(ts, FxH::Size), d.sizeKeys);
        FxKeys(FxF(ts, FxH::Color), d.colKeys);
    }
    if (const auto* ge = FxF(s, FxH::Geometry))
    {
        const auto& gs = ge->m_Scope;
        if (const auto* bm = FxF(gs, FxH::BlendMode)) d.additive = (strcasecmp(bm->GetString(0).Buffer(), "ADDITIVE") == 0);
        if (FxF(gs, FxH::BlendMode) != nullptr && strcasecmp(FxF(gs, FxH::BlendMode)->GetString(0).Buffer(), "BLUR") == 0)
            d.blur = FxF1(FxF(gs, (uint32_t)LibSWBF2::FNV::Hash(String("BlurValue"))), 0.1f);
        std::string ty = "PARTICLE";
        if (const auto* t = FxF(gs, FxH::Type)) ty = t->GetString(0).Buffer();
        if (strcasecmp(ty.c_str(), "EMITTER") == 0) d.type = 1;
        else if (strcasecmp(ty.c_str(), "SPARK") == 0 || strcasecmp(ty.c_str(), "STREAK") == 0) d.type = 2;
        else if (strcasecmp(ty.c_str(), "PARTICLE") == 0 || strcasecmp(ty.c_str(), "BILLBOARD") == 0 || strcasecmp(ty.c_str(), "ANIMATED") == 0) d.type = 0;
        else d.type = 3;
        d.flat = (strcasecmp(ty.c_str(), "BILLBOARD") == 0);
        if (const auto* tx = FxF(gs, FxH::Texture)) { d.texName = tx->GetString(0).Buffer(); if (!d.texName.empty()) GrabLvlTexture(lvl, d.texName.c_str()); }
        if (strcasecmp(ty.c_str(), "ANIMATED") == 0)
        {
            const float fs = FxF1(FxF(gs, FxH::FrameSize), 0.0f);
            d.animFrames = (int)FxF1(FxF(gs, FxH::TotalFrames), 0.0f);
            d.animFrameTime = fmaxf(0.001f, FxF1(FxF(gs, FxH::TimePerFrame), 0.05f));
            d.animLoop = FxF1(FxF(gs, FxH::Looping), 0.0f) != 0.0f;
            auto px = g_lvlTexPixels.find(d.texName);
            if (fs >= 1.0f && px != g_lvlTexPixels.end() && px->second.w > 0 && px->second.h > 0)
            {
                d.animCols = std::max(1, (int)(px->second.w / fs));
                d.animRows = std::max(1, (int)(px->second.h / fs));
            }
            else d.animFrames = 0;
        }
        d.sparkLen = FxF1(FxF(gs, FxH::SparkLength), 0.5f);
        FxParseEmitterList(gs.GetFields(FxH::ParticleEmitter), d.children, lvl);
    }
}
void LoadEffectDefs(const Level* lvl, const char* what, const char* nameFilter);

void LoadConsoleEffects();
