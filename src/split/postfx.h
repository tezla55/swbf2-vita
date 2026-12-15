
struct WorldPostFx
{
    bool blurOn = false; int blurMode = 0; float blurBlend = 0.0f, blurDown = 0.25f;
    bool hdrOn = false; float hdrDown = 0.25f; int hdrPasses = 3; float hdrMaxWeight = 1.0f, hdrThreshold = 0.7f, hdrFactor = 1.0f;
    bool read = false;
};
static WorldPostFx g_postFx;
static bool g_postFxEnabled = true;

struct MotionBlurFx
{
    float amount = 0.0f;
    bool  on = true;
    const char* why = "stop";
    float whyA = 0.0f, whyB = 0.0f, whyC = 0.0f;
};
static MotionBlurFx g_mblur;
static bool g_motionBlurOldDbg = false;
static bool g_motionBlurNoMaskDbg = false;
static uint32_t g_motionBlurFrames = 0;

static void MotionBlurSet(float amount, const char* why, float a = 0.0f, float b = 0.0f, float c = 0.0f)
{
    if (!(amount > 0.0f)) amount = 0.0f;
    const bool was = g_mblur.amount > 0.0f, now = amount > 0.0f;
    const bool reasonChanged = (strcmp(g_mblur.why, why) != 0);
    if (now != was || (now && (reasonChanged || fabsf(g_mblur.amount - amount) > 0.10f)))
        checkpointf("MOTIONBLUR %s %.3f (speed %.2f, start %.2f, top %.2f) | enabled %d frame %u",
                    why, amount, a, b, c, (int)g_mblur.on, (unsigned)g_motionBlurFrames);
    g_mblur.amount = amount; g_mblur.why = now ? why : "stop";
    g_mblur.whyA = a; g_mblur.whyB = b; g_mblur.whyC = c;
}

static void MotionBlurSoldierTrigger(float classBlur, bool zoomBlur, bool sprintOrAir, float fwdSpeed, float maxSpeed, float sprintThrust)
{
    if (zoomBlur) { MotionBlurSet(0.6f, "soldier: aim-zoom (ZoomRate != 0)", 0.6f, 0.0f, 0.0f); return; }
    if (classBlur > 0.0f && sprintOrAir)
    {
        const float sprint = sprintThrust * maxSpeed;
        const float from = (maxSpeed + sprint) * 0.5f;
        if (fwdSpeed > from)
        {
            MotionBlurSet((fwdSpeed - from) / (sprint - from) * classBlur, "soldier: sprint/air speed", fwdSpeed, from, sprint);
            return;
        }
    }
    MotionBlurSet(0.0f, "soldier: none");
}

static void MotionBlurVehicleTrigger(bool isFlyer, bool isHover, float speed, float maxFlyerSpeed, float boostSpeed,
                                     float forwardSpeed, float blurEffect, float blurStart)
{
    if (isFlyer && blurEffect > 0.0f)
    {
        const float top = fmaxf(maxFlyerSpeed, boostSpeed);
        if (speed > blurStart && top > blurStart + 1e-3f)
        {
            const float blend = fmaxf(0.0f, fminf(1.0f, (speed - blurStart) / (top - blurStart)));
            MotionBlurSet(blurEffect * blend, "flyer: speed ratio", speed, blurStart, top);
            return;
        }
    }
    else if (isHover && blurEffect > 0.0f)
    {
        const float start = blurStart * forwardSpeed;
        if (speed > start) { MotionBlurSet(blurEffect, "hover: speed over BlurStart x ForwardSpeed", speed, start, forwardSpeed); return; }
    }
    MotionBlurSet(0.0f, "vehicle: none");
}

static bool g_mistPs2 = true;
FogCloudFx g_fogCloud;
PrecipFx g_precip;
WindFx g_wind;
std::vector<RainShadow> g_rainShadows;
WaterFx g_water;
GodrayFx g_godray;
struct CanopyFx
{
    bool on = false; std::string tex = "end_canopy", light = "sun";
    float scale = 70.0f, freq = 0.1f, amp0[2] = { 2.0f, 0.0f }, amp1[2] = { 0.05f, -0.1f };
    float strength = 0.5f;
    GLuint texId = 0;
};
static CanopyFx g_canopy;
static bool g_canopyForceOff = false;
static float g_canopyStrengthPct = -1.0f;
bool g_godCover = true;

void GodrayDir(float d[3])
{
    float x = -g_sunWorldDir[0], y = -g_sunWorldDir[1], z = -g_sunWorldDir[2];
    const float a = g_godray.offsetAngle, ca = cosf(a), sa = sinf(a);
    const float rx = x * ca - z * sa, rz = x * sa + z * ca;
    x = rx; z = rz;
    const float l = sqrtf(x * x + y * y + z * z);
    if (l > 1e-5f) { x /= l; y /= l; z /= l; } else { x = 0.0f; y = -1.0f; z = 0.0f; }
    d[0] = x; d[1] = y; d[2] = z;
}

static void PrepareGodrays(const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels, const TerrainData& td)
{
    GodrayFx& g = g_godray;
    if (!g.on || g.insts.empty()) return;
    struct Occ { float x, y, z, rx, hy; };
    std::vector<Occ> occ;
    occ.reserve(placed.size());
    for (const PlacedInstance& pi : placed)
    {
        if (pi.isSoldier || pi.isVehicle || pi.isActiveOrdnance || pi.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        if (md.boundRadius < 4.0f || md.boundRadius > 300.0f) continue;
        const float hy = md.boundHalfY > 0.0f ? md.boundHalfY : md.boundRadius;
        if (hy < 4.0f) continue;
        const Vector3 c = QuatRotateVector(pi.rotation, md.boundCenter);
        occ.push_back({ pi.position.m_X + c.m_X, pi.position.m_Y + c.m_Y, pi.position.m_Z + c.m_Z,
                        sqrtf(md.boundHalfX * md.boundHalfX + md.boundHalfZ * md.boundHalfZ), hy });
    }
    float sd[3]; GodrayDir(sd);
    uint32_t covered = 0, groundClipped = 0, totalRays = 0;
    float lenSum = 0.0f;
    uint32_t hint = 0;
    Vector3 n;
    for (GodrayInst& gi : g.insts)
    {
        totalRays += (uint32_t)std::max(1, gi.numRays);
        bool hit = false;
        const float yA = gi.pos.m_Y, yB = gi.pos.m_Y + sd[1] * g.maxLen;
        const float ylo = fminf(yA, yB), yhi = fmaxf(yA, yB);
        for (const Occ& o : occ)
        {
            if (yhi < o.y - o.hy || ylo > o.y + o.hy) continue;
            const float dx = gi.pos.m_X - o.x, dz = gi.pos.m_Z - o.z;
            if (dx * dx + dz * dz > o.rx * o.rx) continue;
            hit = true; break;
        }
        float len = g.maxLen, prevT = 0.0f;
        for (int k = 1; k <= 8; ++k)
        {
            const float t = g.maxLen * (float)k / 8.0f;
            float ty = 0.0f;
            if (!GetTerrainHeightAt(td, gi.pos.m_X + sd[0] * t, gi.pos.m_Z + sd[2] * t, ty, n, hint)) { prevT = t; continue; }
            if (gi.pos.m_Y + sd[1] * t <= ty + 0.25f)
            {
                float lo = prevT, hi = t;
                for (int b = 0; b < 6; ++b)
                {
                    const float mid = 0.5f * (lo + hi);
                    float my = 0.0f;
                    if (GetTerrainHeightAt(td, gi.pos.m_X + sd[0] * mid, gi.pos.m_Z + sd[2] * mid, my, n, hint)
                        && gi.pos.m_Y + sd[1] * mid <= my + 0.25f) hi = mid; else lo = mid;
                }
                len = hi; ++groundClipped;
                break;
            }
            prevT = t;
        }
        gi.cover = hit;
        gi.losLen = len;
        if (hit) ++covered;
        lenSum += len;
    }
    checkpointf("M530 godray prepare: %u clusters / %u seeded rays, %u over geometry, %u clipped by ground, mean shaft %.1f m (occ %u)",
                (unsigned)g.insts.size(), totalRays, covered, groundClipped, lenSum / (float)g.insts.size(), (unsigned)occ.size());
}
bool g_fogCloudEnabled = true;
namespace FogH {
static const uint32_t FogCloud = 0xc211031c, Texture = 0x3c6468f4, Range = 0xfadc0cd2, Color = 0x3d7e6258, Velocity = 0x32741c32,
    Rotation = 0x21ac415f, ParticleDensity = 0xc393fff1, ParticleSize = 0x55e41b16, Height = 0xd5bdbb42;
}
namespace PostH {
static const uint32_t Effect = 0x6e6e8d54, Enable = 0xaf8bb8ce, Mode = 0xec6ee012, ConstantBlend = 0x7e1194b8,
    DownSizeFactor = 0x7e6c7187, NumBloomPasses = 0xd4ef5803, MaxTotalWeight = 0xeafd07ed, GlowThreshold = 0xb12c9b1f,
    GlowFactor = 0xac9eee97;
}
static void LoadWorldPostFx(const Level* lvl)
{
    g_dynResStep = 0; g_dynResApplied = -1; g_dynResEwmaMs = 33.3f;
    g_dynResBadT = g_dynResGoodT = 0.0f; g_dynResWarmup = 4.0f; g_dynResSettle = 0.0f;
    g_dynResUpHold = 0.0f; g_dynResProbeT = -1.0f; g_dynResBackoff = 0;
    g_canopy = CanopyFx();
    g_lvlTexRepeatName.clear();
    { GodrayFx& g = g_godray; g.on = false; g.maxOnScreen = 10; g.maxInWorld = 300; g.minRays = 3; g.maxRays = 6;
      g.maxView = 80.0f; g.fadeView = 70.0f; g.maxLen = 40.0f; g.radiusForMax = 2.0f; g.tex = "fx_godray";
      g.texId = 0; g.texScale[0] = g.texScale[1] = 1.5f; g.texVel[0] = 0.0f; g.texVel[1] = -0.1f; g.texVel[2] = 0.0f; }
    if (lvl == nullptr) return;
    if (!g_lvlTexPixels.count("blurmask"))
    {
        Level* ing = TimedLevelFromFile(String((std::string(GAME_DATA_ROOT) + "ingame.lvl").c_str()));
        if (ing != nullptr) { GrabLvlTexture(ing, "blurmask"); ReleaseLevel(ing); }
        checkpointf("MOTIONBLUR mask: ingame.lvl %s, grabbed %d", ing ? "open" : "FAILED", (int)g_lvlTexPixels.count("blurmask"));
    }
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Effect);
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        const List<const Field*> effs = cfgs[c]->GetFields(PostH::Effect);
        for (size_t e = 0; e < effs.Size(); ++e)
        {
            const std::string nm = effs[e]->GetString(0).Buffer();
            const LibSWBF2::Wrappers::Scope& s = effs[e]->m_Scope;
            if (strcasecmp(nm.c_str(), "Blur") == 0)
            {
                g_postFx.read = true;
                g_postFx.blurOn = FxF1(FxF(s, PostH::Enable), 0.0f) != 0.0f;
                g_postFx.blurMode = (int)FxF1(FxF(s, PostH::Mode), 0.0f);
                g_postFx.blurBlend = FxF1(FxF(s, PostH::ConstantBlend), 0.0f);
                g_postFx.blurDown = FxF1(FxF(s, PostH::DownSizeFactor), 0.25f);
            }
            else if (strcasecmp(nm.c_str(), "hdr") == 0)
            {
                g_postFx.read = true;
                g_postFx.hdrOn = FxF1(FxF(s, PostH::Enable), 0.0f) != 0.0f;
                g_postFx.hdrDown = FxF1(FxF(s, PostH::DownSizeFactor), g_postFx.hdrDown);
                g_postFx.hdrPasses = (int)FxF1(FxF(s, PostH::NumBloomPasses), (float)g_postFx.hdrPasses);
                g_postFx.hdrMaxWeight = FxF1(FxF(s, PostH::MaxTotalWeight), g_postFx.hdrMaxWeight);
                g_postFx.hdrThreshold = FxF1(FxF(s, PostH::GlowThreshold), g_postFx.hdrThreshold);
                g_postFx.hdrFactor = FxF1(FxF(s, PostH::GlowFactor), g_postFx.hdrFactor);
            }
            else if (strcasecmp(nm.c_str(), "MotionBlur") == 0)
                g_mblur.on = FxF1(FxF(s, PostH::Enable), 1.0f) != 0.0f;
            else if (strcasecmp(nm.c_str(), "Godray") == 0)
            {
                auto H = [](const char* n) { return (uint32_t)LibSWBF2::FNV::Hash(String(n)); };
                GodrayFx& g = g_godray;
                g.on = FxF1(FxF(s, PostH::Enable), 0.0f) != 0.0f;
                g.maxOnScreen = (int)FxF1(FxF(s, H("MaxGodraysOnScreen")), (float)g.maxOnScreen);
                g.maxInWorld = (int)FxF1(FxF(s, H("MaxGodraysInWorld")), (float)g.maxInWorld);
                g.maxView = FxF1(FxLast(s, H("MaxViewDistance")), g.maxView);
                g.fadeView = FxF1(FxF(s, H("FadeViewDistance")), 70.0f);
                g.maxLen = FxF1(FxF(s, H("MaxLength")), g.maxLen);
                g.offsetAngle = FxF1(FxF(s, H("OffsetAngle")), 0.0f) * 0.017453292f;
                g.minRays = (int)FxF1(FxF(s, H("MinRaysPerGodray")), (float)g.minRays);
                g.maxRays = (int)FxF1(FxF(s, H("MaxRaysPerGodray")), (float)g.maxRays);
                g.radiusForMax = FxF1(FxF(s, H("RadiusForMaxRays")), g.radiusForMax);
                if (const Field* f = FxF(s, H("Texture"))) g.tex = f->GetString(0).Buffer();
                if (const Field* f = FxF(s, H("TextureScale")); f && f->GetNumValues() >= 2) { g.texScale[0] = f->GetFloat(0); g.texScale[1] = f->GetFloat(1); }
                if (const Field* f = FxF(s, H("DustVelocity")); f && f->GetNumValues() >= 3) for (int i = 0; i < 3; ++i) g.texVel[i] = f->GetFloat((uint8_t)i);
                else if (const Field* f = FxF(s, H("TextureVelocity")); f && f->GetNumValues() >= 3) for (int i = 0; i < 3; ++i) g.texVel[i] = f->GetFloat((uint8_t)i);
                if (g.maxOnScreen > 12) g.maxOnScreen = 12;
                if (g.on) GrabLvlTexture(lvl, g.tex.c_str());
                checkpointf("M530 Godray: on %d tex \"%s\" onScreen %d/%d view %.0f/%.0f len %.0f rays %d..%d", (int)g.on, g.tex.c_str(), g.maxOnScreen, g.maxInWorld, g.fadeView, g.maxView, g.maxLen, g.minRays, g.maxRays);
            }
            else if (strcasecmp(nm.c_str(), "WorldShadowMap") == 0)
            {
                auto H = [](const char* n) { return (uint32_t)LibSWBF2::FNV::Hash(String(n)); };
                CanopyFx& c = g_canopy;
                c.on = FxF1(FxF(s, PostH::Enable), 0.0f) != 0.0f;
                if (const Field* f = FxF(s, H("Texture"))) c.tex = f->GetString(0).Buffer();
                if (const Field* f = FxF(s, H("LightName"))) c.light = f->GetString(0).Buffer();
                c.scale = FxF1(FxF(s, H("TextureScale")), c.scale);
                c.freq = FxF1(FxF(s, H("AnimationFrequency")), c.freq);
                if (const Field* f = FxF(s, H("AnimationAmplitude0")); f && f->GetNumValues() >= 2) { c.amp0[0] = f->GetFloat(0); c.amp0[1] = f->GetFloat(1); }
                if (const Field* f = FxF(s, H("AnimationAmplitude1")); f && f->GetNumValues() >= 2) { c.amp1[0] = f->GetFloat(0); c.amp1[1] = f->GetFloat(1); }
                if (c.scale < 1.0f) c.scale = 1.0f;
                if (c.on) { g_lvlTexRepeatName = c.tex; GrabLvlTexture(lvl, c.tex.c_str()); }
                checkpointf("M530 WorldShadowMap: on %d tex \"%s\" light \"%s\" scale %.1f freq %.3f amp0 (%.2f %.2f) amp1 (%.2f %.2f)",
                            (int)c.on, c.tex.c_str(), c.light.c_str(), c.scale, c.freq, c.amp0[0], c.amp0[1], c.amp1[0], c.amp1[1]);
            }
            else if (strcasecmp(nm.c_str(), "Water") == 0)
            {
                auto H = [](const char* n) { return (uint32_t)LibSWBF2::FNV::Hash(String(n)); };
                WaterFx& w = g_water;
                if (const Field* f = FxF(s, H("MainTexture"))) { w.tex = f->GetString(0).Buffer(); if (w.tex.size() > 4 && strcasecmp(w.tex.c_str() + w.tex.size() - 4, ".tga") == 0) w.tex.resize(w.tex.size() - 4); }
                if (const Field* f = FxF(s, H("Tile")); f && f->GetNumValues() >= 2) { w.tile[0] = f->GetFloat(0); w.tile[1] = f->GetFloat(1); }
                if (const Field* f = FxF(s, H("Velocity")); f && f->GetNumValues() >= 2) { w.vel[0] = f->GetFloat(0); w.vel[1] = f->GetFloat(1); }
                if (const Field* f = FxF(s, H("RefractionColor")); f && f->GetNumValues() >= 4) for (int i = 0; i < 4; ++i) w.refr[i] = f->GetFloat((uint8_t)i) / 255.0f;
                if (const Field* f = FxF(s, H("ReflectionColor")); f && f->GetNumValues() >= 4) for (int i = 0; i < 4; ++i) w.refl[i] = f->GetFloat((uint8_t)i) / 255.0f;
                if (const Field* f = FxF(s, H("FresnelMinMax")); f && f->GetNumValues() >= 2) { w.fres[0] = f->GetFloat(0); w.fres[1] = f->GetFloat(1); }
                if (const Field* f = FxF(s, H("OscillationEnable"))) w.bob = f->GetFloat(0) != 0.0f;
                if (const Field* f = FxF(s, H("OceanEnable"))) w.ocean = f->GetFloat(0) != 0.0f;
                if (const Field* f = FxF(s, H("SpecularMaskTile")); f && f->GetNumValues() >= 2) { w.specTile[0] = f->GetFloat(0); w.specTile[1] = f->GetFloat(1); }
                if (const Field* f = FxF(s, H("SpecularMaskScrollSpeed")); f && f->GetNumValues() >= 2) { w.specScroll[0] = f->GetFloat(0); w.specScroll[1] = f->GetFloat(1); }
                auto frames = [&](const char* key, std::vector<std::string>& names, float& fps)
                {
                    const Field* f = FxF(s, H(key));
                    if (f == nullptr || f->GetNumValues() < 3) return;
                    const std::string pre = f->GetString(0).Buffer();
                    const int n = (int)f->GetFloat(1); fps = f->GetFloat(2);
                    for (int i = 0; i < n && i < 32; ++i)
                    {
                        char b[160]; snprintf(b, sizeof b, "%s%d", pre.c_str(), i);
                        GrabLvlTexture(lvl, b); names.push_back(b);
                    }
                };
                frames("NormalMapTextures", w.nrmNames, w.nrmFps);
                frames("SpecularMaskTextures", w.specNames, w.specFps);
                if (!w.tex.empty()) GrabLvlTexture(lvl, w.tex.c_str());
                auto ps2 = [](const char* k, float* out, int n) {
                    const std::vector<float>* v = ConsoleMapVals((std::string("Water.") + k).c_str());
                    if (v == nullptr || (int)v->size() < n) return false;
                    for (int i = 0; i < n; ++i) out[i] = (*v)[(size_t)i];
                    return true; };
                w.ps2 = ps2("MinDiffuseColor", w.minD, 4) & ps2("MaxDiffuseColor", w.maxD, 4);
                ps2("SpecularColor", w.spec, 4); ps2("SpeckleSpecularColor", w.spkSpec, 4); ps2("SpeckleAmbientColor", w.spkAmb, 4);
                ps2("SpeckleCoordShift", w.spkShift, 2); ps2("SpeckleTile", w.specTile, 2); ps2("SpeckleScrollSpeed", w.specScroll, 2);
                ps2("Tile", w.tile, 2); ps2("Velocity", w.vel, 2); ps2("PatchDivisions", &w.patchDiv, 1);
                { float v = 1.0f; if (ps2("OscillationEnable", &v, 1)) w.bob = v != 0.0f; }
                { float v[2]; if (ps2("SpeckleTextures", v, 2) && v[1] > 0.0f) w.specFps = v[1]; }
                static const struct { const char* map; float r, g, b, a; } kPs2SheetAlpha[] = {
                    { "fel1", 15.5f, 48.6f, 54.6f, 117.3f }, { "nab2", 61.0f, 101.2f, 102.3f, 107.5f }, { "dea1", 66.6f, 51.1f, 21.7f, 182.5f },
                    { "dag1", 22.3f, 26.3f, 25.2f, 172.1f }, { "kas2", 83.7f, 93.4f, 91.7f, 158.0f }, { "yav1", 48.7f, 68.0f, 69.7f, 96.0f } };
                auto px = g_lvlTexPixels.find(w.tex);
                if (px != g_lvlTexPixels.end() && !px->second.px.empty())
                {
                    double sum[4] = { 0.0, 0.0, 0.0, 0.0 }; const size_t n = px->second.px.size() / 4;
                    for (size_t i = 0; i < n; ++i) for (int c = 0; c < 4; ++c) sum[c] += px->second.px[i * 4 + c];
                    const float pcA = (float)(sum[3] / (double)n);
                    for (const auto& e : kPs2SheetAlpha)
                        if (strcasecmp(e.map, g_map.code.c_str()) == 0 && pcA > 1.0f)
                        {
                            w.sheetAlphaScale = fminf(e.a / pcA, 4.0f);
                            const float ps2c[3] = { e.r, e.g, e.b };
                            for (int c = 0; c < 3; ++c) { const float pc = (float)(sum[c] / (double)n); w.sheetRgbScale[c] = pc > 1.0f ? fminf(ps2c[c] / pc, 4.0f) : 1.0f; }
                        }
                    checkpointf("WATERV water: PS2 values %s, PC sheet mean alpha %.1f -> scale %.2f, colour scale %.2f %.2f %.2f, patch div %.0f",
                        w.ps2 ? "from the disc" : "MISSING (level-reset defaults)", pcA, w.sheetAlphaScale,
                        w.sheetRgbScale[0], w.sheetRgbScale[1], w.sheetRgbScale[2], w.patchDiv);
                }
                checkpointf("M530 Water: tex \"%s\" tile %.1f %.1f vel %.3f %.3f refraction %.0f %.0f %.0f %.0f reflection %.0f %.0f %.0f %.0f fresnel %.2f..%.2f bob %d ocean %d normal %u@%.0ffps spec %u@%.0ffps tile %.0f %.0f scroll %.2f %.2f",
                    w.tex.c_str(), w.tile[0], w.tile[1], w.vel[0], w.vel[1], w.refr[0] * 255, w.refr[1] * 255, w.refr[2] * 255, w.refr[3] * 255,
                    w.refl[0] * 255, w.refl[1] * 255, w.refl[2] * 255, w.refl[3] * 255, w.fres[0], w.fres[1], (int)w.bob, (int)w.ocean,
                    (unsigned)w.nrmNames.size(), w.nrmFps, (unsigned)w.specNames.size(), w.specFps, w.specTile[0], w.specTile[1], w.specScroll[0], w.specScroll[1]);
            }
            else if (strcasecmp(nm.c_str(), "Precipitation") == 0)
            {
                auto H = [](const char* n) { return (uint32_t)LibSWBF2::FNV::Hash(String(n)); };
                PrecipFx& pr = g_precip;
                pr.on = FxF1(FxF(s, PostH::Enable), 0.0f) != 0.0f;
                if (const Field* f = FxF(s, H("Texture"))) pr.tex = f->GetString(0).Buffer();
                if (const Field* f = FxF(s, H("Type"))) pr.type = f->GetString(0).Buffer();
                pr.size = FxF1(FxF(s, H("ParticleSize")), pr.size);
                if (const Field* f = FxF(s, H("Color"))) for (int i = 0; i < 3 && i < f->GetNumValues(); ++i) pr.col[i] = f->GetFloat((uint8_t)i) / 255.0f;
                pr.range = FxF1(FxF(s, H("Range")), pr.range);
                pr.vel = FxF1(FxF(s, H("Velocity")), pr.vel);
                pr.velRange = FxF1(FxF(s, H("VelocityRange")), pr.velRange);
                if (const Field* f = FxF(s, H("AlphaMinMax"))) { pr.alphaMin = f->GetFloat(0); pr.alphaMax = f->GetNumValues() > 1 ? f->GetFloat(1) : pr.alphaMin; }
                pr.rotRange = FxF1(FxF(s, H("RotationRange")), 2.0f);
                pr.count = (int)FxF1(FxF(s, H("ParticleDensity")), 30.0f);
                if (const Field* f = FxF(s, H("Color"))) pr.colA = f->GetNumValues() >= 4 ? f->GetFloat(3) / 255.0f : 1.0f;
                pr.densityRange = FxF1(FxF(s, H("ParticleDensityRange")), 0.0f);
                if (const Field* f = FxF(s, H("StreakLength"))) pr.streakTime = f->GetFloat(0) / 30.0f;
                pr.camCross = FxF1(FxF(s, H("CameraCrossVelocityScale")), 1.0f);
                pr.camAxial = FxF1(FxF(s, H("CameraAxialVelocityScale")), 1.0f);
                pr.rotMean = FxF1(FxF(s, H("Rotation")), 0.0f);
                pr.streaks = strcasecmp(pr.type.c_str(), "Streaks") == 0;
                if (const Field* f = FxF(s, H("GroundEffect"))) pr.groundFx = f->GetString(0).Buffer();
                pr.groundPerSec = FxF1(FxF(s, H("GroundEffectsPerSec")), 10.0f);
                pr.groundSpread = FxF1(FxF(s, H("GroundEffectSpread")), 20.0f);
                {
                    static int s_old = -1;
                    if (s_old < 0) { s_old = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "precipold")) s_old = 1; } }
                    auto P = [&](const char* k) { return s_old ? nullptr : ConsoleMapVals(k); };
                    if (const std::vector<float>* v = P("Precipitation.ParticleDensity")) pr.count = (int)v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.ParticleDensityRange")) pr.densityRange = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.ParticleSize")) pr.size = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.Range")) pr.range = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.Velocity")) pr.vel = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.VelocityRange")) pr.velRange = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.AlphaMinMax")) { pr.alphaMin = v->at(0); pr.alphaMax = v->size() > 1 ? v->at(1) : pr.alphaMin; }
                    if (const std::vector<float>* v = P("Precipitation.StreakLength")) pr.streakTime = v->at(0) / 30.0f;
                    if (const std::vector<float>* v = P("Precipitation.CameraCrossVelocityScale")) pr.camCross = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.CameraAxialVelocityScale")) pr.camAxial = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.GroundEffectsPerSec")) pr.groundPerSec = v->at(0);
                    if (const std::vector<float>* v = P("Precipitation.GroundEffectSpread")) pr.groundSpread = v->at(0);
                }
                if (pr.count + (int)pr.densityRange > 512) pr.count = 512 - (int)pr.densityRange;
                if (pr.on && !pr.tex.empty()) GrabLvlTexture(lvl, pr.tex.c_str());
                if (pr.on && !pr.tex.empty() && !g_lvlTexPixels.count(pr.tex))
                {
                    if (!g_commonItemsLvlTried) { g_commonItemsLvlTried = true; g_commonItemsLvl = TimedLevelFromFile(INGAME_LVL_PATH.c_str()); }
                    GrabLvlTexture(g_commonItemsLvl, pr.tex.c_str());
                    checkpointf("WEATHER texture \"%s\": %s", pr.tex.c_str(), g_lvlTexPixels.count(pr.tex) ? "from ingame.lvl" : "NOT FOUND");
                }
                checkpointf("M485 Precipitation: on %d type \"%s\" tex \"%s\" size %.3f colour %.0f %.0f %.0f %.0f range %.1f vel %.2f +-%.2f density %d +-%.0f alpha %.2f..%.2f rot %.1f +-%.1f streak %.3f s cam %.2f/%.2f ground \"%s\" %.1f/s spread %.1f",
                            (int)pr.on, pr.type.c_str(), pr.tex.c_str(), pr.size, pr.col[0] * 255, pr.col[1] * 255, pr.col[2] * 255, pr.colA * 255,
                            pr.range, pr.vel, pr.velRange, pr.count, pr.densityRange, pr.alphaMin, pr.alphaMax, pr.rotMean, pr.rotRange,
                            pr.streakTime, pr.camCross, pr.camAxial, pr.groundFx.c_str(), pr.groundPerSec, pr.groundSpread);
            }
            else if (strcasecmp(nm.c_str(), "Wind") == 0)
            {
                auto H = [](const char* n) { return (uint32_t)LibSWBF2::FNV::Hash(String(n)); };
                WindFx& wd = g_wind;
                wd.on = FxF1(FxF(s, PostH::Enable), 1.0f) != 0.0f;
                if (const Field* f = FxF(s, H("Velocity")); f && f->GetNumValues() >= 2) { wd.base[0] = f->GetFloat(0); wd.base[1] = f->GetFloat(1); }
                wd.range = FxF1(FxF(s, H("VelocityRange")), 0.0f);
                wd.changeRate = FxF1(FxF(s, H("VelocityChangeRate")), 0.0f);
                checkpointf("WEATHER Wind: on %d velocity %.2f %.2f range %.2f change rate %.2f", (int)wd.on, wd.base[0], wd.base[1], wd.range, wd.changeRate);
            }
            else if (strcasecmp(nm.c_str(), "FogCloud") == 0)
            {
                FogCloudFx& fc = g_fogCloud;
                fc.on = FxF1(FxF(s, PostH::Enable), 0.0f) != 0.0f;
                if (const Field* f = FxF(s, FogH::Texture)) fc.tex = f->GetString(0).Buffer();
                if (const Field* f = FxF(s, FogH::Range)) { fc.rMin = f->GetFloat(0); fc.rMax = f->GetNumValues() > 1 ? f->GetFloat(1) : fc.rMin; }
                static int s_gs = -1, s_all = -1;
                if (s_gs < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_gs = strstr(ab, "fogcloudpc") ? 0 : 1; s_all = strstr(ab, "fogcloudcap") ? 0 : 1; }
                const int useGs = g_mistPs2 ? s_gs : 0, useAll = g_mistPs2 ? s_all : 0;
                if (const Field* f = FxF(s, FogH::Color))
                    for (int i = 0; i < 4 && i < f->GetNumValues(); ++i) fc.col[i] = f->GetFloat((uint8_t)i) / (useGs ? 128.0f : 255.0f);
                if (useGs) fc.col[3] *= 0.5f;
                if (const Field* f = FxF(s, FogH::Velocity)) { fc.vel[0] = f->GetFloat(0); fc.vel[1] = f->GetNumValues() > 1 ? f->GetFloat(1) : 0.0f; }
                fc.rot = FxF1(FxF(s, FogH::Rotation), 0.0f);
                fc.height = FxF1(FxF(s, FogH::Height), fc.height);
                fc.size = FxF1(FxF(s, FogH::ParticleSize), fc.size);
                fc.count = (int)FxF1(FxF(s, FogH::ParticleDensity), 0.0f);
                if (fc.count > 256) fc.count = 256;
                {
                    const float ring = 6.2831853f * 0.5f * (fc.rMin + fc.rMax);
                    const int oneLayer = (int)ceilf(ring / fmaxf(fc.size, 1.0f));
                    if (fc.count > oneLayer && !useAll) fc.count = oneLayer;
                }
                if (fc.on && !fc.tex.empty()) GrabLvlTexture(lvl, fc.tex.c_str());
                checkpointf("M478 FogCloud: on %d tex \"%s\" Range %.0f..%.0f Color %.0f %.0f %.0f %.0f Velocity %.1f %.1f Rotation %.2f Height %.1f Size %.1f Density %d",
                    (int)fc.on, fc.tex.c_str(), fc.rMin, fc.rMax, fc.col[0] * 255.0f, fc.col[1] * 255.0f, fc.col[2] * 255.0f, fc.col[3] * 255.0f,
                    fc.vel[0], fc.vel[1], fc.rot, fc.height, fc.size, fc.count);
            }
        }
    }
    {
        char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
        if (strstr(ab, "nohdr")) g_postFx.hdrOn = false;
        if (strstr(ab, "noblurfx")) g_postFx.blurOn = false;
    }
    const float lvlBlend = g_postFx.blurBlend;
    if (g_postFx.blurOn && g_postFx.blurMode == 1)
    {
        static const struct { const char* code; float pc, xbox; } kXboxBlend[] = { { "geo1", 0.3f, 0.4f }, { "yav1", 0.3f, 0.45f } };
        for (const auto& x : kXboxBlend)
            if (g_map.code == x.code && fabsf(g_postFx.blurBlend - x.pc) < 0.001f) g_postFx.blurBlend = x.xbox;
    }
    if (g_postFx.hdrPasses < 1) g_postFx.hdrPasses = 1;
    if (g_postFx.hdrPasses > 2) g_postFx.hdrPasses = 2;
    checkpointf("M471 world post fx: read %d | Blur on %d mode %d ConstantBlend %.2f (lvl %.2f) DownSize %.2f | hdr on %d DownSize %.2f passes %d MaxTotalWeight %.2f GlowThreshold %.2f GlowFactor %.2f",
        (int)g_postFx.read, (int)g_postFx.blurOn, g_postFx.blurMode, g_postFx.blurBlend, lvlBlend, g_postFx.blurDown,
        (int)g_postFx.hdrOn, g_postFx.hdrDown, g_postFx.hdrPasses, g_postFx.hdrMaxWeight, g_postFx.hdrThreshold, g_postFx.hdrFactor);
}

static const char* kPostVertCg = R"(
void main(float2 aPos, float2 aUV, float2 out vUV : TEXCOORD0, float4 out gl_Position : POSITION)
{
    gl_Position = float4(aPos, 0.0f, 1.0f);
    vUV = aUV;
}
)";
static const char* kPostBlurCg = R"(
uniform sampler2D Utex;
uniform float2 Ustep;
uniform float2 Ukw; // x: tap offset in texels, y: tap weight
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float2 o = Ustep * Ukw.x;
    float4 c = tex2D(Utex, vUV + o) + tex2D(Utex, vUV - o) + tex2D(Utex, vUV + float2(o.x, -o.y)) + tex2D(Utex, vUV + float2(-o.x, o.y));
    return float4(c.rgb * Ukw.y, 1.0f);
}
)";
static const char* kPostCompCg = R"(
uniform sampler2D Utex;
uniform float4 Uparams;
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float4 s = tex2D(Utex, vUV);
    return float4(s.rgb * Uparams.rgb, Uparams.a);
}
)";
static const char* kPostDownCg = R"(
uniform sampler2D Utex;
uniform float2 Ustep;
uniform float Uthr;
float3 BrightPass(float4 c)
{
    if (Uthr < 0.0f) return c.rgb; // the plain frame (the Blur haze)
    // the value retail held in its frame: lit x 0.5 (the HDR lighting scale), a Glow texel
    // x 0.5 (1 + glow)^2 (ps_unlit_*, glow = its alpha - INTERIM, see the M530 note)
    float a = c.a;
    float3 v = saturate(c.rgb * (0.5f * (1.0f + a) * (1.0f + a)));
    float l = dot(saturate(v - float3(Uthr, Uthr, Uthr)), float3(0.3f, 0.59f, 0.11f));
    return v * step(0.05f, l); // ps_glowthreshold: luminance + 0.45 > 0.5
}
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float3 t0 = BrightPass(tex2D(Utex, vUV + float2( Ustep.x,  Ustep.y)));
    float3 t1 = BrightPass(tex2D(Utex, vUV + float2(-Ustep.x,  Ustep.y)));
    float3 t2 = BrightPass(tex2D(Utex, vUV + float2( Ustep.x, -Ustep.y)));
    float3 t3 = BrightPass(tex2D(Utex, vUV + float2(-Ustep.x, -Ustep.y)));
    return float4((t0 + t1 + t2 + t3) * 0.25f, 1.0f);
}
)";
static const char* kPostCopyCg = R"(
uniform sampler2D Utex;
uniform float Ualpha; // PERF: 0 for the sky background (the world's emissive mask starts at 0), 1 for the screen copy
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    return float4(tex2D(Utex, vUV).rgb, Ualpha);
}
)";
static const char* kPostMotionBlurCg = R"(
uniform sampler2D Uprev;
uniform sampler2D Umask;
uniform float Uamount;
uniform float UmaskOn; // 0 = no blurmask texture in the data (the shader's own "no mask" branch: alpha = TFACTOR x previous.a)
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float4 p = tex2D(Uprev, vUV);
    float m = (UmaskOn > 0.5f) ? tex2D(Umask, vUV).a : 1.0f;
    return float4(p.rgb, Uamount * p.a * m);
}
)";
static const char* kPostFxaaCg = R"(
uniform sampler2D Utex;
uniform float2 Uinv;
uniform float Ualpha;
float luma(float3 c) { return c.r * 0.299f + c.g * 0.587f + c.b * 0.114f; }
float4 main(float2 vUV : TEXCOORD0) : COLOR
{
    float3 rgbM  = tex2D(Utex, vUV).rgb;
    float3 rgbNW = tex2D(Utex, vUV + float2(-Uinv.x, -Uinv.y)).rgb;
    float3 rgbNE = tex2D(Utex, vUV + float2( Uinv.x, -Uinv.y)).rgb;
    float3 rgbSW = tex2D(Utex, vUV + float2(-Uinv.x,  Uinv.y)).rgb;
    float3 rgbSE = tex2D(Utex, vUV + float2( Uinv.x,  Uinv.y)).rgb;
    float lM = luma(rgbM), lNW = luma(rgbNW), lNE = luma(rgbNE), lSW = luma(rgbSW), lSE = luma(rgbSE);
    float lMin = min(lM, min(min(lNW, lNE), min(lSW, lSE)));
    float lMax = max(lM, max(max(lNW, lNE), max(lSW, lSE)));
    float2 dir = float2(-((lNW + lNE) - (lSW + lSE)), ((lNW + lSW) - (lNE + lSE)));
    float dirReduce = max((lNW + lNE + lSW + lSE) * 0.03125f, 0.0078125f);
    float rcpDirMin = 1.0f / (min(abs(dir.x), abs(dir.y)) + dirReduce);
    dir = clamp(dir * rcpDirMin, float2(-8.0f, -8.0f), float2(8.0f, 8.0f)) * Uinv;
    float3 rgbA = 0.5f * (tex2D(Utex, vUV + dir * (1.0f / 3.0f - 0.5f)).rgb + tex2D(Utex, vUV + dir * (2.0f / 3.0f - 0.5f)).rgb);
    float3 rgbB = rgbA * 0.5f + 0.25f * (tex2D(Utex, vUV + dir * -0.5f).rgb + tex2D(Utex, vUV + dir * 0.5f).rgb);
    float lB = luma(rgbB);
    float3 outRgb = (lB < lMin || lB > lMax) ? rgbA : rgbB;
    return float4(outRgb, Ualpha);
}
)";
static GLuint g_postBlurProg = 0, g_postCompProg = 0, g_postDownProg = 0, g_postCopyProg = 0, g_postQuadVbo = 0;
static GLuint g_mbProg = 0, g_mbTex[2] = { 0, 0 }, g_mbFbo[2] = { 0, 0 };
static GLint g_mbUPrev = -1, g_mbUMask = -1, g_mbUAmount = -1, g_mbUMaskOn = -1;
static int g_mbCur = 0;
static bool g_mbHavePrev = false, g_mbOk = false;
static GLuint g_postFxaaProg = 0;
static GLint g_uFxTex = -1, g_uFxInv = -1, g_uFxAlpha = -1;
static bool g_fxaaOn = false;
static GLint g_uPbKw = -1;
static GLint g_uPbStep = -1, g_uPbTex = -1, g_uPcParams = -1, g_uPcTex = -1, g_uPdStep = -1, g_uPdTex = -1, g_uPyTex = -1, g_uPyAlpha = -1, g_uPdThr = -1;
static GLuint g_postTex[4] = { 0, 0, 0, 0 }, g_postFbo[4] = { 0, 0, 0, 0 }, g_postDepthRb = 0;
static GLuint g_postTexB = 0, g_postFboB = 0, g_postDepthRbB = 0;
static int g_worldTarget = 0;
static bool g_twoTargets = false;
static GLuint WorldFbo() { return (g_twoTargets && g_worldTarget == 1 && g_postFboB != 0) ? g_postFboB : g_postFbo[0]; }
static GLuint WorldTex() { return (g_twoTargets && g_worldTarget == 1 && g_postTexB != 0) ? g_postTexB : g_postTex[0]; }
static int g_postW[4] = { 0, 0, 0, 0 }, g_postH[4] = { 0, 0, 0, 0 };
static bool g_postOk = false;
static bool g_postActive = false;
static bool g_heatWanted = false;
static bool g_alphaMaskOff = false;
static int g_postDbg = 0;
static uint32_t g_postFboFrames = 0;
static uint64_t g_postUs = 0;
static uint64_t g_postStageUs[5] = { 0, 0, 0, 0, 0 };
static void InitWorldPostFx()
{
    auto prog = [](const char* fsrc, const char* what) -> GLuint {
        GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        if (!CompileSkinShader(vs, kPostVertCg, "post vertex") || !CompileSkinShader(fs, fsrc, what)) return 0;
        GLuint p = glCreateProgram();
        glAttachShader(p, vs); glAttachShader(p, fs);
        glBindAttribLocation(p, 0, "aPos"); glBindAttribLocation(p, 1, "aUV");
        glLinkProgram(p);
        GLint linked = 0; glGetProgramiv(p, GL_LINK_STATUS, &linked);
        return linked ? p : 0;
    };
    g_postBlurProg = prog(kPostBlurCg, "post blur");
    g_postCompProg = prog(kPostCompCg, "post composite");
    g_postDownProg = prog(kPostDownCg, "post downsize");
    g_postCopyProg = prog(kPostCopyCg, "post copy");
    g_postFxaaProg = prog(kPostFxaaCg, "post fxaa");
    g_mbProg = prog(kPostMotionBlurCg, "post motionblur");
    if (g_mbProg != 0)
    {
        g_mbUPrev = glGetUniformLocation(g_mbProg, "Uprev");
        g_mbUMask = glGetUniformLocation(g_mbProg, "Umask");
        g_mbUAmount = glGetUniformLocation(g_mbProg, "Uamount");
        g_mbUMaskOn = glGetUniformLocation(g_mbProg, "UmaskOn");
    }
    if (g_postBlurProg == 0 || g_postCompProg == 0 || g_postDownProg == 0 || g_postCopyProg == 0) { checkpoint("M471 post fx: programs FAILED - no glow/bloom"); return; }
    g_uPbStep = glGetUniformLocation(g_postBlurProg, "Ustep"); g_uPbTex = glGetUniformLocation(g_postBlurProg, "Utex");
    g_uPbKw = glGetUniformLocation(g_postBlurProg, "Ukw");
    g_uPcParams = glGetUniformLocation(g_postCompProg, "Uparams"); g_uPcTex = glGetUniformLocation(g_postCompProg, "Utex");
    g_uPdStep = glGetUniformLocation(g_postDownProg, "Ustep"); g_uPdTex = glGetUniformLocation(g_postDownProg, "Utex");
    g_uPdThr = glGetUniformLocation(g_postDownProg, "Uthr");
    g_uFxTex = glGetUniformLocation(g_postFxaaProg, "Utex");
    g_uFxInv = glGetUniformLocation(g_postFxaaProg, "Uinv");
    g_uFxAlpha = glGetUniformLocation(g_postFxaaProg, "Ualpha");
    g_uPyTex = glGetUniformLocation(g_postCopyProg, "Utex");
    g_uPyAlpha = glGetUniformLocation(g_postCopyProg, "Ualpha");
    const float quad[16] = { -1.0f, -1.0f, 0.0f, 0.0f,   1.0f, -1.0f, 1.0f, 0.0f,   -1.0f, 1.0f, 0.0f, 1.0f,   1.0f, 1.0f, 1.0f, 1.0f };
    glGenBuffers(1, &g_postQuadVbo);
    glBindBuffer(GL_ARRAY_BUFFER, g_postQuadVbo);
    glBufferData(GL_ARRAY_BUFFER, sizeof(quad), quad, GL_STATIC_DRAW);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    g_mbOk = (g_mbProg != 0);
    for (int i = 0; i < 2 && g_mbOk; ++i)
    {
        glGenTextures(1, &g_mbTex[i]);
        glBindTexture(GL_TEXTURE_2D, g_mbTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, SCREEN_W, SCREEN_H, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &g_mbFbo[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, g_mbFbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_mbTex[i], 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) g_mbOk = false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    checkpointf("MOTIONBLUR init: program %s, targets %dx%d %s, blurmask %s", g_mbProg ? "ok" : "FAILED",
                SCREEN_W, SCREEN_H, g_mbOk ? "complete" : "INCOMPLETE", LvlTex("blurmask") ? "uploaded" : "NOT uploaded");
    const int sizes[4][2] = { { SCREEN_W, SCREEN_H }, { SCREEN_W / 4, SCREEN_H / 4 }, { SCREEN_W / 4, SCREEN_H / 4 }, { SCREEN_W / 4, SCREEN_H / 4 } };
    bool ok = true;
    for (int i = 0; i < 4; ++i)
    {
        g_postW[i] = sizes[i][0]; g_postH[i] = sizes[i][1];
        glGenTextures(1, &g_postTex[i]);
        glBindTexture(GL_TEXTURE_2D, g_postTex[i]);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_postW[i], g_postH[i], 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &g_postFbo[i]);
        glBindFramebuffer(GL_FRAMEBUFFER, g_postFbo[i]);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_postTex[i], 0);
        if (i == 0)
        {
            glGenRenderbuffers(1, &g_postDepthRb);
            glBindRenderbuffer(GL_RENDERBUFFER, g_postDepthRb);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, g_postW[0], g_postH[0]);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_postDepthRb);
            glBindRenderbuffer(GL_RENDERBUFFER, 0);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) ok = false;
    }
    {
        glGenTextures(1, &g_postTexB);
        glBindTexture(GL_TEXTURE_2D, g_postTexB);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_postW[0], g_postH[0], 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &g_postFboB);
        glBindFramebuffer(GL_FRAMEBUFFER, g_postFboB);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_postTexB, 0);
        glGenRenderbuffers(1, &g_postDepthRbB);
        glBindRenderbuffer(GL_RENDERBUFFER, g_postDepthRbB);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, g_postW[0], g_postH[0]);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_postDepthRbB);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) ok = false;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    g_postOk = ok;
    if (ok)
    {
        g_skyFarW = SCREEN_W / 2; g_skyFarH = SCREEN_H / 2;
        glGenTextures(1, &g_skyFarTex);
        glBindTexture(GL_TEXTURE_2D, g_skyFarTex);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_skyFarW, g_skyFarH, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glGenFramebuffers(1, &g_skyFarFbo);
        glBindFramebuffer(GL_FRAMEBUFFER, g_skyFarFbo);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_skyFarTex, 0);
        {
            GLuint rb = 0; glGenRenderbuffers(1, &rb); glBindRenderbuffer(GL_RENDERBUFFER, rb);
            glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH_COMPONENT24, g_skyFarW, g_skyFarH);
            glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_ATTACHMENT, GL_RENDERBUFFER, rb);
        }
        if (glCheckFramebufferStatus(GL_FRAMEBUFFER) != GL_FRAMEBUFFER_COMPLETE) { glDeleteFramebuffers(1, &g_skyFarFbo); g_skyFarFbo = 0; }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glBindTexture(GL_TEXTURE_2D, 0);
        checkpointf("M541 sky far target: %s (%dx%d)", g_skyFarFbo ? "READY" : "INCOMPLETE - the old fog colour", g_skyFarW, g_skyFarH);
    }
    checkpointf("M471 post fx: %s (world target %dx%d + depth/stencil, blur %dx%d x2)", ok ? "READY" : "framebuffer INCOMPLETE - no glow/bloom",
        g_postW[0], g_postH[0], g_postW[1], g_postH[1]);
}
static bool ResizeWorldTarget(int w, int h)
{
    if (w < 64 || h < 64 || g_postTex[0] == 0) return false;
    if (w == g_postW[0] && h == g_postH[0]) return true;
    glBindTexture(GL_TEXTURE_2D, g_postTex[0]);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
    glBindRenderbuffer(GL_RENDERBUFFER, g_postDepthRb);
    glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
    glBindRenderbuffer(GL_RENDERBUFFER, 0);
    {
        glBindTexture(GL_TEXTURE_2D, g_postTexB);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, nullptr);
        glBindRenderbuffer(GL_RENDERBUFFER, g_postDepthRbB);
        glRenderbufferStorage(GL_RENDERBUFFER, GL_DEPTH24_STENCIL8, w, h);
        glBindRenderbuffer(GL_RENDERBUFFER, 0);
    }
    g_postW[0] = w; g_postH[0] = h;
    glBindFramebuffer(GL_FRAMEBUFFER, g_postFbo[0]);
    glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_postTex[0], 0);
    glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_postDepthRb);
    if (g_postFboB != 0)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, g_postFboB);
        glFramebufferTexture2D(GL_FRAMEBUFFER, GL_COLOR_ATTACHMENT0, GL_TEXTURE_2D, g_postTexB, 0);
        glFramebufferRenderbuffer(GL_FRAMEBUFFER, GL_DEPTH_STENCIL_ATTACHMENT, GL_RENDERBUFFER, g_postDepthRbB);
    }
    glBindFramebuffer(GL_FRAMEBUFFER, g_postFbo[0]);
    const bool ok = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    bool okB = true;
    if (g_postFboB != 0)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, g_postFboB);
        okB = glCheckFramebufferStatus(GL_FRAMEBUFFER) == GL_FRAMEBUFFER_COMPLETE;
    }
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0);
    return ok && okB;
}
static void UpdateDynamicResolution(float frameMs)
{
    if (g_dynResPinned > 0.0f)
    {
        int best = 0; float bd = 1e9f;
        for (int i = 0; i < kDynResN; ++i)
        { const float d = fabsf(kDynResSteps[i] - g_dynResPinned); if (d < bd) { bd = d; best = i; } }
        g_dynResStep = best;
        return;
    }
    if (!g_dynResOn) { g_dynResStep = 0; return; }
    g_dynResEwmaMs += (frameMs - g_dynResEwmaMs) * 0.06f;
    const float dt = frameMs * 0.001f;
    if (g_dynResUpHold > 0.0f) g_dynResUpHold -= dt;
    if (g_dynResProbeT >= 0.0f) g_dynResProbeT += dt;
    if (g_dynResSettle > 0.0f) { g_dynResSettle -= dt; return; }
    if (g_dynResProbeT > 4.0f) { g_dynResProbeT = -1.0f; g_dynResBackoff = 0; }
    if (g_dynResEwmaMs > 35.0f) { g_dynResBadT += dt; g_dynResGoodT = 0.0f; }
    else if (g_dynResEwmaMs < 34.5f) { g_dynResGoodT += dt; g_dynResBadT = 0.0f; }
    else { g_dynResBadT = 0.0f; g_dynResGoodT = 0.0f; }
    if (g_dynResBadT >= 1.0f && g_dynResStep < kDynResN - 1)
    {
        if (g_dynResProbeT >= 0.0f)
        {
            g_dynResUpHold = fminf(10.0f * (float)(1 << g_dynResBackoff), 60.0f);
            if (g_dynResBackoff < 3) ++g_dynResBackoff;
            g_dynResProbeT = -1.0f;
        }
        ++g_dynResStep; g_dynResBadT = g_dynResGoodT = 0.0f; g_dynResSettle = 1.5f;
    }
    else if (g_dynResGoodT >= 3.0f && g_dynResStep > 0 && g_dynResUpHold <= 0.0f)
    {
        --g_dynResStep; g_dynResGoodT = 0.0f; g_dynResSettle = 1.5f; g_dynResProbeT = 0.0f;
    }
}
struct HeatQuad { float p[4][3]; float c[3]; float strength; GLuint tex; };
static std::vector<HeatQuad> g_heatQuads;
static bool g_heatDebug = false;
static float g_heatVP[16];
static const char* kHeatVertCg = R"(
uniform float4x4 Umvp;
void main(float3 aPos, float3 aUVS, float3 out vUVS : TEXCOORD0, float4 out vClip : TEXCOORD1, float4 out gl_Position : POSITION)
{
    gl_Position = mul(float4(aPos, 1.0f), Umvp);
    vClip = gl_Position;
    vUVS = aUVS;
}
)";
static const char* kHeatFragCg = R"(
uniform sampler2D Uscene : TEXUNIT0;
uniform sampler2D Udist : TEXUNIT1;
uniform float Utime;
uniform float2 Uinv; // CLASSKIT: 1 / the screen size - WPOS -> the screen copy's uv
float4 main(float3 vUVS : TEXCOORD0, float4 vClip : TEXCOORD1, float4 coords : WPOS) : COLOR
{
    // BlendMode("BLUR"), the PS2's two passes (openbf re-fx.md 6.7, GS ALPHA 0x40 then 0x54): pass 1 writes
    // the particle's alpha (texture alpha x particle alpha) into the frame's alpha; pass 2 lays a blurred
    // low-res copy of the frame over it, (Cs - Cd) x Ad + Cd. The copy's blur radius is OURS (the PS2's
    // BlurRes copy size is unread): matched to the PS2 incinerator frame (_local/ps2/shots/classkit/b2.png).
    float w = saturate(vUVS.z * tex2D(Udist, vUVS.xy).a);
    // CLASSKIT: the pixel's own window position, not vClip.xy / w - a quad at the eye (the incinerator's haze
    // spawns at the muzzle) smeared the whole frame through the interpolated divide.
    float2 suv = float2(coords.x * Uinv.x, 1.0f - coords.y * Uinv.y); // WPOS is top-down, the copy bottom-up (seen flipped on device)
    const float rad = 0.035f; // OURS: tuned to the PS2 incinerator frame (classkit/b2 vs b3) - its copy is BlurRes low-res
    float3 sc = tex2D(Uscene, suv).rgb;
    float3 c = sc * 0.2f;
    c += tex2D(Uscene, suv + float2( rad, 0.0f)).rgb * 0.1f;  c += tex2D(Uscene, suv + float2(-rad, 0.0f)).rgb * 0.1f;
    c += tex2D(Uscene, suv + float2(0.0f,  rad)).rgb * 0.1f;  c += tex2D(Uscene, suv + float2(0.0f, -rad)).rgb * 0.1f;
    c += tex2D(Uscene, suv + float2( rad,  rad) * 0.7f).rgb * 0.1f; c += tex2D(Uscene, suv + float2(-rad,  rad) * 0.7f).rgb * 0.1f;
    c += tex2D(Uscene, suv + float2( rad, -rad) * 0.7f).rgb * 0.1f; c += tex2D(Uscene, suv + float2(-rad, -rad) * 0.7f).rgb * 0.1f;
    if (Utime < 0.0f) c.g += 0.35f * w; // autotest "heatdbg": the blur weight in green
    return float4(c, w); // blended (Cs - Cd) x A + Cd: overlapping particles compound, as the PS2's pass 2 does
}
)";
static GLuint g_heatProg = 0, g_heatVbo = 0; static GLint g_uHtMvp = -1, g_uHtTime = -1, g_uHtScene = -1, g_uHtDist = -1, g_uHtInv = -1;
static void DrawHeatHaze()
{
    if (g_heatQuads.empty() || g_postDbg == 1 || g_postDbg == 4) return;
    if (g_heatProg == 0)
    {
        GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        if (!CompileSkinShader(vs, kHeatVertCg, "heat vertex") || !CompileSkinShader(fs, kHeatFragCg, "heat fragment")) { g_heatQuads.clear(); g_heatProg = (GLuint)-1; return; }
        g_heatProg = glCreateProgram(); glAttachShader(g_heatProg, vs); glAttachShader(g_heatProg, fs);
        glBindAttribLocation(g_heatProg, 0, "aPos"); glBindAttribLocation(g_heatProg, 1, "aUVS");
        glLinkProgram(g_heatProg);
        g_uHtMvp = glGetUniformLocation(g_heatProg, "Umvp"); g_uHtTime = glGetUniformLocation(g_heatProg, "Utime");
        g_uHtScene = glGetUniformLocation(g_heatProg, "Uscene"); g_uHtDist = glGetUniformLocation(g_heatProg, "Udist"); g_uHtInv = glGetUniformLocation(g_heatProg, "Uinv");
        glGenBuffers(1, &g_heatVbo);
        checkpointf("M530 heat haze program: %s", g_uHtMvp >= 0 ? "READY" : "missing uniforms");
    }
    if (g_heatProg == (GLuint)-1) return;
    static std::vector<float> v; v.clear();
    static const float uv[4][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 1 } }; static const int tri[6] = { 0, 1, 2, 0, 2, 3 };
    if (g_heatQuads.empty()) return;
    for (const HeatQuad& q : g_heatQuads)
    {
        for (int t = 0; t < 6; ++t) { const int k = tri[t]; v.insert(v.end(), { q.p[k][0], q.p[k][1], q.p[k][2], uv[k][0], uv[k][1], q.strength }); }
    }
    glUseProgram(g_heatProg);
    glUniformMatrix4fv(g_uHtMvp, 1, GL_FALSE, g_heatVP);
    glUniform1f(g_uHtTime, (g_heatDebug ? -1.0f : 1.0f) * (0.001f + (float)(sceKernelGetProcessTimeWide() % 100000000ull) / 1e6f));
    if (g_uHtScene >= 0) glUniform1i(g_uHtScene, 0);
    if (g_uHtDist >= 0) glUniform1i(g_uHtDist, 1);
    if (g_uHtInv >= 0) glUniform2f(g_uHtInv, 1.0f / (float)SCREEN_W, 1.0f / (float)SCREEN_H);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_CULL_FACE);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, WorldTex());
    glBindBuffer(GL_ARRAY_BUFFER, g_heatVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), GL_DYNAMIC_DRAW);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 24, (const void*)0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 24, (const void*)12);
    for (size_t i = 0; i < g_heatQuads.size(); )
    {
        size_t j = i; while (j < g_heatQuads.size() && g_heatQuads[j].tex == g_heatQuads[i].tex) ++j;
        glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, g_heatQuads[i].tex); glActiveTexture(GL_TEXTURE0);
        if (g_heatQuads[i].tex != 0) glDrawArrays(GL_TRIANGLES, (GLint)(i * 6), (GLsizei)((j - i) * 6));
        i = j;
    }
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0);
    glUseProgram(0);
}
static void PostQuad()
{
    glBindBuffer(GL_ARRAY_BUFFER, g_postQuadVbo);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1);
    glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, 16, (const void*)0);
    glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 16, (const void*)8);
    glDrawArrays(GL_TRIANGLE_STRIP, 0, 4);
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
}
static void DrawSkyFarBackground()
{
    ApplyPass(PASS_SKY);
    const bool openAlpha = g_worldAlphaMask && g_opaqueAlphaWrite;
    if (openAlpha) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE); glDisable(GL_BLEND); glDisable(GL_CULL_FACE); glDisable(GL_ALPHA_TEST);
    glUseProgram(g_postCopyProg);
    if (g_uPyTex >= 0) glUniform1i(g_uPyTex, 0);
    if (g_uPyAlpha >= 0) glUniform1f(g_uPyAlpha, openAlpha ? 0.0f : 1.0f);
    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, g_skyFarTex);
    PostQuad();
    glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    ApplyPass(PASS_WORLD_BASELINE);
}
static void BeginWorldPostFxFrame(float deltaSec)
{
    if (g_dynResWarmup > 0.0f) g_dynResWarmup -= deltaSec;
    else if (!UiPausesGame()) UpdateDynamicResolution(deltaSec * 1000.0f);
    if (g_dynResApplied != g_dynResStep)
    {
        const float s = kDynResSteps[g_dynResStep];
        const int w = (int)((float)SCREEN_W * s + 0.5f), h = (int)((float)SCREEN_H * s + 0.5f);
        if (!ResizeWorldTarget(w, h))
        {
            g_dynResOn = false;
            g_dynResStep = 0; ResizeWorldTarget(SCREEN_W, SCREEN_H);
        }
        g_dynResApplied = g_dynResStep;
        checkpointf("M539 dynamic resolution: %.2f (world target %dx%d), step %d", kDynResSteps[g_dynResApplied],
            g_postW[0], g_postH[0], g_dynResApplied);
    }
    const bool glow = g_postFx.blurOn && g_postFx.blurMode == 1 && g_postFx.blurBlend > 0.0f;
    const bool scaled = g_dynResApplied > 0;
    g_postActive = g_postOk && ((g_postFxEnabled && (glow || g_postFx.hdrOn)) || scaled || g_postDbg == 1 || g_heatWanted);
    g_worldAlphaMask = g_postActive && g_postFx.hdrOn && !g_alphaMaskOff;
    glBindFramebuffer(GL_FRAMEBUFFER, g_postActive ? WorldFbo() : 0);
    if (g_postActive) glViewport(0, 0, g_postW[0] >> g_resabShift, g_postH[0] >> g_resabShift);
    else glViewport(0, 0, SCREEN_W >> g_resabShift, SCREEN_H >> g_resabShift);
    if (g_postActive) ++g_postFboFrames;
}
static void DrawWorldPostFx()
{
    g_postUs = 0;
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    if (g_skyFarU[0] > 0.5f)
    {
        glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0);
        g_skyFarU[0] = 0.0f;
    }
    if (!g_postActive) return;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    const bool glow = g_postFx.blurOn && g_postFx.blurMode == 1 && g_postFx.blurBlend > 0.0f && g_postDbg != 1 && g_postDbg != 3;
    const bool hdrOn = g_postFx.hdrOn && g_postDbg != 1 && g_postDbg != 2;
    const bool mbLive = g_mbOk && g_mblur.on && g_mblur.amount > 0.0f && !g_motionBlurOldDbg && g_postDbg != 1;
    g_worldAlphaMask = false;
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE); glDisable(GL_STENCIL_TEST);
    glDisable(GL_ALPHA_TEST); glDisable(GL_BLEND);
    glDisable(GL_LIGHTING); glDisable(GL_FOG);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    glActiveTexture(GL_TEXTURE0);
    glEnable(GL_TEXTURE_2D);
    glUseProgram(g_postDownProg);
    if (g_uPdTex >= 0) glUniform1i(g_uPdTex, 0);
    { const float st[2] = { 1.0f / (float)g_postW[0], 1.0f / (float)g_postH[0] }; glUniform2fv(g_uPdStep, 1, st); }
    glBindTexture(GL_TEXTURE_2D, WorldTex());
    if (hdrOn)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, g_postFbo[1]);
        glViewport(0, 0, g_postW[1], g_postH[1]);
        if (g_uPdThr >= 0) glUniform1f(g_uPdThr, g_postFx.hdrThreshold);
        PostQuad();
    }
    if (glow)
    {
        glBindFramebuffer(GL_FRAMEBUFFER, g_postFbo[3]);
        glViewport(0, 0, g_postW[3], g_postH[3]);
        if (g_uPdThr >= 0) glUniform1f(g_uPdThr, -1.0f);
        PostQuad();
    }
    uint64_t ts = sceKernelGetProcessTimeWide(); g_postStageUs[0] += ts - t0;
    int bloomTex = 1;
    if (hdrOn)
    {
        glUseProgram(g_postBlurProg);
        if (g_uPbTex >= 0) glUniform1i(g_uPbTex, 0);
        { const float st[2] = { 1.0f / (float)g_postW[1], 1.0f / (float)g_postH[1] }; glUniform2fv(g_uPbStep, 1, st); }
        const int n = g_postFx.hdrPasses;
        for (int pass = 0; pass < n; ++pass)
        {
            const int dst = (bloomTex == 1) ? 2 : 1;
            const float kw[2] = { (float)pass + 0.5f, 0.25f + (g_postFx.hdrMaxWeight - 1.0f) * (float)pass / (float)n };
            glUniform2fv(g_uPbKw, 1, kw);
            glBindFramebuffer(GL_FRAMEBUFFER, g_postFbo[dst]);
            glViewport(0, 0, g_postW[dst], g_postH[dst]);
            glBindTexture(GL_TEXTURE_2D, g_postTex[bloomTex]);
            PostQuad();
            bloomTex = dst;
        }
    }
    { const uint64_t tn = sceKernelGetProcessTimeWide(); g_postStageUs[1] += tn - ts; ts = tn; }
    glBindFramebuffer(GL_FRAMEBUFFER, mbLive ? g_mbFbo[g_mbCur] : 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    const bool useFxaa = g_fxaaOn && g_postFxaaProg != 0;
    glUseProgram(useFxaa ? g_postFxaaProg : g_postCopyProg);
    if (useFxaa)
    {
        if (g_uFxTex >= 0) glUniform1i(g_uFxTex, 0);
        if (g_uFxInv >= 0) glUniform2f(g_uFxInv, 1.0f / (float)g_postW[0], 1.0f / (float)g_postH[0]);
        if (g_uFxAlpha >= 0) glUniform1f(g_uFxAlpha, 1.0f);
    }
    else
    {
        if (g_uPyTex >= 0) glUniform1i(g_uPyTex, 0);
        if (g_uPyAlpha >= 0) glUniform1f(g_uPyAlpha, 1.0f);
    }
    glBindTexture(GL_TEXTURE_2D, WorldTex());
    PostQuad();
    DrawHeatHaze();
    { const uint64_t tn = sceKernelGetProcessTimeWide(); g_postStageUs[2] += tn - ts; ts = tn; }
    glUseProgram(g_postCompProg);
    if (g_uPcTex >= 0) glUniform1i(g_uPcTex, 0);
    glEnable(GL_BLEND);
    const float kPostIntensity = 0.75f;
    if (glow)
    {
        const float a = g_postFx.blurBlend * kPostIntensity;
        const float hz[4] = { 1.0f, 1.0f, 1.0f, a };
        glUniform4fv(g_uPcParams, 1, hz);
        glBindTexture(GL_TEXTURE_2D, g_postTex[3]);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        PostQuad();
    }
    if (hdrOn)
    {
        const float g = g_postFx.hdrFactor;
        const float bl[4] = { g, g, g, 1.0f };
        glUniform4fv(g_uPcParams, 1, bl);
        glBindTexture(GL_TEXTURE_2D, g_postTex[bloomTex]);
        glBlendFunc(GL_ONE, GL_ONE);
        PostQuad();
    }
    glDisable(GL_BLEND);
    glUseProgram(0);
    glBindTexture(GL_TEXTURE_2D, 0);
    { const uint64_t tn = sceKernelGetProcessTimeWide(); g_postStageUs[3] += tn - ts; ts = tn; }
    if (mbLive)
    {
        if (g_mbHavePrev)
        {
            glUseProgram(g_mbProg);
            if (g_mbUPrev >= 0) glUniform1i(g_mbUPrev, 0);
            if (g_mbUMask >= 0) glUniform1i(g_mbUMask, 1);
            if (g_mbUAmount >= 0) glUniform1f(g_mbUAmount, g_mblur.amount);
            const GLuint mask = g_motionBlurNoMaskDbg ? 0 : LvlTex("blurmask");
            if (g_mbUMaskOn >= 0) glUniform1f(g_mbUMaskOn, mask != 0 ? 1.0f : 0.0f);
            if (mask != 0) { glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, mask); glActiveTexture(GL_TEXTURE0); }
            glBindTexture(GL_TEXTURE_2D, g_mbTex[g_mbCur ^ 1]);
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
            PostQuad();
            glDisable(GL_BLEND);
            glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0);
        }
        glBindFramebuffer(GL_FRAMEBUFFER, 0);
        glViewport(0, 0, SCREEN_W, SCREEN_H);
        glUseProgram(g_postCopyProg);
        if (g_uPyTex >= 0) glUniform1i(g_uPyTex, 0);
        if (g_uPyAlpha >= 0) glUniform1f(g_uPyAlpha, 1.0f);
        glBindTexture(GL_TEXTURE_2D, g_mbTex[g_mbCur]);
        PostQuad();
        glUseProgram(0);
        glBindTexture(GL_TEXTURE_2D, 0);
        g_mbHavePrev = true;
        g_mbCur ^= 1;
        ++g_motionBlurFrames;
    }
    else g_mbHavePrev = false;
    { const uint64_t tn = sceKernelGetProcessTimeWide(); g_postStageUs[3] += tn - ts; ts = tn; }
    glDepthMask(GL_TRUE);
    glClear(GL_DEPTH_BUFFER_BIT | GL_STENCIL_BUFFER_BIT);
    g_postStageUs[4] += sceKernelGetProcessTimeWide() - ts;
    g_postUs = sceKernelGetProcessTimeWide() - t0;
}

struct FxEmitterInst;
struct FxParticle
{
    float p[3], v[3], v0[3], age = 0.0f, size0 = 1.0f, col0[4] = { 1, 1, 1, 1 }, rot = 0.0f, rotVel = 0.0f;
    std::vector<FxEmitterInst>* kids = nullptr;
};
struct FxEmitterInst
{
    const FxEmitterDef* def = nullptr;
    float t = 0.0f, delay = 0.0f, nextBurst = 0.0f; int spawned = 0, maxN = 0;
    bool infinite = false;
    float lastOrigin[3] = { 0, 0, 0 }; bool haveLast = false;
    std::vector<FxParticle> parts;
};
struct FxInstance { std::vector<FxEmitterInst> ems; float pos[3]; uint32_t owner = 0; bool stopped = false;
                    bool oriented = false; float basis[9];
                    bool culled = false;
                    bool stageFx = false; };
static bool g_fxDistanceCull = true;
static const float kFxWorldCullDist = 60.0f;
static const float* g_fxBasis = nullptr;
static bool OrdnancePosById(uint32_t id, float out[3]);
static std::vector<FxInstance> g_fxLive;
static uint32_t g_fxParticlesDrawn = 0;
static size_t g_stageFxLive = 0;

static void FxInitEmitter(FxEmitterInst& e, const FxEmitterDef* d, bool allowInfinite = false)
{
    e.def = d; e.t = 0.0f; e.delay = d->startDelay.Pick(); e.nextBurst = 0.0f; e.spawned = 0;
    e.infinite = allowInfinite && d->maxParticles.lo < 0.0f;
    e.maxN = e.infinite ? (1 << 30) : (int)(d->maxParticles.Pick() + 0.5f);
    if (!e.infinite && e.maxN > 64) e.maxN = 64;
}
static void FxFreeParticle(FxParticle& p) { delete p.kids; p.kids = nullptr; }
static void FxSpawn(FxEmitterInst& e, const float origin[3], const float parentVel[3])
{
    const FxEmitterDef& d = *e.def;
    FxParticle p;
    float dir[3] = { d.px.Pick(), d.py.Pick(), d.pz.Pick() };
    float off[3] = { d.ox.Pick(), d.oy.Pick(), d.oz.Pick() };
    if (g_fxBasis)
    {
        const float* B = g_fxBasis; const float a[3] = { dir[0], dir[1], dir[2] }, o[3] = { off[0], off[1], off[2] };
        for (int i = 0; i < 3; ++i) { dir[i] = B[i] * a[0] + B[3 + i] * a[1] + B[6 + i] * a[2]; off[i] = B[i] * o[0] + B[3 + i] * o[1] + B[6 + i] * o[2]; }
    }
    const float dl = sqrtf(dir[0] * dir[0] + dir[1] * dir[1] + dir[2] * dir[2]);
    float n[3] = { 0, 1, 0 }; if (dl > 1e-5f) { n[0] = dir[0] / dl; n[1] = dir[1] / dl; n[2] = dir[2] / dl; }
    const float ps = d.posScale.Pick(), vs = d.velScale.Pick(), iv = d.inheritVel.Pick();
    for (int i = 0; i < 3; ++i)
    {
        p.p[i] = origin[i] + off[i] + (d.spread ? dir[i] * ps : n[i] * ps);
        p.v[i] = n[i] * vs + parentVel[i] * iv;
        p.v0[i] = p.v[i];
    }
    p.size0 = d.size.Pick() * d.gSize;
    const float c[3] = { d.c0.Pick(), d.c1.Pick(), d.c2.Pick() };
    p.col0[0] = c[0] / 255.0f; p.col0[1] = c[1] / 255.0f; p.col0[2] = c[2] / 255.0f;
    p.col0[3] = d.alpha.Pick() / 255.0f * d.gAlpha;
    p.rot = d.startRot.Pick() * 0.0174533f; p.rotVel = d.rotVel.Pick() * 0.0174533f;
    if (d.type == 1 && !d.children.empty())
    {
        p.kids = new std::vector<FxEmitterInst>(d.children.size());
        for (size_t i = 0; i < d.children.size(); ++i) FxInitEmitter((*p.kids)[i], &d.children[i]);
    }
    e.parts.push_back(p);
}
static float FxScaleAt(const std::vector<FxKey>& keys, float a)
{
    float s = 1.0f, t0 = 0.0f;
    for (const FxKey& k : keys)
    {
        const float t1 = t0 + k.life;
        const float target = (k.kind == 1) ? k.v[0] : s;
        if (a <= t1) { const float u = (k.life > 1e-5f) ? (a - t0) / k.life : 1.0f; return s + (target - s) * u; }
        s = target; t0 = t1;
    }
    return s;
}
static void FxColourAt(const std::vector<FxKey>& keys, const float c0[4], float a, float out[4])
{
    float c[4] = { c0[0], c0[1], c0[2], c0[3] }; float t0 = 0.0f;
    for (const FxKey& k : keys)
    {
        const float t1 = t0 + k.life;
        float tgt[4] = { c[0], c[1], c[2], c[3] };
        if (k.kind == 2) for (int i = 0; i < 4; ++i) tgt[i] = c[i] + k.v[i] / 255.0f;
        else if (k.kind == 3) for (int i = 0; i < 4; ++i) tgt[i] = k.v[i] / 255.0f;
        else if (k.kind == 1) for (int i = 0; i < 4; ++i) tgt[i] = c[i] * k.v[0];
        if (a <= t1) { const float u = (k.life > 1e-5f) ? (a - t0) / k.life : 1.0f; for (int i = 0; i < 4; ++i) out[i] = c[i] + (tgt[i] - c[i]) * u; return; }
        for (int i = 0; i < 4; ++i) c[i] = tgt[i];
        t0 = t1;
    }
    for (int i = 0; i < 4; ++i) out[i] = c[i];
}
static void FxHsvToRgb(float h, float s, float v, float out[3])
{
    h = fmodf(h, 1.0f) * 6.0f; const int i = (int)h; const float f = h - i, p = v * (1 - s), q = v * (1 - s * f), t = v * (1 - s * (1 - f));
    switch (i) { case 0: out[0]=v; out[1]=t; out[2]=p; break; case 1: out[0]=q; out[1]=v; out[2]=p; break; case 2: out[0]=p; out[1]=v; out[2]=t; break;
                 case 3: out[0]=p; out[1]=q; out[2]=v; break; case 4: out[0]=t; out[1]=p; out[2]=v; break; default: out[0]=v; out[1]=p; out[2]=q; }
}
static bool FxStepEmitter(FxEmitterInst& e, const float origin[3], const float parentVel[3], float dt, float camDist, bool emitting = true)
{
    const FxEmitterDef& d = *e.def;
    e.t += dt;
    const bool inLod = camDist <= d.maxLod;
    if (d.rideAlong)
    {
        if (e.haveLast)
            for (FxParticle& p : e.parts)
                for (int a = 0; a < 3; ++a) p.p[a] += origin[a] - e.lastOrigin[a];
        for (int a = 0; a < 3; ++a) e.lastOrigin[a] = origin[a];
        e.haveLast = true;
    }
    if (!emitting) e.spawned = e.maxN;
    if (e.t >= e.delay && e.spawned < e.maxN)
    {
        e.nextBurst -= dt;
        while (e.nextBurst <= 0.0f && e.spawned < e.maxN)
        {
            const int n = (int)(d.burstCount.Pick() + 0.5f);
            for (int i = 0; i < n && e.spawned < e.maxN; ++i) { if (inLod && (!e.infinite || e.parts.size() < 64)) FxSpawn(e, origin, parentVel); ++e.spawned; }
            const float bd = d.burstDelay.Pick();
            e.nextBurst += (bd > 0.0005f) ? bd : 1e9f;
            if (bd <= 0.0005f) break;
        }
    }
    for (size_t i = 0; i < e.parts.size(); )
    {
        FxParticle& p = e.parts[i];
        p.age += dt;
        bool kidsAlive = false;
        if (p.kids) for (FxEmitterInst& k : *p.kids) kidsAlive |= FxStepEmitter(k, p.p, p.v, dt, camDist);
        if (p.age >= d.life && !kidsAlive) { FxFreeParticle(p); e.parts[i] = e.parts.back(); e.parts.pop_back(); continue; }
        if (p.age < d.life)
        {
            const float vsc = FxScaleAt(d.posKeys, p.age);
            float acc[3] = { 0, 0, 0 }; float t0 = 0.0f;
            for (const FxKey& k : d.posKeys) { if (p.age >= t0 && p.age < t0 + k.life && k.kind == 4) { acc[0] = k.v[0]; acc[1] = k.v[1]; acc[2] = k.v[2]; } t0 += k.life; }
            for (int a = 0; a < 3; ++a) { p.v0[a] += acc[a] * dt; p.v[a] = p.v0[a] * vsc; p.p[a] += p.v[a] * dt; }
            p.rot += p.rotVel * dt;
        }
        ++i;
    }
    return e.spawned < e.maxN || !e.parts.empty();
}
void SpawnEffect(const std::string& name, const Vector3& at, size_t maxLive)
{
    if (name.empty()) return;
    auto it = g_fxDefs.find(LibSWBF2::FNV::Hash(String(name.c_str())));
    if (it == g_fxDefs.end()) { static std::set<std::string> s_missing; if (s_missing.insert(name).second) checkpointf("M461 effect \"%s\" not found", name.c_str()); return; }
    if (g_fxLive.size() - g_stageFxLive >= maxLive) return;
    FxInstance inst; inst.pos[0] = at.m_X; inst.pos[1] = at.m_Y; inst.pos[2] = at.m_Z;
    inst.ems.resize(it->second.emitters.size());
    for (size_t i = 0; i < it->second.emitters.size(); ++i) FxInitEmitter(inst.ems[i], &it->second.emitters[i]);
    g_fxLive.push_back(std::move(inst));
}
static const uint32_t UNIT_FX_OWNER = 0xE0000000u;
static const uint32_t UNIT_FX_PLAYER = 0x0FFFFFFFu;
struct UnitFxPos { float p[3]; uint32_t frame; bool live; bool haveBasis = false; float basis[9] = { 1,0,0, 0,1,0, 0,0,1 }; };
static std::map<uint32_t, UnitFxPos> g_unitFxPos;
static uint32_t g_unitFxFrame = 0;
static bool SpawnEffectAttached(const std::string& name, const Vector3& at, uint32_t owner, bool stageFx = false);
static void UnitFxKeep(uint32_t who, const Vector3& feet, const char* fx)
{
    const uint32_t owner = UNIT_FX_OWNER | (who & UNIT_FX_PLAYER);
    UnitFxPos& u = g_unitFxPos[owner];
    const bool fresh = !u.live || g_unitFxFrame - u.frame > 1;
    u.p[0] = feet.m_X; u.p[1] = feet.m_Y + 1.0f; u.p[2] = feet.m_Z; u.frame = g_unitFxFrame;
    if (fresh) u.live = SpawnEffectAttached(fx, Vector3(u.p[0], u.p[1], u.p[2]), owner);
}
static const uint32_t JET_FX_KEY = 0x04000000u;
static void JetFxKeep(uint32_t who, const Vector3& at, const char* fx, const float* basis = nullptr);
static void JetFxCheckOnce()
{
    static bool s_done = false; if (s_done || g_fxDefs.empty()) return; s_done = true;
    std::set<std::string> seen;
    for (const auto& kv : g_unitClassLoadout)
        if (!kv.second.jetEffect.empty() && seen.insert(kv.second.jetEffect).second)
            checkpointf("JETFX class \"%s\" JetEffect \"%s\": %s", kv.first.c_str(), kv.second.jetEffect.c_str(),
                        g_fxDefs.count(LibSWBF2::FNV::Hash(String(kv.second.jetEffect.c_str()))) ? "loaded" : "NOT LOADED");
}
static void JetFxKeep(uint32_t who, const Vector3& at, const char* fx, const float* basis)
{
    const uint32_t owner = UNIT_FX_OWNER | JET_FX_KEY | (who & 0x03FFFFFFu);
    UnitFxPos& u = g_unitFxPos[owner];
    const bool fresh = !u.live || g_unitFxFrame - u.frame > 1;
    u.p[0] = at.m_X; u.p[1] = at.m_Y; u.p[2] = at.m_Z; u.frame = g_unitFxFrame;
    u.haveBasis = basis != nullptr;
    if (basis != nullptr) for (int i = 0; i < 9; ++i) u.basis[i] = basis[i];
    if (fresh) { u.live = SpawnEffectAttached(fx, at, owner); static int s_n = 0; if (s_n++ < 3) checkpointf("JETFX \"%s\" attached: %s", fx, u.live ? "yes" : "no"); }
}
static const uint32_t POWERUP_FX_KEY = 0x08000000u;
static const uint32_t POWERUP_FX_PLAYER = 0x03FFFFFFu;
static uint32_t PowerupFxOwner(uint32_t who) { return UNIT_FX_OWNER | POWERUP_FX_KEY | (who & 0x03FFFFFFu); }
static bool PowerupFxActive(uint32_t who)
{
    const uint32_t owner = PowerupFxOwner(who);
    for (const FxInstance& fx : g_fxLive) if (fx.owner == owner) return !fx.stopped;
    return false;
}
static void PowerupFxKeep(uint32_t who, const Vector3& at, const char* fx)
{
    const uint32_t owner = PowerupFxOwner(who);
    UnitFxPos& u = g_unitFxPos[owner];
    u.p[0] = at.m_X; u.p[1] = at.m_Y; u.p[2] = at.m_Z; u.frame = g_unitFxFrame;
    if (!PowerupFxActive(who))
    {
        u.live = SpawnEffectAttached(fx, at, owner);
        if (!u.live) { static int s_fail = 0; if (s_fail++ < 3) checkpointf("PUPFX \"%s\" attach FAILED (live %u, budget 32)", fx, (unsigned)g_fxLive.size()); }
    }
}
struct PowerupFxArm { std::string fx; bool seen = false; };
static std::map<uint32_t, PowerupFxArm> g_pupFxArmed;
static void PowerupFxArm_(uint32_t who, const char* fx) { g_pupFxArmed[PowerupFxOwner(who)] = PowerupFxArm{ fx, false }; }
static void PowerupFxDisarm(uint32_t who) { g_pupFxArmed.erase(PowerupFxOwner(who)); }
static void PowerupFxTick(uint32_t who, const Vector3& at)
{
    auto it = g_pupFxArmed.find(PowerupFxOwner(who));
    if (it == g_pupFxArmed.end()) return;
    if (PowerupFxActive(who)) { it->second.seen = true; PowerupFxKeep(who, at, it->second.fx.c_str()); return; }
    if (it->second.seen) { g_pupFxArmed.erase(it); return; }
    PowerupFxKeep(who, at, it->second.fx.c_str());
}
static bool PowerupFxPos(uint32_t who, float out[3])
{
    const uint32_t owner = PowerupFxOwner(who);
    for (const FxInstance& fx : g_fxLive) if (fx.owner == owner) { out[0] = fx.pos[0]; out[1] = fx.pos[1]; out[2] = fx.pos[2]; return true; }
    return false;
}
static void SpawnEffectAimed(const std::string& name, const Vector3& at, const Vector3& fwd, size_t maxLive = 24)
{
    const size_t before = g_fxLive.size();
    SpawnEffect(name, at, maxLive);
    if (g_fxLive.size() == before) return;
    FxInstance& fx = g_fxLive.back();
    float z[3] = { fwd.m_X, fwd.m_Y, fwd.m_Z };
    const float zl = sqrtf(z[0] * z[0] + z[1] * z[1] + z[2] * z[2]); if (zl < 1e-5f) return;
    for (float& c : z) c /= zl;
    float x[3] = { z[2], 0.0f, -z[0] };
    float xl = sqrtf(x[0] * x[0] + x[2] * x[2]); if (xl < 1e-4f) { x[0] = 1.0f; x[2] = 0.0f; xl = 1.0f; }
    x[0] /= xl; x[2] /= xl;
    const float y[3] = { z[1] * x[2] - z[2] * x[1], z[2] * x[0] - z[0] * x[2], z[0] * x[1] - z[1] * x[0] };
    for (int i = 0; i < 3; ++i) { fx.basis[i] = x[i]; fx.basis[3 + i] = y[i]; fx.basis[6 + i] = z[i]; }
    fx.oriented = true;
}
static bool SpawnEffectAttached(const std::string& name, const Vector3& at, uint32_t owner, bool stageFx)
{
    if (name.empty() || owner == 0) return false;
    auto it = g_fxDefs.find(LibSWBF2::FNV::Hash(String(name.c_str())));
    if (it == g_fxDefs.end()) { static std::set<std::string> s_missing; if (s_missing.insert(name).second) checkpointf("M462 trail effect \"%s\" not found", name.c_str()); return false; }
    if (!stageFx && g_fxLive.size() - g_stageFxLive >= 32) return false;
    FxInstance inst; inst.pos[0] = at.m_X; inst.pos[1] = at.m_Y; inst.pos[2] = at.m_Z; inst.owner = owner;
    inst.stageFx = stageFx;
    inst.ems.resize(it->second.emitters.size());
    for (size_t i = 0; i < it->second.emitters.size(); ++i) FxInitEmitter(inst.ems[i], &it->second.emitters[i],  true);
    g_fxLive.push_back(std::move(inst));
    if (stageFx) ++g_stageFxLive;
    return true;
}
struct WorldFxEmitter { std::string name; Vector3 pos; float dMin = -1.0f, dMax = -1.0f, timer = 0.0f; bool live = false;
                        bool enabled = true;
                        bool stage = false; };
static std::vector<WorldFxEmitter> g_worldFx;
static const uint32_t WORLD_FX_OWNER = 0xF0000000u;
static bool g_stageFxNearOld = false;
static void UpdateWorldFx(float dt, const Vector3& camPos)
{
    int liveN = 0; for (const WorldFxEmitter& w : g_worldFx) liveN += (w.live && !w.stage) ? 1 : 0;
    for (size_t i = 0; i < g_worldFx.size(); ++i)
    {
        WorldFxEmitter& w = g_worldFx[i];
        if (w.stage && !g_stageFxNearOld) continue;
        if (!w.enabled) { w.live = false; continue; }
        const float dx = w.pos.m_X - camPos.m_X, dy = w.pos.m_Y - camPos.m_Y, dz = w.pos.m_Z - camPos.m_Z;
        const bool near = dx * dx + dy * dy + dz * dz < 50.0f * 50.0f;
        if (w.dMin > 0.0f)
        {
            w.timer -= dt;
            if (near && w.timer <= 0.0f) { SpawnEffect(w.name, w.pos, 32); w.timer = w.dMin + FxRand() * fmaxf(0.0f, w.dMax - w.dMin); }
        }
        else if (near && !w.live && liveN < 8) { if (SpawnEffectAttached(w.name, w.pos, WORLD_FX_OWNER | (uint32_t)i)) { w.live = true; ++liveN; } }
        else if (!near && w.live) { w.live = false; --liveN; }
    }
}
struct FxVert { float x, y, z, u, v; uint8_t r, g, b, a; };
static void FxCollect(const FxEmitterInst& e, const float right[3], const float up[3], std::vector<FxVert>* batches, std::vector<std::pair<GLuint, bool>>& keys)
{
    const FxEmitterDef& d = *e.def;
    for (const FxParticle& p : e.parts)
    {
        if (p.kids) for (const FxEmitterInst& k : *p.kids) FxCollect(k, right, up, batches, keys);
        if (d.type != 0 && d.type != 2) continue;
        if (p.age >= d.life) continue;
        FxEmitterDef& md = const_cast<FxEmitterDef&>(d);
        if (!md.texLooked) { md.tex = LvlTex(md.texName.c_str()); md.texLooked = true; }
        float col[4]; FxColourAt(d.colKeys, p.col0, p.age, col);
        float rgb[3] = { col[0], col[1], col[2] };
        if (d.hsv) FxHsvToRgb(col[0], col[1], col[2], rgb);
        float a = col[3]; if (d.fadeIn > 0.0f && p.age < d.fadeIn) a *= p.age / d.fadeIn;
        if (a <= 0.004f) continue;
        const float sz = p.size0 * FxScaleAt(d.sizeKeys, p.age);
        float ax[3], ay[3];
        if (d.type == 2)
        {
            const float vl = sqrtf(p.v[0]*p.v[0] + p.v[1]*p.v[1] + p.v[2]*p.v[2]) + 1e-5f;
            for (int i = 0; i < 3; ++i) { ay[i] = p.v[i] / vl * (sz + d.sparkLen * vl * 0.05f); ax[i] = right[i] * sz * 0.25f; }
        }
        else if (d.flat)
        {
            const float cs = cosf(p.rot) * sz, sn = sinf(p.rot) * sz;
            ax[0] = cs; ax[1] = 0.0f; ax[2] = sn;
            ay[0] = -sn; ay[1] = 0.0f; ay[2] = cs;
        }
        else
        {
            const float cs = cosf(p.rot) * sz, sn = sinf(p.rot) * sz;
            for (int i = 0; i < 3; ++i) { ax[i] = right[i] * cs + up[i] * sn; ay[i] = -right[i] * sn + up[i] * cs; }
        }
        if (d.blur > 0.0f)
        {
            if (g_heatQuads.size() < 24)
            {
                HeatQuad q; q.tex = d.tex; q.strength = fminf(1.0f, a);
                const float sx[4] = { -1, 1, 1, -1 }, sy[4] = { -1, -1, 1, 1 };
                for (int k = 0; k < 4; ++k) for (int i = 0; i < 3; ++i) q.p[k][i] = p.p[i] + ax[i] * sx[k] + ay[i] * sy[k];
                for (int i = 0; i < 3; ++i) q.c[i] = p.p[i];
                g_heatQuads.push_back(q);
            }
            continue;
        }
        size_t bi = 0;
        for (; bi < keys.size(); ++bi) if (keys[bi].first == d.tex && keys[bi].second == d.additive) break;
        if (bi == keys.size()) { if (keys.size() >= 16) continue; keys.push_back({ d.tex, d.additive }); }
        std::vector<FxVert>& out = batches[bi];
        const uint8_t R = (uint8_t)(fminf(1.0f, fmaxf(0.0f, rgb[0])) * 255), G = (uint8_t)(fminf(1.0f, fmaxf(0.0f, rgb[1])) * 255),
                      B = (uint8_t)(fminf(1.0f, fmaxf(0.0f, rgb[2])) * 255), A = (uint8_t)(fminf(1.0f, a) * 255);
        const float cx = p.p[0], cy = p.p[1], cz = p.p[2];
        float u0 = 0.0f, u1 = 1.0f, t0 = 0.0f, t1 = 1.0f;
        if (d.animFrames > 0)
        {
            int f = (int)(p.age / d.animFrameTime);
            f = d.animLoop ? (f % d.animFrames) : std::min(f, d.animFrames - 1);
            const float cw = 1.0f / (float)d.animCols, rh = 1.0f / (float)d.animRows;
            u0 = (float)(f % d.animCols) * cw; u1 = u0 + cw;
            t0 = (float)(f / d.animCols) * rh; t1 = t0 + rh;
        }
        const FxVert v0{ cx - ax[0] - ay[0], cy - ax[1] - ay[1], cz - ax[2] - ay[2], u0, t1, R, G, B, A };
        const FxVert v1{ cx + ax[0] - ay[0], cy + ax[1] - ay[1], cz + ax[2] - ay[2], u1, t1, R, G, B, A };
        const FxVert v2{ cx + ax[0] + ay[0], cy + ax[1] + ay[1], cz + ax[2] + ay[2], u1, t0, R, G, B, A };
        const FxVert v3{ cx - ax[0] + ay[0], cy - ax[1] + ay[1], cz - ax[2] + ay[2], u0, t0, R, G, B, A };
        out.push_back(v0); out.push_back(v1); out.push_back(v2); out.push_back(v0); out.push_back(v2); out.push_back(v3);
        ++g_fxParticlesDrawn;
    }
}
static void UpdateAndDrawEffects(float dt, const float view[16], const Vector3& camPos)
{
    g_fxParticlesDrawn = 0;
    g_heatWanted = !g_heatQuads.empty();
    g_heatQuads.clear();
    ++g_unitFxFrame;
    JetFxCheckOnce();
    if (g_dbgSkip & 1) return;
    if (g_fxLive.empty()) return;
    { float P[16]; glGetFloatv(GL_PROJECTION_MATRIX, P); Mat4MultiplySm(P, view, g_heatVP); }
    const float zero[3] = { 0, 0, 0 };
    for (size_t i = 0; i < g_fxLive.size(); )
    {
        FxInstance& fx = g_fxLive[i];
        if ((fx.owner & 0xF0000000u) == UNIT_FX_OWNER)
        {
            auto uit = g_unitFxPos.find(fx.owner);
            if (uit == g_unitFxPos.end() || g_unitFxFrame - uit->second.frame > 1) { fx.stopped = true; if (uit != g_unitFxPos.end()) g_unitFxPos.erase(uit); }
            else
            {
                fx.pos[0] = uit->second.p[0]; fx.pos[1] = uit->second.p[1]; fx.pos[2] = uit->second.p[2];
                fx.oriented = uit->second.haveBasis;
                if (fx.oriented) for (int bi = 0; bi < 9; ++bi) fx.basis[bi] = uit->second.basis[bi];
            }
        }
        else if ((fx.owner & WORLD_FX_OWNER) == WORLD_FX_OWNER)
        { const size_t wi = fx.owner & ~WORLD_FX_OWNER; if (!fx.stopped && (wi >= g_worldFx.size() || !g_worldFx[wi].live)) fx.stopped = true; }
        else if (fx.owner != 0 && !fx.stopped && !OrdnancePosById(fx.owner, fx.pos)) fx.stopped = true;
        fx.culled = false;
        if (g_fxDistanceCull && (fx.owner & WORLD_FX_OWNER) == WORLD_FX_OWNER)
        {
            const float fdx = fx.pos[0] - camPos.m_X, fdz = fx.pos[2] - camPos.m_Z;
            fx.culled = fdx * fdx + fdz * fdz > kFxWorldCullDist * kFxWorldCullDist;
        }
        if (fx.culled) { ++i; continue; }
        const float dx = fx.pos[0] - camPos.m_X, dy = fx.pos[1] - camPos.m_Y, dz = fx.pos[2] - camPos.m_Z;
        const float camDist = sqrtf(dx * dx + dy * dy + dz * dz);
        bool alive = false;
        g_fxBasis = fx.oriented ? fx.basis : nullptr;
        for (FxEmitterInst& e : fx.ems) alive |= FxStepEmitter(e, fx.pos, zero, dt, camDist, !fx.stopped);
        g_fxBasis = nullptr;
        if (!alive)
        {
            if (fx.stageFx)
            {
                if (g_stageFxLive > 0) --g_stageFxLive;
                const size_t wi = fx.owner & ~WORLD_FX_OWNER;
                if (wi < g_worldFx.size()) g_worldFx[wi].live = false;
            }
            g_fxLive[i] = std::move(g_fxLive.back());
            g_fxLive.pop_back();
            continue;
        }
        ++i;
    }
    const float right[3] = { view[0], view[4], view[8] }, up[3] = { view[1], view[5], view[9] };
    static std::vector<FxVert> batches[16];
    std::vector<std::pair<GLuint, bool>> keys;
    for (auto& b : batches) b.clear();
    for (const FxInstance& fx : g_fxLive) { if (fx.culled) continue; for (const FxEmitterInst& e : fx.ems) FxCollect(e, right, up, batches, keys); }
    const size_t heatCollected = g_heatQuads.size();
    if (!g_heatQuads.empty() && g_placedForScripts != nullptr && g_uniqueModelsForAnim != nullptr)
        for (size_t i = 0; i < g_heatQuads.size(); )
        {
            const HeatQuad& q = g_heatQuads[i];
            Vector3 d(q.c[0] - camPos.m_X, q.c[1] - camPos.m_Y, q.c[2] - camPos.m_Z);
            const float l = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
            float hd = 0.0f; Vector3 hp;
            if (l > 3.0f && FireRayHitTest(camPos, Vector3(d.m_X / l, d.m_Y / l, d.m_Z / l), l - 2.5f, *g_uniqueModelsForAnim, *g_placedForScripts, hd, hp, SIZE_MAX, true, nullptr))
            { g_heatQuads[i] = g_heatQuads.back(); g_heatQuads.pop_back(); continue; }
            ++i;
        }
    { static float s_hl = 0.0f; s_hl += dt; if (heatCollected > 0 && s_hl > 5.0f) { s_hl = 0.0f; checkpointf("M530 heat haze: %u particle(s), %u in view, tex %u, strength %.3f", (unsigned)heatCollected, (unsigned)g_heatQuads.size(), g_heatQuads.empty() ? 0u : (unsigned)g_heatQuads[0].tex, g_heatQuads.empty() ? 0.0f : g_heatQuads[0].strength); } }
    if (keys.empty()) return;
    glEnable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    for (size_t b = 0; b < keys.size(); ++b)
    {
        if (batches[b].empty()) continue;
        if (keys[b].first != 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, keys[b].first); } else glDisable(GL_TEXTURE_2D);
        glBlendFunc(GL_SRC_ALPHA, keys[b].second ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        const FxVert* v = batches[b].data();
        glVertexPointer(3, GL_FLOAT, sizeof(FxVert), &v->x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(FxVert), &v->u);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(FxVert), &v->r);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)batches[b].size());
    }
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE);
    ApplyPass(PASS_INSTANCES);
}

static std::vector<FxInstance> g_fxSky;
static void SpawnSkyEffect(const std::string& name, const Vector3& atDome)
{
    auto it = g_fxDefs.find(LibSWBF2::FNV::Hash(String(name.c_str())));
    if (it == g_fxDefs.end()) { checkpointf("M468 sky effect \"%s\" not found", name.c_str()); return; }
    FxInstance inst; inst.pos[0] = atDome.m_X; inst.pos[1] = atDome.m_Y; inst.pos[2] = atDome.m_Z;
    inst.ems.resize(it->second.emitters.size());
    for (size_t i = 0; i < it->second.emitters.size(); ++i) FxInitEmitter(inst.ems[i], &it->second.emitters[i],  true);
    g_fxSky.push_back(std::move(inst));
}
static void UpdateAndDrawSkyEffects(float dt)
{
    if (g_fxSky.empty() || (g_dbgSkip & 1)) return;
    const float zero[3] = { 0, 0, 0 };
    for (FxInstance& fx : g_fxSky)
    {
        const float camDist = sqrtf(fx.pos[0] * fx.pos[0] + fx.pos[1] * fx.pos[1] + fx.pos[2] * fx.pos[2]);
        for (FxEmitterInst& e : fx.ems) FxStepEmitter(e, fx.pos, zero, dt, camDist, true);
    }
    float mv[16]; glGetFloatv(GL_MODELVIEW_MATRIX, mv);
    float right[3] = { mv[0], mv[4], mv[8] }, up[3] = { mv[1], mv[5], mv[9] };
    const float rl = sqrtf(right[0] * right[0] + right[1] * right[1] + right[2] * right[2]) + 1e-9f;
    const float ul = sqrtf(up[0] * up[0] + up[1] * up[1] + up[2] * up[2]) + 1e-9f;
    for (int i = 0; i < 3; ++i) { right[i] /= rl; up[i] /= ul; }
    static std::vector<FxVert> batches[16];
    std::vector<std::pair<GLuint, bool>> keys;
    for (auto& b : batches) b.clear();
    const uint32_t drawnBefore = g_fxParticlesDrawn;
    for (const FxInstance& fx : g_fxSky) for (const FxEmitterInst& e : fx.ems) FxCollect(e, right, up, batches, keys);
    g_fxParticlesDrawn = drawnBefore;
    if (keys.empty()) return;
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    glDisable(GL_ALPHA_TEST);
    glEnable(GL_BLEND);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    for (size_t b = 0; b < keys.size(); ++b)
    {
        if (batches[b].empty()) continue;
        if (keys[b].first != 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, keys[b].first); } else glDisable(GL_TEXTURE_2D);
        glBlendFunc(GL_SRC_ALPHA, keys[b].second ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA);
        const FxVert* v = batches[b].data();
        glVertexPointer(3, GL_FLOAT, sizeof(FxVert), &v->x);
        glTexCoordPointer(2, GL_FLOAT, sizeof(FxVert), &v->u);
        glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(FxVert), &v->r);
        glDrawArrays(GL_TRIANGLES, 0, (GLsizei)batches[b].size());
    }
    glDisableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisable(GL_BLEND);
}

static uint32_t s_skyRandState = 0x9E3779B9u;
static bool SkyRandOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "skyrandold")) s_read = 1; }
    }
    return s_read == 1;
}
static float SkyRand(float lo, float hi)
{
    if (SkyRandOldToken()) return lo + (hi - lo) * ((float)rand() / (float)RAND_MAX);
    s_skyRandState = s_skyRandState * 1664525u + 1013904223u;
    return lo + (hi - lo) * (float)((s_skyRandState >> 8) & 0xFFFFFFu) / (float)0x1000000;
}
static bool SkyRandBit()
{
    if (SkyRandOldToken()) return (rand() & 1) != 0;
    s_skyRandState = s_skyRandState * 1664525u + 1013904223u;
    return (s_skyRandState >> 16) & 1u;
}
static void SkyObjectRespawn(const SkyObjectDef& d, SkyObjectInst& o, const Vector3& camPos, bool anywhere)
{
    const float a = SkyRand(0.0f, 6.2831853f);
    const float rMin = d.distance * SkyRand(0.7f, 1.0f);
    const float half = sqrtf(fmaxf(0.0f, d.distance * d.distance * 1.21f - rMin * rMin));
    const float along = anywhere ? SkyRand(-half, half) : -half;
    const float side = SkyRandBit() ? 1.0f : -1.0f;
    const float n[2] = { cosf(a), sinf(a) }, t[2] = { -n[1] * side, n[0] * side };
    o.p[0] = camPos.m_X + n[0] * rMin + t[0] * along;
    o.p[2] = camPos.m_Z + n[1] * rMin + t[1] * along;
    o.p[1] = camPos.m_Y + SkyRand(d.hLo, d.hHi);
    const float fwd = SkyRand(d.vz[0], d.vz[1]), lat = SkyRand(d.vx[0], d.vx[1]);
    o.v[0] = t[0] * fwd + n[0] * lat; o.v[2] = t[1] * fwd + n[1] * lat;
    o.v[1] = SkyRand(d.vy[0], d.vy[1]);
    o.age = 0.0f; o.life = (d.lifeTime > 0.0f) ? d.lifeTime : 1e9f; o.live = true;
}
static void UpdateAndDrawSkyObjects(float dt, const Vector3& camPos, const std::vector<ModelData>& uniqueModels)
{
    if (g_skyObjects.size() != g_skyObjectDefs.size())
    {
        g_skyObjects.assign(g_skyObjectDefs.size(), {});
        for (size_t i = 0; i < g_skyObjectDefs.size(); ++i)
        {
            g_skyObjects[i].resize((size_t)std::max(0, std::min(SkyObjectLiveCount(g_skyObjectDefs[i].geometry.c_str(), g_skyObjectDefs[i].count), 32)));
            for (SkyObjectInst& o : g_skyObjects[i]) SkyObjectRespawn(g_skyObjectDefs[i], o, camPos, true);
        }
    }
    glDisable(GL_CULL_FACE);
    glDisable(GL_DEPTH_TEST);
    glDepthMask(GL_FALSE);
    glDisable(GL_LIGHTING);
    glDisable(GL_FOG);
    for (size_t i = 0; i < g_skyObjectDefs.size(); ++i)
    {
        const SkyObjectDef& d = g_skyObjectDefs[i];
        if (d.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[d.modelIndex];
        for (SkyObjectInst& o : g_skyObjects[i])
        {
            for (int k = 0; k < 3; ++k) { o.v[k] += d.acc[k] * dt; o.p[k] += o.v[k] * dt; }
            o.age += dt;
            const float dx = o.p[0] - camPos.m_X, dz = o.p[2] - camPos.m_Z;
            if (o.age > o.life || dx * dx + dz * dz > d.distance * d.distance * 1.25f) SkyObjectRespawn(d, o, camPos, false);
            const float sp = sqrtf(o.v[0] * o.v[0] + o.v[1] * o.v[1] + o.v[2] * o.v[2]) + 1e-6f;
            glPushMatrix();
            glTranslatef(o.p[0] - camPos.m_X, o.p[1] - camPos.m_Y, o.p[2] - camPos.m_Z);
            glRotatef(atan2f(o.v[0], o.v[2]) * 57.29578f, 0.0f, 1.0f, 0.0f);
            glRotatef(-asinf(fmaxf(-1.0f, fminf(1.0f, o.v[1] / sp))) * 57.29578f, 1.0f, 0.0f, 0.0f);
            for (const SegmentData& sd : md.segments)
            {
                if (sd.transparent) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); } else glDisable(GL_BLEND);
                if (sd.hardedged) { glEnable(GL_ALPHA_TEST); glAlphaFunc(GL_GREATER, 0.5f); } else glDisable(GL_ALPHA_TEST);
                if (sd.texId != 0) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sd.texId); } else glDisable(GL_TEXTURE_2D);
                glEnableClientState(GL_VERTEX_ARRAY);
                if (sd.interleavedVbo != 0)
                {
                    glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
                    glVertexPointer(3, GL_FLOAT, 32, (const void*)0);
                    if (sd.uvs != nullptr) { glEnableClientState(GL_TEXTURE_COORD_ARRAY); glTexCoordPointer(2, GL_FLOAT, 32, (const void*)24); }
                    else glDisableClientState(GL_TEXTURE_COORD_ARRAY);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
                    glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
                    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
                    glBindBuffer(GL_ARRAY_BUFFER, 0);
                }
                else if (sd.verts != nullptr)
                {
                    glVertexPointer(3, GL_FLOAT, 0, sd.verts);
                    if (sd.uvs != nullptr) { glEnableClientState(GL_TEXTURE_COORD_ARRAY); glTexCoordPointer(2, GL_FLOAT, 0, sd.uvs); }
                    else glDisableClientState(GL_TEXTURE_COORD_ARRAY);
                    glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, sd.indices);
                }
            }
            glPopMatrix();
        }
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);
    glDisable(GL_BLEND);
    glDisable(GL_ALPHA_TEST);
}

static uint16_t g_hudBarW = 0, g_hudBarH = 0;
static GLuint g_hudBarTexId = 0;

static GLuint g_laserTexRed = 0;
static GLuint g_laserTexBlue = 0;
struct ReticulePiece
{
    std::vector<float> tris2D;
    bool valid = false;
};
static ReticulePiece g_reticuleShape, g_reticuleBullseye, g_reticuleOutline;
static ReticulePiece g_reticuleHit, g_reticuleCriticalHit;
static ReticulePiece g_reticuleRocketLock;
float g_reticuleHitTimer = 0.0f;
float g_reticuleCritTimer = 0.0f;
static float g_reticuleHitR = 1.0f / 255.0f;
static float g_reticuleHitG = 86.0f / 255.0f;
static float g_reticuleHitB = 213.0f / 255.0f;

static bool HitWhiteOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char tb[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); s = strstr(tb, "hitwhiteold") != nullptr; } }
    return s == 1;
}
void SetReticuleHitColorForTeam(int team)
{
    if (team <= 0 && !HitWhiteOldToken()) { g_reticuleHitR = 1.0f; g_reticuleHitG = 1.0f; g_reticuleHitB = 1.0f; return; }
    if (!HitMarkerIsFriendly(team, g_playerTeam) && IsHostile(g_playerTeam, team)) { g_reticuleHitR = 150.0f / 255.0f; g_reticuleHitG = 30.0f / 255.0f; g_reticuleHitB = 30.0f / 255.0f; }
    else                                          { g_reticuleHitR = 1.0f / 255.0f;   g_reticuleHitG = 86.0f / 255.0f; g_reticuleHitB = 213.0f / 255.0f; }
}

static void LoadReticulePiece(Level* lvl, const char* meshName, ReticulePiece& out)
{
    const Model* m = lvl->GetModel(String(meshName));
    if (m == nullptr) { logf("ResolveHudAssets: real reticule mesh \"%s\" not found\n", meshName); return; }
    const List<Segment>& segs = m->GetSegments();
    for (uint32_t si = 0; si < (uint32_t)segs.Size(); ++si)
    {
        uint32_t vC = 0; Vector3* vp = nullptr;
        uint32_t iC = 0; uint16_t* ip = nullptr;
        segs[si].GetVertexBuffer(vC, vp);
        segs[si].GetIndexBuffer(iC, ip);
        if (vp == nullptr || ip == nullptr || vC == 0 || iC == 0) continue;

        auto emit = [&](uint16_t idx)
        {
            if (idx >= vC) return;
            out.tris2D.push_back(vp[idx].m_X);
            out.tris2D.push_back(vp[idx].m_Y);
        };

        const ETopology topo = segs[si].GetTopology();
        if (topo == ETopology::TriangleStrip)
        {
            for (uint32_t i = 0; i + 2 < iC; ++i)
            {
                const uint16_t a = ip[i], b = ip[i + 1], c = ip[i + 2];
                if (a == b || b == c || a == c) continue;
                if ((i & 1) == 0) { emit(a); emit(b); emit(c); }
                else              { emit(a); emit(c); emit(b); }
            }
        }
        else
        {
            for (uint32_t i = 0; i + 2 < iC; i += 3)
            {
                emit(ip[i]); emit(ip[i + 1]); emit(ip[i + 2]);
            }
        }
    }
    out.valid = (out.tris2D.size() >= 6);
    logf("ResolveHudAssets: real reticule mesh \"%s\" loaded (%u triangle vert(s))\n",
        meshName, (unsigned)(out.tris2D.size() / 2));
}

static float g_camTiltDeg = 10.0f;
static bool g_retTiltOld = false;
static float g_camZoomFactor = 1.0f;
static int g_hudTargetAI = -1;
static float g_assistNudgeDeg = 0.0f;
static float assistFrictionX = 1.0f;
static bool g_optAimAssist = true, g_optAutoAim = true, g_optStickyReticule = true;

