
struct InstFade { int32_t model = -1; float vis = 0.0f, lod = 0.0f; };

struct RenderQueueItem
{
    uint32_t key = 0;
    const ModelData* md = nullptr;
    const SegmentData* sd = nullptr;
    bool skinned = false;
    uint8_t tag = 0;
    float model[16];
    float col[4];
    float fade[2] = { 0.0f, 2.0f };
};
static std::vector<RenderQueueItem> g_renderQueue;
static bool g_arcGlowDbg = false;
static bool g_arcGlowHideShield = false;
static bool g_arcGlowHideHull = false;
static bool g_kasFreeze = false;

static bool LowdOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "lowdold")) s = 1; } }
    return s == 1;
}
static bool SpiderLodDbg()
{
    static int s = -1;
    if (s < 0) { s = AutotestHas("spiderlod") ? 1 : 0; }
    return s == 1;
}

static bool IsOpaqueEligible(const RenderQueueItem& it)
{
    if (!g_worldOpaqueOk || g_fragab >= 0 || (g_dbgSkip & (32768 | 65536))) return false;
    if (it.skinned || it.sd->interleavedVbo == 0) return false;
    if (it.sd->hardedged || it.sd->transparent) return false;
    return it.fade[0] <= 0.0f && it.fade[1] >= 1.0f;
}

static bool IsOpaqueSkinnedEligible(const RenderQueueItem& it)
{
    if (!g_skinOpaqueOk || (g_dbgSkip & 262144)) return false;
    if (!it.skinned) return false;
    if (it.sd->hardedged || it.sd->transparent) return false;
    return it.fade[0] <= 0.0f && it.fade[1] >= 1.0f;
}

static const float kFolTable[256] = {
    0.288183987f, 0.826781988f, 0.788030982f, 0.0869639963f, 0.348232001f, 0.374394f, 0.593966007f, 0.678770006f,
    0.297205001f, 0.563010991f, 0.270325989f, 0.445829004f, 0.346563011f, 0.37340501f, 0.109531f, 0.276600987f,
    0.580298007f, 0.395090997f, 0.531650007f, 0.63676703f, 0.132067993f, 0.0812650025f, 0.705439985f, 0.136521995f,
    0.909861982f, 0.229348004f, 0.97577399f, 0.790865004f, 0.582175016f, 0.997893989f, 0.552187979f, 0.0643370003f,
    0.37835601f, 0.154946998f, 0.706200004f, 0.0300190002f, 0.874315977f, 0.635953009f, 0.493054986f, 0.84591198f,
    0.404208988f, 0.739387989f, 0.263502985f, 0.00182300003f, 0.988716006f, 0.538188994f, 0.481243998f, 0.0398829989f,
    0.920557976f, 0.335143f, 0.61165899f, 0.701829016f, 0.397852004f, 0.240334004f, 0.0974610001f, 0.706162989f,
    0.845955014f, 0.198798001f, 0.686873972f, 0.608319998f, 0.818400025f, 0.0464890003f, 0.629990995f, 0.446967006f,
    0.617564976f, 0.422693998f, 0.508907974f, 0.129567996f, 0.0256900005f, 0.617018998f, 0.717279017f, 0.760321021f,
    0.786872983f, 0.679067016f, 0.854909003f, 0.363606989f, 0.730664015f, 0.368939996f, 0.55300802f, 0.70607698f,
    0.677887022f, 0.776687026f, 0.495739013f, 0.170490995f, 0.519320011f, 0.688813984f, 0.65367502f, 0.884437025f,
    0.107839003f, 0.0300009996f, 0.994799018f, 0.557066023f, 0.854673982f, 0.958132982f, 0.188666999f, 0.726957023f,
    0.170388997f, 0.440775007f, 0.0693600029f, 0.374233007f, 0.141207993f, 0.39121899f, 0.872847974f, 0.100071996f,
    0.0813279971f, 0.692229986f, 0.514393985f, 0.326714009f, 0.851822972f, 0.68560499f, 0.421626002f, 0.221108004f,
    0.0867829993f, 0.955685019f, 0.688893974f, 0.295316011f, 0.717297018f, 0.484930992f, 0.568539977f, 0.886795998f,
    0.433917999f, 0.5097f, 0.564710021f, 0.971698999f, 0.97823f, 0.654335976f, 0.645331979f, 0.0142909996f,
    0.404136986f, 0.171712995f, 0.337875009f, 0.805639982f, 0.699505985f, 0.368342996f, 0.724530995f, 0.494684011f,
    0.408787996f, 0.542181015f, 0.602429986f, 0.264802009f, 0.147239f, 0.0112539995f, 0.324523002f, 0.359021991f,
    0.147367001f, 0.0612250008f, 0.0867540017f, 0.406991988f, 0.228231996f, 0.89003998f, 0.677138984f, 0.256821007f,
    0.82822001f, 0.877762973f, 0.952395022f, 0.764936984f, 0.991923988f, 0.759729981f, 0.557725012f, 0.247079f,
    0.45174399f, 0.531157017f, 0.655394018f, 0.543540001f, 0.194847003f, 0.161304995f, 0.677722991f, 0.90179801f,
    0.156094998f, 0.445353001f, 0.370115995f, 0.129651994f, 0.927581012f, 0.57208401f, 0.639751971f, 0.721993983f,
    0.625387013f, 0.235516995f, 0.975574017f, 0.914333999f, 0.304201007f, 0.368616015f, 0.455181003f, 0.866214991f,
    0.560397983f, 0.827181995f, 0.604264021f, 0.427626014f, 0.214236006f, 0.602075994f, 0.624208987f, 0.191557005f,
    0.211769998f, 0.387883008f, 0.753485978f, 0.78580898f, 0.137118995f, 0.58614701f, 0.778446972f, 0.607179999f,
    0.975714028f, 0.0713f, 0.959176004f, 0.451171994f, 0.0191409998f, 0.297416002f, 0.88598901f, 0.740319014f,
    0.0522149988f, 0.573900998f, 0.0322339982f, 0.304280013f, 0.212904006f, 0.588263988f, 0.0189970005f, 0.914807022f,
    0.165730998f, 0.504077017f, 0.857352972f, 0.0287350006f, 0.479274005f, 0.212255999f, 0.683775008f, 0.442086011f,
    0.348399013f, 0.56378901f, 0.754341006f, 0.808447003f, 0.0518350005f, 0.662032008f, 0.713346004f, 0.224721f,
    0.785736978f, 0.542702973f, 0.401959002f, 0.337393999f, 0.76384002f, 0.819696009f, 0.722536981f, 0.672421992f,
    0.724847972f, 0.124835998f, 0.324239999f, 0.141892001f, 0.237666994f, 0.419708997f, 0.125547007f, 0.0f,
    0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f,
};
struct FolMesh { int kind = 0; std::string name; float dist = 1000.0f, cum = 0.0f, scale = 1.0f, stiff = 0.0f, colorVar = 0.0f; size_t model = SIZE_MAX; int patch = -1; };
struct FolLayer { std::vector<FolMesh> meshes; int count = 1, spread = 1; bool used = false; };
struct FolPatchClass { std::string name, texName; GLuint tex = 0; float radius = 1.0f;
    struct P { float x, y, z, size, grey, alpha; uint8_t part; }; std::vector<P> parts; };
struct FolInst { float m[16]; int layer = 0, mesh = 0; float r = 1.0f; float tint[3] = { 1.0f, 1.0f, 1.0f }; };
static FolLayer g_folLayers[5];
struct FolPathEntry { uint32_t pathHash = 0; std::vector<int> meshes; float dist = 18.0f; bool flip = false; };
static std::vector<FolPathEntry> g_folPaths;
static uint32_t g_folLcg = 0;
static std::vector<FolPatchClass> g_folPatch;
static std::vector<FolInst> g_folInst;
struct FolRange { uint32_t first = 0, count = 0; };
static const int kFolRangeStride = 512;
static std::vector<FolRange> g_folRanges;
static std::vector<uint8_t> g_folMask;
static std::vector<uint8_t> g_folLumi; static int g_folLumiN = 0; static float g_folGu = 0.0f; static int g_folLumiMap = -1;
static int g_folDim = 0; static float g_folCell = 0.0f;
static bool g_foliageOn = true;
static bool g_folBlend = false;
static float g_instFadeSec = 0.02f;
static float g_foliageMaxDist = 0.0f;
static float g_crownDist = 0.0f;
static float g_crownDistWant = 0.0f;
static bool g_folFlipZ = false;
static uint32_t g_folDrawnModels = 0, g_folDrawnSprites = 0;
static uint32_t g_folI = 0;
static float FolRand() { return kFolTable[(++g_folI) & 0xff]; }
static uint32_t GxHash(const char* str) { uint32_t h = 0x811c9dc5u; for (; *str; ++str) h = (h ^ ((uint32_t)(uint8_t)*str | 0x20u)) * 0x01000193u; return h; }

static void LoadFoliageMask(const std::string& lvlPath)
{
    g_folMask.clear(); g_folDim = 0;
    FILE* f = fopen(lvlPath.c_str(), "rb");
    if (f == nullptr) return;
    auto hdr = [&](long at, char tag[4], uint32_t& size) -> bool { if (fseek(f, at, SEEK_SET) != 0) return false; uint8_t b[8];
        if (fread(b, 1, 8, f) != 8) return false; memcpy(tag, b, 4); size = (uint32_t)b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) | ((uint32_t)b[7] << 24); return true; };
    auto findIn = [&](long at, long end, const char* want, long& outAt, uint32_t& outSize) -> bool {
        char t[4]; uint32_t sz = 0;
        while (at + 8 <= end && hdr(at, t, sz)) { if (memcmp(t, want, 4) == 0) { outAt = at; outSize = sz; return true; } at += 8 + (long)sz; at = (at + 3) & ~3L; }
        return false; };
    char t[4]; uint32_t sz = 0, tS = 0, iS = 0, fS = 0; long tA = 0, iA = 0, fA = 0;
    bool ok = hdr(0, t, sz) && memcmp(t, "ucfb", 4) == 0 && findIn(8, 8 + (long)sz, "tern", tA, tS)
           && findIn(tA + 8, tA + 8 + (long)tS, "INFO", iA, iS) && findIn(tA + 8, tA + 8 + (long)tS, "FOLG", fA, fS);
    float gu = 0.0f; uint16_t gn = 0; uint32_t len = 0;
    if (ok) ok = fseek(f, iA + 8, SEEK_SET) == 0 && fread(&gu, 4, 1, f) == 1 && fseek(f, iA + 8 + 16, SEEK_SET) == 0 && fread(&gn, 2, 1, f) == 1
              && fseek(f, fA + 8, SEEK_SET) == 0 && fread(&len, 4, 1, f) == 1;
    const int dim = gn / 2;
    if (ok && dim > 0 && len == (uint32_t)(dim * dim / 2) && len + 4 <= fS)
    { g_folMask.resize(len); ok = fread(g_folMask.data(), 1, len, f) == len; }
    else ok = false;
    fclose(f);
    if (!ok) { g_folMask.clear(); logf("FOLIAGE: no FOLG in %s\n", lvlPath.c_str()); return; }
    g_folDim = dim; g_folCell = 2.0f * gu;
    g_folGu = gu; g_folLumi.clear(); g_folLumiN = 0; g_folLumiMap = -1;
    FILE* f2 = fopen(lvlPath.c_str(), "rb");
    if (f2 == nullptr) return;
    f = f2; long lA = 0; uint32_t lS = 0;
    if (findIn(tA + 8, tA + 8 + (long)tS, "LUMI", lA, lS) && lS == (uint32_t)gn * gn)
    { g_folLumi.resize(lS); if (fseek(f, lA + 8, SEEK_SET) != 0 || fread(g_folLumi.data(), 1, lS, f) != lS) g_folLumi.clear(); else g_folLumiN = gn; }
    fclose(f2);
}
struct TerrainTexInfo
{
    float gu = 0.0f; int grid = 0, patchEdge = 0;
    std::vector<std::string> ltex;
    std::vector<float> scal;
    std::vector<int> axis;
    std::string dtlx;
};
static bool LoadTerrainTexInfo(const std::string& lvlPath, TerrainTexInfo& out)
{
    out = TerrainTexInfo();
    FILE* f = fopen(lvlPath.c_str(), "rb");
    if (f == nullptr) return false;
    auto hdr = [&](long at, char tag[4], uint32_t& size) -> bool { if (fseek(f, at, SEEK_SET) != 0) return false; uint8_t b[8];
        if (fread(b, 1, 8, f) != 8) return false; memcpy(tag, b, 4); size = (uint32_t)b[4] | ((uint32_t)b[5] << 8) | ((uint32_t)b[6] << 16) | ((uint32_t)b[7] << 24); return true; };
    auto findIn = [&](long at, long end, const char* want, long& outAt, uint32_t& outSize) -> bool {
        char t[4]; uint32_t sz = 0;
        while (at + 8 <= end && hdr(at, t, sz)) { if (memcmp(t, want, 4) == 0) { outAt = at; outSize = sz; return true; } at += 8 + (long)sz; at = (at + 3) & ~3L; }
        return false; };
    char t[4]; uint32_t sz = 0, tS = 0, iS = 0, lS = 0, sS = 0, aS = 0, dS = 0; long tA = 0, iA = 0, lA = 0, sA = 0, aA = 0, dA = 0;
    bool ok = hdr(0, t, sz) && memcmp(t, "ucfb", 4) == 0 && findIn(8, 8 + (long)sz, "tern", tA, tS)
           && findIn(tA + 8, tA + 8 + (long)tS, "INFO", iA, iS) && findIn(tA + 8, tA + 8 + (long)tS, "LTEX", lA, lS)
           && findIn(tA + 8, tA + 8 + (long)tS, "SCAL", sA, sS);
    if (!ok || iS < 20 || lS == 0 || sS < 4) { fclose(f); return false; }
    float gu = 0.0f; uint16_t gn = 0, pe = 0;
    if (fseek(f, iA + 8, SEEK_SET) != 0 || fread(&gu, 4, 1, f) != 1
        || fseek(f, iA + 8 + 16, SEEK_SET) != 0 || fread(&gn, 2, 1, f) != 1
        || fseek(f, iA + 8 + 18, SEEK_SET) != 0 || fread(&pe, 2, 1, f) != 1) { fclose(f); return false; }
    std::vector<uint8_t> lraw(lS);
    if (fseek(f, lA + 8, SEEK_SET) != 0 || fread(lraw.data(), 1, lS, f) != lS) { fclose(f); return false; }
    const int nScal = (int)(sS / 4);
    std::vector<float> scal((size_t)nScal, 0.0f);
    if (fseek(f, sA + 8, SEEK_SET) != 0 || fread(scal.data(), 4, (size_t)nScal, f) != (size_t)nScal) { fclose(f); return false; }
    std::vector<int> axis((size_t)nScal, 0);
    if (findIn(tA + 8, tA + 8 + (long)tS, "AXIS", aA, aS) && aS > 0)
    { std::vector<uint8_t> araw(aS); if (fseek(f, aA + 8, SEEK_SET) == 0 && fread(araw.data(), 1, aS, f) == aS)
        for (int i = 0; i < nScal && i < (int)aS; ++i) axis[(size_t)i] = araw[(size_t)i]; }
    if (findIn(tA + 8, tA + 8 + (long)tS, "DTLX", dA, dS) && dS > 0)
    {
        std::vector<uint8_t> draw(dS);
        if (fseek(f, dA + 8, SEEK_SET) == 0 && fread(draw.data(), 1, dS, f) == dS)
        {
            size_t n = 0; while (n < draw.size() && draw[n] != 0) ++n;
            if (n > 0) out.dtlx.assign((const char*)draw.data(), n);
        }
    }
    fclose(f);
    if (gu <= 0.0f || gn == 0) return false;
    out.gu = gu; out.grid = (int)gn; out.patchEdge = (int)pe; out.scal = scal; out.axis = axis;
    for (size_t i = 0; i < lraw.size(); )
    { size_t j = i; while (j < lraw.size() && lraw[j] != 0) ++j;
      if (j > i) out.ltex.emplace_back((const char*)&lraw[i], j - i);
      i = j + 1; }
    return !out.ltex.empty() && !out.scal.empty();
}
static float FolLumiAt(float x, float z, int map)
{
    if (g_folLumi.empty() || g_folGu <= 0.0f) return 0.5f;
    const int n = g_folLumiN;
    const float fx = x / g_folGu + n * 0.5f, fz = ((map & 1) ? -z : z) / g_folGu + n * 0.5f;
    const int ix = (int)floorf(fx), iz = (int)floorf(fz);
    auto at = [&](int a, int b) -> float { a = a < 0 ? 0 : a >= n ? n - 1 : a; b = b < 0 ? 0 : b >= n ? n - 1 : b;
        return g_folLumi[(size_t)((map & 2) ? (a * n + b) : (b * n + a))] / 255.0f; };
    const float tx = fx - ix, tz = fz - iz;
    return (at(ix, iz) * (1 - tx) + at(ix + 1, iz) * tx) * (1 - tz) + (at(ix, iz + 1) * (1 - tx) + at(ix + 1, iz + 1) * tx) * tz;
}
static int FolMaskAt(int x, int z)
{
    if (x < 0 || z < 0 || x >= g_folDim || z >= g_folDim || g_folMask.empty()) return 0;
    const uint8_t b = g_folMask[(size_t)(g_folDim * z + x) >> 1];
    return (x & 1) ? (b & 0xf) : (b >> 4);
}
static void BuildFolPatchTemplate(FolPatchClass& pc, Level* lvl)
{
    auto prop = [&](const char* n, float def) { List<String> v; return GetPropertyListInherited(lvl, pc.name.c_str(), n, v) && v.Size() > 0 ? (float)atof(v[0].Buffer()) : def; };
    const int num = (int)prop("NumParticles", 50.0f);
    const float minS = prop("MinSize", 10.0f), maxS = prop("MaxSize", 15.0f), alpha = prop("Alpha", 0.5f);
    const float rMin = prop("RadiusFadeMin", -1.0f), rMax = prop("RadiusFadeMax", -1.0f);
    const float dMin = prop("DarknessMin", 1.0f), dMax = prop("DarknessMax", 1.0f);
    { List<String> v; if (GetPropertyListInherited(lvl, pc.name.c_str(), "Texture", v) && v.Size() > 0) { pc.texName = v[0].Buffer(); GrabLvlTexture(lvl, pc.texName.c_str()); } }
    if (getenv("SWBF2_FOLDUMP") && g_lvlTexPixels.count(pc.texName))
    {   const LvlTexPixels& t = g_lvlTexPixels[pc.texName];
        std::string fn = "/tmp/grass_" + pc.texName + ".ppm"; FILE* o = fopen(fn.c_str(), "wb");
        if (o) { fprintf(o, "P6 %d %d 255\n", t.w, t.h); for (size_t i = 0; i < (size_t)t.w * t.h; ++i) fwrite(&t.px[i * 4], 1, 3, o); fclose(o); }
        fn = "/tmp/grass_" + pc.texName + "_a.pgm"; o = fopen(fn.c_str(), "wb");
        if (o) { fprintf(o, "P5 %d %d 255\n", t.w, t.h); for (size_t i = 0; i < (size_t)t.w * t.h; ++i) fwrite(&t.px[i * 4 + 3], 1, 1, o); fclose(o); } }
    static uint32_t s_lcg = 0;
    auto r01 = [&]() { s_lcg = s_lcg * 0x19660du + 0x3c6ef35fu; const uint32_t a = s_lcg; s_lcg = s_lcg * 0x19660du + 0x3c6ef35fu;
        uint32_t bits = ((s_lcg & 0xffff01ffu) | (a >> 16)) >> 9 | 0x3f800000u; float v; memcpy(&v, &bits, 4); return v - 1.0f; };
    pc.parts.clear(); pc.radius = 0.0f;
    for (int i = 0; i < num && i < 4096; ++i)
    {
        FolPatchClass::P q{}; float fade = 1.0f;
        if (rMax > 0.0f)
        {
            for (int g = 0; g < 64; ++g)
            {
                q.x = (2.0f * r01() - 1.0f) * rMax; q.z = (2.0f * r01() - 1.0f) * rMax;
                const float d = sqrtf(q.x * q.x + q.z * q.z);
                if (d < rMin) { fade = 1.0f; break; }
                if (d < rMax) { fade = 1.0f - (d - rMin) / (rMax - rMin); if (fade > 0.0f) break; }
            }
        }
        else { q.x = (r01() - 0.5f) * 2.0f; q.z = (r01() - 0.5f) * 2.0f; }
        q.size = (r01() * (maxS - minS) + minS) * 1.1f;
        q.grey = r01() * (dMax - dMin) + dMin; q.alpha = alpha;
        q.part = (uint8_t)(i & 3);
        q.y = (1.0f - fade) * minS * -0.5f;
        pc.radius = fmaxf(pc.radius, sqrtf(q.x * q.x + q.z * q.z) + q.size);
        pc.parts.push_back(q);
    }
}
static void LoadFoliageLayers(Level* lvl, std::vector<ModelData>& uniqueModels, std::unordered_map<std::string, size_t>& modelNameToIndex)
{
    for (FolLayer& L : g_folLayers) L = FolLayer();
    g_folPatch.clear(); g_folInst.clear(); g_folPaths.clear();
    if (lvl == nullptr) return;
    auto H = [](const char* n) { return (uint32_t)LibSWBF2::FNV::Hash(String(n)); };
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Prop);
    uint32_t nMesh = 0, nModels = 0;
    std::unordered_map<uint32_t, std::string> byHash;
    if (cfgs.Size() > 0)
    {
        const List<Model>& models = lvl->GetModels();
        for (size_t i = 0; i < models.Size(); ++i) { const std::string n = models[i].GetName().Buffer(); byHash.emplace(GxHash(n.c_str()), n); }
        const List<EntityClass>& classes = lvl->GetEntityClasses();
        for (size_t i = 0; i < classes.Size(); ++i) { const std::string n = classes[i].GetTypeName().Buffer(); byHash.emplace(GxHash(n.c_str()), n); }
    }
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        const List<const Field*> layers = cfgs[c]->GetFields(H("Layer"));
        for (size_t li = 0; li < layers.Size(); ++li)
        {
            const int idx = (int)layers[li]->GetFloat(0);
            if (idx < 0 || idx > 3) continue;
            FolLayer& L = g_folLayers[idx]; L.used = true;
            const LibSWBF2::Wrappers::Scope& ls = layers[li]->m_Scope;
            const float sf = FxF1(FxF(ls, H("SpreadFactor")), 0.0f);
            L.spread = (int)sf; L.count = 1;
            if (L.spread == 0) { L.spread = 1; if (sf > 0.0f) L.count = (int)(1.0f / sf); }
            const List<const Field*> meshes = ls.GetFields(H("Mesh"));
            float total = 0.0f;
            for (size_t mi = 0; mi < meshes.Size() && L.meshes.size() < 32; ++mi)
            {
                const LibSWBF2::Wrappers::Scope& ms = meshes[mi]->m_Scope;
                FolMesh m;
                const Field* gp = FxF(ms, H("GrassPatch")); const Field* lp = FxF(ms, H("LeafPatch")); const Field* fl = FxF(ms, H("File"));
                const Field* src = gp ? gp : lp ? lp : fl;
                if (src == nullptr) continue;
                m.kind = gp ? 2 : lp ? 3 : 1;
                { const auto it = byHash.find(src->GetUInt32(0)); m.name = (it != byHash.end()) ? it->second : std::string(); }
                if (src->GetNumValues() > 1) m.dist = src->GetFloat(1);
                if (m.dist <= 0.0f || m.dist > 1000.0f) m.dist = 1000.0f;
                if (m.name.empty()) { checkpointf("FOLIAGE: mesh entry hash 0x%08x not in the level", src->GetUInt32(0)); continue; }
                m.cum = FxF1(FxF(ms, H("Frequency")), 0.0f); total += m.cum;
                m.scale = FxF1(FxF(ms, H("Scale")), 1.0f);
                m.stiff = FxF1(FxF(ms, H("Stiffness")), 0.0f);
                m.colorVar = FxF1(FxF(ms, H("ColorVariation")), 0.0f);
                std::string base = m.name; { const size_t dot = base.rfind('.'); if (dot != std::string::npos) base = base.substr(0, dot); }
                if (m.kind == 1)
                {
                    auto it = modelNameToIndex.find(base);
                    if (it != modelNameToIndex.end()) m.model = it->second;
                    else if (const Model* mdl = lvl->GetModel(String(base.c_str())))
                    {
                        ModelData md; BuildModelData(*mdl, md);
                        if (!md.segments.empty()) { m.model = uniqueModels.size(); uniqueModels.push_back(md); modelNameToIndex[base] = m.model; ++nModels; }
                    }
                }
                else if (m.kind == 2)
                {
                    int found = -1;
                    for (size_t k = 0; k < g_folPatch.size(); ++k) if (g_folPatch[k].name == base) found = (int)k;
                    if (found < 0) { FolPatchClass pc; pc.name = base; BuildFolPatchTemplate(pc, lvl); found = (int)g_folPatch.size(); g_folPatch.push_back(pc); }
                    m.patch = found;
                }
                L.meshes.push_back(m); ++nMesh;
            }
            float acc = 0.0f; for (FolMesh& m : L.meshes) { acc += (total > 0.0f) ? m.cum / total : 1.0f; m.cum = acc; }
        }
        const List<const Field*> blocks = cfgs[c]->GetFields(0x40b06ff7u);
        for (size_t bi = 0; bi < blocks.Size(); ++bi)
        {
            const List<const Field*> paths = blocks[bi]->m_Scope.GetFields(0x84874d36u);
            for (size_t pi2 = 0; pi2 < paths.Size(); ++pi2)
            {
                FolPathEntry pe; pe.pathHash = paths[pi2]->GetUInt32(0);
                const LibSWBF2::Wrappers::Scope& ps = paths[pi2]->m_Scope;
                pe.dist = FxF1(FxF(ps, 0x2eb31462u), 18.0f);
                pe.flip = FxF(ps, 0xbad71c66u) != nullptr;
                const List<const Field*> cls = ps.GetFields(0x6850acc6u);
                for (size_t ci = 0; ci < cls.Size(); ++ci)
                {
                    const auto it = byHash.find(cls[ci]->GetUInt32(0));
                    if (it == byHash.end()) continue;
                    List<String> g; if (!GetPropertyListInherited(lvl, it->second.c_str(), "GeometryName", g) || g.Size() == 0) continue;
                    std::string base = g[0].Buffer(); { const size_t dot = base.rfind('.'); if (dot != std::string::npos) base = base.substr(0, dot); }
                    FolMesh m; m.kind = 1; m.name = it->second; m.dist = 1000.0f;
                    auto mi = modelNameToIndex.find(base);
                    if (mi != modelNameToIndex.end()) m.model = mi->second;
                    else if (const Model* mdl = lvl->GetModel(String(base.c_str()))) { ModelData md; BuildModelData(*mdl, md); if (!md.segments.empty()) { m.model = uniqueModels.size(); uniqueModels.push_back(md); modelNameToIndex[base] = m.model; ++nModels; } }
                    if (m.model == SIZE_MAX) continue;
                    g_folLayers[4].used = true; pe.meshes.push_back((int)g_folLayers[4].meshes.size()); g_folLayers[4].meshes.push_back(m);
                }
                if (!pe.meshes.empty()) g_folPaths.push_back(pe);
            }
        }
    }
    for (const FolPathEntry& pe : g_folPaths) checkpointf("FOLIAGE path entry 0x%08x: %u class(es) (%s...), every %.0f m%s", pe.pathHash, (unsigned)pe.meshes.size(), g_folLayers[4].meshes[(size_t)pe.meshes[0]].name.c_str(), pe.dist, pe.flip ? ", flipped" : "");
    for (int i = 0; i < 4; ++i)
        if (g_folLayers[i].used)
        {
            std::string names; for (const FolMesh& m : g_folLayers[i].meshes) { char b[96]; snprintf(b, sizeof(b), " %s%s(%.0f m)", m.kind == 2 ? "GP:" : m.kind == 3 ? "LP:" : "", m.name.c_str(), m.dist); names += b; }
            checkpointf("FOLIAGE layer %d: count %d spread %d:%s", i, g_folLayers[i].count, g_folLayers[i].spread, names.c_str());
        }
    for (const FolPatchClass& pc : g_folPatch)
        checkpointf("FOLIAGE patch class %s: %u sprites, radius %.1f, texture %s %s", pc.name.c_str(), (unsigned)pc.parts.size(), pc.radius, pc.texName.c_str(), g_lvlTexPixels.count(pc.texName) ? "found" : "MISSING");
    checkpointf("FOLIAGE: %u prp_ config(s), %u mesh entries, %u foliage model(s) loaded", (unsigned)cfgs.Size(), nMesh, nModels);
}
static void PlaceFoliage(const TerrainData& td, const std::vector<ModelData>& uniqueModels)
{
    g_folInst.clear();
    const int D = g_folDim, D8 = g_folDim > 0 ? (D + 1) / 2 : 0, half = D / 2;
    uint32_t hint = 0;
    auto place = [&](int layer, int cx, int cz) {
        const FolLayer& L = g_folLayers[layer];
        const int s = L.spread;
        if (s >= 2 && ((cx % s) != 0 || (cz % s) != 0)) return;
        const float r = FolRand();
        int mi = -1;
        for (size_t k = 0; k < L.meshes.size(); ++k) if (r <= L.meshes[k].cum) { mi = (int)k; break; }
        if (mi < 0) return;
        const float rx = FolRand(), rz = FolRand(), ry = FolRand();
        const float xf = ((float)s * rx * 0.9f + (((float)(cx - half)) + 0.5f) - (float)s * 0.45f) * g_folCell;
        const float zf = ((float)s * rz * 0.9f + (((float)(cz - half)) + 0.5f) - (float)s * 0.45f) * g_folCell;
        const float yaw = ry * 6.1415f;
        const FolMesh& m = L.meshes[(size_t)mi];
        const float wx = xf, wz = g_folFlipZ ? zf : -zf;
        float h = 0.0f; Vector3 n(0.0f, 1.0f, 0.0f);
        if (m.kind == 1) { if (!GetTerrainHeightAt(td, wx, wz, h, n, hint)) return; }
        else
        {
            float h0 = 0, h1 = 0, h2 = 0; Vector3 t;
            if (!GetTerrainHeightAt(td, wx, wz + 4.0f, h0, t, hint) || !GetTerrainHeightAt(td, wx - 3.0f, wz - 3.0f, h1, t, hint) || !GetTerrainHeightAt(td, wx + 3.0f, wz - 3.0f, h2, t, hint)) return;
            h = (h0 + h1 + h2) / 3.0f;
            const float ax = -3.0f, ay = h1 - h0, az = -7.0f, bx = 3.0f, by = h2 - h0, bz = -7.0f;
            n = Vector3(ay * bz - az * by, az * bx - ax * bz, ax * by - ay * bx);
            if (n.m_Y < 0.0f) n = Vector3(-n.m_X, -n.m_Y, -n.m_Z);
        }
        float ux = n.m_X * (1.0f - m.stiff), uy = n.m_Y * (1.0f - m.stiff) + m.stiff, uz = n.m_Z * (1.0f - m.stiff);
        const float ul = sqrtf(ux * ux + uy * uy + uz * uz); if (ul < 1e-5f) { ux = 0; uy = 1; uz = 0; } else { ux /= ul; uy /= ul; uz /= ul; }
        const float yy = (m.kind == 1) ? yaw : 0.0f;
        float fx = sinf(yy), fz = cosf(yy), fy = 0.0f;
        float rxv = uy * fz - uz * fy, ryv = uz * fx - ux * fz, rzv = ux * fy - uy * fx;
        const float rl = sqrtf(rxv * rxv + ryv * ryv + rzv * rzv); rxv /= rl; ryv /= rl; rzv /= rl;
        fx = ryv * uz - rzv * uy; fy = rzv * ux - rxv * uz; fz = rxv * uy - ryv * ux;
        const float sc = (m.kind == 1) ? m.scale : 1.0f;
        FolInst fi; fi.layer = layer; fi.mesh = mi;
        const float M[16] = { rxv * sc, ryv * sc, rzv * sc, 0,  ux * sc, uy * sc, uz * sc, 0,  fx * sc, fy * sc, fz * sc, 0,  wx, h, wz, 1 };
        memcpy(fi.m, M, sizeof(M));
        fi.r = (m.kind == 1 && m.model < uniqueModels.size()) ? uniqueModels[m.model].boundRadius * sc : (m.patch >= 0 ? g_folPatch[(size_t)m.patch].radius : 2.0f);
        g_folInst.push_back(fi);
    };
    for (int bz = 0; bz < D8; ++bz)
        for (int bx = 0; bx < D8; ++bx)
            for (int L = 0; L < 4; ++L)
            {
                if (!g_folLayers[L].used || g_folLayers[L].meshes.empty()) continue;
                bool any = false;
                for (int k = 0; k < 4 && !any; ++k) any = (FolMaskAt(2 * bx + (k & 1), 2 * bz + (k >> 1)) >> L) & 1;
                if (!any) continue;
                g_folI = (uint32_t)(bz * D8 + bx + 2 * bz + L);
                for (int lz = 0; lz < 2; ++lz)
                    for (int lx = 0; lx < 2; ++lx)
                    {
                        const int cx = 2 * bx + lx, cz = 2 * bz + lz;
                        if (!((FolMaskAt(cx, cz) >> L) & 1)) continue;
                        for (int c = 0; c < g_folLayers[L].count; ++c) place(L, cx, cz);
                    }
            }
    if (!g_folLumi.empty() && td.vCount > 0 && td.bakedColors.size() >= (size_t)td.vCount * 4)
    {
        double best = -2.0;
        for (int map = 0; map < 4; ++map)
        {
            double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0; uint32_t n = 0;
            for (uint32_t v = 0; v < td.vCount; v += 7)
            {
                const double a = FolLumiAt(td.verts[v].m_X, td.verts[v].m_Z, map);
                const double b = (td.bakedColors[v * 4] + td.bakedColors[v * 4 + 1] + td.bakedColors[v * 4 + 2]) / 765.0;
                sa += a; sb += b; saa += a * a; sbb += b * b; sab += a * b; ++n;
            }
            const double cov = sab / n - (sa / n) * (sb / n), va = saa / n - (sa / n) * (sa / n), vb = sbb / n - (sb / n) * (sb / n);
            const double r = (va > 0 && vb > 0) ? cov / sqrt(va * vb) : 0.0;
            checkpointf("FOLIAGE LUMI orientation %d: r = %.3f", map, r);
            if (r > best) { best = r; g_folLumiMap = map; }
        }
    }
    for (FolInst& fi : g_folInst)
    {
        const FolMesh& m = g_folLayers[fi.layer].meshes[(size_t)fi.mesh];
        const float L = FolLumiAt(fi.m[12], fi.m[14], g_folLumiMap < 0 ? 0 : g_folLumiMap) + (m.kind == 1 ? 0.5f : 0.0f);
        const float c = fminf(0.7f * L + 0.6f, 1.0f);
        const float prod = fi.m[12] * fi.m[14]; uint32_t st; memcpy(&st, &prod, 4); st ^= 0xc71c2830u;
        auto u01 = [&]() { st = st * 0x19660du + 0x3c6ef35fu; const uint32_t a = st; st = st * 0x19660du + 0x3c6ef35fu;
            uint32_t bits = (((st & 0xffff01ffu) | (a >> 16)) >> 9) | 0x3f800000u; float v; memcpy(&v, &bits, 4); return v - 1.0f; };
        st = st * 0x19660du + 0x3c6ef35fu; st = st * 0x19660du + 0x3c6ef35fu;
        for (int k = 0; k < 3; ++k) fi.tint[k] = c * (1.0f - m.colorVar * u01());
    }
    uint32_t nPath = 0;
    for (const FolPathEntry& pe : g_folPaths)
    {
        const std::vector<SpawnPathNode>* nodes = nullptr;
        for (const auto& kv : g_spawnPaths) if (GxHash(kv.first.c_str()) == pe.pathHash) { nodes = &kv.second; break; }
        if (nodes == nullptr || nodes->size() < 2) continue;
        Vector3 cur = (*nodes)[0].position;
        for (size_t k = 1; k < nodes->size(); ++k)
        {
            const Vector3 nx = (*nodes)[k].position;
            for (int guard = 0; guard < 10000; ++guard)
            {
                float dx = nx.m_X - cur.m_X, dy = nx.m_Y - cur.m_Y, dz = nx.m_Z - cur.m_Z;
                const float l = sqrtf(dx * dx + dy * dy + dz * dz);
                if (l <= pe.dist || l < 1e-4f) break;
                dx /= l; dy /= l; dz /= l;
                const uint32_t a = g_folLcg * 0x19660du + 0x3c6ef35fu; g_folLcg = a * 0x19660du + 0x3c6ef35fu;
                const int mi = pe.meshes[(size_t)(((g_folLcg & 0xffff0000u) | (a >> 16)) % (uint32_t)pe.meshes.size())];
                const float sg = pe.flip ? -1.0f : 1.0f;
                float rx = -dz * sg, rz = dx * sg; { const float rl = sqrtf(rx * rx + rz * rz); if (rl > 1e-5f) { rx /= rl; rz /= rl; } }
                const float fx = -rz, fz = rx;
                const float px = cur.m_X + dx * pe.dist * 0.5f, py = cur.m_Y + dy * pe.dist * 0.5f, pz = cur.m_Z + dz * pe.dist * 0.5f;
                FolInst fi; fi.layer = 4; fi.mesh = mi;
                const float M[16] = { rx, 0, rz, 0,  0, 1, 0, 0,  fx, 0, fz, 0,  px, py, pz, 1 };
                memcpy(fi.m, M, sizeof(M));
                const FolMesh& fm = g_folLayers[4].meshes[(size_t)mi];
                fi.r = fm.model < uniqueModels.size() ? uniqueModels[fm.model].boundRadius : 5.0f;
                g_folInst.push_back(fi); ++nPath;
                cur = Vector3(cur.m_X + dx * pe.dist, cur.m_Y + dy * pe.dist, cur.m_Z + dz * pe.dist);
            }
        }
    }
    checkpointf("FOLIAGE path props: %u placed from %u path entr(ies)", nPath, (unsigned)g_folPaths.size());
    std::stable_sort(g_folInst.begin(), g_folInst.end(), [](const FolInst& a, const FolInst& b) {
        if (a.layer != b.layer) return a.layer < b.layer;
        return a.mesh < b.mesh;
    });
    g_folRanges.assign((size_t)5 * kFolRangeStride, FolRange{});
    for (size_t i = 0; i < g_folInst.size(); )
    {
        const int L = g_folInst[i].layer, mi = g_folInst[i].mesh;
        size_t j = i + 1;
        while (j < g_folInst.size() && g_folInst[j].layer == L && g_folInst[j].mesh == mi) ++j;
        if (L >= 0 && L < 5 && mi >= 0 && mi < kFolRangeStride)
            g_folRanges[(size_t)L * kFolRangeStride + (size_t)mi] = { (uint32_t)i, (uint32_t)(j - i) };
        i = j;
    }
    uint32_t perLayer[5] = {};
    for (const FolInst& fi : g_folInst) ++perLayer[fi.layer];
    {
        for (size_t k = 0; k < g_folInst.size() && k < 6; k += 1) { const FolInst& fi = g_folInst[k * (g_folInst.size() / 6 + 1) < g_folInst.size() ? k * (g_folInst.size() / 6 + 1) : k];
            checkpointf("FOLIAGE sample %u: layer %d at (%.1f, %.1f, %.1f)", (unsigned)k, fi.layer, fi.m[12], fi.m[13], fi.m[14]); }
    }
    {
        uint64_t verts = 0, idx = 0;
        for (const FolInst& fi : g_folInst) { const FolMesh& m = g_folLayers[fi.layer].meshes[(size_t)fi.mesh];
            if (m.kind == 1 && m.model < uniqueModels.size()) for (const SegmentData& sd : uniqueModels[m.model].segments) { verts += sd.vCount; idx += sd.iCount; } }
        for (int L = 0; L < 4; ++L) for (const FolMesh& m : g_folLayers[L].meshes) if (m.kind == 1 && m.model < uniqueModels.size()) {
            uint32_t v = 0, i = 0; GLenum mode = 0; for (const SegmentData& sd : uniqueModels[m.model].segments) { v += sd.vCount; i += sd.iCount; mode = sd.glMode; }
            checkpointf("FOLIAGE model %s: %u segs, %u verts, %u idx, mode %s", m.name.c_str(), (unsigned)uniqueModels[m.model].segments.size(), v, i, mode == GL_TRIANGLE_STRIP ? "strip" : "list"); }
        checkpointf("FOLIAGE merged size: %llu verts (%.1f MB at 32 B), %llu indices", (unsigned long long)verts, verts * 32.0 / 1048576.0, (unsigned long long)idx);
    }
    checkpointf("FOLIAGE placed %u instance(s): layers %u / %u / %u / %u (dim %d, cell %.1f m)", (unsigned)g_folInst.size(), perLayer[0], perLayer[1], perLayer[2], perLayer[3], g_folDim, g_folCell);
}
struct LeafClass { std::string name, texName; GLuint tex = 0; float maxDist = 1000.0f, heightScale = 1.0f; bool vine = false;
    std::vector<FolPatchClass::P> parts; GLuint vbo = 0; uint32_t verts = 0; };
struct LeafObj { float m[16]; int cls = 0; float r = 5.0f; };
static std::vector<LeafClass> g_leafClass;
static std::vector<LeafObj> g_leafObj;
static void BuildLeafTemplate(LeafClass& lc, Level* lvl)
{
    auto prop = [&](const char* n, float def) { List<String> v; return GetPropertyListInherited(lvl, lc.name.c_str(), n, v) && v.Size() > 0 ? (float)atof(v[0].Buffer()) : def; };
    const float radius = prop("Radius", 5.0f), hs = prop("HeightScale", 1.0f), height = prop("Height", 5.0f), cone = prop("ConeHeight", 0.0f);
    const float minS = prop("MinSize", 10.0f), maxS = prop("MaxSize", 15.0f), alpha = prop("Alpha", 0.5f);
    const float dMin = prop("DarknessMin", 1.0f), dMax = prop("DarknessMax", 1.0f);
    const int num = (int)prop("NumParticles", 50.0f);
    const uint32_t seed = (uint32_t)prop("Seed", 0.0f);
    float off[3] = { 0, 0, 0 };
    { List<String> v; if (GetPropertyListInherited(lvl, lc.name.c_str(), "Offset", v) && v.Size() > 0) sscanf(v[0].Buffer(), "%f %f %f", &off[0], &off[1], &off[2]); }
    { List<String> v; lc.vine = GetPropertyListInherited(lvl, lc.name.c_str(), "Vine", v) && v.Size() > 0 && atoi(v[0].Buffer()) != 0; }
    { List<String> v; if (GetPropertyListInherited(lvl, lc.name.c_str(), "Texture", v) && v.Size() > 0) { lc.texName = v[0].Buffer(); GrabLvlTexture(lvl, lc.texName.c_str()); } }
    if (getenv("SWBF2_FOLDUMP") && g_lvlTexPixels.count(lc.texName))
    {
        const LvlTexPixels& t = g_lvlTexPixels[lc.texName];
        std::string fn = "/tmp/leaf_" + lc.texName + ".ppm"; FILE* o = fopen(fn.c_str(), "wb");
        if (o) { fprintf(o, "P6 %d %d 255\n", t.w, t.h); for (size_t i = 0; i < (size_t)t.w * t.h; ++i) fwrite(&t.px[i * 4], 1, 3, o); fclose(o); }
        fn = "/tmp/leaf_" + lc.texName + "_a.pgm"; o = fopen(fn.c_str(), "wb");
        if (o) { fprintf(o, "P5 %d %d 255\n", t.w, t.h); for (size_t i = 0; i < (size_t)t.w * t.h; ++i) fwrite(&t.px[i * 4 + 3], 1, 1, o); fclose(o); }
    }
    lc.maxDist = prop("MaxDistance", 1000.0f); lc.heightScale = hs;
    uint32_t st = ((seed ^ 0xc71c2830u) * 0x19660du + 0x3c6ef35fu) * 0x19660du + 0x3c6ef35fu;
    auto step = [&]() { st = st * 0x19660du + 0x3c6ef35fu; return st; };
    auto f01 = [](uint32_t hi, uint32_t lo) { uint32_t bits = (((hi & 0xffff01ffu) | (lo >> 16)) >> 9) | 0x3f800000u; float v; memcpy(&v, &bits, 4); return v - 1.0f; };
    const float lx = -g_sunWorldDir[0], ly = -g_sunWorldDir[1], lz = -g_sunWorldDir[2];
    lc.parts.clear();
    int quad = 0;
    for (int i = 0; i < num && i < 512; ++i)
    {
        FolPatchClass::P q{};
        for (int g = 0; g < 64; ++g)
        {
            const uint32_t a = step(), b = step(), c = step(), d = step(), e = step(), f = step();
            q.x = f01(f, e) * radius * 1.5f; q.y = f01(d, c) * radius; q.z = f01(b, a) * radius * 1.5f;
            if (quad < 2) q.x = -q.x;
            if (quad == 1 || quad == 2) q.z = -q.z;
            quad = (quad + 1) & 3;
            if (q.x * q.x + q.y * q.y + q.z * q.z <= radius * radius) break;
        }
        q.y *= (height / fmaxf(hs, 1e-3f)) / fmaxf(radius, 1e-3f);
        if (cone > 0.0f && height - q.y > 0.0f && q.y > height - cone) { const float k = (height - q.y) / cone; q.x *= k; q.z *= k; }
        { const uint32_t a = step(), b = step(); q.size = f01(b, a) * (maxS - minS) + minS; }
        {
            const uint32_t a = step(), b = step();
            const float half = (dMax - dMin) * 0.5f;
            const float l = sqrtf(q.x * q.x + q.y * q.y + q.z * q.z);
            const float dn = l > 1e-5f ? (q.x * lx + q.y * ly + q.z * lz) / l : 0.0f;
            q.grey = fminf(1.0f, fmaxf(0.0f, f01(b, a) * half + dMin - dn * half));
        }
        step(); step();
        q.part = (uint8_t)(i & 3); q.alpha = alpha;
        q.x += off[0]; q.y += off[1] / fmaxf(hs, 1e-3f); q.z += off[2];
        lc.parts.push_back(q);
    }
}
static void PlaceLeafPatches(Level* lvl, const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels)
{
    g_leafClass.clear(); g_leafObj.clear();
    if (lvl == nullptr) return;
    const uint32_t hOdf = (uint32_t)LibSWBF2::FNV::Hash(String("AttachOdf")), hHp = (uint32_t)LibSWBF2::FNV::Hash(String("AttachToHardPoint"));
    std::unordered_map<std::string, std::vector<std::pair<int, std::string>>> byClass;
    auto leafIdx = [&](const std::string& n) -> int {
        for (size_t k = 0; k < g_leafClass.size(); ++k) if (g_leafClass[k].name == n) return (int)k;
        { Level* el = lvl; const EntityClass* ec = GetEntityClassAnyLevel(el, n.c_str(), el);
          if (ec == nullptr || strcasecmp(ec->GetBaseName().Buffer(), "leafpatch") != 0) return -1; }
        LeafClass lc; lc.name = n; BuildLeafTemplate(lc, lvl); g_leafClass.push_back(lc); return (int)g_leafClass.size() - 1; };
    uint32_t skippedVine = 0;
    for (const PlacedInstance& pi : placed)
    {
        if (pi.worldClass.empty() || pi.modelIndex >= uniqueModels.size()) continue;
        auto it = byClass.find(pi.worldClass);
        if (it == byClass.end())
        {
            std::vector<std::pair<int, std::string>> att;
            Level* ecLvl = lvl;
            const EntityClass* ec = GetEntityClassAnyLevel(ecLvl, pi.worldClass.c_str(), ecLvl);
            if (ec != nullptr)
            {
                List<LibSWBF2::FNVHash> hs; List<String> vs; ec->GetOverriddenProperties(hs, vs); int cur = -1;
                for (size_t k = 0; k < hs.Size(); ++k)
                {
                    if ((uint32_t)hs[k] == hOdf) cur = leafIdx(vs[k].Buffer());
                    else if ((uint32_t)hs[k] == hHp && cur >= 0 && att.size() < 16) att.push_back({ cur, vs[k].Buffer() });
                }
            }
            it = byClass.emplace(pi.worldClass, att).first;
        }
        if (it->second.empty()) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        float R[16]; QuatToMatrix(pi.rotation, R);
        for (const auto& a : it->second)
        {
            const LeafClass& lc = g_leafClass[(size_t)a.first];
            if (lc.vine) { ++skippedVine; continue; }
            size_t h = SIZE_MAX;
            for (size_t k = 0; k < md.hardpoints.size(); ++k) if (strcasecmp(md.hardpoints[k].first.c_str(), a.second.c_str()) == 0) { h = k; break; }
            if (h == SIZE_MAX) continue;
            const Vector3 hp = QuatRotateVector(pi.rotation, md.hardpoints[h].second);
            Vector3 up = QuatRotateVector(pi.rotation, QuatRotateVector(md.hardpointRot.size() > h ? md.hardpointRot[h] : Vector4(0, 0, 0, 1), Vector3(0, 1, 0)));
            const float ul = sqrtf(up.m_X * up.m_X + up.m_Y * up.m_Y + up.m_Z * up.m_Z); if (ul < 1e-5f) up = Vector3(0, 1, 0); else up = Vector3(up.m_X / ul, up.m_Y / ul, up.m_Z / ul);
            float rx = up.m_Y, ry = -up.m_X, rz = 0.0f;
            { Vector3 t(1, 0, 0); float d = t.m_X * up.m_X; rx = 1 - d * up.m_X; ry = -d * up.m_Y; rz = -d * up.m_Z; const float l = sqrtf(rx * rx + ry * ry + rz * rz); if (l < 1e-4f) { rx = 0; ry = 0; rz = 1; } else { rx /= l; ry /= l; rz /= l; } }
            const float fx = ry * up.m_Z - rz * up.m_Y, fy = rz * up.m_X - rx * up.m_Z, fz = rx * up.m_Y - ry * up.m_X;
            const float s = lc.heightScale;
            LeafObj o; o.cls = a.first;
            const float M[16] = { rx, ry, rz, 0,  up.m_X * s, up.m_Y * s, up.m_Z * s, 0,  fx, fy, fz, 0,
                                  pi.position.m_X + hp.m_X, pi.position.m_Y + hp.m_Y, pi.position.m_Z + hp.m_Z, 1 };
            memcpy(o.m, M, sizeof(M));
            float rr = 1.0f; for (const FolPatchClass::P& q : lc.parts) rr = fmaxf(rr, sqrtf(q.x * q.x + q.y * q.y * s * s + q.z * q.z) + q.size);
            o.r = rr;
            g_leafObj.push_back(o);
        }
    }
    for (const LeafClass& lc : g_leafClass)
        checkpointf("LEAF class %s: %u sprites, max %.0f m, texture %s%s", lc.name.c_str(), (unsigned)lc.parts.size(), lc.maxDist, lc.texName.c_str(), lc.vine ? " (VINE - not ported)" : "");
    checkpointf("LEAF: %u patch object(s) on hardpoints, %u class(es), %u vine attachment(s) skipped", (unsigned)g_leafObj.size(), (unsigned)g_leafClass.size(), skippedVine);
}

static const char* kFolVertCg = R"(
uniform float4x4 Uvp;
uniform float3 Ucam;
uniform float3 Usun;      // toward the sun
uniform float4 UsunC;
uniform float4 UambT;
uniform float4 UambB;
uniform float3 Ul2;       // toward Light2
uniform float4 Ul2C;
void main(float3 aPos, float3 aNrm, float2 aUV, float4 aR0, float4 aR1, float4 aR2, float4 aFade,
          float2 out vUV : TEXCOORD0, float out vDist : TEXCOORD1, float4 out vCol : COLOR0, float4 out gl_Position : POSITION)
{
    float3 w = float3(dot(aR0.xyz, aPos) + aR0.w, dot(aR1.xyz, aPos) + aR1.w, dot(aR2.xyz, aPos) + aR2.w);
    float3 n = normalize(float3(dot(aR0.xyz, aNrm), dot(aR1.xyz, aNrm), dot(aR2.xyz, aNrm)));
    // the PS2's static light set (openbf re-foliage 16 [O]): hemisphere Top/Bottom + Light1 + Light2, one-sided
    float3 c = lerp(UambB.rgb, UambT.rgb, n.y * 0.5f + 0.5f) + UsunC.rgb * max(0.0f, dot(n, Usun)) + Ul2C.rgb * max(0.0f, dot(n, Ul2));
    gl_Position = mul(float4(w, 1.0f), Uvp);
    vUV = aUV; vDist = length(w - Ucam);
    vCol = float4(saturate(c) * aFade.yzw, aFade.x);
}
)";
static const char* kFolSprVertCg = R"(
uniform float4x4 Uvp;
uniform float3 Ucam;
uniform float3 Uright;
void main(float3 aPos, float4 aCorner, float2 aUV, float4 aR0, float4 aR1, float4 aR2, float4 aFade,
          float2 out vUV : TEXCOORD0, float out vDist : TEXCOORD1, float4 out vCol : COLOR0, float4 out gl_Position : POSITION)
{
    float3 c = float3(dot(aR0.xyz, aPos) + aR0.w, dot(aR1.xyz, aPos) + aR1.w, dot(aR2.xyz, aPos) + aR2.w);
    float3 w = c + Uright * aCorner.x + float3(0.0f, aCorner.y, 0.0f);
    gl_Position = mul(float4(w, 1.0f), Uvp);
    vUV = aUV; vDist = length(w - Ucam);
    vCol = float4(aCorner.z * aFade.yzw, aCorner.w * aFade.x);
}
)";
static const char* kFolFragCg = R"(
uniform sampler2D Utex : TEXUNIT0;
uniform float4 Ufog;      // x near, y far, z on, w alpha cut
uniform float4 UfogC;
uniform float UalphaOut;  // PERF: 0 for a model (not emissive), 1 for a sprite (RGB-only mask ignores it)
float4 main(float2 vUV : TEXCOORD0, float vDist : TEXCOORD1, float4 vCol : COLOR0, float4 coords : WPOS) : COLOR
{
    float4 c = tex2D(Utex, vUV);
    if (Ufog.w > 0.4f)
    {   // a model: alpha-cut, then the fade as the world's screen-door dither (M486)
        if (c.a <= Ufog.w) discard;
        float dith = frac(52.9829189f * frac(dot(coords.xy, float2(0.06711056f, 0.00583715f))));
        if (dith >= vCol.a) discard;
        c = float4(c.rgb * vCol.rgb, UalphaOut);
    }
    else
    {
        c = c * vCol;
        if (c.a <= Ufog.w) discard;
    }
    if (Ufog.z > 0.5f) c.rgb = lerp(UfogC.rgb, c.rgb, saturate((Ufog.y - vDist) / max(Ufog.y - Ufog.x, 0.001f)));
    return c;
}
)";
struct FolGL { bool tried = false; GLuint prog = 0, sprProg = 0, instVbo = 0;
    GLint uVp = -1, uCam = -1, uSun = -1, uSunC = -1, uAmbT = -1, uAmbB = -1, uL2 = -1, uL2C = -1, uTex = -1, uFog = -1, uFogC = -1, uAlphaOut = -1;
    GLint sVp = -1, sCam = -1, sRight = -1, sTex = -1, sFog = -1, sFogC = -1; };
static FolGL g_folGL;
static std::vector<GLuint> g_folSprVbo; static std::vector<uint32_t> g_folSprVerts;
static void FolInitGL()
{
    FolGL& G = g_folGL; if (G.tried) return; G.tried = true;
    auto build = [](const char* vsrc, const char* what, bool spr) -> GLuint {
        GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        if (!CompileSkinShader(vs, vsrc, what) || !CompileSkinShader(fs, kFolFragCg, "foliage fragment")) return 0;
        GLuint p = glCreateProgram(); glAttachShader(p, vs); glAttachShader(p, fs);
        glBindAttribLocation(p, 0, "aPos"); glBindAttribLocation(p, 1, spr ? "aCorner" : "aNrm"); glBindAttribLocation(p, 2, "aUV");
        glBindAttribLocation(p, 3, "aR0"); glBindAttribLocation(p, 4, "aR1"); glBindAttribLocation(p, 5, "aR2");
        glBindAttribLocation(p, 6, "aFade");
        glLinkProgram(p); GLint ok = 0; glGetProgramiv(p, GL_LINK_STATUS, &ok);
        if (!ok) { glDeleteProgram(p); return 0; }
        return p; };
    G.prog = build(kFolVertCg, "foliage vertex", false);
    G.sprProg = build(kFolSprVertCg, "foliage sprite vertex", true);
    if (G.prog) { G.uVp = glGetUniformLocation(G.prog, "Uvp"); G.uCam = glGetUniformLocation(G.prog, "Ucam"); G.uSun = glGetUniformLocation(G.prog, "Usun");
        G.uSunC = glGetUniformLocation(G.prog, "UsunC"); G.uAmbT = glGetUniformLocation(G.prog, "UambT"); G.uAmbB = glGetUniformLocation(G.prog, "UambB");
        G.uL2 = glGetUniformLocation(G.prog, "Ul2"); G.uL2C = glGetUniformLocation(G.prog, "Ul2C"); G.uTex = glGetUniformLocation(G.prog, "Utex");
        G.uFog = glGetUniformLocation(G.prog, "Ufog"); G.uFogC = glGetUniformLocation(G.prog, "UfogC"); G.uAlphaOut = glGetUniformLocation(G.prog, "UalphaOut"); }
    if (G.sprProg) { G.sVp = glGetUniformLocation(G.sprProg, "Uvp"); G.sCam = glGetUniformLocation(G.sprProg, "Ucam"); G.sRight = glGetUniformLocation(G.sprProg, "Uright");
        G.sTex = glGetUniformLocation(G.sprProg, "Utex"); G.sFog = glGetUniformLocation(G.sprProg, "Ufog"); G.sFogC = glGetUniformLocation(G.sprProg, "UfogC"); }
    glGenBuffers(1, &G.instVbo);
    g_folSprVbo.assign(g_folPatch.size(), 0); g_folSprVerts.assign(g_folPatch.size(), 0);
    for (size_t pci = 0; pci < g_folPatch.size(); ++pci)
    {
        const FolPatchClass& pc = g_folPatch[pci];
        std::vector<float> v; v.reserve(pc.parts.size() * 6 * 9);
        for (const FolPatchClass::P& q : pc.parts)
        {
            const float hs = q.size * 0.5f;
            const float u0 = (q.part & 1) ? 0.5f : 0.0f, v0 = (q.part & 2) ? 0.5f : 0.0f;
            const float cx[4] = { -hs, hs, hs, -hs }, cy[4] = { -hs, -hs, hs, hs };
            const float cu[4] = { u0, u0 + 0.5f, u0 + 0.5f, u0 }, cv[4] = { v0 + 0.5f, v0 + 0.5f, v0, v0 };
            static const int tri[6] = { 0, 1, 2, 0, 2, 3 };
            for (int k : tri) { const float e[9] = { q.x, q.y, q.z, cx[k], cy[k], fminf(1.0f, q.grey), q.alpha, cu[k], cv[k] }; v.insert(v.end(), e, e + 9); }
        }
        if (v.empty()) continue;
        glGenBuffers(1, &g_folSprVbo[pci]); glBindBuffer(GL_ARRAY_BUFFER, g_folSprVbo[pci]);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), GL_STATIC_DRAW);
        g_folSprVerts[pci] = (uint32_t)(v.size() / 9);
    }
    for (LeafClass& lc : g_leafClass)
    {
        std::vector<float> v; v.reserve(lc.parts.size() * 6 * 9);
        for (const FolPatchClass::P& q : lc.parts)
        {
            const float hs = q.size * 0.5f;
            const float u0 = (q.part & 1) ? 0.5f : 0.0f, v0 = (q.part & 2) ? 0.5f : 0.0f;
            const float cx[4] = { -hs, hs, hs, -hs }, cy[4] = { -hs, -hs, hs, hs };
            const float cu[4] = { u0, u0 + 0.5f, u0 + 0.5f, u0 }, cv[4] = { v0 + 0.5f, v0 + 0.5f, v0, v0 };
            static const int tri[6] = { 0, 1, 2, 0, 2, 3 };
            for (int k : tri) { const float e[9] = { q.x, q.y, q.z, cx[k], cy[k], q.grey, q.alpha, cu[k], cv[k] }; v.insert(v.end(), e, e + 9); }
        }
        if (v.empty()) continue;
        glGenBuffers(1, &lc.vbo); glBindBuffer(GL_ARRAY_BUFFER, lc.vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(v.size() * sizeof(float)), v.data(), GL_STATIC_DRAW);
        lc.verts = (uint32_t)(v.size() / 9);
    }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    checkpointf("FOLIAGE GL: model program %s, sprite program %s, %u sprite template(s)", G.prog ? "READY" : "FAILED", G.sprProg ? "READY" : "FAILED", (unsigned)g_folPatch.size());
}
static bool g_folStream = true;
static float g_folLiveRadius = 0.0f;
static std::vector<uint32_t> g_folLive[5 * kFolRangeStride];
static Vector3 g_folLiveCentre(999999.0f, 0.0f, 999999.0f);
static bool g_folLiveBuilt = false;
static uint32_t g_folLiveCount = 0;
static void FolLiveRebuild(const Vector3& cam, float radius)
{
    g_folLiveCount = 0;
    const float r2 = radius * radius;
    for (int L = 0; L < 5; ++L)
        for (size_t mi = 0; mi < (size_t)kFolRangeStride; ++mi)
        {
            std::vector<uint32_t>& out = g_folLive[(size_t)L * kFolRangeStride + mi];
            out.clear();
            const FolRange& fr = g_folRanges[(size_t)L * kFolRangeStride + mi];
            for (uint32_t k = 0; k < fr.count; ++k)
            {
                const FolInst& fi = g_folInst[fr.first + k];
                const float dx = fi.m[12] - cam.m_X, dz = fi.m[14] - cam.m_Z;
                if (dx * dx + dz * dz > r2) continue;
                out.push_back(fr.first + k);
            }
            g_folLiveCount += (uint32_t)out.size();
        }
    g_folLiveCentre = cam;
    g_folLiveBuilt = true;
}
static int g_unitShadowMode = 0;
static std::string LightShadowLabel()
{
    return std::string(g_ps2Lighting ? "Baked" : "Port lit") + (g_unitShadowMode == 0 ? " + PS2 blob" : " + realtime map");
}
static uint32_t g_blobsDrawn = 0;
static bool g_blobPlayerGated = false;
static void DrawSoldierBlobShadows(const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels,
                                   const TerrainData& td, const Vector3& camPos, const float view[16], bool playerGrounded,
                                   const Vector3& playerGroundN)
{
    g_blobsDrawn = 0; g_blobPlayerGated = false;
    if (g_unitShadowMode != 0) return;
    static GLuint s_tex = 0;
    if (s_tex == 0) s_tex = LvlTex("player_shadow");
    if (s_tex == 0) return;
    const float* sunDir = g_sunLightDirOk ? g_sunLightDir : g_sunWorldDir;
    float S[3] = { -sunDir[0], -sunDir[1], -sunDir[2] };
    { const float n = sqrtf(S[0] * S[0] + S[1] * S[1] + S[2] * S[2]); if (n < 1e-4f) return; S[0] /= n; S[1] /= n; S[2] /= n; }
    const float D[3] = { -0.2f * S[0], 0.8f - 0.2f * S[1], -0.2f * S[2] };
    const float back[3] = { view[2], view[6], view[10] };
    const float fv = D[0] * back[0] + D[1] * back[1] + D[2] * back[2];
    const float sd = S[0] * D[0] + S[1] * D[1] + S[2] * D[2];
    const float Lv[3] = { S[0] * D[1], S[1] * D[1] - sd, S[2] * D[1] };
    const float lenL = sqrtf(Lv[0] * Lv[0] + Lv[1] * Lv[1] + Lv[2] * Lv[2]);
    if (lenL < 1e-5f || -sd <= 0.0f) return;
    const float dirL[3] = { Lv[0] / lenL, Lv[1] / lenL, Lv[2] / lenL };
    const float k = (2.0f * -sd < lenL) ? 2.0f : lenL / -sd;
    {
        static bool s_once = false;
        if (!s_once) { s_once = true; checkpointf("SHADOWS blob map: S (%.3f %.3f %.3f), D (%.3f %.3f %.3f), k %.3f (cap 2), dirL (%.3f %.3f %.3f)",
                                                  S[0], S[1], S[2], D[0], D[1], D[2], k, dirL[0], dirL[1], dirL[2]); }
    }
    if (fv <= 0.2f) return;
    const float fade = fv < 0.3f ? (fv - 0.2f) / 0.1f : 1.0f;
    float W[3] = { D[1] * S[2] - D[2] * S[1], D[2] * S[0] - D[0] * S[2], D[0] * S[1] - D[1] * S[0] };
    { const float n = sqrtf(W[0] * W[0] + W[1] * W[1] + W[2] * W[2]); if (n < 1e-5f) return; W[0] /= n; W[1] /= n; W[2] /= n; }
    static std::vector<int8_t> s_gnd; s_gnd.assign(placed.size(), -1);
    static std::vector<Vector3> s_gn; s_gn.assign(placed.size(), Vector3(0.0f, 1.0f, 0.0f));
    if (g_retailSoldierCollision)
        for (const AIUnitState& au : g_aiUnits)
            if (au.placedIndex < s_gnd.size())
            {
                s_gnd[au.placedIndex] = au.rscBody.grounded ? 1 : 0;
                s_gn[au.placedIndex] = Vector3(au.rscBody.groundN.x, au.rscBody.groundN.y, au.rscBody.groundN.z);
            }
    if (g_playerPlacedIdx < s_gnd.size()) { s_gnd[g_playerPlacedIdx] = playerGrounded ? 1 : 0; s_gn[g_playerPlacedIdx] = playerGroundN; }
    const float dS = D[0] * S[0] + D[2] * S[2];
    glUseProgram(0); glActiveTexture(GL_TEXTURE0);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    ApplyPass(PASS_FOG_CLOUD);
    glDisable(GL_CULL_FACE);
    glBindTexture(GL_TEXTURE_2D, s_tex);
    for (size_t i = 0; i < placed.size(); ++i)
    {
        const PlacedInstance& pi = placed[i];
        if (!(pi.isSoldier || i == g_playerPlacedIdx) || pi.team < 0 || pi.inVehicle || pi.riderVisible) continue;
        if (fabsf(pi.position.m_X - camPos.m_X) > 100.0f || fabsf(pi.position.m_Y - camPos.m_Y) > 100.0f || fabsf(pi.position.m_Z - camPos.m_Z) > 100.0f) continue;
        if (pi.modelIndex >= uniqueModels.size()) continue;
        const ModelData& md = uniqueModels[pi.modelIndex];
        const float v = md.headY;
        if (v <= 0.3f) continue;
        float a = (v < 1.3f ? v - 0.3f : 1.0f) * SoldierLumiTint(pi.position.m_X, pi.position.m_Z);
        float gy = 0.0f; uint32_t hint = 0; Vector3 gn;
        const float startY = pi.position.m_Y + 0.5f;
        if (!GetCombinedGroundHeightAt(td, uniqueModels, placed, pi.position.m_X, startY, pi.position.m_Z, hint, gy, gn, i)) continue;
        float P[3], h;
        const bool standing = s_gnd[i] >= 0 ? s_gnd[i] == 1 : pi.position.m_Y - gy <= 0.05f;
        const Vector3& N = (standing && s_gnd[i] >= 0) ? s_gn[i] : gn;
        if (N.m_X * S[0] + N.m_Z * S[2] <= dS)
        {
            if (i == g_playerPlacedIdx)
            {
                g_blobPlayerGated = true;
                static uint32_t s_gl = 0;
                if ((s_gl++ % 300) == 0)
                    checkpointf("SHADOWS blob (player): slope gate - no quad, N (%.3f %.3f %.3f) . S %.3f <= D . S %.3f (%s)",
                                N.m_X, N.m_Y, N.m_Z, N.m_X * S[0] + N.m_Z * S[2], dS, standing ? "standing" : "air");
            }
            continue;
        }
        if (standing) { P[0] = pi.position.m_X; P[1] = pi.position.m_Y; P[2] = pi.position.m_Z; h = 0.0f; }
        else
        {
            const float frac = (startY - gy) / 4.0f;
            if (frac < 0.0f || frac >= 1.0f) continue;
            a *= 1.0f - frac;
            P[0] = pi.position.m_X; P[1] = gy; P[2] = pi.position.m_Z; h = pi.position.m_Y - gy;
        }
        a *= fade;
        const float alpha = 0.5f * a;
        if (alpha <= 0.004f) continue;
        const float off = (h - 0.1f) * k;
        const float B[3] = { P[0] + dirL[0] * off + back[0] * 0.1f, P[1] + dirL[1] * off + back[1] * 0.1f, P[2] + dirL[2] * off + back[2] * 0.1f };
        const float len = k * v;
        const float hw = md.rootScale;
        const float n0[3] = { B[0] - W[0] * hw, B[1] - W[1] * hw, B[2] - W[2] * hw };
        const float n1[3] = { B[0] + W[0] * hw, B[1] + W[1] * hw, B[2] + W[2] * hw };
        ImmColor(0.0f, 0.0f, 0.0f, alpha);
        ImmBegin();
        ImmTex(0.8f, 1.0f); ImmVert(n0[0], n0[1], n0[2]);
        ImmTex(0.8f, 0.0f); ImmVert(n0[0] + dirL[0] * len, n0[1] + dirL[1] * len, n0[2] + dirL[2] * len);
        ImmTex(0.2f, 1.0f); ImmVert(n1[0], n1[1], n1[2]);
        ImmTex(0.2f, 0.0f); ImmVert(n1[0] + dirL[0] * len, n1[1] + dirL[1] * len, n1[2] + dirL[2] * len);
        ImmEnd();
        ++g_blobsDrawn;
        if (i == g_playerPlacedIdx)
        {
            static uint32_t s_bl = 0;
            auto th = [&](float x, float z) { float y = -999.0f; Vector3 n; uint32_t hh = 0; GetTerrainHeightAt(td, x, z, y, n, hh); return y; };
            if ((s_bl++ % 900) == 0)
                checkpointf("SHADOWS blob (player): %s, head %.3f m, h %.3f (origin - ground %.3f), quad %.3f wide x %.3f long, k %.3f, "
                            "alpha %.3f (GS %.3f), fv %.3f | S (%.3f %.3f %.3f) | pos (%.2f %.2f %.2f) | near (%.2f %.2f %.2f) (%.2f %.2f %.2f) "
                            "far (%.2f %.2f %.2f) (%.2f %.2f %.2f) | ground under corners %.2f %.2f %.2f %.2f",
                            standing ? "standing" : "air", v, h, pi.position.m_Y - gy, 2.0f * hw, len, k, a, alpha, fv, S[0], S[1], S[2],
                            pi.position.m_X, pi.position.m_Y, pi.position.m_Z, n0[0], n0[1], n0[2], n1[0], n1[1], n1[2],
                            n0[0] + dirL[0] * len, n0[1] + dirL[1] * len, n0[2] + dirL[2] * len,
                            n1[0] + dirL[0] * len, n1[1] + dirL[1] * len, n1[2] + dirL[2] * len,
                            th(n0[0], n0[2]), th(n1[0], n1[2]), th(n0[0] + dirL[0] * len, n0[2] + dirL[2] * len),
                            th(n1[0] + dirL[0] * len, n1[2] + dirL[2] * len));
        }
    }
    ApplyPass(PASS_WORLD_BASELINE);
}

static void DrawFoliage(const Vector3& camPos, const float view[16], const std::vector<ModelData>& uniqueModels)
{   g_folDrawnModels = 0; g_folDrawnSprites = 0;
    if (!g_foliageOn || (g_folInst.empty() && g_leafObj.empty())) return;
    FolInitGL();
    FolGL& G = g_folGL;
    if (G.prog == 0) return;
    float proj[16], vp[16]; glGetFloatv(GL_PROJECTION_MATRIX, proj); Mat4Multiply(proj, view, vp);
    const bool fogOn = g_fogEnd > g_fogStart + 1.0f && g_fogEnd < 5000.0f;
    const bool farOn = g_farScene.on && g_farSceneEnabled;
    const bool fogFlat = fogOn && !farOn && !g_skyScene.depthFade;
    float nearB = farOn ? g_farScene.b : 0.0f, nearC = farOn ? g_farScene.c : 0.0f;
    if (!farOn && g_skyScene.nearSceneN >= 3 && g_skyScene.nearScene[2] > 0.0f) { nearB = g_skyScene.nearScene[1]; nearC = g_skyScene.nearScene[2]; }
    const float liveR = (nearC > 0.0f ? nearC : 200.0f) + 20.0f;
    const bool stream = g_folStream && g_folLiveRadius <= 0.0f;
    if (stream)
    {
        const float mdx = camPos.m_X - g_folLiveCentre.m_X, mdz = camPos.m_Z - g_folLiveCentre.m_Z;
        if (!g_folLiveBuilt || mdx * mdx + mdz * mdz > 16.0f * 16.0f)
            FolLiveRebuild(camPos, liveR);
    }
    static std::vector<float> inst; inst.clear();
    struct Run { int layer, mesh; size_t first, n; };
    static std::vector<Run> runs; runs.clear();
    for (int L = 0; L < 5; ++L)
        for (size_t mi = 0; mi < g_folLayers[L].meshes.size(); ++mi)
        {
            const FolMesh& m = g_folLayers[L].meshes[mi];
            if (m.kind == 1 && m.model >= uniqueModels.size()) continue;
            if (m.kind == 2 && (m.patch < 0 || (size_t)m.patch >= g_folSprVerts.size() || g_folSprVerts[(size_t)m.patch] == 0)) continue;
            if (m.kind == 3) continue;
            if (mi >= (size_t)kFolRangeStride) continue;
            const FolRange& fr = g_folRanges[(size_t)L * kFolRangeStride + mi];
            if (fr.count == 0) continue;
            const std::vector<uint32_t>& lv = g_folLive[(size_t)L * kFolRangeStride + mi];
            const bool useLive = stream && !lv.empty();
            if (stream && lv.empty()) continue;
            const uint32_t nIter = useLive ? (uint32_t)lv.size() : fr.count;
            Run r{ L, (int)mi, inst.size() / 16, 0 };
            for (uint32_t fiK = 0; fiK < nIter; ++fiK)
            {
                const FolInst& fi = g_folInst[useLive ? lv[fiK] : (fr.first + fiK)];
                const float dx = fi.m[12] - camPos.m_X, dy = fi.m[13] - camPos.m_Y, dz = fi.m[14] - camPos.m_Z;
                const float vz = -(view[2] * fi.m[12] + view[6] * fi.m[13] + view[10] * fi.m[14] + view[14]);
                if (vz < -fi.r) continue;
                const float vx = view[0] * fi.m[12] + view[4] * fi.m[13] + view[8] * fi.m[14] + view[12];
                if (fabsf(vx) > vz * 1.6f + fi.r) continue;
                float fade = 1.0f;
                const float d2 = dx * dx + dy * dy + dz * dz;
                if (g_foliageMaxDist > 0.0f)
                {
                    const float cap = g_foliageMaxDist + fi.r;
                    if (d2 > cap * cap) continue;
                }
                if (nearC > 0.0f)
                {
                    const float lim = nearC + fi.r;
                    if (d2 > lim * lim) continue;
                    const float dist3 = sqrtf(d2);
                    fade *= fminf(1.0f, fmaxf(0.0f, (nearC - dist3) / fmaxf(nearC - nearB, 1.0f)));
                    if (fade <= 0.0f) continue;
                }
                if (m.kind == 1)
                {
                    const float vis = m.dist * 1.45f + fi.r; if (d2 >= vis * vis) continue;
                    const float hd2 = dx * dx + dz * dz;
                    if (hd2 > m.dist * m.dist)
                    {
                        const float hd = sqrtf(hd2);
                        fade *= fmaxf(0.0f, (m.dist * 1.45f - hd) / (m.dist * 0.45f));
                    }
                    if (fade <= 0.0f) continue;
                }
                else { if (vz - fi.r > m.dist) continue; fade *= fminf(1.0f, fmaxf(0.0f, 1.0f - (vz - (m.dist - 20.0f)) / 20.0f)); if (fade <= 0.0f) continue; }
                const float e[16] = { fi.m[0], fi.m[4], fi.m[8], fi.m[12],  fi.m[1], fi.m[5], fi.m[9], fi.m[13],  fi.m[2], fi.m[6], fi.m[10], fi.m[14], fade, fi.tint[0], fi.tint[1], fi.tint[2] };
                inst.insert(inst.end(), e, e + 16); ++r.n;
            }
            if (r.n) runs.push_back(r);
        }
    for (size_t lci = 0; lci < g_leafClass.size(); ++lci)
    {
        const LeafClass& lc = g_leafClass[lci];
        if (lc.verts == 0) continue;
        Run r{ -1, (int)lci, inst.size() / 16, 0 };
        for (const LeafObj& o : g_leafObj)
        {
            if (o.cls != (int)lci) continue;
            const float dx = o.m[12] - camPos.m_X, dy = o.m[13] - camPos.m_Y, dz = o.m[14] - camPos.m_Z;
            const float d = sqrtf(dx * dx + dy * dy + dz * dz);
            const float vz = -(view[2] * o.m[12] + view[6] * o.m[13] + view[10] * o.m[14] + view[14]);
            if (vz < -o.r) continue;
            const float vx = view[0] * o.m[12] + view[4] * o.m[13] + view[8] * o.m[14] + view[12];
            if (fabsf(vx) > vz * 1.6f + o.r) continue;
            if (d - o.r > lc.maxDist) continue;
            float fade = fminf(1.0f, fmaxf(0.0f, (lc.maxDist - d) / (0.4f * lc.maxDist)));
            if (nearC > 0.0f) { if (d - o.r > nearC) continue; fade *= fminf(1.0f, fmaxf(0.0f, (nearC - d) / fmaxf(nearC - nearB, 1.0f))); }
            fade *= fminf(1.0f, fmaxf(0.0f, d / 6.0f));
            if (fade <= 0.0f) continue;
            const float e[16] = { o.m[0], o.m[4], o.m[8], o.m[12],  o.m[1], o.m[5], o.m[9], o.m[13],  o.m[2], o.m[6], o.m[10], o.m[14], fade, 1.0f, 1.0f, 1.0f };
            inst.insert(inst.end(), e, e + 16); ++r.n;
        }
        if (r.n) runs.push_back(r);
    }
    if (inst.empty()) return;
    glBindBuffer(GL_ARRAY_BUFFER, G.instVbo);
    glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(inst.size() * sizeof(float)), inst.data(), GL_STREAM_DRAW);
    auto instAttribs = [&](size_t first, bool fadeToo) {
        glBindBuffer(GL_ARRAY_BUFFER, G.instVbo);
        for (int a = 0; a < 3; ++a) { glEnableVertexAttribArray(3 + a); glVertexAttribPointer(3 + a, 4, GL_FLOAT, GL_FALSE, 64, (const void*)(first * 64 + a * 16)); glVertexAttribDivisor(3 + a, 1); }
        if (fadeToo) { glEnableVertexAttribArray(6); glVertexAttribPointer(6, 4, GL_FLOAT, GL_FALSE, 64, (const void*)(first * 64 + 48)); glVertexAttribDivisor(6, 1); } };
    const float sun[4] = { g_sunColor[0], g_sunColor[1], g_sunColor[2], 1.0f };
    const float ambT[4] = { g_ambTop[0], g_ambTop[1], g_ambTop[2], 1.0f }, ambB[4] = { g_ambBottom[0], g_ambBottom[1], g_ambBottom[2], 1.0f };
    const float l2c[4] = { g_light2Color[0], g_light2Color[1], g_light2Color[2], 1.0f };
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE0);
    glUseProgram(G.prog);
    glUniformMatrix4fv(G.uVp, 1, GL_FALSE, vp); glUniform3f(G.uCam, camPos.m_X, camPos.m_Y, camPos.m_Z);
    glUniform3f(G.uSun, g_sunWorldDir[0], g_sunWorldDir[1], g_sunWorldDir[2]); glUniform4fv(G.uSunC, 1, sun); glUniform4fv(G.uAmbT, 1, ambT); glUniform4fv(G.uAmbB, 1, ambB);
    glUniform3f(G.uL2, g_light2WorldDir[0], g_light2WorldDir[1], g_light2WorldDir[2]); glUniform4fv(G.uL2C, 1, l2c);
    glUniform1i(G.uTex, 0); glUniform4f(G.uFog, g_fogStart, g_fogEnd, fogFlat ? 1.0f : 0.0f, 0.5f); glUniform4fv(G.uFogC, 1, g_fogColor);
    const bool folAlphaOpen = g_worldAlphaMask && g_opaqueAlphaWrite;
    if (folAlphaOpen) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE);
    if (G.uAlphaOut >= 0) glUniform1f(G.uAlphaOut, 0.0f);
    glEnableVertexAttribArray(0); glEnableVertexAttribArray(1); glEnableVertexAttribArray(2);
    for (const Run& r : runs)
    {
        if (r.layer < 0) continue;
        const FolMesh& m = g_folLayers[r.layer].meshes[(size_t)r.mesh];
        if (m.kind != 1) continue;
        instAttribs(r.first, true);
        for (const SegmentData& sd : uniqueModels[m.model].segments)
        {
            if (sd.interleavedVbo == 0 || sd.indexVbo == 0) continue;
            glBindTexture(GL_TEXTURE_2D, sd.texId);
            glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 32, (const void*)0);
            glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 32, (const void*)12);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 32, (const void*)24);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
            glDrawElementsInstanced(sd.glMode, (GLsizei)sd.iCount, GL_UNSIGNED_SHORT, (const void*)0, (GLsizei)r.n);
        }
        g_folDrawnModels += (uint32_t)r.n;
    }
    if (folAlphaOpen) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
    if (G.sprProg)
    {
        float rx = view[0], rz = view[8]; { const float l = sqrtf(rx * rx + rz * rz); if (l > 1e-5f) { rx /= l; rz /= l; } }
        glUseProgram(G.sprProg);
        glUniformMatrix4fv(G.sVp, 1, GL_FALSE, vp); glUniform3f(G.sCam, camPos.m_X, camPos.m_Y, camPos.m_Z); glUniform3f(G.sRight, rx, 0.0f, rz);
        glUniform1i(G.sTex, 0); glUniform4f(G.sFog, g_fogStart, g_fogEnd, fogFlat ? 1.0f : 0.0f, 0.02f); glUniform4fv(G.sFogC, 1, g_fogColor);
        glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE);
        for (const Run& r : runs)
        {
            if (r.layer < 0)
            {
                LeafClass& lc = g_leafClass[(size_t)r.mesh];
                if (lc.tex == 0 && !lc.texName.empty()) lc.tex = LvlTex(lc.texName.c_str());
                if (lc.tex == 0) continue;
                glBindTexture(GL_TEXTURE_2D, lc.tex);
                glBindBuffer(GL_ARRAY_BUFFER, lc.vbo);
                glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, (const void*)0);
                glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 36, (const void*)12);
                glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 36, (const void*)28);
                instAttribs(r.first, true);
                glDrawArraysInstanced(GL_TRIANGLES, 0, (GLsizei)lc.verts, (GLsizei)r.n);
                g_folDrawnSprites += (uint32_t)(r.n * lc.parts.size());
                continue;
            }
            const FolMesh& m = g_folLayers[r.layer].meshes[(size_t)r.mesh];
            if (m.kind != 2) continue;
            FolPatchClass& pc = g_folPatch[(size_t)m.patch];
            if (pc.tex == 0 && !pc.texName.empty()) pc.tex = LvlTex(pc.texName.c_str());
            if (pc.tex == 0) continue;
            glBindTexture(GL_TEXTURE_2D, pc.tex);
            glBindBuffer(GL_ARRAY_BUFFER, g_folSprVbo[(size_t)m.patch]);
            glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 36, (const void*)0);
            glVertexAttribPointer(1, 4, GL_FLOAT, GL_FALSE, 36, (const void*)12);
            glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 36, (const void*)28);
            instAttribs(r.first, true);
            glDrawArraysInstanced(GL_TRIANGLES, 0, (GLsizei)g_folSprVerts[(size_t)m.patch], (GLsizei)r.n);
            g_folDrawnSprites += (uint32_t)(r.n * pc.parts.size());
        }
        glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    }
    for (int a = 3; a <= 6; ++a) { glVertexAttribDivisor(a, 0); glDisableVertexAttribArray(a); }
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindTexture(GL_TEXTURE_2D, 0); glUseProgram(0);
    ApplyPass(PASS_WORLD_BASELINE);
    { static uint32_t s_f = 0; if ((s_f++ % 600) == 0) checkpointf("FOLIAGE drawn this frame: %u model instance(s) in %u run(s), %u sprite(s)", g_folDrawnModels, (unsigned)runs.size(), g_folDrawnSprites); }
}

static void DrawRenderQueue(const float view[16], float animClockSec, uint32_t& drawCallCounter)
{
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    std::stable_sort(g_renderQueue.begin(), g_renderQueue.end(),
              [](const RenderQueueItem& a, const RenderQueueItem& b) { return a.key > b.key; });
    float proj[16]; glGetFloatv(GL_PROJECTION_MATRIX, proj);
    DynLightsToEye(view);
    LvlLightsToEye(view);

    struct Cap { GLenum cap; int on; };
    Cap cull{ GL_CULL_FACE, -1 }, blend{ GL_BLEND, -1 }, alpha{ GL_ALPHA_TEST, -1 }, light{ GL_LIGHTING, -1 }, tex2d{ GL_TEXTURE_2D, -1 };
    auto setCap = [](Cap& c, bool on) { if (c.on != (int)on) { if (on) glEnable(c.cap); else glDisable(c.cap); c.on = on ? 1 : 0; } };
    int depthMask = -1;
    auto setDepthMask = [&](bool on) { if (depthMask != (int)on) { glDepthMask(on ? GL_TRUE : GL_FALSE); depthMask = on ? 1 : 0; } };
    struct Arr { GLenum arr; int on; };
    Arr vArr{ GL_VERTEX_ARRAY, -1 }, nArr{ GL_NORMAL_ARRAY, -1 }, tArr{ GL_TEXTURE_COORD_ARRAY, -1 }, cArr{ GL_COLOR_ARRAY, -1 };
    auto setArr = [](Arr& a, bool on) { if (a.on != (int)on) { if (on) glEnableClientState(a.arr); else glDisableClientState(a.arr); a.on = on ? 1 : 0; } };
    GLuint boundTex = 0xFFFFFFFFu;
    float curCol[4] = { -1.0f, -1.0f, -1.0f, -1.0f };

    ApplyPass(PASS_INSTANCES);
    const bool fogOn = g_fogEnd > g_fogStart + 1.0f && g_fogEnd < 5000.0f;
    {
        const float* d = g_sunWorldDir;
        float ex = view[0] * d[0] + view[4] * d[1] + view[8] * d[2];
        float ey = view[1] * d[0] + view[5] * d[1] + view[9] * d[2];
        float ez = view[2] * d[0] + view[6] * d[1] + view[10] * d[2];
        float el = sqrtf(ex * ex + ey * ey + ez * ez); if (el < 1e-6f) el = 1.0f;
        g_sunEyeDir[0] = ex / el; g_sunEyeDir[1] = ey / el; g_sunEyeDir[2] = ez / el;
        g_viewUpEye[0] = view[4]; g_viewUpEye[1] = view[5]; g_viewUpEye[2] = view[6];
        { const float* d2 = g_light2WorldDir;
          float x2 = view[0] * d2[0] + view[4] * d2[1] + view[8] * d2[2], y2 = view[1] * d2[0] + view[5] * d2[1] + view[9] * d2[2], z2 = view[2] * d2[0] + view[6] * d2[1] + view[10] * d2[2];
          float l2 = sqrtf(x2 * x2 + y2 * y2 + z2 * z2); if (l2 < 1e-6f) l2 = 1.0f;
          g_light2EyeDir[0] = x2 / l2; g_light2EyeDir[1] = y2 / l2; g_light2EyeDir[2] = z2 / l2; }
        const GLfloat pos[4] = { d[0], d[1], d[2], 0.0f };
        const GLfloat dif[4] = { g_sunColor[0] * StaticSunK(), g_sunColor[1] * StaticSunK(), g_sunColor[2] * StaticSunK(), 1.0f };
        const GLfloat amb[4] = { 0.5f * (g_ambTop[0] + g_ambBottom[0]), 0.5f * (g_ambTop[1] + g_ambBottom[1]), 0.5f * (g_ambTop[2] + g_ambBottom[2]), 1.0f };
        const GLfloat none[4] = { 0.0f, 0.0f, 0.0f, 1.0f };
        glLightfv(GL_LIGHT0, GL_POSITION, pos);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, dif);
        glLightfv(GL_LIGHT0, GL_AMBIENT, amb);
        glLightModelfv(GL_LIGHT_MODEL_AMBIENT, none);
    }
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glAlphaFunc(GL_GREATER, 0.5f);
    enum { PROG_FFP = 0, PROG_WORLD = 1, PROG_SKIN = 2, PROG_WORLD_OPAQUE = 3, PROG_WORLD_SIMPLE = 4,
           PROG_WORLD_NOSHADOW = 5, PROG_WORLD_NOTEX = 6, PROG_WORLD_GATESHADOW = 7,
           PROG_SKIN_OPAQUE = 8 };
    auto isSkin = [](int p) { return p == PROG_SKIN || p == PROG_SKIN_OPAQUE; };
    auto isWorld = [&](int p) { return p >= PROG_WORLD && !isSkin(p); };
    auto worldVar = [](int p) { return p == PROG_WORLD ? 0 : p == PROG_WORLD_OPAQUE ? 1 : p == PROG_WORLD_NOSHADOW ? 2 : p == PROG_WORLD_NOTEX ? 3 : p == PROG_WORLD_SIMPLE ? 4 : 5; };
    auto progForVar = [](int v) { return v == 0 ? PROG_WORLD : v == 1 ? PROG_WORLD_OPAQUE : v == 2 ? PROG_WORLD_NOSHADOW : v == 3 ? PROG_WORLD_NOTEX : v == 4 ? PROG_WORLD_SIMPLE : PROG_WORLD_GATESHADOW; };
    int prog = PROG_FFP;
    auto switchTo = [&](int target)
    {
        if (prog == target) return;
        if (isSkin(prog)) EndSkinnedBatch();
        if (isWorld(prog))
        {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0); glBindBuffer(GL_ARRAY_BUFFER, 0);
            glDisableVertexAttribArray(0); glDisableVertexAttribArray(1); glDisableVertexAttribArray(2); glDisableVertexAttribArray(3);
            glUseProgram(0);
        }
        if (isSkin(target)) BeginSkinnedBatch(proj, fogOn, target == PROG_SKIN_OPAQUE);
        if (isWorld(target)) BeginWorldBatch(proj, fogOn, worldVar(target));
        if (target == PROG_FFP)
        {
            vArr.on = nArr.on = tArr.on = cArr.on = -1;
            light.on = tex2d.on = alpha.on = -1;
            curCol[0] = curCol[1] = curCol[2] = curCol[3] = -1.0f;
        }
        prog = target;
    };
    g_drawStatUs[2] += sceKernelGetProcessTimeWide() - t0;

    const size_t rqN = g_renderQueue.size();
    static std::vector<uint8_t> rqFlags;
    rqFlags.assign(rqN, 0);
    for (size_t i = 0; i < rqN; ++i)
    {
        const RenderQueueItem& it = g_renderQueue[i];
        if (g_dbgSkip & (it.skinned ? 64 : 32)) { rqFlags[i] |= 1; continue; }
        if (!it.skinned && it.sd->hardedged && (g_dbgSkip & 524288)) { rqFlags[i] |= 1; continue; }
        if (!it.skinned && g_gpuabOn)
        {
            const float ez = -(view[2] * it.model[12] + view[6] * it.model[13] + view[10] * it.model[14] + view[14]);
            const bool big = it.md->boundRadius >= 50.0f, far = ez > 120.0f, nearI = ez < 40.0f;
            g_gpuGroupN[0] += big; g_gpuGroupN[1] += far; g_gpuGroupN[2] += nearI; ++g_gpuGroupN[3];
            if (((g_dbgSkip & 512) && big) || ((g_dbgSkip & 1024) && far) || ((g_dbgSkip & 4096) && nearI)) { rqFlags[i] |= 1; continue; }
        }
        if (IsOpaqueEligible(it)) rqFlags[i] |= 2;
        else if (IsOpaqueSkinnedEligible(it)) rqFlags[i] |= 8;
    }
    static std::vector<uint32_t> s_opaqueOrder;
    s_opaqueOrder.clear();
    for (size_t qi = 0; qi < rqN; ++qi)
        if (!(rqFlags[qi] & 1) && (rqFlags[qi] & 2)) s_opaqueOrder.push_back((uint32_t)qi);
    if (g_texSortOpaque)
        std::stable_sort(s_opaqueOrder.begin(), s_opaqueOrder.end(), [](uint32_t a, uint32_t b)
        {
            const SegmentData* sa = g_renderQueue[a].sd;
            const SegmentData* sb = g_renderQueue[b].sd;
            if (sa->texId != sb->texId) return sa->texId < sb->texId;
            if (sa->interleavedVbo != sb->interleavedVbo) return sa->interleavedVbo < sb->interleavedVbo;
            return g_renderQueue[a].key > g_renderQueue[b].key;
        });
    for (int pass = 0; pass < 3; ++pass)
    {
    if (g_worldAlphaMask && g_opaqueAlphaWrite) glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, pass == 0 ? GL_TRUE : GL_FALSE);
    const size_t passN = (pass == 0) ? s_opaqueOrder.size() : rqN;
    for (size_t oi = 0; oi < passN; ++oi)
    {
        const size_t qi = (pass == 0) ? (size_t)s_opaqueOrder[oi] : oi;
        const int stage = (pass == 0) ? 1 : (rqFlags[qi] & 1) ? -1 : (rqFlags[qi] & 2) ? 1 : (rqFlags[qi] & 8) ? 2 : 0;
        if (stage < 0) continue;
        if (pass == 1 && stage != 2) continue;
        if (pass == 2 && stage != 0) continue;
        const RenderQueueItem& it = g_renderQueue[qi];
        const uint64_t d0 = sceKernelGetProcessTimeWide();
        const ModelData& md = *it.md;
        const SegmentData& sd = *it.sd;
        {
            static int s_drawLog = -1;
            if (s_drawLog < 0)
            {
                s_drawLog = 0;
                char b[256] = {};
                if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "drawlog")) s_drawLog = 1; }
            }
            if (s_drawLog && !it.skinned)
            {
                static std::map<std::string, int> s_seen;
                char key[160];
                snprintf(key, sizeof(key), "%s|%d|%.1f|%.1f|%.1f", md.debugName.c_str(), (int)(&sd - md.segments.data()),
                         it.model[12], it.model[13], it.model[14]);
                if (s_seen.emplace(std::string(key), 1).second)
                    checkpointf("DRAWLOG \"%s\" seg %d pos (%.1f %.1f %.1f) r %.1f tex \"%s\" transparent %d hardedged %d glow %d",
                                md.debugName.c_str(), (int)(&sd - md.segments.data()), it.model[12], it.model[13], it.model[14],
                                md.boundRadius, sd.texName.c_str(), (int)sd.transparent, (int)sd.hardedged, (int)sd.glow);
            }
        }
        const bool folBlend = g_folBlend && sd.hardedged && !sd.transparent;
        setCap(cull, !sd.doubleSided);
        setCap(blend, sd.transparent || folBlend);
        if (folBlend) glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        setDepthMask((!sd.transparent || (g_cullDbg & 8)) && !folBlend);
        if (sd.texId != 0 && boundTex != sd.texId) { glBindTexture(GL_TEXTURE_2D, sd.texId); boundTex = sd.texId; }
        if ((g_arcGlowDbg || (g_playerGunDbg && it.tag == 3)) && it.tag != 0)
        {
            static std::map<std::string, int> s_arcN;
            int& n = s_arcN[md.debugName];
            if (n < 3 || (g_kasFreeze && n < 30))
            {
                ++n;
                const float ez = -(view[2] * it.model[12] + view[6] * it.model[13] + view[10] * it.model[14] + view[14]);
                GLint dfunc = 0; glGetIntegerv(GL_DEPTH_FUNC, &dfunc);
                GLint bsrc = 0, bdst = 0; glGetIntegerv(GL_BLEND_SRC, &bsrc); glGetIntegerv(GL_BLEND_DST, &bdst);
                const long segIdx = (long)(&sd - md.segments.data());
                float e[4], cl[4];
                for (int r = 0; r < 4; ++r)
                    e[r] = view[r] * it.model[12] + view[4 + r] * it.model[13] + view[8 + r] * it.model[14] + view[12 + r];
                for (int r = 0; r < 4; ++r)
                    cl[r] = proj[r] * e[0] + proj[4 + r] * e[1] + proj[8 + r] * e[2] + proj[12 + r] * e[3];
                const float sx = (cl[3] != 0.0f) ? ((cl[0] / cl[3]) * 0.5f + 0.5f) * (float)SCREEN_W : -1.0f;
                const float sy = (cl[3] != 0.0f) ? (0.5f - (cl[1] / cl[3]) * 0.5f) * (float)SCREEN_H : -1.0f;
                checkpointf("%s draw %s \"%s\" seg %ld: pass %d stage %d key %u eyeZ %.2f screen (%.0f,%.0f) | transparent %d hardedged %d glow %d skinned %d | GL depthTest %d depthMask %d depthFunc 0x%04x blend %d 0x%04x/0x%04x | frozen %d",
                            it.tag == 3 ? "PLAYERGUN" : "ARCGLOW", it.tag == 1 ? "HULL" : it.tag == 2 ? "SHIELD" : "WEAPON", md.debugName.c_str(), segIdx,
                            pass, stage, (unsigned)it.key, ez, sx, sy,
                            (int)sd.transparent, (int)sd.hardedged, (int)sd.glow, (int)it.skinned,
                            (int)glIsEnabled(GL_DEPTH_TEST), (depthMask == 1 ? 1 : 0), (unsigned)dfunc,
                            blend.on, (unsigned)bsrc, (unsigned)bdst, (int)g_kasFreeze);
            }
        }

        const float fadeU[2] = { it.fade[0], 1.0f - it.fade[1] };
        if (it.skinned)
        {
            const bool skOpq = stage == 2;
            switchTo(skOpq ? PROG_SKIN_OPAQUE : PROG_SKIN);
            glUniform2fv(g_sklocCur->fade, 1, fadeU);
            float mv[16]; Mat4Multiply(view, it.model, mv);
            SetShadowReceiverModel(g_sklocCur->shadowMvp, it.model);
            DrawSkinnedSegmentBatched(md, sd, mv, it.col, animClockSec);
            g_drawStatUs[1] += sceKernelGetProcessTimeWide() - d0; ++g_drawStatN[1];
            if (skOpq) ++g_skinOpaqueDraws;
            ++drawCallCounter;
            continue;
        }
        if (g_worldProgOk && sd.interleavedVbo != 0)
        {
            int wv = (g_fragab >= 0) ? g_fragab : ((g_dbgSkip & 32768) ? 4 : (stage == 1 ? 1 : ((folBlend && g_worldOpaqueOk) ? 1 : 0)));
            if ((wv == 2 && !g_worldNoShadowOk) || (wv == 3 && !g_worldNoTexOk) || (wv == 4 && !g_worldSimpleOk) || (wv == 5 && !g_worldGateShadowOk)) wv = 0;
            switchTo(progForVar(wv));
            if (folBlend && g_wlocOpaque.alphaOut >= 0) glUniform1f(g_wlocOpaque.alphaOut, 1.0f);
            glUniform2fv(g_wlocCur->fade, 1, fadeU);
            float mv[16]; Mat4Multiply(view, it.model, mv);
            SetShadowReceiverModel(g_wlocCur->shadowMvp, it.model);
            DrawWorldSegment(sd, mv, it.col, animClockSec);
            if (wv == 1) ++g_opaqueDraws; else if (sd.hardedged) ++g_alphaCutDraws; else if (wv == 0 && (fadeU[0] > 0.0f || fadeU[1] > 0.0f)) ++g_fadeDraws;
            g_drawStatUs[0] += sceKernelGetProcessTimeWide() - d0; ++g_drawStatN[0];
            ++drawCallCounter;
            continue;
        }
        switchTo(PROG_FFP);
        setCap(tex2d, sd.texId != 0);
        setCap(alpha, sd.hardedged);
        const bool prelit = (sd.bakedColorVbo != 0 && sd.interleavedVbo != 0);
        setCap(light, !sd.glow && !prelit);
        if (curCol[0] != it.col[0] || curCol[1] != it.col[1] || curCol[2] != it.col[2] || curCol[3] != it.col[3])
        {
            glColor4f(it.col[0], it.col[1], it.col[2], it.col[3]);
            curCol[0] = it.col[0]; curCol[1] = it.col[1]; curCol[2] = it.col[2]; curCol[3] = it.col[3];
            nArr.on = -1;
        }
        const bool usingVbo = (sd.interleavedVbo != 0);
        setArr(vArr, true);
        setArr(nArr, sd.normals != nullptr);
        setArr(tArr, sd.uvs != nullptr);
        setArr(cArr, prelit);
        if (prelit)
        {
            glBindBuffer(GL_ARRAY_BUFFER, sd.bakedColorVbo);
            glColorPointer(4, GL_UNSIGNED_BYTE, 0, (const void*)0);
        }
        if (usingVbo)
        {
            glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
            glVertexPointer(3, GL_FLOAT, 32, (const void*)0);
            if (sd.normals != nullptr) glNormalPointer(GL_FLOAT, 32, (const void*)12);
            if (sd.uvs != nullptr) glTexCoordPointer(2, GL_FLOAT, 32, (const void*)24);
        }
        else
        {
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glVertexPointer(3, GL_FLOAT, 0, sd.verts);
            if (sd.normals != nullptr) glNormalPointer(GL_FLOAT, 0, sd.normals);
            if (sd.uvs != nullptr) glTexCoordPointer(2, GL_FLOAT, 0, sd.uvs);
        }
        glPushMatrix();
        glMultMatrixf(it.model);
        const bool texShift = sd.scrolling || sd.uvOffU != 0.0f || sd.uvOffV != 0.0f;
        if (texShift)
        {
            glMatrixMode(GL_TEXTURE);
            glPushMatrix();
            glTranslatef((sd.scrolling ? sd.scrollU * animClockSec : 0.0f) + sd.uvOffU,
                         (sd.scrolling ? sd.scrollV * animClockSec : 0.0f) + sd.uvOffV, 0.0f);
            glMatrixMode(GL_MODELVIEW);
        }
        if (usingVbo)
        {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
            glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
        }
        else
        {
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
            glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, sd.indices);
        }
        if (texShift)
        {
            glMatrixMode(GL_TEXTURE);
            glPopMatrix();
            glMatrixMode(GL_MODELVIEW);
        }
        glPopMatrix();
        g_drawStatUs[0] += sceKernelGetProcessTimeWide() - d0; ++g_drawStatN[0];
        ++drawCallCounter;
    }
    }
    if (g_worldProgOk && g_skinProg != 0)
    {
        static const float kKeepAll[2] = { 0.0f, 0.0f };
        switchTo(PROG_WORLD); glUniform2fv(g_wlocCur->fade, 1, kKeepAll);
        switchTo(PROG_SKIN);  glUniform2fv(g_sklocCur->fade, 1, kKeepAll);
    }
    switchTo(PROG_FFP);
    if (cArr.on == 1) glDisableClientState(GL_COLOR_ARRAY);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    ApplyPass(PASS_INSTANCES);
    ++g_drawStatN[2];
}

struct FrustumPlane { float a, b, c, d; };

static void ExtractFrustumPlanes(const float m[16], FrustumPlane out[6])
{
    out[0] = { m[3] + m[0], m[7] + m[4], m[11] + m[8],  m[15] + m[12] };
    out[1] = { m[3] - m[0], m[7] - m[4], m[11] - m[8],  m[15] - m[12] };
    out[2] = { m[3] + m[1], m[7] + m[5], m[11] + m[9],  m[15] + m[13] };
    out[3] = { m[3] - m[1], m[7] - m[5], m[11] - m[9],  m[15] - m[13] };
    out[4] = { m[3] + m[2], m[7] + m[6], m[11] + m[10], m[15] + m[14] };
    out[5] = { m[3] - m[2], m[7] - m[6], m[11] - m[10], m[15] - m[14] };

    for (int i = 0; i < 6; ++i)
    {
        float len = sqrtf(out[i].a * out[i].a + out[i].b * out[i].b + out[i].c * out[i].c);
        if (len > 0.00001f)
        {
            out[i].a /= len; out[i].b /= len; out[i].c /= len; out[i].d /= len;
        }
    }
}

static bool SphereInFrustum(const FrustumPlane fr[6], const Vector3& center, float radius)
{
    for (int i = 0; i < 6; ++i)
    {
        float dist = fr[i].a * center.m_X + fr[i].b * center.m_Y + fr[i].c * center.m_Z + fr[i].d;
        if (dist < -radius) return false;
    }
    return true;
}

static const char* kSheetVertCg = R"(
uniform float4x4 Umvp;
uniform float4 Udetail;   // x the detail texgen scale per metre
uniform float3 Ucam;
void main(float3 aPos, float2 aUV, float2 out vUV : TEXCOORD0, float2 out vDet : TEXCOORD1, float out vDist : TEXCOORD2,
          float4 out gl_Position : POSITION)
{
    gl_Position = mul(float4(aPos, 1.0f), Umvp);
    vUV = (Udetail.z > 0.5f) ? float2(aUV.x, -aUV.y - 1.0f - 2.0f * Udetail.w) : aUV; // "farbits" 512: the painting mirrored in z (A/B)
    vDet = aPos.xz * Udetail.x;
    vDist = length(aPos - Ucam);
}
)";
static const char* kSheetFragCg = R"(
uniform sampler2D Utex : TEXUNIT0;
uniform sampler2D Udet : TEXUNIT1;
uniform float4 Udetail;   // y 1 = the detail stage is on
uniform float4 Ufog;      // x near, y far, z on
uniform float4 UfogC;
float4 main(float2 vUV : TEXCOORD0, float2 vDet : TEXCOORD1, float vDist : TEXCOORD2) : COLOR
{
    float4 c = tex2D(Utex, vUV);
    if (c.a <= 0.0627f) discard;  // AREF 0x10
    if (Udetail.y > 0.5f) c.rgb = saturate(c.rgb * tex2D(Udet, vDet).rgb * 2.0f);
    if (Ufog.z > 0.5f) c.rgb = lerp(UfogC.rgb, c.rgb, saturate((Ufog.y - vDist) / max(Ufog.y - Ufog.x, 0.001f)));
    return float4(c.rgb, 1.0f);
}
)";
static void DrawLowResSheetFar(const FrustumPlane fr[6], const Vector3& camPos)
{
    LowResSheet& L = g_lowRes;
    if (!L.loaded) return;
    if (L.vbo == 0)
    {
        glGenBuffers(1, &L.vbo); glBindBuffer(GL_ARRAY_BUFFER, L.vbo);
        glBufferData(GL_ARRAY_BUFFER, (GLsizeiptr)(L.vtx.size() * sizeof(float)), L.vtx.data(), GL_STATIC_DRAW);
        glGenBuffers(1, &L.ibo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, L.ibo);
        glBufferData(GL_ELEMENT_ARRAY_BUFFER, (GLsizeiptr)(L.idx.size() * sizeof(uint16_t)), L.idx.data(), GL_STATIC_DRAW);
        glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        L.glTex = LvlTex(L.tex.c_str());
        L.glDetail = L.detail.empty() ? 0 : LvlTex(L.detail.c_str());
        for (GLuint t : { L.glTex, L.glDetail })
        {
            if (t == 0) continue;
            glBindTexture(GL_TEXTURE_2D, t);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        glBindTexture(GL_TEXTURE_2D, 0);
        checkpointf("FARSCENE sheet: uploaded, texture %s, detail \"%s\" %s x%.4f/m", L.glTex ? "found" : "MISSING", L.detail.c_str(),
                    L.glDetail ? "found" : "none", L.detailScale / fmaxf(L.gridUnit, 0.001f));
    }
    if (!L.progTried)
    {
        L.progTried = true;
        GLuint vs = glCreateShader(GL_CG_VERTEX_SHADER_EXT), fs = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
        if (CompileSkinShader(vs, kSheetVertCg, "far sheet vertex") && CompileSkinShader(fs, kSheetFragCg, "far sheet fragment"))
        {
            L.prog = glCreateProgram(); glAttachShader(L.prog, vs); glAttachShader(L.prog, fs);
            glBindAttribLocation(L.prog, 0, "aPos"); glBindAttribLocation(L.prog, 1, "aUV");
            glLinkProgram(L.prog);
            GLint linked = 0; glGetProgramiv(L.prog, GL_LINK_STATUS, &linked);
            if (!linked) { glDeleteProgram(L.prog); L.prog = 0; }
            else
            {
                L.uMvp = glGetUniformLocation(L.prog, "Umvp"); L.uTex = glGetUniformLocation(L.prog, "Utex"); L.uDet = glGetUniformLocation(L.prog, "Udet");
                L.uDetail = glGetUniformLocation(L.prog, "Udetail"); L.uFog = glGetUniformLocation(L.prog, "Ufog");
                L.uFogC = glGetUniformLocation(L.prog, "UfogC"); L.uCam = glGetUniformLocation(L.prog, "Ucam");
            }
        }
        checkpointf("FARSCENE sheet program: %s", L.prog ? "READY" : "FAILED - no sheet");
    }
    if (L.prog == 0 || L.glTex == 0) return;
    float view[16], proj[16], mvp[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, view); glGetFloatv(GL_PROJECTION_MATRIX, proj); Mat4Multiply(proj, view, mvp);
    glUseProgram(L.prog);
    glUniformMatrix4fv(L.uMvp, 1, GL_FALSE, mvp);
    glUniform1i(L.uTex, 0); glUniform1i(L.uDet, 1);
    glUniform4f(L.uDetail, L.detailScale / fmaxf(L.gridUnit, 0.001f), L.glDetail ? 1.0f : 0.0f, (g_farDbg & 512) ? 1.0f : 0.0f,
                0.5f * L.gridUnit * L.texScale / fmaxf(L.extent, 1.0f));
    glUniform4f(L.uFog, g_farScene.fogNear, g_farScene.fogFar, g_farScene.fogOn ? 1.0f : 0.0f, 0.0f);
    glUniform4fv(L.uFogC, 1, g_fogColor);
    if (g_farDbg & 128) { glUniform4f(L.uFog, 0.0f, 0.0f, 1.0f, 0.0f); glUniform4f(L.uFogC, 1.0f, 0.0f, 0.0f, 1.0f); }
    glUniform3f(L.uCam, camPos.m_X, camPos.m_Y, camPos.m_Z);
    glDisable(GL_CULL_FACE); glEnable(GL_DEPTH_TEST); glDepthMask(GL_TRUE);
    if (!(g_farDbg & 16)) { glEnable(GL_BLEND); glBlendFuncSeparate(GL_DST_ALPHA, GL_ONE_MINUS_DST_ALPHA, GL_ZERO, GL_ONE); }
    else glDisable(GL_BLEND);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, L.glDetail);
    glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, L.glTex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, (g_farDbg & 64) ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
    glBindBuffer(GL_ARRAY_BUFFER, L.vbo); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, L.ibo);
    glEnableVertexAttribArray(0); glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 20, (const void*)0);
    glEnableVertexAttribArray(1); glVertexAttribPointer(1, 2, GL_FLOAT, GL_FALSE, 20, (const void*)12);
    uint32_t drawn = 0;
    for (const LowResSheet::Patch& pt : L.patches)
    {
        const Vector3 c((pt.mn[0] + pt.mx[0]) * 0.5f, (pt.mn[1] + pt.mx[1]) * 0.5f, (pt.mn[2] + pt.mx[2]) * 0.5f);
        const float ex = (pt.mx[0] - pt.mn[0]) * 0.5f, ey = (pt.mx[1] - pt.mn[1]) * 0.5f, ez = (pt.mx[2] - pt.mn[2]) * 0.5f;
        const float r = sqrtf(ex * ex + ey * ey + ez * ez);
        const float dx = c.m_X - camPos.m_X, dy = c.m_Y - camPos.m_Y, dz = c.m_Z - camPos.m_Z;
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        if (d - r > L.maxDist || d + r < g_farScene.b) continue;
        if (!SphereInFrustum(fr, c, r)) continue;
        glDrawElements(GL_TRIANGLE_STRIP, (GLsizei)L.stripLen, GL_UNSIGNED_SHORT, (const void*)(uintptr_t)(pt.first * sizeof(uint16_t)));
        ++drawn;
    }
    glDisableVertexAttribArray(0); glDisableVertexAttribArray(1);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glActiveTexture(GL_TEXTURE1); glBindTexture(GL_TEXTURE_2D, 0); glActiveTexture(GL_TEXTURE0); glBindTexture(GL_TEXTURE_2D, 0);
    glUseProgram(0);
    glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    ApplyPass(PASS_WORLD_BASELINE);
    g_farSheetPatches += drawn;
}
static void DrawFarScenePass(const std::vector<PlacedInstance>& placed, const std::vector<ModelData>& uniqueModels,
                             const Vector3& camPos, float camYaw, float camPitch, float animClockSec)
{
    if (!g_farScene.on || !g_farSceneEnabled) return;
    const float farVisS = g_farVisOldDbg ? 1.0f : (g_camZoomFactor > 1.0f ? g_camZoomFactor : 1.0f);
    const float farB = g_farScene.b * farVisS;
    const uint32_t farItemsBefore = g_farSceneItems, farSheetsBefore = g_farSheetPatches, farSoldiersBefore = g_farSoldiers;
    glMatrixMode(GL_MODELVIEW);
    glLoadIdentity();
    glRotatef(CamRollNow() * 180.0f / 3.14159265f, 0.0f, 0.0f, 1.0f);
    glRotatef(-camPitch * 180.0f / 3.14159265f, 1.0f, 0.0f, 0.0f);
    glRotatef(-camYaw * 180.0f / 3.14159265f, 0.0f, 1.0f, 0.0f);
    glTranslatef(-camPos.m_X, -camPos.m_Y, -camPos.m_Z);
    float view[16], proj[16], mvp[16];
    glGetFloatv(GL_MODELVIEW_MATRIX, view); glGetFloatv(GL_PROJECTION_MATRIX, proj);
    Mat4Multiply(proj, view, mvp);
    FrustumPlane fr[6]; ExtractFrustumPlanes(mvp, fr);
    glDepthMask(GL_TRUE); glClear(GL_DEPTH_BUFFER_BIT);

    const float saveStart = g_fogStart, saveEnd = g_fogEnd, saveSky = g_skyFarU[0];
    const bool saveSm = g_smActive;
    g_skyFarU[0] = 0.0f; g_smActive = false;
    if (g_farScene.fogOn)
    {
        g_fogStart = g_farScene.fogNear; g_fogEnd = g_farScene.fogFar;
        glEnable(GL_FOG); glFogf(GL_FOG_START, g_fogStart); glFogf(GL_FOG_END, g_fogEnd);
    }
    else
    {
        g_fogStart = 1.0e5f; g_fogEnd = 1.0e5f + 1.0f;
        glFogf(GL_FOG_START, g_fogStart); glFogf(GL_FOG_END, g_fogEnd);
    }

    std::vector<RenderQueueItem> nearQueue; nearQueue.swap(g_renderQueue);
    if (g_farUnitsOld)
    {
        for (const PlacedInstance& pi : placed)
        {
            if (g_farDbg & 1) break;
            if (pi.isSoldier || pi.inVehicle || pi.doorIndex >= 0 || pi.modelIndex >= uniqueModels.size()) continue;
            const ModelData& baseMd = uniqueModels[pi.modelIndex];
            if (baseMd.lowdModelIndex == (size_t)-1 || baseMd.isAnimated || baseMd.lowdModelIndex >= uniqueModels.size()) continue;
            const ModelData& lm = uniqueModels[baseMd.lowdModelIndex];
            const Vector3 bc = QuatRotateVector(pi.rotation, baseMd.boundCenter);
            const Vector3 wc(pi.position.m_X + bc.m_X, pi.position.m_Y + bc.m_Y, pi.position.m_Z + bc.m_Z);
            const float dx = wc.m_X - camPos.m_X, dy = wc.m_Y - camPos.m_Y, dz = wc.m_Z - camPos.m_Z;
            const float d = sqrtf(dx * dx + dy * dy + dz * dz), r = baseMd.boundRadius;
            if (d + r <= farB || d >= g_farScene.far || (r > 0.0f && d + r > r * 91.21f) || !SphereInFrustum(fr, wc, r)) continue;
            RenderQueueItem fq;
            QuatToMatrix(pi.rotation, fq.model);
            fq.model[12] = pi.position.m_X; fq.model[13] = pi.position.m_Y; fq.model[14] = pi.position.m_Z;
            fq.col[0] = fq.col[1] = fq.col[2] = fq.col[3] = 1.0f;
            fq.md = &lm;
            const float vz = -(view[2] * wc.m_X + view[6] * wc.m_Y + view[10] * wc.m_Z + view[14]);
            const uint32_t depth = (uint32_t)(fminf(fmaxf(vz / 4000.0f, 0.0001f), 0.9999f) * 65535.0f);
            for (size_t si = 0; si < lm.segments.size(); ++si)
            {
                const SegmentData& sd = lm.segments[si];
                fq.sd = &sd;
                fq.skinned = false;
                const bool solid = !sd.hardedged && !sd.transparent;
                fq.key = (solid ? (65535u - depth) : depth) | (solid ? (1u << 26) : 0u) | (solid ? (1u << 25) : 0u);
                g_renderQueue.push_back(fq);
                ++g_farSceneItems;
            }
        }
        {
            struct FarSoldier { float d; size_t p; };
            std::vector<FarSoldier> cand;
            for (size_t pIdx = 0; pIdx < placed.size(); ++pIdx)
            {
                const PlacedInstance& pi = placed[pIdx];
                if (!pi.isSoldier || pi.team < 0 || (pi.inVehicle && !pi.riderVisible) || pi.modelIndex >= uniqueModels.size()) continue;
                const ModelData& hm = uniqueModels[pi.modelIndex];
                const Vector3 bc = QuatRotateVector(pi.rotation, hm.boundCenter);
                const Vector3 wc(pi.position.m_X + bc.m_X, pi.position.m_Y + bc.m_Y, pi.position.m_Z + bc.m_Z);
                const float dx = wc.m_X - camPos.m_X, dy = wc.m_Y - camPos.m_Y, dz = wc.m_Z - camPos.m_Z;
                const float d = sqrtf(dx * dx + dy * dy + dz * dz), r = hm.boundRadius;
                if (d + r <= farB || d >= g_farScene.far || (r > 0.0f && d + r > r * 91.21f) || !SphereInFrustum(fr, wc, r)) continue;
                cand.push_back({ d, pIdx });
            }
            std::sort(cand.begin(), cand.end(), [](const FarSoldier& a, const FarSoldier& b) { return a.d < b.d; });
            if (cand.size() > 10) cand.resize(10);
            if (g_farDbg & 8) cand.clear();
            for (const FarSoldier& c : cand)
            {
                const PlacedInstance& pi = placed[c.p];
                const ModelData* low = SoldierLowBody(c.p, pi, uniqueModels[pi.modelIndex], uniqueModels);
                if (low == nullptr) continue;
                RenderQueueItem fq;
                QuatToMatrix(pi.rotation, fq.model);
                fq.model[12] = pi.position.m_X; fq.model[13] = pi.position.m_Y; fq.model[14] = pi.position.m_Z;
                fq.col[0] = fq.col[1] = fq.col[2] = fq.col[3] = 1.0f;
                fq.md = low;
                const uint32_t depth = (uint32_t)(fminf(fmaxf(c.d / 4000.0f, 0.0001f), 0.9999f) * 65535.0f);
                for (size_t si = 0; si < low->segments.size(); ++si)
                {
                    const SegmentData& sd = low->segments[si];
                    fq.sd = &sd;
                    fq.skinned = (sd.interleavedVbo == 0 && low->gpuSkin && sd.skinVbo != 0 && !low->bonePalette.empty());
                    const bool solid = !sd.hardedged && !sd.transparent;
                    fq.key = (solid ? (65535u - depth) : depth) | (solid ? (1u << 26) : 0u) | ((solid && !fq.skinned) ? (1u << 25) : 0u);
                    g_renderQueue.push_back(fq);
                }
                ++g_farSoldiers;
            }
        }
        if (g_farUnitsDbg && g_farAtPlaced != SIZE_MAX)
        {
            static uint32_t s_fuAtFrameOld = 0;
            if ((s_fuAtFrameOld++ % 3) == 0)
                checkpointf("FARUNITS farat subject #%u \"%s\" cand 0 drawn 0 segs 0 (farunitsold: the old far pass draws statics + ten soldiers only)",
                            (unsigned)g_farAtPlaced, placed[g_farAtPlaced].instName.c_str());
        }
    }
    else
    {
        struct FarCand { float key, fDist, r; size_t p; const ModelData* md; bool soldier, vehicle; Vector3 wc; };
        static std::vector<FarCand> s_fuCand;
        s_fuCand.clear();
        bool atCand = false, atDrawn = false;
        const char* atWhy = "no LOWD pass";
        const char* atName = "-";
        float atDist = -1.0f;
        uint32_t atSegs = 0;
        const float fuMinRatio = 25.0f / 208000.0f;
        for (size_t pIdx = 0; pIdx < placed.size(); ++pIdx)
        {
            if (g_farDbg & 1) break;
            const PlacedInstance& pi = placed[pIdx];
            if (pi.doorIndex >= 0 || pi.modelIndex >= uniqueModels.size()) continue;
            if (pi.inVehicle && !pi.riderVisible) continue;
            if (pi.isSoldier && pi.team < 0) continue;
            if (pi.isVehicle && pi.position.m_Y <= VEHICLE_PARK_Y + 100.0f) continue;
            const ModelData& baseMd = uniqueModels[pi.modelIndex];
            const ModelData* low = nullptr;
            if (!pi.isSoldier)
            {
                if (baseMd.lowdModelIndex != (size_t)-1 && baseMd.lowdModelIndex < uniqueModels.size()) low = &uniqueModels[baseMd.lowdModelIndex];
                if (low == nullptr) { if (pIdx == g_farAtPlaced) atWhy = "no LOWD model"; continue; }
                if (baseMd.isAnimated && !LowdOldToken()) low = &baseMd;
            }
            const Vector3 bc = QuatRotateVector(pi.rotation, baseMd.boundCenter);
            const Vector3 wc(pi.position.m_X + bc.m_X, pi.position.m_Y + bc.m_Y, pi.position.m_Z + bc.m_Z);
            const float r = baseMd.boundRadius;
            const float dot = -(view[2] * wc.m_X + view[6] * wc.m_Y + view[10] * wc.m_Z + view[14]);
            if (dot + r <= farB) { if (pIdx == g_farAtPlaced) atWhy = "before the near-scene fade start"; continue; }
            if (!SphereInFrustum(fr, wc, r)) { if (pIdx == g_farAtPlaced) atWhy = "out of frustum"; continue; }
            if (s_fuCand.size() >= 512) { if (pIdx == g_farAtPlaced) atWhy = "the 512-record heap is full"; continue; }
            s_fuCand.push_back({ -(dot + r - farB - 4.0f * r), dot + r, r, pIdx, low, pi.isSoldier, pi.isVehicle, wc });
            if (pIdx == g_farAtPlaced) { atCand = true; atDist = dot + r; atWhy = "candidate"; }
        }
        std::sort(s_fuCand.begin(), s_fuCand.end(), [](const FarCand& a, const FarCand& b) { return a.key > b.key; });
        uint32_t fuDrawn = 0, fuDrawnSold = 0;
        uint32_t fuIn[3] = {0, 0, 0}, fuOut[3] = {0, 0, 0};
        uint32_t fuDropCap = 0, fuDropSold = 0, fuDropRange = 0, fuDropScreen = 0;
        std::map<std::string, std::pair<uint32_t, uint32_t>> fuCls;
        for (const FarCand& c : s_fuCand)
        {
            const int ck = c.soldier ? 2 : (c.vehicle ? 1 : 0);
            ++fuIn[ck];
            int vi = -1; std::string vnm;
            if (c.vehicle && g_farUnitsDbg)
            {
                vi = VehicleIndexForPlaced(c.p);
                vnm = (vi >= 0 && (size_t)vi < g_vehicles.size()) ? g_vehicles[(size_t)vi].cls : std::string("?");
                ++fuCls[vnm].first;
            }
            if (fuDrawn >= 256) { ++fuDropCap; if (c.p == g_farAtPlaced) atWhy = "over the 256-object far budget"; continue; }
            if (c.soldier && fuDrawnSold >= 10) { ++fuDropSold; if (c.p == g_farAtPlaced) atWhy = "over the 10-soldier class budget"; continue; }
            if (c.fDist >= c.r + g_farScene.far) { ++fuDropRange; if (c.p == g_farAtPlaced) atWhy = "past FarSceneRange"; continue; }
            if (c.r > 0.0f && c.fDist > 0.0001f && fuMinRatio > (c.r * c.r) / (c.fDist * c.fDist))
            { ++fuDropScreen; if (c.p == g_farAtPlaced) atWhy = "under the 5 px minimum screen size"; continue; }
            const PlacedInstance& pi = placed[c.p];
            const ModelData* md = c.md;
            if (c.soldier)
            {
                md = SoldierLowBody(c.p, pi, uniqueModels[pi.modelIndex], uniqueModels);
                if (md == nullptr) { if (c.p == g_farAtPlaced) atWhy = "no low body"; continue; }
            }
            RenderQueueItem fq;
            QuatToMatrix(pi.rotation, fq.model);
            fq.model[12] = pi.position.m_X; fq.model[13] = pi.position.m_Y; fq.model[14] = pi.position.m_Z;
            fq.col[0] = fq.col[1] = fq.col[2] = fq.col[3] = 1.0f;
            fq.md = md;
            const float vz = -(view[2] * c.wc.m_X + view[6] * c.wc.m_Y + view[10] * c.wc.m_Z + view[14]);
            const uint32_t depth = (uint32_t)(fminf(fmaxf(vz / 4000.0f, 0.0001f), 0.9999f) * 65535.0f);
            for (size_t si = 0; si < md->segments.size(); ++si)
            {
                const SegmentData& sd = md->segments[si];
                fq.sd = &sd;
                fq.skinned = (sd.interleavedVbo == 0 && md->gpuSkin && sd.skinVbo != 0 && !md->bonePalette.empty());
                const bool solid = !sd.hardedged && !sd.transparent;
                fq.key = (solid ? (65535u - depth) : depth) | (solid ? (1u << 26) : 0u) | ((solid && !fq.skinned) ? (1u << 25) : 0u);
                g_renderQueue.push_back(fq);
                if (!c.soldier) ++g_farSceneItems;
            }
            if (c.soldier) ++g_farSoldiers;
            if (c.p == g_farAtPlaced) { atDrawn = true; atWhy = "drawn"; atSegs = (uint32_t)md->segments.size(); atName = md->debugName.c_str(); }
            if (SpiderLodDbg() && (md->debugName.find("spider") != std::string::npos || uniqueModels[placed[c.p].modelIndex].debugName.find("spider") != std::string::npos))
            {
                static float s_spFarNext = -1.0f;
                if (animClockSec >= s_spFarNext)
                {
                    s_spFarNext = animClockSec + 1.0f;
                    checkpointf("SPIDER2 far drawn t %.1f d %.1f model \"%s\" (base \"%s\")", animClockSec, c.fDist,
                                md->debugName.c_str(), uniqueModels[placed[c.p].modelIndex].debugName.c_str());
                }
            }
            ++fuDrawn;
            ++fuOut[ck];
            if (c.soldier) ++fuDrawnSold;
            if (c.vehicle && g_farUnitsDbg) ++fuCls[vnm].second;
        }
        if (g_farUnitsDbg)
        {
            static float s_fuNext = -1.0f;
            if (animClockSec >= s_fuNext)
            {
                s_fuNext = animClockSec + 1.0f;
                std::string cls;
                for (const auto& kv : fuCls)
                {
                    if (cls.size() > 220) { cls += " ..."; break; }
                    char b[96]; snprintf(b, sizeof(b), " \"%s\" %u/%u", kv.first.c_str(), kv.second.first, kv.second.second);
                    cls += b;
                }
                checkpointf("FARUNITS t %.1f eye (%.1f,%.1f,%.1f) far %.0f..%.0f | cand static %u veh %u soldier %u -> drawn static %u veh %u soldier %u | dropped cap %u soldiercap %u range %u screen %u | LOWD verts %u | vehicles%s",
                            animClockSec, camPos.m_X, camPos.m_Y, camPos.m_Z, farB, g_farScene.far,
                            fuIn[0], fuIn[1], fuIn[2], fuOut[0], fuOut[1], fuOut[2],
                            fuDropCap, fuDropSold, fuDropRange, fuDropScreen, g_farUnitsLowdVerts, cls.empty() ? " none" : cls.c_str());
            }
        }
        if (g_farUnitsDbg && g_farAtPlaced != SIZE_MAX)
        {
            static uint32_t s_fuAtFrame = 0;
            if ((s_fuAtFrame++ % 3) == 0)
                checkpointf("FARUNITS farat subject #%u \"%s\" d %.1f m cand %d drawn %d segs %u model \"%s\" (%s)",
                            (unsigned)g_farAtPlaced, placed[g_farAtPlaced].instName.c_str(), atDist,
                            (int)atCand, (int)atDrawn, atSegs, atName, atWhy);
        }
    }
    uint32_t calls = 0;
    if (!g_renderQueue.empty()) DrawRenderQueue(view, animClockSec, calls);
    g_renderQueue.swap(nearQueue);
    if (!(g_farDbg & 2)) DrawLowResSheetFar(fr, camPos);
    const bool drewFarContent = (g_farSceneItems != farItemsBefore) || (g_farSheetPatches != farSheetsBefore)
                             || (g_farSoldiers != farSoldiersBefore);
    if (drewFarContent && !(g_farDbg & 4)) DrawWater(camPos, view, g_farScene.fogOn,  true);

    g_fogStart = saveStart; g_fogEnd = saveEnd; g_skyFarU[0] = saveSky; g_smActive = saveSm;
    glEnable(GL_FOG); glFogf(GL_FOG_START, g_nearFfpFog[0]); glFogf(GL_FOG_END, g_nearFfpFog[1]);
}

static const float TERRAIN_PATCH_METERS = 32.0f * 8.0f;
static const int TERRAIN_PS2_PATCH_CELLS = 8;
static float g_terrainPatchMeters = TERRAIN_PATCH_METERS;
static float TERRAIN_FAR_SCENE_RANGE = 500.0f;
static uint32_t g_terrainPatchesDrawn = 0, g_terrainTrisDrawn = 0;
static uint32_t g_terrainLitCulled = 0;
static bool g_terrainSkip = false;
static int g_terrainGateMode = 1;
static bool g_terrainSplit = true;
static bool g_terrainLightCull = true;
static int g_terrainDg = 0;
static bool g_terrainNearClip = true;
static bool g_terrainProgSplit = true;
static bool g_terrainLayerUV = true;
static bool g_terrainPCFilter = true;
static bool g_terrainPs2Light = true;
static bool g_terrainBakePs2Grid = false;
static bool g_bakeGsDbg = false;
static bool g_terrainAmbDbg = false;
static bool TerrainBakeIsPs2()
{
    return g_terrainPs2Light && (g_terrainBakePs2Grid || g_bakeGsDbg);
}
static float TerrainBakeScale()
{
    return TerrainBakeIsPs2() ? 255.0f / 128.0f : 1.0f;
}
static void TerrainAmbient(float out[3])
{
    out[0] = out[1] = out[2] = 0.0f;
    if (!TerrainBakeIsPs2() && !g_sunStatic && !g_terrainAmbDbg)
    {
        out[0] = g_ambTop[0]; out[1] = g_ambTop[1]; out[2] = g_ambTop[2];
    }
}
static GLint g_terrainUterrLoc = -1, g_terrainClipLoc = -1;
static GLint g_terrainUVLoc = -1;
static GLint g_terrainUvMLoc = -1, g_terrainLayLoc = -1, g_terrainLay4Loc = -1;
static GLint g_terrainDetailPLoc = -1;
static bool g_terrainDTLX = true;
static int g_terrKas = 0;
static uint32_t g_terrDynRuns = 0, g_terrFullRuns = 0;
static void KeepAwakeForTests()
{
    static int s_on = -1; static uint64_t s_lastUs = 0;
    if (s_on < 0)
    {
        FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r");
        if (f == nullptr) f = fopen("ux0:data/swbf2/nosleep.txt", "r");
        s_on = (f != nullptr) ? 1 : 0;
        if (f) fclose(f);
    }
    if (s_on == 0) return;
    const uint64_t now = sceKernelGetProcessTimeWide();
    if (now - s_lastUs < 1000000ull) return;
    s_lastUs = now;
    sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DISABLE_AUTO_SUSPEND);
}
static bool g_camLog = false;
static bool g_testCamOn = false; static Vector3 g_testCamEye; static float g_testCamYaw = 0.0f, g_testCamPitch = 0.0f;
static float g_terrainDetailStrength = 1.0f;
static GLint g_terrainSkyFarLoc = -1, g_terrainSkyTexLoc = -1, g_terrainCamFwdLoc = -1, g_terrainFogBandLoc = -1;
static GLint g_terrainCanopyPLoc = -1, g_terrainCanopyALoc = -1, g_terrainCanopyLLoc = -1, g_terrainCanopyTexLoc = -1;
struct TerrainBaseProg
{
    GLuint prog = 0;
    GLint mvp = -1, tex[5] = { -1, -1, -1, -1, -1 }, lightDir = -1, lightDiffuse = -1, lightAmbient = -1, camPos = -1, fogStart = -1, fogEnd = -1,
          fogColor = -1, uterr = -1, clip = -1, staticMat = -1, staticTex = -1, shadowP = -1, skyFar = -1, skyTex = -1, camFwd = -1, fogBand = -1,
          uv = -1, detailP = -1, dg = -1, uvM = -1, lay = -1, lay4 = -1,
          canopyP = -1, canopyA = -1, canopyL = -1, canopyTex = -1,
          shadowMat = -1;
};
static TerrainBaseProg g_terrainBase[8];
static bool g_terrAddOk = false;
struct TerrainLightProg { GLuint prog = 0; GLint mvp = -1, clip = -1, light = -1, col = -1; };
static TerrainLightProg g_terrLightProg;
static GLint g_terrainDgLoc = -1;
static GLint g_terrainGateLoc = -1;

static float TerrainCellMeters(const TerrainData& td)
{
    std::vector<float> e;
    const uint32_t triCount = td.iCount / 3;
    for (uint32_t t = 0; t < triCount && e.size() < 2048; ++t)
    {
        float m = 1e30f;
        for (int k = 0; k < 3; ++k)
        {
            const Vector3& a = td.verts[td.indices[t * 3 + k]]; const Vector3& b = td.verts[td.indices[t * 3 + (k + 1) % 3]];
            const float dx = fabsf(a.m_X - b.m_X), dz = fabsf(a.m_Z - b.m_Z);
            if (dx > 0.01f) m = fminf(m, dx);
            if (dz > 0.01f) m = fminf(m, dz);
        }
        if (m < 1e29f) e.push_back(m);
    }
    if (e.empty()) return 8.0f;
    std::nth_element(e.begin(), e.begin() + e.size() / 2, e.end());
    return e[e.size() / 2];
}

static void BuildTerrainPatches(TerrainData& td, std::vector<uint32_t>& outIndices)
{
    td.patches.clear();
    outIndices.clear();
    const uint32_t triCount = td.iCount / 3;
    if (triCount == 0 || td.indices == nullptr || td.verts == nullptr) return;
    float minX = 1e30f, minZ = 1e30f, maxX = -1e30f, maxZ = -1e30f;
    for (uint32_t v = 0; v < td.vCount; ++v)
    {
        minX = fminf(minX, td.verts[v].m_X); maxX = fmaxf(maxX, td.verts[v].m_X);
        minZ = fminf(minZ, td.verts[v].m_Z); maxZ = fmaxf(maxZ, td.verts[v].m_Z);
    }
    const float TERRAIN_PATCH_METERS = g_terrainPatchMeters;
    const int nx = (int)ceilf((maxX - minX) / TERRAIN_PATCH_METERS + 1e-3f);
    const int nz = (int)ceilf((maxZ - minZ) / TERRAIN_PATCH_METERS + 1e-3f);
    std::vector<uint32_t> patchOf(triCount);
    std::vector<uint32_t> countOf((size_t)(nx * nz), 0);
    for (uint32_t t = 0; t < triCount; ++t)
    {
        const Vector3& a = td.verts[td.indices[t * 3]]; const Vector3& b = td.verts[td.indices[t * 3 + 1]]; const Vector3& c = td.verts[td.indices[t * 3 + 2]];
        int px = (int)(((a.m_X + b.m_X + c.m_X) / 3.0f - minX) / TERRAIN_PATCH_METERS);
        int pz = (int)(((a.m_Z + b.m_Z + c.m_Z) / 3.0f - minZ) / TERRAIN_PATCH_METERS);
        px = px < 0 ? 0 : (px >= nx ? nx - 1 : px); pz = pz < 0 ? 0 : (pz >= nz ? nz - 1 : pz);
        patchOf[t] = (uint32_t)(pz * nx + px);
        ++countOf[patchOf[t]];
    }
    std::vector<uint32_t> firstOf((size_t)(nx * nz), 0);
    uint32_t run = 0;
    for (size_t pi = 0; pi < countOf.size(); ++pi) { firstOf[pi] = run; run += countOf[pi] * 3; }
    outIndices.resize((size_t)triCount * 3);
    std::vector<uint32_t> fill = firstOf;
    for (size_t pi = 0; pi < countOf.size(); ++pi)
    {
        TerrainData::Patch p; p.first = firstOf[pi]; p.count = countOf[pi] * 3;
        p.minX = p.minY = p.minZ = 1e30f; p.maxX = p.maxY = p.maxZ = -1e30f;
        td.patches.push_back(p);
    }
    for (uint32_t t = 0; t < triCount; ++t)
    {
        TerrainData::Patch& p = td.patches[patchOf[t]];
        for (int k = 0; k < 3; ++k)
        {
            const uint32_t vi = td.indices[t * 3 + k];
            outIndices[fill[patchOf[t]]++] = vi;
            const Vector3& v = td.verts[vi];
            p.minX = fminf(p.minX, v.m_X); p.maxX = fmaxf(p.maxX, v.m_X);
            p.minY = fminf(p.minY, v.m_Y); p.maxY = fmaxf(p.maxY, v.m_Y);
            p.minZ = fminf(p.minZ, v.m_Z); p.maxZ = fmaxf(p.maxZ, v.m_Z);
        }
    }
    checkpointf("M456 terrain patches: %d x %d of %.0f m, %u triangles", nx, nz, TERRAIN_PATCH_METERS, triCount);
}

static void SplitTerrainPatchesByLayer(TerrainData& td, std::vector<uint32_t>& idx)
{
    if (td.blendWeights.empty() || td.patches.empty() || idx.empty()) return;
    std::vector<uint32_t> bucket[6];
    uint32_t trisByLayer[6] = { 0, 0, 0, 0, 0, 0 };
    for (TerrainData::Patch& p : td.patches)
    {
        p.runs = 0;
        const uint32_t triCount = p.count / 3;
        if (triCount == 0 || (size_t)p.first + p.count > idx.size()) continue;
        for (int g = 0; g < 6; ++g) bucket[g].clear();
        for (uint32_t t = 0; t < triCount; ++t)
        {
            const uint32_t base = p.first + t * 3;
            uint32_t mask = 0;
            for (int k = 0; k < 3; ++k)
            {
                const uint32_t vi = idx[base + (uint32_t)k];
                if (vi >= td.vCount) continue;
                const float* w = &td.blendWeights[(size_t)vi * TerrainData::MAX_BLEND_LAYERS];
                for (int i = 0; i < TerrainData::MAX_BLEND_LAYERS; ++i) if (w[i] != 0.0f) mask |= 1u << i;
            }
            int g = 5;
            if (mask != 0 && (mask & (mask - 1)) == 0) { g = 0; while ((mask & (1u << g)) == 0) ++g; }
            bucket[g].push_back(idx[base]); bucket[g].push_back(idx[base + 1]); bucket[g].push_back(idx[base + 2]);
            ++trisByLayer[g];
        }
        uint32_t at = p.first;
        for (int g = 0; g < 6; ++g)
        {
            if (bucket[g].empty()) continue;
            p.runLayer[p.runs] = (uint8_t)g;
            p.runFirst[p.runs] = at;
            p.runCount[p.runs] = (uint32_t)bucket[g].size();
            ++p.runs;
            std::copy(bucket[g].begin(), bucket[g].end(), idx.begin() + at);
            at += (uint32_t)bucket[g].size();
        }
    }
    checkpointf("M536 terrain layer split: single-layer tris L0..L4 %u/%u/%u/%u/%u, mixed %u (%.1f%% one fetch)",
                trisByLayer[0], trisByLayer[1], trisByLayer[2], trisByLayer[3], trisByLayer[4], trisByLayer[5],
                100.0f * (float)(td.iCount / 3 - trisByLayer[5]) / (float)(td.iCount / 3 ? td.iCount / 3 : 1));
}

static void DrawTerrainPatches(const TerrainData& td, const FrustumPlane fr[6], const Vector3& cam,
                               bool useRuns, const uint8_t* litFlags,
                               void (*setLayer)(void*, int, int), void* layerUser)
{
    if (g_terrainSkip) { g_terrainPatchesDrawn = 0; g_terrainTrisDrawn = 0; g_terrainLitCulled = 0; return; }
    uint32_t runFirst = 0, runCount = 0, patches = 0, idx = 0;
    int runLayer = -1, runLit = -1;
    auto flush = [&]() {
        if (runCount)
        {
            if (setLayer) setLayer(layerUser, runLayer, runLit);
            glDrawElements(GL_TRIANGLES, runCount, GL_UNSIGNED_INT, (const void*)(uintptr_t)(runFirst * sizeof(uint32_t)));
        }
        runCount = 0;
    };
    size_t patchIndex = 0;
    for (const TerrainData::Patch& p : td.patches)
    {
        const int lit = litFlags ? (int)litFlags[patchIndex] : 1;
        ++patchIndex;
        if (lit == 0xFF) continue;
        bool vis = p.count > 0;
        if (vis)
        {
            const Vector3 c((p.minX + p.maxX) * 0.5f, (p.minY + p.maxY) * 0.5f, (p.minZ + p.maxZ) * 0.5f);
            const float hx = (p.maxX - p.minX) * 0.5f, hy = (p.maxY - p.minY) * 0.5f, hz = (p.maxZ - p.minZ) * 0.5f;
            vis = SphereInFrustum(fr, c, sqrtf(hx * hx + hy * hy + hz * hz));
            if (vis)
            {
                const float dx = fmaxf(0.0f, fmaxf(p.minX - cam.m_X, cam.m_X - p.maxX));
                const float dy = fmaxf(0.0f, fmaxf(p.minY - cam.m_Y, cam.m_Y - p.maxY));
                const float dz = fmaxf(0.0f, fmaxf(p.minZ - cam.m_Z, cam.m_Z - p.maxZ));
                vis = (dx * dx + dy * dy + dz * dz) <= TERRAIN_FAR_SCENE_RANGE * TERRAIN_FAR_SCENE_RANGE;
            }
        }
        if (!vis) continue;
        ++patches; idx += p.count;
        if (!lit) ++g_terrainLitCulled;
        if (patches == 1) g_terrainLitCulled = lit ? 0 : 1;
        const bool layered = useRuns && p.runs > 0;
        const int n = layered ? (int)p.runs : 1;
        for (int r = 0; r < n; ++r)
        {
            const uint32_t rf = layered ? p.runFirst[r] : p.first;
            const uint32_t rc = layered ? p.runCount[r] : p.count;
            const int rl = layered ? (int)p.runLayer[r] : -1;
            if (runCount && rl == runLayer && lit == runLit && runFirst + runCount == rf) runCount += rc;
            else { flush(); runFirst = rf; runCount = rc; runLayer = rl; runLit = lit; }
        }
    }
    flush();
    if (td.patches.empty()) glDrawElements(GL_TRIANGLES, td.iCount, GL_UNSIGNED_INT, (const void*)0);
    g_terrainPatchesDrawn = patches; g_terrainTrisDrawn = idx / 3;
}

static GLuint LoadTerrainShader(const char* baseName, const char* defines = nullptr)
{
    char fname[256];
    char errmsg[160];
    snprintf(fname, sizeof(fname), "app0:%s.vert", baseName);
    FILE* vf = fopen(fname, "r");
    if (vf == nullptr)
    {
        snprintf(errmsg, sizeof(errmsg), "checkpoint: terrain shader (%s) FAILED - could not open %s", baseName, fname);
        checkpoint(errmsg);
        return 0;
    }
    fseek(vf, 0, SEEK_END);
    long vsize = ftell(vf);
    fseek(vf, 0, SEEK_SET);
    char* vsrc = (char*)malloc(vsize);
    fread(vsrc, 1, vsize, vf);
    fclose(vf);

    snprintf(fname, sizeof(fname), "app0:%s.frag", baseName);
    FILE* ff = fopen(fname, "r");
    if (ff == nullptr)
    {
        snprintf(errmsg, sizeof(errmsg), "checkpoint: terrain shader (%s) FAILED - could not open %s", baseName, fname);
        checkpoint(errmsg);
        free(vsrc);
        return 0;
    }
    fseek(ff, 0, SEEK_END);
    long fsize = ftell(ff);
    fseek(ff, 0, SEEK_SET);
    char* fsrc = (char*)malloc(fsize);
    fread(fsrc, 1, fsize, ff);
    fclose(ff);

    GLuint vshader = glCreateShader(GL_CG_VERTEX_SHADER_EXT);
    GLuint fshader = glCreateShader(GL_CG_FRAGMENT_SHADER_EXT);
    GLuint program = glCreateProgram();

    if (defines != nullptr && defines[0] != '\0')
    {
        const long dn = (long)strlen(defines);
        char* v2 = (char*)malloc(dn + vsize); memcpy(v2, defines, dn); memcpy(v2 + dn, vsrc, vsize); free(vsrc); vsrc = v2; vsize += dn;
        char* f2 = (char*)malloc(dn + fsize); memcpy(f2, defines, dn); memcpy(f2 + dn, fsrc, fsize); free(fsrc); fsrc = f2; fsize += dn;
    }
    GLint vsizeGL = (GLint)vsize;
    GLint fsizeGL = (GLint)fsize;
    const char* vsrcPtr = vsrc;
    const char* fsrcPtr = fsrc;
    CompileCgCached(vshader, vsrcPtr, vsizeGL);
    CompileCgCached(fshader, fsrcPtr, fsizeGL);
    free(vsrc);
    free(fsrc);

    GLint vok = 0, fok = 0;
    glGetShaderiv(vshader, GL_COMPILE_STATUS, &vok);
    glGetShaderiv(fshader, GL_COMPILE_STATUS, &fok);
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "checkpoint: terrain shader (%s) compile status: vertex=%d fragment=%d", baseName, vok, fok);
        checkpoint(msg);
    }
    if (!vok || !fok)
    {
        return 0;
    }

    glAttachShader(program, vshader);
    glAttachShader(program, fshader);
    glBindAttribLocation(program, 0, "position");
    glBindAttribLocation(program, 1, "texcoord");
    glBindAttribLocation(program, 2, "weights0123");
    glBindAttribLocation(program, 3, "weight4");
    glBindAttribLocation(program, 4, "normal");
    glBindAttribLocation(program, 5, "color");
    glLinkProgram(program);

    GLint linkOk = 0;
    glGetProgramiv(program, GL_LINK_STATUS, &linkOk);
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "checkpoint: terrain shader (%s) link status=%d", baseName, linkOk);
        checkpoint(msg);
    }
    if (!linkOk)
    {
        return 0;
    }

    return program;
}

