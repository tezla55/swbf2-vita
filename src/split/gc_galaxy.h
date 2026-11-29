
struct GalInstance { std::string cls; Vector3 pos; float m[16]; };
struct GalLight { Vector3 pos; float radius, r, g, b; };
struct GalModel { ModelData md; std::set<std::string> additiveTex; bool ok = false; };
struct GalLitCache { std::vector<FxVert> verts; uint8_t alpha = 255; };

static uint64_t GalLitKey(const float m[16], const void* seg)
{
    uint32_t h = 2166136261u;
    for (int k : { 12, 13, 14, 0, 2 }) { uint32_t b; memcpy(&b, &m[k], 4); h = (h ^ b) * 16777619u; }
    return ((uint64_t)h << 32) ^ (uint64_t)(uintptr_t)seg;
}
struct GalaxyView
{
    bool loaded = false;
    Level* lvl = nullptr;
    std::map<std::string, GalInstance> inst;
    std::map<std::string, size_t> modelOfClass;
    std::vector<GalModel> models;
    int skyModel = -1;
    std::vector<GalLight> lights;
    std::vector<float> litColors;
    std::unordered_map<uint64_t, GalLitCache> litCache;

    float camM[16];
    float target[16];
    Vector3 moveCur, moveOld;
    float moveRatio = 1.0f;
    int zoom = 1, zoomDir = 0;
    float zoomRatio = 1.0f, zoomDist = 0.0f;
    Vector3 zoomOldDir, zoomOldPos, zoomNewDir, zoomNewPos;
    Vector3 offset[3] = { Vector3(0, 200, 480), Vector3(0, 100, 150), Vector3(0, 10, 25) };
    float pitch[3] = { -0.05f, -0.025f, 0.0f };
    float renderAlpha = 1.0f;
    float clock = 0.0f;
    std::string selected, next;
    bool fleetSelected = false;
    bool buildHere = false;

    struct Flare { float pos[3]; uint8_t r, g, b, a; float size, rot; };
    std::vector<Flare> flares;
};
static GalaxyView g_gal;

static Vector3 GalV(float x, float y, float z) { return Vector3(x, y, z); }
static Vector3 GalAdd(const Vector3& a, const Vector3& b) { return Vector3(a.m_X + b.m_X, a.m_Y + b.m_Y, a.m_Z + b.m_Z); }
static Vector3 GalSub(const Vector3& a, const Vector3& b) { return Vector3(a.m_X - b.m_X, a.m_Y - b.m_Y, a.m_Z - b.m_Z); }
static Vector3 GalMul(const Vector3& a, float s) { return Vector3(a.m_X * s, a.m_Y * s, a.m_Z * s); }
static float GalLen(const Vector3& a) { return sqrtf(a.m_X * a.m_X + a.m_Y * a.m_Y + a.m_Z * a.m_Z); }
static Vector3 GalNorm(const Vector3& a) { const float l = GalLen(a); return l > 1e-6f ? GalMul(a, 1.0f / l) : Vector3(0, 0, 1); }
static Vector3 GalCross(const Vector3& a, const Vector3& b) { return Vector3(a.m_Y * b.m_Z - a.m_Z * b.m_Y, a.m_Z * b.m_X - a.m_X * b.m_Z, a.m_X * b.m_Y - a.m_Y * b.m_X); }

static Vector3 GalRow(const float m[16], int k) { return Vector3(m[k * 4], m[k * 4 + 1], m[k * 4 + 2]); }

static void GalUploadModelTextures(ModelData& md)
{
    for (SegmentData& sd : md.segments)
    {
        if (sd.texId) continue;
        if (sd.dxtLevels && !sd.dxtLevels->empty())
        {
            glGenTextures(1, &sd.texId); glBindTexture(GL_TEXTURE_2D, sd.texId);
            int levels = 0; uint32_t w = sd.tw, h = sd.th;
            for (size_t L = 0; L < sd.dxtLevels->size(); ++L)
            {
                if (L > 0 && (w < 8 || h < 8)) break;
                const std::vector<uint8_t>& d = (*sd.dxtLevels)[L];
                glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)L, sd.dxtFormat, (GLsizei)w, (GLsizei)h, 0, (GLsizei)d.size(), d.data());
#ifndef SWBF2_HEADLESS
                if (L == 0) sceGxmTransferFinish();
#endif
                ++levels; w = std::max(1u, w / 2); h = std::max(1u, h / 2);
            }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        else if (sd.pixels)
        {
            glGenTextures(1, &sd.texId); glBindTexture(GL_TEXTURE_2D, sd.texId);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sd.tw, sd.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, sd.pixels);
            glGenerateMipmap(GL_TEXTURE_2D);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        }
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT); glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    }
    glBindTexture(GL_TEXTURE_2D, 0);
}
static int GalModelFor(const std::string& modelName)
{
    for (size_t i = 0; i < g_gal.models.size(); ++i) if (g_gal.models[i].md.debugName == modelName) return (int)i;
    const Model* m = g_gal.lvl->GetModel(String(modelName.c_str()));
    if (m == nullptr) { checkpointf("GALVIEW: model \"%s\" not in gal1.lvl", modelName.c_str()); return -1; }
    GalModel gm;
    BuildModelData(*m, gm.md);
    gm.md.debugName = modelName;
    const List<Segment>& segs = m->GetSegments();
    for (size_t s = 0; s < segs.Size(); ++s)
    {
        const Material& mat = segs[s].GetMaterial();
        String t; mat.GetTextureName(0, t);
        if ((uint32_t)mat.GetFlags() & 64u) gm.additiveTex.insert(t.Buffer());
    }
    GalUploadModelTextures(gm.md);
    gm.ok = !gm.md.segments.empty();
    g_gal.models.push_back(std::move(gm));
    return (int)g_gal.models.size() - 1;
}
static int GalModelForClass(const std::string& cls)
{
    auto it = g_gal.modelOfClass.find(cls);
    if (it != g_gal.modelOfClass.end()) return (int)it->second;
    int idx = -1;
    if (const EntityClass* ec = g_gal.lvl->GetEntityClass(String(cls.c_str())))
    {
        String geo;
        if (ec->GetProperty(String("GeometryName"), geo)) idx = GalModelFor(geo.Buffer());
    }
    if (idx >= 0) g_gal.modelOfClass[cls] = (size_t)idx;
    return idx;
}

static void GalSpawnEffects()
{
    std::map<std::string, unsigned> perEffect;
    unsigned missing = 0, noHp = 0;
    const uint32_t hLB = LibSWBF2::FNV::Hash(String("lightbeam"));
    const List<const Config*> cfgs = g_gal.lvl->GetConfigs(EConfigType::Effect);
    for (const auto& kv : g_gal.inst)
    {
        const GalInstance& gi = kv.second;
        List<String> effs, hps;
        if (!GetPropertyListInherited(g_gal.lvl, gi.cls.c_str(), "AttachEffect", effs)) continue;
        if (!GetPropertyListInherited(g_gal.lvl, gi.cls.c_str(), "AttachToHardPoint", hps)) continue;
        const int mi = GalModelForClass(gi.cls);
        if (mi < 0) continue;
        const ModelData& md = g_gal.models[(size_t)mi].md;
        for (size_t k = 0; k < effs.Size() && k < hps.Size(); ++k)
        {
            const uint32_t want = LibSWBF2::FNV::Hash(effs[k]);
            const Field* lb = nullptr;
            for (size_t c = 0; c < cfgs.Size() && !lb; ++c)
                if (cfgs[c]->m_Name == want) { List<const Field*> l = cfgs[c]->GetFields(hLB); if (l.Size()) lb = l[0]; }
            if (lb == nullptr) { ++missing; continue; }
            float col[4] = { 255, 255, 255, 255 }, len = 0, hx = 0, hz = 0, flareI = 0;
            List<const Field*> fs = lb->m_Scope.GetFields();
            for (size_t q = 0; q < fs.Size(); ++q)
            {
                const uint32_t h = fs[q]->GetNameHash(); const uint32_t n = fs[q]->GetNumValues();
                if (h == 0x3D7E6258u && n >= 3) { for (uint32_t c = 0; c < n && c < 4; ++c) col[c] = fminf(255.0f, fmaxf(0.0f, fs[q]->GetFloat(c))); }
                else if (h == 0x83D03615u && n >= 1) len = fs[q]->GetFloat(0);
                else if (h == 0x1414BF95u && n >= 1) { hx = fs[q]->GetFloat(0) * 0.5f; hz = (n > 1 ? fs[q]->GetFloat(1) : fs[q]->GetFloat(0)) * 0.5f; }
                else if (h == 0x633ED9D4u && n >= 1) flareI = fs[q]->GetFloat(0);
            }
            if (len > 0.0f) { ++missing; continue; }
            char hpName[96] = { 0 };
            if (sscanf(hps[k].Buffer(), "%95s", hpName) < 1) continue;
            size_t h = 0;
            while (h < md.hardpoints.size() && strcasecmp(md.hardpoints[h].first.c_str(), hpName) != 0) ++h;
            if (h == md.hardpoints.size()) { ++noHp; continue; }
            const Vector3& l = md.hardpoints[h].second;
            const float* m = gi.m;
            GalaxyView::Flare f;
            f.pos[0] = m[0] * l.m_X + m[4] * l.m_Y + m[8] * l.m_Z + m[12];
            f.pos[1] = m[1] * l.m_X + m[5] * l.m_Y + m[9] * l.m_Z + m[13];
            f.pos[2] = m[2] * l.m_X + m[6] * l.m_Y + m[10] * l.m_Z + m[14];
            f.r = (uint8_t)col[0]; f.g = (uint8_t)col[1]; f.b = (uint8_t)col[2];
            f.a = (uint8_t)(int)(col[3] * flareI);
            f.size = hz * 0.5f + hx * 0.5f;
            f.rot = (float)((g_gal.flares.size() * 2654435761u) % 6283u) * 0.001f;
            g_gal.flares.push_back(f);
            ++perEffect[effs[k].Buffer()];
        }
    }
    std::string list;
    for (const auto& e : perEffect) list += " " + e.first + " x" + std::to_string(e.second);
    checkpointf("GALFX: %u lens flares (%s ) - %u not a flare-only LightBeam, %u with no hard point",
                (unsigned)g_gal.flares.size(), list.c_str(), missing, noHp);
}
static bool GalLoad()
{
    if (g_gal.loaded) return true;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    try { g_gal.lvl = Level::FromFile(String((std::string(GAME_DATA_ROOT) + "gal/gal1.lvl").c_str())); } catch (...) { g_gal.lvl = nullptr; }
    if (g_gal.lvl == nullptr) { checkpoint("GALVIEW: gal/gal1.lvl could not be opened - the galaxy is not drawn"); return false; }
    const List<World>& ws = g_gal.lvl->GetWorlds();
    for (size_t w = 0; w < ws.Size(); ++w)
    {
        const List<Instance>& is = ws[w].GetInstances();
        for (size_t i = 0; i < is.Size(); ++i)
        {
            GalInstance gi; gi.cls = is[i].GetEntityClassName().Buffer(); gi.pos = is[i].GetPosition();
            QuatToMatrix(is[i].GetRotation(), gi.m); gi.m[12] = gi.pos.m_X; gi.m[13] = gi.pos.m_Y; gi.m[14] = gi.pos.m_Z;
            g_gal.inst[is[i].GetName().Buffer()] = gi;
        }
    }
    g_gal.skyModel = GalModelFor("gal1_sky_dome");
    {

        const List<const Config*> cfgs = g_gal.lvl->GetConfigs(EConfigType::Lighting);
        const uint32_t hLight = LibSWBF2::FNV::Hash(String("light")), hColor = LibSWBF2::FNV::Hash(String("color")), hRange = LibSWBF2::FNV::Hash(String("range"));
        for (size_t c = 0; c < cfgs.Size(); ++c)
        {
            List<const Field*> fs = cfgs[c]->GetFields();
            for (size_t k = 0; k < fs.Size(); ++k)
            {
                if (fs[k]->GetNameHash() != hLight) continue;
                GalLight L{}; int type = 0; bool havePos = false;
                List<const Field*> sub = fs[k]->m_Scope.GetFields();
                for (size_t q = 0; q < sub.Size(); ++q)
                {
                    const uint32_t h = sub[q]->GetNameHash();
                    if (h == 0x934f4e0au && sub[q]->GetNumValues() >= 3) { L.pos = Vector3(sub[q]->GetFloat(0), sub[q]->GetFloat(1), -sub[q]->GetFloat(2)); havePos = true; }
                    else if (h == 0x5127f14du && sub[q]->GetNumValues() >= 1) type = (int)sub[q]->GetFloat(0);
                    else if (h == hColor && sub[q]->GetNumValues() >= 3) { L.r = sub[q]->GetFloat(0); L.g = sub[q]->GetFloat(1); L.b = sub[q]->GetFloat(2); }
                    else if (h == hRange && sub[q]->GetNumValues() >= 1) L.radius = sub[q]->GetFloat(0);
                }
                if (type == 2 && havePos && L.radius > 0.0f) g_gal.lights.push_back(L);
            }
        }
    }

    for (const auto& kv : g_gal.inst)
        if (kv.second.cls != "gal_prp_camera_pos" && kv.second.cls != "gal_prp_moncalamaricruiser" && kv.second.cls != "gal_prp_stardestroyer")
            GalModelForClass(kv.second.cls);
    for (int t = 1; t <= 2; ++t) if (!g_gc.fleetClass[t].empty()) GalModelForClass(g_gc.fleetClass[t]);
    GalSpawnEffects();
    g_gal.loaded = true;
    for (int k = 0; k < 16; ++k) g_gal.camM[k] = g_gal.target[k] = (k % 5 == 0) ? 1.0f : 0.0f;
    checkpointf("GALVIEW: gal1.lvl loaded in %.1f s - %u instances, %u models, %u omni lights", (sceKernelGetProcessTimeWide() - t0) / 1e6,
                (unsigned)g_gal.inst.size(), (unsigned)g_gal.models.size(), (unsigned)g_gal.lights.size());
    return true;
}
static void GalUnload()
{
    if (!g_gal.loaded) return;
    for (GalModel& gm : g_gal.models) for (SegmentData& sd : gm.md.segments) if (sd.texId) { glDeleteTextures(1, &sd.texId); sd.texId = 0; }
    g_gal.models.clear(); g_gal.modelOfClass.clear(); g_gal.inst.clear();
    if (g_gal.lvl) { Level::Destroy(g_gal.lvl); g_gal.lvl = nullptr; }
    g_gal = GalaxyView();
    checkpoint("GALVIEW: gal1.lvl released");
}

static bool GalEntityMatrix(const std::string& name, float out[16])
{
    auto it = g_gal.inst.find(name);
    if (it == g_gal.inst.end()) return false;
    memcpy(out, it->second.m, sizeof(float) * 16);
    return true;
}

static void GalCreateMatrix(float angle, const Vector3& axis, const Vector3& t, const float parent[16], float out[16])
{
    float local[16];
    const float al = GalLen(axis);
    if (al < 1e-6f) { for (int k = 0; k < 16; ++k) local[k] = (k % 5 == 0) ? 1.0f : 0.0f; }
    else
    {
        const Vector3 a = GalMul(axis, 1.0f / al);
        const Vector4 q(a.m_X * sinf(angle * 0.5f), a.m_Y * sinf(angle * 0.5f), a.m_Z * sinf(angle * 0.5f), cosf(angle * 0.5f));
        QuatToMatrix(q, local);
    }
    local[12] = t.m_X; local[13] = t.m_Y; local[14] = t.m_Z;
    for (int c = 0; c < 4; ++c) for (int r = 0; r < 4; ++r)
    { float s = 0.0f; for (int k = 0; k < 4; ++k) s += parent[k * 4 + r] * local[c * 4 + k]; out[c * 4 + r] = s; }
}

static bool GalPlanetMatrix(const std::string& p, int slot, float out[16])
{
    float m[16];
    if (!GalEntityMatrix(p, m)) return false;
    if (slot == 0) { memcpy(out, m, sizeof(m)); return true; }
    if (slot == 1) GalCreateMatrix(-2.25f, Vector3(0, 1, 0), Vector3(10, 4, -8), m, out);
    else if (slot == 2) GalCreateMatrix(2.25f, Vector3(0, 1, 0), Vector3(-10, 4, -8), m, out);
    else GalCreateMatrix(0.0f, Vector3(0, 0, 0), Vector3(0, 16, 0), m, out);
    return true;
}
static bool GalFleetModelMatrix(const std::string& p, int team, float out[16])
{
    if (GalEntityMatrix(p + "_fleet" + std::to_string(team), out)) return true;
    return GalPlanetMatrix(p, team, out);
}

static void GalDirectionMatrix(const Vector3& dir, const Vector3& pos, float m[16])
{
    const Vector3 d = GalNorm(dir);
    const Vector3 right = GalNorm(GalCross(Vector3(0, 1, 0), d));
    const Vector3 up = GalCross(d, right);
    m[0] = right.m_X; m[1] = right.m_Y; m[2] = right.m_Z; m[3] = 0;
    m[4] = up.m_X; m[5] = up.m_Y; m[6] = up.m_Z; m[7] = 0;
    m[8] = d.m_X; m[9] = d.m_Y; m[10] = d.m_Z; m[11] = 0;
    m[12] = pos.m_X; m[13] = pos.m_Y; m[14] = pos.m_Z; m[15] = 1;
}

static void GalMoveCameraTo(const std::string& name)
{
    float m[16];
    if (!GalEntityMatrix(name, m)) return;
    for (int k = 0; k < 3; ++k) { m[k] = -m[k]; m[8 + k] = -m[8 + k]; }
    memcpy(g_gal.target, m, sizeof(m));
    g_gal.moveRatio = 0.0f;
    g_gal.moveOld = g_gal.moveCur;
}
static void GalSetZoom(int level)
{
    GalaxyView& g = g_gal;
    const int oldDir = g.zoomDir;
    g.zoomDir = level - g.zoom; g.zoom = level;
    if (oldDir * g.zoomDir < 0) { g.zoomRatio = 1.0f - g.zoomRatio; g.zoomOldDir = g.zoomNewDir; g.zoomOldPos = g.zoomNewPos; }
    else { g.zoomRatio = 0.0f; g.zoomOldDir = GalRow(g.camM, 2); g.zoomOldPos = GalRow(g.camM, 3); }
}
static void GalSnap() { g_gal.moveRatio = 1.0f; g_gal.zoomRatio = 1.0f; }
static void GalCameraUpdate(float dt)
{
    GalaxyView& g = g_gal;
    g.moveRatio += dt * 2.0f;
    const Vector3 tpos = GalRow(g.target, 3);
    if (g.moveRatio < 1.0f) { const float t = 0.5f - cosf(g.moveRatio * 3.14159265f) * 0.5f; g.moveCur = GalAdd(g.moveOld, GalMul(GalSub(tpos, g.moveOld), t)); }
    else g.moveCur = tpos;
    if (g.zoom == 0) { g.zoomNewDir = GalNorm(g.offset[0]); g.zoomNewPos = g.offset[0]; }
    else if (g.zoom == 1) { g.zoomNewDir = GalNorm(g.offset[1]); g.zoomNewPos = GalAdd(g.offset[1], g.moveCur); }
    else { g.zoomNewDir = GalRow(g.target, 2); g.zoomNewPos = g.moveCur; }
    {
        const Vector3 ax = GalNorm(GalCross(Vector3(0, 1, 0), g.zoomNewDir));
        const float a = g.pitch[g.zoom], c = cosf(a), s = sinf(a);
        const Vector3 v = g.zoomNewDir;
        const float d = ax.m_X * v.m_X + ax.m_Y * v.m_Y + ax.m_Z * v.m_Z;
        g.zoomNewDir = GalAdd(GalAdd(GalMul(v, c), GalMul(GalCross(ax, v), s)), GalMul(ax, d * (1.0f - c)));
    }
    if (g.zoomRatio == 0.0f) g.zoomDist = GalLen(GalSub(g.zoomNewPos, g.zoomOldPos));
    g.zoomRatio += dt * 0.5f;
    if (g.zoomRatio < 1.0f)
    {
        const float t = 0.5f - cosf(g.zoomRatio * 3.14159265f) * 0.5f, dir = (float)g.zoomDir, tan = -(g.zoomDist * dir);
        const float t2 = t * t, t3 = t2 * t;
        const float h00 = 2 * t3 - 3 * t2 + 1, h10 = t3 - 2 * t2 + t, h01 = 3 * t2 - 2 * t3, h11 = t3 - t2;
        const Vector3 zd = GalAdd(GalAdd(GalMul(g.zoomOldDir, h00), GalMul(g.zoomOldDir, dir * h10)), GalAdd(GalMul(g.zoomNewDir, h01), GalMul(g.zoomNewDir, dir * h11)));
        const Vector3 zp = GalAdd(GalAdd(GalMul(g.zoomOldPos, h00), GalMul(g.zoomOldDir, tan * h10)), GalAdd(GalMul(g.zoomNewPos, h01), GalMul(g.zoomNewDir, tan * h11)));
        GalDirectionMatrix(zd, zp, g.camM);
    }
    else { GalDirectionMatrix(g.zoomNewDir, g.zoomNewPos, g.camM); g.zoomDir = 0; g.zoomRatio = 1.0f; }

    const int zoom = g.zoom, dirZ = g.zoomDir; const float ratio = g.zoomRatio;
    if (zoom == 2 || zoom - dirZ == 2)
    {
        if (dirZ > 0) g.renderAlpha = 0.5f + 0.5f * cosf(3.14159265f * ratio);
        else if (dirZ < 0) g.renderAlpha = 0.5f - 0.5f * cosf(3.14159265f * ratio);
        else g.renderAlpha = (zoom == 2) ? 0.0f : 1.0f;
    }
    else g.renderAlpha = 1.0f;
}
static bool GalFocus() { return g_gal.zoom == 2 || g_gal.zoom - g_gal.zoomDir == 2; }

static void GalSelect(const std::string& p)
{
    if (g_gal.selected == p) return;
    g_gal.selected = g_gal.next = p;
    GalMoveCameraTo(p);
}

static const float kGalFovX = 0.83775806f, kGalNear = 0.7f, kGalFar = 3000.0f;
static void GalViewProj(float view[16], float proj[16])
{
    const Vector3 r = GalRow(g_gal.camM, 0), u = GalRow(g_gal.camM, 1), d = GalRow(g_gal.camM, 2), p = GalRow(g_gal.camM, 3);

    view[0] = r.m_X; view[4] = r.m_Y; view[8] = r.m_Z;  view[12] = -(r.m_X * p.m_X + r.m_Y * p.m_Y + r.m_Z * p.m_Z);
    view[1] = u.m_X; view[5] = u.m_Y; view[9] = u.m_Z;  view[13] = -(u.m_X * p.m_X + u.m_Y * p.m_Y + u.m_Z * p.m_Z);
    view[2] = d.m_X; view[6] = d.m_Y; view[10] = d.m_Z; view[14] = -(d.m_X * p.m_X + d.m_Y * p.m_Y + d.m_Z * p.m_Z);
    view[3] = 0; view[7] = 0; view[11] = 0; view[15] = 1;
    const float tw = tanf(kGalFovX * 0.5f), th = tw * (float)SCREEN_H / (float)SCREEN_W;

    static int s_nearOld = -1;
    if (s_nearOld < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s_nearOld = strstr(b, "galnearold") ? 1 : 0; }
    const float zn = (!s_nearOld && GalFocus()) ? 0.05f : kGalNear;
    for (int k = 0; k < 16; ++k) proj[k] = 0.0f;
    proj[0] = 1.0f / tw; proj[5] = 1.0f / th;
    proj[10] = -(kGalFar + zn) / (kGalFar - zn); proj[11] = -1.0f;
    proj[14] = -2.0f * kGalFar * zn / (kGalFar - zn);
}

static bool GalScreenPos(const Vector3& w, float& sx, float& sy)
{
    float v[16], p[16]; GalViewProj(v, p);
    const float cx = v[0] * w.m_X + v[4] * w.m_Y + v[8] * w.m_Z + v[12];
    const float cy = v[1] * w.m_X + v[5] * w.m_Y + v[9] * w.m_Z + v[13];
    const float cz = v[2] * w.m_X + v[6] * w.m_Y + v[10] * w.m_Z + v[14];
    if (cz > -0.01f) return false;
    const float nx = (p[0] * cx) / -cz, ny = (p[5] * cy) / -cz;
    sx = (nx * 0.5f + 0.5f) * SCREEN_W; sy = (0.5f - ny * 0.5f) * SCREEN_H;
    return true;
}

static void GalLightSegment(const SegmentData& sd, const float m[16], const int* li, int nl, float alpha)
{
    std::vector<float>& col = g_gal.litColors;
    col.resize((size_t)sd.vCount * 4);
    for (uint32_t v = 0; v < sd.vCount; ++v)
    {
        const Vector3& p = sd.verts[v];
        const Vector3 wp(m[0] * p.m_X + m[4] * p.m_Y + m[8] * p.m_Z + m[12], m[1] * p.m_X + m[5] * p.m_Y + m[9] * p.m_Z + m[13], m[2] * p.m_X + m[6] * p.m_Y + m[10] * p.m_Z + m[14]);
        Vector3 n(0, 1, 0);
        if (sd.normals) { const Vector3& q = sd.normals[v]; n = GalNorm(Vector3(m[0] * q.m_X + m[4] * q.m_Y + m[8] * q.m_Z, m[1] * q.m_X + m[5] * q.m_Y + m[9] * q.m_Z, m[2] * q.m_X + m[6] * q.m_Y + m[10] * q.m_Z)); }
        float r = 0, g = 0, b = 0;
        for (int k = 0; k < nl; ++k)
        {
            const GalLight& L = g_gal.lights[(size_t)li[k]];
            const Vector3 d = GalSub(L.pos, wp);
            const float d2 = fmaxf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z, 1e-4f);
            const float f = 1.0f - fminf(1.0f, d2 / (L.radius * L.radius));
            const float ndl = (1.0f + (n.m_X * d.m_X + n.m_Y * d.m_Y + n.m_Z * d.m_Z) / sqrtf(d2)) * 0.5f;
            const float w = ndl * ndl * f * f * (255.0f / 128.0f);
            r += L.r * w; g += L.g * w; b += L.b * w;
        }
        col[(size_t)v * 4] = fminf(1.0f, r); col[(size_t)v * 4 + 1] = fminf(1.0f, g); col[(size_t)v * 4 + 2] = fminf(1.0f, b); col[(size_t)v * 4 + 3] = alpha;
    }
}
static void GalDrawModel(const GalModel& gm, const float m[16], float alpha, bool lit = true)
{
    if (!gm.ok || alpha <= 0.0f) return;
    int li[3] = { -1, -1, -1 }; int nl = 0;
    if (lit)
    {
        const Vector3 c(m[12], m[13], m[14]);
        float best[3] = { 1e30f, 1e30f, 1e30f };
        for (size_t i = 0; i < g_gal.lights.size(); ++i)
        {
            const GalLight& L = g_gal.lights[i];
            const float d = GalLen(GalSub(L.pos, c));
            if (d > L.radius + gm.md.boundRadius) continue;
            for (int k = 0; k < 3; ++k) if (d < best[k]) { for (int j = 2; j > k; --j) { best[j] = best[j - 1]; li[j] = li[j - 1]; } best[k] = d; li[k] = (int)i; break; }
        }
        for (int k = 0; k < 3; ++k) if (li[k] >= 0) nl = k + 1;
    }
    glPushMatrix(); glMultMatrixf(m);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    for (const SegmentData& sd : gm.md.segments)
    {
        if (sd.verts == nullptr || sd.indices == nullptr || sd.iCount < 3 || sd.uvs == nullptr) continue;
        const bool add = gm.additiveTex.count(sd.texName) != 0;
        const bool blend = add || sd.transparent || alpha < 0.999f;
        if (sd.doubleSided) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); }
        if (blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, add ? GL_ONE : GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        else { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
        if (sd.texId) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sd.texId); } else glDisable(GL_TEXTURE_2D);
        glMatrixMode(GL_TEXTURE); glLoadIdentity();
        if (sd.scrolling) glTranslatef(sd.scrollU * g_gal.clock, sd.scrollV * g_gal.clock, 0.0f);
        glMatrixMode(GL_MODELVIEW);
        const bool litSeg = lit && !sd.glow && !add;
        if (litSeg && g_gal.litCache.find(GalLitKey(m, &sd)) == g_gal.litCache.end()) GalLightSegment(sd, m, li, nl, alpha);
        else glColor4f(1.0f, 1.0f, 1.0f, alpha);
        {
            static std::set<std::string> s_logged;
            if (s_logged.insert(gm.md.debugName + "/" + sd.texName).second)
                checkpointf("GALVIEW draw %s seg \"%s\": lit %d lights %d normals %d glow %d add %d verts %u col0 %.2f %.2f %.2f radius %.1f",
                            gm.md.debugName.c_str(), sd.texName.c_str(), (int)litSeg, nl, sd.normals != nullptr, (int)sd.glow, (int)add, sd.vCount,
                            litSeg && !g_gal.litColors.empty() ? g_gal.litColors[0] : -1.0f, litSeg && !g_gal.litColors.empty() ? g_gal.litColors[1] : -1.0f,
                            litSeg && !g_gal.litColors.empty() ? g_gal.litColors[2] : -1.0f, gm.md.boundRadius);
        }
        if (litSeg)
        {

            GalLitCache& lc = g_gal.litCache[GalLitKey(m, &sd)];
            if (lc.verts.empty())
            {
                const std::vector<float>& c = g_gal.litColors;
                auto vtx = [&](uint16_t k) {
                    if (k >= sd.vCount) return;
                    FxVert fv; fv.x = sd.verts[k].m_X; fv.y = sd.verts[k].m_Y; fv.z = sd.verts[k].m_Z; fv.u = sd.uvs[k].m_X; fv.v = sd.uvs[k].m_Y;
                    fv.r = (uint8_t)(c[(size_t)k * 4] * 255.0f); fv.g = (uint8_t)(c[(size_t)k * 4 + 1] * 255.0f); fv.b = (uint8_t)(c[(size_t)k * 4 + 2] * 255.0f); fv.a = 255;
                    lc.verts.push_back(fv);
                };
                if (sd.glMode == GL_TRIANGLE_STRIP)
                    for (uint32_t i = 0; i + 2 < sd.iCount; ++i)
                    {
                        const uint16_t a = sd.indices[i], b = sd.indices[i + 1], d = sd.indices[i + 2];
                        if (a == b || b == d || a == d) continue;
                        if (i & 1) { vtx(b); vtx(a); vtx(d); } else { vtx(a); vtx(b); vtx(d); }
                    }
                else for (uint32_t i = 0; i + 2 < sd.iCount; i += 3) { vtx(sd.indices[i]); vtx(sd.indices[i + 1]); vtx(sd.indices[i + 2]); }
                lc.alpha = 255;
            }
            const uint8_t a8 = (uint8_t)(fminf(1.0f, fmaxf(0.0f, alpha)) * 255.0f);
            if (lc.alpha != a8) { for (FxVert& fv : lc.verts) fv.a = a8; lc.alpha = a8; }
            if (!lc.verts.empty())
            {
                glEnableClientState(GL_COLOR_ARRAY);
                const FxVert* v0 = lc.verts.data();
                glVertexPointer(3, GL_FLOAT, sizeof(FxVert), &v0->x);
                glTexCoordPointer(2, GL_FLOAT, sizeof(FxVert), &v0->u);
                glColorPointer(4, GL_UNSIGNED_BYTE, sizeof(FxVert), &v0->r);
                glDrawArrays(GL_TRIANGLES, 0, (GLsizei)lc.verts.size());
                glDisableClientState(GL_COLOR_ARRAY);
            }
        }
        else
        {
            glVertexPointer(3, GL_FLOAT, 0, sd.verts);
            glTexCoordPointer(2, GL_FLOAT, 0, sd.uvs);
            glDrawElements(sd.glMode, (GLsizei)sd.iCount, GL_UNSIGNED_SHORT, sd.indices);
        }
    }
    glMatrixMode(GL_TEXTURE); glLoadIdentity(); glMatrixMode(GL_MODELVIEW);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE);
    glPopMatrix();
}
static void GalDrawInstance(const std::string& name, float alpha, bool lit = true)
{
    auto it = g_gal.inst.find(name);
    if (it == g_gal.inst.end() || g_gc.deletedEntities.count(name)) return;
    const int mi = GalModelForClass(it->second.cls);
    if (mi >= 0) GalDrawModel(g_gal.models[(size_t)mi], it->second.m, alpha, lit);
}

static void GalParticle(const Vector3& p, GLuint tex, float width, float r, float g, float b, float a)
{
    if (tex == 0 || a <= 0.0f) return;
    const Vector3 R = GalRow(g_gal.camM, 0), U = GalRow(g_gal.camM, 1);

    const float h = width;
    const Vector3 rx = GalMul(R, h), uy = GalMul(U, h);
    const float v[12] = { p.m_X - rx.m_X - uy.m_X, p.m_Y - rx.m_Y - uy.m_Y, p.m_Z - rx.m_Z - uy.m_Z,
                          p.m_X + rx.m_X - uy.m_X, p.m_Y + rx.m_Y - uy.m_Y, p.m_Z + rx.m_Z - uy.m_Z,
                          p.m_X + rx.m_X + uy.m_X, p.m_Y + rx.m_Y + uy.m_Y, p.m_Z + rx.m_Z + uy.m_Z,
                          p.m_X - rx.m_X + uy.m_X, p.m_Y - rx.m_Y + uy.m_Y, p.m_Z - rx.m_Z + uy.m_Z };
    static const float uv[8] = { 0, 1, 1, 1, 1, 0, 0, 0 };
    glBindTexture(GL_TEXTURE_2D, tex);
    glColor4f(r / 255.0f, g / 255.0f, b / 255.0f, a / 255.0f);
    glVertexPointer(3, GL_FLOAT, 0, v); glTexCoordPointer(2, GL_FLOAT, 0, uv);
    glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
}

static void GalBeam(const Vector3& a, const Vector3& b, GLuint tex, float width, float r, float g, float bl, float al, float shift, float rep)
{

    if (tex == 0 || al <= 0.0f) return;
    const Vector3 eye = GalRow(g_gal.camM, 3);
    const Vector3 dir = GalNorm(GalSub(b, a));
    std::vector<Vector3> pts; std::vector<float> us;
    if (rep > 1.0f) { pts = { a, b }; us = { shift, rep + shift }; }
    else { pts = { GalSub(a, GalMul(dir, width)), a, b, GalAdd(b, GalMul(dir, width)) }; us = { 0.0f, 0.25f, 0.75f, 1.0f }; }
    std::vector<float> v, uv;
    for (size_t i = 0; i < pts.size(); ++i)
    {
        const Vector3 side = GalMul(GalNorm(GalCross(dir, GalSub(eye, pts[i]))), width);
        const Vector3 p0 = GalSub(pts[i], side), p1 = GalAdd(pts[i], side);
        v.insert(v.end(), { p0.m_X, p0.m_Y, p0.m_Z, p1.m_X, p1.m_Y, p1.m_Z });
        uv.insert(uv.end(), { us[i], 0.0f, us[i], 1.0f });
    }
    glBindTexture(GL_TEXTURE_2D, tex);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glColor4f(r / 255.0f, g / 255.0f, bl / 255.0f, al / 255.0f);
    glVertexPointer(3, GL_FLOAT, 0, v.data()); glTexCoordPointer(2, GL_FLOAT, 0, uv.data());
    glDrawArrays(GL_TRIANGLE_STRIP, 0, (GLsizei)pts.size() * 2);
}

static void GalTeamColor(int team, float& r, float& g, float& b)
{
    if (team <= 0) { r = g = b = 255; return; }
    if (team == g_gc.humanTeam) { r = 32; g = 96; b = 255; } else { r = 255; g = 32; b = 32; }
}

static void GalFlareVert(std::vector<float>& v, std::vector<uint8_t>& c, float x, float y, float z, uint8_t r, uint8_t g, uint8_t b, uint8_t a)
{
    v.push_back(x); v.push_back(y); v.push_back(z);
    c.push_back(r); c.push_back(g); c.push_back(b); c.push_back(a);
}
static void GalDrawFlares(float dt, const float view[16], float alpha)
{
    if (g_gal.flares.empty() || alpha <= 0.0f) return;
    static std::vector<float> v; static std::vector<uint8_t> c; v.clear(); c.clear();
    std::vector<std::pair<size_t, size_t>> strips;
    for (const GalaxyView::Flare& f : g_gal.flares)
    {
        const float* m = view;
        const float px = m[0] * f.pos[0] + m[4] * f.pos[1] + m[8] * f.pos[2] + m[12];
        const float py = m[1] * f.pos[0] + m[5] * f.pos[1] + m[9] * f.pos[2] + m[13];
        const float pz = m[2] * f.pos[0] + m[6] * f.pos[1] + m[10] * f.pos[2] + m[14];
        if (pz > -0.7f) continue;
        const uint8_t fa = (uint8_t)(f.a * alpha);
        const float angle = (py * 2.0f * 3.1415901f + px * 3.1415901f) / pz + f.size * 1.0472f + f.rot;
        const float s0 = sinf(angle), c0 = cosf(angle), s1 = sinf(1.0472f - angle), c1 = cosf(1.0472f - angle);
        const float size = f.size * 2.0f, size2 = size * 2.0f, size35 = size * 3.5f;
        const float V[6][2] = {
            { c0 * size, s0 * size2 },
            { (c0 * -0.5f - s0 * 0.866f) * size, (c0 * 0.866f - s0 * 0.5f) * size2 },
            { (c0 * -0.5f - s0 * -0.866f) * size, (s0 * -0.5f - c0 * 0.866f) * size2 },
            { c1 * size35, s1 * size },
            { (c1 * -0.5f - s1 * 0.866f) * size35, (c1 * 0.866f - s1 * 0.5f) * size },
            { (c1 * -0.5f - s1 * -0.866f) * size35, (s1 * -0.5f - c1 * 0.866f) * size } };

        const int order[14] = { 0, 0, 1, -1, 2, 0, 0, 3, 3, 4, -1, 5, 3, 3 };
        size_t start = v.size() / 3;
        for (int i = 0; i < 14; ++i)
        {
            if (order[i] < 0) GalFlareVert(v, c, px, py, pz, f.r, f.g, f.b, fa);
            else GalFlareVert(v, c, px + V[order[i]][0], py + V[order[i]][1], pz, 0, 0, 0, 0);
        }
        strips.push_back({ start, 14 });

        const float r0 = 0.0f, r1 = f.size, r2 = f.size * 4.0f;
        const uint8_t ha = (uint8_t)(fa >> 1);
        start = v.size() / 3;
        for (int i = 0; i <= 12; ++i)
        {
            const float a2 = (float)i * 6.2831855f / 12.0f + angle, ca = cosf(a2), sa = sinf(a2);
            GalFlareVert(v, c, px + ca * r0, py + sa * r0, pz, f.r, f.g, f.b, fa);
            GalFlareVert(v, c, px + ca * r1, py + sa * r1, pz, f.r, f.g, f.b, ha);
        }
        strips.push_back({ start, 26 });
        start = v.size() / 3;
        for (int i = 0; i <= 12; ++i)
        {
            const float a2 = (float)i * 6.2831855f / 12.0f + angle, ca = cosf(a2), sa = sinf(a2);
            GalFlareVert(v, c, px + ca * r1, py + sa * r1, pz, f.r, f.g, f.b, ha);
            GalFlareVert(v, c, px + ca * r2, py + sa * r2, pz, f.r, f.g, f.b, 0);
        }
        strips.push_back({ start, 26 });
    }
    if (strips.empty()) return;

    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadIdentity();
    glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
    glDisable(GL_CULL_FACE); glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST); glDisable(GL_TEXTURE_2D);
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glVertexPointer(3, GL_FLOAT, 0, v.data());
    glColorPointer(4, GL_UNSIGNED_BYTE, 0, c.data());
    for (const auto& st : strips) glDrawArrays(GL_TRIANGLE_STRIP, (GLint)st.first, (GLsizei)st.second);
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND);
    glPopMatrix();
    glColor4f(1, 1, 1, 1);
    static float s_log = 0.0f; s_log += dt;
    if (s_log > 5.0f) { s_log = 0.0f; checkpointf("GALFX: %u flares drawn of %u (alpha %.2f)", (unsigned)strips.size() / 3, (unsigned)g_gal.flares.size(), alpha); }
}
static void GalDrawBody(float dt);

static void GalDraw(float dt)
{
    if (!g_gal.loaded) return;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    GalDrawBody(dt);
    static double s_sum = 0, s_max = 0, s_dt = 0; static int s_n = 0;
    const double ms = (sceKernelGetProcessTimeWide() - t0) / 1000.0;
    s_sum += ms; s_max = ms > s_max ? ms : s_max; s_dt += dt; ++s_n;
    if (s_dt >= 5.0) { checkpointf("GALPERF: draw %.1f ms avg, %.1f max over %d frames (%.1f fps), zoom %d, lit cache %u", s_sum / s_n, s_max, s_n, s_n / s_dt, g_gal.zoom, (unsigned)g_gal.litCache.size()); s_sum = s_max = s_dt = 0; s_n = 0; }
}
static void GalDrawBody(float dt)
{
    GalaxyView& gv = g_gal;
    gv.clock += dt;
    GalCameraUpdate(dt);
    const float alpha = gv.renderAlpha;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    float view[16], proj[16]; GalViewProj(view, proj);
    glMatrixMode(GL_PROJECTION); glPushMatrix(); glLoadMatrixf(proj);
    glMatrixMode(GL_MODELVIEW); glPushMatrix(); glLoadMatrixf(view);
    glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST);

    if (gv.skyModel >= 0)
    {
        glDisable(GL_DEPTH_TEST); glDepthMask(GL_FALSE);
        float sm[16]; for (int k = 0; k < 16; ++k) sm[k] = (k % 5 == 0) ? 1.0f : 0.0f;
        const Vector3 e = GalRow(gv.camM, 3); sm[12] = e.m_X; sm[13] = e.m_Y; sm[14] = e.m_Z;
        GalModel& sky = gv.models[(size_t)gv.skyModel];
        for (SegmentData& sd : sky.md.segments) sd.doubleSided = true;
        GalDrawModel(sky, sm, 1.0f, false);
    }
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);

    if (alpha > 0.0f) GalDrawInstance("gal_prp_galaxy", alpha, false);
    const bool focus = GalFocus();
    for (const auto& kv : g_gc.planetTeam)
    {
        const std::string& p = kv.first;
        if (alpha > 0.0f && p != "pol" && p != "dea") GalDrawInstance(p + "_system", alpha);
        if (focus && p == gv.selected) GalDrawInstance(p, 1.0f);
    }
    if (focus)
        for (const auto& f : g_gc.planetFleet)
            if (f.first == gv.selected)
                for (int t = 1; t <= 2; ++t)
                    if (f.second == t || f.second == 0)
                    {
                        float fm[16]; const int mi = GalModelForClass(g_gc.fleetClass[t]);
                        if (mi >= 0 && GalFleetModelMatrix(f.first, t, fm)) GalDrawModel(gv.models[(size_t)mi], fm, 1.0f);
                    }

    glDisable(GL_CULL_FACE); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); glDisable(GL_DEPTH_TEST);
    glEnable(GL_TEXTURE_2D);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    if (alpha > 0.0f)
    {

        const GLuint lane = LvlTex("lane_selected");
        for (const auto& d : g_gc.dest)
            for (const std::string& p2 : d.second)
            {
                const std::string& p1 = d.first;
                if (!(p1 < p2)) continue;
                float m1[16], m2[16];
                if (!GalPlanetMatrix(p1, 0, m1) || !GalPlanetMatrix(p2, 0, m2)) continue;
                float a = 32, shift = 0, rep = 1;
                if (p1 == gv.selected || p2 == gv.selected)
                {
                    a = 200;
                    if (gv.selected != gv.next && (p1 == gv.next || p2 == gv.next))
                    {
                        a = 255;
                        shift = (p1 == gv.next ? 2.0f : -2.0f) * gv.clock; shift -= floorf(shift); rep = 8;
                    }
                }
                GalBeam(GalRow(m1, 3), GalRow(m2, 3), lane, 1.0f, 255, 255, 255, a * alpha, shift, rep);
            }

        const GLuint halo = LvlTex("planetgraphic_halo"), cursor = LvlTex("planetgraphic_cursor"), flare = LvlTex("star_flare");
        for (const auto& d : g_gc.dest)
        {
            const std::string& p = d.first;
            float m[16]; if (!GalPlanetMatrix(p, 0, m)) continue;
            const Vector3 pos = GalRow(m, 3);
            const int team = g_gc.planetTeam.count(p) ? g_gc.planetTeam.at(p) : 0;
            float r, g, b; GalTeamColor(team, r, g, b);
            if (team != 0) GalParticle(pos, halo, 75, r, g, b, 20 * alpha); else GalParticle(pos, halo, 3, r, g, b, 192 * alpha);
            if (p == gv.selected)
            {
                float s = gv.clock - floorf(gv.clock);
                GalParticle(pos, cursor, 14 * s + 4, r, g, b, 224 * (1 - s * s) * alpha);
            }
            if (team != 0)
            {
                const bool base = (p == g_gc.planetBase[team]);
                const float size = base ? 24.0f : 16.0f;
                GalParticle(pos, flare, size, r, g, b, 128 * alpha);
                GalParticle(pos, flare, size * 0.5f, 255, 255, 255, 255 * alpha);
                if (base)
                {
                    float sm[16];
                    if (GalPlanetMatrix(p, 3, sm)) GalParticle(GalRow(sm, 3), LvlTex(("seal_" + g_gc.teamCode[team]).c_str()), 12, r, g, b, 192 * alpha);
                }
            }
        }

        for (const auto& f : g_gc.planetFleet)
            for (int t = 1; t <= 2; ++t)
            {
                if (!(f.second == t || f.second == 0)) continue;
                float m[16]; if (!GalPlanetMatrix(f.first, t, m)) continue;
                float r, g, b; GalTeamColor(t, r, g, b);
                if (f.first == gv.selected && t == g_gc.humanTeam && gv.fleetSelected)
                {
                    const float sc = 0.6f + 0.4f * sinf(2.0f * 3.14159265f * gv.clock), wh = 255 * (1 - sc);
                    r = r * sc + wh; g = g * sc + wh; b = b * sc + wh;
                }
                const std::string& code = g_gc.teamCode[t];
                GalParticle(GalRow(m, 3), LvlTex((code + "_fleet_normal_stroke").c_str()), 16, r, g, b, 255 * alpha);
                GalParticle(GalRow(m, 3), LvlTex((code + "_fleet_normal_icon").c_str()), 16, 255, 255, 255, 255 * alpha);
            }

        {
            const int me = g_gc.humanTeam;
            std::string at;
            if (gv.fleetSelected && gv.next != gv.selected) at = gv.next;
            else if (!gv.fleetSelected && gv.buildHere) at = gv.selected;
            float m[16];
            if (!at.empty() && GalPlanetMatrix(at, me, m))
            {
                float r, g, b; GalTeamColor(me, r, g, b);
                const float sc = 0.6f + 0.4f * sinf(2.0f * 3.14159265f * gv.clock);
                GalParticle(GalRow(m, 3), LvlTex((g_gc.teamCode[me] + "_fleet_normal_stroke").c_str()), 16, r * sc, g * sc, b * sc, 255 * alpha);
            }
        }
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    glDepthMask(GL_TRUE); glEnable(GL_DEPTH_TEST); glDisable(GL_BLEND); glDisable(GL_TEXTURE_2D);
    GalDrawFlares(dt, view, alpha);
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glColor4f(1, 1, 1, 1);
}

static std::string GalStickPick(float sx, float sy, bool fleetSelected)
{
    const std::string& from = g_gal.selected;
    float m0[16]; if (!GalPlanetMatrix(from, 0, m0)) return std::string();
    float x0, y0; if (!GalScreenPos(GalRow(m0, 3), x0, y0)) return std::string();
    auto d = g_gc.dest.find(from); if (d == g_gc.dest.end()) return std::string();
    std::string best; float bestScore = 0.0f;
    for (const std::string& p : d->second)
    {
        if (fleetSelected) { auto f = g_gc.planetFleet.find(p); if (f != g_gc.planetFleet.end() && f->second == g_gc.humanTeam) continue; }
        float m[16], x1, y1; if (!GalPlanetMatrix(p, 0, m) || !GalScreenPos(GalRow(m, 3), x1, y1)) continue;
        float dx = x1 - x0, dy = y1 - y0; const float l = sqrtf(dx * dx + dy * dy); if (l < 1e-3f) continue;
        dx /= l; dy /= l;
        const float score = dx * sx + dy * sy;
        if (score > bestScore) { bestScore = score; best = p; }
    }
    return best;
}
