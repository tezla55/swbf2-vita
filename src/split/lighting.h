
float g_sunWorldDir[3] = { 0.412f, 0.225f, -0.883f };
static float g_sunLightDir[3] = { 0.0f, 0.0f, 0.0f }; static bool g_sunLightDirOk = false;
static float g_sunColor[3]    = { 0.862745f, 0.862745f, 0.862745f };
static float g_light2WorldDir[3] = { 0.0f, 1.0f, 0.0f }, g_light2Color[3] = { 0.0f, 0.0f, 0.0f }, g_light2EyeDir[3] = { 0.0f, 1.0f, 0.0f };
static bool g_sunStatic = true;
static float g_staticSunPct = -1.0f;
static float StaticSunK() { return g_staticSunPct >= 0.0f ? g_staticSunPct * 0.01f : (g_sunStatic ? 0.0f : 0.35f); }
static float g_shadowFactor = 0.55f;
static bool g_shadowFactorFromBake = false;
static float g_ambTop[3]      = { 227.0f / 255.0f, 206.0f / 255.0f, 114.0f / 255.0f };
static float g_ambBottom[3]   = { 139.0f / 255.0f, 112.0f / 255.0f, 55.0f / 255.0f };
static float g_viewUpEye[3]   = { 0.0f, 1.0f, 0.0f };
static float g_shadowLightDir[3] = { 0.3660f, 0.5000f, -0.7849f };

struct SkyDomeModelDef
{
    std::string geometry;
    float offset = 0.0f;
    float movementScale = 1.0f;
    float rotSpeed = 0.0f;
    float rotAxis[3] = { 0.0f, 1.0f, 0.0f };
    std::vector<std::pair<std::string, std::string>> effects;
};
struct SkyObjectDef
{
    std::string geometry; int count = 0;
    float hLo = 0, hHi = 0, vx[2] = { 0, 0 }, vy[2] = { 0, 0 }, vz[2] = { 0, 0 }, acc[3] = { 0, 0, 0 };
    float distance = 500.0f, inDir = 0.0f, lifeTime = 0.0f;
    size_t modelIndex = (size_t)-1;
};
struct SkyObjectInst { float p[3], v[3], age = 0.0f, life = 0.0f; bool live = false; };
static std::vector<SkyObjectDef> g_skyObjectDefs;
static std::vector<std::vector<SkyObjectInst>> g_skyObjects;
static float g_skyAngleDeg = 0.0f;
static float g_skyAmbient[3] = { 1.0f, 1.0f, 1.0f };
SkySceneInfo g_skyScene;
static void LoadSkySceneInfo(const Level* lvl)
{
    if (lvl == nullptr) return;
    const uint32_t H_SKYINFO = 0x06c0d3e6u, H_FOGCOLOR = 0x023b1fceu, H_FOGRANGE = 0xcf49a8d4u,
                   H_NEARSCENE = 0x50551c9au, H_FARSCENE = 0x01192b7bu;
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Skydome);
    for (size_t c = 0; c < cfgs.Size() && !g_skyScene.read; ++c)
    {
        List<const Field*> si = cfgs[c]->GetFields(H_SKYINFO);
        if (si.Size() == 0) continue;
        g_skyScene.read = true;
        const LibSWBF2::Wrappers::Scope& sc = si[0]->m_Scope;
        auto f1 = [&](uint32_t h) -> const Field* { List<const Field*> l = sc.GetFields(h); return l.Size() > 0 ? l[0] : nullptr; };
        if (const Field* f = f1(H_FOGCOLOR))
            for (int i = 0; i < 3 && i < f->GetNumValues(); ++i) g_skyScene.fogColor[i] = f->GetFloat((uint8_t)i) / 255.0f;
        if (const Field* f = f1(H_FOGRANGE))
            if (f->GetNumValues() >= 2) { g_skyScene.fogNear = f->GetFloat(0); g_skyScene.fogFar = f->GetFloat(1); g_skyScene.fogRangeSet = true; }
        if (const Field* f = f1(H_NEARSCENE))
            for (int i = 0; i < 4 && i < f->GetNumValues(); ++i) { g_skyScene.nearScene[i] = f->GetFloat((uint8_t)i); g_skyScene.nearSceneN = i + 1; }
        if (const Field* f = f1(H_FARSCENE))
            for (int i = 0; i < 2 && i < f->GetNumValues(); ++i) { g_skyScene.farScene[i] = f->GetFloat((uint8_t)i); g_skyScene.farSceneN = i + 1; }
    }
    if (g_consoleOverlay)
    {
        auto get = [&](const char* k) -> const std::vector<float>* {
            std::string key = g_map.code + "|" + k; for (char& ch : key) ch = (char)tolower((unsigned char)ch);
            auto it = g_consoleSky.find(key); return it == g_consoleSky.end() ? nullptr : &it->second; };
        if (get("NearSceneRange") || get("FarSceneRange") || get("FogColor"))
        {
            g_skyScene.read = true;
            if (const auto* v = get("FogColor")) for (int i = 0; i < 3 && i < (int)v->size(); ++i) g_skyScene.fogColor[i] = (*v)[(size_t)i] / 255.0f;
            g_skyScene.fogRangeSet = false;
            if (const auto* v = get("FogRange")) if (v->size() >= 2) { g_skyScene.fogNear = (*v)[0]; g_skyScene.fogFar = (*v)[1]; g_skyScene.fogRangeSet = true; }
            if (const auto* v = get("NearSceneRange")) { g_skyScene.nearSceneN = 0; for (size_t i = 0; i < v->size() && i < 4; ++i) g_skyScene.nearScene[i] = (*v)[i], g_skyScene.nearSceneN = (int)i + 1; }
            if (const auto* v = get("FarSceneRange")) { g_skyScene.farSceneN = 0; for (size_t i = 0; i < v->size() && i < 2; ++i) g_skyScene.farScene[i] = (*v)[i], g_skyScene.farSceneN = (int)i + 1; }
            g_skyScene.depthFade = g_skyScene.farSceneN >= 1 && g_skyScene.farScene[g_skyScene.farSceneN - 1] <= 0.0f && g_skyScene.nearSceneN >= 3;
            logf("CONSOLE DATA: %s SkyInfo from the PS2 map: near scene %.1f..%.1f, far %.0f, fog %s, depth fade %d\n", g_map.code.c_str(),
                 g_skyScene.nearScene[1], g_skyScene.nearScene[g_skyScene.nearSceneN - 1], g_skyScene.farSceneN ? g_skyScene.farScene[g_skyScene.farSceneN - 1] : -1.0f,
                 g_skyScene.fogRangeSet ? "set" : "none", (int)g_skyScene.depthFade);
        }
    }
}
struct LowResSheet
{
    bool cfg = false;
    std::string tex; float maxDist = 2000.0f, texScale = 1.0f;
    std::string detail; float detailScale = 1.0f;
    float extent = 2048.0f;
    float gridUnit = 8.0f;
    bool loaded = false;
    std::vector<float> vtx;
    std::vector<uint16_t> idx;
    struct Patch { float mn[3], mx[3]; uint32_t first; };
    std::vector<Patch> patches;
    uint32_t stripLen = 0;
    GLuint vbo = 0, ibo = 0, glTex = 0, glDetail = 0;
    GLuint prog = 0; GLint uMvp = -1, uTex = -1, uDet = -1, uDetail = -1, uFog = -1, uFogC = -1, uCam = -1; bool progTried = false;
};
static LowResSheet g_lowRes;
extern const int g_fightOff = getenv("SWBF2_FIGHT_OFF") ? atoi(getenv("SWBF2_FIGHT_OFF")) : 0;
static bool g_playerFiredSince = false;
static size_t g_playerPlacedIdx = SIZE_MAX;
static size_t g_playerWeaponPlacedIdx = SIZE_MAX;
static float  g_playerStealthInv = 0.0f;
static bool g_ps2Lighting = true;
static bool g_terrainColorDarkening = false;
static std::vector<uint16_t> g_ps2ColrGrid; static uint32_t g_ps2ColrN = 0; static float g_ps2ColrGu = 0.0f; static bool g_ps2ColrMirror = false;
static float SoldierLumiTint(float x, float z)
{
    if (!g_terrainColorDarkening || g_ps2ColrGrid.empty() || !g_ps2Lighting) return 1.0f;
    if (g_ps2ColrMirror) z = -z;
    const int n = (int)g_ps2ColrN;
    int ix = (int)lroundf((x + 0.5f * n * g_ps2ColrGu) / g_ps2ColrGu), iz = (int)lroundf((z + (0.5f * n - 1.0f) * g_ps2ColrGu) / g_ps2ColrGu);
    ix = ix < 0 ? 0 : ix >= n ? n - 1 : ix; iz = iz < 0 ? 0 : iz >= n ? n - 1 : iz;
    const uint16_t c = g_ps2ColrGrid[(size_t)iz * n + (size_t)ix];
    const float lumi = (float)(((c >> 5) & 31) * 8) / 255.0f;
    return fminf(1.2f * lumi + 0.3f, 1.0f);
}
static const Field* FindFieldDeep(const List<const Field*>& fields, uint32_t h, int depth = 0)
{
    for (size_t i = 0; i < fields.Size(); ++i)
    {
        if (fields[i]->GetNameHash() == h) return fields[i];
        if (depth < 4) { const Field* f = FindFieldDeep(fields[i]->m_Scope.GetFields(), h, depth + 1); if (f != nullptr) return f; }
    }
    return nullptr;
}
static void LoadLowResTerrainConfig(const Level* lvl)
{
    g_lowRes = LowResSheet();
    if (lvl == nullptr) return;
    const uint32_t H_LOWRES = 0xddf0c29eu, H_TEXTURE = 0x3c6468f4u, H_MAXDIST = 0xe6915cf6u, H_TEXSCALE = 0x6d9b436eu,
                   H_DETAIL = 0x3f2e0eafu, H_DETAILSCALE = 0x6021b96fu;
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Skydome);
    for (size_t c = 0; c < cfgs.Size() && !g_lowRes.cfg; ++c)
    {
        const Field* lr = FindFieldDeep(cfgs[c]->GetFields(), H_LOWRES);
        if (lr == nullptr) continue;
        g_lowRes.cfg = true;
        const List<const Field*> body = lr->m_Scope.GetFields();
        if (const Field* f = FindFieldDeep(body, H_TEXTURE)) g_lowRes.tex = f->GetString(0).Buffer();
        if (const Field* f = FindFieldDeep(body, H_MAXDIST)) g_lowRes.maxDist = f->GetFloat(0);
        if (const Field* f = FindFieldDeep(body, H_TEXSCALE)) g_lowRes.texScale = f->GetFloat(0);
        if (const Field* f = FindFieldDeep(body, H_DETAIL)) g_lowRes.detail = f->GetString(0).Buffer();
        if (const Field* f = FindFieldDeep(body, H_DETAILSCALE)) g_lowRes.detailScale = f->GetFloat(0);
    }
    g_terrainColorDarkening = false;
    for (size_t c = 0; c < cfgs.Size() && !g_terrainColorDarkening; ++c)
        if (FindFieldDeep(cfgs[c]->GetFields(), 0xd8a93a22u) != nullptr || FindFieldDeep(cfgs[c]->GetFields(), 0xed4a20e6u) != nullptr)
            g_terrainColorDarkening = true;
    logf("SHADOWS: TerrainColorDarkening %s\n", g_terrainColorDarkening ? "ON (soldiers take the LUMI tint)" : "off");
    if (g_lowRes.cfg && !g_lowRes.tex.empty()) GrabLvlTexture(lvl, g_lowRes.tex.c_str());
    if (const char* pk = getenv("SWBF2_TEXPEEK"))
    {
        GrabLvlTexture(lvl, pk);
        if (g_lvlTexPixels.count(pk))
        {
            const LvlTexPixels& e = g_lvlTexPixels[pk]; double m[4] = {};
            for (size_t i = 0; i < e.px.size(); ++i) m[i & 3] += e.px[i];
            const double n = fmax(1.0, (double)e.w * e.h);
            logf("TEXPEEK \"%s\" %ux%u mean rgba %.0f %.0f %.0f %.0f\n", pk, e.w, e.h, m[0] / n, m[1] / n, m[2] / n, m[3] / n);
            for (uint32_t r = 0; r < e.h; r += (e.h >= 16 ? e.h / 16 : 1))
            {
                double sa = 0; int mn = 255, mx = 0;
                for (uint32_t c = 0; c < e.w; ++c) { const int a = e.px[((size_t)r * e.w + c) * 4 + 3]; sa += a; mn = a < mn ? a : mn; mx = a > mx ? a : mx; }
                logf("TEXPEEK row %u alpha mean %.0f min %d max %d\n", r, sa / e.w, mn, mx);
            }
            FILE* pf = fopen("peek.ppm", "wb"); if (pf) { fprintf(pf, "P6\n%u %u\n255\n", e.w, e.h); for (size_t i = 0; i < (size_t)e.w * e.h; ++i) fwrite(&e.px[i * 4], 1, 3, pf); fclose(pf); }
        }
    }
    if (g_lowRes.cfg && g_lvlTexPixels.count(g_lowRes.tex))
    {
        const LvlTexPixels& e = g_lvlTexPixels[g_lowRes.tex]; double m[4] = {};
        for (size_t i = 0; i < e.px.size(); ++i) m[i & 3] += e.px[i];
        const double n = fmax(1.0, (double)e.w * e.h);
        logf("FARSCENE sheet texture \"%s\" %ux%u mean rgba %.0f %.0f %.0f %.0f\n", g_lowRes.tex.c_str(), e.w, e.h, m[0] / n, m[1] / n, m[2] / n, m[3] / n);
        if (getenv("SWBF2_SHEETDUMP")) { FILE* pf = fopen("sheet.ppm", "wb"); if (pf) { fprintf(pf, "P6\n%u %u\n255\n", e.w, e.h); for (size_t i = 0; i < (size_t)e.w * e.h; ++i) fwrite(&e.px[i * 4], 1, 3, pf); fclose(pf); } }
    }
    if (g_lowRes.cfg && !g_lowRes.detail.empty()) GrabLvlTexture(lvl, g_lowRes.detail.c_str());
}
static void LoadLowResSheet(const std::string& lvlPath)
{
    if (!g_lowRes.cfg) return;
    if (g_consoleOverlay && g_map.code == "tat2") { logf("FARSCENE sheet: tat2 - none on the PS2 disc (re-lowr.md 4), not drawn\n"); return; }
    FILE* f = fopen(lvlPath.c_str(), "rb");
    if (f == nullptr) return;
    auto hdr = [&](long at, char tag[4], uint32_t& size) -> bool { if (fseek(f, at, SEEK_SET) != 0) return false; uint8_t b[8];
        if (fread(b, 1, 8, f) != 8) return false; memcpy(tag, b, 4); size = (uint32_t)b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) | ((uint32_t)b[7] << 24); return true; };
    auto findIn = [&](long at, long end, const char* want, long& outAt, uint32_t& outSize) -> bool {
        char t[4]; uint32_t sz = 0;
        while (at + 8 <= end && hdr(at, t, sz)) { if (memcmp(t, want, 4) == 0) { outAt = at; outSize = sz; return true; } at += 8 + (long)sz; at = (at + 3) & ~3L; }
        return false; };
    long a = 0, tA = 0, pA = 0, lA = 0; uint32_t sz = 0, tS = 0, pS = 0, lS = 0;
    char t[4];
    bool ok = hdr(0, t, sz) && memcmp(t, "ucfb", 4) == 0;
    ok = ok && findIn(8, 8 + (long)sz, "tern", tA, tS) && findIn(tA + 8, tA + 8 + (long)tS, "PCHS", pA, pS)
            && findIn(pA + 8, pA + 8 + (long)pS, "LOWR", lA, lS);
    std::vector<uint8_t> d;
    if (ok) { d.resize(lS); ok = fseek(f, lA + 8, SEEK_SET) == 0 && fread(d.data(), 1, lS, f) == lS; }
    fclose(f);
    (void)a;
    if (!ok) { logf("FARSCENE sheet: no LOWR in %s\n", lvlPath.c_str()); return; }
    auto u32 = [&](size_t o) { uint32_t v; memcpy(&v, &d[o], 4); return v; };
    auto f32 = [&](size_t o) { float v; memcpy(&v, &d[o], 4); return v; };
    float extent = 0.0f;
    std::vector<uint16_t> strip;
    std::vector<LowResSheet::Patch> patches; std::vector<float> vtx; std::vector<uint16_t> idx;
    for (size_t o = 0; o + 8 <= d.size(); )
    {
        const uint32_t s0 = u32(o + 4);
        if (memcmp(&d[o], "INFO", 4) == 0 && s0 >= 12) extent = f32(o + 16);
        if (memcmp(&d[o], "PCHS", 4) == 0)
        {
            for (size_t p = o + 8; p + 8 <= o + 8 + s0 && p + 8 <= d.size(); )
            {
                const uint32_t s1 = u32(p + 4);
                if (memcmp(&d[p], "COMN", 4) == 0 && s1 >= 12 && memcmp(&d[p + 8], "IBUF", 4) == 0)
                {
                    const uint32_t n = u32(p + 16);
                    if (20 + (size_t)n * 2 <= s1 + 8) { strip.resize(n); memcpy(strip.data(), &d[p + 20], (size_t)n * 2); }
                }
                else if (memcmp(&d[p], "LPTC", 4) == 0)
                {
                    LowResSheet::Patch pt{}; bool havePos = false; uint32_t base = (uint32_t)(vtx.size() / 5);
                    for (size_t q = p + 8; q + 8 <= p + 8 + s1; )
                    {
                        const uint32_t s2 = u32(q + 4);
                        if (memcmp(&d[q], "INFO", 4) == 0 && s2 >= 24)
                        { pt.mn[0] = f32(q + 8); pt.mx[0] = f32(q + 12); pt.mn[1] = f32(q + 16); pt.mx[1] = f32(q + 20); pt.mn[2] = f32(q + 24); pt.mx[2] = f32(q + 28); }
                        else if (memcmp(&d[q], "VBUF", 4) == 0 && s2 >= 12 && u32(q + 12) == 12 && u32(q + 16) == 2 && !havePos)
                        {
                            const uint32_t n = u32(q + 8);
                            if (12 + (size_t)n * 12 <= s2)
                                for (uint32_t k = 0; k < n; ++k)
                                {
                                    const float x = f32(q + 20 + k * 12), y = f32(q + 24 + k * 12), z = f32(q + 28 + k * 12);
                                    vtx.insert(vtx.end(), { x, y, z, 0.0f, 0.0f });
                                }
                            havePos = true;
                        }
                        q += 8 + s2; q = (q + 3) & ~(size_t)3;
                    }
                    if (havePos) { pt.first = (uint32_t)patches.size(); patches.push_back(pt); patches.back().first = base; }
                }
                p += 8 + s1; p = (p + 3) & ~(size_t)3;
            }
        }
        o += 8 + s0; o = (o + 3) & ~(size_t)3;
    }
    if (strip.empty() || patches.empty() || extent <= 0.0f || vtx.size() / 5 > 65535) { logf("FARSCENE sheet: unreadable LOWR (%u patches, strip %u)\n", (unsigned)patches.size(), (unsigned)strip.size()); return; }
    const float half = extent * 0.5f;
    float zMin = 1.0e9f;
    for (size_t k = 0; k < vtx.size(); k += 5) zMin = fminf(zMin, vtx[k + 2]);
    if (zMin > -half && zMin < 0.0f) g_lowRes.gridUnit = half + zMin;
    g_lowRes.extent = extent;
    const float ts = g_lowRes.texScale / extent, off = 0.5f * g_lowRes.gridUnit * ts;
    for (size_t k = 0; k < vtx.size(); k += 5)
    {
        vtx[k + 3] = vtx[k + 0] * ts + off - 0.5f;
        vtx[k + 4] = vtx[k + 2] * ts - 0.5f - off;
    }
    for (LowResSheet::Patch& pt : patches)
    {
        const uint32_t base = pt.first;
        pt.first = (uint32_t)idx.size();
        for (uint16_t v : strip) idx.push_back((uint16_t)(base + v));
    }
    g_lowRes.vtx.swap(vtx); g_lowRes.idx.swap(idx); g_lowRes.patches.swap(patches);
    g_lowRes.stripLen = (uint32_t)strip.size();
    g_lowRes.loaded = true;
    logf("FARSCENE sheet: %u patches x %u strip indices, %u vertices, extent %.0f, texture \"%s\" x%.2f, to %.0f m\n",
         (unsigned)g_lowRes.patches.size(), g_lowRes.stripLen, (unsigned)(g_lowRes.vtx.size() / 5), extent, g_lowRes.tex.c_str(),
         g_lowRes.texScale, g_lowRes.maxDist);
}
static bool SkyFogOn()
{
    return g_skyScene.fogRangeSet && g_skyScene.fogFar > g_skyScene.fogNear && g_skyScene.fogFar > 0.0f;
}
static float SkyObjectDrawDistance()
{
    if (g_skyScene.nearSceneN >= 4) return g_skyScene.nearScene[3];
    if (g_skyScene.nearSceneN >= 2) return g_skyScene.nearScene[g_skyScene.nearSceneN - 1];
    return 450.0f;
}

static std::vector<SkyDomeModelDef> LoadSkyDomeInfo(const Level* lvl, bool readSkyObjects = true)
{
    std::vector<SkyDomeModelDef> out;
    if (lvl == nullptr) return out;
    const uint32_t H_DOMEINFO = 0x185ab6c2u, H_ANGLE = 0xad544418u, H_AMBIENT = 0x1c9640ebu, H_DOMEMODEL = 0x82681057u,
                   H_GEOMETRY = 0x2a6d8591u, H_OFFSET = 0x14c8d3cau, H_MOVESCALE = 0xfd58fbfau, H_ROTSPEED = 0x32048fbau,
                   H_EFFECT = 0x6e6e8d54u;
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Skydome);
    if (readSkyObjects) g_skyObjectDefs.clear();
    for (size_t c = 0; c < cfgs.Size() && readSkyObjects && g_skyObjectDefs.empty(); ++c)
    {
        const uint32_t H_SKYOBJ = 0xb7e0c3f5u, H_NUM = 0x307926c1u, H_HEIGHT = 0xd5bdbb42u, H_VX = 0xb6c8887eu, H_VY = 0xb7c88a11u,
                       H_VZ = 0xb4c88558u, H_ACC = 0x2fa0ba9du, H_DIST = 0x2eb31462u, H_INDIR = 0xc91c0e2cu, H_LIFE = 0x5212abeeu;
        List<const Field*> so = cfgs[c]->GetFields(H_SKYOBJ);
        for (size_t k = 0; k < so.Size(); ++k)
        {
            const LibSWBF2::Wrappers::Scope& sc = so[k]->m_Scope;
            SkyObjectDef d;
            auto f1 = [&](uint32_t h) -> const Field* { List<const Field*> l = sc.GetFields(h); return l.Size() > 0 ? l[0] : nullptr; };
            auto range = [&](uint32_t h, float* out2) { if (const Field* f = f1(h)) { out2[0] = f->GetFloat(0); out2[1] = f->GetNumValues() > 1 ? f->GetFloat(1) : out2[0]; } };
            if (const Field* g = f1(H_GEOMETRY)) d.geometry = g->GetString(0).Buffer();
            for (char& ch : d.geometry) ch = (char)tolower((unsigned char)ch);
            if (const Field* f = f1(H_NUM)) d.count = (int)f->GetFloat(0);
            float h2[2] = { 0, 0 }; range(H_HEIGHT, h2); d.hLo = h2[0]; d.hHi = h2[1];
            range(H_VX, d.vx); range(H_VY, d.vy); range(H_VZ, d.vz);
            if (const Field* f = f1(H_ACC)) for (int i = 0; i < 3 && i < f->GetNumValues(); ++i) d.acc[i] = f->GetFloat((uint8_t)i);
            if (const Field* f = f1(H_DIST)) d.distance = f->GetFloat(0);
            if (const Field* f = f1(H_INDIR)) d.inDir = f->GetFloat(0);
            if (const Field* f = f1(H_LIFE)) d.lifeTime = f->GetFloat(0);
            if (!d.geometry.empty() && d.count > 0) g_skyObjectDefs.push_back(d);
        }
    }
    for (size_t c = 0; c < cfgs.Size() && out.empty(); ++c)
    {
        List<const Field*> di = cfgs[c]->GetFields(H_DOMEINFO);
        for (size_t d = 0; d < di.Size(); ++d)
        {
            List<const Field*> a = di[d]->m_Scope.GetFields(H_ANGLE);
            if (a.Size() > 0 && a[0]->GetNumValues() > 0) g_skyAngleDeg = a[0]->GetFloat(0);
            List<const Field*> am = di[d]->m_Scope.GetFields(H_AMBIENT);
            if (am.Size() > 0 && am[0]->GetNumValues() >= 3)
                for (int i = 0; i < 3; ++i) g_skyAmbient[i] = fminf(am[0]->GetFloat((uint8_t)i) / 128.0f, 1.0f);
            List<const Field*> dm = di[d]->m_Scope.GetFields(H_DOMEMODEL);
            for (size_t m = 0; m < dm.Size(); ++m)
            {
                SkyDomeModelDef def;
                List<const Field*> g = dm[m]->m_Scope.GetFields(H_GEOMETRY);
                if (g.Size() == 0 || g[0]->GetNumValues() == 0) continue;
                def.geometry = g[0]->GetString(0).Buffer();
                List<const Field*> o = dm[m]->m_Scope.GetFields(H_OFFSET);
                if (o.Size() > 0 && o[0]->GetNumValues() > 0) def.offset = o[0]->GetFloat(0);
                List<const Field*> ms = dm[m]->m_Scope.GetFields(H_MOVESCALE);
                if (ms.Size() > 0 && ms[0]->GetNumValues() > 0) def.movementScale = ms[0]->GetFloat(0);
                List<const Field*> rs = dm[m]->m_Scope.GetFields(H_ROTSPEED);
                if (rs.Size() > 0 && rs[0]->GetNumValues() > 0)
                {
                    def.rotSpeed = rs[0]->GetFloat(0);
                    if (rs[0]->GetNumValues() >= 4) for (int i = 0; i < 3; ++i) def.rotAxis[i] = rs[0]->GetFloat((uint8_t)(i + 1));
                }
                List<const Field*> ef = dm[m]->m_Scope.GetFields(H_EFFECT);
                for (size_t e = 0; e < ef.Size(); ++e)
                    if (ef[e]->GetNumValues() >= 2) def.effects.push_back({ ef[e]->GetString(0).Buffer(), ef[e]->GetString(1).Buffer() });
                out.push_back(def);
            }
        }
    }
    return out;
}

struct SkyStarsDef
{
    bool read = false;
    int numStars = 0; unsigned seed = 0;
    float brightPct = 8.0f, alphaMin = 5.0f;
    float saturation = 1.0f;
    float twinkleFactor = 0.5f, twinkleHz = 20.0f;
    float color[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    bool bottom = false;
    float angleMinDeg = -1.0f, angleFadeDeg = -1.0f;
};
static SkyStarsDef g_skyStars;
static void LoadSkyStars(const List<const Config*>& cfgs)
{
    const uint32_t H_DOMEINFO = 0x185ab6c2u, H_STARS = 0x622b0026u;
    const uint32_t H_NUM = 0x836bde54u, H_SEED = 0x69bf5463u, H_BRIGHT = 0x736837deu, H_ALPHAMIN = 0x7de4197du,
                   H_SAT = 0x0d7ec5c0u, H_COLOR = 0x3d7e6258u, H_TWINKLE = 0xa435aaa4u, H_TWINKLEHZ = 0xa9eee423u,
                   H_BOTTOM = 0x02ff3675u, H_ANGLEMIN = 0x1ee51ed4u, H_ANGLEFADE = 0xf947a04eu;
    g_skyStars = SkyStarsDef();
    for (size_t c = 0; c < cfgs.Size() && !g_skyStars.read; ++c)
    {
        List<const Field*> di = cfgs[c]->GetFields(H_DOMEINFO);
        for (size_t d = 0; d < di.Size() && !g_skyStars.read; ++d)
        {
            List<const Field*> st = di[d]->m_Scope.GetFields(H_STARS);
            if (st.Size() == 0) continue;
            const LibSWBF2::Wrappers::Scope& sc = st[0]->m_Scope;
            auto f1 = [&](uint32_t h) -> const Field* { List<const Field*> l = sc.GetFields(h); return l.Size() > 0 ? l[0] : nullptr; };
            g_skyStars.read = true;
            if (const Field* f = f1(H_NUM)) g_skyStars.numStars = (int)f->GetFloat(0);
            if (const Field* f = f1(H_SEED)) g_skyStars.seed = (unsigned)f->GetFloat(0);
            if (const Field* f = f1(H_BRIGHT)) g_skyStars.brightPct = f->GetFloat(0);
            if (const Field* f = f1(H_ALPHAMIN)) g_skyStars.alphaMin = f->GetFloat(0);
            if (const Field* f = f1(H_SAT)) g_skyStars.saturation = f->GetFloat(0);
            if (const Field* f = f1(H_TWINKLE)) g_skyStars.twinkleFactor = f->GetFloat(0);
            if (const Field* f = f1(H_TWINKLEHZ)) g_skyStars.twinkleHz = f->GetFloat(0);
            if (const Field* f = f1(H_BOTTOM)) g_skyStars.bottom = f->GetFloat(0) != 0.0f;
            if (const Field* f = f1(H_ANGLEMIN)) g_skyStars.angleMinDeg = f->GetFloat(0);
            if (const Field* f = f1(H_ANGLEFADE)) g_skyStars.angleFadeDeg = f->GetFloat(0);
            if (const Field* f = f1(H_COLOR))
                for (int i = 0; i < 4 && i < (int)f->GetNumValues(); ++i) g_skyStars.color[i] = f->GetFloat((uint8_t)i) / 255.0f;
        }
    }
}

static bool SkyStarsPcToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "pcstars")) s = 1; }
    }
    return s == 1;
}
static void ApplyConsoleSkyStars(const char* subLvl)
{
    if (!g_skyStars.read || subLvl == nullptr || subLvl[0] == 0) return;
    char key[64];
    const uint32_t h = LibSWBF2::FNV::Hash(String(subLvl));
    snprintf(key, sizeof key, "%08x|stars", h);
    auto it = g_consoleSky.find(key);
    const std::vector<float>* v = (it != g_consoleSky.end() && it->second.size() >= 8) ? &it->second : nullptr;
    static const struct { uint32_t hash; float v[8]; } kPs2SkyStars[] = {
        { 0xfc8de42fu, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0xe64f2523u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0x6a8e75aau, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0xc702b708u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0x5d0cb582u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0xfec3a7d4u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0x740b4df4u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0x5a0b2506u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0xd484c94cu, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0xe0685a1cu, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0x238f00d6u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0x4d335984u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0xdd416eb5u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0xa6f74456u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
        { 0x3b93d777u, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } }, { 0x63a9e3fbu, { 1, 700, 10, 10, 0.2f, 0.5f, 0.1f, 1 } },
    };
    const float* tv = nullptr;
    for (const auto& r : kPs2SkyStars) if (r.hash == h) { tv = r.v; break; }
    if (v == nullptr && tv == nullptr)
    {
        logf("STARS2 no PS2 Stars scope for sky sub-LVL \"%s\" (0x%08x) - the PC block stays\n", subLvl, h);
        return;
    }
    if (SkyStarsPcToken())
    {
        logf("STARS2 pcstars: PC block kept (NumStars %d bright %g%% alphaMin %g sat %g) vs the disc's %g / %g / %g / %g\n",
             g_skyStars.numStars, g_skyStars.brightPct, g_skyStars.alphaMin, g_skyStars.saturation,
             v ? (*v)[1] : tv[1], v ? (*v)[2] : tv[2], v ? (*v)[3] : tv[3], v ? (*v)[4] : tv[4]);
        return;
    }
    if (v)
    {
        g_skyStars.seed = (unsigned)(*v)[0];
        g_skyStars.numStars = (int)(*v)[1];
        g_skyStars.brightPct = (*v)[2];
        g_skyStars.alphaMin = (*v)[3];
        g_skyStars.saturation = (*v)[4];
        g_skyStars.twinkleFactor = (*v)[5];
        g_skyStars.twinkleHz = (*v)[6];
        g_skyStars.bottom = (*v)[7] != 0.0f;
    }
    else
    {
        g_skyStars.seed = (unsigned)tv[0];
        g_skyStars.numStars = (int)tv[1];
        g_skyStars.brightPct = tv[2];
        g_skyStars.alphaMin = tv[3];
        g_skyStars.saturation = tv[4];
        g_skyStars.twinkleFactor = tv[5];
        g_skyStars.twinkleHz = tv[6];
        g_skyStars.bottom = tv[7] != 0.0f;
    }
    logf("STARS2 sky sub-LVL \"%s\" (0x%08x): CONSOLE Stars block (NumStars %d, bright %g%%, alphaMin %g, sat %g, twinkle %g @ %g Hz, bottom %d) [%s]\n",
         subLvl, h, g_skyStars.numStars, g_skyStars.brightPct, g_skyStars.alphaMin, g_skyStars.saturation,
         g_skyStars.twinkleFactor, g_skyStars.twinkleHz, g_skyStars.bottom ? 1 : 0, v ? "overlay" : "shipped table");
}

struct SkyStarVert { float x, y, z; uint8_t r, g, b, a; };
struct SkyStarField { uint32_t count = 0; std::vector<SkyStarVert> stars; };
static const int kSkyStarFields = 36;
static SkyStarField g_skyStarFields[kSkyStarFields];
static int g_skyStarTotal = 0;
static float g_skyStarMinAlpha = 1.0f, g_skyStarMaxAlpha = 0.0f;
static float g_skyStarMeanLum = 0.0f; static int g_skyStarBright = 0;

struct SkyStarRand
{
    uint32_t s;
    explicit SkyStarRand(uint32_t seed) : s(seed) {}
    uint32_t GetInt()
    {
        s = s * 0x19660Du + 0x3C6EF35Fu; uint32_t r = s >> 16;
        s = s * 0x19660Du + 0x3C6EF35Fu; r |= s & 0xFFFF0000u; return r;
    }
    float GetFloat()
    {
        union { uint32_t u; float f; } b;
        b.u = (GetInt() >> 9) | 0x3F800000u;
        return b.f - 1.0f;
    }
};

static void SkyStarColor(float brightness, float hue, float brightRatio, float minBright, float sat, uint8_t* rgba)
{
    const float dimRange = 1.0f - brightRatio;
    float intensity;
    if (brightness > dimRange) intensity = 1.0f;
    else
    {
        const float t = brightness / dimRange, t3 = t * t * t;
        intensity = (1.0f - t3) * minBright + t3;
    }
    float r = intensity, g = intensity, b = intensity;
    if (hue > 0.7f)
    {
        r = (1.0f - (hue - 0.7f) * sat / 0.3f) * intensity;
        if (hue > 0.85f) g = (1.0f - (hue - 0.85f) * sat * 2.0f / 0.3f) * intensity;
    }
    if (hue < 0.4f)
    {
        b = intensity * (1.0f - (0.4f - hue) * sat / 0.4f);
        if (hue < 0.26668f) g = g * (1.0f - (0.26668f - hue) * sat * 1.5f / 0.4f);
    }
    rgba[0] = (uint8_t)(int)(r * 255.0f);
    rgba[1] = (uint8_t)(int)(g * 255.0f);
    rgba[2] = (uint8_t)(int)(b * 255.0f);
    rgba[3] = 255;
}

static bool g_starsDebugOff = false;
static bool SkyStarsOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "starsold")) s_read = 1; }
    }
    return s_read == 1;
}

static void BuildSkyStars()
{
    for (int i = 0; i < kSkyStarFields; ++i) { g_skyStarFields[i].stars.clear(); g_skyStarFields[i].count = 0; }
    g_skyStarTotal = 0;
    g_skyStarMinAlpha = 1.0f; g_skyStarMaxAlpha = 0.0f;
    if (g_skyStars.numStars <= 0 || SkyStarsOldToken()) return;

    const float twoPi = 6.283185307179586f;
    const float band1Top = 0.5f;
    const float band2Top = sqrtf(0.75f);
    const float band1Ratio = band1Top / 16.0f;
    const float band2Ratio = (band2Top - band1Top) / 16.0f;
    const float band3Ratio = (1.0f - band2Top) / 4.0f;
    const float sector12 = twoPi / 16.0f, sector3 = twoPi / 4.0f;
    const float brightRatio = g_skyStars.brightPct / 100.0f;
    const float minBright = g_skyStars.alphaMin / 255.0f;
    const float sat = g_skyStars.saturation;
    const float sinMin = (g_skyStars.angleMinDeg >= 0.0f) ? sinf(g_skyStars.angleMinDeg * 0.017453292f) : -1.0f;
    const float sinFade = (g_skyStars.angleFadeDeg >= 0.0f) ? sinf(g_skyStars.angleFadeDeg * 0.017453292f) : -1.0f;
    SkyStarRand rnd(g_skyStars.seed ^ 0xC71C2830u);
    float remainder = 0.0f;
    int i = 0;
    for (int band = 0; band < 3; ++band)
    {
        const int count = (band == 0) ? 16 : (band == 1) ? 16 : 4;
        const float share = (float)g_skyStars.numStars * ((band == 0) ? band1Ratio : (band == 1) ? band2Ratio : band3Ratio);
        const float lo = (band == 0) ? 0.0f : (band == 1) ? band1Top : band2Top;
        const float hi = (band == 0) ? band1Top : (band == 1) ? band2Top : 1.0f;
        const float sector = (band == 2) ? sector3 : sector12;
        for (int c = 0; c < count; ++c, ++i)
        {
            const float stars = share + remainder;
            const uint32_t n = (uint32_t)floorf(stars + 0.5f);
            remainder = stars - (float)n;
            SkyStarField& field = g_skyStarFields[i];
            field.count = n;
            if (n == 0) continue;
            field.stars.resize(n);
            const float baseAngle = (float)c * sector;
            for (uint32_t j = 0; j < n; ++j)
            {
                const float angle = rnd.GetFloat();
                const float height = (hi - lo) * rnd.GetFloat() + lo;
                const float hue = rnd.GetFloat();
                const float brightness = rnd.GetFloat();
                const float radius = sqrtf(1.0f - height * height);
                float sn, cs;
                sn = sinf(angle * sector + baseAngle); cs = cosf(angle * sector + baseAngle);
                SkyStarVert& v = field.stars[j];
                v.x = cs * radius; v.y = height; v.z = sn * radius;
                SkyStarColor(brightness, hue, brightRatio, minBright, sat, &v.r);
                if (sinFade > height)
                {
                    const float fade = height > sinMin ? (height - sinMin) / (sinFade - sinMin) : 0.0f;
                    v.a = (uint8_t)(int)((float)v.a * fade);
                }
                const float an = (float)v.a / 255.0f;
                if (an < g_skyStarMinAlpha) g_skyStarMinAlpha = an;
                if (an > g_skyStarMaxAlpha) g_skyStarMaxAlpha = an;
                const int lum = (v.r > v.g ? (v.r > v.b ? v.r : v.b) : (v.g > v.b ? v.g : v.b));
                g_skyStarMeanLum += (float)lum / 255.0f;
                if (lum >= 128) ++g_skyStarBright;
                ++g_skyStarTotal;
            }
        }
    }
    if (g_skyStarMaxAlpha < g_skyStarMinAlpha) g_skyStarMinAlpha = 0.0f;
    if (g_skyStarTotal > 0) g_skyStarMeanLum /= (float)g_skyStarTotal;
    logf("SPACESTARS built T1d SkyStars::_BuildStarFields: %d stars in %d fields (band1 %d, band2 %d, band3 %d), "
         "seed %u^0xC71C2830, bright %.0f%% -> ratio %.3f, alphaMin %.4f, sat %.2f, intensity (max rgb) mean %.3f, "
         "%d at >= 0.5, %d dim, vertex alpha %.3f..%.3f, bottom %d\n",
         g_skyStarTotal, kSkyStarFields, (int)g_skyStarFields[0].count, (int)g_skyStarFields[16].count, (int)g_skyStarFields[32].count,
         g_skyStars.seed, g_skyStars.brightPct, brightRatio, minBright, sat, g_skyStarMeanLum,
         g_skyStarBright, g_skyStarTotal - g_skyStarBright, g_skyStarMinAlpha, g_skyStarMaxAlpha, (int)g_skyStars.bottom);
}

static void SkyStarTwinkleColors(const SkyStarField& field, float timeSec, std::vector<uint8_t>& out)
{
    out.resize((size_t)field.count * 4);
    const float cycle = timeSec * g_skyStars.twinkleHz;
    const uint32_t uCycle = (uint32_t)cycle;
    uint32_t s0 = uCycle ^ 0xC71C2830u, s1 = (uCycle + 1) ^ 0xC71C2830u;
    const float frac = cycle - (float)uCycle;
    for (uint32_t i = 0; i < field.count; ++i)
    {
        s0 = s0 * 1664525u + 1013904223u; uint32_t r0 = s0 >> 16;
        s0 = s0 * 1664525u + 1013904223u; r0 = (r0 | (s0 & 0xffff01ffu)) >> 9 | 0x3f800000u;
        float f0; memcpy(&f0, &r0, sizeof(f0));
        s1 = s1 * 1664525u + 1013904223u; uint32_t r1 = s1 >> 16;
        s1 = s1 * 1664525u + 1013904223u; r1 = (r1 | (s1 & 0xffff01ffu)) >> 9 | 0x3f800000u;
        float f1; memcpy(&f1, &r1, sizeof(f1));
        const float random = (f0 - 1.0f) * (1.0f - frac) + (f1 - 1.0f) * frac;
        const float dim = random * g_skyStars.twinkleFactor * (1.0f - field.stars[i].y * 0.5f);
        const SkyStarVert& v = field.stars[i];
        out[(size_t)i * 4 + 0] = v.r; out[(size_t)i * 4 + 1] = v.g; out[(size_t)i * 4 + 2] = v.b;
        out[(size_t)i * 4 + 3] = (uint8_t)(int)((1.0f - dim) * (float)v.a);
    }
}

static bool SkyStarsLogToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "spacestars")) s_read = 1; }
    }
    return s_read == 1;
}

static void DrawSkyStars(float timeSec, bool wantLog)
{
    if (g_skyStarTotal <= 0 || SkyStarsOldToken() || g_starsDebugOff) return;
    GLint vp[4] = { 0, 0, 0, 0 };
    glGetIntegerv(GL_VIEWPORT, vp);
    float px = (float)vp[2] / 256.0f;
    if (px < 1.0f) px = 1.0f;

    glDisable(GL_TEXTURE_2D);
    glDisable(GL_ALPHA_TEST);
    glDisable(GL_CULL_FACE);
    glDisable(GL_FOG);
    glEnable(GL_BLEND);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_COLOR_ARRAY);
    glPointSize(px);

    const float R = 100.0f;
    const int passes = g_skyStars.bottom ? 2 : 1;
    static std::vector<uint8_t> tw;
    for (int pass = 0; pass < passes; ++pass)
    {
        glPushMatrix();
        if (pass == 1) glScalef(1.0f, -1.0f, 1.0f);
        glScalef(R, R, R);
        for (int f = 0; f < kSkyStarFields; ++f)
        {
            const SkyStarField& field = g_skyStarFields[f];
            if (field.count == 0) continue;
            glVertexPointer(3, GL_FLOAT, sizeof(SkyStarVert), &field.stars[0].x);
            if (g_skyStars.twinkleFactor > 0.0f)
            {
                SkyStarTwinkleColors(field, timeSec, tw);
                glColorPointer(4, GL_UNSIGNED_BYTE, 0, tw.data());
            }
            else glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(SkyStarVert), &field.stars[0].r);
            glDrawArrays(GL_POINTS, 0, (GLsizei)field.count);
        }
        glPopMatrix();
    }
    if (wantLog)
    {
        static float s_nextLog = 0.0f;
        if (timeSec >= s_nextLog)
        {
            s_nextLog = timeSec + 1.0f;
            float mv[16], pr[16];
            glGetFloatv(GL_MODELVIEW_MATRIX, mv);
            glGetFloatv(GL_PROJECTION_MATRIX, pr);
            int onScreen = 0;
            for (int pass = 0; pass < passes; ++pass)
                for (int f = 0; f < kSkyStarFields; ++f)
                    for (const SkyStarVert& v : g_skyStarFields[f].stars)
                    {
                        const float y = (pass == 1) ? -v.y : v.y;
                        const float ex = mv[0] * v.x * R + mv[4] * y * R + mv[8] * v.z * R + mv[12];
                        const float ey = mv[1] * v.x * R + mv[5] * y * R + mv[9] * v.z * R + mv[13];
                        const float ez = mv[2] * v.x * R + mv[6] * y * R + mv[10] * v.z * R + mv[14];
                        const float cw = pr[3] * ex + pr[7] * ey + pr[11] * ez + pr[15];
                        if (cw <= 0.0f) continue;
                        const float cx = pr[0] * ex + pr[4] * ey + pr[8] * ez + pr[12];
                        const float cy = pr[1] * ex + pr[5] * ey + pr[9] * ez + pr[13];
                        if (fabsf(cx) <= cw && fabsf(cy) <= cw) ++onScreen;
                    }
            checkpointf("SPACESTARS t=%.2f stars %d of %d on screen (%d pass(es)), %d point draw(s), pointSize %.2f px of %dx%d, blend SRC_ALPHA/ONE, twinkle %.2f@%.2fHz",
                        timeSec, onScreen, g_skyStarTotal, passes, passes * kSkyStarFields, px, vp[2], vp[3],
                        g_skyStars.twinkleFactor, g_skyStars.twinkleHz);
        }
    }
    glPointSize(1.0f);
    glDisableClientState(GL_COLOR_ARRAY);
    glDisable(GL_VERTEX_ARRAY);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glDisable(GL_BLEND);
}

static bool SpaceSkyOldToken()
{
    static int s_read = -1;
    if (s_read < 0)
    {
        s_read = 0;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "spaceskyold")) s_read = 1; }
    }
    return s_read == 1;
}

static Level* LoadMissionSkyLevel(std::vector<SkyDomeModelDef>& defs)
{
    for (const DataFileRequest& req : g_dataFileManifest)
    {
        const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
        if (key.empty() || key == NormalizeLvlKey(g_map.worldLvl.c_str())) continue;
        if (IsSharedLvlKey(key) || key == "ingame.lvl" || key.compare(0, 6, "sound/") == 0) continue;
        if (req.subResources.empty()) continue;
        List<String> subs;
        for (const std::string& n : req.subResources) subs.Add(String(n.c_str()));
        Level* l = nullptr;
        try { l = TimedLevelFromFile(String((std::string(GAME_DATA_ROOT) + key).c_str()), &subs); }
        catch (const std::exception& e) { checkpointf("SPACESKY %s threw: %s", key.c_str(), e.what()); l = nullptr; }
        if (l == nullptr) continue;
        std::vector<SkyDomeModelDef> d = LoadSkyDomeInfo(l,  false);
        if (d.empty()) { ReleaseLevel(l); continue; }
        logf("SPACESKY sky level %s (sub-LVL \"%s\"): %u DomeModel(s), first \"%s\"\n",
             key.c_str(), req.subResources[0].c_str(), (unsigned)d.size(), d[0].geometry.c_str());
        LoadSkyStars(l->GetConfigs(EConfigType::Skydome));
        ApplyConsoleSkyStars(req.subResources[0].c_str());
        defs = d;
        return l;
    }
    return nullptr;
}

static bool g_lightAxisFlip = false;
static void LoadWorldLighting(const Level* lvl)
{
    if (lvl == nullptr) return;
    const uint32_t H_GLOBAL = 0xf7548f33u, H_LIGHT1 = 0xdb56693au, H_TOP = 0xa710dc3cu, H_BOTTOM = 0x4ea76b2au;
    const uint32_t H_LIGHT2 = 0xda5667a7u;
    std::string sunName = "sun", light2Name;
    g_light2Color[0] = g_light2Color[1] = g_light2Color[2] = 0.0f;
    bool gotTop = false, gotBottom = false, gotSun = false;
    g_sunLightDirOk = false;
    g_sunStatic = false;
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Lighting);
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        List<const Field*> fs = cfgs[c]->GetFields(H_GLOBAL);
        for (size_t k = 0; k < fs.Size(); ++k)
        {
            List<const Field*> l1 = fs[k]->m_Scope.GetFields(H_LIGHT1);
            if (l1.Size() > 0 && l1[0]->GetNumValues() > 0) sunName = l1[0]->GetString(0).Buffer();
            List<const Field*> l2 = fs[k]->m_Scope.GetFields(H_LIGHT2);
            if (l2.Size() > 0 && l2[0]->GetNumValues() > 0) light2Name = l2[0]->GetString(0).Buffer();
            List<const Field*> top = fs[k]->m_Scope.GetFields(H_TOP);
            if (top.Size() > 0 && top[0]->GetNumValues() >= 3) { for (int i = 0; i < 3; ++i) g_ambTop[i] = top[0]->GetFloat((uint8_t)i) / 255.0f; gotTop = true; }
            List<const Field*> bot = fs[k]->m_Scope.GetFields(H_BOTTOM);
            if (bot.Size() > 0 && bot[0]->GetNumValues() >= 3) { for (int i = 0; i < 3; ++i) g_ambBottom[i] = bot[0]->GetFloat((uint8_t)i) / 255.0f; gotBottom = true; }
        }
    }
    for (char& ch : sunName) ch = (char)tolower((unsigned char)ch);
    for (size_t c = 0; c < cfgs.Size() && !gotSun; ++c)
    {
        List<const Field*> fs = cfgs[c]->GetFields();
        for (size_t k = 0; k < fs.Size() && !gotSun; ++k)
        {
            if (fs[k]->GetNameHash() != LibSWBF2::FNV::Hash(String("light")) || fs[k]->GetNumValues() < 1) continue;
            std::string nm = fs[k]->GetString(0).Buffer();
            for (char& ch : nm) ch = (char)tolower((unsigned char)ch);
            if (nm != sunName) continue;
            List<const Field*> sub = fs[k]->m_Scope.GetFields();
            for (size_t q = 0; q < sub.Size(); ++q)
            {
                if (sub[q]->GetNameHash() == LibSWBF2::FNV::Hash(String("color")) && sub[q]->GetNumValues() >= 3)
                { for (int i = 0; i < 3; ++i) g_sunColor[i] = sub[q]->GetFloat((uint8_t)i); gotSun = true; }
                if (sub[q]->GetNameHash() == LibSWBF2::FNV::Hash(String("static"))) g_sunStatic = true;
                if (sub[q]->GetNameHash() == 0x21ac415fu && sub[q]->GetNumValues() >= 4)
                {
                    const Vector4 rq(sub[q]->GetFloat(1), sub[q]->GetFloat(2), sub[q]->GetFloat(3), sub[q]->GetFloat(0));
                    Vector3 d = QuatRotateVector(rq, Vector3(0.0f, 0.0f, -1.0f));
                    if (d.m_Y < -0.05f) { d = Vector3(-d.m_X, -d.m_Y, -d.m_Z); g_lightAxisFlip = true; }
                    const float l = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
                    if (l > 0.5f && d.m_Y > 0.05f)
                    {
                        g_sunWorldDir[0] = d.m_X / l; g_sunWorldDir[1] = d.m_Y / l; g_sunWorldDir[2] = -d.m_Z / l;
                        for (int i = 0; i < 3; ++i) { g_shadowLightDir[i] = g_sunWorldDir[i]; g_sunLightDir[i] = g_sunWorldDir[i]; }
                        g_sunLightDirOk = true;
                    }
                }
            }
        }
    }
    checkpointf("M530 sun axis %s", g_lightAxisFlip ? "FLIPPED (its local -Z pointed down)" : "local -Z");
    for (char& ch : light2Name) ch = (char)tolower((unsigned char)ch);
    for (size_t c = 0; c < cfgs.Size() && !light2Name.empty(); ++c)
    {
        List<const Field*> fs = cfgs[c]->GetFields();
        for (size_t k = 0; k < fs.Size(); ++k)
        {
            if (fs[k]->GetNameHash() != LibSWBF2::FNV::Hash(String("light")) || fs[k]->GetNumValues() < 1) continue;
            std::string nm = fs[k]->GetString(0).Buffer();
            for (char& ch : nm) ch = (char)tolower((unsigned char)ch);
            if (nm != light2Name) continue;
            List<const Field*> sub = fs[k]->m_Scope.GetFields();
            for (size_t q = 0; q < sub.Size(); ++q)
            {
                if (sub[q]->GetNameHash() == LibSWBF2::FNV::Hash(String("color")) && sub[q]->GetNumValues() >= 3)
                    for (int i = 0; i < 3; ++i) g_light2Color[i] = sub[q]->GetFloat((uint8_t)i);
                if (sub[q]->GetNameHash() == 0x21ac415fu && sub[q]->GetNumValues() >= 4)
                {
                    const Vector4 rq(sub[q]->GetFloat(1), sub[q]->GetFloat(2), sub[q]->GetFloat(3), sub[q]->GetFloat(0));
                    const Vector3 d = QuatRotateVector(rq, Vector3(0.0f, 0.0f, g_lightAxisFlip ? 1.0f : -1.0f));
                    const float l = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
                    if (l > 0.5f) { g_light2WorldDir[0] = d.m_X / l; g_light2WorldDir[1] = d.m_Y / l; g_light2WorldDir[2] = -d.m_Z / l; }
                }
            }
            break;
        }
    }
    checkpointf("M496 Light2 \"%s\": colour %.3f %.3f %.3f, toward (%.2f %.2f %.2f)", light2Name.c_str(),
        g_light2Color[0], g_light2Color[1], g_light2Color[2], g_light2WorldDir[0], g_light2WorldDir[1], g_light2WorldDir[2]);
    checkpointf("M457 world lighting: sun \"%s\" colour %.3f %.3f %.3f (%s), ambient top %.0f %.0f %.0f (%s) bottom %.0f %.0f %.0f (%s), sun dir (%.3f %.3f %.3f) [%s]",
        sunName.c_str(), g_sunColor[0], g_sunColor[1], g_sunColor[2], gotSun ? "lvl" : "default",
        g_ambTop[0] * 255.0f, g_ambTop[1] * 255.0f, g_ambTop[2] * 255.0f, gotTop ? "lvl" : "default",
        g_ambBottom[0] * 255.0f, g_ambBottom[1] * 255.0f, g_ambBottom[2] * 255.0f, gotBottom ? "lvl" : "default",
        g_sunWorldDir[0], g_sunWorldDir[1], g_sunWorldDir[2], g_sunLightDirOk ? "the light's rotation" : "fallback fit");
    if (!g_sunStatic && g_shadowFactorFromBake)
    {
        const float sunLum = (g_sunColor[0] + g_sunColor[1] + g_sunColor[2]) / 3.0f * fmaxf(g_sunWorldDir[1], 0.0f);
        g_shadowFactor = g_shadowFactor / fmaxf(g_shadowFactor + sunLum, 0.01f);
    }
    checkpointf("M485 sun: %s - terrain %s, shadow factor %.2f, static props live-sun %.2f", g_sunStatic ? "Static (baked)" : "dynamic", g_sunStatic ? "uses its bake" : "adds the sun live", g_shadowFactor, StaticSunK());
}

static void LoadUiChrome()
{
    int fromModTools = 0;
    auto L = [&](const char* n) {
        const GLuint t = LoadTGATexture((std::string("ux0:data/swbf2/BF2_ModTools/data/Common/interface/") + n + ".tga").c_str());
        if (t != 0) { ++fromModTools; return t; }
        return LvlTex(n);
    };
    g_uiChrome.topL   = L("bf2_buttons_topleft");
    g_uiChrome.topR   = L("bf2_buttons_topright");
    g_uiChrome.upL    = L("bf2_buttons_upleft");
    g_uiChrome.upR    = L("bf2_buttons_upright");
    g_uiChrome.midL   = L("bf2_buttons_midleft");
    g_uiChrome.midR   = L("bf2_buttons_midright");
    g_uiChrome.botL   = L("bf2_buttons_botleft");
    g_uiChrome.botR   = L("bf2_buttons_botright");
    g_uiChrome.itemsC = L("bf2_buttons_items_center");
    g_uiChrome.titleC = L("bf2_buttons_title_center");
    g_uiChrome.border3 = L("border_3_pieces");
    g_uiChrome.flash  = LvlTex("hud_icon_flash");
    g_uiChrome.flag   = LvlTex("hud_flag_icon");
    g_uiChrome.cpTimer = LvlTex("hud_flag_timer");
    g_uiChrome.north  = LvlTex("hud_map_northpointer");
    g_uiChrome.troop  = LvlTex("troop_icon");
    g_uiChrome.mask   = LvlTex("map_mask");
    g_uiChrome.atte   = LvlTex("atte_icon");
    g_uiChrome.valid  = (g_uiChrome.itemsC != 0 && g_uiChrome.midL != 0);
    checkpointf("MILESTONE 454 - UI chrome: %d/11 console pieces from BF2_ModTools (rest from the game's PC art); flag=%u flash=%u atte=%u",
        fromModTools, (unsigned)g_uiChrome.flag, (unsigned)g_uiChrome.flash, (unsigned)g_uiChrome.atte);
}

static bool g_uiBlitOldDbg = false;
static void MenuTextProbe(const char* where)
{
    if (!g_menuTextDbg) return;
    static int s_left = 48;
    if (s_left <= 0) return;
    --s_left;
    GLint pd = 0, md = 0, pmax = 0, mmax = 0;
    GLfloat p[16] = {0};
    glGetIntegerv(GL_MAX_PROJECTION_STACK_DEPTH, &pmax);
    glGetIntegerv(GL_MAX_MODELVIEW_STACK_DEPTH, &mmax);
    glGetFloatv(GL_PROJECTION_MATRIX, p);
    checkpointf("MENUTEXT probe %-22s maxDepth proj %d mv %d proj = [%.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f | %.5f %.5f %.5f %.5f]",
                where, (int)pmax, (int)mmax,
                p[0], p[1], p[2], p[3], p[4], p[5], p[6], p[7], p[8], p[9], p[10], p[11], p[12], p[13], p[14], p[15]);
}
static int g_uiDrawSeq = 0;
static bool g_uiBlkWhiteDbg = false;
static bool g_uiBlkPushOldDbg = false;
static GLfloat g_uiSavedProj[16] = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static GLfloat g_uiSavedMv[16]   = {1,0,0,0, 0,1,0,0, 0,0,1,0, 0,0,0,1};
static void UiSet2DBlock()
{
    glMatrixMode(GL_PROJECTION);
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
}
static void UiBlkProbe(const char* stage, const char* tag, GLuint tex, float x, float y, float w, float h, float a)
{
    if (!g_menuTextDbg) return;
    static bool s_started = false;
    if (!s_started)
    {
        if (tag && strcmp(tag, "border") == 0 && a > 0.5f) s_started = true;
        else return;
    }
    static int s_left = 400;
    if (s_left <= 0) return;
    --s_left;
    GLfloat p[16] = {0};
    glGetFloatv(GL_PROJECTION_MATRIX, p);
    float nx0 = 1e9f, nx1 = -1e9f, ny0 = 1e9f, ny1 = -1e9f, nw0 = 1e9f, nw1 = -1e9f;
    const float xs[4] = { x, x + w, x + w, x }, ys[4] = { y, y, y + h, y + h };
    for (int i = 0; i < 4; ++i)
    {
        const float cx = p[0] * xs[i] + p[4] * ys[i] + p[12];
        const float cy = p[1] * xs[i] + p[5] * ys[i] + p[13];
        const float cw = p[3] * xs[i] + p[7] * ys[i] + p[15];
        const float ix = (cw > 1e-6f || cw < -1e-6f) ? cx / cw : 1e9f;
        const float iy = (cw > 1e-6f || cw < -1e-6f) ? cy / cw : 1e9f;
        nx0 = fminf(nx0, ix); nx1 = fmaxf(nx1, ix); ny0 = fminf(ny0, iy); ny1 = fmaxf(ny1, iy);
        nw0 = fminf(nw0, cw); nw1 = fmaxf(nw1, cw);
    }
    GLint bound = -1, bsrc = -1, bdst = -1, vp[4] = {0,0,0,0};
    GLboolean cmask[4] = {GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE};
    GLfloat col[4] = {0, 0, 0, 0};
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
    glGetIntegerv(GL_BLEND_SRC_ALPHA, &bsrc); glGetIntegerv(GL_BLEND_DST_ALPHA, &bdst);
    glGetIntegerv(GL_VIEWPORT, vp);
    glGetBooleanv(GL_COLOR_WRITEMASK, cmask);
    glGetFloatv(GL_CURRENT_COLOR, col);
    checkpointf("MENUBLOCKS %-9s #%d %-10s tex %u (live %d) quad %.1f,%.1f %.1fx%.1f a %.2f | NDC x %.3f..%.3f y %.3f..%.3f w %.3f..%.3f | proj[0,5,10,15]=%.5f,%.5f,%.3f,%.3f | tex2d %d blend %d (%d,%d) depth %d cull %d alpha %d scissor %d | col %.2f,%.2f,%.2f,%.2f mask %d%d%d%d | bound %d vp %d,%d %dx%d | arrays v %d c %d t %d n %d | err %d",
                stage, g_uiDrawSeq, tag ? tag : "?", (unsigned)tex, (int)glIsTexture(tex), x, y, w, h, a,
                nx0, nx1, ny0, ny1, nw0, nw1, p[0], p[5], p[10], p[15],
                (int)glIsEnabled(GL_TEXTURE_2D), (int)glIsEnabled(GL_BLEND), bsrc, bdst,
                (int)glIsEnabled(GL_DEPTH_TEST), (int)glIsEnabled(GL_CULL_FACE), (int)glIsEnabled(GL_ALPHA_TEST),
                (int)glIsEnabled(GL_SCISSOR_TEST), col[0], col[1], col[2], col[3],
                (int)cmask[0], (int)cmask[1], (int)cmask[2], (int)cmask[3], bound, vp[0], vp[1], vp[2], vp[3],
                (int)glIsEnabled(GL_VERTEX_ARRAY), (int)glIsEnabled(GL_COLOR_ARRAY), (int)glIsEnabled(GL_TEXTURE_COORD_ARRAY),
                (int)glIsEnabled(GL_NORMAL_ARRAY), (int)glGetError());
}
static void UiBlit(GLuint tex, float x, float y, float w, float h,
                   float r, float g, float b, float a, const char* tag = "blit")
{
    if (tex == 0) return;
    ++g_uiDrawSeq;
    UiBlkProbe("inherit", tag, tex, x, y, w, h, a);
    if (g_uiBlkWhiteDbg) { r = g = b = 1.0f; a = 1.0f; }
    if (!g_uiBlitOldDbg)
    {
        if (g_uiBlkPushOldDbg)
        {
            glMatrixMode(GL_PROJECTION);
            glPushMatrix();
            glLoadIdentity();
            glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            glLoadIdentity();
        }
        else UiSet2DBlock();
    }
    glEnable(GL_TEXTURE_2D);
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(r, g, b, a);
    UiBlkProbe("draw", tag, tex, x, y, w, h, a);
    glBegin(GL_TRIANGLES);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(x,     y);
    glTexCoord2f(1.0f, 0.0f); glVertex2f(x + w, y);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(x + w, y + h);
    glTexCoord2f(0.0f, 0.0f); glVertex2f(x,     y);
    glTexCoord2f(1.0f, 1.0f); glVertex2f(x + w, y + h);
    glTexCoord2f(0.0f, 1.0f); glVertex2f(x,     y + h);
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glDisable(GL_TEXTURE_2D);
    if (!g_uiBlitOldDbg)
    {
        if (g_uiBlkPushOldDbg)
        {
            glMatrixMode(GL_MODELVIEW);
            glPopMatrix();
            glMatrixMode(GL_PROJECTION);
            glPopMatrix();
            glMatrixMode(GL_MODELVIEW);
            MenuTextProbe("UiBlit after pop");
        }
        else UiSet2DBlock();
    }
}

static void UiDrawRowStrip(GLuint capL, GLuint centre, GLuint capR,
                           float x, float y, float w, float h, float a)
{
    const float cap = h;
    UiBlit(capL,   x,             y, cap,             h, 1,1,1, a, "strip.L");
    UiBlit(centre, x + cap,       y, w - cap * 2.0f,  h, 1,1,1, a, "strip.C");
    UiBlit(capR,   x + w - cap,   y, cap,             h, 1,1,1, a, "strip.R");
}

static bool LoadRealFont(const char* path, int pixelSize, RealFont& out)
{
    FT_Library ft;
    if (FT_Init_FreeType(&ft) != 0)
    {
        checkpoint("MILESTONE 139 - LoadRealFont: FT_Init_FreeType FAILED");
        return false;
    }
    FT_Face face;
    if (FT_New_Face(ft, path, 0, &face) != 0)
    {
        checkpointf("MILESTONE 139 - LoadRealFont: could not open \"%s\"", path);
        FT_Done_FreeType(ft);
        return false;
    }
    FT_Set_Pixel_Sizes(face, 0, (FT_UInt)pixelSize);

    const int FIRST = 32, LAST = 126;
    int cellW = 0, cellH = 0;
    for (int c = FIRST; c <= LAST; ++c)
    {
        if (FT_Load_Char(face, (FT_ULong)c, FT_LOAD_RENDER) != 0) continue;
        cellW = (cellW > (int)face->glyph->bitmap.width) ? cellW : (int)face->glyph->bitmap.width;
        cellH = (cellH > (int)face->glyph->bitmap.rows)  ? cellH : (int)face->glyph->bitmap.rows;
    }
    cellW += 2; cellH += 2;
    const int cols = 16;
    const int rows = ((LAST - FIRST) / cols) + 1;
    const int aw = cellW * cols, ah = cellH * rows;

    std::vector<uint8_t> atlas((size_t)aw * (size_t)ah, 0);
    for (int c = FIRST; c <= LAST; ++c)
    {
        if (FT_Load_Char(face, (FT_ULong)c, FT_LOAD_RENDER) != 0) continue;
        const FT_GlyphSlot g = face->glyph;
        const int gi = c - FIRST;
        const int cx = (gi % cols) * cellW + 1;
        const int cy = (gi / cols) * cellH + 1;
        for (int y = 0; y < (int)g->bitmap.rows; ++y)
            for (int x = 0; x < (int)g->bitmap.width; ++x)
                atlas[(size_t)(cy + y) * aw + (cx + x)] = g->bitmap.buffer[y * g->bitmap.pitch + x];

        RealGlyph& rg = out.glyphs[c];
        rg.w = (int)g->bitmap.width;
        rg.h = (int)g->bitmap.rows;
        rg.bearingX = g->bitmap_left;
        rg.bearingY = g->bitmap_top;
        rg.advance = (int)(g->advance.x >> 6);
        rg.u0 = (float)cx / (float)aw;
        rg.v0 = (float)cy / (float)ah;
        rg.u1 = (float)(cx + rg.w) / (float)aw;
        rg.v1 = (float)(cy + rg.h) / (float)ah;
    }
    out.lineHeight = (int)(face->size->metrics.height >> 6);
    out.ascender   = (int)(face->size->metrics.ascender >> 6);
    out.atlasW = aw; out.atlasH = ah;

    std::vector<uint8_t> rgba((size_t)aw * (size_t)ah * 4);
    for (size_t i = 0; i < (size_t)aw * (size_t)ah; ++i)
    {
        rgba[i * 4 + 0] = 255; rgba[i * 4 + 1] = 255;
        rgba[i * 4 + 2] = 255; rgba[i * 4 + 3] = atlas[i];
    }
    if (g_menuTextDbg)
    {
        size_t nz = 0; unsigned mx = 0;
        for (uint8_t v : atlas) { if (v) ++nz; if (v > mx) mx = v; }
        checkpointf("MENUTEXT atlas \"%s\": %dx%d (%d x %d cells), coverage %u of %u bytes (%.1f%%), max alpha %u, lineHeight %d",
                    path, aw, ah, cellW, cellH, (unsigned)nz, (unsigned)atlas.size(),
                    100.0f * (float)nz / (float)atlas.size(), mx, out.lineHeight);
    }
    glGenTextures(1, &out.texId);
    glBindTexture(GL_TEXTURE_2D, out.texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, aw, ah, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());

    FT_Done_Face(face);
    FT_Done_FreeType(ft);
    out.valid = true;
    checkpointf("MILESTONE 139 - LoadRealFont OK: \"%s\" %upx atlas %ux%u lineHeight %d",
        path, (unsigned)pixelSize, (unsigned)aw, (unsigned)ah, out.lineHeight);
    return true;
}

static bool g_hudHiddenForPopup = false;
static bool g_campPopupOld = false;
struct ButtonGlyphDef { const char* token; const char* file; };
static const ButtonGlyphDef kButtonGlyphs[] = {
    { "{btna}", "cross" }, { "{btnb}", "circle" }, { "{btnmisc}", "square" }, { "{btnmisc2}", "triangle" },
    { "{btnr1}", "r" }, { "{btnl1}", "touch" }  , { "{btnr2}", "dpad_up" }, { "{btnl2}", "dpad_down" }, { "{btn_r2}", "dpad_up" }, { "{btn_l2}", "dpad_down" },
    { "{btn_l1}", "l" }, { "{btn_r1}", "r" },

    { "{btn_analog_l}", "lstick" }, { "{btn_analog_r}", "rstick" }, { "{btn_analog_l_down}", "lstick" }, { "{btn_analog_r_down}", "rstick" },
    { "{btn_select}", "select" }, { "{btn_start}", "start" }, { "{OptionL}", "dpad_left" }, { "{OptionR}", "dpad_right" }, { "{GuiAccept}", "cross" }, { "{Map}", "select" },
    { "{usebutton}", "triangle" }, { "{useButton}", "triangle" }, { "{lockTargetButton}", "square" }, { "{crouchButton}", "circle" },
    { "[MOUSE BUTTON 1]", "r" }, { "[Mouse Button 1]", "r" }, { "[MOUSE BUTTON 2]", "touch" }, { "[SPACE]", "cross" }, { "[SPACEBAR]", "cross" },
    { "[ENTER]", "cross" }, { "[E]", "triangle" }, { "[Q]", "square" }, { "[F]", "square" }, { "[SHIFT]", "l" }, { "[ALT]", "circle" },
    { "[C]", "circle" }, { "[CAPS LOCK]", "circle" }, { "[Z]", "touchpad" }  , { "[M]", "select" }, { "[1]", "dpad_right" },
    { "[MOUSE WHEEL UP]", "circle" }, { "[MOUSE WHEEL DOWN]", "circle" }, { "[W]", "lstick" }, { "[A]", "lstick" }, { "[S]", "lstick" }, { "[D]", "lstick" },
};
struct ButtonGlyphTexInfo { GLuint tex = 0; float aspect = 1.0f; };
static const ButtonGlyphTexInfo& ButtonGlyphTex(const char* file)
{
    static std::map<std::string, ButtonGlyphTexInfo> s_tex;
    auto it = s_tex.find(file);
    if (it != s_tex.end()) return it->second;
    const std::string path = std::string("app0:glyphs/") + file + ".tga";
    ButtonGlyphTexInfo info;
    info.tex = LoadTGATexture(path.c_str());
    if (info.tex)
    {
        glBindTexture(GL_TEXTURE_2D, info.tex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    }
    if (FILE* f = fopen(path.c_str(), "rb"))
    {
        uint8_t hdr[18];
        if (fread(hdr, 1, sizeof(hdr), f) == sizeof(hdr))
        {
            const unsigned gw = (unsigned)(hdr[12] | (hdr[13] << 8)), gh = (unsigned)(hdr[14] | (hdr[15] << 8));
            if (gw > 0 && gh > 0) info.aspect = (float)gw / (float)gh;
        }
        fclose(f);
    }
    checkpointf("GLYPHS: \"%s\" loaded (GL texture %u, aspect %.3f)", path.c_str(), (unsigned)info.tex, info.aspect);
    return s_tex[file] = info;
}
static const char* ButtonGlyphAt(const char* p, size_t& len)
{
    if (*p != '{' && *p != '[') return nullptr;
    for (const ButtonGlyphDef& g : kButtonGlyphs)
    {
        const size_t n = strlen(g.token);
        if (strncmp(p, g.token, n) == 0) { len = n; return g.file; }
    }
    return nullptr;
}
static float ButtonGlyphSize(const RealFont& f, float scale) { return (float)f.lineHeight * scale * 1.05f; }

static float RealTextWidth(const RealFont& f, const char* text, float scale)
{
    if (!f.valid) return 0.0f;
    float w = 0.0f;
    for (const char* p = text; *p; ++p)
    {
        size_t tl = 0;
        if (const char* gf = ButtonGlyphAt(p, tl)) { w += ButtonGlyphSize(f, scale) * ButtonGlyphTex(gf).aspect + 2.0f * scale; p += tl - 1; continue; }
        const unsigned char c = (unsigned char)*p;
        if (c < 128) w += (float)f.glyphs[c].advance * scale;
    }
    return w;
}

static void DrawRealText(const RealFont& f, const char* text, float x, float baselineY,
                         float scale, float r, float g, float b, float a, const char* tag = "?")
{
    if (!f.valid)
    {
        if (g_menuTextDbg)
        {
            static std::map<std::string, int> s_bad;
            char key[320]; snprintf(key, sizeof(key), "%s|%.3f|%.40s", tag, scale, text ? text : "");
            if (s_bad.find(key) == s_bad.end() && s_bad.size() < 32)
            {
                s_bad[key] = 1;
                checkpointf("MENUTEXT %-11s \"%.40s\" scale %.2f: font INVALID (id %u atlas %dx%d lineH %d) - draw SKIPPED",
                            tag, text ? text : "", scale, (unsigned)f.texId, f.atlasW, f.atlasH, f.lineHeight);
            }
        }
        return;
    }
    const bool ownProj = !g_menuTextOldDbg;
    if (ownProj)
    {
        if (g_uiBlkPushOldDbg)
        {
            glMatrixMode(GL_PROJECTION);
            glPushMatrix();
            glLoadIdentity();
            glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
            glMatrixMode(GL_MODELVIEW);
            glPushMatrix();
            glLoadIdentity();
        }
        else UiSet2DBlock();
    }
    ApplyPass(PASS_UI);
    glBindTexture(GL_TEXTURE_2D, f.texId);
    glColor4f(r, g, b, a);
    glBegin(GL_TRIANGLES);
    float pen = x;
    const bool shadowPass = (r == 0.0f && g == 0.0f && b == 0.0f);
    for (const char* p = text; *p; ++p)
    {
        size_t tl = 0;
        if (const char* gf = ButtonGlyphAt(p, tl))
        {
            const float sz = ButtonGlyphSize(f, scale);
            const ButtonGlyphTexInfo& gti = ButtonGlyphTex(gf);
            const float gsz = shadowPass ? 0.0f : sz * gti.aspect;
            if (!shadowPass && gti.tex)
            {
                glEnd();
                glBindTexture(GL_TEXTURE_2D, gti.tex);
                glColor4f(1.0f, 1.0f, 1.0f, a);
                const float x0 = pen + 1.0f * scale, y0 = baselineY - (float)f.lineHeight * scale * 0.78f, x1 = x0 + gsz, y1 = y0 + sz;
                glBegin(GL_TRIANGLES);
                glTexCoord2f(0, 0); glVertex2f(x0, y0); glTexCoord2f(1, 0); glVertex2f(x1, y0); glTexCoord2f(1, 1); glVertex2f(x1, y1);
                glTexCoord2f(0, 0); glVertex2f(x0, y0); glTexCoord2f(1, 1); glVertex2f(x1, y1); glTexCoord2f(0, 1); glVertex2f(x0, y1);
                glEnd();
                glBindTexture(GL_TEXTURE_2D, f.texId);
                glColor4f(r, g, b, a);
                glBegin(GL_TRIANGLES);
            }
            pen += ButtonGlyphSize(f, scale) * gti.aspect + 2.0f * scale;
            p += tl - 1;
            continue;
        }
        const unsigned char c = (unsigned char)*p;
        if (c >= 128) continue;
        const RealGlyph& gl = f.glyphs[c];
        if (gl.w > 0 && gl.h > 0)
        {
            const float x0 = pen + gl.bearingX * scale;
            const float y0 = baselineY - gl.bearingY * scale;
            const float x1 = x0 + gl.w * scale;
            const float y1 = y0 + gl.h * scale;
            glTexCoord2f(gl.u0, gl.v0); glVertex2f(x0, y0);
            glTexCoord2f(gl.u1, gl.v0); glVertex2f(x1, y0);
            glTexCoord2f(gl.u1, gl.v1); glVertex2f(x1, y1);
            glTexCoord2f(gl.u0, gl.v0); glVertex2f(x0, y0);
            glTexCoord2f(gl.u1, gl.v1); glVertex2f(x1, y1);
            glTexCoord2f(gl.u0, gl.v1); glVertex2f(x0, y1);
        }
        pen += gl.advance * scale;
    }
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    ++g_uiDrawSeq;
    if (g_menuTextDbg)
    {
        static std::map<std::string, int> s_seen;
        char key[320];
        snprintf(key, sizeof(key), "%s|%.3f|%.40s", tag, scale, text ? text : "");
        if (s_seen.find(key) == s_seen.end() && s_seen.size() < 64)
        {
            s_seen[key] = 1;
            int drawn = 0, zero = 0, high = 0, glyphs = 0; float penEnd = x;
            int fw = 0, fh = 0, fb = 0, fadv = 0; float fu0 = 0, fv0 = 0, fu1 = 0, fv1 = 0;
            for (const char* p = text; p && *p; ++p)
            {
                size_t tl = 0;
                if (ButtonGlyphAt(p, tl)) { p += tl - 1; ++glyphs; continue; }
                const unsigned char c = (unsigned char)*p;
                if (c >= 128) { ++high; continue; }
                const RealGlyph& gl = f.glyphs[c];
                if (gl.w > 0 && gl.h > 0)
                {
                    if (!drawn) { fw = gl.w; fh = gl.h; fb = gl.bearingY; fadv = gl.advance; fu0 = gl.u0; fv0 = gl.v0; fu1 = gl.u1; fv1 = gl.v1; }
                    ++drawn;
                }
                else ++zero;
                penEnd += gl.advance * scale;
            }
            GLint bound = -1, bsrc = -1, bdst = -1; GLfloat col[4] = {0, 0, 0, 0};
            GLfloat proj[16] = {0}, mv[16] = {0};
            glGetIntegerv(GL_TEXTURE_BINDING_2D, &bound);
            glGetIntegerv(GL_BLEND_SRC_ALPHA, &bsrc); glGetIntegerv(GL_BLEND_DST_ALPHA, &bdst);
            glGetFloatv(GL_CURRENT_COLOR, col);
            glGetFloatv(GL_PROJECTION_MATRIX, proj);
            glGetFloatv(GL_MODELVIEW_MATRIX, mv);
            checkpointf("MENUTEXT %-11s \"%.40s\" scale %.2f: font id %u valid %d isTex %d atlas %dx%d lineH %d asc %d | glyphs drawn %d zero-size %d icon %d nonascii %d | first glyph %dx%d bear %d adv %d uv %.3f,%.3f..%.3f,%.3f | pen %.1f->%.1f | GL tex2d %d bound %d blend %d (%d,%d) depth %d cull %d col %.2f,%.2f,%.2f,%.2f | proj[0,5,10,11,15]=%.5f,%.5f,%.3f,%.3f,%.3f mv[0,5,12,13,15]=%.4f,%.4f,%.2f,%.2f,%.3f",
                        tag, text ? text : "", scale, (unsigned)f.texId, (int)f.valid, (int)glIsTexture(f.texId),
                        f.atlasW, f.atlasH, f.lineHeight, f.ascender,
                        drawn, zero, glyphs, high, fw, fh, fb, fadv, fu0, fv0, fu1, fv1, x, penEnd,
                        (int)glIsEnabled(GL_TEXTURE_2D), bound, (int)glIsEnabled(GL_BLEND), bsrc, bdst,
                        (int)glIsEnabled(GL_DEPTH_TEST), (int)glIsEnabled(GL_CULL_FACE), col[0], col[1], col[2], col[3],
                        proj[0], proj[5], proj[10], proj[11], proj[15], mv[0], mv[5], mv[12], mv[13], mv[15]);
            if (ProofShotsOn())
            {
                if (!strcmp(tag, "shell") && g_shotRequest.empty()) g_shotRequest = "menutext_shell";
                else if (!strcmp(tag, "pause.row") && g_shotRequest.empty()) g_shotRequest = "menutext_pause";
            }
        }
    }
    if (ownProj)
    {
        if (g_uiBlkPushOldDbg)
        {
            glMatrixMode(GL_MODELVIEW);
            glPopMatrix();
            glMatrixMode(GL_PROJECTION);
            glPopMatrix();
            glMatrixMode(GL_MODELVIEW);
        }
        else UiSet2DBlock();
    }
}

static GLboolean g_uiSavedDepth = GL_FALSE;
static GLboolean g_uiSavedLighting = GL_FALSE;
static GLboolean g_uiSavedCull = GL_FALSE;
static GLboolean g_uiSavedBlend = GL_FALSE;
static GLboolean g_uiSavedTexture2D = GL_FALSE;

static void UiBeginOverlay()
{
    g_uiSavedDepth     = glIsEnabled(GL_DEPTH_TEST);
    g_uiSavedLighting  = glIsEnabled(GL_LIGHTING);
    g_uiSavedCull      = glIsEnabled(GL_CULL_FACE);
    g_uiSavedBlend     = glIsEnabled(GL_BLEND);
    g_uiSavedTexture2D = glIsEnabled(GL_TEXTURE_2D);
    if (g_uiBlkPushOldDbg)
    {
        glMatrixMode(GL_PROJECTION);
        glPushMatrix();
        glLoadIdentity();
        glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
        glMatrixMode(GL_MODELVIEW);
        glPushMatrix();
        glLoadIdentity();
    }
    else
    {
        glGetFloatv(GL_PROJECTION_MATRIX, g_uiSavedProj);
        glGetFloatv(GL_MODELVIEW_MATRIX, g_uiSavedMv);
        UiSet2DBlock();
    }
    ApplyPass(PASS_UI);
}

static void UiEndOverlay()
{
    if (g_uiSavedBlend)     glEnable(GL_BLEND);      else glDisable(GL_BLEND);
    if (g_uiSavedCull)      glEnable(GL_CULL_FACE);  else glDisable(GL_CULL_FACE);
    if (g_uiSavedLighting)  glEnable(GL_LIGHTING);   else glDisable(GL_LIGHTING);
    if (g_uiSavedDepth)     glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    if (g_uiSavedTexture2D) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    if (g_uiBlkPushOldDbg)
    {
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        return;
    }
    glMatrixMode(GL_PROJECTION);
    glLoadMatrixf(g_uiSavedProj);
    glMatrixMode(GL_MODELVIEW);
    glLoadMatrixf(g_uiSavedMv);
}

static void UiDrawQuad(float x, float y, float w, float h, float r, float g, float b, float a)
{
    ++g_uiDrawSeq;
    glDisable(GL_TEXTURE_2D);
    glColor4f(r, g, b, a);
    glBegin(GL_TRIANGLES);
    glVertex2f(x,     y);      glVertex2f(x + w, y);      glVertex2f(x + w, y + h);
    glVertex2f(x,     y);      glVertex2f(x + w, y + h);  glVertex2f(x,     y + h);
    glEnd();
    glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
    glEnable(GL_TEXTURE_2D);
}

static void UiDrawConsoleScreen(const UiScreenState& scr, float anim);
static void UiDrawMissionEnd(float anim);
static std::string LocString(const std::string& key, const std::string& fallback);
static bool g_popupShotDbg = false;
static void UiDrawObjectivePopup(const UiScreenState* scr, float sw, float sh)
{
    if (g_popupShotDbg)
    {
        static size_t s_lastHash = 0; static int s_frames = 0, s_n = 0;
        size_t h = 1469598103934665603ULL;
        for (char c : scr->prompt) h = (h ^ (unsigned char)c) * 1099511628211ULL;
        if (h != s_lastHash || s_lastHash == 0) { s_lastHash = h; s_frames = 0; }
        if (ProofShotsOn() && s_frames < 3 && ++s_frames == 3 && s_n < 3) { extern std::string g_shotRequest; g_shotRequest = "popup" + std::to_string(s_n++); }
    }
    glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0.0f, 0.0f, 0.0f, 0.75f);
    glBegin(GL_TRIANGLES); glVertex2f(0, 0); glVertex2f(sw, 0); glVertex2f(sw, sh); glVertex2f(0, 0); glVertex2f(sw, sh); glVertex2f(0, sh); glEnd();
    glEnable(GL_TEXTURE_2D);
    const float lh = (float)g_uiFont.lineHeight > 0.0f ? (float)g_uiFont.lineHeight : 24.0f;
    const float w43 = (4.0f / 3.0f) / (sw / sh);
    auto fit = [&](const char* ref, float frac) { const float w1 = RealTextWidth(g_uiFont, ref, 1.0f); return w1 > 0.0f ? frac * w43 * sw / w1 : 1.0f; };
    const float sTitle = fit("-New Objective-", 0.380f), sText = fit("Follow the yellow Objective Arrow to", 0.728f), sPress = fit("Press {btna} to continue", 0.406f);
    {
        const float tw = RealTextWidth(g_uiFont, scr->title.c_str(), sTitle);
        DrawRealText(g_uiFont, scr->title.c_str(), (sw - tw) * 0.5f, 0.189f * sh + lh * sTitle * 0.78f, sTitle, 241.0f / 255.0f, 235.0f / 255.0f, 35.0f / 255.0f, 1.0f);
    }
    {
        const float boxW = 0.75f * sw * w43;
        std::vector<std::string> lines; std::string line, word;
        auto flush = [&]() {
            if (word.empty()) return;
            const std::string t = line.empty() ? word : line + " " + word;
            if (!line.empty() && RealTextWidth(g_uiFont, t.c_str(), sText) > boxW) { lines.push_back(line); line = word; } else line = t;
            word.clear(); };
        for (char c : scr->prompt) { if (c == '\r') continue; if (c == ' ' || c == '\n') { flush(); if (c == '\n') { lines.push_back(line); line.clear(); } } else word += c; }
        flush(); if (!line.empty()) lines.push_back(line);
        for (size_t i = 0; i < lines.size() && i < 12; ++i)
        {
            const float tw = RealTextWidth(g_uiFont, lines[i].c_str(), sText);
            DrawRealText(g_uiFont, lines[i].c_str(), (sw - tw) * 0.5f, 0.259f * sh + fmaxf(0.044f * sh, lh * sText * 1.05f) * (float)i + lh * sText * 0.78f, sText, 1.0f, 1.0f, 1.0f, 1.0f);
        }
    }
    {
        const std::string p = "Press {GuiAccept} to continue";
        const float tw = RealTextWidth(g_uiFont, p.c_str(), sPress);
        DrawRealText(g_uiFont, p.c_str(), (sw - tw) * 0.5f, 0.875f * sh + lh * sPress * 0.78f, sPress, 1.0f, 1.0f, 1.0f, 1.0f);
    }
}
static void UiDraw(float screenW, float screenH)
{
    const UiScreenState* scr = UiTop();
    if (scr == nullptr) return;
    MenuTextProbe("UiDraw entry");
    UiBeginOverlay();
    MenuTextProbe("after UiBeginOverlay");
    if (scr->id == UI_SCREEN_OBJECTIVE && !g_campPopupOld)
    {
        UiDrawObjectivePopup(scr, screenW, screenH);
        UiEndOverlay();
        return;
    }
    if (scr->id == UI_SCREEN_MISSIONEND)
    {
        UiDrawMissionEnd(fminf(1.0f, g_uiOpenAnimSec / 1.0f));
        UiEndOverlay();
        return;
    }
    const bool topIsSelect = scr->id == UI_SCREEN_FACTION || scr->id == UI_SCREEN_POST || scr->id == UI_SCREEN_UNIT;
    if (UiSpawnFlowActive() && (topIsSelect || g_pauseBlankOldDbg))
    {
        UiDrawConsoleScreen(*scr, fminf(1.0f, g_uiOpenAnimSec / 0.4f));
        UiEndOverlay();
        return;
    }

    const float uiAnim = fminf(1.0f, g_uiOpenAnimSec / 0.4f);

    UiDrawQuad(0.0f, 0.0f, screenW, screenH, 0.0f, 0.0f, 0.0f, 0.55f * uiAnim);

    const bool gcList = (scr->id == UI_SCREEN_GC);
    const float rowW  = (gcList ? 420.0f : 260.0f) * (screenW / 640.0f);
    const float rowH  = (float)g_uiFont.lineHeight + 6.0f;
    const float gutter = 4.0f;
    const float x0    = (screenW - rowW) * 0.5f;
    const float titleH = rowH;
    const float kTopMargin = 8.0f;
    const float kFooterH   = 48.0f;
    const int fitRows = std::max(4, (int)((screenH - kTopMargin - kFooterH - titleH - gutter) / (rowH + gutter)));
    const int maxRows = gcList ? std::max(4, (int)((screenH - 110.0f) / (rowH + gutter)) - 1) : fitRows;
    size_t firstRow = 0, endRow = scr->rows.size();
    if ((int)scr->rows.size() > maxRows)
    {
        firstRow = (size_t)std::max(0, std::min((int)scr->rows.size() - maxRows, scr->cursor - maxRows / 2));
        endRow = firstRow + (size_t)maxRows;
    }
    const float total = titleH + gutter + (endRow - firstRow) * (rowH + gutter);
    float y = (screenH - total) * 0.5f;
    if ((int)scr->rows.size() > maxRows) y = kTopMargin;
    const float boxTopY = y;

    static int s_rdId = -2, s_rdN = -1, s_rdCur = -1, s_rdH = 0;
    const bool rdLog = g_rdMenuDbg && (s_rdId != (int)scr->id || s_rdN != (int)scr->rows.size()
                                       || s_rdCur != scr->cursor || s_rdH != (int)screenH);
    if (rdLog) { s_rdId = (int)scr->id; s_rdN = (int)scr->rows.size(); s_rdCur = scr->cursor; s_rdH = (int)screenH; }

    if (!scr->prompt.empty())
    {
        const float pw = RealTextWidth(g_uiFont, scr->prompt.c_str(), 0.62f);
        DrawRealText(g_uiFont, scr->prompt.c_str(), (screenW - pw) * 0.5f, y - 14.0f, 0.62f,
                     UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f * uiAnim, "pause.prompt");
    }
    if (!scr->title.empty())
    {
        UiDrawRowStrip(g_uiChrome.topL, g_uiChrome.titleC, g_uiChrome.topR, x0, y, rowW, titleH, 0.9f * uiAnim);
        MenuTextProbe("ui title strip");
        const float tw = RealTextWidth(g_uiFont, scr->title.c_str(), 1.0f);
        DrawRealText(g_uiFont, scr->title.c_str(), (screenW - tw) * 0.5f,
                     y + titleH * 0.72f, 1.0f,
                     UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, UI_TITLE_A * uiAnim, "pause.title");
        y += titleH + gutter;
    }

    for (size_t i = firstRow; i < endRow; ++i)
    {
        const UiRow& row = scr->rows[i];
        const bool focused = ((int)i == scr->cursor);
        const bool last = (i + 1 == endRow);

        GLuint capL = last ? g_uiChrome.botL : g_uiChrome.midL;
        GLuint capR = last ? g_uiChrome.botR : g_uiChrome.midR;
        UiDrawRowStrip(capL, g_uiChrome.itemsC, capR, x0, y, rowW, rowH, (focused ? 1.0f : 0.75f) * uiAnim);

        float r, g, b;
        float a = UI_TEXT_A;
        if (!row.selectable)   { r = g = b = UI_DIM; }
        else if (row.enemy)    { r = 0.90f; g = 0.30f; b = 0.26f; }
        else if (focused)      { r = UI_SEL_R;   g = UI_SEL_G;   b = UI_SEL_B;   a = 1.0f; }
        else                   { r = UI_UNSEL_R; g = UI_UNSEL_G; b = UI_UNSEL_B; }

        const float baseline = y + rowH * 0.74f;
        if (rdLog)
            checkpointf("RDMENU row %d \"%s\" [value \"%s\"]: band y %.1f..%.1f, baseline %.1f, %s",
                        (int)i, row.label.c_str(), row.detail.c_str(), y, y + rowH, baseline,
                        (i >= firstRow && i < endRow) ? "drawn" : (i < firstRow ? "HIDDEN above the window" : "HIDDEN below the window"));
        if (gcList)
        {
            const float dScale = 0.6f;
            const float dw = row.detail.empty() ? 0.0f : RealTextWidth(g_uiFont, row.detail.c_str(), dScale);
            const float room = rowW - 36.0f - (dw > 0.0f ? dw + 16.0f : 0.0f);
            float ls = 0.8f; const float lw0 = RealTextWidth(g_uiFont, row.label.c_str(), ls);
            if (lw0 > room && lw0 > 0.0f) ls *= room / lw0;
            bool anyDetail = false; for (const UiRow& rr : scr->rows) if (!rr.detail.empty()) anyDetail = true;
            const bool action = !anyDetail;
            const float lx = action ? (screenW - RealTextWidth(g_uiFont, row.label.c_str(), ls)) * 0.5f : x0 + 18.0f;
            DrawRealText(g_uiFont, row.label.c_str(), lx, baseline, ls, r, g, b, a * uiAnim);
            if (dw > 0.0f)
                DrawRealText(g_uiFont, row.detail.c_str(), x0 + rowW - dw - 18.0f, baseline, dScale,
                             row.selectable ? UI_UNSEL_R : UI_DIM, row.selectable ? UI_UNSEL_G : UI_DIM, row.selectable ? UI_UNSEL_B : UI_DIM, UI_TEXT_A * uiAnim);
        }
        else
        {
            const float lw = RealTextWidth(g_uiFont, row.label.c_str(), 0.85f);
            DrawRealText(g_uiFont, row.label.c_str(), (screenW - lw) * 0.5f, baseline, 0.85f, r, g, b, a * uiAnim, "pause.row");

            if (!row.detail.empty())
            {
                const float dw = RealTextWidth(g_uiFont, row.detail.c_str(), 0.55f);
                DrawRealText(g_uiFont, row.detail.c_str(), x0 + rowW - dw - 10.0f,
                             baseline, 0.55f, r, g, b, a * uiAnim, "pause.detail");
            }
        }
        y += rowH + gutter;
    }

    if (rdLog)
    {
        const int n = (int)scr->rows.size();
        const float totalAll = titleH + gutter + n * (rowH + gutter);
        const float yAll = (screenH - totalAll) * 0.5f;
        const float firstAll = yAll + (scr->title.empty() ? 0.0f : titleH + gutter);
        int offTop = 0, offBottom = 0;
        for (int i = 0; i < n; ++i)
        {
            const float ry = firstAll + i * (rowH + gutter);
            if (ry < kTopMargin) ++offTop;
            if (ry + rowH > screenH - kFooterH) ++offBottom;
        }
        checkpointf("RDMENU layout id %d \"%s\": screen %.0fx%.0f, %d row(s), rowH %.1f (font lineHeight %d + 6), "
                    "gutter %.1f, titleH %.1f, top margin %.0f, footer %.0f -> fitRows %d, window %d row(s) rows %d..%d, cursor %d",
                    (int)scr->id, scr->title.c_str(), screenW, screenH, n, rowH, g_uiFont.lineHeight, gutter, titleH,
                    kTopMargin, kFooterH, maxRows, (int)(endRow - firstRow), (int)firstRow, (int)endRow - 1, scr->cursor);
        checkpointf("RDMENU before (all %d rows, centred, no window): box %.1f px in %.0f px, top y %.1f, first row %.1f, "
                    "last row bottom %.1f -> %d row(s) above y=%.0f, %d row(s) into the footer band below y=%.0f",
                    n, totalAll, screenH, yAll, firstAll, firstAll + (n - 1) * (rowH + gutter) + rowH,
                    offTop, kTopMargin, offBottom, screenH - kFooterH);
        checkpointf("RDMENU after (window): box %.1f px at y %.1f, first row %.1f, last row bottom %.1f (screen 0..%.0f) "
                    "-> %d row(s) hidden above, %d hidden below",
                    total, boxTopY, boxTopY + (scr->title.empty() ? 0.0f : titleH + gutter),
                    boxTopY + total - gutter, screenH, (int)firstRow, n - (int)endRow);
    }

    {
        const float gl = 22.0f;
        const float fy = screenH - 15.0f - gl;
        DrawRealText(g_uiFont, "{btnb} Back", 18.0f, fy + gl * 0.78f, 0.55f,
                     UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.8f);
        const char* accept = "{btna} Select";
        const float aw = RealTextWidth(g_uiFont, accept, 0.55f);
        const float ax = screenW - 18.0f - aw;
        DrawRealText(g_uiFont, accept, ax, fy + gl * 0.78f, 0.55f,
                     UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.8f);
    }
    UiEndOverlay();
}

static void DrawHudText(const char* text, float x, float baselineY, float scale,
                        float r, float g, float b, float a)
{
    if (text == nullptr || *text == 0) return;
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    ApplyPass(PASS_HUD_2D);

    DrawRealText(g_uiFont, text, x, baselineY, scale, r, g, b, a, "hud");

    ApplyPass(PASS_WORLD_BASELINE);

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static void DrawHudGradientPanel(float xFrac, float yFrac, float wFrac, float hFrac,
    float r, float g, float b, float alphaNear, float capFrac = 0.35f)
{
    const float x0 = xFrac * SCREEN_W;
    const float y0 = yFrac * SCREEN_H;
    const float w = wFrac * SCREEN_W;
    const float h = hFrac * SCREEN_H;
    const float radius = h * 0.5f;
    const float bodyW = fmaxf(0.0f, w - radius);
    const float cy = y0 + h * 0.5f;

    const float fadeSpan = fmaxf(1.0f, radius * capFrac);

    std::vector<float> verts;
    std::vector<float> cols;

    auto pushVert = [&](float x, float y)
    {
        verts.push_back(x); verts.push_back(y);
        const float distPastBody = fmaxf(0.0f, x - x0 - bodyW);
        const float a = alphaNear * (1.0f - fminf(1.0f, distPastBody / fadeSpan));
        cols.push_back(r); cols.push_back(g); cols.push_back(b); cols.push_back(a);
    };

    if (bodyW > 0.5f)
    {
        pushVert(x0, y0);           pushVert(x0 + bodyW, y0);       pushVert(x0 + bodyW, y0 + h);
        pushVert(x0, y0);           pushVert(x0 + bodyW, y0 + h);   pushVert(x0, y0 + h);
    }

    {
        const int kSegs = 14;
        const float cx = x0 + bodyW;
        for (int i = 0; i < kSegs; ++i)
        {
            const float a0 = (-90.0f + 180.0f * (float)i / (float)kSegs) * 3.14159265f / 180.0f;
            const float a1 = (-90.0f + 180.0f * (float)(i + 1) / (float)kSegs) * 3.14159265f / 180.0f;
            pushVert(cx, cy);
            pushVert(cx + radius * cosf(a0), cy + radius * sinf(a0));
            pushVert(cx + radius * cosf(a1), cy + radius * sinf(a1));
        }
    }
    if (verts.empty()) return;

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    ApplyPass(PASS_HUD_2D);

    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, verts.data());
    glEnableClientState(GL_COLOR_ARRAY);
    glColorPointer(4, GL_FLOAT, 0, cols.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts.size() / 2));
    glDisableClientState(GL_COLOR_ARRAY);

    ApplyPass(PASS_WORLD_BASELINE);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

static void DrawHudBar(GLuint texId, float xFrac, float yFrac, float wFrac, float hFrac,
    float fill, float r, float g, float b, float alpha,
    float l = 0.0f, float t = 0.0f, float rr = 1.0f, float bb = 1.0f)
{
    if (fill < 0.0f) fill = 0.0f;
    if (fill > 1.0f) fill = 1.0f;
    const float x0 = xFrac * SCREEN_W;
    const float y0 = yFrac * SCREEN_H;
    const float x1 = x0 + wFrac * SCREEN_W * fill;
    const float y1 = y0 + hFrac * SCREEN_H;
    const float uR = l + (rr - l) * fill;

    const float verts[12] = { x0,y0, x1,y0, x1,y1,  x0,y0, x1,y1, x0,y1 };
    const float uvs[12]   = { l,t,   uR,t,  uR,bb,  l,t,   uR,bb,  l,bb };

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    ApplyPass(PASS_HUD_2D);
    glColor4f(r, g, b, alpha);

    if (texId != 0)
    {
        glEnable(GL_TEXTURE_2D);
        glBindTexture(GL_TEXTURE_2D, texId);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY);
        glTexCoordPointer(2, GL_FLOAT, 0, uvs);
    }
    else
    {
        glDisable(GL_TEXTURE_2D);
    }
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, verts);
    glDrawArrays(GL_TRIANGLES, 0, 6);

    if (texId != 0) glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

static void DrawScopeOverlay()
{
    static GLuint s_tex = 0; static bool s_tried = false;
    if (!s_tried) { s_tried = true; s_tex = LvlTex("weapon_scope"); checkpointf("SCOPE overlay texture \"weapon_scope\": %u", (unsigned)s_tex); }
    if (s_tex == 0) return;
    const float boxW = fminf(1.0f, (SCREEN_H * 4.0f / 3.0f) / (float)SCREEN_W), x0 = 0.5f - boxW * 0.5f;
    const float hw = boxW * 0.5f;
    DrawHudBar(s_tex, x0,      0.0f, hw, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f, 1.0f);
    DrawHudBar(s_tex, 0.5f,    0.0f, hw, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f, 1.0f);
    DrawHudBar(s_tex, x0,      0.5f, hw, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 0.0f);
    DrawHudBar(s_tex, 0.5f,    0.5f, hw, 0.5f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 0.0f, 0.0f);
    if (x0 > 0.0f)
    {
        DrawHudBar(0, 0.0f, 0.0f, x0, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 102.0f / 255.0f);
        DrawHudBar(0, 0.5f + hw, 0.0f, x0, 1.0f, 1.0f, 0.0f, 0.0f, 0.0f, 102.0f / 255.0f);
    }
}

static void DrawHudBarV(GLuint texId, float xFrac, float yFrac, float wFrac, float hFrac,
    float fill, float r, float g, float b, float alpha,
    float l = 0.0f, float t = 0.0f, float rr = 1.0f, float bb = 1.0f)
{
    fill = fminf(1.0f, fmaxf(0.0f, fill));
    const float x0 = xFrac * SCREEN_W, x1 = x0 + wFrac * SCREEN_W;
    const float yB = (yFrac + hFrac) * SCREEN_H, yT = yB - hFrac * SCREEN_H * fill;
    const float uR = l + (rr - l) * fill;
    const float verts[12] = { x0,yB, x0,yT, x1,yT,  x0,yB, x1,yT, x1,yB };
    const float uvs[12]   = { l,t,   uR,t,  uR,bb,  l,t,   uR,bb, l,bb };
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadIdentity(); glOrtho(0, SCREEN_W, SCREEN_H, 0, -1, 1);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    ApplyPass(PASS_HUD_2D);
    glColor4f(r, g, b, alpha);
    if (texId != 0)
    {
        glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, texId);
        glEnableClientState(GL_TEXTURE_COORD_ARRAY); glTexCoordPointer(2, GL_FLOAT, 0, uvs);
    }
    else glDisable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, verts);
    glDrawArrays(GL_TRIANGLES, 0, 6);
    if (texId != 0) glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
}

Vector4 QuatMultiply(const Vector4& a, const Vector4& b)
{
    return Vector4(
        a.m_W * b.m_X + a.m_X * b.m_W + a.m_Y * b.m_Z - a.m_Z * b.m_Y,
        a.m_W * b.m_Y - a.m_X * b.m_Z + a.m_Y * b.m_W + a.m_Z * b.m_X,
        a.m_W * b.m_Z + a.m_X * b.m_Y - a.m_Y * b.m_X + a.m_Z * b.m_W,
        a.m_W * b.m_W - a.m_X * b.m_X - a.m_Y * b.m_Y - a.m_Z * b.m_Z);
}

static Vector4 QuatFromToRotation(const Vector3& from, const Vector3& to)
{
    float dot = from.m_X * to.m_X + from.m_Y * to.m_Y + from.m_Z * to.m_Z;
    if (dot > 0.99999f) return Vector4(0.0f, 0.0f, 0.0f, 1.0f);
    if (dot < -0.99999f)
    {
        Vector3 axis = (fabsf(from.m_X) < 0.9f) ? Vector3(1.0f, 0.0f, 0.0f) : Vector3(0.0f, 1.0f, 0.0f);
        Vector3 perp(
            from.m_Y * axis.m_Z - from.m_Z * axis.m_Y,
            from.m_Z * axis.m_X - from.m_X * axis.m_Z,
            from.m_X * axis.m_Y - from.m_Y * axis.m_X);
        NormalizeInPlace(perp);
        return Vector4(perp.m_X, perp.m_Y, perp.m_Z, 0.0f);
    }
    Vector3 cross(
        from.m_Y * to.m_Z - from.m_Z * to.m_Y,
        from.m_Z * to.m_X - from.m_X * to.m_Z,
        from.m_X * to.m_Y - from.m_Y * to.m_X);
    Vector4 q(cross.m_X, cross.m_Y, cross.m_Z, 1.0f + dot);
    float len = sqrtf(q.m_X * q.m_X + q.m_Y * q.m_Y + q.m_Z * q.m_Z + q.m_W * q.m_W);
    if (len > 0.00001f) { q.m_X /= len; q.m_Y /= len; q.m_Z /= len; q.m_W /= len; }
    return q;
}

static Vector3 Lerp3(const Vector3& a, const Vector3& b, float t)
{
    return Vector3(
        a.m_X + (b.m_X - a.m_X) * t,
        a.m_Y + (b.m_Y - a.m_Y) * t,
        a.m_Z + (b.m_Z - a.m_Z) * t);
}

Vector4 QuatSlerp(const Vector4& a, const Vector4& bIn, float t)
{
    Vector4 b = bIn;
    float dot = a.m_X * b.m_X + a.m_Y * b.m_Y + a.m_Z * b.m_Z + a.m_W * b.m_W;
    if (dot < 0.0f)
    {
        b = Vector4(-b.m_X, -b.m_Y, -b.m_Z, -b.m_W);
        dot = -dot;
    }
    if (dot > 0.9995f)
    {
        Vector4 r(
            a.m_X + (b.m_X - a.m_X) * t, a.m_Y + (b.m_Y - a.m_Y) * t,
            a.m_Z + (b.m_Z - a.m_Z) * t, a.m_W + (b.m_W - a.m_W) * t);
        float len = sqrtf(r.m_X * r.m_X + r.m_Y * r.m_Y + r.m_Z * r.m_Z + r.m_W * r.m_W);
        if (len > 0.00001f) { r.m_X /= len; r.m_Y /= len; r.m_Z /= len; r.m_W /= len; }
        return r;
    }
    float theta0 = acosf(dot);
    float theta = theta0 * t;
    float sinTheta0 = sinf(theta0);
    float s0 = cosf(theta) - dot * sinf(theta) / sinTheta0;
    float s1 = sinf(theta) / sinTheta0;
    return Vector4(
        s0 * a.m_X + s1 * b.m_X, s0 * a.m_Y + s1 * b.m_Y,
        s0 * a.m_Z + s1 * b.m_Z, s0 * a.m_W + s1 * b.m_W);
}

bool PointInRegion(const Vector3& regionPos, const Vector4& regionRot, const Vector3& regionSize,
    const std::string& regionType, const Vector3& worldPoint)
{
    Vector3 rel(worldPoint.m_X - regionPos.m_X, worldPoint.m_Y - regionPos.m_Y, worldPoint.m_Z - regionPos.m_Z);
    Vector4 invRot(-regionRot.m_X, -regionRot.m_Y, -regionRot.m_Z, regionRot.m_W);
    Vector3 local = QuatRotateVector(invRot, rel);

    if (regionType == "box")
    {
        return fabsf(local.m_X) <= regionSize.m_X && fabsf(local.m_Y) <= regionSize.m_Y && fabsf(local.m_Z) <= regionSize.m_Z;
    }
    if (regionType == "cylinder")
    {
        float r = sqrtf(regionSize.m_X * regionSize.m_X + regionSize.m_Z * regionSize.m_Z);
        float horizDistSq = local.m_X * local.m_X + local.m_Z * local.m_Z;
        return horizDistSq <= r * r && fabsf(local.m_Y) <= regionSize.m_Y;
    }
    if (regionType == "sphere")
    {
        float r = regionSize.m_X;
        float distSq = local.m_X * local.m_X + local.m_Y * local.m_Y + local.m_Z * local.m_Z;
        return distSq <= r * r;
    }
    return false;
}

static void PushOutOfSegment2D(float& posX, float& posZ, float ax, float az, float bx, float bz, float minDist)
{
    const float abx = bx - ax, abz = bz - az;
    const float abLenSq = abx * abx + abz * abz;
    float t = 0.0f;
    if (abLenSq > 0.0000001f)
    {
        t = ((posX - ax) * abx + (posZ - az) * abz) / abLenSq;
        if (t < 0.0f) t = 0.0f; else if (t > 1.0f) t = 1.0f;
    }
    const float closestX = ax + abx * t, closestZ = az + abz * t;
    const float ddx = posX - closestX, ddz = posZ - closestZ;
    const float distSq = ddx * ddx + ddz * ddz;
    if (distSq >= minDist * minDist) return;

    if (distSq > 0.0000001f)
    {
        const float dist = sqrtf(distSq);
        const float push = minDist - dist;
        posX += (ddx / dist) * push;
        posZ += (ddz / dist) * push;
    }
    else
    {
        posX += minDist;
    }
}

static uint32_t g_collPushCount = 0;
static float g_collMaxPush = 0.0f;
static char g_collLastModel[64] = { 0 };

static const float PLAYER_COLLISION_RADIUS = 0.4f;

