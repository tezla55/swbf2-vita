
#include "split/port_state.h"
#include "split/fx.h"

bool g_fxRandOld = false;
static uint32_t s_fxRandState = 0x2545f491u;
float FxRand()
{
    if (g_fxRandOld) return (float)rand() / (float)RAND_MAX;
    s_fxRandState = s_fxRandState * 1664525u + 1013904223u;
    return (float)(s_fxRandState >> 8) / 16777216.0f;
}

std::unordered_map<uint32_t, FxDef> g_fxDefs;

FxTxtList FxTxtScope::GetFields(uint32_t h) const { FxTxtList l; for (const FxTxtNode& k : kids) if (k.h == h) l.v.push_back(&k); return l; }

static bool FxTxtParseBlock(const std::string& t, size_t& i, std::vector<FxTxtNode>& out, int depth)
{
    auto skipWs = [&]() {
        for (;;)
        {
            while (i < t.size() && isspace((unsigned char)t[i])) ++i;
            if (i + 1 < t.size() && t[i] == '/' && t[i + 1] == '/') { while (i < t.size() && t[i] != '\n') ++i; continue; }
            break;
        }
    };
    for (;;)
    {
        skipWs();
        if (i >= t.size()) return depth == 0;
        if (t[i] == '}') { ++i; return depth > 0; }
        size_t n0 = i;
        while (i < t.size() && (isalnum((unsigned char)t[i]) || t[i] == '_')) ++i;
        if (i == n0) { ++i; continue; }
        FxTxtNode node; node.h = LibSWBF2::FNV::Hash(String(t.substr(n0, i - n0).c_str()));
        skipWs();
        if (i < t.size() && t[i] == '(')
        {
            ++i; std::string cur; bool inStr = false, had = false;
            for (; i < t.size(); ++i)
            {
                const char c = t[i];
                if (inStr) { if (c == '"') { inStr = false; } else cur += c; continue; }
                if (c == '"') { inStr = true; had = true; continue; }
                if (c == ',' || c == ')')
                {
                    while (!cur.empty() && isspace((unsigned char)cur.back())) cur.pop_back();
                    size_t b = 0; while (b < cur.size() && isspace((unsigned char)cur[b])) ++b;
                    if (had || b < cur.size()) node.vals.push_back(cur.substr(b));
                    cur.clear(); had = false;
                    if (c == ')') { ++i; break; }
                    continue;
                }
                cur += c;
            }
        }
        skipWs();
        if (i < t.size() && t[i] == ';') ++i;
        skipWs();
        if (i < t.size() && t[i] == '{') { ++i; if (!FxTxtParseBlock(t, i, node.m_Scope.kids, depth + 1)) return false; }
        out.push_back(std::move(node));
    }
}

void LoadEffectDefs(const Level* lvl, const char* what, const char* nameFilter)
{
    if (lvl == nullptr) return;
    const List<const Config*> cfgs = lvl->GetConfigs(EConfigType::Effect);
    uint32_t n = 0;
    for (size_t c = 0; c < cfgs.Size(); ++c)
    {
        if (nameFilter != nullptr)
        {
            static const char* const kJet[] = { "rep_sfx_jetpack", "cis_sfx_jetpack", "imp_sfx_jetpack", "all_sfx_jetpack", "rep_sfx_jetpack_idle", "cis_sfx_jetpack_idle", "imp_sfx_jetpack_idle", "all_sfx_jetpack_idle" };
            bool want = false; for (const char* k : kJet) if (cfgs[c]->m_Name == LibSWBF2::FNV::Hash(String(k))) want = true;
            if (!want) continue;
        }
        FxDef def;
        FxParseEmitterList(cfgs[c]->GetFields(FxH::ParticleEmitter), def.emitters, lvl);
        if (!def.emitters.empty()) { g_fxDefs[cfgs[c]->m_Name] = std::move(def); ++n; }
    }
    checkpointf("M461 effects: %u of %u Effect configs parsed from %s", n, (unsigned)cfgs.Size(), what);
}

void LoadConsoleEffects()
{
    static const char* const kConsoleFx[] = { "com_sfx_ord_exp" };
    const std::string dir = "ux0:data/swbf2/BF2_ModTools/data/Common/effects/";
    for (const char* name : kConsoleFx)
    {
        std::string t;
        if (FILE* f = fopen((dir + name + ".fx").c_str(), "rb"))
        {
            char buf[4096]; size_t r;
            while ((r = fread(buf, 1, sizeof buf, f)) > 0) t.append(buf, r);
            fclose(f);
        }
        if (t.empty()) { checkpointf("CONSOLE FX %s: no ModTools source - keeping the PC effect", name); continue; }

        for (size_t q = t.find("Texture(\""); q != std::string::npos; q = t.find("Texture(\"", q + 1))
        {
            const size_t a0 = q + 9, a1 = t.find('"', a0);
            if (a1 == std::string::npos) break;
            const std::string tex = t.substr(a0, a1 - a0);
            if (tex.empty() || g_lvlTexPixels.count(tex)) continue;

            FILE* f = fopen((dir + tex + ".tga").c_str(), "rb");
            if (f == nullptr) { checkpointf("CONSOLE FX %s: texture %s.tga not in ModTools", name, tex.c_str()); continue; }
            uint8_t h[18] = {};
            if (fread(h, 1, 18, f) == 18 && h[2] == 2 && (h[16] == 32 || h[16] == 24))
            {
                const uint16_t w = (uint16_t)(h[12] | (h[13] << 8)), hh = (uint16_t)(h[14] | (h[15] << 8));
                const int bp = h[16] / 8; const bool topDown = (h[17] & 0x20) != 0;
                if (h[0]) fseek(f, h[0], SEEK_CUR);
                std::vector<uint8_t> raw((size_t)w * hh * bp);
                if (w && hh && fread(raw.data(), 1, raw.size(), f) == raw.size())
                {
                    LvlTexPixels& e = g_lvlTexPixels[tex]; e.w = w; e.h = hh; e.px.resize((size_t)w * hh * 4);
                    for (uint32_t y = 0; y < hh; ++y)
                        for (uint32_t x = 0; x < w; ++x)
                        {
                            const uint8_t* sp = &raw[((size_t)(topDown ? y : hh - 1 - y) * w + x) * bp];
                            uint8_t* dp = &e.px[((size_t)y * w + x) * 4];
                            dp[0] = sp[2]; dp[1] = sp[1]; dp[2] = sp[0]; dp[3] = (bp == 4) ? sp[3] : 255;
                        }
                    checkpointf("CONSOLE FX %s: texture %s %ux%u from ModTools", name, tex.c_str(), (unsigned)w, (unsigned)hh);
                }
            }
            fclose(f);
        }
        std::vector<FxTxtNode> top; size_t i = 0;
        if (!FxTxtParseBlock(t, i, top, 0)) { checkpointf("CONSOLE FX %s: parse failed - keeping the PC effect", name); continue; }
        FxTxtList roots; for (const FxTxtNode& n : top) if (n.h == FxH::ParticleEmitter) roots.v.push_back(&n);
        FxDef def;
        FxParseEmitterList(roots, def.emitters, nullptr);
        if (def.emitters.empty()) { checkpointf("CONSOLE FX %s: no emitters - keeping the PC effect", name); continue; }
        g_fxDefs[LibSWBF2::FNV::Hash(String(name))] = std::move(def);
        checkpointf("CONSOLE FX %s: the console source replaces the PC effect (%u emitters)", name, (unsigned)g_fxDefs[LibSWBF2::FNV::Hash(String(name))].emitters.size());
    }
}
