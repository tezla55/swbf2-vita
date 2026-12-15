
static bool ShellMissionBuilt(const std::string& m);
static bool GcBattleAnnounceShown();
static bool GcBattleAllowBack();
static bool GcCardShown();
static void GcCardEnter();
static void GcBattleAnnounceInput(uint32_t pressed);
static void GcVoiceProbe();
static void GcBuyReplaceAnswer(bool yes);
static void GcBuyUnload();
static void GcBuyPreload();
static bool IfProfileImePrompt(const std::string& initial, std::string& out);
static void ProfileUiOpenKeyboard();
static int g_shellRequest = 0;
static bool g_profileNoIme = false;
static std::string g_profilePendingName;
static bool g_gcTemplatesBuilt = false;
static std::map<std::string, GcState> g_gcTemplates;
static unsigned g_gcRnd = 1u;
static std::string g_gcNote;
struct GcResultView { bool show = false; std::string planet; int winner = 0, attacker = 0, gain[3] = { 0, 0, 0 }, battle[3] = { 0, 0, 0 }, planetRes[3] = { 0, 0, 0 }; };
static GcResultView g_gcResult;
static bool g_gcSummaryTest = false;
static bool g_gcVoiceOldDbg = false;
static bool g_gcCardHoldOldDbg = false;
static std::string g_gcCardInject;
static bool g_gcMusicOldDbg = false;
static bool g_gcSummaryShown = false;
static const char* const kGcConfigs[4] = { "all", "cis", "rep", "imp" };

static void GcShellPrepare(Level* shell, std::vector<std::string>& keys, unsigned seed)
{
    g_gcRnd = seed * 2654435761u + 1u;
    sceIoRemove(GC_BATTLE_PATH);
    if (!GcLoadCatalog(shell)) { checkpoint("GALCON4: purchase catalog not found in shell.lvl - Galactic Conquest is off"); return; }
    const GcState keep = g_gc;
    for (const char* sc : kGcConfigs)
        if (GcNewGame(shell, sc, seed + (unsigned)(sc[0] * 131 + sc[1]))) g_gcTemplates[sc] = g_gc;
    g_gc = keep;
    g_gcTemplatesBuilt = g_gcTemplates.size() == 4;
    for (const auto& t : g_gcTemplates)
    {
        std::string missing;
        for (const auto& pm : t.second.planetMission) for (const auto& mm : pm.second) if (!ShellMissionBuilt(mm.second)) missing += " " + mm.second;
        for (const auto& sm : t.second.spaceMission) for (const std::string& m : sm.second) if (!ShellMissionBuilt(m)) missing += " " + m;
        if (!missing.empty()) checkpointf("GALCON4 scenario %s: missions not in the built list:%s", t.first.c_str(), missing.c_str());
    }
    for (const auto& t : g_gcTemplates)
    {
        std::string pm, sm;
        for (const auto& kv : t.second.planetMission)
            for (const auto& mm : kv.second) pm += " " + kv.first + "/" + mm.first + "=" + mm.second;
        for (const auto& kv : t.second.spaceMission)
            for (const std::string& m : kv.second) sm += " " + kv.first + ":" + m;
        checkpointf("GALCON4 scenario %s missions: planet%s; space%s", t.first.c_str(), pm.c_str(), sm.c_str());
    }
    if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r"))
    {
        char at[512] = {}; const size_t na = fread(at, 1, sizeof(at) - 1, af); at[na] = 0; fclose(af);
        g_gcSummaryTest = strstr(at, "gcsummarytest") != nullptr;
        g_gcVoiceOldDbg = strstr(at, "gcvoiceold") != nullptr;
        g_gcCardHoldOldDbg = strstr(at, "gcholdold") != nullptr;
        g_gcMusicOldDbg = strstr(at, "gcloadscrold") != nullptr;
        if (strstr(at, "gcmode2") != nullptr)
        {
            unsigned added = 0;
            for (auto& t : g_gcTemplates)
                for (auto& pm : t.second.planetMission)
                {
                    auto con = pm.second.find("con");
                    if (con == pm.second.end()) continue;
                    std::string base = con->second;
                    if (base.size() > 4 && base.compare(base.size() - 4, 4, "_con") == 0) base.resize(base.size() - 4);
                    const std::string ctf = base + "_ctf";
                    if (ShellMissionBuilt(ctf) && !pm.second.count("ctf")) { pm.second["ctf"] = ctf; ++added; }
                }
            checkpointf("GCMODES test: gcmode2 added %u second mode(s)", added);
        }
        if (strstr(at, "gcvoice") != nullptr) GcVoiceProbe();
        const char* gb = strstr(at, "gcbattle=");
        if (gb != nullptr)
        {
            std::string mission;
            for (const char* c = gb + 9; *c && *c != ' ' && *c != '\r' && *c != '\n' && *c != '\t'; ++c) mission += *c;
            std::string sc = "rep";
            if (const char* ga = strstr(at, "gcauto=")) sc.assign(ga + 7, 3);
            auto it = g_gcTemplates.find(sc);
            if (it == g_gcTemplates.end()) checkpointf("GALCON4 test: gcbattle \"%s\" - no scenario \"%s\"", mission.c_str(), sc.c_str());
            else
            {
                GcState& t = it->second;
                std::string planet; bool space = false;
                for (const auto& pm : t.planetMission)
                    for (const auto& mm : pm.second) if (mm.second == mission) { planet = pm.first; break; }
                if (planet.empty()) for (const auto& sm : t.spaceMission) for (const std::string& m : sm.second) if (m == mission) { space = true; break; }
                if (planet.empty() && space)
                {
                    for (const auto& d : t.dest)
                        if (t.planetTeam.find(d.first) == t.planetTeam.end()) { planet = d.first; break; }
                    if (!planet.empty()) t.planetFleet[planet] = 0;
                }
                else if (!planet.empty())
                {
                    for (const auto& pm : t.planetMission)
                        for (const auto& mm : pm.second)
                            if (mm.second == mission && pm.first != t.planetBase[1] && pm.first != t.planetBase[2]) { planet = pm.first; break; }
                    t.planetFleet[planet] = t.humanTeam;
                    if (t.planetTeam.count(planet)) t.planetTeam[planet] = 3 - t.humanTeam;
                }
                if (planet.empty()) checkpointf("GALCON4 test: gcbattle \"%s\" - scenario %s cannot launch it", mission.c_str(), sc.c_str());
                else
                {
                    t.pendingPlanet = planet; t.pendingMission = mission; t.pendingAttacker = t.humanTeam;
                    checkpointf("GALCON4 test: gcbattle \"%s\" at %s (%s)", mission.c_str(), planet.c_str(), space ? "space" : "planet");
                }
            }
        }
        if (const char* gc = strstr(at, "gccard="))
        {
            std::string bonus;
            for (const char* c = gc + 7; *c && *c != ' ' && *c != '\r' && *c != '\n' && *c != '\t'; ++c) bonus += *c;
            std::string sc = "rep";
            if (const char* ga = strstr(at, "gcauto=")) sc.assign(ga + 7, 3);
            auto it = g_gcTemplates.find(sc);
            int idx = -1;
            for (size_t i = 0; i < g_gcCatalog.techs.size(); ++i) if (g_gcCatalog.techs[i].bonus == bonus) idx = (int)i;
            if (it != g_gcTemplates.end() && idx >= 0)
            {
                const int t = it->second.humanTeam >= 1 ? it->second.humanTeam : 1;
                it->second.techUsing[t][0] = idx + 1;
                g_gcCardInject = bonus;
                checkpointf("GCBONUSVO test: scenario %s, team %d holds the \"%s\" card (tech %d)", sc.c_str(), t, bonus.c_str(), idx + 1);
            }
            else checkpointf("GCBONUSVO test: gccard \"%s\" - %s", bonus.c_str(), idx < 0 ? "no such bonus in the shipped tech table" : "no such scenario");
        }
    }
    checkpointf("GALCON4: %u scenario(s) ready, catalog %u units / %u techs", (unsigned)g_gcTemplates.size(),
                (unsigned)g_gcCatalog.unitTypes.size(), (unsigned)g_gcCatalog.techs.size());
    for (int i = 1; i <= 4; ++i) keys.push_back("ifs.meta.Configs." + std::to_string(i));
    for (const char* k : { "ifs.meta.load.btnload", "ifs.freeform.fleet.move", "ifs.freeform.fleet.build", "ifs.freeform.navigation.units",
                           "ifs.freeform.navigation.bonus", "ifs.freeform.endturn", "ifs.freeform.overview.name", "ifs.freeform.summary.name",
                           "ifs.freeform.summary.done", "ifs.freeform.planetbattle",
                           "ifs.freeform.fleetbattle", "ifs.freeform.pickbonus", "ifs.freeform.skipbonus", "ifs.freeform.attack",
                           "ifs.freeform.done", "ifs.freeform.newturn", "ifs.freeform.credits", "ifs.freeform.purchase.military.recruit",
                           "ifs.freeform.purchase.military.recruited", "ifs.freeform.purchase.tech.apply", "ifs.freeform.battleresult",
                           "ifs.freeform.overview.planetsowned", "ifs.freeform.overview.fleetsowned", "ifs.freeform.purchase.navy.build",
                           "common.quit", "common.back", "ifs.freeform.result.victory", "ifs.freeform.result.defeat",
                           "ifs.freeform.result.creditadd",
                           "ifs.freeform.victorycredits", "ifs.freeform.turncredits", "ifs.freeform.result.total",
                           "ifs.freeform.result.planets", "ifs.freeform.result.creditequal" })
        keys.push_back(k);
    for (const char* c : { "all", "cis", "rep", "imp" }) keys.push_back(std::string("ifs.freeform.victory.") + c);
    for (const auto& t : g_gcTemplates)
    {
        for (const auto& d : t.second.dest)
        {
            keys.push_back("planetname." + d.first);
            if (d.first.size() > 5 && d.first.compare(d.first.size() - 5, 5, "_star") == 0) keys.push_back("planetname." + d.first.substr(0, d.first.size() - 5));
        }
        for (int k = 1; k <= 2; ++k)
        {
            keys.push_back("common.sides." + t.second.teamCode[k] + ".name");
            keys.push_back("ifs.freeform.base." + t.second.teamCode[k]);
            for (const std::string& u : g_gcCatalog.unitTypes) keys.push_back("ifs.freeform.purchase.military.sides." + t.second.teamCode[k] + "." + u);
        }
    }
    for (const GcTech& tc : g_gcCatalog.techs) { keys.push_back("ifs.freeform.purchase.tech." + tc.name + ".enhancement"); keys.push_back("ifs.freeform.purchase.tech." + tc.name + ".enhanceinfo"); }
    for (const char* k : { "ifs.freeform.purchase.tech.replace", "ifs.freeform.purchase.tech.apply", "ifs.freeform.purchase.military.recruit",
                           "ifs.freeform.purchase.military.recruited", "ifs.freeform.navigation.move", "common.yes", "common.no", "common.back" }) keys.push_back(k);
    for (const char* t : { "planetgraphic_halo", "planetgraphic_cursor", "lane_selected", "star_flare" }) GrabLvlTexture(shell, t);
    for (const char* c : { "all", "cis", "rep", "imp" })
        for (const char* f : { "seal_%s", "%s_fleet_normal_icon", "%s_fleet_normal_stroke" }) { char b[64]; snprintf(b, sizeof(b), f, c); GrabLvlTexture(shell, b); }
    for (const char* k : { "ifs.freeform.fleet.select", "ifs.freeform.fleet.move", "ifs.freeform.fleet.build", "ifs.freeform.fleet.deselect",
                           "ifs.freeform.newturn", "ifs.freeform.noattack" }) keys.push_back(k);
    for (const auto& kv : g_gcCatalog.unitName) keys.push_back(kv.second);
    keys.push_back("ifs.freeform.defendmode");
    for (const char* k : { "ifs.Profile.title", "ifs.Profile.create", "ifs.Profile.delete", "ifs.Profile.dupname", "ifs.Profile.confirm_delete",
                           "ifs.difficulty.title", "ifs.difficulty.medium", "ifs.difficulty.hard", "ifs.meta.load.btnload", "ifs.meta.load.btnsave",
                           "ifs.meta.load.load", "ifs.meta.load.save", "ifs.meta.load.saveasnew", "ifs.meta.load.nogames", "ifs.meta.load.confirm_save",
                           "common.continue", "ifs.freeform.turn", "ifs.sp.asktraining", "ifs.sp.training", "ifs.sp.riseempire" }) keys.push_back(k);
}

static bool GcIsWaypoint(const GcState& s, const std::string& p) { return s.planetTeam.find(p) == s.planetTeam.end(); }
static std::string GcPlanetName(const GcState& s, const std::string& p, bool bare = false, const std::string& except = std::string())
{
    if (!GcIsWaypoint(s, p)) return LocString(("planetname." + p).c_str(), p.c_str());
    if (p.size() > 5 && p.compare(p.size() - 5, 5, "_star") == 0)
    {
        const std::string base = p.substr(0, p.size() - 5);
        return LocString(("planetname." + base).c_str(), base.c_str());
    }
    std::string s2 = bare ? "" : "Space:";
    auto d = s.dest.find(p);
    if (d != s.dest.end()) { int n = 0; for (const std::string& q : d->second) if (!GcIsWaypoint(s, q) && q != except) { s2 += (n++ ? " / " : (bare ? "" : " ")) + LocString(("planetname." + q).c_str(), q.c_str()); } }
    if (!except.empty() && (s2.empty() || s2 == "Space:")) return GcPlanetName(s, p, bare);
    return s2;
}
static std::string GcSideName(const GcState& s, int team)
{
    const std::string& c = s.teamCode[team];
    return LocString(("common.sides." + c + ".name").c_str(), c.c_str());
}
static std::string GcUnitName(const GcState& s, int team, const std::string& u)
{
    auto it = g_gcCatalog.unitName.find(s.teamCode[team] + "." + u);
    return it == g_gcCatalog.unitName.end() ? u : LocString(it->second.c_str(), u.c_str());
}
static std::string GcTechName(const GcTech& t) { return LocString(("ifs.freeform.purchase.tech." + t.name + ".enhancement").c_str(), t.name.c_str()); }
static bool GcFmtOld()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "gcfmtold")) s = 1; } }
    return s == 1;
}
static std::string GcUsprintf(const std::string& fmt, const std::vector<std::string>& args)
{
    const bool old = GcFmtOld();
    std::string out; size_t next = 0;
    for (size_t i = 0; i < fmt.size(); ++i)
    {
        if (fmt[i] != '%' || i + 1 >= fmt.size()) { out += fmt[i]; continue; }
        const char c = fmt[i + 1];
        if (c == '%') { out += '%'; ++i; continue; }
        if (c != 's' && c != 'd' && c != 'f' && c != 'c') { out += fmt[i]; continue; }
        out += next < args.size() ? args[next] : std::string();
        ++next; ++i;
        if (old) while (i + 1 < fmt.size() && fmt[i + 1] >= '0' && fmt[i + 1] <= '9') ++i;
    }
    return out;
}
static std::string GcFmt(const char* key, const char* fallback, const std::string& arg)
{
    return GcUsprintf(LocString(key, fallback), { arg });
}
static std::string GcCredits(int n) { return GcFmt("ifs.freeform.credits", "%s0 Credits", std::to_string(n)); }
static bool GcGlyphOld()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "gcglyphold")) s = 1; } }
    return s == 1;
}
static const char* GcGlyphL() { return GcGlyphOld() ? "{btnl1}" : "{btn_l1}"; }
static const char* GcGlyphR() { return GcGlyphOld() ? "{btnr1}" : "{btn_r1}"; }
static std::string GcFmt2(const char* key, const char* fallback, const std::string& a, const std::string& b)
{
    return GcUsprintf(LocString(key, fallback), { a, b });
}
static std::string GcNoColon(std::string s) { while (!s.empty() && (s.back() == ':' || s.back() == ' ')) s.pop_back(); return s; }
static int GcCountPlanets(const GcState& s, int team) { int n = 0; for (const auto& kv : s.planetTeam) if (kv.second == team) ++n; return n; }
static int GcCountPlanetsInPlay(const GcState& s) { int n = 0; for (const auto& kv : s.planetTeam) if (kv.second > 0) ++n; return n; }

static uint32_t GcVoiceHash(const std::string& s) { return LibSWBF2::FNV::Hash(String(s.c_str())); }
struct GcVoiceState
{
    Level* lvl = nullptr;
    SoundStream* stream = nullptr;
    MemoryMappedReader reader;
    std::vector<uint8_t> buf;
    std::map<uint32_t, std::vector<uint32_t>> cueSegs;
    int clipIndex = -1;
    bool valid = false;
};
static GcVoiceState g_gcVoice;
static void GcVoiceParseBody(const uint8_t* p, size_t n, std::map<uint32_t, std::vector<uint32_t>>& out)
{
    const uint32_t hName = GcVoiceHash("Name"), hSeg = GcVoiceHash("Segment");
    auto scop = [&](auto&& self, const uint8_t* q, size_t qn, uint32_t& name, std::vector<uint32_t>& segs) -> void
    {
        size_t o = 0;
        while (o + 8 <= qn)
        {
            uint32_t sz; memcpy(&sz, q + o + 4, 4);
            if (o + 8 + sz > qn) break;
            const uint8_t* b = q + o + 8;
            if (memcmp(q + o, "DATA", 4) == 0 && sz >= 5)
            {
                uint32_t tag; memcpy(&tag, b, 4); const uint8_t cnt = b[4];
                if (cnt >= 1 && sz >= 9)
                {
                    uint32_t v; memcpy(&v, b + 5, 4);
                    if (tag == hName) name = v; else if (tag == hSeg) segs.push_back(v);
                }
            }
            else if (memcmp(q + o, "SCOP", 4) == 0) self(self, b, sz, name, segs);
            o += 8 + sz; o = (o + 3) & ~(size_t)3;
        }
    };
    size_t o = 0;
    while (o + 8 <= n)
    {
        uint32_t sz; memcpy(&sz, p + o + 4, 4);
        if (o + 8 + sz > n) break;
        if (memcmp(p + o, "DATA", 4) == 0 && sz >= 5 && p[o + 8 + 4] == 0)
        {
            size_t q = o + 8 + sz; q = (q + 3) & ~(size_t)3;
            uint32_t s2 = 0; if (q + 8 <= n) memcpy(&s2, p + q + 4, 4);
            if (q + 8 <= n && memcmp(p + q, "SCOP", 4) == 0 && q + 8 + s2 <= n)
            {
                uint32_t name = 0; std::vector<uint32_t> segs;
                scop(scop, p + q + 8, s2, name, segs);
                if (name != 0 && !segs.empty()) out[name] = segs;
                o = q + 8 + s2; o = (o + 3) & ~(size_t)3; continue;
            }
        }
        o += 8 + sz; o = (o + 3) & ~(size_t)3;
    }
}
static bool GcVoiceLoad()
{
    if (g_gcVoice.valid) return true;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    const std::string path = std::string(GAME_DATA_ROOT) + "sound/gal.lvl";
    try { g_gcVoice.lvl = Level::FromFile(String(path.c_str())); } catch (...) { g_gcVoice.lvl = nullptr; }
    if (g_gcVoice.lvl == nullptr) { checkpointf("GCVOICE: %s could not be opened - no galaxy voice this session", path.c_str()); return false; }
    g_gcVoice.stream = g_gcVoice.lvl->GetSoundStreamMutable(String("gal_vo_slow"));
    if (g_gcVoice.stream == nullptr) { checkpointf("GCVOICE: stream \"gal_vo_slow\" not in %s", path.c_str()); return false; }
    if (!g_gcVoice.reader.Open(String(path.c_str()))) { checkpoint("GCVOICE: the stream reader could not open sound/gal.lvl"); return false; }
    const size_t blk = (size_t)g_gcVoice.stream->GetNumChannels() * 36;
    g_gcVoice.buf.resize((64 * 1024 / blk) * blk);
    g_gcVoice.stream->SetFileReader(&g_gcVoice.reader);
    g_gcVoice.stream->SetFileStreamBuffer(g_gcVoice.buf.data(), g_gcVoice.buf.size());
    if (FILE* f = fopen(path.c_str(), "rb"))
    {
        std::vector<uint8_t> file;
        fseek(f, 0, SEEK_END); const long sz = ftell(f); fseek(f, 0, SEEK_SET);
        if (sz > 0) { file.resize((size_t)sz); if (fread(file.data(), 1, (size_t)sz, f) != (size_t)sz) file.clear(); }
        fclose(f);
        if (file.size() > 8 && memcmp(file.data(), "ucfb", 4) == 0)
        {
            uint32_t total; memcpy(&total, file.data() + 4, 4);
            size_t pos = 8; const size_t end = std::min(file.size(), 8 + (size_t)total);
            while (pos + 8 <= end)
            {
                uint32_t csz; memcpy(&csz, file.data() + pos + 4, 4);
                if (memcmp(file.data() + pos, "lvl_", 4) == 0)
                {
                    size_t p2 = pos + 16; const size_t e2 = std::min(end, pos + 8 + (size_t)csz);
                    while (p2 + 8 <= e2)
                    {
                        uint32_t cs; memcpy(&cs, file.data() + p2 + 4, 4);
                        if ((memcmp(file.data() + p2, "snd_", 4) == 0 || memcmp(file.data() + p2, "mus_", 4) == 0) && cs < (4u << 20) && p2 + 8 + cs <= e2)
                        {
                            const uint8_t* body = file.data() + p2 + 8; size_t o = 0;
                            if (cs >= 8 && memcmp(body, "NAME", 4) == 0) { uint32_t ns; memcpy(&ns, body + 4, 4); o = (8 + ns + 3) & ~(size_t)3; }
                            if (o < cs) GcVoiceParseBody(body + o, cs - o, g_gcVoice.cueSegs);
                        }
                        p2 += 8 + (size_t)cs; p2 = (p2 + 3) & ~(size_t)3;
                    }
                }
                pos += 8 + (size_t)csz; pos = (pos + 3) & ~(size_t)3;
            }
        }
    }
    g_gcVoice.valid = true;
    checkpointf("GCVOICE: sound/gal.lvl open in %.0f ms - %u cue record(s), stream gal_vo_slow (%u segment(s))",
                (sceKernelGetProcessTimeWide() - t0) / 1e3, (unsigned)g_gcVoice.cueSegs.size(),
                (unsigned)g_gcVoice.stream->GetSounds().Size());
    return true;
}
static void GcVoiceUnload()
{
    g_gcVoice.reader.Close();
    if (g_gcVoice.lvl) { Level::Destroy(g_gcVoice.lvl); g_gcVoice.lvl = nullptr; }
    g_gcVoice.stream = nullptr;
    g_gcVoice.buf.clear();
    g_gcVoice.cueSegs.clear();
    g_gcVoice.clipIndex = -1;
    g_gcVoice.valid = false;
}
static void GcVoiceEvent(const char* what, const std::string& cue)
{
    if (cue.empty()) return;
    if (g_gcVoiceOldDbg || !g_gcVoice.valid)
    {
        checkpointf("GCVOICE: %s -> \"%s\" (%s)", what, cue.c_str(),
                    g_gcVoiceOldDbg ? "request only, gcvoiceold" : "no gal voice open");
        return;
    }
    auto it = g_gcVoice.cueSegs.find(GcVoiceHash(cue));
    if (it == g_gcVoice.cueSegs.end())
    {
        checkpointf("GCVOICE: %s -> \"%s\" - no record in sound/gal.lvl (the shipped PC file does not carry it)", what, cue.c_str());
        return;
    }
    const std::vector<uint32_t>& segs = it->second;
    g_gcRnd = g_gcRnd * 1664525u + 1013904223u;
    const uint32_t seg = segs[(g_gcRnd >> 16) % segs.size()];
    if (!g_gcVoice.stream->SetSegment(seg))
    {
        checkpointf("GCVOICE: %s -> \"%s\" segment #%08x SetSegment FAILED", what, cue.c_str(), seg);
        return;
    }
    const Sound* snd = g_gcVoice.stream->GetSound(seg);
    const uint32_t rate = (snd != nullptr) ? snd->GetSampleRate() : AUDIO_OUT_RATE;
    std::vector<int16_t> pcm; int16_t scratch[4096];
    for (;;)
    {
        if (pcm.size() >= (size_t)rate * 30) break;
        const int32_t got = g_gcVoice.stream->ReadSamples(scratch, 4096, 4096, ESoundFormat::PCM16);
        if (got <= 0) break;
        pcm.insert(pcm.end(), scratch, scratch + got);
    }
    if (pcm.empty()) { checkpointf("GCVOICE: %s -> \"%s\" segment #%08x decoded 0 samples", what, cue.c_str(), seg); return; }
    pcm = ResampleMonoPCM16Linear(pcm, rate, (uint32_t)AUDIO_OUT_RATE);
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    if (g_gcVoice.clipIndex < 0)
    {
        LoadedSoundClip clip; clip.sampleRate = AUDIO_OUT_RATE; clip.pcm = std::move(pcm);
        g_gcVoice.clipIndex = (int)g_soundClips.size();
        g_soundClips.push_back(std::move(clip));
    }
    else g_soundClips[(size_t)g_gcVoice.clipIndex].pcm = std::move(pcm);
    const int idx = g_gcVoice.clipIndex;
    const unsigned played = (unsigned)g_soundClips[(size_t)idx].pcm.size();
    sceKernelUnlockMutex(g_audioMutex, 1);
    PlaySoundClip(idx, 1.0f, SOUND_OWNER_VO);
    checkpointf("GCVOICE: %s -> \"%s\" stream \"gal_vo_slow\" segment #%08x playing (%u samples, %.2fs @ %uHz)",
                what, cue.c_str(), seg, played, (double)played / (double)AUDIO_OUT_RATE, (unsigned)AUDIO_OUT_RATE);
}
static std::string GcVoiceCue(const GcState& g, const char* kind, const std::string& a = std::string(), const std::string& b = std::string())
{
    std::string cue = std::string("mtg_") + g.teamCode[g.humanTeam] + "_" + kind;
    if (!a.empty()) cue += "_" + a;
    if (!b.empty()) cue += "_" + b;
    return cue;
}
static std::string GcVoiceUnitName(const std::string& type)
{
    static const std::map<std::string, std::string> m = {
        { "soldier", "rifleman" }, { "assault", "rocketeer" }, { "sniper", "sniper" }, { "engineer", "engineer" },
        { "officer", "officer" }, { "special", "special" }, { "pilot", "pilot" }, { "marine", "marine" } };
    const auto it = m.find(type);
    return it == m.end() ? type : it->second;
}
static void GcVoiceFleetBroke(const GcState& g, int me)
{
    if (g.resources[me] < GcFleetCost(g, me)) GcVoiceEvent("fleet build broke", GcVoiceCue(g, "fleet_broke_us"));
    else GcVoiceEvent("fleet build blocked", GcVoiceCue(g, "fleet_cannot_build_us"));
}
static void GcVoiceProbe()
{
    if (g_gcTemplates.count("rep") == 0) { checkpoint("GCVOICE probe: no rep scenario"); return; }
    const GcState& g = g_gcTemplates["rep"];
    GcVoiceLoad();
    for (const auto& kv : g.planetTeam)
        if (g.planetTeam.at(kv.first) == g.humanTeam) GcVoiceEvent("probe planet name", GcVoiceCue(g, "planet_name", kv.first));
    GcVoiceEvent("probe fleet screen", GcVoiceCue(g, "fleet_select"));
    GcVoiceEvent("probe fleet move", GcVoiceCue(g, "fleet_move"));
    GcVoiceEvent("probe fleet deselect", GcVoiceCue(g, "fleet_cancel_move"));
    GcVoiceEvent("probe fleet move blocked", GcVoiceCue(g, "fleet_cannot_move_us"));
    GcVoiceEvent("probe fleet built", GcVoiceCue(g, "fleet_bought_us"));
    GcVoiceEvent("probe fleet broke", GcVoiceCue(g, "fleet_broke_us"));
    GcVoiceEvent("probe fleet build blocked", GcVoiceCue(g, "fleet_cannot_build_us"));
    GcVoiceEvent("probe units screen", GcVoiceCue(g, "unit_select"));
    for (const std::string& u : g_gcCatalog.unitTypes) GcVoiceEvent("probe unit bought", GcVoiceCue(g, "unit_bought", GcVoiceUnitName(u), "us"));
    GcVoiceEvent("probe unit not bought", GcVoiceCue(g, "unit_broke_us"));
    GcVoiceEvent("probe bonus screen", GcVoiceCue(g, "tech_select_card"));
    for (const GcTech& t : g_gcCatalog.techs)
    {
        GcVoiceEvent("probe tech bought", GcVoiceCue(g, "tech_bought", t.name, "us"));
        GcVoiceEvent("probe tech bought (bonus)", GcVoiceCue(g, "bonus_bought", t.bonus, "us"));
        GcVoiceEvent("probe bonus played", GcVoiceCue(g, "bonus_played", t.bonus, "us"));
    }
    GcVoiceEvent("probe tech broke", GcVoiceCue(g, "tech_broke_us"));
    GcVoiceEvent("probe tech broke (bonus)", GcVoiceCue(g, "bonus_broke_us"));
    GcVoiceEvent("probe bonus screen entry", GcVoiceCue(g, "bonus_select_play"));
    GcVoiceEvent("probe bonus cannot", GcVoiceCue(g, "bonus_cannot_play"));
    GcVoiceEvent("probe battle (fleet)", GcVoiceCue(g, "fleet_attacking", "us"));
    for (const auto& kv : g.planetMission) GcVoiceEvent("probe battle (planet)", GcVoiceCue(g, "planet_attacking", kv.first, "us"));
    GcVoiceEvent("probe result fleet won", GcVoiceCue(g, "fleet_won_us"));
    GcVoiceEvent("probe result fleet lost", GcVoiceCue(g, "fleet_lost_us"));
    GcVoiceEvent("probe result fleet defended", GcVoiceCue(g, "fleet_defended_us"));
    for (const auto& kv : g.planetMission)
    {
        GcVoiceEvent("probe result planet won", GcVoiceCue(g, "planet_won", kv.first, "us"));
        GcVoiceEvent("probe result planet lost", GcVoiceCue(g, "planet_lost", kv.first, "us"));
        GcVoiceEvent("probe result planet defended", GcVoiceCue(g, "planet_defended", kv.first, "us"));
    }
}

static UiRow GcRow(const std::string& label, const std::string& key, const std::string& detail = std::string(), bool sel = true)
{
    UiRow r; r.label = label; r.key = key; r.detail = detail; r.selectable = sel; r.action = UI_ACT_GC; return r;
}
static UiScreenState GcScreen(const std::string& tag, const std::string& title)
{
    UiScreenState s; s.id = UI_SCREEN_GC; s.tag = tag; s.title = title; return s;
}
static void GcPopAll() { while (UiIsActive() && UiTop() && UiTop()->id == UI_SCREEN_GC) UiPop(); }

static const char* ProfileDiffName(int d) { return d == 3 ? "ifs.difficulty.hard" : "ifs.difficulty.medium"; }
static UiScreenState GcBuildProfiles()
{
    ProfilesLoad();
    UiScreenState s = GcScreen("profiles", LocString("ifs.Profile.title", "Pick a Profile"));
    for (size_t i = 0; i < g_prof.list.size(); ++i)
        s.rows.push_back(GcRow(g_prof.list[i].name, "prof:pick:" + std::to_string(i), LocString(ProfileDiffName(g_prof.list[i].difficulty), g_prof.list[i].difficulty == 3 ? "Elite" : "Normal")));
    s.rows.push_back(GcRow(LocString("ifs.Profile.create", "Create"), "prof:create", std::string(), g_prof.list.size() < PROFILE_MAX));
    s.rows.push_back(GcRow(LocString("ifs.Profile.delete", "Delete"), "prof:delete", std::string(), !g_prof.list.empty()));
    if (g_prof.current >= 0) s.cursor = g_prof.current;
    return s;
}
static UiScreenState GcBuildDifficulty()
{
    UiScreenState s = GcScreen("difficulty", LocString("ifs.difficulty.title", "Select Difficulty"));
    s.rows.push_back(GcRow(LocString("ifs.difficulty.medium", "Normal"), "prof:diff:2"));
    s.rows.push_back(GcRow(LocString("ifs.difficulty.hard", "Elite"), "prof:diff:3"));
    return s;
}
static UiScreenState GcBuildProfileDelete()
{
    UiScreenState s = GcScreen("profdel", LocString("ifs.Profile.delete", "Delete"));
    for (size_t i = 0; i < g_prof.list.size(); ++i) s.rows.push_back(GcRow(g_prof.list[i].name, "prof:del:" + std::to_string(i)));
    return s;
}
static UiScreenState GcBuildYesNo(const std::string& tag, const std::string& question, const std::string& yesKey, const std::string& noKey)
{
    UiScreenState s = GcScreen(tag, std::string());
    s.prompt = question;
    s.rows.push_back(GcRow(LocString("common.no", "No"), noKey));
    s.rows.push_back(GcRow(LocString("common.yes", "Yes"), yesKey));
    return s;
}
static const int GC_SLOTS = 8;
static std::string GcSlotLabel(const GcState& g) { return GcSideName(g, g.humanTeam) + " - " + LocString("ifs.freeform.turn", "Turn") + " " + std::to_string(g.turn); }
static UiScreenState GcBuildSaveList(bool saving)
{
    UiScreenState s = GcScreen(saving ? "gcsave" : "gcload", LocString(saving ? "ifs.meta.load.save" : "ifs.meta.load.load", saving ? "Save Game" : "Load Game"));
    int used = 0;
    if (saving)
        for (int n = 1; n <= GC_SLOTS; ++n) { GcState t; if (!GcLoad(t, GcSlotPath(n).c_str())) { s.rows.push_back(GcRow(LocString("ifs.meta.load.saveasnew", "< Save as New >"), "gc:saveslot:" + std::to_string(n))); break; } }
    for (int n = 1; n <= GC_SLOTS; ++n)
    {
        GcState t;
        if (!GcLoad(t, GcSlotPath(n).c_str())) continue;
        ++used;
        s.rows.push_back(GcRow(GcSlotLabel(t), std::string(saving ? "gc:overwrite:" : "gc:loadslot:") + std::to_string(n)));
    }
    if (!saving && used == 0) s.rows.push_back(GcRow(LocString("ifs.meta.load.nogames", "No Saved Games Available"), "none", std::string(), false));
    return s;
}
static UiScreenState GcBuildRoot()
{
    UiScreenState s = GcScreen("root", LocString("ifs.sp.meta", "Galactic Conquest"));
    GcState saved;
    if (GcLoad(saved) && !saved.winner)
        s.rows.push_back(GcRow(LocString("common.continue", "Continue"), "load", GcSlotLabel(saved)));
    s.rows.push_back(GcRow(LocString("ifs.meta.load.btnload", "Load"), "gcloadlist"));
    for (int i = 0; i < 4; ++i)
    {
        const bool ok = g_gcTemplates.count(kGcConfigs[i]) != 0;
        s.rows.push_back(GcRow(LocString(("ifs.meta.Configs." + std::to_string(i + 1)).c_str(), kGcConfigs[i]), std::string("new:") + kGcConfigs[i],
                               std::string(), ok));
    }
    return s;
}
static bool GcMenuOld()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gcmenuold") ? 1 : 0; }
    return s == 1;
}
static UiScreenState GcBuildMenu()
{
    UiScreenState s = GcScreen("gcmenu", LocString("game.pause.title", "Pause"));
    s.rows.push_back(GcRow(LocString("common.resume", "Resume"), "gcresume"));
    s.rows.push_back(GcRow(LocString("ifs.main.options", "Options"), "gcopts"));
    s.rows.push_back(GcRow(LocString("common.save", "Save"), "gcsavelist"));
    s.rows.push_back(GcRow(LocString("common.load", "Load"), "gcloadlist"));
    s.rows.push_back(GcRow(LocString("common.quit", "Quit"), "quit"));
    return s;
}
static UiScreenState GcBuildTurn()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("turn", GcSideName(g, me));
    s.noBack = !g_gal.loaded;
    s.prompt = GcCredits(g.resources[me]);
    if (!g_gcNote.empty()) s.prompt = g_gcNote + "    " + s.prompt;
    s.rows.push_back(GcRow(LocString("ifs.freeform.fleet.move", "Move Fleet"), "move", std::string(), GcFleetCount(g, me) > 0));
    const int fc = GcFleetCost(g, me);
    s.rows.push_back(GcRow(LocString("ifs.freeform.purchase.navy.build", "Build Fleet"), "build", fc >= 0 ? GcCredits(fc) : std::string(), fc >= 0));
    s.rows.push_back(GcRow(LocString("ifs.freeform.navigation.units", "Units"), "units"));
    s.rows.push_back(GcRow(LocString("ifs.freeform.navigation.bonus", "Bonuses"), "tech"));
    s.rows.push_back(GcRow(GcNoColon(LocString("ifs.freeform.overview.name", "Galaxy Overview")), "overview"));
    s.rows.push_back(GcRow(LocString("ifs.freeform.endturn", "End Turn"), "end"));
    s.rows.push_back(GcRow(LocString("ifs.meta.load.btnsave", "Save"), "gcsavelist"));
    s.rows.push_back(GcRow(LocString("common.quit", "Quit"), "quit"));
    return s;
}
static UiScreenState GcBuildMoveFrom()
{
    const GcState& g = g_gc;
    UiScreenState s = GcScreen("movefrom", LocString("ifs.freeform.fleet.move", "Move Fleet"));
    for (const auto& f : g.planetFleet)
        if (f.second == g.humanTeam) s.rows.push_back(GcRow(GcPlanetName(g, f.first), "from:" + f.first));
    return s;
}
static UiScreenState GcBuildMoveTo(const std::string& from)
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("moveto:" + from, GcPlanetName(g, from));
    auto d = g.dest.find(from);
    if (d != g.dest.end())
        for (const std::string& to : d->second)
        {
            std::string det;
            auto f = g.planetFleet.find(to);
            if (f != g.planetFleet.end() && f->second == 3 - me) det = GcFmt("ifs.freeform.fleetbattle", "Space Battle over %s", GcPlanetName(g, to, true));
            else if (g.planetTeam.count(to) && g.planetTeam.at(to) == 3 - me) det = GcFmt("ifs.freeform.planetbattle", "Battle on %s", GcPlanetName(g, to));
            UiRow r = GcRow(GcPlanetName(g, to, false, from), "to:" + to, det, GcCanMove(g, me, from, to));
            r.enemy = !det.empty();
            s.rows.push_back(r);
        }
    return s;
}
static UiScreenState GcBuildBuild()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("build", LocString("ifs.freeform.purchase.navy.build", "Build Fleet"));
    const int cost = GcFleetCost(g, me);
    s.prompt = GcCredits(g.resources[me]);
    for (const auto& kv : g.planetTeam)
        if (kv.second == me && !g.planetFleet.count(kv.first))
            s.rows.push_back(GcRow(GcPlanetName(g, kv.first), "at:" + kv.first, GcCredits(cost), cost >= 0 && g.resources[me] >= cost));
    return s;
}
static UiScreenState GcBuildUnits()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("units", LocString("ifs.freeform.navigation.units", "Units"));
    s.prompt = GcCredits(g.resources[me]);
    for (const std::string& u : g_gcCatalog.unitTypes)
    {
        const bool owned = g.unitsOwned[me].count(u) != 0;
        const int cost = g_gcCatalog.unitCost.count(u) ? g_gcCatalog.unitCost.at(u) : 0;
        s.rows.push_back(GcRow(GcUnitName(g, me, u), "unit:" + u,
                               owned ? LocString("ifs.freeform.purchase.military.recruited", "Recruited") : GcCredits(cost),
                               !owned && g.resources[me] >= cost));
    }
    return s;
}
static UiScreenState GcBuildTech()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("tech", LocString("ifs.freeform.navigation.bonus", "Bonuses"));
    int freeSlots = 0; std::string slotted;
    for (int k = 0; k < 3; ++k)
    {
        if (g.techUsing[me][k] == 0) { ++freeSlots; continue; }
        slotted += (slotted.empty() ? "" : ", ") + GcTechName(g_gcCatalog.techs[(size_t)g.techUsing[me][k] - 1]);
    }
    s.prompt = GcCredits(g.resources[me]) + (slotted.empty() ? "" : "    " + slotted);
    for (size_t i = 0; i < g_gcCatalog.techs.size(); ++i)
    {
        const GcTech& t = g_gcCatalog.techs[i];
        s.rows.push_back(GcRow(GcTechName(t), "tech:" + std::to_string(i + 1), GcCredits(t.costUse), freeSlots > 0 && g.resources[me] >= t.costUse));
    }
    return s;
}
static void GcOpenUnitsTab() { GcVoiceEvent("units screen", GcVoiceCue(g_gc, "unit_select")); UiPush(GcBuildUnits()); }
static void GcOpenTechTab() { GcVoiceEvent("bonus screen", GcVoiceCue(g_gc, "tech_select_card")); UiPush(GcBuildTech()); }
static UiScreenState GcBuildOverview()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("overview", GcNoColon(LocString("ifs.freeform.overview.name", "Galaxy Overview")));
    for (const auto& kv : g.planetTeam)
    {
        std::string det = kv.second == 0 ? "-" : GcSideName(g, kv.second);
        auto f = g.planetFleet.find(kv.first);
        if (f != g.planetFleet.end()) det += "  +fleet";
        UiRow r = GcRow(GcPlanetName(g, kv.first), "info", det);
        r.enemy = kv.second == 3 - me;
        s.rows.push_back(r);
    }
    for (const auto& f : g.planetFleet)
        if (GcIsWaypoint(g, f.first)) { UiRow r = GcRow(GcPlanetName(g, f.first), "info", GcSideName(g, f.second) + "  fleet"); r.enemy = f.second == 3 - me; s.rows.push_back(r); }
    return s;
}
static std::vector<std::string> GcBuiltModes(const GcState& g, const std::string& p)
{
    std::vector<std::string> out;
    const bool fleet = GcFleetBattle(g, p);
    for (const std::string& m : GcBattleModes(g, p))
    {
        if (fleet)
        {
            auto it = g.spaceMission.find(m);
            if (it != g.spaceMission.end())
                for (const std::string& mm : it->second) if (ShellMissionBuilt(mm)) { out.push_back(m); break; }
        }
        else
        {
            auto it = g.planetMission.find(p);
            if (it == g.planetMission.end()) continue;
            auto mm = it->second.find(m);
            if (mm != it->second.end() && ShellMissionBuilt(mm->second)) out.push_back(m);
        }
    }
    return out;
}
static std::string GcPickModeMission(const GcState& g, const std::string& p, const std::string& mode, unsigned rnd)
{
    const std::string m = GcBattleMission(g, p, rnd, mode);
    if (ShellMissionBuilt(m)) return m;
    if (GcFleetBattle(g, p))
    {
        auto it = g.spaceMission.find(mode);
        if (it != g.spaceMission.end()) for (const std::string& c : it->second) if (ShellMissionBuilt(c)) return c;
    }
    return m;
}
static UiScreenState GcBuildMode(const std::string& p, const std::vector<std::string>& modes)
{
    UiScreenState s = GcScreen("mode", GcNoColon(LocString("ifs.missionselect.selectmode", "Select Mode")));
    s.noBack = true;
    s.prompt = LocString("ifs.freeform.pickmode", "Pick Mode");
    for (const std::string& m : modes)
        s.rows.push_back(GcRow(LocString(("modename.name." + m).c_str(), m.c_str()), "mode:" + m,
                               LocString(("modename.description." + m).c_str(), std::string())));
    s.rows.push_back(GcRow(LocString("common.quit", "Quit"), "quit"));
    return s;
}
static int g_gcBattleStage = 0;
static UiScreenState GcBuildBattle()
{
    g_gcBattleStage = 0;
    const GcState& g = g_gc; const int me = g.humanTeam;
    const bool space = g.planetFleet.count(g.pendingPlanet) && g.planetFleet.at(g.pendingPlanet) == 0;
    UiScreenState s = GcScreen("battle", space ? GcFmt("ifs.freeform.fleetbattle", "Space Battle over %s", GcPlanetName(g, g.pendingPlanet, true))
                                               : GcFmt("ifs.freeform.planetbattle", "Battle on %s", GcPlanetName(g, g.pendingPlanet)));
    s.noBack = true;
    s.prompt = LocString("ifs.freeform.pickbonus", "Choose Bonus");
    if (g.pendingAttacker != me && !g_gcNote.empty()) s.prompt = g_gcNote + "    " + s.prompt;
    for (int k = 0; k < 3; ++k)
        if (g.techUsing[me][k] > 0) s.rows.push_back(GcRow(GcTechName(g_gcCatalog.techs[(size_t)g.techUsing[me][k] - 1]), "card:" + std::to_string(k)));
    s.rows.push_back(GcRow(LocString("ifs.freeform.skipbonus", "No Bonus"), "card:-1"));
    s.rows.push_back(GcRow(LocString("common.quit", "Quit"), "quit"));
    return s;
}
static UiScreenState GcBuildEnd()
{
    const GcState& g = g_gc;
    UiScreenState s = GcScreen("end", LocString(("ifs.freeform.victory." + g.teamCode[g.winner]).c_str(), GcSideName(g, g.winner).c_str()));
    s.noBack = true;
    s.rows.push_back(GcRow(LocString("ifs.freeform.done", "Done"), "done"));
    return s;
}

static UiScreenState GcBuildResult()
{
    const GcState& g = g_gc;
    UiScreenState s = GcScreen("result", LocString("ifs.freeform.battleresult", "Results"));
    s.noBack = true;
    s.prompt = GcPlanetName(g, g_gcResult.planet);
    for (int t = 1; t <= 2; ++t)
    {
        UiRow r = GcRow(GcSideName(g, t) + ": " + LocString(g_gcResult.winner == t ? "ifs.freeform.result.victory" : "ifs.freeform.result.defeat",
                                                            g_gcResult.winner == t ? "Victory" : "Defeat"), "info",
                        GcFmt("ifs.freeform.result.creditadd", "%s0 Credits", std::to_string(g_gcResult.gain[t])));
        r.enemy = (t != g.humanTeam);
        s.rows.push_back(r);
    }
    s.rows.push_back(GcRow(LocString("ifs.freeform.done", "Done"), "resultdone"));
    return s;
}

static UiScreenState GcBuildSummary(bool allowBack)
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiScreenState s = GcScreen("summary", LocString("ifs.freeform.summary.name", "Summary"));
    s.noBack = !allowBack;
    s.prompt = LocString("ifs.freeform.overview.name", "Galaxy Overview");
    const int planets = GcCountPlanetsInPlay(g), owned = GcCountPlanets(g, me), fleets = GcFleetCount(g, me);
    s.rows.push_back(GcRow(GcFmt2("ifs.freeform.overview.planetsowned", "Planets Controlled: %s / %s",
                                  std::to_string(owned), std::to_string(planets)), "info", std::string(), false));
    s.rows.push_back(GcRow(GcFmt2("ifs.freeform.overview.fleetsowned", "Fleets Deployed: %s / %s", std::to_string(fleets), "4"),
                           "info", std::string(), false));
    s.rows.push_back(GcRow(LocString("ifs.freeform.newturn", "End Turn"), "newturn"));
    return s;
}

static std::string g_gcLaunchMission;
static void GcOpenTurnOrBattle();
static void GalOnTurnStart();
static GcState g_gcUndoState;
static bool g_gcUndoValid = false;
static void GcNoteUndo() { g_gcUndoState = g_gc; g_gcUndoValid = true; }

static void GcVoiceBattleEnter(const GcState& g)
{
    const bool space = g.planetFleet.count(g.pendingPlanet) && g.planetFleet.at(g.pendingPlanet) == 0;
    if (space) GcVoiceEvent("battle screen (fleet)", GcVoiceCue(g, "fleet_attacking", "us"));
    else GcVoiceEvent("battle screen (planet)", GcVoiceCue(g, "planet_attacking", g.pendingPlanet, "us"));
}

static void GcBeginBattle(const std::string& p, const std::string& mode)
{
    GcState& g = g_gc;
    if (!g_gcCardInject.empty())
    {
        for (size_t i = 0; i < g_gcCatalog.techs.size(); ++i)
            if (g_gcCatalog.techs[i].bonus == g_gcCardInject) { g.techUsing[g.humanTeam][0] = (int)i + 1; break; }
        checkpointf("GCBONUSVO test: the human's hand now has \"%s\" (card slot 0)", g_gcCardInject.c_str());
        g_gcCardInject.clear();
    }
    g.pendingPlanet = p;
    g.pendingMode = mode.empty() ? "con" : mode;
    g.pendingAttacker = g.activeTeam;
    if (g.pendingMission.empty() || !ShellMissionBuilt(g.pendingMission))
        g.pendingMission = GcPickModeMission(g, p, g.pendingMode, (unsigned)(GcRand01(g_gcRnd) * 65536.0f));
    GcAiPickBonus(g, 3 - g.humanTeam, g.pendingMission, g_gcRnd);
    GcSave(g);
    if (g_gal.loaded) { GalSelect(p); GalSetZoom(2); GalMoveCameraTo(p + "_camera"); }
    checkpointf("GALCON4 battle: %s at %s, attacker team %d, mode %s, mission %s, AI bonus \"%s\"", GcFleetBattle(g, p) ? "space" : "planet",
                p.c_str(), g.pendingAttacker, g.pendingMode.c_str(), g.pendingMission.c_str(), g.activeBonus[3 - g.humanTeam].c_str());
    GcPopAll();
    UiPush(GcBuildBattle());
    GcCardEnter();
}
static void GcBeginBattleAnnounce(const std::string& p)
{
    GcState& g = g_gc;
    g.pendingPlanet = p;
    g.pendingMode.clear();
    g.pendingMission.clear();
    g.pendingAttacker = g.activeTeam;
    GcSave(g);
    if (g_gal.loaded) { GalSelect(p); GalSetZoom(2); GalMoveCameraTo(p + "_camera"); }
    checkpointf("GALCON4 announce: %s at %s, attacker team %d, %u built mode(s)", GcFleetBattle(g, p) ? "space" : "planet",
                p.c_str(), g.pendingAttacker, (unsigned)GcBuiltModes(g, p).size());
    GcVoiceBattleEnter(g);
    GcPopAll();
    UiPush(GcBuildBattle());
}
static void GcLaunchBattle()
{
    GcState& g = g_gc;
    if (g.pendingMission.empty()) { checkpoint("GALCON4: no mission for this battle - resolved as a loss for the attacker"); GcApplyBattleResult(g, g.pendingPlanet, 3 - g.pendingAttacker); g.pendingPlanet.clear(); GcSave(g); return; }
    if (FILE* r = fopen(GC_RETURN_PATH, "wb")) { fputs("return\n", r); fclose(r); }
    if (FILE* f = fopen(GC_BATTLE_PATH, "wb"))
    {
        fprintf(f, "mission %s\n", g.pendingMission.c_str());
        fprintf(f, "planet %s\n", GcIsWaypoint(g, g.pendingPlanet) ? "" : g.pendingPlanet.c_str());
        fprintf(f, "player %s\n", g.teamCode[g.humanTeam].c_str());
        for (int t = 1; t <= 2; ++t)
        {
            fprintf(f, "units %s", g.teamCode[t].c_str());
            for (const std::string& u : g.unitsOwned[t]) fprintf(f, " %s", u.c_str());
            fprintf(f, "\n");
            if (!g.activeBonus[t].empty()) fprintf(f, "bonus %s %s\n", g.teamCode[t].c_str(), g.activeBonus[t].c_str());
        }
        fclose(f);
    }
    sceIoRemove(GC_RESULT_PATH);
    GcSave(g);
    g_gcLaunchMission = g.pendingMission;
    checkpointf("GALCON4 launch %s (player %s, bonus \"%s\")", g.pendingMission.c_str(), g.teamCode[g.humanTeam].c_str(), g.activeBonus[g.humanTeam].c_str());
    GcPopAll();
}
struct GcAiShow { int stage = 0; float t = 0.0f; int ai = 0; std::string built, from, to; GcState after; unsigned rnd = 0; };
static GcAiShow g_gcAiShow;
static bool g_gcAutoAccept = false;
static void GcAiFinish();
static void GcRunAiTurn()
{
    if (g_gal.loaded)
    {
        GcAiShow& a = g_gcAiShow; a = GcAiShow();
        a.ai = g_gc.activeTeam; a.after = g_gc; a.rnd = g_gcRnd;
        a.to = GcAiTurn(a.after, a.rnd);
        std::set<std::string> before, now;
        for (const auto& f : g_gc.planetFleet) if (f.second == a.ai || f.second == 0) before.insert(f.first);
        for (const auto& f : a.after.planetFleet) if (f.second == a.ai || f.second == 0) now.insert(f.first);
        for (const std::string& p : now) if (!before.count(p) && p != a.to) a.built = p;
        if (!a.to.empty()) { std::set<std::string> was = before; if (!a.built.empty()) was.insert(a.built); for (const std::string& p : was) if (!now.count(p)) a.from = p; }
        if (a.to.empty() || a.from.empty()) { a.from.clear(); }
        a.stage = a.built.empty() ? 2 : 0;
        GcPopAll();
        UiScreenState sc = GcScreen("ai", ""); sc.noBack = true; UiPush(sc);
        g_gal.fleetSelected = false; GalSetZoom(1);
        if (!a.built.empty()) GalSelect(a.built);
        checkpointf("GALVIEW AI turn shown: team %d build \"%s\" move \"%s\" -> \"%s\"", a.ai, a.built.c_str(), a.from.c_str(), a.to.c_str());
        return;
    }
    GcState& g = g_gc;
    const int ai = g.activeTeam;
    const std::string to = GcAiTurn(g, g_gcRnd);
    if (!to.empty() && GcBattlePending(g, to)) { g_gcNote = GcSideName(g, ai) + " -> " + GcPlanetName(g, to); GcBeginBattleAnnounce(to); return; }
    g_gcNote = to.empty() ? std::string() : GcSideName(g, ai) + " -> " + GcPlanetName(g, to);
    GcNextTurn(g);
    GcOpenTurnOrBattle();
}
static void GcOpenTurnOrBattle()
{
    GcState& g = g_gc;
    GcPopAll();
    checkpointf("GALCON4 turn %d: team %d (%s) to move, credits %d/%d, planets %d/%d", g.turn, g.activeTeam, g.activeTeam == g.humanTeam ? "human" : "AI",
                g.resources[1], g.resources[2], GcCountPlanets(g, 1), GcCountPlanets(g, 2));
#ifdef SWBF2_HEADLESS
    if (FILE* tf = fopen("ux0:data/swbf2/gc_trace.txt", "a")) { fprintf(tf, "turn %d team %d credits %d/%d planets %d/%d fleets %d/%d\n", g.turn, g.activeTeam, g.resources[1], g.resources[2],
                                                                        GcCountPlanets(g, 1), GcCountPlanets(g, 2), GcFleetCount(g, 1), GcFleetCount(g, 2)); fclose(tf); }
#endif
    if (g.winner)
    {
        GcSave(g);
        IgmQueue("shell.mvs", ("gcwin" + g.teamCode[g.winner] + "1").c_str());
        UiPush(GcBuildEnd());
        return;
    }
    if (g.activeTeam != g.humanTeam) { GcRunAiTurn(); return; }
    GcSave(g);
    GcVoiceEvent("fleet screen", GcVoiceCue(g, "fleet_select"));
    if (g_gal.loaded) { UiScreenState gs = GcScreen("galaxy", ""); gs.noBack = true; UiPush(gs); GalOnTurnStart(); }
    else UiPush(GcBuildTurn());
}
static bool GcCancelProofOn()
{
    static int s = -1;
    if (s < 0) { char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); } s = strstr(b, "gccancelproof") ? 1 : 0; }
    return s == 1;
}
static std::string GcProofFleets(const GcState& g)
{
    std::string s;
    for (const auto& f : g.planetFleet) s += (s.empty() ? "" : " ") + f.first + "=" + (f.second == 0 ? std::string("meeting") : std::to_string(f.second));
    return s.empty() ? std::string("none") : s;
}
static int GcProofTeam(const GcState& g, const std::string& p) { auto it = g.planetTeam.find(p); return it == g.planetTeam.end() ? 0 : it->second; }
struct GcCancelProof { int phase = 0; float next = 0.0f; std::string from, to; GcState before; };
static GcCancelProof g_gcp;
static uint32_t GcCancelProofFrame(float clock)
{
    if (!GcCancelProofOn()) return 0;
    UiScreenState* top = UiTop();
    if (top == nullptr || top->id != UI_SCREEN_GC) return 0;
    const int me = g_gc.humanTeam;
    auto fail = [](const char* what) { checkpointf("GCCANCELPROOF FAIL: %s - stopped", what); g_gcp.phase = 99; };
    if (g_gcp.phase == 99) return 0;
    if (g_gcp.phase == 0 && clock >= g_gcp.next && (top->tag == "turn" || top->tag == "galaxy"))
    {
        std::string home; bool homeOk = true;
        for (int t = 1; t <= 2; ++t)
        {
            auto f = g_gc.planetFleet.find(g_gc.planetBase[t]);
            const bool ok = f != g_gc.planetFleet.end() && f->second == t;
            homeOk = homeOk && ok;
            home += std::string(home.empty() ? "" : ", ") + "team " + std::to_string(t) + " fleet at " +
                    (f == g_gc.planetFleet.end() ? std::string("none") : f->first) + " (base " + g_gc.planetBase[t] + ") " + (ok ? "PASS" : "FAIL");
        }
        checkpointf("GCCANCELPROOF GCHOME: %s - %s", home.c_str(), homeOk ? "PASS" : "FAIL");
        std::string from, to; bool picked = false;
        for (const auto& f : g_gc.planetFleet)
        {
            if (picked || f.second != me) continue;
            auto d = g_gc.dest.find(f.first);
            if (d == g_gc.dest.end()) continue;
            std::string fallback;
            for (const std::string& p : d->second)
                if (GcProofTeam(g_gc, p) == 3 - me)
                {
                    if (!g_gc.planetFleet.count(p)) { from = f.first; to = p; picked = true; break; }
                    if (fallback.empty()) fallback = p;
                }
            if (!picked && !fallback.empty()) { from = f.first; to = fallback; picked = true; }
        }
        if (!picked) { fail("no own fleet has an enemy planet next to it"); return 0; }
        if (!g_gal.loaded) { fail("gal1.lvl is not loaded (the 3D fleet screen the pad path needs)"); return 0; }
        g_gcp.before = g_gc; g_gcp.from = from; g_gcp.to = to;
        checkpointf("GCCANCELPROOF before: team %d fleet %s -> %s (owner team %d); turn %d, credits %d/%d, fleets [%s]",
                    me, from.c_str(), to.c_str(), GcProofTeam(g_gc, to), g_gc.turn, g_gc.resources[1], g_gc.resources[2], GcProofFleets(g_gc).c_str());
        g_gcp.phase = 1; g_gcp.next = clock + 0.2f;
        return 0;
    }
    if ((g_gcp.phase == 1 || g_gcp.phase == 5) && clock >= g_gcp.next)
    {
        if (top->tag != "galaxy") { if (clock > g_gcp.next + 5.0f) fail("the fleet screen did not come back"); return 0; }
        g_gal.selected = g_gcp.from; g_gal.next = g_gcp.to; g_gal.fleetSelected = true;
        checkpointf("GCCANCELPROOF move (%s): CROSS on the fleet screen, fleet %s selected, next planet %s",
                    g_gcp.phase == 1 ? "first attack" : "attack again", g_gcp.from.c_str(), g_gcp.to.c_str());
        g_gcp.phase += 1; g_gcp.next = clock + 1.0f;
        return SCE_CTRL_CROSS;
    }
    if ((g_gcp.phase == 2 || g_gcp.phase == 6) && clock >= g_gcp.next)
    {
        if (top->tag == "mode") { fail("the mode screen came first (retail's Input_Back is empty there) - not the announce"); return 0; }
        if (!GcBattleAnnounceShown()) { if (clock > g_gcp.next + 5.0f) fail("the battle announcement was not reached"); return 0; }
        std::string rows; for (const UiRow& r : top->rows) rows += " [" + r.label + " | " + r.key + (r.selectable ? "" : " (dim)") + "]";
        checkpointf("GCCANCELPROOF announce (%s): \"%s\" / \"%s\" rows%s - Cancel Attack offered %s",
                    g_gcp.phase == 2 ? "first attack" : "attack again", top->title.c_str(), top->prompt.c_str(), rows.c_str(),
                    GcBattleAllowBack() ? "YES" : "NO");
        g_gcp.phase += 1; g_gcp.next = clock + 0.3f;
        return 0;
    }
    if (g_gcp.phase == 3 && clock >= g_gcp.next)
    {
        if (!GcBattleAnnounceShown()) { if (clock > g_gcp.next + 5.0f) fail("the announcement left before Cancel"); return 0; }
        checkpoint("GCCANCELPROOF cancel: CIRCLE (ifs_freeform_battle Input_Back) on the announcement");
        g_gcp.phase = 4; g_gcp.next = clock + 0.5f;
        return SCE_CTRL_CIRCLE;
    }
    if (g_gcp.phase == 4 && clock >= g_gcp.next)
    {
        if (top->tag != "turn" && top->tag != "galaxy") { if (clock > g_gcp.next + 5.0f) fail("the fleet screen did not come back after Cancel"); return 0; }
        const GcState& b = g_gcp.before;
        const bool turnOk = g_gc.turn == b.turn && g_gc.activeTeam == b.activeTeam;
        const bool credOk = g_gc.resources[1] == b.resources[1] && g_gc.resources[2] == b.resources[2];
        const bool fleetOk = g_gc.planetFleet == b.planetFleet;
        const bool ownerOk = GcProofTeam(g_gc, g_gcp.to) == GcProofTeam(b, g_gcp.to);
        const bool pendOk = g_gc.pendingPlanet.empty();
        const std::string bonusCur = g_gc.activeBonus[1] + "/" + g_gc.activeBonus[2], bonusBefore = b.activeBonus[1] + "/" + b.activeBonus[2];
        const bool bonusOk = bonusCur == bonusBefore;
        const bool same = turnOk && credOk && fleetOk && ownerOk && pendOk && bonusOk;
        checkpointf("GCCANCELPROOF restored: turn %d=%d %s, credits %d/%d vs %d/%d %s, fleets [%s] vs [%s] %s, %s owner team %d vs %d %s, pending \"%s\" %s, bonuses \"%s\" vs \"%s\" %s -> %s",
                    g_gc.turn, b.turn, turnOk ? "PASS" : "FAIL",
                    g_gc.resources[1], g_gc.resources[2], b.resources[1], b.resources[2], credOk ? "PASS" : "FAIL",
                    GcProofFleets(g_gc).c_str(), GcProofFleets(b).c_str(), fleetOk ? "PASS" : "FAIL",
                    g_gcp.to.c_str(), GcProofTeam(g_gc, g_gcp.to), GcProofTeam(b, g_gcp.to), ownerOk ? "PASS" : "FAIL",
                    g_gc.pendingPlanet.c_str(), pendOk ? "PASS" : "FAIL", bonusCur.c_str(), bonusBefore.c_str(), bonusOk ? "PASS" : "FAIL", same ? "PASS" : "FAIL");
        g_gcp.phase = 5; g_gcp.next = clock + 0.2f;
        return 0;
    }
    if (g_gcp.phase == 7 && clock >= g_gcp.next)
    {
        if (!GcBattleAnnounceShown()) { if (clock > g_gcp.next + 5.0f) fail("the second announcement left before Accept"); return 0; }
        {
            std::string rows; for (const UiRow& r : top->rows) rows += " [" + r.label + " | " + r.key + (r.selectable ? "" : " (dim)") + "]";
            checkpointf("GCCANCELPROOF card stage: \"%s\" / \"%s\" rows%s (ifs_freeform_battle_card)", top->title.c_str(), top->prompt.c_str(), rows.c_str());
        }
        checkpoint("GCCANCELPROOF accept: CROSS on the announcement (ifs.freeform_battle Input_Accept)");
        g_gcp.phase = 8; g_gcp.next = clock;
        return SCE_CTRL_CROSS;
    }
    if (g_gcp.phase == 8 && clock >= g_gcp.next)
    {
        if (GcCardShown()) { checkpoint("GCCANCELPROOF card stage shown: the screen is open (stage 1)"); g_gcp.phase = 9; return 0; }
        if (top->tag == "mode") { checkpoint("GCCANCELPROOF mode screen: after the announcement (ifs_freeform_battle_mode)"); g_gcp.phase = 10; g_gcp.next = clock + 0.3f; return 0; }
        g_gcp.phase = 9;
        return 0;
    }
    if (g_gcp.phase == 10 && clock >= g_gcp.next && top->tag == "mode")
    {
        checkpointf("GCCANCELPROOF mode accept: CROSS on \"%s\" (ifs_freeform_battle_mode Input_Accept)", top->rows.empty() ? "?" : top->rows.front().label.c_str());
        g_gcp.phase = 11; g_gcp.next = clock + 0.3f;
        return SCE_CTRL_CROSS;
    }
    if (g_gcp.phase == 11 && clock >= g_gcp.next)
    {
        if (GcCardShown()) { checkpoint("GCCANCELPROOF card stage shown: the screen is open (stage 1)"); g_gcp.phase = 9; }
        else if (clock > g_gcp.next + 5.0f) fail("the card stage was not reached after the mode");
    }
    return 0;
}

static void GcEndHumanTurn()
{
    g_gcUndoValid = false;
    g_gcNote.clear();
    GcNextTurn(g_gc);
    GcOpenTurnOrBattle();
}
static bool GcSummaryAllowBack()
{
    UiScreenState* top = UiTop();
    return top != nullptr && top->id == UI_SCREEN_GC && (top->tag == "galaxy" || top->tag == "turn");
}
static void GcShowSummary()
{
    const bool allowBack = GcSummaryAllowBack();
    if (g_gal.loaded) { GalSetZoom(0); GalSnap(); }
    UiPush(GcBuildSummary(allowBack));
    checkpointf("GALCON4 summary: team %d, planets %d / %d, fleets %d, back %s", g_gc.humanTeam,
                GcCountPlanets(g_gc, g_gc.humanTeam), GcCountPlanetsInPlay(g_gc), GcFleetCount(g_gc, g_gc.humanTeam),
                allowBack ? "yes" : "no");
}
static void GcMusicStopForLoad()
{
    if (g_gcMusicOldDbg) return;
    MusicStopAndRelease("GC load display");
    checkpoint("GCLOADSCR: shell music stopped for the load display (retail ifs_freeform_load names no music)");
}
static void GcMusicStartForMode()
{
    if (g_gcMusicOldDbg) return;
    if (g_music.valid && g_musicStreamName == "gal_music") return;
    const bool ok = MusicSwitchTo(std::string(GAME_DATA_ROOT) + "sound/gal.lvl", "gal_music",
                                  std::vector<std::string>{ "#fd90d476" }, false, 1.0f, "GC mode music");
    checkpointf("GCLOADSCR: GC music %s - \"metagame_menu_music\": sound/gal.lvl stream \"gal_music\", segment 0xfd90d476, looping, gain 1.0",
                ok ? "PLAYING" : "FAILED to open");
}
static void GcMusicBackToShell()
{
    if (g_gcMusicOldDbg) return;
    std::vector<std::string> pool(kShellMusicPool, kShellMusicPool + 4);
    const bool ok = MusicSwitchTo(std::string(GAME_DATA_ROOT) + "sound/shell.lvl", "shell_music", pool, true, 1.0f, "GC left - shell soundtrack");
    checkpointf("GCLOADSCR: GC left - shell soundtrack %s (sound/shell.lvl stream \"shell_music\", cycled)", ok ? "PLAYING" : "FAILED to open");
}
static void GcStartGame(const GcState& st)
{
    g_gc = st;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    const bool firstLoad = !g_gal.loaded;
    if (firstLoad && !g_lsMem) { GcMusicStopForLoad(); LoadScreenBegin("gal_con", "gal_con", ""); }
    GalLoad();
    const uint64_t t1 = sceKernelGetProcessTimeWide();
    GcVoiceLoad();
    GcMusicStartForMode();
    const uint64_t t2 = sceKernelGetProcessTimeWide();
    GcBuyPreload();
    if (firstLoad)
        checkpointf("GCLOAD: game start %.1f s - galaxy %.1f s, voice %.1f s, purchase models %.1f s", (sceKernelGetProcessTimeWide() - t0) / 1e6,
                    (t1 - t0) / 1e6, (t2 - t1) / 1e6, (sceKernelGetProcessTimeWide() - t2) / 1e6);
    g_gcNote.clear();
    if (!g_gc.pendingPlanet.empty()) { GcPopAll(); UiPush(GcBuildBattle()); GcVoiceBattleEnter(g_gc); return; }
    if (g_gcResult.show)
    {
        g_gcResult.show = false; GcPopAll(); UiPush(GcBuildResult());
        if (g_gal.loaded) { GalSelect(g_gcResult.planet); GalSetZoom(2); GalMoveCameraTo(g_gcResult.planet + "_camera"); GalSnap(); }
        const bool space = GcIsWaypoint(g_gc, g_gcResult.planet);
        const bool humanWon = g_gcResult.winner == g_gc.humanTeam;
        const bool defended = humanWon && g_gcResult.attacker != g_gc.humanTeam;
        const char* kind = space ? (humanWon ? (defended ? "fleet_defended_us" : "fleet_won_us") : "fleet_lost_us")
                                 : (humanWon ? (defended ? "planet_defended" : "planet_won") : "planet_lost");
        if (space) GcVoiceEvent("result (fleet)", GcVoiceCue(g_gc, kind));
        else GcVoiceEvent("result (planet)", GcVoiceCue(g_gc, kind, g_gcResult.planet, "us"));
        return;
    }
    GcOpenTurnOrBattle();
}

static bool GcShellResume()
{
    if (!g_gcTemplatesBuilt) return false;
    GcState s;
    if (!GcLoad(s) || s.pendingPlanet.empty()) return false;
    const bool returning = FileExists(GC_RETURN_PATH) || FileExists(GC_RESULT_PATH);
    sceIoRemove(GC_RETURN_PATH);
    if (!returning) { checkpointf("GALCON4 resume: a battle at %s is pending, but this boot is not its return - menus", s.pendingPlanet.c_str()); return false; }
    FILE* f = fopen(GC_RESULT_PATH, "rb");
    if (f == nullptr) { checkpointf("GALCON4 resume: the battle at %s has no result (quit) - back to the battle screen", s.pendingPlanet.c_str()); g_gc = s; return true; }
    char line[256], mission[128] = {}, side[64] = {};
    while (fgets(line, sizeof(line), f)) { sscanf(line, "mission %127s", mission); sscanf(line, "winner %63s", side); }
    fclose(f);
    sceIoRemove(GC_RESULT_PATH);
    int winner = 0;
    for (int t = 1; t <= 2; ++t) if (strcasecmp(s.teamCode[t].c_str(), side) == 0) winner = t;
    if (strcasecmp(mission, s.pendingMission.c_str()) != 0 || winner == 0)
    {
        checkpointf("GALCON4 resume: result \"%s\" winner \"%s\" does not match the pending battle %s - ignored", mission, side, s.pendingMission.c_str());
        g_gc = s; return true;
    }
    const std::string p = s.pendingPlanet;
    const int before[3] = { 0, s.resources[1], s.resources[2] };
    GcApplyBattleResult(s, p, winner);
    g_gcResult = GcResultView{}; g_gcResult.show = true; g_gcResult.planet = p; g_gcResult.winner = winner;
    g_gcResult.attacker = s.pendingAttacker;
    for (int t = 1; t <= 2; ++t) { g_gcResult.gain[t] = s.resources[t] - before[t]; g_gcResult.battle[t] = g_gcLastBattleRes[t]; g_gcResult.planetRes[t] = g_gcLastPlanetRes[t]; }
    s.pendingPlanet.clear(); s.pendingMission.clear(); s.pendingAttacker = 0;
    g_gc = s;
    g_gcNote.clear();
    GcNextTurn(g_gc);
    GcSave(g_gc);
    checkpointf("GALCON4 resume: %s won at %s - turn %d, team %d to move", side, p.c_str(), g_gc.turn, g_gc.activeTeam);
    return true;
}

static float g_gcCardHold = -1.0f;
static uint64_t g_gcCardHoldStartUs = 0;
static bool g_gcCardDone = false;
static bool GcCardHoldActive() { return g_gcCardHold >= 0.0f; }
static void GcCardHoldAbort() { if (g_gcCardHold > 0.0f) { checkpointf("GCBONUSVO: the %.2f s card hold aborted by Accept (retail displayTimer = 0)", g_gcCardHold); g_gcCardHold = 0.0f; } }
static bool GcCardHoldTick(float dt, std::string& out)
{
    if (g_gcCardHold < 0.0f) return false;
    g_gcCardHold -= dt;
    if (g_gcCardHold > 0.0f) return false;
    g_gcCardHold = -1.0f;
    checkpointf("GCBONUSVO: the card hold ended after %.2f s - loading the battle now (the line has played)",
                (double)(sceKernelGetProcessTimeWide() - g_gcCardHoldStartUs) / 1e6);
    GcLaunchBattle();
    out = g_gcLaunchMission;
    g_gcLaunchMission.clear();
    g_gcCardDone = true;
    if (out.empty()) { GcNextTurn(g_gc); GcOpenTurnOrBattle(); return false; }
    return true;
}
static std::string GcShellAction(int row)
{
    UiScreenState* top = UiTop();
    if (top == nullptr || top->id != UI_SCREEN_GC || row < 0 || (size_t)row >= top->rows.size()) return std::string();
    const std::string tag = top->tag, key = top->rows[(size_t)row].key;
    GcState& g = g_gc; const int me = g.humanTeam;
    auto after = [&](const std::string& pre) { return key.compare(0, pre.size(), pre) == 0 ? key.substr(pre.size()) : std::string(); };
    checkpointf("GALCON4 row: screen \"%s\" key \"%s\"", tag.c_str(), key.c_str());
    if (key == "gcresume") { UiPop(); return std::string(); }
    if (key == "gcopts") { UiPush(UiBuildOptionsTop(false)); return std::string(); }
    if (key.compare(0, 5, "prof:") == 0 || key.compare(0, 3, "gc:") == 0 || key == "gcloadlist" || key == "gcsavelist" || key.compare(0, 5, "rote:") == 0)
    {
        if (key == "gcloadlist") { UiPush(GcBuildSaveList(false)); return std::string(); }
        if (key == "gcsavelist") { UiPush(GcBuildSaveList(true)); return std::string(); }
        if (!after("gc:loadslot:").empty()) { GcState t; if (GcLoad(t, GcSlotPath(atoi(after("gc:loadslot:").c_str())).c_str())) { GcSave(t); GcStartGame(t); } return std::string(); }
        if (!after("gc:saveslot:").empty()) { const int n = atoi(after("gc:saveslot:").c_str()); GcSave(g, GcSlotPath(n).c_str()); checkpointf("GCSAVE: saved to slot %d", n); g_gcNote = LocString("ifs.meta.load.saved", "Game saved"); UiPop(); return std::string(); }
        if (!after("gc:overwrite:").empty()) { UiPush(GcBuildYesNo("gcover", LocString("ifs.meta.load.confirm_save", "Would you like to save your progress?"), "gc:saveslot:" + after("gc:overwrite:"), "gc:no")); return std::string(); }
        if (key == "gc:no") { UiPop(); return std::string(); }
        if (tag == "gcover" && key.compare(0, 12, "gc:saveslot:") == 0) { UiPop(); }
        if (!after("prof:pick:").empty()) { ProfileSelect(atoi(after("prof:pick:").c_str())); SaveDebugOptions(); while (UiIsActive()) UiPop(); g_shellRequest = 1; return std::string(); }
        if (key == "prof:create")
        {
            if (!g_profileNoIme) { ProfileUiOpenKeyboard(); return std::string(); }
            std::string name = ProfileUniqueDefaultName();
            if (ProfileNameTaken(name)) { UiPush(GcBuildYesNo("profdup", LocString("ifs.Profile.dupname", "Entered name is already in use"), "prof:dupok", "prof:dupok")); return std::string(); }
            g_profilePendingName = name;
            UiPush(GcBuildDifficulty());
            return std::string();
        }
        if (key == "prof:dupok") { UiPop(); return std::string(); }
        if (!after("prof:diff:").empty())
        {
            ProfileSelect(ProfileAdd(g_profilePendingName, atoi(after("prof:diff:").c_str())));
            SaveDebugOptions();
            while (UiIsActive()) UiPop();
            g_shellRequest = 1;
            return std::string();
        }
        if (key == "prof:delete") { UiPush(GcBuildProfileDelete()); return std::string(); }
        if (!after("prof:del:").empty()) { UiPush(GcBuildYesNo("profdelask", LocString("ifs.Profile.confirm_delete", "Are you sure you want to delete this profile?"), "prof:delyes:" + after("prof:del:"), "prof:delno")); return std::string(); }
        if (key == "prof:delno") { UiPop(); return std::string(); }
        if (!after("prof:delyes:").empty()) { ProfileDelete(atoi(after("prof:delyes:").c_str())); while (UiIsActive()) UiPop(); UiPush(GcBuildProfiles()); return std::string(); }
        if (key == "rote:train") { ProfileSetTrainingDone(); while (UiIsActive()) UiPop(); return "geo1c_c"; }
        if (key == "rote:skip") { ProfileSetTrainingDone(); while (UiIsActive()) UiPop(); g_shellRequest = 2; return std::string(); }
        return std::string();
    }
    if (key == "load") { GcState s; if (GcLoad(s)) GcStartGame(s); }
    else if (!after("new:").empty()) { auto it = g_gcTemplates.find(after("new:")); if (it != g_gcTemplates.end()) GcStartGame(it->second); }
    else if (key == "move") UiPush(GcBuildMoveFrom());
    else if (!after("mode:").empty()) GcBeginBattle(g.pendingPlanet, after("mode:"));
    else if (key == "build") UiPush(GcBuildBuild());
    else if (key == "units") GcOpenUnitsTab();
    else if (key == "tech") GcOpenTechTab();
    else if (key == "overview") UiPush(GcBuildOverview());
    else if (key == "newturn") GcEndHumanTurn();
    else if (key == "end") GcShowSummary();
    else if (key == "quit") { GcSave(g); GcPopAll(); GalUnload(); GcVoiceUnload(); GcBuyUnload(); GcMusicBackToShell(); }
    else if (key == "done") { GcClearMetagame(); checkpoint("GALCON end: Done - metagame cleared (ifs_freeform_end 124-131, T1d ScriptCB_ClearMetagameState 0x0058a1e0); no finished game is offered as Resume"); GcPopAll(); GalUnload(); GcVoiceUnload(); GcBuyUnload(); GcMusicBackToShell(); }
    else if (key == "replace:yes" || key == "replace:no") GcBuyReplaceAnswer(key == "replace:yes");
    else if (key == "resultdone") GcOpenTurnOrBattle();
    else if (!after("from:").empty()) UiPush(GcBuildMoveTo(after("from:")));
    else if (!after("to:").empty() && tag.compare(0, 7, "moveto:") == 0)
    {
        const std::string from = tag.substr(7), to = after("to:");
        if (!GcCanMove(g, me, from, to)) { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceEvent("fleet move blocked", GcVoiceCue(g, "fleet_cannot_move_us")); return std::string(); }
        GcNoteUndo();
        GcMoveFleet(g, me, from, to);
        checkpointf("GALCON4 human team %d moves %s -> %s", me, from.c_str(), to.c_str());
        GcVoiceEvent("fleet move", GcVoiceCue(g, "fleet_move"));
        if (GcBattlePending(g, to)) GcBeginBattleAnnounce(to);
        else GcShowSummary();
    }
    else if (!after("at:").empty())
    {
        if (GcBuildFleet(g, me, after("at:"))) { UiPop(); UiPop(); UiPush(GcBuildTurn()); GcVoiceEvent("fleet built", GcVoiceCue(g, "fleet_bought_us")); }
        else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceFleetBroke(g, me); }
    }
    else if (!after("unit:").empty())
    {
        const std::string u = after("unit:");
        if (GcBuyUnit(g, me, u)) { const int c = top->cursor; UiPop(); UiPop(); UiPush(GcBuildTurn()); UiPush(GcBuildUnits()); UiTop()->cursor = c;
            GcVoiceEvent("unit bought", GcVoiceCue(g, "unit_bought", GcVoiceUnitName(u), "us")); }
        else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceEvent("unit not bought", GcVoiceCue(g, "unit_broke_us")); }
    }
    else if (!after("tech:").empty())
    {
        const int ti = atoi(after("tech:").c_str());
        if (GcBuyTech(g, me, ti)) { const int c = top->cursor; UiPop(); UiPop(); UiPush(GcBuildTurn()); UiPush(GcBuildTech()); UiTop()->cursor = c;
            if (ti >= 1 && (size_t)ti <= g_gcCatalog.techs.size())
            {
                const GcTech& t = g_gcCatalog.techs[(size_t)ti - 1];
                GcVoiceEvent("tech bought", GcVoiceCue(g, "tech_bought", t.name, "us"));
                GcVoiceEvent("tech bought (bonus)", GcVoiceCue(g, "bonus_bought", t.bonus, "us"));
            } }
        else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceEvent("tech broke", GcVoiceCue(g, "tech_broke_us")); GcVoiceEvent("tech broke (bonus)", GcVoiceCue(g, "bonus_broke_us")); }
    }
    else if (!after("card:").empty())
    {
        if (GcCardHoldActive()) return std::string();
        const int k = atoi(after("card:").c_str());
        float hold = 0.5f;
        if (k >= 0 && k < 3 && g.techUsing[me][k] > 0)
        {
            g.activeBonus[me] = g_gcCatalog.techs[(size_t)g.techUsing[me][k] - 1].bonus;
            g.techUsing[me][k] = 0;
            GcVoiceEvent("bonus card played", GcVoiceCue(g, "bonus_played", g.activeBonus[me], "us"));
            hold = 3.0f;
        }
        else if (k >= 0) GcVoiceEvent("bonus card cannot play", GcVoiceCue(g, "bonus_cannot_play"));
        g_gcCardHold = hold;
        g_gcCardHoldStartUs = sceKernelGetProcessTimeWide();
        if (g_gcCardHoldOldDbg)
        {
            g_gcCardHold = -1.0f;
            checkpointf("GCBONUSVO: gcholdold - the card launch is immediate (the old rule)");
            GcLaunchBattle();
            if (!g_gcLaunchMission.empty()) { std::string m; m.swap(g_gcLaunchMission); return m; }
            GcNextTurn(g); GcOpenTurnOrBattle();
            return std::string();
        }
        checkpointf("GCBONUSVO: card \"%s\" accepted - the battle loads in %.1f s (T1 ifs_freeform_battle_card AcceptBonus displayTimer)", k >= 0 ? "played" : "none", hold);
        return std::string();
    }
    return std::string();
}

static std::string GcAutotestPick()
{
    UiScreenState* top = UiTop();
    if (top == nullptr || top->id != UI_SCREEN_GC) return std::string();
    if (top->tag == "turn" || top->tag == "galaxy")
    {
        GcState& g = g_gc;
        if (g_gcSummaryTest && !g_gcSummaryShown) { g_gcSummaryShown = true; GcShowSummary(); return std::string(); }
        const std::string to = GcAiTurn(g, g_gcRnd);
        if (!to.empty() && GcBattlePending(g, to)) { GcBeginBattleAnnounce(to); return std::string(); }
        GcEndHumanTurn();
        return std::string();
    }
    if (top->tag == "battle")
    {
        if (g_gcBattleStage == 0) { GcBattleAnnounceInput(SCE_CTRL_CROSS); return std::string(); }
        return top->rows.empty() ? std::string() : top->rows.front().key;
    }
    if (top->tag == "mode") return top->rows.empty() ? std::string() : top->rows.front().key;
    if (top->tag == "result") return "resultdone";
    if (top->tag == "summary") return "newturn";
    return std::string();
}
static std::string GcGalaxyKeyLine();
static std::vector<std::string> GcGalaxyInfoLines();
static void GcLogAllScreens()
{
    auto dump = [](const UiScreenState& s) {
        std::string rows; for (const UiRow& r : s.rows) rows += " [" + r.label + (r.detail.empty() ? "" : " | " + r.detail) + (r.selectable ? "" : " (dim)") + "]";
        checkpointf("GALCON4 screen %s: \"%s\" / \"%s\"%s", s.tag.c_str(), s.title.c_str(), s.prompt.c_str(), rows.c_str());
    };
    dump(GcBuildRoot()); dump(GcBuildTurn()); dump(GcBuildMoveFrom());
    for (const auto& f : g_gc.planetFleet) if (f.second == g_gc.humanTeam) { dump(GcBuildMoveTo(f.first)); break; }
    dump(GcBuildBuild()); dump(GcBuildUnits()); dump(GcBuildTech()); dump(GcBuildOverview());
    {
        bool dumped = false;
        for (const auto& pm : g_gc.planetMission)
        {
            const std::vector<std::string> modes = GcBuiltModes(g_gc, pm.first);
            std::string names;
            for (const std::string& m : modes) names += " " + m;
            if (modes.size() > 1)
            {
                checkpointf("GALCON4 modes at %s:%s", pm.first.c_str(), names.c_str());
                if (!dumped) { dumped = true; dump(GcBuildMode(pm.first, modes)); }
            }
        }
        if (!g_gc.spaceMission.empty())
        {
            std::vector<std::string> modes; for (const auto& kv : g_gc.spaceMission) modes.push_back(kv.first);
            checkpointf("GALCON4 space modes:%s mode screen %u", ([&] { std::string s; for (auto& m : modes) s += " " + m; return s; })().c_str(), (unsigned)modes.size());
            if (!dumped && modes.size() > 1)
            {
                std::string waypoint;
                for (const auto& d : g_gc.dest) if (g_gc.planetTeam.find(d.first) == g_gc.planetTeam.end()) { waypoint = d.first; break; }
                if (!waypoint.empty()) { dump(GcBuildMode(waypoint, modes)); dumped = true; }
            }
        }
        if (!dumped) checkpoint("GALCON4 modes: no planet lists more than one built mode");
    }
    dump(GcBuildSummary(GcSummaryAllowBack()));
    checkpointf("GALCON4 summary state: planets in play %d, team1 %d / team2 %d; fleets team1 %d / team2 %d; back %s",
                GcCountPlanetsInPlay(g_gc), GcCountPlanets(g_gc, 1), GcCountPlanets(g_gc, 2),
                GcFleetCount(g_gc, 1), GcFleetCount(g_gc, 2), GcSummaryAllowBack() ? "yes" : "no");
    checkpointf("GALCON4 hud keys: \"%s\"", GcGalaxyKeyLine().c_str());
    {
        const std::vector<std::string> info = GcGalaxyInfoLines();
        std::string all;
        for (const std::string& l : info) all += " [" + l + "]";
        checkpointf("GALCON4 hud info: %s", info.empty() ? "(planet has no owner - the script blanks the text)" : all.c_str());
    }
}
static void GcLogKeys()
{
    for (const char* k : { "ifs.freeform.credits", "ifs.freeform.purchase.navy.build", "ifs.freeform.defendmode", "ifs.freeform.attack", "common.victory",
                           "common.defeat", "ifs.freeform.done", "ifs.pause.quit", "common.quit", "ifs.freeform.battleresult", "ifs.freeform.fleetbattle" })
        checkpointf("GALCON4 key %s = \"%s\"", k, LocString(k, "<missing>").c_str());
}

static bool g_galMovePressed = false;
static int  g_galZoomLevel = 1;
static bool g_galFocusScreen = false;
static std::string GalSuggestedMove(const std::string& from)
{
    const std::map<std::string, float> w = GcAiWeights(g_gc, g_gc.humanTeam);
    std::string best = from; float bw = -1e30f;
    auto d = g_gc.dest.find(from);
    if (d != g_gc.dest.end())
        for (const std::string& p : d->second)
        {
            if (!GcCanMove(g_gc, g_gc.humanTeam, from, p)) continue;
            const float v = w.count(p) ? w.at(p) : 0.0f;
            if (v > bw) { bw = v; best = p; }
        }
    return best;
}
static void GalOnTurnStart()
{
    std::string start = g_gc.planetBase[g_gc.humanTeam];
    for (const auto& f : g_gc.planetFleet) if (f.second == g_gc.humanTeam) { start = f.first; break; }
    const std::string& lf = g_gc.lastFleet[g_gc.humanTeam];
    if (!lf.empty() && g_gc.planetFleet.count(lf)) start = lf;
    g_gal.selected.clear(); GalSelect(start);
    g_gal.fleetSelected = false; g_galFocusScreen = false;
    GalSetZoom(g_galZoomLevel); GalSnap();
}
static std::string GalActionHint()
{
    const int me = g_gc.humanTeam; const std::string& p = g_gal.selected;
    if (g_gal.fleetSelected) return LocString("ifs.freeform.fleet.move", "Move");
    auto f = g_gc.planetFleet.find(p);
    if (f != g_gc.planetFleet.end() && f->second == me) return LocString("ifs.freeform.fleet.select", "Select Fleet");
    if (g_gc.planetTeam.count(p) && g_gc.planetTeam.at(p) == me) return GcFmt("ifs.freeform.fleet.build", "Build a fleet over %s", GcPlanetName(g_gc, p, true)) + "  (" + GcCredits(GcFleetCost(g_gc, me)) + ")";
    return std::string();
}
static std::string GcGalaxyInput(const SceCtrlData& pad, uint32_t pressed)
{
    GcState& g = g_gc; const int me = g.humanTeam;
    if (!(pad.buttons & SCE_CTRL_UP)) pressed &= ~SCE_CTRL_UP;
    if (!(pad.buttons & SCE_CTRL_DOWN)) pressed &= ~SCE_CTRL_DOWN;
    {
        const std::string& sp = g_gal.selected;
        const bool ownFleet = g.planetFleet.count(sp) && g.planetFleet.at(sp) == me;
        g_gal.buildHere = !ownFleet && g.planetTeam.count(sp) && g.planetTeam.at(sp) == me && g.resources[me] >= GcFleetCost(g, me);
    }
    const float x = ((float)pad.lx - 128.0f) / 128.0f, y = ((float)pad.ly - 128.0f) / 128.0f;
    const float mag = x * x + y * y;
    if (g_galMovePressed) { if (mag < 0.01f) g_galMovePressed = false; }
    else if (mag > 0.4096f && !g_galFocusScreen)
    {
        g_galMovePressed = true;
        const float sc = sqrtf(mag);
        const std::string p = GalStickPick(x / sc, y / sc, g_gal.fleetSelected);
        if (!p.empty())
        {
            PlayUiSoundEffect(UI_SFX_NAVIGATE);
            if (g_gal.fleetSelected) g_gal.next = p;
            else
            {
                GalSelect(p);
                if (!GcIsWaypoint(g, p) && g.planetTeam.count(p) && g.planetTeam.at(p) == me)
                    GcVoiceEvent("planet name", GcVoiceCue(g, "planet_name", p));
            }
        }
    }
    if (g_galFocusScreen)
    {
        if (pressed & (SCE_CTRL_CIRCLE | SCE_CTRL_DOWN)) { g_galFocusScreen = false; GalSetZoom(g_galZoomLevel); GalMoveCameraTo(g_gal.selected); PlayUiSoundEffect(UI_SFX_CANCEL); }
        return std::string();
    }
    if (pressed & SCE_CTRL_UP)
    {
        if (g_galZoomLevel < 1) { ++g_galZoomLevel; GalSetZoom(g_galZoomLevel); }
        else if (g.planetTeam.count(g_gal.selected)) { g_galFocusScreen = true; GalSetZoom(2); GalMoveCameraTo(g_gal.selected + "_camera"); }
        PlayUiSoundEffect(UI_SFX_NAVIGATE);
    }
    if ((pressed & SCE_CTRL_DOWN) && g_galZoomLevel > 0) { --g_galZoomLevel; GalSetZoom(g_galZoomLevel); PlayUiSoundEffect(UI_SFX_NAVIGATE); }
    if (pressed & SCE_CTRL_CROSS)
    {
        const std::string start = g_gal.selected;
        if (g_gal.fleetSelected)
        {
            const std::string next = g_gal.next;
            if (next != start && GcCanMove(g, me, start, next))
            {
                PlayUiSoundEffect(UI_SFX_CONFIRM);
                g_gal.fleetSelected = false;
                GcNoteUndo();
                GcMoveFleet(g, me, start, next);
                GalSelect(next);
                checkpointf("GALVIEW human team %d moves %s -> %s", me, start.c_str(), next.c_str());
                GcVoiceEvent("fleet move", GcVoiceCue(g, "fleet_move"));
                if (GcBattlePending(g, next)) GcBeginBattleAnnounce(next); else GcShowSummary();
            }
            else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceEvent("fleet move blocked", GcVoiceCue(g, "fleet_cannot_move_us")); }
        }
        else if (g.planetFleet.count(start) && g.planetFleet.at(start) == me)
        {
            g_gal.fleetSelected = true; g_gal.next = GalSuggestedMove(start);
            PlayUiSoundEffect(UI_SFX_CONFIRM);
        }
        else if (g.planetTeam.count(start) && g.planetTeam.at(start) == me)
        {
            if (GcBuildFleet(g, me, start)) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcVoiceEvent("fleet built", GcVoiceCue(g, "fleet_bought_us")); }
            else { PlayUiSoundEffect(UI_SFX_ERROR); GcVoiceFleetBroke(g, me); }
        }
        else PlayUiSoundEffect(UI_SFX_ERROR);
    }
    if ((pressed & SCE_CTRL_CIRCLE) && g_gal.fleetSelected)
    {
        g_gal.fleetSelected = false; g_gal.next = g_gal.selected; PlayUiSoundEffect(UI_SFX_CANCEL);
        GcVoiceEvent("fleet deselect", GcVoiceCue(g, "fleet_cancel_move"));
    }
    if (pressed & SCE_CTRL_SQUARE) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcShowSummary(); }
    if (pressed & SCE_CTRL_LTRIGGER) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcOpenTechTab(); }
    if (pressed & SCE_CTRL_RTRIGGER) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcOpenUnitsTab(); }
    if (pressed & (SCE_CTRL_START | SCE_CTRL_TRIANGLE)) { PlayUiSoundEffect(UI_SFX_CONFIRM); UiPush(GcMenuOld() ? GcBuildTurn() : GcBuildMenu()); }
    return std::string();
}
static bool GcGalaxyShown()
{
    if (!g_gal.loaded) return false;
    for (const UiScreenState& s : g_uiStack) if (s.id == UI_SCREEN_GC && s.tag != "root") return true;
    return false;
}
static std::string GcGalaxyKeyLine()
{
    return std::string("{btnmisc} ") + LocString("ifs.freeform.endturn", "End Turn") + "    " + GcGlyphL() + " " + LocString("ifs.freeform.navigation.bonus", "Bonus")
         + "    " + GcGlyphR() + " " + LocString("ifs.freeform.navigation.units", "Units") + "    {btn_start} " + LocString("common.quit", "Menu");
}
static std::vector<std::string> GcGalaxyInfoLines()
{
    const GcState& g = g_gc;
    std::vector<std::string> out;
    const std::string& p = g_gal.fleetSelected ? g_gal.next : g_gal.selected;
    auto t = g.planetTeam.find(p);
    if (t == g.planetTeam.end() || t->second <= 0) return out;
    auto v = g.value.find(p);
    const GcPlanetValue pv = v == g.value.end() ? GcPlanetValue{} : v->second;
    out.push_back(GcFmt("ifs.freeform.victorycredits", "Victory Resources: %s0 Credits", std::to_string(pv.victory)));
    out.push_back(GcFmt("ifs.freeform.turncredits", "Planetary Bonus: %s0 Credits", std::to_string(pv.turn)));
    if (p == g.planetBase[t->second]) out.push_back(LocString(("ifs.freeform.base." + g.teamCode[t->second]).c_str(), GcSideName(g, t->second)));
    return out;
}
static void GcGalaxyHud()
{
    const GcState& g = g_gc; const int me = g.humanTeam;
    UiBeginOverlay();
    float r, gg, b; GalTeamColor(me, r, gg, b);
    DrawRealText(g_uiFont, GcSideName(g, me).c_str(), 24.0f, 34.0f, 0.8f, r / 255.0f, gg / 255.0f, b / 255.0f, 1.0f);
    DrawRealText(g_uiFont, GcCredits(g.resources[me]).c_str(), 24.0f, 60.0f, 0.6f, 1.0f, 1.0f, 0.13f, 1.0f);
    if (!g_gcNote.empty()) DrawRealText(g_uiFont, g_gcNote.c_str(), 24.0f, 84.0f, 0.5f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    const std::string& p = g_gal.fleetSelected ? g_gal.next : g_gal.selected;
    const int team = g.planetTeam.count(p) ? g.planetTeam.at(p) : 0;
    float pr, pg, pb; GalTeamColor(team, pr, pg, pb);
    const std::string pname = GcIsWaypoint(g, p) ? std::string() : GcPlanetName(g, p, true);
    if (!pname.empty()) DrawRealText(g_uiFont, pname.c_str(), 24.0f, (float)SCREEN_H - 92.0f, 0.75f, pr / 255.0f, pg / 255.0f, pb / 255.0f, 1.0f);
    if (team > 0) DrawRealText(g_uiFont, GcSideName(g, team).c_str(), 24.0f, (float)SCREEN_H - 68.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    {
        const std::vector<std::string> info = GcGalaxyInfoLines();
        float y = (float)SCREEN_H - 110.0f - 18.0f * (float)(info.empty() ? 0 : info.size() - 1);
        for (const std::string& line : info)
        {
            const float w = RealTextWidth(g_uiFont, line.c_str(), 0.5f);
            DrawRealText(g_uiFont, line.c_str(), 0.5f * ((float)SCREEN_W - w), y, 0.5f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
            y += 18.0f;
        }
    }
    const std::string hint = GalActionHint();
    if (!hint.empty()) DrawRealText(g_uiFont, ("{btna} " + hint).c_str(), 24.0f, (float)SCREEN_H - 40.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    const std::string keys = GcGalaxyKeyLine();
    const float kw = RealTextWidth(g_uiFont, keys.c_str(), 0.5f);
    DrawRealText(g_uiFont, keys.c_str(), (float)SCREEN_W - kw - 20.0f, (float)SCREEN_H - 18.0f, 0.5f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.8f);
    UiEndOverlay();
}
static void GcGalaxyHudShotNote() { checkpointf("GALVIEW shot: selected \"%s\" zoom %d alpha %.2f", g_gal.selected.c_str(), g_gal.zoom, g_gal.renderAlpha); }

static void GcAiFinish()
{
    GcAiShow& a = g_gcAiShow;
    GcState& g = g_gc;
    if (!a.to.empty() && GcBattlePending(g, a.to)) { g_gcNote = GcSideName(g, a.ai) + " -> " + GcPlanetName(g, a.to, true); GcBeginBattleAnnounce(a.to); return; }
    g_gcNote = a.to.empty() ? std::string() : GcSideName(g, a.ai) + " -> " + GcPlanetName(g, a.to, true);
    GcNextTurn(g);
    GcOpenTurnOrBattle();
}
static bool GcAiWaitOld()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "gcaiwaitold")) s = 1; } }
    return s == 1;
}
static void GcAiShowTick(float dt, uint32_t pressed)
{
    GcAiShow& a = g_gcAiShow;
    a.t += dt;
    switch (a.stage)
    {
        case 0: if (a.t >= 2.0f) { g_gc.planetFleet[a.built] = a.ai; a.stage = 1; a.t = 0; } break;
        case 1: if (a.t >= 1.0f) { a.stage = 2; a.t = 0; } break;
        case 2:
            if (a.from.empty()) { g_gc = a.after; g_gcRnd = a.rnd; a.stage = 4; break; }
            GalSelect(a.from); g_gal.next = a.to; a.stage = 3; a.t = 0; break;
        case 3:
            if (a.t >= 2.0f) { g_gc = a.after; g_gcRnd = a.rnd; GalSelect(a.to); a.stage = 5; a.t = 0; } break;
        case 4: GcAiFinish(); return;
        case 5: {
            if ((pressed & SCE_CTRL_CROSS) || (!GcAiWaitOld() && a.t >= 1.0f)) { PlayUiSoundEffect(UI_SFX_CONFIRM); GcAiFinish(); }
            break; }
    }
}
static void GcAiHud()
{
    const GcAiShow& a = g_gcAiShow;
    UiBeginOverlay();
    float r, g, b; GalTeamColor(a.ai, r, g, b);
    DrawRealText(g_uiFont, GcSideName(g_gc, a.ai).c_str(), 24.0f, 34.0f, 0.8f, r / 255.0f, g / 255.0f, b / 255.0f, 1.0f);
    const std::string& p = g_gal.fleetSelected ? g_gal.next : g_gal.selected;
    if (!p.empty()) DrawRealText(g_uiFont, GcPlanetName(g_gc, p, true).c_str(), 24.0f, (float)SCREEN_H - 92.0f, 0.75f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 1.0f);
    if (a.stage == 5) DrawRealText(g_uiFont, ("{btna} " + LocString("common.accept", "Accept")).c_str(), 24.0f, (float)SCREEN_H - 40.0f, 0.55f, UI_UNSEL_R, UI_UNSEL_G, UI_UNSEL_B, 0.9f);
    UiEndOverlay();
}
