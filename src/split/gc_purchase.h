
static const float kBuyFrontDepth = 0.004f, kBuyBackR = 2.0f, kBuyFrontR = 3.0f, kBuyZOff = 5.6f, kBuySpacing = 0.5f;
static const float kBuyAnimTime = 0.5f, kBuyRotateTime = 0.3f, kBuyBlendTime = 0.7f;
static const float kTechRadius = 25.0f, kTechRadiusSel = 29.0f, kTechSelTime = 0.6f, kTechSpacing = 0.25f, kTechY = -2.0f, kTechZ = -55.0f;
static const float kTechUseSpacing = 5.75f, kTechUseX = -2.0f * 5.75f, kTechUseY = 4.5f, kTechUseZ = -35.0f, kTechUseDepth = 0.015f;
static const float kTechCursorZ = -35.0f + 0.1f, kTechCursorZSel = -35.0f + 1.0f, kTechDepth = 0.010f, kTechRotShort = 0.5f;

struct GcInterp
{
    float start = 0, finish = 0, time = 0, timer = 0, x = 0;
    void Set(float s, float f, float t) { start = s; finish = f; time = t; timer = t; x = s; if (t <= 0.0f) x = f; }
    void Update(float dt)
    {
        if (timer > 0.0f) { const float t = timer / time, b = t * t * (3.0f - 2.0f * t); x = finish * (1.0f - b) + start * b; timer -= dt; if (timer < 0.0f) timer = 0.0f; }
        else x = finish;
    }
    bool Done() const { return timer <= 0.0f; }
};

struct GcBuyClip { const AnimationBank* bank = nullptr; CRCChecksum crc = 0; uint32_t frames = 0; };
struct GcBuyUnitItem
{
    std::string type, key;
    float originalA = 0.0f;
    GcInterp radius;
    bool ok = false;
    ModelData body; int weapon = -1;
    GcBuyClip base, upper;
    GcBuyClip queueBase, queueUpper;
    bool looping = true, haveQueue = false;
    float t = 0.0f;
    List<Bone> blend; float blendLeft = 0.0f;
    BoneWorldTransform hp; bool hpOk = false;
};
struct GcBuyState
{
    bool loaded = false; std::string side;
    std::vector<Level*> lvls;
    std::vector<GcBuyUnitItem> units;
    std::vector<std::pair<std::string, ModelData>> weapons;
    std::map<std::string, int> cards;
    int kind = 0;
    std::string lastTag;
    int selected = 0;
    float offsetA = 0.0f; GcInterp carousel;
    std::vector<GcInterp> techRadius;
    bool focusUsing = false; int cursorPos = 1, cursorIndex = 0; GcInterp cursorZ; GcInterp hilite; float hiliteDir = 1.0f;
    float stickX = 0.0f; bool stickHeld = false;
};
static GcBuyState g_buy;

static bool g_buyOldDraw = false, g_buyTime = false, g_buyPair = false;
static std::vector<uint8_t> g_buyCol;
static double g_buyDrawSum = 0, g_buyDrawMax = 0, g_buyFrameSum = 0, g_buyAnimSum = 0, g_buyModelSum = 0;
static int g_buyDrawN = 0, g_buyDrawModels = 0;
static unsigned g_buyDrawVerts = 0;

static Model* GcBuyFindModel(const std::string& name)
{
    for (Level* l : g_buy.lvls) if (l) if (const Model* m = l->GetModel(String(name.c_str()))) return const_cast<Model*>(m);
    return nullptr;
}
static GcBuyClip GcBuyFindClip(const std::vector<std::string>& banks, const std::string& name)
{
    GcBuyClip c;
    if (name.empty()) return c;
    const CRCChecksum crc = CRC::CalcLowerCRC(name.c_str());
    for (const std::string& b : banks)
        for (Level* l : g_buy.lvls)
        {
            if (!l) continue;
            const AnimationBank* bank = l->GetAnimationBank(String(b.c_str()));
            uint32_t frames = 0, bones = 0;
            if (bank && bank->GetAnimationMetadata(crc, frames, bones) && frames > 0) { c.bank = bank; c.crc = crc; c.frames = frames; return c; }
        }
    return c;
}
static void GcBuyUnload()
{
    for (GcBuyUnitItem& u : g_buy.units) for (SegmentData& sd : u.body.segments) if (sd.texId) { glDeleteTextures(1, &sd.texId); sd.texId = 0; }
    for (auto& w : g_buy.weapons) for (SegmentData& sd : w.second.segments) if (sd.texId) { glDeleteTextures(1, &sd.texId); sd.texId = 0; }
    for (Level* l : g_buy.lvls) if (l) Level::Destroy(l);
    g_buy = GcBuyState();
}
static void GcBuyLoad()
{
    const std::string side = g_gc.teamCode[g_gc.humanTeam];
    if (g_buy.loaded && g_buy.side == side) return;
    GcBuyUnload();
    g_buy.side = side; g_buy.loaded = true;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    std::string file = g_gcCatalog.sideFile.count(side) ? g_gcCatalog.sideFile[side] : ("side\\" + side + "shell.lvl");
    for (char& ch : file) if (ch == '\\') ch = '/';
    for (const std::string& f : { file, std::string("inshell.lvl") })
    {
        Level* l = nullptr;
        try { l = Level::FromFile(String((std::string(GAME_DATA_ROOT) + f).c_str())); } catch (...) { l = nullptr; }
        if (l == nullptr) checkpointf("GCBUY: %s could not be opened", f.c_str());
        g_buy.lvls.push_back(l);
    }
    unsigned bodies = 0, clips = 0;
    float a = 0.0f;
    for (const std::string& type : g_gcCatalog.unitTypes)
    {
        a += kBuySpacing;
        GcBuyUnitItem u; u.type = type; u.key = side + "." + type; u.originalA = a;
        u.radius.Set(kBuyBackR, kBuyBackR, 0.0f);
        auto lk = g_gcCatalog.unitLook.find(u.key);
        if (lk != g_gcCatalog.unitLook.end())
            if (Model* m = GcBuyFindModel(lk->second.body))
            {
                BuildModelData(*m, u.body);
                u.body.debugName = lk->second.body;
                GalUploadModelTextures(u.body);
                u.ok = !u.body.segments.empty();
                if (u.ok) ++bodies;
                if (!lk->second.weapon.empty())
                {
                    int wi = -1;
                    for (size_t k = 0; k < g_buy.weapons.size(); ++k) if (g_buy.weapons[k].first == lk->second.weapon) wi = (int)k;
                    if (wi < 0)
                        if (Model* wm = GcBuyFindModel(lk->second.weapon))
                        {
                            g_buy.weapons.push_back({ lk->second.weapon, ModelData() });
                            BuildModelData(*wm, g_buy.weapons.back().second);
                            GalUploadModelTextures(g_buy.weapons.back().second);
                            wi = (int)g_buy.weapons.size() - 1;
                        }
                    u.weapon = wi;
                }
                u.base = GcBuyFindClip(lk->second.banks, lk->second.unselLower);
                if (lk->second.unselUpper != lk->second.unselLower) u.upper = GcBuyFindClip(lk->second.banks, lk->second.unselUpper);
                u.looping = !lk->second.oneshot;
                if (u.base.bank) { ++clips; u.t = (float)(g_gcRnd = g_gcRnd * 1103515245u + 12345u) / 4294967296.0f * (float)u.base.frames / 30.0f; }
                if (u.base.bank && u.body.bindBones.Size() > 0) { u.body.isAnimated = true; u.body.animBank = u.base.bank; u.body.animCRC = u.base.crc; }
            }
        g_buy.units.push_back(std::move(u));
    }
    for (const GcTech& t : g_gcCatalog.techs) { const int mi = GalModelFor(t.mesh); if (mi >= 0) g_buy.cards[t.mesh] = mi; }
    { const int e = GalModelFor("gal_shell_empty"); if (e >= 0) g_buy.cards["gal_shell_empty"] = e; }
    checkpointf("GCBUY: side %s loaded in %.1f s - %u of %u unit bodies, %u with their clip, %u weapons, %u cards", side.c_str(),
                (sceKernelGetProcessTimeWide() - t0) / 1e6, bodies, (unsigned)g_buy.units.size(), clips, (unsigned)g_buy.weapons.size(), (unsigned)g_buy.cards.size());
}

static void GcBuyPreload() { if (g_gal.loaded) GcBuyLoad(); }

static void GcBuySetAnim(GcBuyUnitItem& u, const std::string& lower, const std::string& upperName, bool blend)
{
    auto lk = g_gcCatalog.unitLook.find(u.key);
    if (lk == g_gcCatalog.unitLook.end()) return;
    const GcBuyClip b = GcBuyFindClip(lk->second.banks, lower);
    if (!b.bank) return;
    u.base = b; u.upper = (upperName != lower) ? GcBuyFindClip(lk->second.banks, upperName) : GcBuyClip();
    u.t = 0.0f; u.haveQueue = false;
    u.blendLeft = blend ? kBuyBlendTime : 0.0f;
}
static void GcBuyTickAnim(GcBuyUnitItem& u, float dt)
{
    if (!u.ok || !u.body.isAnimated || !u.base.bank) return;
    u.t += dt;
    float f = u.t * 30.0f;
    const float len = (float)u.base.frames;
    if (f >= len - 1.0f)
    {
        if (u.haveQueue && u.queueBase.bank) { u.base = u.queueBase; u.upper = u.queueUpper; u.haveQueue = false; u.looping = true; u.t = 0.0f; f = 0.0f; }
        else if (u.looping) { u.t = fmodf(u.t, (len - 1.0f) / 30.0f); f = u.t * 30.0f; }
        else f = len - 1.0f;
    }
    u.body.animBank = u.base.bank; u.body.animCRC = u.base.crc; u.body.animFrameCount = u.base.frames;
    float w = 1.0f;
    if (u.blendLeft > 0.0f) { w = fminf(1.0f, dt / u.blendLeft); u.blendLeft -= dt; }
    float uf = f;
    if (u.upper.bank) uf = fmodf(u.t * 30.0f, (float)std::max(1u, u.upper.frames - 1));
    u.hpOk = false;
    UpdateAnimatedModelBlended(u.body, f, u.blend, w, HP_WEAPONS_BONE_CRC, &u.hp, &u.hpOk, u.upper.bank, u.upper.crc, uf);
}

static void GcBuyProjection(float& W, float& H)
{
    W = 640.0f; H = 640.0f * (float)SCREEN_H / (float)SCREEN_W;
    const float sfWidth = 1.7320508f * (2.0f / 3.0f), t = 0.5f * sfWidth;
    glMatrixMode(GL_PROJECTION); glLoadIdentity(); glFrustum(-t, t, -t * H / W, t * H / W, 1.0, 10000.0);
    glMatrixMode(GL_MODELVIEW); glLoadIdentity();
}
static Vector3 GcBuyGroupPos(float sx, float sy, float depth)
{
    const float W = 640.0f, H = 640.0f * (float)SCREEN_H / (float)SCREEN_W, fDepth = W / (1.7320508f * (2.0f / 3.0f));
    return Vector3((sx - 0.5f) * W * depth, (0.5f - sy) * H * depth, -fDepth * depth);
}
static void GcBuyDrawModelImm(const ModelData& md, const float m[16], float bright, float alpha)
{
    const float L[3] = { 0.0f, 0.70710678f, 0.70710678f };
    ++g_buyDrawModels;
    glPushMatrix(); glMultMatrixf(m);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
    for (const SegmentData& sd : md.segments)
    {
        if (sd.verts == nullptr || sd.indices == nullptr || sd.iCount < 3 || sd.uvs == nullptr) continue;
        const bool blend = sd.transparent || alpha < 0.999f;
        if (sd.doubleSided) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); }
        if (blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        else { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
        if (sd.texId) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sd.texId); } else glDisable(GL_TEXTURE_2D);
        auto vtx = [&](uint16_t k) {
            if (k >= sd.vCount) return;
            float l = 1.0f;
            if (sd.normals && !sd.glow)
            {
                const Vector3& n = sd.normals[k];
                const float wx = m[0] * n.m_X + m[4] * n.m_Y + m[8] * n.m_Z, wy = m[1] * n.m_X + m[5] * n.m_Y + m[9] * n.m_Z, wz = m[2] * n.m_X + m[6] * n.m_Y + m[10] * n.m_Z;
                const float nl = sqrtf(wx * wx + wy * wy + wz * wz) + 1e-6f;
                l = fminf(1.0f, 0.25f + fmaxf(0.0f, (wx * L[0] + wy * L[1] + wz * L[2]) / nl));
            }
            const float c = l * bright;
            glColor4f(c, c, c, alpha);
            glTexCoord2f(sd.uvs[k].m_X, sd.uvs[k].m_Y);
            glVertex3f(sd.verts[k].m_X, sd.verts[k].m_Y, sd.verts[k].m_Z);
            ++g_buyDrawVerts;
        };
        glBegin(GL_TRIANGLES);
        if (sd.glMode == GL_TRIANGLE_STRIP)
            for (uint32_t i = 0; i + 2 < sd.iCount; ++i)
            {
                const uint16_t a = sd.indices[i], b = sd.indices[i + 1], d = sd.indices[i + 2];
                if (a == b || b == d || a == d) continue;
                if (i & 1) { vtx(b); vtx(a); vtx(d); } else { vtx(a); vtx(b); vtx(d); }
            }
        else
            for (uint32_t i = 0; i + 2 < sd.iCount; i += 3) { vtx(sd.indices[i]); vtx(sd.indices[i + 1]); vtx(sd.indices[i + 2]); }
        glEnd();
    }
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glPopMatrix();
}
static void GcBuyDrawModelBatch(const ModelData& md, const float m[16], float bright, float alpha)
{
    const float L[3] = { 0.0f, 0.70710678f, 0.70710678f };
    ++g_buyDrawModels;
    const float m0 = m[0], m1 = m[1], m2 = m[2], m4 = m[4], m5 = m[5], m6 = m[6], m8 = m[8], m9 = m[9], m10 = m[10];
    const float dx = m0 * L[0] + m1 * L[1] + m2 * L[2];
    const float dy = m4 * L[0] + m5 * L[1] + m6 * L[2];
    const float dz = m8 * L[0] + m9 * L[1] + m10 * L[2];
    const uint8_t a8 = (uint8_t)(fminf(1.0f, fmaxf(0.0f, alpha)) * 255.0f);
    glPushMatrix(); glMultMatrixf(m);
    glBindBuffer(GL_ARRAY_BUFFER, 0); glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_TEXTURE_COORD_ARRAY); glEnableClientState(GL_COLOR_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    for (const SegmentData& sd : md.segments)
    {
        if (sd.verts == nullptr || sd.indices == nullptr || sd.iCount < 3 || sd.uvs == nullptr) continue;
        const bool blend = sd.transparent || alpha < 0.999f;
        if (sd.doubleSided) glDisable(GL_CULL_FACE); else { glEnable(GL_CULL_FACE); glCullFace(GL_BACK); }
        if (blend) { glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA); glDepthMask(GL_FALSE); }
        else { glDisable(GL_BLEND); glDepthMask(GL_TRUE); }
        if (sd.texId) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sd.texId); } else glDisable(GL_TEXTURE_2D);
        const bool lit = sd.normals != nullptr && !sd.glow;
        g_buyCol.resize((size_t)sd.vCount * 4);
        for (uint32_t k = 0; k < sd.vCount; ++k)
        {
            float l = 1.0f;
            if (lit)
            {
                const Vector3& n = sd.normals[k];
                l = fminf(1.0f, 0.25f + fmaxf(0.0f, n.m_X * dx + n.m_Y * dy + n.m_Z * dz));
            }
            const float c = fminf(1.0f, fmaxf(0.0f, l * bright));
            const uint8_t c8 = (uint8_t)(c * 255.0f + 0.5f);
            uint8_t* o = &g_buyCol[(size_t)k * 4];
            o[0] = c8; o[1] = c8; o[2] = c8; o[3] = a8;
        }
        glVertexPointer(3, GL_FLOAT, 0, sd.verts);
        glTexCoordPointer(2, GL_FLOAT, 0, sd.uvs);
        glColorPointer(4, GL_UNSIGNED_BYTE, 0, g_buyCol.data());
        glDrawElements(sd.glMode == GL_TRIANGLE_STRIP ? GL_TRIANGLE_STRIP : GL_TRIANGLES, (GLsizei)sd.iCount, GL_UNSIGNED_SHORT, sd.indices);
        g_buyDrawVerts += sd.iCount;
    }
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_NORMAL_ARRAY);
    glDepthMask(GL_TRUE); glDisable(GL_BLEND);
    glPopMatrix();
}
static void GcBuyDrawModel(const ModelData& md, const float m[16], float bright, float alpha)
{
    const uint64_t t = g_buyTime ? sceKernelGetProcessTimeWide() : 0;
    if (g_buyOldDraw) GcBuyDrawModelImm(md, m, bright, alpha);
    else GcBuyDrawModelBatch(md, m, bright, alpha);
    if (g_buyTime) g_buyModelSum += (sceKernelGetProcessTimeWide() - t) / 1000.0;
}
static void GcBuyMatrix(float qs, float qx, float qy, float qz, const Vector3& t, float out[16])
{
    QuatToMatrix(Vector4(qx, qy, qz, qs), out);
    out[12] = t.m_X; out[13] = t.m_Y; out[14] = t.m_Z;
}

static bool GcBuyOwned(const std::string& type) { return g_gc.unitsOwned[g_gc.humanTeam].count(type) != 0; }
static int GcBuyCost(const std::string& type) { return g_gcCatalog.unitCost.count(type) ? g_gcCatalog.unitCost.at(type) : 0; }

static void GcBuyUnitSelect(int i)
{
    if (g_buy.selected >= 0 && g_buy.selected < (int)g_buy.units.size())
    {
        GcBuyUnitItem& o = g_buy.units[(size_t)g_buy.selected];
        auto lk = g_gcCatalog.unitLook.find(o.key);
        if (lk != g_gcCatalog.unitLook.end()) { if (lk->second.oneshot) o.looping = false; GcBuySetAnim(o, lk->second.unselLower, lk->second.unselUpper, true); }
        o.radius.Set(o.radius.x, kBuyBackR, kBuyAnimTime);
    }
    g_buy.selected = i;
    GcBuyUnitItem& u = g_buy.units[(size_t)i];
    auto lk = g_gcCatalog.unitLook.find(u.key);
    if (lk != g_gcCatalog.unitLook.end())
    {
        u.looping = true;
        GcBuySetAnim(u, lk->second.selStart, lk->second.selStart, true);
        u.queueBase = GcBuyFindClip(lk->second.banks, lk->second.loopLower);
        u.queueUpper = (lk->second.loopUpper != lk->second.loopLower) ? GcBuyFindClip(lk->second.banks, lk->second.loopUpper) : GcBuyClip();
        u.haveQueue = u.queueBase.bank != nullptr;
    }
    u.radius.Set(u.radius.x, kBuyFrontR, kBuyAnimTime);
    g_buy.carousel.Set(g_buy.offsetA, (float)(i + 1) * kBuySpacing, kBuyRotateTime);
}
static void GcBuyTechSelect(int i)
{
    if (g_buy.selected >= 0 && g_buy.selected < (int)g_buy.techRadius.size()) g_buy.techRadius[(size_t)g_buy.selected].Set(g_buy.techRadius[(size_t)g_buy.selected].x, kTechRadius, kTechSelTime);
    g_buy.selected = i;
    g_buy.techRadius[(size_t)i].Set(g_buy.techRadius[(size_t)i].x, kTechRadiusSel, kTechSelTime);
    g_buy.carousel.Set(g_buy.offsetA, (float)(i + 1) * kTechSpacing, kTechRotShort);
}
static bool GcBuyAvailable(int i) { return i >= 0 && i < (int)g_buy.units.size() && g_buy.units[(size_t)i].ok; }

static void GcBuyEnter(int kind, bool fwd)
{
    GcBuyLoad();
    const bool same = (g_buy.kind == kind);
    g_buy.kind = kind;
    g_buy.stickHeld = true;
    if (kind == 1)
    {
        if (fwd || !same || !GcBuyAvailable(g_buy.selected))
        {
            g_buy.selected = -1;
            for (GcBuyUnitItem& u : g_buy.units) u.radius.Set(kBuyBackR, kBuyBackR, 0.0f);
            int first = -1; for (int i = 0; i < (int)g_buy.units.size() && first < 0; ++i) if (GcBuyAvailable(i)) first = i;
            if (first >= 0) { g_buy.offsetA = (float)(first + 1) * kBuySpacing; GcBuyUnitSelect(first); }
        }
    }
    else if (fwd || !same || g_buy.techRadius.size() != g_gcCatalog.techs.size())
    {
        g_buy.techRadius.assign(g_gcCatalog.techs.size(), GcInterp());
        for (GcInterp& r : g_buy.techRadius) r.Set(kTechRadius, kTechRadius, 0.0f);
        g_buy.selected = -1; g_buy.focusUsing = false;
        g_buy.offsetA = kTechSpacing;
        if (!g_gcCatalog.techs.empty()) GcBuyTechSelect(0);
        g_buy.cursorZ.Set(kTechCursorZ, kTechCursorZ, 0.0f);
    }
    checkpointf("GCBUY: %s screen entered (%s), selected %d", kind == 1 ? "units" : "bonus", fwd ? "new" : "back", g_buy.selected);
}
static int GcBuyTechCost(int i) { return (i >= 0 && i < (int)g_gcCatalog.techs.size()) ? g_gcCatalog.techs[(size_t)i].costUse : 0; }
static void GcBuyRefundCursor()
{
    if (g_buy.focusUsing) { g_gc.resources[g_gc.humanTeam] += GcBuyTechCost(g_buy.cursorIndex - 1); g_buy.focusUsing = false; }
}
static void GcBuyPlace(int slot)
{
    g_gc.techUsing[g_gc.humanTeam][slot - 1] = g_buy.cursorIndex;
    g_buy.focusUsing = false;
    g_buy.cursorZ.Set(kTechCursorZ, kTechCursorZ, 0.0f);
    checkpointf("GCBUY: bonus %d placed in slot %d", g_buy.cursorIndex, slot);
}
static void GcBuyLeave()
{
    GcBuyRefundCursor();
    UiPop();
}

static void GcBuyInput(const SceCtrlData& pad, uint32_t pressed)
{
    GcState& g = g_gc; const int me = g.humanTeam;
    int dir = 0;
    if (pressed & SCE_CTRL_LEFT) dir = -1;
    if (pressed & SCE_CTRL_RIGHT) dir = 1;
    const float sx = ((float)pad.lx - 128.0f) / 128.0f;
    if (g_buy.stickHeld) { if (fabsf(sx) < 0.1f) g_buy.stickHeld = false; }
    else if (fabsf(sx) > 0.64f) { g_buy.stickHeld = true; dir = sx < 0 ? -1 : 1; }
    if (g_buy.kind == 1)
    {
        if (dir != 0)
            for (int s = g_buy.selected + dir; s >= 0 && s < (int)g_buy.units.size(); s += dir)
                if (GcBuyAvailable(s)) { PlayUiSoundEffect(UI_SFX_NAVIGATE); GcBuyUnitSelect(s); break; }
        if ((pressed & SCE_CTRL_CROSS) && GcBuyAvailable(g_buy.selected))
        {
            const std::string& type = g_buy.units[(size_t)g_buy.selected].type;
            if (GcBuyOwned(type)) PlayUiSoundEffect(UI_SFX_ERROR);
            else if (GcBuyUnit(g, me, type)) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcVoiceEvent("unit bought", GcVoiceCue(g, "unit_bought", GcVoiceUnitName(type), "us")); checkpointf("GCBUY: %s recruited", type.c_str()); }
            else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceEvent("unit not bought", GcVoiceCue(g, "unit_broke_us")); }
        }
        if (pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_RTRIGGER)) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcBuyLeave(); return; }
        if (pressed & SCE_CTRL_LTRIGGER) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcBuyLeave(); GcOpenTechTab(); return; }
    }
    else
    {
        const int n = (int)g_gcCatalog.techs.size();
        if (!g_buy.focusUsing)
        {
            if (dir < 0 && g_buy.selected > 0) { PlayUiSoundEffect(UI_SFX_NAVIGATE); GcBuyTechSelect(g_buy.selected - 1); }
            if (dir > 0 && g_buy.selected + 1 < n) { PlayUiSoundEffect(UI_SFX_NAVIGATE); GcBuyTechSelect(g_buy.selected + 1); }
            if ((pressed & SCE_CTRL_CROSS) && g_buy.selected >= 0)
            {
                const GcTech& t = g_gcCatalog.techs[(size_t)g_buy.selected];
                if (GcSpend(g, me, t.costUse))
                {
                    PlayUiSoundEffect(UI_SFX_CONFIRM);
                    GcVoiceEvent("bonus bought", GcVoiceCue(g, "bonus_bought", t.bonus, "us"));
                    g_buy.cursorIndex = g_buy.selected + 1;
                    int slot = 1; for (int k = 0; k < 3; ++k) if (g.techUsing[me][k] == 0) { slot = k + 1; break; }
                    g_buy.cursorPos = slot;
                    g_buy.focusUsing = true;
                    g_buy.cursorZ.Set(g_buy.cursorZ.x, kTechCursorZSel, kTechSelTime);
                    g_buy.techRadius[(size_t)g_buy.selected].Set(g_buy.techRadius[(size_t)g_buy.selected].x, kTechRadius, kTechSelTime);
                    g_buy.hilite.Set(0.65f, 0.95f, 0.25f); g_buy.hiliteDir = 1.0f;
                }
                else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceEvent("bonus broke", GcVoiceCue(g, "bonus_broke_us")); }
            }
            if (pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_LTRIGGER)) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcBuyLeave(); return; }
            if (pressed & SCE_CTRL_RTRIGGER) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcBuyLeave(); GcOpenUnitsTab(); return; }
        }
        else
        {
            if (dir < 0 && g_buy.cursorPos > 1) { PlayUiSoundEffect(UI_SFX_NAVIGATE); --g_buy.cursorPos; }
            if (dir > 0 && g_buy.cursorPos < 3) { PlayUiSoundEffect(UI_SFX_NAVIGATE); ++g_buy.cursorPos; }
            if (pressed & SCE_CTRL_CROSS)
            {
                PlayUiSoundEffect(UI_SFX_CONFIRM);
                if (g.techUsing[me][g_buy.cursorPos - 1] == 0) { GcBuyPlace(g_buy.cursorPos); GcBuyTechSelect(g_buy.selected); }
                else
                {
                    UiScreenState s = GcScreen("techreplace", LocString("ifs.freeform.purchase.tech.replace", "Replace this bonus?"));
                    s.rows.push_back(GcRow(LocString("common.no", "No"), "replace:no"));
                    s.rows.push_back(GcRow(LocString("common.yes", "Yes"), "replace:yes"));
                    UiPush(s);
                }
            }
            if (pressed & SCE_CTRL_CIRCLE)
            {
                PlayUiSoundEffect(UI_SFX_CANCEL);
                GcBuyRefundCursor();
                g_buy.cursorZ.Set(kTechCursorZ, kTechCursorZ, 0.0f);
                GcBuyTechSelect(g_buy.selected);
            }
        }
    }
    if (pressed & SCE_CTRL_START) { PlayUiSoundEffect(UI_SFX_CONFIRM); UiPush(GcBuildTurn()); }
}
static void GcBuyReplaceAnswer(bool yes)
{
    UiPop();
    if (yes && g_buy.focusUsing) { GcBuyPlace(g_buy.cursorPos); GcBuyTechSelect(g_buy.selected); }
}

static void GcBuyWrap(const std::string& text, float maxW, float scale, std::vector<std::string>& out)
{
    std::string line, word;
    auto flush = [&]() {
        if (word.empty()) return;
        const std::string tryLine = line.empty() ? word : line + " " + word;
        if (!line.empty() && RealTextWidth(g_uiFont, tryLine.c_str(), scale) > maxW) { out.push_back(line); line = word; }
        else line = tryLine;
        word.clear(); };
    for (char c : text) { if (c == ' ' || c == '\n') { flush(); if (c == '\n') { out.push_back(line); line.clear(); } } else word += c; }
    flush(); if (!line.empty()) out.push_back(line);
}

static void GcBuyHud()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    const float sw = (float)SCREEN_W, sh = (float)SCREEN_H;
    UiBeginOverlay();
    const float barH = sh * 0.125f;
    glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0, 0, 0, 1);
    glBegin(GL_TRIANGLE_STRIP); glVertex2f(0, 0); glVertex2f(sw, 0); glVertex2f(0, barH); glVertex2f(sw, barH); glEnd();
    glBegin(GL_TRIANGLE_STRIP); glVertex2f(0, sh - barH); glVertex2f(sw, sh - barH); glVertex2f(0, sh); glVertex2f(sw, sh); glEnd();
    const std::string title = g_buy.kind == 1 ? LocString("ifs.freeform.navigation.units", "Units") : LocString("ifs.freeform.navigation.bonus", "Bonus");
    const float tw = RealTextWidth(g_uiFont, title.c_str(), 1.0f);
    DrawRealText(g_uiFont, title.c_str(), (sw - tw) * 0.5f, barH - 14.0f, 1.0f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, UI_TITLE_A);
    const std::string tabL = std::string(GcGlyphL()) + " " + (g_buy.kind == 1 ? LocString("ifs.freeform.navigation.bonus", "Bonus") : LocString("ifs.freeform.navigation.move", "Move"));
    const std::string tabR = std::string(GcGlyphR()) + " " + (g_buy.kind == 1 ? LocString("ifs.freeform.navigation.move", "Move") : LocString("ifs.freeform.navigation.units", "Units"));
    DrawRealText(g_uiFont, tabL.c_str(), 24.0f, barH - 14.0f, 0.6f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    const float rw = RealTextWidth(g_uiFont, tabR.c_str(), 0.6f);
    DrawRealText(g_uiFont, tabR.c_str(), sw - rw - 24.0f, barH - 14.0f, 0.6f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    {
        float r, gg, b; GalTeamColor(3 - me, r, gg, b);
        (void)r; (void)gg; (void)b;
        GalTeamColor(me, r, gg, b);
        const std::string name = GcSideName(g, me), cred = GcCredits(g.resources[me]);
        const float y = sh * 0.15f + 10.0f, nw = RealTextWidth(g_uiFont, name.c_str(), 0.7f);
        DrawRealText(g_uiFont, name.c_str(), sw * 0.5f - 18.0f - nw, y, 0.7f, r / 255.0f, gg / 255.0f, b / 255.0f, 0.7f);
        DrawRealText(g_uiFont, cred.c_str(), sw * 0.5f + 20.0f, y, 0.7f, 1.0f, 1.0f, 32.0f / 255.0f, 1.0f);
        const GLuint seal = LvlTex(("seal_" + g.teamCode[me]).c_str());
        if (seal) { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, seal); glColor4f(r / 255.0f, gg / 255.0f, b / 255.0f, 0.7f);
            const float x0 = sw * 0.5f - 16.0f, y0 = y - 24.0f;
            glBegin(GL_TRIANGLE_STRIP); glTexCoord2f(0, 0); glVertex2f(x0, y0); glTexCoord2f(1, 0); glVertex2f(x0 + 32, y0); glTexCoord2f(0, 1); glVertex2f(x0, y0 + 32); glTexCoord2f(1, 1); glVertex2f(x0 + 32, y0 + 32); glEnd();
            glDisable(GL_TEXTURE_2D); }
    }
    std::string caption, sub, text; float cr = UI_UNSEL_R, cg = UI_UNSEL_G, cb = UI_UNSEL_B, ca = 1.0f, acceptA = 1.0f;
    std::string accept;
    if (g_buy.kind == 1 && GcBuyAvailable(g_buy.selected))
    {
        const GcBuyUnitItem& u = g_buy.units[(size_t)g_buy.selected];
        caption = GcUnitName(g, me, u.type);
        auto lk = g_gcCatalog.unitLook.find(u.key);
        if (lk != g_gcCatalog.unitLook.end()) text = LocString(lk->second.info.c_str(), "");
        accept = LocString("ifs.freeform.purchase.military.recruit", "Recruit");
        if (GcBuyOwned(u.type)) { sub = LocString("ifs.freeform.purchase.military.recruited", "Recruited"); acceptA = 0.3f; ca = 0.7f; }
        else
        {
            const bool enough = g.resources[me] >= GcBuyCost(u.type);
            sub = GcCredits(GcBuyCost(u.type)); cr = 1.0f; cg = enough ? 1.0f : 32.0f / 255.0f; cb = 32.0f / 255.0f; acceptA = enough ? 1.0f : 0.3f;
        }
    }
    else if (g_buy.kind == 2 && g_buy.selected >= 0 && g_buy.selected < (int)g_gcCatalog.techs.size())
    {
        const GcTech& t = g_gcCatalog.techs[(size_t)(g_buy.focusUsing ? g_buy.cursorIndex - 1 : g_buy.selected)];
        caption = LocString(("ifs.freeform.purchase.tech." + t.name + ".enhancement").c_str(), t.name.c_str());
        text = LocString(("ifs.freeform.purchase.tech." + t.name + ".enhanceinfo").c_str(), "");
        accept = LocString("ifs.freeform.purchase.tech.apply", "Apply");
        if (g_buy.focusUsing) sub = accept;
        else
        {
            const bool enough = g.resources[me] >= t.costUse;
            sub = GcCredits(t.costUse); cr = 1.0f; cg = enough ? 1.0f : 32.0f / 255.0f; cb = 32.0f / 255.0f; acceptA = enough ? 1.0f : 0.3f;
        }
    }
    {
        const float iw = sw * 0.95f, ih = sh * 0.2f + 28.0f, x0 = (sw - iw) * 0.5f, y0 = sh * 0.9f - ih;
        glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
        glBegin(GL_TRIANGLE_STRIP); glVertex2f(x0, y0); glVertex2f(x0 + iw, y0); glVertex2f(x0, y0 + ih); glVertex2f(x0 + iw, y0 + ih); glEnd();
        DrawRealText(g_uiFont, caption.c_str(), x0 + 12.0f, y0 + 24.0f, 0.65f, cr, cg, cb, ca);
        const float sw2 = RealTextWidth(g_uiFont, sub.c_str(), 0.65f);
        DrawRealText(g_uiFont, sub.c_str(), x0 + iw - 12.0f - sw2, y0 + 24.0f, 0.65f, cr, cg, cb, ca);
        std::vector<std::string> lines; GcBuyWrap(text, iw - 24.0f, 0.5f, lines);
        for (size_t i = 0; i < lines.size() && i < 4; ++i)
            DrawRealText(g_uiFont, lines[i].c_str(), x0 + 12.0f, y0 + 50.0f + 20.0f * (float)i, 0.5f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    }
    {
        const std::string b = std::string("{btna} ") + accept;
        DrawRealText(g_uiFont, b.c_str(), 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, acceptA);
        const std::string back = std::string("{btnb} ") + LocString("common.back", "Back");
        const float bw = RealTextWidth(g_uiFont, back.c_str(), 0.55f);
        DrawRealText(g_uiFont, back.c_str(), sw - bw - 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    }
    UiEndOverlay();
}

static void GcBuyReadPerfTokens()
{
    static bool s_done = false;
    if (s_done) return;
    s_done = true;
    char b[512] = {};
    if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
    g_buyOldDraw = strstr(b, "gcbuyold") != nullptr;
    g_buyTime = strstr(b, "gcbuytime") != nullptr;
    g_buyPair = strstr(b, "gcbupair") != nullptr;
}
static void GcBuyDrawModels(bool old, float dt, bool advance)
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    const bool save = g_buyOldDraw; g_buyOldDraw = old;
    if (advance) { g_buy.carousel.Update(dt); g_buy.offsetA = g_buy.carousel.x; }
    if (g_buy.kind == 1)
    {
        const Vector3 base = GcBuyGroupPos(0.5f, 0.5f, kBuyFrontDepth);
        for (GcBuyUnitItem& u : g_buy.units)
        {
            if (!u.ok) continue;
            if (advance) { const uint64_t ta = g_buyTime ? sceKernelGetProcessTimeWide() : 0; GcBuyTickAnim(u, dt); if (g_buyTime) g_buyAnimSum += (sceKernelGetProcessTimeWide() - ta) / 1000.0; u.radius.Update(dt); }
            const float a = u.originalA - g_buy.offsetA, r = u.radius.x;
            const Vector3 t(base.m_X + r * sinf(a), base.m_Y - 0.8f, base.m_Z - kBuyZOff + r * cosf(a));
            float m[16]; GcBuyMatrix(cosf(0.5f * a), 0.0f, sinf(0.5f * a), 0.0f, t, m);
            const float bright = (GcBuyOwned(u.type) ? 255.0f : 75.0f) / 255.0f;
            GcBuyDrawModel(u.body, m, bright, 1.0f);
            if (u.weapon >= 0 && u.hpOk)
            {
                float hm[16]; QuatToMatrix(u.hp.rotation, hm); hm[12] = u.hp.position.m_X; hm[13] = u.hp.position.m_Y; hm[14] = u.hp.position.m_Z;
                float wm[16];
                for (int c = 0; c < 4; ++c) for (int rr = 0; rr < 4; ++rr) { float s = 0; for (int k = 0; k < 4; ++k) s += m[k * 4 + rr] * hm[c * 4 + k]; wm[c * 4 + rr] = s; }
                GcBuyDrawModel(g_buy.weapons[(size_t)u.weapon].second, wm, bright, 1.0f);
            }
        }
    }
    else
    {
        const Vector3 base = GcBuyGroupPos(0.5f, 0.5f, kTechDepth);
        const float s2 = 0.70710678f;
        for (size_t i = 0; i < g_gcCatalog.techs.size() && i < g_buy.techRadius.size(); ++i)
        {
            auto it = g_buy.cards.find(g_gcCatalog.techs[i].mesh);
            if (it == g_buy.cards.end()) continue;
            if (advance) g_buy.techRadius[i].Update(dt);
            const float a = (float)(i + 1) * kTechSpacing - g_buy.offsetA, r = g_buy.techRadius[i].x, c = cosf(a);
            const float alpha = c > 0.0f ? c * c * 0.825f + 0.125f : 0.125f;
            const float hr = 0.5f * a;
            float m[16]; GcBuyMatrix(s2 * cosf(hr), s2 * cosf(hr), s2 * sinf(hr), -s2 * sinf(hr), Vector3(base.m_X + r * sinf(a), base.m_Y + kTechY, base.m_Z + kTechZ + r * c), m);
            GcBuyDrawModel(g_gal.models[(size_t)it->second].md, m, 1.0f, alpha);
        }
        const Vector3 top = GcBuyGroupPos(0.5f, 0.0f, kTechUseDepth);
        for (int k = 0; k < 3; ++k)
        {
            const int idx = g.techUsing[me][k];
            const std::string mesh = idx > 0 ? g_gcCatalog.techs[(size_t)idx - 1].mesh : std::string("gal_shell_empty");
            auto it = g_buy.cards.find(mesh);
            if (it == g_buy.cards.end()) continue;
            float m[16]; GcBuyMatrix(s2, s2, 0.0f, 0.0f, Vector3(top.m_X + (float)(k + 1) * kTechUseSpacing + kTechUseX, top.m_Y + kTechUseY, top.m_Z + kTechUseZ), m);
            GcBuyDrawModel(g_gal.models[(size_t)it->second].md, m, 1.0f, 1.0f);
        }
        if (g_buy.focusUsing && g_buy.cursorIndex > 0)
        {
            if (advance)
            {
                g_buy.hilite.Update(dt);
                if (g_buy.hilite.Done()) g_buy.hilite.Set(g_buy.hilite.finish, g_buy.hilite.start, 0.25f);
                g_buy.cursorZ.Update(dt);
            }
            auto it = g_buy.cards.find(g_gcCatalog.techs[(size_t)g_buy.cursorIndex - 1].mesh);
            if (it != g_buy.cards.end())
            {
                float m[16]; GcBuyMatrix(s2, s2, 0.0f, 0.0f, Vector3(top.m_X + (float)g_buy.cursorPos * kTechUseSpacing + kTechUseX, top.m_Y + kTechUseY, top.m_Z + g_buy.cursorZ.x), m);
                GcBuyDrawModel(g_gal.models[(size_t)it->second].md, m, 1.0f, g_buy.hilite.x);
            }
        }
    }
    g_buyOldDraw = save;
}

static void GcBuyDraw(float dt)
{
    const uint64_t t0 = g_buyTime ? sceKernelGetProcessTimeWide() : 0;
    g_buyDrawModels = 0; g_buyDrawVerts = 0;
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glPushMatrix();
    glMatrixMode(GL_MODELVIEW); glPushMatrix();
    float W, H; GcBuyProjection(W, H);
    glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    GcBuyDrawModels(g_buyOldDraw, dt, true);
    if (g_buyPair && g_buy.kind == 1)
    {
        static bool s_pairDone = false;
        if (!s_pairDone)
        {
            s_pairDone = true;
            glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            GcBuyDrawModels(true, dt, false);
            SaveScreenshotTGA("gcbuy_pair_old");
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            GcBuyDrawModels(false, dt, false);
            SaveScreenshotTGA("gcbuy_pair_new");
            checkpoint("GCBUYPERF pair: one frozen frame drawn by the immediate path and the batch (gcbuy_pair_old/new)");
        }
    }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glDisable(GL_CULL_FACE); glDisable(GL_TEXTURE_2D); glDepthMask(GL_TRUE);
    glColor4f(1, 1, 1, 1);
    GcBuyHud();
    if (g_buyTime)
    {
        const double ms = (sceKernelGetProcessTimeWide() - t0) / 1000.0;
        g_buyDrawSum += ms; g_buyDrawMax = ms > g_buyDrawMax ? ms : g_buyDrawMax;
        g_buyFrameSum += dt; ++g_buyDrawN;
    }
}

static bool GcBuyFrameTop()
{
    GcBuyReadPerfTokens();
    const UiScreenState* top = UiTop();
    const std::string tag = (top && top->id == UI_SCREEN_GC) ? top->tag : std::string();
    const int kind = tag == "units" ? 1 : tag == "tech" ? 2 : 0;
    if (kind != 0 && tag != g_buy.lastTag)
    {
        const bool back = (g_buy.lastTag == "turn" || g_buy.lastTag == "techreplace") && g_buy.kind == kind;
        GcBuyEnter(kind, !back);
    }
    if (!tag.empty()) g_buy.lastTag = tag;
    static bool s_wasShown = false;
    if (g_buyTime && kind == 0 && s_wasShown && g_buyDrawN > 0)
    {
        checkpointf("GCBUYPERF: %s screen %d frames, draw %.2f ms avg (models %.2f, anim %.2f) %.2f max, frame %.2f ms avg (%.1f fps), last frame %d models %u verts",
                    g_buy.kind == 1 ? "units" : "tech", g_buyDrawN, g_buyDrawSum / g_buyDrawN, g_buyModelSum / g_buyDrawN, g_buyAnimSum / g_buyDrawN, g_buyDrawMax,
                    1000.0 * g_buyFrameSum / g_buyDrawN, g_buyDrawN / (g_buyFrameSum > 0.0 ? g_buyFrameSum : 1.0),
                    g_buyDrawModels, g_buyDrawVerts);
        g_buyDrawSum = g_buyDrawMax = g_buyFrameSum = g_buyAnimSum = g_buyModelSum = 0.0; g_buyDrawN = 0;
    }
    s_wasShown = kind != 0;
    return kind != 0;
}
static bool GcCardOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gccardold") ? 1 : 0; }
    return s == 1;
}
static void GcCardEnter()
{
    g_gcBattleStage = 1;
    g_gcCardDone = false;
    const GcState& g = g_gc;
    bool anyCard = false; for (int k = 0; k < 3; ++k) if (g.techUsing[g.humanTeam][k] > 0) anyCard = true;
    if (anyCard) GcVoiceEvent("battle card", GcVoiceCue(g, "bonus_select_play"));
}
static bool GcBattleAnnounceShown()
{
    const UiScreenState* t = UiTop();
    return t && t->id == UI_SCREEN_GC && t->tag == "battle" && g_gcBattleStage == 0 && !GcCardOld();
}
static bool GcCancelOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gccancelold") ? 1 : 0; }
    return s == 1;
}
static bool GcBattleAllowBack() { return !GcCancelOld() && g_gcUndoValid && g_gc.pendingAttacker == g_gc.humanTeam; }
static void GcBattleAnnounceHud()
{
    { static int s_f = 0; if (ProofShotsOn() && ++s_f == 30 && g_shotRequest.empty()) g_shotRequest = "gc_announce"; }
    const GcState& g = g_gc;
    const float sw = (float)SCREEN_W, sh = (float)SCREEN_H;
    UiBeginOverlay();
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const bool space = g.planetFleet.count(g.pendingPlanet) && g.planetFleet.at(g.pendingPlanet) == 0;
    const std::string caption = space ? GcFmt("ifs.freeform.fleetbattle", "Space Battle over %s", GcPlanetName(g, g.pendingPlanet, true))
                                      : GcFmt("ifs.freeform.planetbattle", "Battle on %s", GcPlanetName(g, g.pendingPlanet));
    std::string text = space ? std::string() : LocString(("ifs.freeform.planetdesc." + g.pendingPlanet).c_str(), "");
    for (char& c : text) c = (char)toupper((unsigned char)c);
    const float x0 = sw * 0.033f, iw = sw * 0.931f, y0 = sh * 0.69f, ih = sh * 0.185f;
    glDisable(GL_TEXTURE_2D);
    glColor4f(0.0f, 0.0f, 0.0f, 0.45f);
    glBegin(GL_TRIANGLE_STRIP); glVertex2f(x0, y0); glVertex2f(x0 + iw, y0); glVertex2f(x0, y0 + ih); glVertex2f(x0 + iw, y0 + ih); glEnd();
    UiBorder9(g_uiChrome.border3, x0, y0, iw, ih, 14.0f, 0.9f);
    DrawRealText(g_uiFont, caption.c_str(), x0 + 18.0f, y0 + 32.0f, 0.75f, 1.0f, 1.0f, 1.0f, 1.0f);
    std::vector<std::string> lines; GcBuyWrap(text, iw - 36.0f, 0.5f, lines);
    for (size_t i = 0; i < lines.size() && i < 3; ++i)
        DrawRealText(g_uiFont, lines[i].c_str(), x0 + 18.0f, y0 + 56.0f + 19.0f * (float)i, 0.5f, 1.0f, 1.0f, 1.0f, 0.95f);
    const float by = sh * 0.955f;
    if (GcBattleAllowBack())
    {
        const std::string b = std::string("{btnb} ") + LocString("ifs.freeform.noattack", "Cancel Attack");
        DrawRealText(g_uiFont, b.c_str(), sw * 0.035f, by, 0.62f, 1.0f, 1.0f, 1.0f, 1.0f);
    }
    const std::string a = LocString("ifs.freeform.attack", "Attack") + std::string(" {btna}");
    DrawRealText(g_uiFont, a.c_str(), sw * 0.965f - RealTextWidth(g_uiFont, a.c_str(), 0.62f), by, 0.62f, 1.0f, 1.0f, 1.0f, 1.0f);
    UiEndOverlay();
}
static void GcBattleAnnounceInput(uint32_t pressed)
{
    if (pressed & SCE_CTRL_CROSS)
    {
        PlayUiSoundEffect(UI_SFX_CONFIRM); g_gcUndoValid = false;
        const std::vector<std::string> modes = GcBuiltModes(g_gc, g_gc.pendingPlanet);
        if (modes.size() > 1)
        {
            checkpointf("GCBATTLE3 announce accepted - the mode screen (%u modes, Cancel no longer offered)", (unsigned)modes.size());
            UiPush(GcBuildMode(g_gc.pendingPlanet, modes));
        }
        else
        {
            checkpointf("GCBATTLE3 announce accepted - %u mode, the card screen", (unsigned)modes.size());
            GcBeginBattle(g_gc.pendingPlanet, modes.empty() ? std::string("con") : modes[0]);
        }
    }
    else if ((pressed & SCE_CTRL_CIRCLE) && GcBattleAllowBack())
    {
        PlayUiSoundEffect(UI_SFX_CANCEL);
        g_gc = g_gcUndoState; g_gcUndoValid = false;
        g_gc.pendingPlanet.clear(); g_gc.pendingMode.clear(); g_gc.pendingMission.clear();
        checkpointf("GCCANCEL attack cancelled - the fleet move is undone");
        if (g_gal.loaded) { GalSetZoom(1); }
        GcOpenTurnOrBattle();
    }
}
static bool GcBattleNoCards(const UiScreenState* t)
{
    for (const UiRow& r : t->rows) if (r.key.compare(0, 5, "card:") == 0 && r.key != "card:-1") return false;
    return true;
}
static bool GcCardShown()
{
    const UiScreenState* t = UiTop();
    return !GcCardOld() && t && t->id == UI_SCREEN_GC && t->tag == "battle" && g_gcBattleStage == 1;
}
static void GcCardDraw(float dt)
{
    (void)dt;
    const UiScreenState* s = UiTop();
    if (s == nullptr) return;
    const GcState& g = g_gc; const int me = g.humanTeam;
    std::vector<int> techs;
    for (int k = 0; k < 3; ++k) if (g.techUsing[me][k] > 0) techs.push_back(g.techUsing[me][k]);
    glBindFramebuffer(GL_FRAMEBUFFER, 0);
    glViewport(0, 0, SCREEN_W, SCREEN_H);
    glClearColor(0, 0, 0, 1); glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
    glMatrixMode(GL_PROJECTION); glPushMatrix();
    glMatrixMode(GL_MODELVIEW); glPushMatrix();
    float W, H; GcBuyProjection(W, H);
    glDisable(GL_LIGHTING); glDisable(GL_FOG); glDisable(GL_ALPHA_TEST);
    glEnable(GL_DEPTH_TEST); glDepthFunc(GL_LEQUAL); glDepthMask(GL_TRUE);
    const Vector3 top = GcBuyGroupPos(0.5f, 0.0f, 0.010f);
    const float s2 = 0.70710678f, count = (float)techs.size();
    for (size_t i = 0; i < techs.size(); ++i)
    {
        const GcTech& td = g_gcCatalog.techs[(size_t)techs[i] - 1];
        auto it = g_buy.cards.find(td.mesh);
        if (it == g_buy.cards.end()) continue;
        float weight = 0.0f;
        for (const auto& h : td.hints) if (GcHintMatch(g.pendingMission, h.first)) { weight = (float)h.second; break; }
        const bool sel = (s->cursor == (int)i);
        const float alpha = sel ? 1.0f : (weight > 0.0f ? 0.5f : 0.125f);
        const float x = 0.0f + ((float)(i + 1) - count * 0.5f - 0.5f) * 6.0f;
        float m[16]; GcBuyMatrix(s2, s2, 0.0f, 0.0f, Vector3(top.m_X + x, top.m_Y + 0.0f, top.m_Z - 25.0f), m);
        GcBuyDrawModel(g_gal.models[(size_t)it->second].md, m, 1.0f, alpha);
    }
    glMatrixMode(GL_PROJECTION); glPopMatrix();
    glMatrixMode(GL_MODELVIEW); glPopMatrix();
    glDisable(GL_CULL_FACE); glDisable(GL_TEXTURE_2D); glDepthMask(GL_TRUE); glDisable(GL_DEPTH_TEST);
}
static void GcCardHud()
{
    const UiScreenState* s = UiTop();
    if (s == nullptr) return;
    { static int s_shot = 0; if (ProofShotsOn() && s_shot < 2 && g_shotRequest.empty()) { static int s_frames = 0; if (++s_frames == 20 || s_frames == 60) { g_shotRequest = s_frames == 20 ? "gc_card_a" : "gc_card_b"; ++s_shot; } } }
    const GcState& g = g_gc; const int me = g.humanTeam;
    const float sw = (float)SCREEN_W, sh = (float)SCREEN_H;
    UiBeginOverlay();
    const float barH = sh * 0.125f;
    glDisable(GL_TEXTURE_2D); glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    glColor4f(0, 0, 0, 1);
    glBegin(GL_TRIANGLE_STRIP); glVertex2f(0, 0); glVertex2f(sw, 0); glVertex2f(0, barH); glVertex2f(sw, barH); glEnd();
    glBegin(GL_TRIANGLE_STRIP); glVertex2f(0, sh - barH); glVertex2f(sw, sh - barH); glVertex2f(0, sh); glVertex2f(sw, sh); glEnd();
    const std::string title = LocString("ifs.freeform.usecard", "Choose a Bonus");
    const float tw = RealTextWidth(g_uiFont, title.c_str(), 1.0f);
    DrawRealText(g_uiFont, title.c_str(), (sw - tw) * 0.5f, barH - 14.0f, 1.0f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, UI_TITLE_A);
    std::vector<int> techs;
    for (int k = 0; k < 3; ++k) if (g.techUsing[me][k] > 0) techs.push_back(g.techUsing[me][k]);
    std::string caption, text;
    if (s->cursor >= 0 && s->cursor < (int)techs.size())
    {
        const GcTech& t = g_gcCatalog.techs[(size_t)techs[(size_t)s->cursor] - 1];
        caption = LocString(("ifs.freeform.purchase.tech." + t.name + ".enhancement").c_str(), t.name.c_str());
        text = LocString(("ifs.freeform.purchase.tech." + t.name + ".enhanceinfo").c_str(), "");
    }
    else if (s->cursor >= 0 && s->cursor < (int)s->rows.size()) caption = s->rows[(size_t)s->cursor].label;
    {
        const float iw = sw * 0.95f, ih = sh * 0.2f + 28.0f, x0 = (sw - iw) * 0.5f, y0 = sh * 0.9f - ih;
        glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
        glBegin(GL_TRIANGLE_STRIP); glVertex2f(x0, y0); glVertex2f(x0 + iw, y0); glVertex2f(x0, y0 + ih); glVertex2f(x0 + iw, y0 + ih); glEnd();
        DrawRealText(g_uiFont, caption.c_str(), x0 + 12.0f, y0 + 24.0f, 0.65f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 1.0f);
        std::vector<std::string> lines; GcBuyWrap(text, iw - 24.0f, 0.5f, lines);
        for (size_t i = 0; i < lines.size() && i < 4; ++i)
            DrawRealText(g_uiFont, lines[i].c_str(), x0 + 12.0f, y0 + 50.0f + 20.0f * (float)i, 0.5f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    }
    {
        const std::string a = std::string("{btna} ") + LocString("ifs.freeform.pickbonus", "Pick Bonus");
        DrawRealText(g_uiFont, a.c_str(), 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, techs.empty() ? 0.3f : 1.0f);
        const std::string m = std::string("{btnmisc} ") + LocString("ifs.freeform.skipbonus", "Skip Bonus");
        const float mw = RealTextWidth(g_uiFont, m.c_str(), 0.55f);
        DrawRealText(g_uiFont, m.c_str(), sw - mw - 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    }
    UiEndOverlay();
}
static void GcCardInput(uint32_t pressed)
{
    if (g_gcCardDone) return;
    if (GcCardHoldActive()) { if (pressed & SCE_CTRL_CROSS) GcCardHoldAbort(); return; }
    UiScreenState* s = UiTop();
    if (s == nullptr || s->rows.empty()) return;
    int cards = 0;
    for (const UiRow& r : s->rows) if (r.key.compare(0, 5, "card:") == 0 && r.key != "card:-1") ++cards;
    const int n = (int)s->rows.size();
    int c = s->cursor < 0 ? 0 : s->cursor;
    const int was = c;
    if ((pressed & SCE_CTRL_LEFT) && c > 0 && c < cards) --c;
    if ((pressed & SCE_CTRL_RIGHT) && c + 1 < cards) ++c;
    if ((pressed & SCE_CTRL_UP) && c > 0) c = (c >= cards && cards > 0) ? (c == cards ? cards - 1 : c - 1) : c;
    if ((pressed & SCE_CTRL_DOWN) && c + 1 < n) c = (c < cards) ? cards : c + 1;
    if (c != was) { s->cursor = c; PlayUiSoundEffect(UI_SFX_NAVIGATE); }
    if (pressed & SCE_CTRL_CROSS) { PlayUiSoundEffect(UI_SFX_CONFIRM); g_uiPendingAction = UI_ACT_GC; g_uiPendingRow = s->cursor; }
    else if (pressed & SCE_CTRL_SQUARE)
        for (int i = 0; i < n; ++i) if (s->rows[(size_t)i].key == "card:-1") { PlayUiSoundEffect(UI_SFX_CONFIRM); s->cursor = i; g_uiPendingAction = UI_ACT_GC; g_uiPendingRow = i; break; }
}

static bool GcResultOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gcresultold") ? 1 : 0; }
    return s == 1;
}
static bool GcResultShown()
{
    const UiScreenState* t = UiTop();
    return !GcResultOld() && t && t->id == UI_SCREEN_GC && t->tag == "result";
}
static void GcResultDraw()
{
    UiScreenState* s = UiTop();
    if (s == nullptr) return;
    for (size_t i = 0; i < s->rows.size(); ++i) if (s->rows[i].key == "resultdone") s->cursor = (int)i;
    const GcState& g = g_gc;
    const float sw = (float)SCREEN_W, sh = (float)SCREEN_H;
    const float ux = HudW43() * sw / 640.0f, uy = sh / 448.0f;
    const float safeW = 640.0f * 0.9f, safeH = 448.0f * 0.9f, safeT = (448.0f - safeH) * 0.5f;
    const float sideW = safeW * 0.6f, sideH = safeH * 0.2f;
    UiBeginOverlay();
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    {
        const std::string title = LocString("ifs.freeform.battleresult", "Battle Results");
        const float tw = RealTextWidth(g_uiFont, title.c_str(), 1.0f);
        DrawRealText(g_uiFont, title.c_str(), (sw - tw) * 0.5f, safeT * uy + 30.0f, 1.0f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, UI_TITLE_A);
    }
    for (int k = 0; k < 2; ++k)
    {
        const int team = k == 0 ? g.humanTeam : 3 - g.humanTeam;
        const float cy = k == 0 ? (safeT + safeW * 0.25f) : (448.0f - safeT - safeW * 0.25f);
        const float x0 = sw * 0.5f - sideW * 0.5f * ux, y0 = (cy - sideH * 0.5f) * uy, wpx = sideW * ux, hpx = sideH * uy;
        UiBorder9(g_uiChrome.border3, x0, y0, wpx, hpx, 16.0f * uy, 0.9f);
        float r, gg, b; GalTeamColor(team, r, gg, b);
        const std::string name = GcSideName(g, team);
        const float nw = RealTextWidth(g_uiFont, name.c_str(), 0.8f);
        DrawRealText(g_uiFont, name.c_str(), sw * 0.5f - nw * 0.5f, y0 + (5.0f + 14.0f) * uy, 0.8f, r / 255.0f, gg / 255.0f, b / 255.0f, 1.0f);
        auto line = [&](float dy, const std::string& desc, const std::string& res) {
            const float y = y0 + (dy + 11.0f) * uy;
            DrawRealText(g_uiFont, desc.c_str(), x0 + 15.0f * ux, y, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 1.0f);
            const float rw = RealTextWidth(g_uiFont, res.c_str(), 0.55f);
            DrawRealText(g_uiFont, res.c_str(), x0 + wpx - 15.0f * ux - rw, y, 0.55f, 1.0f, 1.0f, 32.0f / 255.0f, 1.0f);
        };
        line(25.0f, LocString(g_gcResult.winner == team ? "ifs.freeform.result.victory" : "ifs.freeform.result.defeat", g_gcResult.winner == team ? "Victory" : "Defeat"),
             GcFmt("ifs.freeform.result.creditadd", "%s0 Credits", std::to_string(g_gcResult.battle[team])));
        float dyTotal = 40.0f;
        if (g_gcResult.planetRes[team] > 0)
        {
            int owned = 0; for (const auto& kv : g.planetTeam) if (kv.second == team) ++owned;
            line(40.0f, GcFmt("ifs.freeform.result.planets", "%s Planets", std::to_string(owned)), GcFmt("ifs.freeform.result.creditadd", "%s0 Credits", std::to_string(g_gcResult.planetRes[team])));
            dyTotal = 55.0f;
        }
        line(dyTotal, LocString("ifs.freeform.result.total", "Total"), GcFmt("ifs.freeform.result.creditequal", "%s0 Credits", std::to_string(g_gcResult.battle[team] + g_gcResult.planetRes[team])));
    }
    {
        const std::string a = std::string("{btna} ") + LocString("ifs.freeform.done", "Done");
        DrawRealText(g_uiFont, a.c_str(), 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 1.0f);
    }
    UiEndOverlay();
    { static int s_shot = 0; if (ProofShotsOn() && s_shot == 0 && g_shotRequest.empty()) { static int fr = 0; if (++fr == 8) { s_shot = 1; g_shotRequest = "gc_result_retail"; } } }
}

static bool GcSummaryOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gcsummaryold") ? 1 : 0; }
    return s == 1;
}
static bool GcSummaryShown()
{
    const UiScreenState* t = UiTop();
    return !GcSummaryOld() && t && t->id == UI_SCREEN_GC && t->tag == "summary";
}
static void GcSummaryDraw()
{
    UiScreenState* s = UiTop();
    if (s == nullptr) return;
    for (size_t i = 0; i < s->rows.size(); ++i) if (s->rows[i].key == "newturn") s->cursor = (int)i;
    const GcState& g = g_gc; const int me = g.humanTeam;
    const float sw = (float)SCREEN_W, sh = (float)SCREEN_H;
    UiBeginOverlay();
    glEnable(GL_BLEND); glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    const std::string title = LocString("ifs.freeform.summary.name", "Summary");
    const float tw = RealTextWidth(g_uiFont, title.c_str(), 1.0f);
    DrawRealText(g_uiFont, title.c_str(), (sw - tw) * 0.5f, sh * 0.125f - 14.0f, 1.0f, UI_TITLE_R, UI_TITLE_G, UI_TITLE_B, UI_TITLE_A);
    float r, gg, b; GalTeamColor(me, r, gg, b);
    {
        const std::string name = GcSideName(g, me), cred = GcCredits(g.resources[me]);
        const float y = sh * 0.15f + 10.0f, nw = RealTextWidth(g_uiFont, name.c_str(), 0.7f);
        DrawRealText(g_uiFont, name.c_str(), sw * 0.5f - 18.0f - nw, y, 0.7f, r / 255.0f, gg / 255.0f, b / 255.0f, 0.7f);
        DrawRealText(g_uiFont, cred.c_str(), sw * 0.5f + 20.0f, y, 0.7f, 1.0f, 1.0f, 32.0f / 255.0f, 1.0f);
    }
    {
        const float iw = sw * 0.95f, ih = sh * 0.2f + 28.0f, x0 = (sw - iw) * 0.5f, y0 = sh * 0.9f - ih;
        glDisable(GL_TEXTURE_2D);
        glColor4f(0.0f, 0.0f, 0.0f, 0.6f);
        glBegin(GL_TRIANGLE_STRIP); glVertex2f(x0, y0); glVertex2f(x0 + iw, y0); glVertex2f(x0, y0 + ih); glVertex2f(x0 + iw, y0 + ih); glEnd();
        DrawRealText(g_uiFont, LocString("ifs.freeform.overview.name", "Galaxy Overview").c_str(), x0 + 12.0f, y0 + 24.0f, 0.65f, r / 255.0f, gg / 255.0f, b / 255.0f, 1.0f);
        int line = 0;
        for (const UiRow& row : s->rows)
            if (row.key == "info")
                DrawRealText(g_uiFont, row.label.c_str(), x0 + 12.0f, y0 + 50.0f + 20.0f * (float)line++, 0.5f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    }
    const std::string a = std::string("{btna} ") + LocString("ifs.freeform.newturn", "End Turn");
    DrawRealText(g_uiFont, a.c_str(), 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 1.0f);
    if (!s->noBack)
    {
        const std::string bk = std::string("{btnb} ") + LocString("common.back", "Back");
        const float bw = RealTextWidth(g_uiFont, bk.c_str(), 0.55f);
        DrawRealText(g_uiFont, bk.c_str(), sw - bw - 24.0f, sh - 18.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    }
    UiEndOverlay();
}
