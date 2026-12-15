
struct WorldLightFx { Vector3 pos, axis; float r, g, b, flareI, flareSize, coneLen, coneFade, w0, w1, coneA;
                      float omniR = 0.0f; bool isStatic = false; };
static std::vector<WorldLightFx> g_worldLightFx;

static bool g_roomLightOld = false;
static bool RoomLightOldToken()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0;
        char tb[256] = { 0 };
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "roomlightold")) s_old = 1; }
        g_roomLightOld = s_old != 0;
        if (g_roomLightOld) checkpoint("ROOMLIGHT roomlightold: a light ODF's OmniRadius makes no point light (the old rule: only flare/beam)");
    }
    return g_roomLightOld;
}

static bool ReadLightOdf(Level* lvl, const std::string& odf, WorldLightFx& fx)
{
    std::string label = ClassLabelOf(lvl, odf.c_str());
    for (char& ch : label) ch = (char)tolower((unsigned char)ch);
    if (label != "light") return false;
    std::string col; float c[3] = { 255, 255, 255 };
    if (GetPropertyValueInherited(lvl, odf.c_str(), "Color", col)) sscanf(col.c_str(), "%f %f %f", &c[0], &c[1], &c[2]);
    fx.r = c[0] / 255.0f; fx.g = c[1] / 255.0f; fx.b = c[2] / 255.0f;
    fx.flareI = 0; fx.coneLen = 0; fx.coneFade = 0; fx.w0 = 0; fx.w1 = 0; fx.coneA = 0;
    fx.omniR = 0.0f; fx.isStatic = false;
    GetFloatPropertyInherited(lvl, odf.c_str(), "FlareIntensity", fx.flareI);
    GetFloatPropertyInherited(lvl, odf.c_str(), "ConeLength", fx.coneLen);
    GetFloatPropertyInherited(lvl, odf.c_str(), "ConeFadeLength", fx.coneFade);
    GetFloatPropertyInherited(lvl, odf.c_str(), "ConeInitialWidth", fx.w0);
    GetFloatPropertyInherited(lvl, odf.c_str(), "ConeWidth", fx.w1);
    GetFloatPropertyInherited(lvl, odf.c_str(), "ConeFadeFactor", fx.coneA);
    GetFloatPropertyInherited(lvl, odf.c_str(), "OmniRadius", fx.omniR);
    {
        std::string st; fx.isStatic = GetPropertyValueInherited(lvl, odf.c_str(), "Static", st) && atoi(st.c_str()) != 0;
    }
    fx.flareSize = (fx.w1 > 0.0f) ? fx.w1 : 1.0f;
    return fx.flareI > 0.0f || fx.coneLen > 0.0f || fx.omniR > 0.0f;
}
static bool ReadLightBeamEffect(const Level* lvl, const std::string& name, WorldLightFx& fx)
{
    if (lvl == nullptr) return false;
    const uint32_t want = LibSWBF2::FNV::Hash(String(name.c_str()));
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Effect);
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        if (cfgs[c]->m_Name != want) continue;
        List<const Field*> lb = cfgs[c]->GetFields(LibSWBF2::FNV::Hash(String("lightbeam")));
        if (lb.Size() == 0) return false;
        auto f1 = [&](const char* k) -> const Field* { List<const Field*> l = lb[0]->m_Scope.GetFields(LibSWBF2::FNV::Hash(String(k))); return l.Size() ? l[0] : nullptr; };
        fx.r = fx.g = fx.b = 1.0f; fx.flareI = 0; fx.coneLen = 0; fx.coneFade = 0; fx.w0 = 0; fx.w1 = 0; fx.coneA = 0;
        if (const Field* f = f1("color")) if (f->GetNumValues() >= 3) { fx.r = f->GetFloat(0) / 255.0f; fx.g = f->GetFloat(1) / 255.0f; fx.b = f->GetFloat(2) / 255.0f; }
        if (const Field* f = f1("length")) fx.coneLen = f->GetFloat(0);
        if (const Field* f = f1("initialwidth")) fx.w0 = f->GetFloat(0);
        if (const Field* f = f1("finalwidth")) fx.w1 = f->GetFloat(0);
        if (const Field* f = f1("flareintensity")) fx.flareI = f->GetFloat(0);
        fx.flareSize = (fx.w1 > 0.0f) ? fx.w1 : 1.0f;
        fx.coneA = 0.3f;
        return fx.flareI > 0.0f || fx.coneLen > 0.0f;
    }
    return false;
}
static void CollectWorldAttachments(Level* lvl, const std::string& cls, const PlacedInstance& pi, const ModelData& md)
{
    RoomLightOldToken();
    List<String> odfs, effs, hps;
    const bool haveO = GetPropertyListInherited(lvl, cls.c_str(), "AttachOdf", odfs);
    const bool haveE = GetPropertyListInherited(lvl, cls.c_str(), "AttachEffect", effs);
    if ((!haveO && !haveE) || !GetPropertyListInherited(lvl, cls.c_str(), "AttachToHardPoint", hps)) return;
    std::vector<std::pair<std::string, bool>> items;
    for (size_t k = 0; haveO && k < odfs.Size(); ++k) items.push_back({ odfs[k].Buffer(), false });
    for (size_t k = 0; haveE && k < effs.Size(); ++k) items.push_back({ effs[k].Buffer(), true });
    unsigned made = 0;
    for (size_t k = 0; k < items.size() && k < hps.Size(); ++k)
    {
        char want[96] = { 0 }; float dMin = -1.0f, dMax = -1.0f;
        if (sscanf(hps[k].Buffer(), "%95s %f %f", want, &dMin, &dMax) < 1) continue;
        WorldLightFx fx;
        const bool isLight = items[k].second ? ReadLightBeamEffect(lvl, items[k].first, fx) : ReadLightOdf(lvl, items[k].first, fx);
        if (!isLight && items[k].second)
        {
            for (size_t h = 0; h < md.hardpoints.size(); ++h)
                if (strcasecmp(md.hardpoints[h].first.c_str(), want) == 0)
                {
                    const Vector3 lp = QuatRotateVector(pi.rotation, md.hardpoints[h].second);
                    WorldFxEmitter w; w.name = items[k].first; w.pos = Vector3(pi.position.m_X + lp.m_X, pi.position.m_Y + lp.m_Y, pi.position.m_Z + lp.m_Z);
                    w.dMin = dMin; w.dMax = dMax > 0.0f ? dMax : dMin; w.timer = (dMin > 0.0f) ? dMin * FxRand() : 0.0f;
                    g_worldFx.push_back(w);
                    static unsigned s_wl = 0;
                    if (s_wl++ < 16) logf("M530 world effect \"%s\" on %s of \"%s\" at (%.1f,%.1f,%.1f)%s\n", w.name.c_str(), want, cls.c_str(), w.pos.m_X, w.pos.m_Y, w.pos.m_Z, dMin > 0.0f ? " (bursts)" : "");
                    break;
                }
            continue;
        }
        if (!isLight) continue;
        bool omniDone = false;
        for (size_t h = 0; h < md.hardpoints.size(); ++h)
        {
            if (strcasecmp(md.hardpoints[h].first.c_str(), want) != 0) continue;
            const Vector3 lp = QuatRotateVector(pi.rotation, md.hardpoints[h].second);
            fx.pos = Vector3(pi.position.m_X + lp.m_X, pi.position.m_Y + lp.m_Y, pi.position.m_Z + lp.m_Z);
            const Vector4 hr = (h < md.hardpointRot.size()) ? md.hardpointRot[h] : Vector4(0, 0, 0, 1);
            const Vector3 la = QuatRotateVector(hr, Vector3(0.0f, -1.0f, 0.0f));
            fx.axis = QuatRotateVector(pi.rotation, la);
            g_worldLightFx.push_back(fx); ++made;
            if (fx.omniR > 0.0f && !omniDone)
            {
                omniDone = true;
                if (fx.isStatic)
                    logf("ROOMLIGHT \"%s\" light \"%s\" omni %.1f m colour %.0f %.0f %.0f Static 1 - baked, not applied live\n",
                         pi.instName.c_str(), items[k].first.c_str(), fx.omniR, fx.r * 255.0f, fx.g * 255.0f, fx.b * 255.0f);
                else if (!g_roomLightOld)
                {
                    g_levelOmniLights.push_back(LevelOmniLight{ fx.pos, fx.omniR, fx.r, fx.g, fx.b, items[k].first });
                    logf("ROOMLIGHT \"%s\" light \"%s\" omni %.1f m colour %.0f %.0f %.0f at (%.1f,%.1f,%.1f) - live point light #%u\n",
                         pi.instName.c_str(), items[k].first.c_str(), fx.omniR, fx.r * 255.0f, fx.g * 255.0f, fx.b * 255.0f,
                         fx.pos.m_X, fx.pos.m_Y, fx.pos.m_Z, (unsigned)g_levelOmniLights.size());
                }
            }
            break;
        }
    }
    static unsigned s_logged = 0;
    if (made > 0 && s_logged++ < 12) logf("M496 attached lights: \"%s\" %u of %u (AttachOdf %u, AttachEffect %u)\n", cls.c_str(), made, (unsigned)items.size(), haveO ? (unsigned)odfs.Size() : 0u, haveE ? (unsigned)effs.Size() : 0u);
}
struct PendingFxGeom { std::string model, owner; Vector3 pos; Vector4 rot; size_t ownerPlaced = SIZE_MAX; };
static std::vector<PendingFxGeom> g_pendingFxGeom;
struct FxGeomLink { size_t placed = SIZE_MAX, model = SIZE_MAX, ownerPlaced = SIZE_MAX; };
static std::vector<FxGeomLink> g_fxGeomLinks;
static bool g_fxGeomOldDbg = false;
static inline void RegisterFxGeomLink(size_t placedIdx, size_t modelIdx, size_t ownerPlaced)
{
    if (placedIdx == SIZE_MAX || modelIdx == SIZE_MAX || ownerPlaced == SIZE_MAX) return;
    g_fxGeomLinks.push_back(FxGeomLink{ placedIdx, modelIdx, ownerPlaced });
}
static void CollectFxGeometry(const Level* lvl, const std::string& fxName, const Vector3& pos, const Vector4& rot, const std::string& owner,
                              bool place)
{
    const uint32_t want = LibSWBF2::FNV::Hash(String(fxName.c_str()));
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Effect);
    const uint32_t hPE = LibSWBF2::FNV::Hash(String("ParticleEmitter")), hGeo = LibSWBF2::FNV::Hash(String("Geometry")),
                   hType = LibSWBF2::FNV::Hash(String("Type")), hModel = LibSWBF2::FNV::Hash(String("Model")),
                   hSp = LibSWBF2::FNV::Hash(String("Spawner")), hOff = LibSWBF2::FNV::Hash(String("Offset")), hCirc = LibSWBF2::FNV::Hash(String("Circle"));
    auto rangeZero = [&](const Field* scope) -> bool {
        if (scope == nullptr) return true;
        for (const char* k : { "PositionX", "PositionY", "PositionZ" })
        {
            List<const Field*> l = scope->m_Scope.GetFields(LibSWBF2::FNV::Hash(String(k)));
            if (l.Size() && (fabsf(l[0]->GetFloat(0)) > 0.001f || (l[0]->GetNumValues() > 1 && fabsf(l[0]->GetFloat(1)) > 0.001f))) return false;
        }
        return true;
    };
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        if (cfgs[c]->m_Name != want) continue;
        List<const Field*> pes = cfgs[c]->GetFields(hPE);
        for (size_t e = 0; e < pes.Size(); ++e)
        {
            List<const Field*> geo = pes[e]->m_Scope.GetFields(hGeo);
            if (geo.Size() == 0) continue;
            List<const Field*> ty = geo[0]->m_Scope.GetFields(hType), mo = geo[0]->m_Scope.GetFields(hModel);
            if (ty.Size() == 0 || mo.Size() == 0 || strcasecmp(ty[0]->GetString(0).Buffer(), "GEOMETRY") != 0) continue;
            List<const Field*> sp = pes[e]->m_Scope.GetFields(hSp);
            const Field* circ = nullptr; const Field* off = nullptr;
            if (sp.Size()) { List<const Field*> a = sp[0]->m_Scope.GetFields(hCirc), b = sp[0]->m_Scope.GetFields(hOff); if (a.Size()) circ = a[0]; if (b.Size()) off = b[0]; }
            if (!rangeZero(circ) || !rangeZero(off)) { logf("DAMAGEFX %s: GEOMETRY emitter with a spawn offset - not placed\n", fxName.c_str()); continue; }
            std::string m = mo[0]->GetString(0).Buffer();
            if (m.size() > 4 && strcasecmp(m.c_str() + m.size() - 4, ".msh") == 0) m.resize(m.size() - 4);
            if (!place) { logf("DAMAGEFX %s on \"%s\": GEOMETRY model \"%s\" belongs to a stage that follows health - not placed\n",
                               fxName.c_str(), owner.c_str(), m.c_str()); continue; }
            g_pendingFxGeom.push_back(PendingFxGeom{ m, owner, pos, rot });
        }
        return;
    }
}
struct DamageStageDef
{
    float start = 0.0f, stop = 0.0f, scale = 1.0f, inherit = 0.0f;
    std::string effect, attach, sound;
    Vector3 offset = Vector3(0.0f, 0.0f, 0.0f);
};
struct DamageStageFx
{
    int kind = -1;
    int owner = -1;
    size_t placed = SIZE_MAX;
    size_t worldFx = 0;
    int stage = 0;
    float start = 0.0f, stop = 0.0f;
    int on = -1;
    std::string cls, inst, effect;
};
static std::vector<DamageStageFx> g_damageStages;
static bool g_dmgStageOldDbg = false;
static unsigned g_dmgStageLogN = 0;
static void ReadDamageStages(Level* lvl, const char* className, std::vector<DamageStageDef>& out)
{
    out.clear();
    if (lvl == nullptr || className == nullptr || className[0] == '\0') return;
    const std::vector<std::string>* cStart = nullptr; const std::vector<std::string>* cStop = nullptr;
    const int cs = ConsoleLookup(className, "DamageStartPercent", &cStart);
    const int cp = ConsoleLookup(className, "DamageStopPercent", &cStop);
    if (cs == -1) return;
    Level* activeLvl = lvl;
    std::vector<const EntityClass*> chain;
    for (const EntityClass* c = GetEntityClassAnyLevel(activeLvl, className, activeLvl); c != nullptr && chain.size() < 16; )
    {
        chain.push_back(c);
        String base = c->GetBaseName();
        if (base.Length() == 0) break;
        c = GetEntityClassAnyLevel(activeLvl, base.Buffer(), activeLvl);
    }
    const LibSWBF2::FNVHash hStart = LibSWBF2::FNV::Hash(String("DamageStartPercent")),
                            hStop = LibSWBF2::FNV::Hash(String("DamageStopPercent")),
                            hEffect = LibSWBF2::FNV::Hash(String("DamageEffect")),
                            hAttach = LibSWBF2::FNV::Hash(String("DamageAttachPoint")),
                            hOffset = LibSWBF2::FNV::Hash(String("DamageAttachOffset")),
                            hScale = LibSWBF2::FNV::Hash(String("DamageEffectScale")),
                            hInherit = LibSWBF2::FNV::Hash(String("DamageInheritVelocity")),
                            hSound = LibSWBF2::FNV::Hash(String("DamageEffectSound"));
    int cur = -1;
    uint32_t nStart = 0, nStop = 0;
    for (size_t k = chain.size(); k-- > 0; )
    {
        List<LibSWBF2::FNVHash> hs; List<String> vs;
        chain[k]->GetOverriddenProperties(hs, vs);
        for (uint32_t i = 0; i < hs.Size(); ++i)
        {
            const uint32_t h = hs[i];
            if (h == hStart)
            {
                ++nStart;
                cur = -1;
                if (out.size() < 10) { DamageStageDef d; d.start = (float)atof(vs[i].Buffer()) / 100.0f; out.push_back(d); cur = (int)out.size() - 1; }
                continue;
            }
            if (cur < 0) continue;
            DamageStageDef& d = out[(size_t)cur];
            if (h == hStop)
            {
                ++nStop;
                d.stop = (float)atof(vs[i].Buffer()) / 100.0f;
                if (d.stop > 0.0f && d.stop <= 0.0002f) d.stop = 0.0002f;
            }
            else if (h == hEffect) d.effect = vs[i].Buffer();
            else if (h == hAttach) d.attach = vs[i].Buffer();
            else if (h == hOffset) sscanf(vs[i].Buffer(), "%f %f %f", &d.offset.m_X, &d.offset.m_Y, &d.offset.m_Z);
            else if (h == hScale) d.scale = (float)atof(vs[i].Buffer());
            else if (h == hInherit) d.inherit = (float)atof(vs[i].Buffer());
            else if (h == hSound) d.sound = vs[i].Buffer();
        }
    }
    if (cs == 1 && cStart != nullptr && cStart->size() == nStart)
        for (size_t i = 0; i < out.size() && i < cStart->size(); ++i) out[i].start = (float)atof((*cStart)[i].c_str()) / 100.0f;
    else if (cs == 1)
        logf("DAMAGEFX \"%s\": the disc has %u DamageStartPercent row(s) and the class %u - PC values kept\n",
             className, (unsigned)(cStart ? cStart->size() : 0u), (unsigned)nStart);
    if (cp == 1 && cStop != nullptr && cStop->size() == nStop)
        for (size_t i = 0; i < out.size() && i < cStop->size(); ++i)
        {
            out[i].stop = (float)atof((*cStop)[i].c_str()) / 100.0f;
            if (out[i].stop > 0.0f && out[i].stop <= 0.0002f) out[i].stop = 0.0002f;
        }
}
static void CollectDamageBands(Level* lvl, const std::string& cls, const PlacedInstance& pi, const ModelData& md, size_t placedIdx)
{
    static int s_old = -1;
    if (s_old < 0)
    {
        s_old = 0; char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "dmgfxold")) s_old = 1; if (strstr(tb, "dmghpold")) g_dmgStageOldDbg = true;
            if (strstr(tb, "stagenearold")) g_stageFxNearOld = true; }
        checkpointf("SHIELDTUBE2 token: stage effects %s (\"stagenearold\" = the old camera/budget rule)", g_stageFxNearOld ? "camera/budget-gated (OLD)" : "object-attached like T1d (new)");
    }
    if (s_old == 1 || pi.modelIndex == MODEL_LOAD_FAILED) return;
    std::vector<DamageStageDef> stages;
    ReadDamageStages(lvl, cls.c_str(), stages);
    if (stages.empty()) return;
    for (size_t k = 0; k < stages.size(); ++k)
    {
        const DamageStageDef& d = stages[k];
        if (d.effect.empty()) continue;
        Vector3 lp(0.0f, 0.0f, 0.0f);
        if (!d.attach.empty())
            for (size_t h = 0; h < md.hardpoints.size(); ++h)
                if (strcasecmp(md.hardpoints[h].first.c_str(), d.attach.c_str()) == 0) { lp = md.hardpoints[h].second; break; }
        lp = Vector3(lp.m_X + d.offset.m_X, lp.m_Y + d.offset.m_Y, lp.m_Z + d.offset.m_Z);
        const Vector3 wp = QuatRotateVector(pi.rotation, lp);
        const float ratio = 1.0f;
        const bool onFull = (ratio < d.start + 0.0001f && (d.stop <= 0.0f || d.stop - 0.0001f <= ratio));
        WorldFxEmitter w; w.name = d.effect; w.enabled = onFull; w.stage = true;
        w.pos = Vector3(pi.position.m_X + wp.m_X, pi.position.m_Y + wp.m_Y, pi.position.m_Z + wp.m_Z);
        g_worldFx.push_back(w);
        DamageStageFx st;
        st.placed = placedIdx; st.worldFx = g_worldFx.size() - 1; st.stage = (int)k;
        st.start = d.start; st.stop = d.stop; st.on = onFull ? 1 : 0;
        st.cls = cls; st.inst = pi.instName; st.effect = d.effect;
        g_damageStages.push_back(st);
        const size_t pendBefore = g_pendingFxGeom.size();
        CollectFxGeometry(lvl, w.name, w.pos, pi.rotation, pi.instName,  onFull);
        for (size_t pg = pendBefore; pg < g_pendingFxGeom.size(); ++pg) g_pendingFxGeom[pg].ownerPlaced = placedIdx;
        logf("DAMAGEFX \"%s\" (%s): stage %u %.0f..%.0f %% \"%s\" on %s at (%.1f,%.1f,%.1f) - %s\n",
             pi.instName.c_str(), cls.c_str(), (unsigned)k, d.start * 100.0f, d.stop * 100.0f, w.name.c_str(),
             d.attach.empty() ? "(origin)" : d.attach.c_str(), w.pos.m_X, w.pos.m_Y, w.pos.m_Z,
             onFull ? "shown at full health" : "off at full health");
    }
}
static void UpdateDamageStageFx()
{
    if (g_damageStages.empty()) return;
    auto resolve = [](DamageStageFx& st) -> void
    {
        st.kind = 0; st.owner = -1;
        for (size_t i = 0; i < g_criticalSystems.size(); ++i)
            if (g_criticalSystems[i].placed == st.placed) { st.kind = 1; st.owner = (int)i; return; }
        for (size_t v = 0; v < g_vehicles.size(); ++v)
        {
            const VehicleState& vs = g_vehicles[v];
            if (!vs.alive) continue;
            bool match = false;
            if (vs.spawn >= 0 && (size_t)vs.spawn < g_vehicleSpawns.size())
                match = strcasecmp(g_vehicleSpawns[(size_t)vs.spawn].name.c_str(), st.inst.c_str()) == 0;
            if (!match && g_placedForScripts != nullptr && vs.placedIndex < g_placedForScripts->size())
                match = strcasecmp((*g_placedForScripts)[vs.placedIndex].instName.c_str(), st.inst.c_str()) == 0;
            if (match) { st.kind = 2; st.owner = (int)v; return; }
        }
        for (const CriticalSystemState& s : g_criticalSystems)
            if (s.placed == SIZE_MAX) { st.kind = -1; return; }
        if (!g_dmgStageOldDbg && g_spaceAssaultOn)
        {
            ResolvePlacedDestructibles();
            const int di = DestructibleIndexForPlaced(st.placed);
            if (di >= 0) { st.kind = 3; st.owner = di; return; }
        }
    };
    for (DamageStageFx& st : g_damageStages)
    {
        if (st.worldFx >= g_worldFx.size()) continue;
        if (st.kind < 0 && g_placedForScripts != nullptr)
        {
            for (const CriticalSystemState& s : g_criticalSystems)
                if (s.placed == SIZE_MAX) { ResolveCriticalSystemPlaced(); break; }
        }
        if (st.kind < 0 ||
            (st.kind == 1 && (st.owner < 0 || (size_t)st.owner >= g_criticalSystems.size() || g_criticalSystems[(size_t)st.owner].placed != st.placed)) ||
            (st.kind == 2 && (st.owner < 0 || (size_t)st.owner >= g_vehicles.size() || !g_vehicles[(size_t)st.owner].alive)))
            resolve(st);
        float ratio = 1.0f; bool dead = false;
        if (!g_dmgStageOldDbg && st.kind == 1 && st.owner >= 0 && (size_t)st.owner < g_criticalSystems.size())
        {
            const CriticalSystemState& s = g_criticalSystems[(size_t)st.owner];
            dead = !s.alive || s.sysHealth < 0.0001f;
            ratio = (s.sysMaxHealth > 0.0f) ? fmaxf(0.0f, s.sysHealth) / s.sysMaxHealth : 0.0f;
        }
        else if (!g_dmgStageOldDbg && st.kind == 2 && st.owner >= 0 && (size_t)st.owner < g_vehicles.size())
        {
            const VehicleState& v = g_vehicles[(size_t)st.owner];
            dead = !v.alive || v.hitPoints < 0.0001f;
            auto dit = g_vehicleClassDefs.find(v.cls);
            const float maxHp = (dit != g_vehicleClassDefs.end() && dit->second.maxHealth > 0.0f) ? dit->second.maxHealth : 1000.0f;
            ratio = fmaxf(0.0f, v.hitPoints) / maxHp;
        }
        else if (!g_dmgStageOldDbg && st.kind == 3 && st.owner >= 0 && (size_t)st.owner < g_placedDestructibles.size())
        {
            const PlacedDestructibleState& b = g_placedDestructibles[(size_t)st.owner];
            dead = !b.alive || b.hp < 0.0001f;
            ratio = (b.maxHp > 0.0f) ? fmaxf(0.0f, b.hp) / b.maxHp : 0.0f;
        }
        const bool show = !dead && ratio < st.start + 0.0001f && (st.stop <= 0.0f || st.stop - 0.0001f <= ratio);
        const int was = st.on;
        st.on = show ? 1 : 0;
        {
            WorldFxEmitter& w = g_worldFx[st.worldFx];
            w.enabled = show;
            if (!g_stageFxNearOld)
            {
                if (show && !w.live)
                {
                    if (SpawnEffectAttached(w.name, w.pos, WORLD_FX_OWNER | (uint32_t)st.worldFx,  true)) w.live = true;
                }
                else if (!show && w.live) w.live = false;
            }
        }
        if (was != st.on && (was >= 0 || show))
        {
            if (g_dmgStageLogN < 400)
            {
                ++g_dmgStageLogN;
                checkpointf("DAMAGEFX \"%s\" (%s) stage %d %.0f..%.0f %% \"%s\" %s at health %.1f %%", st.inst.c_str(), st.cls.c_str(),
                            st.stage, st.start * 100.0f, st.stop * 100.0f, st.effect.c_str(), show ? "ON" : "OFF", ratio * 100.0f);
                if (g_dmgStageLogN == 400) checkpointf("DAMAGEFX stage-switch log cap reached (400 lines)");
            }
        }
    }
    if (!g_fxGeomLinks.empty())
    {
        static int s_fxOld = -1;
        if (s_fxOld < 0)
        {
            s_fxOld = 0; char tb[256] = {};
            if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "keepstage")) s_fxOld = 1; }
            g_fxGeomOldDbg = s_fxOld == 1;
            checkpointf("RDSPACEOBJ token: stage geometry %s (%u link(s); \"keepstage\" = the old always-drawn static)",
                        g_fxGeomOldDbg ? "OLD - drawn forever" : "hidden with a dead owner", (unsigned)g_fxGeomLinks.size());
        }
    }
    if (!g_fxGeomOldDbg && !g_fxGeomLinks.empty() && g_placedForScripts != nullptr)
    {
        std::vector<PlacedInstance>& pl = const_cast<std::vector<PlacedInstance>&>(*g_placedForScripts);
        for (const FxGeomLink& gl : g_fxGeomLinks)
        {
            if (gl.placed >= pl.size()) continue;
            bool found = false, alive = true;
            for (const CriticalSystemState& s : g_criticalSystems)
                if (s.placed == gl.ownerPlaced) { found = true; alive = s.alive && s.sysHealth > 0.0001f; break; }
            if (!found)
                for (const PlacedDestructibleState& b : g_placedDestructibles)
                    if (b.placed == gl.ownerPlaced) { found = true; alive = b.alive && b.hp > 0.0001f; break; }
            if (!found) continue;
            const size_t want = alive ? gl.model : MODEL_LOAD_FAILED;
            if (pl[gl.placed].modelIndex != want)
            {
                pl[gl.placed].modelIndex = want;
                static unsigned s_fxLog = 0;
                if (s_fxLog++ < 20)
                    checkpointf("RDSPACEOBJ: stage geometry \"%s\" %s with its owner (placed #%u)",
                                pl[gl.placed].instName.c_str(), alive ? "shown" : "hidden", (unsigned)gl.ownerPlaced);
            }
        }
    }
}

static const RenderPass PASS_HOLO_BEAM =
    { false, true, false, true, false, true, false,
      GL_SRC_ALPHA, GL_ONE, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };
static const RenderPass PASS_HOLO_BEAM_FX =
    { false, true, false, true, false, true, false,
      GL_SRC_ALPHA, GL_ONE, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };
static const RenderPass PASS_HOLO_IMAGE =
    { false, true, false, true, false, true, true,
      GL_SRC_ALPHA, GL_ONE, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };
static void DrawWorldLightFx(const Vector3& camPos)
{
    if (g_worldLightFx.empty()) return;
    static GLuint s_flareTex = 0;
    if (s_flareTex == 0) s_flareTex = LvlTex("com_sfx_flare1");
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    const float MAXD = 60.0f;
    for (const WorldLightFx& fx : g_worldLightFx)
    {
        const float dx = fx.pos.m_X - camPos.m_X, dy = fx.pos.m_Y - camPos.m_Y, dz = fx.pos.m_Z - camPos.m_Z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        if (d2 > MAXD * MAXD) continue;
        const float fade = fminf(1.0f, (MAXD - sqrtf(d2)) / 10.0f);
        if (fx.coneLen > 0.0f && fx.coneA > 0.0f)
        {
            const Vector3 a = fx.axis;
            float vx = camPos.m_X - fx.pos.m_X, vy = camPos.m_Y - fx.pos.m_Y, vz = camPos.m_Z - fx.pos.m_Z;
            float sx = a.m_Y * vz - a.m_Z * vy, sy = a.m_Z * vx - a.m_X * vz, sz = a.m_X * vy - a.m_Y * vx;
            const float sl = sqrtf(sx * sx + sy * sy + sz * sz);
            if (sl > 1e-4f)
            {
                sx /= sl; sy /= sl; sz /= sl;
                const float L1 = fx.coneLen, L2 = fx.coneLen + fmaxf(0.5f, fx.coneFade);
                const float h0 = fx.w0 * 0.5f, h1 = fx.w1 * 0.5f, h2 = h1 * (L2 / fmaxf(L1, 0.01f));
                const float A = fminf(1.0f, fx.coneA + 0.15f) * fade;
                auto P = [&](float t, float h, float side, float al) {
                    ImmColor(fx.r, fx.g, fx.b, al);
                    ImmVert(fx.pos.m_X + a.m_X * t + sx * h * side, fx.pos.m_Y + a.m_Y * t + sy * h * side, fx.pos.m_Z + a.m_Z * t + sz * h * side); };
                ApplyPass(PASS_HOLO_BEAM_FX);
                ImmBegin();
                P(0, h0, -1, A); P(0, h0, 1, A); P(L1, h1, -1, A * 0.6f); P(L1, h1, 1, A * 0.6f); P(L2, h2, -1, 0.0f); P(L2, h2, 1, 0.0f);
                ImmEnd();
            }
        }
        if (fx.flareI > 0.0f && s_flareTex != 0)
        {
            const float k = fminf(1.0f, fx.flareI * 2.5f) * fade;
            DrawBeamFlare(fx.pos, camPos, s_flareTex, fx.r * k, fx.g * k, fx.b * k, fx.flareSize);
        }
    }
    glDisableClientState(GL_COLOR_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
}
static void DrawCommandPostHolograms(float dt, const Vector3& camPos, const float view[16], const std::vector<ModelData>& uniqueModels)
{
    if (!g_cpHoloEnabled || !g_cpHolo.read) return;
    if (g_cpHoloState.size() != g_commandPosts.size()) g_cpHoloState.assign(g_commandPosts.size(), CpHoloState());
    static float s_clock = 0.0f; s_clock += dt;
    static uint32_t rng = 0x2545f491u;
    auto rnd = [&]() { rng = rng * 1664525u + 1013904223u; return (float)(rng >> 8) / 16777216.0f; };
    static GLuint s_flareTex = 0;
    if (s_flareTex == 0) s_flareTex = LvlTex("com_sfx_flare1");
    float rx = view[0], rz = view[8];
    const float rl = sqrtf(rx * rx + rz * rz);
    if (rl < 1e-4f) { rx = 1.0f; rz = 0.0f; } else { rx /= rl; rz /= rl; }
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    for (size_t i = 0; i < g_commandPosts.size(); ++i)
    {
        const CommandPostState& cp = g_commandPosts[i];
        CpHoloState& st = g_cpHoloState[i];
        if (!cp.holo) continue;
        if (st.shownTeam == -99) st.shownTeam = cp.team;
        else if (st.shownTeam != cp.team) { st.shownTeam = cp.team; st.sinceChange = 0.0f; }
        if (st.sinceChange < 1.0e8f) st.sinceChange += dt;
        const float dx = cp.position.m_X - camPos.m_X, dy = cp.position.m_Y - camPos.m_Y, dz = cp.position.m_Z - camPos.m_Z;
        const float dist = sqrtf(dx * dx + dy * dy + dz * dz);
        if (dist > g_cpHolo.visibleDist) continue;
        float on = CpHoloOnFraction(i) * fminf(1.0f, (g_cpHolo.visibleDist - dist) / 20.0f);
        if (g_skyFarU[0] > 0.5f && g_fogEnd > g_fogStart) on *= fminf(1.0f, fmaxf(0.0f, (g_fogEnd - dist) / (g_fogEnd - g_fogStart)));
        if (on <= 0.0f) continue;
        float c[3]; CpHoloColour(cp.team, c);
        const float baseY = cp.position.m_Y + g_cpHolo.emitterY;
        const float imgY = cp.position.m_Y + g_cpHolo.height;
        const float imgHalf = 0.31f * g_cpHolo.size;
        if (g_cpHolo.beamI > 0.0f)
        {
            ApplyPass(PASS_HOLO_BEAM);
            const float w0 = g_cpHolo.beamWidth0 * 0.5f, w1 = imgHalf;
            const float aBot = fminf(1.0f, 0.55f * g_cpHolo.beamI * on), aTop = fminf(1.0f, 0.12f * g_cpHolo.beamI * on);
            ImmBegin();
            ImmColor(c[0], c[1], c[2], aBot);
            ImmVert(cp.position.m_X - rx * w0, baseY, cp.position.m_Z - rz * w0);
            ImmVert(cp.position.m_X + rx * w0, baseY, cp.position.m_Z + rz * w0);
            ImmColor(c[0], c[1], c[2], aTop);
            ImmVert(cp.position.m_X - rx * w1, imgY, cp.position.m_Z - rz * w1);
            ImmVert(cp.position.m_X + rx * w1, imgY, cp.position.m_Z + rz * w1);
            ImmEnd();
        }
        if (g_cpHolo.flareI > 0.0f && s_flareTex != 0)
            DrawBeamFlare(Vector3(cp.position.m_X, baseY, cp.position.m_Z), camPos, s_flareTex,
                          c[0] * g_cpHolo.flareI * on, c[1] * g_cpHolo.flareI * on, c[2] * g_cpHolo.flareI * on, 2.0f);
        const char* fac = CpHoloFaction(cp.team);
        auto mit = (fac != nullptr) ? g_cpHolo.iconModel.find(fac) : g_cpHolo.iconModel.end();
        if (mit == g_cpHolo.iconModel.end() || mit->second >= uniqueModels.size()) continue;
        static float s_flick[64] = {}, s_flickA[64] = {};
        float alpha = g_cpHolo.flickerMax;
        if (i < 64)
        {
            if (s_flick[i] > 0.0f) { s_flick[i] -= dt; alpha = s_flickA[i]; }
            else if (rnd() < g_cpHolo.flickerRate * dt * 30.0f) { s_flick[i] = 0.1f; s_flickA[i] = g_cpHolo.flickerMin + rnd() * (g_cpHolo.flickerMax - g_cpHolo.flickerMin); }
        }
        const ModelData& md = uniqueModels[mit->second];
        ApplyPass(PASS_HOLO_IMAGE);
        glColor4f(c[0], c[1], c[2], alpha * on);
        glPushMatrix();
        glTranslatef(cp.position.m_X, imgY, cp.position.m_Z);
        glRotatef(fmodf((s_clock * g_cpHolo.rotateRate + 0.37f * (float)i) * 360.0f, 360.0f), 0.0f, 1.0f, 0.0f);
        glScalef(g_cpHolo.size, g_cpHolo.size, g_cpHolo.size);
        glEnableClientState(GL_VERTEX_ARRAY);
        glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
        for (const SegmentData& sd : md.segments)
        {
            if (sd.interleavedVbo == 0 || sd.indexVbo == 0 || sd.iCount == 0) continue;
            glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
            glVertexPointer(3, GL_FLOAT, 32, (const void*)0);
            if (sd.texId != 0)
            {
                glEnableClientState(GL_TEXTURE_COORD_ARRAY);
                glTexCoordPointer(2, GL_FLOAT, 32, (const void*)24);
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, sd.texId);
            }
            else { glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisable(GL_TEXTURE_2D); }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
            glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
        glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
        glPopMatrix();
    }
    ApplyPass(PASS_WORLD_BASELINE);
}

static const RenderPass PASS_MUZZLE_FLASH =
    { false, true, false, true, false, false, true,
      GL_SRC_ALPHA, GL_ONE, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };
static void DrawMuzzleFlashes(const std::vector<ModelData>& uniqueModels)
{
    if (g_flashDraws.empty() || g_muzzleFlashModel >= uniqueModels.size()) return;
    const ModelData& md = uniqueModels[g_muzzleFlashModel];
    ApplyPass(PASS_MUZZLE_FLASH);
    glEnableClientState(GL_VERTEX_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_COLOR_ARRAY);
    for (const MuzzleFlashDraw& f : g_flashDraws)
    {
        const Vector3& d = f.d;
        const Vector3 x(-d.m_Z, 0.0f, d.m_X);
        const Vector3 y(d.m_Y * x.m_Z - d.m_Z * x.m_Y, d.m_Z * x.m_X - d.m_X * x.m_Z, d.m_X * x.m_Y - d.m_Y * x.m_X);
        const float R = f.radius;
        const float m[16] = { x.m_X * R, x.m_Y * R, x.m_Z * R, 0.0f,  y.m_X * R, y.m_Y * R, y.m_Z * R, 0.0f,
                              d.m_X * R, d.m_Y * R, d.m_Z * R, 0.0f,  f.p.m_X, f.p.m_Y, f.p.m_Z, 1.0f };
        glColor4f(f.r, f.g, f.b, f.a);
        glPushMatrix();
        glMultMatrixf(m);
        for (const SegmentData& sd : md.segments)
        {
            if (sd.interleavedVbo == 0 || sd.indexVbo == 0 || sd.iCount == 0) continue;
            glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
            glVertexPointer(3, GL_FLOAT, 32, (const void*)0);
            if (sd.texId != 0)
            {
                glEnableClientState(GL_TEXTURE_COORD_ARRAY);
                glTexCoordPointer(2, GL_FLOAT, 32, (const void*)24);
                glEnable(GL_TEXTURE_2D);
                glBindTexture(GL_TEXTURE_2D, sd.texId);
            }
            else { glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisable(GL_TEXTURE_2D); }
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
            glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
        }
        glPopMatrix();
    }
    glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
    glBindBuffer(GL_ARRAY_BUFFER, 0);
    glDisableClientState(GL_TEXTURE_COORD_ARRAY); glDisableClientState(GL_VERTEX_ARRAY);
    ApplyPass(PASS_WORLD_BASELINE);
}

static void DrawGroundGlow(const Vector3& groundPos, float radius, GLuint texId, float r, float g, float b)
{
    if (texId == 0) return;
    ApplyPass(PASS_TRACER);
    glBindTexture(GL_TEXTURE_2D, texId);
    ImmColor(r, g, b, 0.5f);
    const float y = groundPos.m_Y + 0.03f;
    ImmBegin();
    ImmTex(0.0f, 0.0f); ImmVert(groundPos.m_X - radius, y, groundPos.m_Z - radius);
    ImmTex(0.0f, 1.0f); ImmVert(groundPos.m_X - radius, y, groundPos.m_Z + radius);
    ImmTex(1.0f, 0.0f); ImmVert(groundPos.m_X + radius, y, groundPos.m_Z - radius);
    ImmTex(1.0f, 1.0f); ImmVert(groundPos.m_X + radius, y, groundPos.m_Z + radius);
    ImmEnd();
    ApplyPass(PASS_WORLD_BASELINE);
}

static uint32_t g_aiFireHeldForTurn = 0;
static uint32_t g_aiTurningFrames = 0;
static uint32_t g_aiHoldForPlanFrames = 0;

enum AIAbilityKind { ABIL_NONE = 0, ABIL_GRENADE, ABIL_DISPENSER, ABIL_BUFF, ABIL_DEBUFF, ABIL_MINE };
static const char* AIAbilityName(int k)
{
    switch (k) { case ABIL_GRENADE: return "grenade"; case ABIL_DISPENSER: return "dispenser"; case ABIL_BUFF: return "buff";
                 case ABIL_DEBUFF: return "debuff"; case ABIL_MINE: return "mine"; default: return "none"; }
}
struct PlayerEffectRequest { float timer = 0.0f; float value = 0.0f; };
static PlayerEffectRequest g_aiBuffForPlayer, g_aiPoisonForPlayer, g_aiRegenForPlayer;
static PlayerEffectRequest g_aiOffenseForPlayer;

static float AIThrowClipSec(bool overhand)
{
    static float s_sec[2] = { -1.0f, -1.0f };
    float& v = s_sec[overhand ? 1 : 0];
    if (v < 0.0f)
    {
        v = overhand ? 41.0f / 30.0f : 31.0f / 30.0f;
        const CRCChecksum crc = CRC::CalcLowerCRC(overhand ? "human_rifle_stand_shoot_secondary2" : "human_rifle_stand_shoot_secondary");
        for (const AnimationBank* b : { g_soldierAnimBank0, g_soldierAnimBank1 })
        {
            uint32_t f = 0, bones = 0;
            if (b != nullptr && b->GetAnimationMetadata(crc, f, bones) && f > 0) { v = (float)f / 30.0f; break; }
        }
    }
    return v;
}

static void StartAIAction(AIUnitState& au, int kind, int weaponIndex, bool overhand, const Vector3& dir, const Vector3& facePos)
{
    const float clip = AIThrowClipSec(overhand);
    const float windup = g_weaponTable[(size_t)weaponIndex].initialSalvoDelay;
    au.actionKind = kind; au.actionWeapon = weaponIndex; au.actionOverhand = overhand;
    au.actionReleased = false; au.actionElapsed = 0.0f; au.actionTimer = clip;
    au.actionReleaseDelay = (windup > 0.0f && windup < clip) ? windup : clip * 0.4f;
    au.actionDir = dir; au.actionFacePos = facePos;
    au.throwPoseTimer = clip;
}
static uint32_t g_aiAbilityUses[6] = {};

enum AITargetKindM11 { AI_TGT_PERSON = 0, AI_TGT_DROIDEKA = 1, AI_TGT_VEHICLE = 2 };
static int AIHealthTypeOfKind(int kind)
{
    return kind == AI_TGT_VEHICLE ? 3 : (kind == AI_TGT_DROIDEKA ? 2 : 0);
}
static bool AIWeaponTargets(const WeaponStats& w, int kind)
{
    const unsigned mask = (w.aiTargetPerson ? 1u : 0u) | (w.aiTargetDroid ? 4u : 0u) | (w.aiTargetVehicle ? 8u : 0u);
    if (mask & (1u << AIHealthTypeOfKind(kind))) return true;
    return kind == AI_TGT_DROIDEKA && (mask & 8u) != 0u;
}
static int AITargetKindFrom(bool inVehicle, bool droideka)
{
    return inVehicle ? AI_TGT_VEHICLE : (droideka ? AI_TGT_DROIDEKA : AI_TGT_PERSON);
}
static bool AIForcePickOld()
{
    static int s = -1;
    if (s < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s = strstr(ab, "aiforcepickold") ? 1 : 0; }
    return s == 1;
}
static bool AIUsableGun(const WeaponStats& w)
{
    if (!AIForcePickOld() && (w.weaponClassLabel == "meleethrow" || w.isAreaEffect)) return false;
    return !w.ordIsThrown && !w.isBuffWeapon && !w.isDebuffWeapon && !w.isPickupType && !w.isDetonatorType && !w.offhandWeapon;
}
static float AIWeaponDps(const WeaponStats& w)
{
    const float hit = fmaxf(w.maxDamage, 0.0f);
    if (hit <= 0.0f) return 0.0f;
    const float sps = (float)(w.shotsPerSalvo > 0 ? w.shotsPerSalvo : 1);
    const float delay = fmaxf(w.shotDelay, 0.001f);
    if (w.reloadTime <= 0.0f || w.roundsPerClip <= 0.0f) return sps * hit / delay;
    return w.roundsPerClip * hit / (floorf(w.roundsPerClip / sps) * delay + w.reloadTime);
}
static bool AIVehicleAdmitOld()
{
    static int s = -1;
    if (s < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s = strstr(ab, "vehadmitold") ? 1 : 0; }
    return s == 1;
}
static bool AISoldierAdmitsVehicleTarget(const WeaponStats& w, float targetHp, float targetSpeed)
{
    if (AIVehicleAdmitOld()) return true;
    if (w.weaponClassLabel == "melee" || w.weaponClassLabel == "meleethrow") return true;
    const float dps = AIWeaponDps(w);
    if (dps > 0.0f && targetHp > 0.0f && dps * 10.0f > targetHp * 0.5f) return true;
    const std::string& lab = w.ordClassLabel;
    if (lab == "grenade" || lab == "sticky") return targetSpeed * targetSpeed < 144.0f;
    return lab == "beam" || lab == "haywire" || lab == "missile" || lab == "shell";
}

static std::map<std::string, uint32_t> g_dekaWeapShots;
static uint32_t g_dekaWeapTotal = 0;
static int AIWeaponPickOld()
{
    static int s_old = -1;
    if (s_old < 0)
    {
        char ab[512] = {};
        if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
        s_old = (strstr(ab, "dekaweapold") || strstr(ab, "dwold")) ? 1 : 0;
    }
    return s_old;
}
static int AIPickWeaponFor(const PlacedInstance& pi, int kind, float dist, float vehHp = -1.0f, float vehSpeed = 0.0f)
{
    const bool oldRule = AIWeaponPickOld() != 0 || kind == AI_TGT_VEHICLE;
    const bool vehAdmit = (kind == AI_TGT_VEHICLE);
    if (oldRule)
    {
        if (pi.weaponIndex >= 0 && (size_t)pi.weaponIndex < g_weaponTable.size()
            && (kind == AI_TGT_VEHICLE ? (g_weaponTable[(size_t)pi.weaponIndex].aiTargetVehicle
                                          && AISoldierAdmitsVehicleTarget(g_weaponTable[(size_t)pi.weaponIndex], vehHp, vehSpeed))
                                       : (g_weaponTable[(size_t)pi.weaponIndex].aiTargetPerson || g_weaponTable[(size_t)pi.weaponIndex].aiTargetDroid)))
            return pi.weaponIndex;
    }
    auto lit = g_unitClassLoadout.find(pi.unitClass);
    if (lit == g_unitClassLoadout.end()) return oldRule ? -1 : (pi.weaponIndex >= 0 && (size_t)pi.weaponIndex < g_weaponTable.size()
        && AIWeaponTargets(g_weaponTable[(size_t)pi.weaponIndex], kind) ? pi.weaponIndex : -1);
    int bestIn = -1, bestOut = -1;
    float dmgIn = -1.0f, dmgOut = -1.0f;
    bool multiIn = false, multiOut = false;
    for (size_t si = 0; si < lit->second.slotWeapon.size(); ++si)
    {
        const int wi = lit->second.slotWeapon[si];
        if (wi < 0 || (size_t)wi >= g_weaponTable.size()) continue;
        if (IsAwardSlot(lit->second, si)) continue;
        const WeaponStats& w = g_weaponTable[(size_t)wi];
        if (!AIUsableGun(w) || !AIWeaponTargets(w, kind)) continue;
        if (vehAdmit && !AISoldierAdmitsVehicleTarget(w, vehHp, vehSpeed)) continue;
        if (oldRule) return wi;
        const float dmg = AIWeaponDps(w);
        const int slotAmmo = (si < lit->second.slotAmmo.size()) ? lit->second.slotAmmo[si] : 0;
        const float maxAmmo = (w.roundsPerClip <= 0.0f) ? 1.0e6f
                            : w.roundsPerClip * (float)(slotAmmo > 1 ? slotAmmo : 1);
        const bool multi = maxAmmo > 2.0f;
        const bool better = dmg > dmgIn;
        if (dist > w.minRange && w.maxRange > dist)
        {
            const bool use = (bestIn < 0) || (multiIn ? (multi && better) : (multi || better));
            if (use) { bestIn = wi; dmgIn = dmg; multiIn = multi; }
        }
        else if (bestIn < 0 && dist <= w.maxRange + g_soldierMaxSpeed * 5.0f)
        {
            const bool use = (bestOut < 0) || (multiOut ? (multi && dmg > dmgOut) : (multi || dmg > dmgOut));
            if (use) { bestOut = wi; dmgOut = dmg; multiOut = multi; }
        }
    }
    if (bestIn >= 0) return bestIn;
    return bestOut;
}

static const float kMeleeThrowDamage = 400.0f;
static const float kMeleeThrowVelocity = 30.0f;
static const float kMeleeThrowLifeSpan = 1.333f;
static const float kMeleeThrowReturn = 0.8f;
static const float kMeleeThrowWidth = 0.75f;
static float AIMeleeThrowDps(float dist)
{
    if (kMeleeThrowVelocity <= 0.0f) return 0.0f;
    const float impact = fmaxf(dist, 0.01f) / kMeleeThrowVelocity;
    return kMeleeThrowDamage / (impact * 2.0f);
}
static int AIPickMeleeThrowFor(const PlacedInstance& pi, float dist)
{
    if (AIForcePickOld()) return -1;
    auto lit = g_unitClassLoadout.find(pi.unitClass);
    if (lit == g_unitClassLoadout.end()) return -1;
    int best = -1; float bestDps = -1.0f;
    for (size_t si = 0; si < lit->second.slotWeapon.size(); ++si)
    {
        const int wi = lit->second.slotWeapon[si];
        if (wi < 0 || (size_t)wi >= g_weaponTable.size()) continue;
        if (IsAwardSlot(lit->second, si)) continue;
        const WeaponStats& w = g_weaponTable[(size_t)wi];
        if (w.weaponClassLabel != "meleethrow") continue;
        if (!AIWeaponTargets(w, AI_TGT_PERSON)) continue;
        if (!(dist > w.minRange && w.maxRange > dist)) continue;
        const float dps = AIMeleeThrowDps(dist);
        if (dps > bestDps) { best = wi; bestDps = dps; }
    }
    return best;
}
static int AIPickChokeFor(const PlacedInstance& pi)
{
    auto lit = g_unitClassLoadout.find(pi.unitClass);
    if (lit == g_unitClassLoadout.end()) return -1;
    for (size_t si = 0; si < lit->second.slotWeapon.size(); ++si)
    {
        const int wi = lit->second.slotWeapon[si];
        if (wi < 0 || (size_t)wi >= g_weaponTable.size()) continue;
        if (IsAwardSlot(lit->second, si)) continue;
        const WeaponStats& w = g_weaponTable[(size_t)wi];
        if (w.isAreaEffect && w.aeHold && w.aeRange > 0.0f) return wi;
    }
    return -1;
}

static void HiddenBoltImpact(const WeaponStats& w, const Vector3& at)
{
    if (!w.ordImpactEffect.empty()) SpawnEffect(w.ordImpactEffect, at, 16);
    if (!w.hiddenExpEffect.empty()) SpawnEffect(w.hiddenExpEffect, at, 16);
    if (!g_listenerValid) return;
    const float dx = g_listenerPos.m_X - at.m_X, dy = g_listenerPos.m_Y - at.m_Y, dz = g_listenerPos.m_Z - at.m_Z;
    const float ld = sqrtf(dx * dx + dy * dy + dz * dz);
    if (w.hiddenExpSoundIsFire && w.fireSoundClip >= 0 && ld < 200.0f)
        PlaySoundClip(w.fireSoundClip, 20.0f / (20.0f + 2.0f * fmaxf(0.0f, ld - 20.0f)), SOUND_OWNER_NONE, RandomWeaponFirePitchRate());
    else if (!w.hiddenExpSoundIsFire && !w.hiddenExpSound.empty())
        PlayExplosionSound(FindExpSoundDef(w.hiddenExpSound), ld);
}

static void FireFatRayWave(const Vector3& origin, const Vector3& dir, const WeaponStats& w, int weaponIdx, int shooterTeam,
                           size_t shooterAi, float stopDist, std::vector<PlacedInstance>& placedRef)
{
    const float len = (w.secRange > 0.1f) ? w.secRange : 25.0f;
    const float rayEnd = fminf(len, fmaxf(0.0f, stopDist));
    const float vel = (w.secVel > 0.1f) ? w.secVel : 100.0f;
    const bool oldRule = AutotestHas("fatrayold");
    const bool dbg = AutotestHas("geofat");
    struct FatHit { float t, f, d; size_t ui; bool player; };
    std::vector<FatHit> hits;
    const float retailR = (w.secRayRadius > 0.01f) ? w.secRayRadius : 1.0f;
    auto testBody = [&](const Vector3& body, float& tOut, float& fOut, float& dOut) -> bool {
        const float cx = body.m_X - origin.m_X, cy = body.m_Y - origin.m_Y, cz = body.m_Z - origin.m_Z;
        const float t = cx * dir.m_X + cy * dir.m_Y + cz * dir.m_Z;
        if (t <= 0.0f || t > rayEnd) return false;
        const float px = cx - dir.m_X * t, py = cy - dir.m_Y * t, pz = cz - dir.m_Z * t;
        const float d = sqrtf(px * px + py * py + pz * pz);
        const float r = oldRule ? fmaxf(0.75f, w.secRayRadius * t / len) : retailR;
        if (d >= r) return false;
        tOut = t; fOut = 1.0f - d / r; dOut = d;
        return true;
    };
    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        if (ui == shooterAi) continue;
        const AIUnitState& au = g_aiUnits[ui];
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& up = placedRef[au.placedIndex];
        if (up.team < 1 || !IsHostile(shooterTeam, up.team) || (up.inVehicle && !up.riderExposed)) continue;
        float t = 0.0f, f = 0.0f, d = 0.0f;
        if (!testBody(Vector3(up.position.m_X, up.position.m_Y + 1.0f, up.position.m_Z), t, f, d)) continue;
        hits.push_back(FatHit{ t, f, d, ui, false });
    }
    float pt = 0.0f, pf = 0.0f, pd = 0.0f;
    const bool playerIn = g_playerBlastPosValid && g_playerVehicle < 0 && g_playerTeamForScripts >= 1
        && IsHostile(shooterTeam, g_playerTeamForScripts)
        && testBody(Vector3(g_playerBlastPos.m_X, g_playerBlastPos.m_Y + 1.0f, g_playerBlastPos.m_Z), pt, pf, pd);
    if (playerIn) hits.push_back(FatHit{ pt, pf, pd, SIZE_MAX, true });
    if (oldRule)
    {
        for (const FatHit& h : hits)
        {
            if (h.player) { g_playerBlastDamagePending += w.secMaxDamage * w.secPersonScale; continue; }
            g_damageSource = (shooterAi == SIZE_MAX) ? "player sound wave" : "sound wave";
            g_damageByAi = (shooterAi == SIZE_MAX) ? -2 : (int)shooterAi;
            ApplyDamageToAIUnit(h.ui, w.secMaxDamage * (placedRef[g_aiUnits[h.ui].placedIndex].isDroideka ? w.secDroidScale : w.secPersonScale), placedRef);
            g_damageByAi = -2;
            g_damageSource = nullptr;
        }
    }
    else
    {
        std::sort(hits.begin(), hits.end(), [](const FatHit& a, const FatHit& b) { return a.t < b.t; });
        float dam = w.secMaxDamage;
        const float minDam = w.secMinDamage;
        for (const FatHit& h : hits)
        {
            const float dealt = dam * h.f;
            if (h.player) g_playerBlastDamagePending += dealt;
            else
            {
                g_damageSource = (shooterAi == SIZE_MAX) ? "player sound wave" : "sound wave";
                g_damageByAi = (shooterAi == SIZE_MAX) ? -2 : (int)shooterAi;
                ApplyDamageToAIUnit(h.ui, dealt, placedRef);
                g_damageByAi = -2;
                g_damageSource = nullptr;
            }
            dam = fmaxf(dam - w.secDamageDeduction * h.f, minDam);
        }
    }
    if (dbg)
    {
        static uint32_t s_geoFatN = 0;
        if (s_geoFatN < 400)
        {
            ++s_geoFatN;
            const char* who = (shooterAi == SIZE_MAX) ? "player" : "ai";
            checkpointf("GEOFAT %s %d team %d%s: ray %.1f m, %u hit(s), R %.2f", who, (int)shooterAi, shooterTeam,
                        oldRule ? " [old port law]" : "", rayEnd, (unsigned)hits.size(), retailR);
            if (s_geoFatN < 120)
                for (const FatHit& h : hits)
                    checkpointf("GEOFAT   hit %s %d at t %.2f d %.2f f %.2f", h.player ? "player" : "ai", h.player ? -1 : (int)h.ui, h.t, h.d, h.f);
        }
    }
    const uint32_t id = SpawnRealOrdnance(origin, dir, weaponIdx, false, shooterAi, 0.0f);
    for (ActiveOrdnance& o : g_activeOrdnance)
        if (o.id == id)
        {
            o.visualOnly = true;
            o.vel = Vector3(dir.m_X * vel, dir.m_Y * vel, dir.m_Z * vel);
            o.lifeRemaining = fmaxf(0.05f, rayEnd / vel);
        }
    if (id != 0 && !w.secTrail.empty()) SpawnEffectAttached(w.secTrail, origin, id);
}

static void AddLightningBolt(const Vector3& a, const Vector3& b, float life)
{
    const int kSeg = 6;
    Vector3 prev = a;
    const float dx = b.m_X - a.m_X, dy = b.m_Y - a.m_Y, dz = b.m_Z - a.m_Z;
    const float len = sqrtf(dx * dx + dy * dy + dz * dz);
    const float jag = fminf(0.6f, len * 0.06f);
    for (int i = 1; i <= kSeg; ++i)
    {
        const float t = (float)i / (float)kSeg;
        Vector3 p(a.m_X + dx * t, a.m_Y + dy * t, a.m_Z + dz * t);
        if (i < kSeg)
        {
            p.m_X += ((float)rand() / RAND_MAX * 2.0f - 1.0f) * jag;
            p.m_Y += ((float)rand() / RAND_MAX * 2.0f - 1.0f) * jag;
            p.m_Z += ((float)rand() / RAND_MAX * 2.0f - 1.0f) * jag;
        }
        ActiveBeam bm;
        bm.a = prev; bm.b = p; bm.life = life; bm.width = 0.10f; bm.noFlare = true;
        bm.r = 0.65f; bm.g = 0.75f; bm.bl = 1.0f; bm.tex = g_laserTexBlue;
        if (g_beams.size() >= 96) g_beams.erase(g_beams.begin());
        g_beams.push_back(bm);
        prev = p;
    }
}
static bool ForceOldToken() { return SaberTokenRead("forceold") != 0; }

static bool PushNoChokeOld()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "pushnochokeold")) s = 1; } }
    return s == 1;
}
struct ForceChokeChannel
{
    bool  active = false;
    bool  latched = false;
    int   weapon = -1;
    int   target = -1;
    float retarget = 0.0f;
    float delay = 0.0f;
    float dmgTotal = 0.0f;
    float logT = 0.0f;
    float elapsed = 0.0f;
    float energyAtStart = 0.0f;
    bool  castLogged = false;
};
static ForceChokeChannel g_playerChoke;
struct HeldEmitterChannel { bool active = false; int weapon = -1; float delay = 0.0f, shotT = 0.0f, elapsed = 0.0f, energyAtStart = 0.0f; int shots = 0, hits = 0; };
static HeldEmitterChannel g_playerHeldEmit;
static bool g_playerEnergyOverheat = false;

static bool ChokeDbgToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "chokedbg")) s = 1; } }
    return s == 1;
}
static int ForceChokeAcquire(const Vector3& origin, const Vector3& dir, const WeaponStats& w, int shooterTeam,
                             const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef, float* outD)
{
    const float halfCos = cosf(fminf(89.0f, w.aeRadius) * 3.14159265f / 180.0f);
    const float rad = PLAYER_COLLISION_RADIUS;
    int best = -1; float bestD = 1e30f;
    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        const AIUnitState& au = g_aiUnits[ui];
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& up = placedRef[au.placedIndex];
        if (up.team < 1 || !IsHostile(shooterTeam, up.team) || (up.inVehicle && !up.riderExposed)) continue;
        const float dx = up.position.m_X - origin.m_X, dy = (up.position.m_Y + 1.0f) - origin.m_Y, dz = up.position.m_Z - origin.m_Z;
        const float d = sqrtf(dx * dx + dy * dy + dz * dz);
        const bool dbg = ChokeDbgToken();
        if (d > w.aeRange + rad || d < 0.01f || d > bestD) { if (dbg) checkpointf("CHOKEDBG AI %u skip dist %.2f (range %.1f, best %.2f)", (unsigned)ui, d, w.aeRange, bestD); continue; }
        const float fwd = dx * dir.m_X + dy * dir.m_Y + dz * dir.m_Z;
        if (fwd <= 0.0f || fwd / d < halfCos) { if (dbg) checkpointf("CHOKEDBG AI %u skip angle fwd %.2f d %.2f cos %.3f < %.3f", (unsigned)ui, fwd, d, fwd / d, halfCos); continue; }
        if (w.aeHeight > 0.0f)
        {
            const float hgt = sqrtf(fmaxf(0.0f, d * d - fwd * fwd));
            if (hgt > w.aeHeight * 0.5f + rad) { if (dbg) checkpointf("CHOKEDBG AI %u skip height %.2f > %.2f", (unsigned)ui, hgt, w.aeHeight * 0.5f + rad); continue; }
        }
        float hd; Vector3 hp; size_t losIdx = SIZE_MAX;
        if (FireRayHitTest(origin, Vector3(dx / d, dy / d, dz / d), fmaxf(0.05f, d - rad), uniqueModels, placedRef, hd, hp, SIZE_MAX, true, &losIdx))
        {
            if (dbg)
            {
                const PlacedInstance* lp = (losIdx < placedRef.size()) ? &placedRef[losIdx] : nullptr;
                checkpointf("CHOKEDBG AI %u skip LOS hit at %.2f of %.2f (instance %d %s \"%s\" at %.1f,%.1f,%.1f, target %d) - T1d ignores the target itself",
                            (unsigned)ui, hd, d, (int)losIdx, lp ? (lp->isSoldier ? "soldier" : (lp->isVehicle ? "vehicle" : "world")) : "-",
                            lp ? lp->instName.c_str() : "-", lp ? lp->position.m_X : 0.0f, lp ? lp->position.m_Y : 0.0f, lp ? lp->position.m_Z : 0.0f,
                            (int)au.placedIndex);
            }
            continue;
        }
        best = (int)ui; bestD = d;
    }
    if (outD) *outD = (best >= 0) ? bestD : 0.0f;
    return best;
}

static int ForceChokeFrame(ForceChokeChannel& ch, const Vector3& origin, const Vector3& dir, const WeaponStats& w,
                           int shooterTeam, const std::vector<ModelData>& uniqueModels,
                           std::vector<PlacedInstance>& placedRef, float dt, int* firstHitTeam)
{
    if (!ch.active) return 0;
    ch.elapsed += dt;
    if (ch.delay > 0.0f) { ch.delay -= dt; if (ch.delay > 0.0f) return 0; }
    ch.retarget -= dt;
    const bool reacquire = (ch.target < 0) || ch.retarget <= 0.0f;
    if (reacquire)
    {
        float d = 0.0f;
        const int t = ForceChokeAcquire(origin, dir, w, shooterTeam, uniqueModels, placedRef, &d);
        ch.retarget = 0.3333f;
        if (t != ch.target)
            checkpointf("HEROFORCE choke CAST: weapon \"%s\" target AI %d \"%s\" at %.1f m (acquired %.2f s into the hold)",
                        w.name.c_str(), t,
                        (t >= 0 && g_aiUnits[(size_t)t].placedIndex < placedRef.size()) ? placedRef[g_aiUnits[(size_t)t].placedIndex].unitClass.c_str() : "-",
                        d, ch.elapsed);
        ch.target = t;
        if (t < 0)
        {
            ch.retarget = 0.0f;
            return -1;
        }
    }
    if (ch.target < 0 || (size_t)ch.target >= g_aiUnits.size()) { ch.target = -1; ch.retarget = 0.0f; return -1; }
    AIUnitState& au = g_aiUnits[(size_t)ch.target];
    const PlacedInstance& up = placedRef[au.placedIndex];
    if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size())
    {
        checkpointf("HEROFORCE choke: target AI %d went down - re-acquiring", ch.target);
        ch.target = -1; ch.retarget = 0.0f;
        return 0;
    }
    au.chokeTimer = fmaxf(au.chokeTimer, 0.5f); au.chokeAnim = true;
    const float dmg = w.aeDamage * dt * fminf(1.0f, fmaxf(0.0f, w.aeFalloff));
    if (firstHitTeam) *firstHitTeam = up.team;
    ch.dmgTotal += dmg;
    if (dmg > 0.0f)
    {
        g_damageSource = "force choke";
        ApplyDamageToAIUnit((size_t)ch.target, dmg, placedRef);
        g_damageSource = nullptr;
    }
    ch.logT -= dt;
    if (ch.logT <= 0.0f)
    {
        ch.logT = 1.0f;
        const float ddx = up.position.m_X - origin.m_X, ddy = (up.position.m_Y + 1.0f) - origin.m_Y, ddz = up.position.m_Z - origin.m_Z;
        checkpointf("HEROFORCE choke HELD: AI %d \"%s\" %.1f m, state 14 (input lock 0.5s mask 7, anim \"%s\"), "
                    "150/s over %.2fs = %.0f damage, hp %.0f/%.0f",
                    ch.target, up.unitClass.c_str(), sqrtf(ddx * ddx + ddy * ddy + ddz * ddz),
                    w.aeAnim.empty() ? "human_choking" : w.aeAnim.c_str(),
                    ch.elapsed, ch.dmgTotal, au.health, au.maxHealth);
    }
    return 1;
}

static int FireChoke(const Vector3& origin, const Vector3& dir, const WeaponStats& w, int shooterTeam,
                     const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef, int* firstHitTeam)
{
    float d = 0.0f;
    const int best = ForceChokeAcquire(origin, dir, w, shooterTeam, uniqueModels, placedRef, &d);
    if (best < 0) return 0;
    const PlacedInstance& up = placedRef[g_aiUnits[(size_t)best].placedIndex];
    if (firstHitTeam) *firstHitTeam = up.team;
    g_damageSource = "player force choke";
    ApplyDamageToAIUnit((size_t)best, w.aeDamage, placedRef);
    g_damageSource = nullptr;
    checkpointf("HEROES choke: AI %d at %.1f m, %.0f damage (energy cost %.0f)", best, d, w.aeDamage, w.energyCost);
    return 1;
}
static void ForceApplyRadiusPush(AIUnitState& au, PlacedInstance& pi, const Vector3& vPos,
                                 float inner, float outer, float push, const WeaponStats& w, const char* why)
{
    if (au.thrown || au.life != AI_LIFE_ALIVE) return;
    const Vector3 c(pi.position.m_X, pi.position.m_Y + 1.0f, pi.position.m_Z);
    Vector3 d(c.m_X - vPos.m_X, c.m_Y - vPos.m_Y, c.m_Z - vPos.m_Z);
    const float dist = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
    if (dist < 0.0001f) return;
    const float eff = RealExplosionFalloff(dist - PLAYER_COLLISION_RADIUS * 0.5f, inner, outer);
    if (eff <= 0.0f) return;
    Vector3 vpush(d.m_X / dist, d.m_Y / dist + 0.6f, d.m_Z / dist);
    const float arg = eff * push;
    au.pushVelX = vpush.m_X * arg; au.pushVelY = vpush.m_Y * arg; au.pushVelZ = vpush.m_Z * arg;
    const float sq = au.pushVelX * au.pushVelX + au.pushVelY * au.pushVelY + au.pushVelZ * au.pushVelZ;
    const bool fly = au.pushVelY > 3.0f, tumble = sq > 64.0f;
    if (fly || tumble) AIBeginThrown(au, pi, Vector3(au.pushVelX, au.pushVelY, au.pushVelZ));
    else if (fabsf(arg) > 2.0f) { au.chokeTimer = fmaxf(au.chokeTimer, 0.5f); if (!PushNoChokeOld()) au.chokeAnim = false; }
    checkpointf("HEROFORCE %s: AI %u \"%s\" %.1f m, effect %.2f x push %.0f = (%.1f,%.1f,%.1f) m/s -> %s%s",
                why, (unsigned)(&au - g_aiUnits.data()), pi.unitClass.c_str(), dist, eff, push,
                au.pushVelX, au.pushVelY, au.pushVelZ,
                (fly ? "FLY" : tumble ? "TUMBLE" : "shoved"), (fabsf(arg) <= 2.0f ? " (input lock 0.5 s)" : ""));
}
static bool BubWidthOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "bubwidthold")) s = 1; } }
    return s == 1;
}
static bool ChokeAnimOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "chokeanimold")) s = 1; } }
    return s == 1;
}
static bool ChokeLatchOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "chokelatchold")) s = 1; } }
    return s == 1;
}
static bool LightningOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[256] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "lightningold")) s = 1; } }
    return s == 1;
}
static int FireEmitterShot(const Vector3& origin, const Vector3& dir, const WeaponStats& w, int shooterTeam, size_t shooterAi,
                           const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef, int* firstHitTeam,
                           float dmgMul = 1.0f)
{
    const float halfCos = cosf(fmaxf(1.0f, w.emConeAngle) * 0.5f * 3.14159265f / 180.0f);
    struct Cand { size_t ai; Vector3 body; int team; bool droid; bool hostile; float t, off; bool used; };
    std::vector<Cand> cands;
    auto consider = [&](size_t ai, const Vector3& feet, int team, bool droid, bool hostile)
    {
        const Vector3 body(feet.m_X, feet.m_Y + 1.0f, feet.m_Z);
        cands.push_back({ ai, body, team, droid, hostile, 0.0f, 0.0f, false });
    };
    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        if (ui == shooterAi) continue;
        const AIUnitState& au = g_aiUnits[ui];
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& up = placedRef[au.placedIndex];
        const bool hostile = IsHostile(shooterTeam, up.team);
        if (up.team < 1 || (!hostile && !w.emAffectsFriends) || (up.inVehicle && !up.riderExposed)) continue;
        consider(ui, up.position, up.team, up.isDroideka, hostile);
    }
    if (shooterAi != SIZE_MAX && g_playerBlastPosValid && g_playerVehicle < 0 && g_playerTeamForScripts >= 1 && IsHostile(shooterTeam, g_playerTeamForScripts))
        consider(SIZE_MAX, g_playerBlastPos, g_playerTeamForScripts, false, true);
    auto clearLine = [&](const Vector3& a, const Vector3& b, size_t targetPlaced = SIZE_MAX) -> bool
    {
        Vector3 d(b.m_X - a.m_X, b.m_Y - a.m_Y, b.m_Z - a.m_Z);
        const float l = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
        if (l < 0.05f) return true;
        d.m_X /= l; d.m_Y /= l; d.m_Z /= l;
        float hd; Vector3 hp; size_t losIdx = SIZE_MAX;
        if (!FireRayHitTest(a, d, l - 0.3f, uniqueModels, placedRef, hd, hp,
                            shooterAi != SIZE_MAX && shooterAi < g_aiUnits.size() ? g_aiUnits[shooterAi].placedIndex : SIZE_MAX, true, &losIdx))
            return true;
        return targetPlaced != SIZE_MAX && losIdx == targetPlaced;
    };
    std::vector<Cand*> inCone;
    for (Cand& c : cands)
    {
        const float cx = c.body.m_X - origin.m_X, cy = c.body.m_Y - origin.m_Y, cz = c.body.m_Z - origin.m_Z;
        const float dd = sqrtf(cx * cx + cy * cy + cz * cz);
        if (dd > w.emConeLen || dd < 0.01f) continue;
        const float t = (cx * dir.m_X + cy * dir.m_Y + cz * dir.m_Z);
        if (t <= 0.0f) continue;
        const float px = cx - dir.m_X * t, py = cy - dir.m_Y * t, pz = cz - dir.m_Z * t;
        const float perp = sqrtf(px * px + py * py + pz * pz);
        if (t / dd < halfCos && perp > w.emFirstRadius) continue;
        c.t = t; c.off = perp / fmaxf(1.0f, t);
        inCone.push_back(&c);
    }
    int hits = 0;
    auto hurt = [&](Cand& c, float dmg)
    {
        c.used = true; ++hits;
        if (c.hostile && firstHitTeam && hits == 1) *firstHitTeam = c.team;
        const float scaled = dmg * dmgMul * (c.droid ? w.emDroidScale : w.emPersonScale);
        if (c.hostile && scaled > 0.0f)
        {
            if (c.ai == SIZE_MAX) g_playerBlastDamagePending += scaled;
            else
            {
                g_damageSource = (shooterAi == SIZE_MAX) ? "player emitter" : "emitter";
                ApplyDamageToAIUnit(c.ai, scaled, placedRef);
                g_damageSource = nullptr;
            }
        }
        if (w.emPush != 0.0f && c.ai != SIZE_MAX && c.ai < g_aiUnits.size())
        {
            AIUnitState& au = g_aiUnits[c.ai];
            PlacedInstance& upi = placedRef[au.placedIndex];
            if (ForceOldToken())
            {
                Vector3 push(c.body.m_X - origin.m_X, 0.0f, c.body.m_Z - origin.m_Z);
                const float pl = sqrtf(push.m_X * push.m_X + push.m_Z * push.m_Z);
                if (pl > 0.01f) { push.m_X /= pl; push.m_Z /= pl; } else { push.m_X = dir.m_X; push.m_Z = dir.m_Z; }
                push.m_X *= w.emPush; push.m_Y = 1.5f; push.m_Z *= w.emPush;
                au.pushVelX += push.m_X; au.pushVelY += push.m_Y; au.pushVelZ += push.m_Z;
                const bool thrown = PushThrows(au.pushVelX, au.pushVelY, au.pushVelZ);
                if (thrown) AIBeginThrown(au, upi, push);
                checkpointf("M491 emitter push AI %u: (%.1f,%.1f,%.1f) -> vel (%.1f,%.1f,%.1f) %s",
                            (unsigned)c.ai, push.m_X, push.m_Y, push.m_Z, au.pushVelX, au.pushVelY, au.pushVelZ, thrown ? "THROWN" : "shoved");
            }
            else if (w.emPush > 0.0f)
                ForceApplyRadiusPush(au, upi, origin, w.emConeLen * 0.5f, w.emConeLen * 2.0f, w.emPush, w, "force push");
            else
            {
                Vector3 away(c.body.m_X - origin.m_X, c.body.m_Y - origin.m_Y, c.body.m_Z - origin.m_Z);
                const float al = sqrtf(away.m_X * away.m_X + away.m_Y * away.m_Y + away.m_Z * away.m_Z);
                if (al > 0.0001f) { away.m_X /= al; away.m_Y /= al; away.m_Z /= al; }
                const float radius = w.emConeLen * 1.1f;
                const Vector3 pos(origin.m_X + away.m_X * radius, origin.m_Y + away.m_Y * radius, origin.m_Z + away.m_Z * radius);
                ForceApplyRadiusPush(au, upi, pos, 0.0f, radius, -w.emPush, w, "force pull");
            }
        }
        if (!w.emSmolderFx.empty()) SpawnEffect(w.emSmolderFx, c.body, 16);
        if (!w.emExpEffect.empty()) SpawnEffect(w.emExpEffect, c.body, 16);
    };
    const bool lightning = !w.emLightning.empty();
    auto targetPlacedOf = [&](const Cand* c) -> size_t {
        return (c->ai != SIZE_MAX && c->ai < g_aiUnits.size()) ? g_aiUnits[c->ai].placedIndex : SIZE_MAX;
    };
    if (w.emNoChain)
    {
        std::sort(inCone.begin(), inCone.end(), [](const Cand* a, const Cand* b) { return a->t < b->t; });
        int denied = 0;
        for (Cand* c : inCone)
        {
            if (hits >= w.emMaxTargets) break;
            if (!clearLine(origin, c->body, targetPlacedOf(c))) { ++denied; continue; }
            hurt(*c, w.emDamage);
            if (lightning && !LightningOldToken())
            {
                const float bx = c->body.m_X - origin.m_X, by = c->body.m_Y - origin.m_Y, bz = c->body.m_Z - origin.m_Z;
                const float bl = sqrtf(bx * bx + by * by + bz * bz);
                const float k = bl > 0.75f ? (bl - 0.75f) / bl : 0.0f;
                AddLightningBolt(origin, Vector3(origin.m_X + bx * k, origin.m_Y + by * k, origin.m_Z + bz * k), 0.3f);
            }
        }
        if (shooterAi == SIZE_MAX && hits == 0 && (w.emPush != 0.0f || !w.emLightning.empty()))
        {
            float nD = 0.0f, nDot = 0.0f; size_t nAi = SIZE_MAX;
            for (const Cand* c : inCone) { nAi = c->ai; }
            (void)nAi;
            float bestD = 1e30f;
            for (const Cand& c : cands)
            {
                const float cx = c.body.m_X - origin.m_X, cy = c.body.m_Y - origin.m_Y, cz = c.body.m_Z - origin.m_Z;
                const float dd = sqrtf(cx * cx + cy * cy + cz * cz);
                if (dd < bestD) { bestD = dd; nD = dd; nDot = dd > 0.01f ? (cx * dir.m_X + cy * dir.m_Y + cz * dir.m_Z) / dd : -1.0f; }
            }
            checkpointf("HEROFORCE emitter \"%s\": 0 hits - %u candidate(s), %u in cone, %d denied by the LOS ray | "
                        "origin %.1f,%.1f,%.1f dir %.2f,%.2f,%.2f | nearest %.1f m dot %.2f | cone %.1f m x %.0f deg",
                        w.name.c_str(), (unsigned)cands.size(), (unsigned)inCone.size(), denied,
                        origin.m_X, origin.m_Y, origin.m_Z, dir.m_X, dir.m_Y, dir.m_Z, nD, nDot,
                        w.emConeLen, w.emConeAngle);
        }
    }
    else
    {
        std::sort(inCone.begin(), inCone.end(), [](const Cand* a, const Cand* b) { return a->off < b->off; });
        Cand* cur = nullptr;
        for (Cand* c : inCone) if (clearLine(origin, c->body, targetPlacedOf(c))) { cur = c; break; }
        Vector3 from = origin;
        float dmg = w.emDamage;
        while (cur != nullptr && hits < w.emMaxTargets)
        {
            hurt(*cur, dmg);
            if (lightning) AddLightningBolt(from, cur->body, 0.3f);
            from = cur->body;
            dmg = fmaxf(0.0f, dmg - w.emJumpDeduct);
            Cand* next = nullptr; float best = w.emMaxJump * w.emMaxJump;
            for (Cand& c : cands)
            {
                if (c.used) continue;
                const float jx = c.body.m_X - from.m_X, jy = c.body.m_Y - from.m_Y, jz = c.body.m_Z - from.m_Z;
                const float j2 = jx * jx + jy * jy + jz * jz;
                if (j2 < best && clearLine(from, c.body, targetPlacedOf(&c))) { best = j2; next = &c; }
            }
            cur = next;
        }
    }
    if (lightning && !LightningOldToken())
    {
        const int extra = w.emNoTargetBolts - hits;
        for (int k = 0; k < extra; ++k)
        {
            const float ry = w.emNoTargetSpread * (1.0f - 2.0f * (float)rand() / RAND_MAX);
            const float rp = w.emNoTargetSpread * (1.0f - 2.0f * (float)rand() / RAND_MAX);
            const float yaw0 = atan2f(dir.m_X, dir.m_Z) + ry;
            const float pitch0 = asinf(fmaxf(-1.0f, fminf(1.0f, dir.m_Y))) + rp;
            const Vector3 d(sinf(yaw0) * cosf(pitch0), sinf(pitch0), cosf(yaw0) * cosf(pitch0));
            float hd = w.emConeLen; Vector3 hp;
            if (!FireRayHitTest(origin, d, w.emConeLen, uniqueModels, placedRef, hd, hp, SIZE_MAX, true)) hd = w.emConeLen;
            AddLightningBolt(origin, Vector3(origin.m_X + d.m_X * hd, origin.m_Y + d.m_Y * hd, origin.m_Z + d.m_Z * hd), 0.2f);
        }
    }
    else if (lightning && hits == 0)
    {
        const Vector3 up(0.0f, 1.0f, 0.0f);
        Vector3 side(dir.m_Z, 0.0f, -dir.m_X);
        const float sl = sqrtf(side.m_X * side.m_X + side.m_Z * side.m_Z);
        if (sl > 1e-4f) { side.m_X /= sl; side.m_Z /= sl; } else side = Vector3(1.0f, 0.0f, 0.0f);
        const float spread = sqrtf(fmaxf(0.0f, 1.0f - halfCos * halfCos)) / fmaxf(0.2f, halfCos);
        for (int k = 0; k < 2; ++k)
        {
            const float reach = w.emConeLen * (0.35f + 0.3f * (float)rand() / RAND_MAX);
            const float sx = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * spread * 0.6f, sy = ((float)rand() / RAND_MAX * 2.0f - 1.0f) * spread * 0.3f;
            Vector3 d(dir.m_X + side.m_X * sx + up.m_X * sy, dir.m_Y + up.m_Y * sy, dir.m_Z + side.m_Z * sx);
            const float dl = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
            d.m_X /= dl; d.m_Y /= dl; d.m_Z /= dl;
            float hd = reach; Vector3 hp;
            if (!FireRayHitTest(origin, d, reach, uniqueModels, placedRef, hd, hp, SIZE_MAX, true)) hd = reach;
            AddLightningBolt(origin, Vector3(origin.m_X + d.m_X * hd, origin.m_Y + d.m_Y * hd, origin.m_Z + d.m_Z * hd), 0.2f);
        }
    }
    if (!w.emOwnerAimerFx.empty()) SpawnEffectAimed(w.emOwnerAimerFx, origin, dir, 24);
    return hits;
}

struct PlayerBubbleInput { bool inWorld, rolling, sprinting, jetting, airborne, rising; float maxSpeed; float width; bool flyer = false; bool flyerTrick = false; };
static float g_aiTrigClock = 0.0f;
static bool IsCannonClassLabel(const std::string& l)
{
    return l == "cannon" || l == "weapon" || l == "launcher" || l == "towcableweapon" || l == "grapplinghookweapon";
}
static bool AiTriggerAllows(AiTrigger& t, const WeaponStats& w, float skillF)
{
    const float u01 = (float)rand() / (float)RAND_MAX;
    if (w.triggerSingle)
    {
        if (g_aiTrigClock < t.rearm) return false;
        t.rearm = g_aiTrigClock + retail_ai::SingleRearm(u01, skillF);
        return true;
    }
    if (!IsCannonClassLabel(w.weaponClassLabel)) return true;
    if (t.state == 0) { t.lastEnd = g_aiTrigClock - 100.0f; t.fired = 0; t.state = 1; }
    if (t.state == 1)
    {
        t.n = retail_ai::BurstCount(w.barrageMin, w.barrageMax, u01, skillF);
        t.state = 2;
    }
    if (t.state == 2)
    {
        if (g_aiTrigClock <= t.lastEnd + retail_ai::BurstPause(w.barrageDelay, skillF)) return false;
        t.fired = 0; t.state = 3;
    }
    if (++t.fired >= t.n) { t.lastEnd = g_aiTrigClock; t.state = 1; }
    return true;
}
static void TickAISpread(const std::vector<PlacedInstance>& placedRef, float dt)
{
    g_aiTrigClock += dt;
    for (AIUnitState& au : g_aiUnits)
    {
        if (au.aiSpread <= 0.0f || au.placedIndex >= placedRef.size()) continue;
        const int wi = placedRef[au.placedIndex].weaponIndex;
        const float rec = (wi >= 0 && (size_t)wi < g_weaponTable.size()) ? g_weaponTable[(size_t)wi].spreadRecover : 0.0f;
        au.aiSpread = fmaxf(0.0f, au.aiSpread - rec * dt);
    }
}
static void UpdateAimBubbles(const std::vector<PlacedInstance>& placedRef, float dt,
                             const Vector3& playerPos, const PlayerBubbleInput& pin)
{
    const float width = 2.0f * PLAYER_COLLISION_RADIUS;
    const int playerTeam = g_playerTeamForScripts;
    if (pin.inWorld)
    {
        AimBubble& b = g_playerBubble;
        const float f = BubbleSkillF(true);
        if (pin.rolling && !b.wasRolling) BubbleEvent(b, BUBBLE_EV_ROLL, f);
        if (pin.sprinting && !b.wasSprinting) BubbleEvent(b, BUBBLE_EV_SPRINT, f);
        if (pin.jetting && !b.wasJetting) BubbleEvent(b, BUBBLE_EV_JET, f);
        if (pin.airborne && !b.wasAirborne && pin.rising) BubbleEvent(b, BUBBLE_EV_JUMP, f);
        if (pin.flyerTrick && !b.wasTrick && !g_dodgeBubOld) BubbleEvent(b, BUBBLE_EV_FLYERTRICK, f);
        b.wasTrick = pin.flyerTrick;
        b.wasRolling = pin.rolling; b.wasSprinting = pin.sprinting; b.wasJetting = pin.jetting; b.wasAirborne = pin.airborne;
        BubbleUpdate(b, playerPos, pin.maxSpeed, dt, f, pin.width > 0.0f ? pin.width : width, pin.flyer);
    }
    else g_playerBubble.havePrev = false;
    for (AIUnitState& au : g_aiUnits)
    {
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& pi = placedRef[au.placedIndex];
        AimBubble& b = au.bubble;
        if (b.vmax < 0.0f)
        {
            auto lit = g_unitClassLoadout.find(pi.unitClass);
            b.vmax = (lit != g_unitClassLoadout.end() && lit->second.maxSpeed > 0.0f) ? lit->second.maxSpeed : g_soldierMaxSpeed;
        }
        const float f = BubbleSkillF(playerTeam >= 1 && pi.team == playerTeam);
        if (au.airborne && !b.wasJetting) BubbleEvent(b, BUBBLE_EV_JET, f);
        if (au.jumpLeg && !b.wasAirborne) BubbleEvent(b, BUBBLE_EV_JUMP, f);
        b.wasJetting = au.airborne; b.wasAirborne = au.jumpLeg;
        if (!g_flyBubbleOld && au.vehicle >= 0 && (size_t)au.vehicle < g_vehicles.size())
        {
            const VehicleState& av = g_vehicles[(size_t)au.vehicle];
            auto ad = g_vehicleClassDefs.find(av.cls);
            if (ad != g_vehicleClassDefs.end() && ad->second.IsFlyer() && av.placedIndex < placedRef.size())
            {
                float aiR = ad->second.hullRadius;
                const size_t fmi = placedRef[av.placedIndex].modelIndex;
                if (!g_flyBubbleOld2 && g_uniqueModelsForAnim != nullptr && fmi < g_uniqueModelsForAnim->size())
                {
                    const ModelData& fm = (*g_uniqueModelsForAnim)[fmi];
                    const float r = 0.5f * sqrtf(fm.boundHalfX * fm.boundHalfX + fm.boundHalfZ * fm.boundHalfZ);
                    if (r > 0.1f) aiR = r;
                }
                { const bool trick = fabsf(av.flyTrickRem) > 1e-4f || av.flyInFlip;
                  if (trick && !b.wasTrick && !g_dodgeBubOld) BubbleEvent(b, BUBBLE_EV_FLYERTRICK, f);
                  b.wasTrick = trick; }
                BubbleUpdate(b, placedRef[av.placedIndex].position, fmaxf(ad->second.forwardSpeed, 0.1f), dt, f, 4.0f * aiR, true);
                continue;
            }
        }
        float w = width;
        if (!BubWidthOldToken() && g_uniqueModelsForAnim != nullptr && pi.modelIndex < g_uniqueModelsForAnim->size())
        {
            const ModelData& sm = (*g_uniqueModelsForAnim)[pi.modelIndex];
            const float real = sqrtf(sm.boundHalfX * sm.boundHalfX + sm.boundHalfZ * sm.boundHalfZ);
            if (real > 0.05f) w = real;
            static std::set<size_t> s_logged;
            if (s_logged.insert(pi.modelIndex).second && s_logged.size() <= 24)
                checkpointf("BUBWIDTH \"%s\": bubble width %.2f m (bbox half %.2f x %.2f; old %.2f)", pi.unitClass.c_str(), w,
                            sm.boundHalfX, sm.boundHalfZ, width);
        }
        BubbleUpdate(b, pi.position, b.vmax, dt, f, w);
    }
}

static float g_aiPlayerFwdX = 0.0f, g_aiPlayerFwdZ = -1.0f;
static int AiLodTier(const Vector3& unitPos, const Vector3& playerPos, bool playerInWorld, float unitFwdX = 0.0f, float unitFwdZ = 0.0f)
{
    if (AiRulesMode() == AI_RULES_PS2)
    {
        if (!playerInWorld) return 0;
        const float dx = playerPos.m_X - unitPos.m_X, dy = playerPos.m_Y - unitPos.m_Y, dz = playerPos.m_Z - unitPos.m_Z;
        const float d2 = dx * dx + dy * dy + dz * dz;
        int tier = 3;
        if (d2 < 7.0f * 7.0f) tier = 4; else if (d2 > 20.0f * 20.0f) tier = 2;
        if (d2 >= 100.0f && (unitFwdX != 0.0f || unitFwdZ != 0.0f))
        {
            const float hl = sqrtf(dx * dx + dz * dz);
            if (hl > 1e-4f && (dx * unitFwdX + dz * unitFwdZ) / hl < cosf(77.5f * 0.0174533f)) --tier;
        }
        if (tier < 4)
        {
            const float hl = sqrtf(dx * dx + dz * dz);
            const bool inCam = hl > 1e-4f && (-dx * g_aiPlayerFwdX - dz * g_aiPlayerFwdZ) / hl > cosf(32.5f * 0.0174533f);
            if (inCam && d2 < 15.0f * 15.0f) tier = 4; else if (inCam && d2 < 28.0f * 28.0f && tier < 3) tier = 3;
        }
        return tier < 0 ? 0 : tier;
    }
    if (!playerInWorld) return 2;
    const float dx = unitPos.m_X - playerPos.m_X, dy = unitPos.m_Y - playerPos.m_Y, dz = unitPos.m_Z - playerPos.m_Z;
    const float d2 = dx * dx + dy * dy + dz * dz;
    int tier = 3;
    if (d2 < 25.0f * 25.0f) tier = 4; else if (d2 > 100.0f * 100.0f) tier = 2;
    bool inView = d2 < 100.0f;
    if (!inView)
    {
        const float hl = sqrtf(dx * dx + dz * dz);
        inView = hl > 1e-4f && (dx * g_aiPlayerFwdX + dz * g_aiPlayerFwdZ) / hl > cosf(2.7052605f * 0.5f);
    }
    if (!inView) --tier;
    return tier < 0 ? 0 : tier;
}
static bool TeamLodOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "teamlodold")) s = 1; } }
    return s == 1;
}
static bool TeamLodReportToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "lodreport")) s = 1; } }
    return s == 1;
}
static bool AiLodPlayerInWorld()
{
    if (TeamLodOldToken()) return true;
    if (g_changeClassInPlace) return true;
    return g_playerAliveForAI;
}
void AiHearNoise(const Vector3& pos, int team, float r, size_t emitterAi, const std::vector<PlacedInstance>& placedRef);
uint32_t g_whyHist[2][32] = {}; uint32_t g_whyTgt[8] = {}; uint32_t g_hintAtFrames = 0, g_hintPicks = 0, g_hintGiveUps = 0;
static uint32_t g_rollLatchEpisodes = 0, g_rollLatchLines = 0; static float g_rollLatchMax = 0.0f, g_rollLatchSummaryT = 0.0f;
static uint32_t g_rollStillEpisodes = 0, g_rollStillLines = 0, g_rollEpisodeLines = 0;
static uint32_t g_rollNoStickLines = 0;
static const float kAiTierInterval[5] = { 4.0f, 3.0f, 2.0f, 1.0f, 0.25f };
static bool g_cloakOldDbg = false;
static float AiSightRange(float targetRadius, bool targetIsHuman, float targetInvisibility = 0.0f)
{
    if (g_cloakOldDbg) targetInvisibility = 0.0f;
    const float invis = 1.0f - ((targetInvisibility > 0.0f) ? (targetInvisibility > 1.0f ? 1.0f : targetInvisibility) : 0.0f);
    return (targetRadius * 20.0f + 30.0f) * g_aiViewMultiplierLua * (targetIsHuman ? 2.0f : 1.0f) * invis;
}
static float AiTargetCost(float dist, int relPriority, bool targetIsHuman, bool shooterInVehicle)
{
    const float c = fminf(dist, 1500.0f) * (float)(21 - relPriority);
    return (targetIsHuman && !shooterInVehicle) ? c : c * 2.0f;
}
static void AiForceTargetPlayer(size_t ui, const Vector3& playerPos, const std::vector<PlacedInstance>& placedRef)
{
    if (ui >= g_aiUnits.size()) return;
    AIUnitState& au = g_aiUnits[ui];
    if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) return;
    if (!IsHostile(placedRef[au.placedIndex].team, g_playerTeamForScripts)) return;
    au.haveCachedTarget = true; au.cachedTargetIsPlayer = true; au.cachedTargetAiIdx = (size_t)-1; au.cachedTargetPos = playerPos;
}
void AiOnDamagedByPlayer(size_t victim, const std::vector<PlacedInstance>& placedRef)
{
    if (victim >= g_aiUnits.size() || (!g_playerBlastPosValid && g_playerVehicle < 0)) return;
    const Vector3 pp = g_playerBlastPos;
    AiForceTargetPlayer(victim, pp, placedRef);
    const AIUnitState& v = g_aiUnits[victim];
    if (v.placedIndex >= placedRef.size()) return;
    const Vector3 vp = placedRef[v.placedIndex].position;
    const float dx = vp.m_X - pp.m_X, dy = vp.m_Y - pp.m_Y, dz = vp.m_Z - pp.m_Z;
    if (dx * dx + dy * dy + dz * dz <= 2500.0f) return;
    for (size_t k = 0; k < g_aiUnits.size(); ++k)
    {
        if (k == victim || g_aiUnits[k].placedIndex >= placedRef.size()) continue;
        const Vector3 kp = placedRef[g_aiUnits[k].placedIndex].position;
        const float ex = kp.m_X - vp.m_X, ey = kp.m_Y - vp.m_Y, ez = kp.m_Z - vp.m_Z;
        if (ex * ex + ey * ey + ez * ez <= 400.0f) AiForceTargetPlayer(k, pp, placedRef);
    }
}

