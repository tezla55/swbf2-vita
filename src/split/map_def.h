
struct MapDef
{
    std::string mission = "geo1c_con";
    std::string code = "geo1";
    char era = 'c';
    std::string mode = "con";
    std::string worldLvl;
    std::vector<std::string> worldSubs;
    std::string soundLvl, soundStream;
    bool fromScript = false;
};
static MapDef g_map;
static bool g_consoleOverlay = false;
static std::unordered_map<std::string, int> g_consoleMissionUnits;
static std::unordered_map<std::string, std::string> g_consoleWorld;
static std::unordered_map<std::string, std::vector<float>> g_consoleSky;
static bool ConsoleWorldProp(const std::string& instName, const char* prop, float& out)
{
    if (!g_consoleOverlay) return false;
    std::string k = g_map.code + "|" + instName + "|" + prop;
    for (char& c : k) c = (char)tolower((unsigned char)c);
    auto it = g_consoleWorld.find(k);
    if (it == g_consoleWorld.end()) return false;
    out = (float)atof(it->second.c_str());
    return true;
}
static const std::vector<float>* ConsoleMapVals(const char* key)
{
    if (!g_consoleOverlay) return nullptr;
    std::string k = g_map.code + "|" + key;
    for (char& c : k) c = (char)tolower((unsigned char)c);
    auto it = g_consoleSky.find(k);
    return it == g_consoleSky.end() ? nullptr : &it->second;
}
static std::string MapObjectiveKey()
{
    const std::string m = (g_map.mode == "con") ? "conquest" : (g_map.mode == "ctf" ? "ctf" : g_map.mode);
    return "level." + g_map.code + ".objectives." + m;
}
static const char* const SHELL_LAUNCH_PATH = "ux0:data/swbf2/launch.txt";
static bool g_fromShell = false;
static std::vector<std::string> g_playlistRest;
static const char* const SHELL_RETURN_PATH = "ux0:data/swbf2/shell_return.txt";
static const char* const SHELL_RESTART_PATH = "ux0:data/swbf2/restart.txt";
static bool g_restartedRun = false;
static const char* const SHELL_HANDOFF_TOKEN_PATH = "ux0:data/swbf2/handoff.txt";
static const char* const BOOT_GEN_PATH = "ux0:data/swbf2/boot_gen.txt";
static const char* const GC_BATTLE_PATH = "ux0:data/swbf2/gc_battle.txt";
static const char* const GC_RETURN_PATH = "ux0:data/swbf2/gc_return.txt";
static int g_bootGen = 0;
static void WriteHandoffToken();
static void WriteLaunchFile(const std::vector<std::string>& missions);
struct RestartLaunchContext { bool present = false; int rules = -1; int fromShell = 0; };
static bool RestartInPlaceToken()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0; char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "restartinplace")) s = 1; }
    }
    return s == 1;
}
static void WriteRestartLaunch(const std::string& mission, const std::vector<std::string>& rest, int rules, bool fromShell)
{
    std::vector<std::string> missions;
    missions.push_back(mission);
    for (const std::string& m : rest) missions.push_back(m);
    WriteLaunchFile(missions);
    FILE* f = fopen(SHELL_RESTART_PATH, "w");
    if (f != nullptr) { fprintf(f, "rules %d\nfromshell %d\n", rules, fromShell ? 1 : 0); fclose(f); }
    checkpointf("RESTARTRELOAD launch file: \"%s\" + %u playlist mission(s), rules %d, from shell %d",
                mission.c_str(), (unsigned)rest.size(), rules, (int)fromShell);
}
static RestartLaunchContext TakeRestartLaunchContext()
{
    RestartLaunchContext c;
    FILE* f = fopen(SHELL_RESTART_PATH, "r");
    if (f == nullptr) return c;
    char key[32] = {}; int v = 0;
    while (fscanf(f, "%31s %d", key, &v) == 2)
    {
        if (strcmp(key, "rules") == 0) c.rules = v;
        else if (strcmp(key, "fromshell") == 0) c.fromShell = v;
    }
    fclose(f);
    sceIoRemove(SHELL_RESTART_PATH);
    c.present = true;
    return c;
}
static void WriteHandoffToken()
{
    FILE* f = fopen(SHELL_HANDOFF_TOKEN_PATH, "w");
    if (f == nullptr) { checkpointf("STALEHANDOFF boot gen %d: could not write the commit token", g_bootGen); return; }
    fprintf(f, "gen %d\n", g_bootGen);
    fclose(f);
}
static void RelaunchApp(const char* why)
{
    checkpointf("M480 relaunch: %s", why);
    WriteHandoffToken();
    const int r = sceAppMgrLoadExec("app0:eboot.bin", nullptr, nullptr);
    sceIoRemove(SHELL_HANDOFF_TOKEN_PATH);
    checkpointf("M480 sceAppMgrLoadExec failed (0x%08X) - exiting", (unsigned)r);
    sceKernelExitProcess(0);
}
static void WriteLaunchFile(const std::vector<std::string>& missions)
{
    if (FILE* f = fopen(SHELL_LAUNCH_PATH, "w"))
    {
        for (const std::string& m : missions) fprintf(f, "%s\n", m.c_str());
        fclose(f);
    }
}
static void LeaveMission(bool nextInPlaylist)
{
    if (nextInPlaylist && !g_playlistRest.empty()) { WriteLaunchFile(g_playlistRest); RelaunchApp("next playlist mission"); }
    else { sceIoRemove(SHELL_LAUNCH_PATH); if (FILE* f = fopen(SHELL_RETURN_PATH, "w")) { fputs("main\n", f); fclose(f); } RelaunchApp("back to the shell"); }
}
static void ChooseMission()
{
    if (FILE* f = fopen(SHELL_LAUNCH_PATH, "r"))
    {
        char buf[64] = {};
        while (fscanf(f, "%63s", buf) == 1)
        {
            if (strlen(buf) < 6) continue;
            if (!g_fromShell) { g_map.mission = buf; g_fromShell = true; }
            else g_playlistRest.push_back(buf);
        }
        fclose(f);
        sceIoRemove(SHELL_LAUNCH_PATH);
        checkpointf("M480 launched from the shell: %s, %u more in the playlist", g_map.mission.c_str(), (unsigned)g_playlistRest.size());
    }
    else if (FILE* f = fopen("ux0:data/swbf2/mission.txt", "r"))
    {
        char buf[64] = {};
        if (fscanf(f, "%63s", buf) == 1 && strlen(buf) >= 6) g_map.mission = buf;
        fclose(f);
    }
    for (char& c : g_map.mission) c = (char)tolower((unsigned char)c);
    g_map.code = g_map.mission.substr(0, 4);
    g_map.era = g_map.mission.size() > 4 ? g_map.mission[4] : 'c';
    const size_t us = g_map.mission.find('_');
    g_map.mode = (us != std::string::npos) ? g_map.mission.substr(us + 1) : std::string();
    g_map.worldLvl = std::string(GAME_DATA_ROOT) + g_map.code.substr(0, 3) + "/" + g_map.code + ".lvl";
    g_map.worldSubs = { g_map.code + "_" + (g_map.mode == "con" ? std::string("conquest") : g_map.mode) };
}
static void ResolveMapFromScript()
{
    for (const DataFileRequest& req : g_dataFileManifest)
    {
        const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
        const size_t slash = key.rfind('/');
        const std::string file = (slash == std::string::npos) ? key : key.substr(slash + 1);
        if (key.compare(0, 5, "side/") == 0 || key.compare(0, 6, "sound/") == 0 || file != g_map.code + ".lvl") continue;
        g_map.worldLvl = std::string(GAME_DATA_ROOT) + key;
        if (!req.subResources.empty()) g_map.worldSubs = req.subResources;
        g_map.fromScript = true;
    }
    for (const DataFileRequest& req : g_audioManifest)
    {
        const std::string key = NormalizeLvlKey(req.lvlFile.c_str());
        if (key.compare(0, 6, "sound/") != 0 || key == "sound/global.lvl" || req.subResources.empty()) continue;
        if (g_map.soundLvl.empty()) { g_map.soundLvl = std::string(GAME_DATA_ROOT) + key; g_map.soundStream = req.subResources[0]; }
    }
}

static bool IsSharedLvlKey(const std::string& key)
{
    return key == "ingame.lvl" || key.compare(0, 5, "side/") == 0;
}

static std::set<uint32_t> ScanSubLvlHashes(const char* path)
{
    std::set<uint32_t> out;
    FILE* f = fopen(path, "rb");
    if (f == nullptr) return out;
    uint32_t hdr[2];
    if (fread(hdr, 4, 2, f) == 2)
    {
        const long end = 8 + (long)hdr[1];
        long pos = 8;
        while (pos + 8 <= end && fseek(f, pos, SEEK_SET) == 0 && fread(hdr, 4, 2, f) == 2)
        {
            if (memcmp(&hdr[0], "lvl_", 4) == 0)
            {
                uint32_t h = 0;
                if (fread(&h, 4, 1, f) == 1) out.insert(h);
            }
            pos += 8 + (long)hdr[1];
            pos = (pos + 3) & ~3L;
        }
    }
    fclose(f);
    return out;
}

static void ReleaseLevel(Level* l)
{
    if (l == nullptr) return;
    for (SharedLevel& sl : g_sharedLevels) if (sl.lvl == l) { ++sl.released; return; }
    Level::Destroy(l);
}

static const int kCookVersion = 1;
static std::string CookedLevelPath(const char* original)
{
    static int s_cookOn = -1;
    if (s_cookOn < 0) { SceIoStat st; s_cookOn = sceIoGetstat("ux0:data/swbf2/cooked/off", &st) < 0 ? 1 : 0; }
    const std::string o = original;
    const char* kRoot = "GameData/data/_lvl_pc/";
    const size_t at = o.find(kRoot);
    if (!s_cookOn || at == std::string::npos) return o;
    const std::string cooked = "ux0:data/swbf2/cooked/_lvl_pc/" + o.substr(at + strlen(kRoot));
    SceIoStat so, sc;
    if (sceIoGetstat(o.c_str(), &so) < 0 || sceIoGetstat(cooked.c_str(), &sc) < 0) return o;
    FILE* f = fopen((cooked + ".cook").c_str(), "r");
    if (!f) return o;
    int ver = 0; long long srcSize = -1;
    const int got = fscanf(f, "cook %d srcsize %lld", &ver, &srcSize);
    fclose(f);
    if (got != 2 || ver != kCookVersion || srcSize != (long long)so.st_size)
    {
        checkpointf("M532 cook: %s is stale (stamp v%d size %lld, original %lld) - using the original", cooked.c_str(), ver, srcSize, (long long)so.st_size);
        return o;
    }
    checkpointf("M532 cook: %s -> cooked copy (%.1f MB instead of %.1f MB)", o.c_str(), sc.st_size / 1e6, so.st_size / 1e6);
    return cooked;
}

static Level* TimedLevelFromFile(const LibSWBF2::Types::String& path,
                                 const LibSWBF2::Types::List<LibSWBF2::Types::String>* subLvls = nullptr)
{
    const std::string key = NormalizeLvlKey(path.Buffer());
    const bool wantWhole = (subLvls == nullptr || subLvls->Size() == 0);
    bool cacheThis = false;
    LibSWBF2::Types::List<LibSWBF2::Types::String> unionSubs;
    if (IsSharedLvlKey(key))
    {
        for (SharedLevel& sl : g_sharedLevels)
        {
            if (sl.key != key) continue;
            std::string missing;
            if (!sl.whole)
            {
                if (wantWhole) missing = "<whole file>";
                else
                    for (size_t i = 0; i < subLvls->Size(); ++i)
                    {
                        const uint32_t h = LibSWBF2::FNV::Hash((*subLvls)[i]);
                        if (sl.loaded.count(h) || !sl.inFile.count(h)) continue;
                        if (!missing.empty()) missing += ",";
                        missing += (*subLvls)[i].Buffer();
                    }
            }
            if (missing.empty())
            {
                checkpointf("M385 %s: shared copy (%u name(s) requested)", key.c_str(),
                    subLvls ? (unsigned)subLvls->Size() : 0u);
                ++sl.served;
                return sl.lvl;
            }
            checkpointf("M385 extra open %s: not in the shared copy: %s", key.c_str(), missing.c_str());
            goto plainOpen;
        }
        cacheThis = true;
        if (!wantWhole)
        {
            std::set<std::string> names;
            for (size_t i = 0; i < subLvls->Size(); ++i) names.insert((*subLvls)[i].Buffer());
            for (const DataFileRequest& req : g_dataFileManifest)
                if (NormalizeLvlKey(req.lvlFile.c_str()) == key)
                {
                    if (req.subResources.empty()) { names.clear(); break; }
                    for (const std::string& n : req.subResources) names.insert(n);
                }
            for (const std::string& n : names) unionSubs.Add(n.c_str());
            subLvls = unionSubs.Size() > 0 ? &unionSubs : nullptr;
        }
    }
plainOpen:
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    Level* l = Level::FromFile(String(CookedLevelPath(path.Buffer()).c_str()), subLvls);
    const double totalMs = (double)(sceKernelGetProcessTimeWide() - t0) / 1000.0;
    checkpointf("M382 open +%.1fs %s subLvls=%u%s%s: read %.0fms explore %.0fms total %.0fms%s",
        (double)(sceKernelGetProcessTimeWide() - g_loadStartTime) / 1e6, path.Buffer(), subLvls ? (unsigned)subLvls->Size() : 0u,
        (subLvls && subLvls->Size() > 0) ? " first=" : "",
        (subLvls && subLvls->Size() > 0) ? (*subLvls)[0].Buffer() : "",
        Level::s_LastReadMs, Level::s_LastExploreMs, totalMs, l ? "" : " FAILED");
    if (l != nullptr && cacheThis)
    {
        SharedLevel sl;
        sl.key = key; sl.lvl = l; sl.served = 1;
        sl.whole = (subLvls == nullptr || subLvls->Size() == 0);
        if (!sl.whole)
            for (size_t i = 0; i < subLvls->Size(); ++i) sl.loaded.insert(LibSWBF2::FNV::Hash((*subLvls)[i]));
        sl.inFile = ScanSubLvlHashes(path.Buffer());
        checkpointf("M385 shared %s: %s, %u of %u sub-LVL(s) in file", key.c_str(),
            sl.whole ? "whole file" : "restricted", (unsigned)sl.loaded.size(), (unsigned)sl.inFile.size());
        g_sharedLevels.push_back(std::move(sl));
        logMallinfo("M385 after shared open");
    }
    return l;
}

static void ReleaseUnusedSharedLevels()
{
    for (size_t i = 0; i < g_sharedLevels.size(); )
    {
        SharedLevel& sl = g_sharedLevels[i];
        checkpointf("M386 shared %s: served %u, released %u -> %s", sl.key.c_str(),
            sl.served, sl.released, sl.released >= sl.served ? "freed" : "kept (still referenced)");
        if (sl.released >= sl.served)
        {
            Level::Destroy(sl.lvl);
            g_sharedLevels.erase(g_sharedLevels.begin() + (long)i);
            continue;
        }
        ++i;
    }
}

static SceUID g_logQueueMutex = -1;
static std::vector<std::string> g_logQueue;
static volatile uint32_t g_logFlushUs = 0, g_logFlushMaxUs = 0;
static volatile uint32_t g_logBytes = 0;
static int LogWriterThreadMain(SceSize, void*)
{
    std::vector<std::string> batch;
    FILE* f = nullptr;
    for (;;)
    {
        sceKernelDelayThread(500 * 1000);
        sceKernelLockMutex(g_logQueueMutex, 1, nullptr);
        batch.swap(g_logQueue);
        sceKernelUnlockMutex(g_logQueueMutex, 1);
        if (batch.empty()) continue;
        for (const std::string& m : batch) NetLogSend(m.c_str());
        const uint64_t t0 = sceKernelGetProcessTimeWide();
        if (f == nullptr) f = fopen(LOG_PATH, "a");
        if (f != nullptr)
        {
            for (const std::string& m : batch) { fprintf(f, "%s\n", m.c_str()); g_logBytes += (uint32_t)m.size() + 1; }
            if (fflush(f) != 0) { fclose(f); f = nullptr; }
        }
        const uint32_t us = (uint32_t)(sceKernelGetProcessTimeWide() - t0);
        g_logFlushUs = us; if (us > g_logFlushMaxUs) g_logFlushMaxUs = us;
        batch.clear();
    }
    return 0;
}
static void checkpointBatch(const std::vector<std::string>& messages)
{
#ifdef SWBF2_HEADLESS
    static FILE* s_hl = nullptr;
    if (s_hl == nullptr) s_hl = fopen(LOG_PATH, "a");
    if (s_hl != nullptr) { for (const std::string& m : messages) fprintf(s_hl, "%s\n", m.c_str()); fflush(s_hl); }
    return;
#endif
    if (g_logQueueMutex < 0)
    {
        g_logQueueMutex = sceKernelCreateMutex("log_queue_mutex", 0, 0, nullptr);
        const SceUID t = sceKernelCreateThread("log_writer", LogWriterThreadMain, 0x10000100 + 10, 0x4000, 0, 0, nullptr);
        if (g_logQueueMutex < 0 || t < 0) { g_logQueueMutex = -1; return; }
        sceKernelStartThread(t, 0, nullptr);
    }
    sceKernelLockMutex(g_logQueueMutex, 1, nullptr);
    if (g_logQueue.size() < 8192)
        g_logQueue.insert(g_logQueue.end(), messages.begin(), messages.end());
    sceKernelUnlockMutex(g_logQueueMutex, 1);
}

static uint64_t g_m532BuildUs = 0; static uint32_t g_m532BuildN = 0;
static uint64_t g_m532SkyBuildUs = 0; static uint32_t g_m532SkyBuildN = 0;
static uint64_t g_m532BmdUs[8] = {};
static void logLoadTiming(const char* label)
{
    uint64_t now = sceKernelGetProcessTimeWide();
    float elapsedSec = (float)(now - g_loadStartTime) / 1000000.0f;
    char msg[128];
    snprintf(msg, sizeof(msg), "LOAD TIMING: %s at +%.2fs since load start", label, elapsedSec);
    checkpoint(msg);
}

static uint32_t g_texMipDropApplied = 0;
static uint32_t g_texMipDropSkipped = 0;
static uint64_t g_gpuTexBytes = 0;
static uint64_t g_gpuVboBytes = 0;
struct ModelGpuCost { uint64_t texBytes = 0; uint64_t vboBytes = 0; };
static std::map<std::string, ModelGpuCost> g_modelGpuCost;
static std::string g_gpuCostCurrentModel;

static uint64_t RgbaTextureBytes(uint32_t w, uint32_t h)
{
    const uint64_t base = (uint64_t)w * (uint64_t)h * 4ull;
    return base + base / 3ull;
}

static void logVglMemory(const char* label)
{
    checkpointf("vglmem[%s]: VRAM %u/%u KB free, RAM %u/%u KB free, PHYCONT %u/%u KB free",
        label,
        (unsigned)(vglMemFree(VGL_MEM_VRAM) / 1024),    (unsigned)(vglMemTotal(VGL_MEM_VRAM) / 1024),
        (unsigned)(vglMemFree(VGL_MEM_RAM) / 1024),     (unsigned)(vglMemTotal(VGL_MEM_RAM) / 1024),
        (unsigned)(vglMemFree(VGL_MEM_PHYCONT) / 1024), (unsigned)(vglMemTotal(VGL_MEM_PHYCONT) / 1024));
}

static void logMemory(const char* label)
{
    SceKernelFreeMemorySizeInfo info;
    info.size = sizeof(info);
    int ret = sceKernelGetFreeMemorySize(&info);
    char buf[256];
    if (ret < 0)
    {
        snprintf(buf, sizeof(buf), "mem[%s]: sceKernelGetFreeMemorySize FAILED (0x%08x)\n", label, (unsigned)ret);
    }
    else
    {
        snprintf(buf, sizeof(buf), "mem[%s]: user=%d KB cdram=%d KB phycont=%d KB\n",
            label, info.size_user / 1024, info.size_cdram / 1024, info.size_phycont / 1024);
    }
    NetLogSend(buf);
    if (g_log != nullptr)
    {
        fputs(buf, g_log);
        fflush(g_log);
        return;
    }
    std::string line(buf);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    checkpoint(line.c_str());
}

void logMallinfo(const char* label)
{
    struct mallinfo mi = mallinfo();
    char buf[256];
    snprintf(buf, sizeof(buf), "heap[%s]: arena=%u KB used=%u KB free=%u KB (heap cap=%u KB)\n",
        label, (unsigned)(mi.arena / 1024), (unsigned)(mi.uordblks / 1024),
        (unsigned)(mi.fordblks / 1024), (unsigned)(_newlib_heap_size_user / 1024));
    NetLogSend(buf);
    if (g_log != nullptr)
    {
        fputs(buf, g_log);
        fflush(g_log);
        return;
    }
    std::string line(buf);
    while (!line.empty() && (line.back() == '\n' || line.back() == '\r')) line.pop_back();
    checkpoint(line.c_str());
}

static void SharkLogCallback(const char* msg, shark_log_level level, int line)
{
    const char* levelStr = (level == SHARK_LOG_ERROR) ? "ERROR" :
                            (level == SHARK_LOG_WARNING) ? "WARNING" : "INFO";
    char buf[512];
    snprintf(buf, sizeof(buf), "shark[%s line %d]: %s", levelStr, line, msg);
    NetLogSend(buf);
    FILE* f = fopen(LOG_PATH, "a");
    if (f == nullptr) return;
    fprintf(f, "%s\n", buf);
    fflush(f);
    fclose(f);
}

static void FailForever(const char* reason)
{
    logf("FAILED: %s\n", reason);
    if (g_log) { fflush(g_log); fclose(g_log); g_log = nullptr; }
    sceKernelExitProcess(1);
    for (;;) sceKernelDelayThread(1000000);
}

static bool FileExists(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (f == nullptr) return false;
    fclose(f);
    return true;
}

static int HandoffTokenGen()
{
    FILE* f = fopen(SHELL_HANDOFF_TOKEN_PATH, "r");
    if (f == nullptr) return -1;
    char key[16] = {}; int gen = -1;
    if (fscanf(f, "%15s %d", key, &gen) != 2 || strcmp(key, "gen") != 0) gen = -1;
    fclose(f);
    return gen;
}
static void DiscardHandoffs()
{
    sceIoRemove(SHELL_LAUNCH_PATH);
    sceIoRemove(SHELL_RESTART_PATH);
    sceIoRemove(GC_BATTLE_PATH);
    sceIoRemove(GC_RETURN_PATH);
    sceIoRemove(SHELL_RETURN_PATH);
    sceIoRemove(SHELL_HANDOFF_TOKEN_PATH);
}
static bool BootHandoffGate()
{
    static int old = -1;
    if (old < 0)
    {
        old = 0; char b[512] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "stalehandoffold")) old = 1; }
    }
    int prev = 0;
    if (FILE* f = fopen(BOOT_GEN_PATH, "r")) { if (fscanf(f, "%d", &prev) != 1) prev = 0; fclose(f); }
    if (prev < 0 || prev > 1000000000) prev = 0;
    g_bootGen = prev + 1;
    if (FILE* f = fopen(BOOT_GEN_PATH, "w")) { fprintf(f, "%d\n", g_bootGen); fclose(f); }
    else checkpointf("STALEHANDOFF boot gen %d: cannot write %s - hand-offs cannot be checked", g_bootGen, BOOT_GEN_PATH);
    const bool launchFile = FileExists(SHELL_LAUNCH_PATH);
    const bool restartFile = FileExists(SHELL_RESTART_PATH);
    const bool gcBattle = FileExists(GC_BATTLE_PATH);
    const bool gcReturn = FileExists(GC_RETURN_PATH);
    const bool shellReturn = FileExists(SHELL_RETURN_PATH);
    const bool any = launchFile || restartFile || gcBattle || gcReturn || shellReturn;
    const int tokenGen = HandoffTokenGen();
    const bool haveToken = FileExists(SHELL_HANDOFF_TOKEN_PATH);
    const char* what = launchFile || restartFile ? "launch/restart" : (gcBattle ? "gc_battle" : (gcReturn ? "gc_return" : (shellReturn ? "shell_return" : "none")));
    if (old) { if (any || haveToken) checkpointf("STALEHANDOFF stalehandoffold: the old rule trusts the card (launch %d restart %d gc_battle %d gc_return %d token gen %d)", (int)launchFile, (int)restartFile, (int)gcBattle, (int)gcReturn, tokenGen); return true; }
    if (!any && !haveToken) { checkpointf("STALEHANDOFF boot gen %d: no hand-off pending", g_bootGen); return true; }
    if (haveToken && tokenGen == g_bootGen - 1)
    {
        sceIoRemove(SHELL_HANDOFF_TOKEN_PATH);
        checkpointf("STALEHANDOFF boot gen %d: hand-off accepted (%s; token gen %d, the process before this one)", g_bootGen, what, tokenGen);
        return true;
    }
    checkpointf("STALEHANDOFF boot gen %d: STALE hand-off removed (%s; token %s gen %d, expected gen %d) - the shell/menus",
                g_bootGen, what, haveToken ? "present" : "missing", tokenGen, g_bootGen - 1);
    DiscardHandoffs();
    return false;
}

static GLuint LoadTGATexture(const char* path)
{
    FILE* f = fopen(path, "rb");
    if (f == nullptr)
    {
        checkpointf("LoadTGATexture: \"%s\" - real fopen() failed, texture unavailable", path);
        return 0;
    }
    uint8_t hdr[18];
    if (fread(hdr, 1, sizeof(hdr), f) != sizeof(hdr))
    {
        checkpointf("LoadTGATexture: \"%s\" - real fread() of the 18-byte TGA header failed", path);
        fclose(f);
        return 0;
    }
    const uint8_t imageType = hdr[2];
    const uint16_t w = (uint16_t)(hdr[12] | (hdr[13] << 8));
    const uint16_t h = (uint16_t)(hdr[14] | (hdr[15] << 8));
    const uint8_t bpp = hdr[16];
    const bool topDown = (hdr[17] & 0x20) != 0;
    if (imageType != 2 || (bpp != 32 && bpp != 24) || w == 0 || h == 0)
    {
        checkpointf("LoadTGATexture: \"%s\" - unsupported real TGA (type=%u bpp=%u %ux%u), skipping - only uncompressed 24/32bpp is handled",
            path, (unsigned)imageType, (unsigned)bpp, (unsigned)w, (unsigned)h);
        fclose(f);
        return 0;
    }
    if (hdr[0] != 0) fseek(f, hdr[0], SEEK_CUR);

    const int bytesPerPx = bpp / 8;
    std::vector<uint8_t> raw((size_t)w * h * bytesPerPx);
    if (fread(raw.data(), 1, raw.size(), f) != raw.size())
    {
        checkpointf("LoadTGATexture: \"%s\" - real fread() of pixel data failed", path);
        fclose(f);
        return 0;
    }
    fclose(f);

    std::vector<uint8_t> rgba((size_t)w * h * 4);
    for (uint32_t srcRow = 0; srcRow < h; ++srcRow)
    {
        uint32_t dstRow = topDown ? srcRow : (h - 1 - srcRow);
        for (uint32_t x = 0; x < w; ++x)
        {
            const uint8_t* src = &raw[((size_t)srcRow * w + x) * bytesPerPx];
            uint8_t* dst = &rgba[((size_t)dstRow * w + x) * 4];
            dst[0] = src[2];
            dst[1] = src[1];
            dst[2] = src[0];
            dst[3] = (bytesPerPx == 4) ? src[3] : 255;
        }
    }

    GLuint texId = 0;
    glGenTextures(1, &texId);
    glBindTexture(GL_TEXTURE_2D, texId);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
    glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, w, h, 0, GL_RGBA, GL_UNSIGNED_BYTE, rgba.data());
    glGenerateMipmap(GL_TEXTURE_2D);
    checkpointf("LoadTGATexture: \"%s\" - real %ux%u TGA loaded OK (GL texture %u)", path, (unsigned)w, (unsigned)h, (unsigned)texId);
    return texId;
}

static bool SliceTriangleAtY(const float vx[3], const float vy[3], const float vz[3],
                             float yq, float& outAX, float& outAZ,
                             float& outBX, float& outBZ)
{
    float px[2], pz[2];
    int n = 0;
    for (int e = 0; e < 3 && n < 2; ++e)
    {
        const int j = (e + 1) % 3;
        const float y0 = vy[e], y1 = vy[j];
        if ((y0 - yq) * (y1 - yq) > 0.0f) continue;
        const float d = y1 - y0;
        if (fabsf(d) < 0.000001f) continue;
        const float t = (yq - y0) / d;
        px[n] = vx[e] + t * (vx[j] - vx[e]);
        pz[n] = vz[e] + t * (vz[j] - vz[e]);
        ++n;
    }
    if (n < 2) return false;
    outAX = px[0]; outAZ = pz[0]; outBX = px[1]; outBZ = pz[1];
    return true;
}

static const float AI_WALKABLE_NY_MIN = 0.6428f;
static const float AI_STEP_UP_REACH = 0.8f;

int64_t PackGridCell(int32_t cx, int32_t cz)
{
    return ((int64_t)cx << 32) | (uint32_t)cz;
}

static const float TERRAIN_GRID_CELL = 8.0f;

static const float kTerrainAnswerBoxSlack = 0.05f;

bool IsCapturingTeam(int team)
{
    return team == 1 || team == 2;
}

Vector4 ModelQuatFromFacingYaw(float facingYaw);

static void ComputeSmoothTerrainNormals(const Vector3* verts, uint32_t vCount,
    const uint32_t* indices, uint32_t iCount, std::vector<Vector3>& outNormals)
{
    outNormals.assign(vCount, Vector3(0.0f, 0.0f, 0.0f));
    if (verts == nullptr || indices == nullptr || vCount == 0 || iCount < 3) return;

    for (uint32_t i = 0; i + 2 < iCount; i += 3)
    {
        uint32_t i0 = indices[i], i1 = indices[i + 1], i2 = indices[i + 2];
        if (i0 >= vCount || i1 >= vCount || i2 >= vCount) continue;
        const Vector3& p0 = verts[i0];
        const Vector3& p1 = verts[i1];
        const Vector3& p2 = verts[i2];
        Vector3 e1(p1.m_X - p0.m_X, p1.m_Y - p0.m_Y, p1.m_Z - p0.m_Z);
        Vector3 e2(p2.m_X - p0.m_X, p2.m_Y - p0.m_Y, p2.m_Z - p0.m_Z);
        Vector3 fn(
            e1.m_Y * e2.m_Z - e1.m_Z * e2.m_Y,
            e1.m_Z * e2.m_X - e1.m_X * e2.m_Z,
            e1.m_X * e2.m_Y - e1.m_Y * e2.m_X);
        outNormals[i0].m_X += fn.m_X; outNormals[i0].m_Y += fn.m_Y; outNormals[i0].m_Z += fn.m_Z;
        outNormals[i1].m_X += fn.m_X; outNormals[i1].m_Y += fn.m_Y; outNormals[i1].m_Z += fn.m_Z;
        outNormals[i2].m_X += fn.m_X; outNormals[i2].m_Y += fn.m_Y; outNormals[i2].m_Z += fn.m_Z;
    }

    struct PosKey
    {
        int64_t x, y, z;
        bool operator==(const PosKey& o) const { return x == o.x && y == o.y && z == o.z; }
    };
    struct PosKeyHash
    {
        size_t operator()(const PosKey& k) const
        {
            return std::hash<int64_t>()(k.x) ^ (std::hash<int64_t>()(k.y) * 0x9E3779B97F4A7C15ULL) ^ (std::hash<int64_t>()(k.z) * 0xC2B2AE3D27D4EB4FULL);
        }
    };
    std::unordered_map<PosKey, std::vector<uint32_t>, PosKeyHash> byPos;
    byPos.reserve(vCount);
    const float QUANT = 64.0f;
    for (uint32_t i = 0; i < vCount; ++i)
    {
        PosKey k{ (int64_t)llroundf(verts[i].m_X * QUANT), (int64_t)llroundf(verts[i].m_Y * QUANT), (int64_t)llroundf(verts[i].m_Z * QUANT) };
        byPos[k].push_back(i);
    }
    for (auto& kv : byPos)
    {
        std::vector<uint32_t>& idxs = kv.second;
        if (idxs.size() < 2) continue;
        Vector3 sum(0.0f, 0.0f, 0.0f);
        for (uint32_t idx : idxs)
        {
            sum.m_X += outNormals[idx].m_X;
            sum.m_Y += outNormals[idx].m_Y;
            sum.m_Z += outNormals[idx].m_Z;
        }
        for (uint32_t idx : idxs) outNormals[idx] = sum;
    }

    for (uint32_t i = 0; i < vCount; ++i)
    {
        Vector3& n = outNormals[i];
        float len = sqrtf(n.m_X * n.m_X + n.m_Y * n.m_Y + n.m_Z * n.m_Z);
        if (len > 0.00001f)
        {
            n.m_X /= len; n.m_Y /= len; n.m_Z /= len;
        }
        else
        {
            n.m_X = 0.0f; n.m_Y = 1.0f; n.m_Z = 0.0f;
        }
    }
}

static void NormalizeInPlace(Vector3& v)
{
    float len = sqrtf(v.m_X * v.m_X + v.m_Y * v.m_Y + v.m_Z * v.m_Z);
    if (len > 0.00001f) { v.m_X /= len; v.m_Y /= len; v.m_Z /= len; }
    else { v = Vector3(0.0f, 1.0f, 0.0f); }
}

bool GetTerrainHeightAt(const TerrainData& td, float x, float z, float& outY, Vector3& outNormal, uint32_t& hintTriangle)
{
    outNormal = Vector3(0.0f, 1.0f, 0.0f);
    if (!td.valid || td.verts == nullptr || td.indices == nullptr) return false;
    const bool haveNormals = (td.normals != nullptr && td.nCount == td.vCount);

    if (hintTriangle + 2 < td.iCount)
    {
        const Vector3& ha = td.verts[td.indices[hintTriangle]];
        const Vector3& hb = td.verts[td.indices[hintTriangle + 1]];
        const Vector3& hc = td.verts[td.indices[hintTriangle + 2]];
        const float hv0x = hc.m_X - ha.m_X, hv0z = hc.m_Z - ha.m_Z;
        const float hv1x = hb.m_X - ha.m_X, hv1z = hb.m_Z - ha.m_Z;
        const float hv2x = x - ha.m_X, hv2z = z - ha.m_Z;
        const float hdot00 = hv0x * hv0x + hv0z * hv0z;
        const float hdot01 = hv0x * hv1x + hv0z * hv1z;
        const float hdot02 = hv0x * hv2x + hv0z * hv2z;
        const float hdot11 = hv1x * hv1x + hv1z * hv1z;
        const float hdot12 = hv1x * hv2x + hv1z * hv2z;
        const float hdenom = hdot00 * hdot11 - hdot01 * hdot01;
        if (fabsf(hdenom) >= 0.00001f)
        {
            const float hinvDenom = 1.0f / hdenom;
            const float hu = (hdot11 * hdot02 - hdot01 * hdot12) * hinvDenom;
            const float hv = (hdot00 * hdot12 - hdot01 * hdot02) * hinvDenom;
            if (hu >= -0.001f && hv >= -0.001f && (hu + hv) <= 1.001f &&
                x >= fminf(ha.m_X, fminf(hb.m_X, hc.m_X)) - kTerrainAnswerBoxSlack &&
                x <= fmaxf(ha.m_X, fmaxf(hb.m_X, hc.m_X)) + kTerrainAnswerBoxSlack &&
                z >= fminf(ha.m_Z, fminf(hb.m_Z, hc.m_Z)) - kTerrainAnswerBoxSlack &&
                z <= fmaxf(ha.m_Z, fmaxf(hb.m_Z, hc.m_Z)) + kTerrainAnswerBoxSlack)
            {
                outY = ha.m_Y + hu * (hc.m_Y - ha.m_Y) + hv * (hb.m_Y - ha.m_Y);
                if (haveNormals)
                {
                    const Vector3& na = td.normals[td.indices[hintTriangle]];
                    const Vector3& nb = td.normals[td.indices[hintTriangle + 1]];
                    const Vector3& nc = td.normals[td.indices[hintTriangle + 2]];
                    outNormal = Vector3(
                        na.m_X + hu * (nc.m_X - na.m_X) + hv * (nb.m_X - na.m_X),
                        na.m_Y + hu * (nc.m_Y - na.m_Y) + hv * (nb.m_Y - na.m_Y),
                        na.m_Z + hu * (nc.m_Z - na.m_Z) + hv * (nb.m_Z - na.m_Z));
                    NormalizeInPlace(outNormal);
                }
                return true;
            }
        }
    }

    if (td.triGridW > 0)
    {
        const int32_t cx = (int32_t)floorf(x / TERRAIN_GRID_CELL) - td.triGridX0;
        const int32_t cz = (int32_t)floorf(z / TERRAIN_GRID_CELL) - td.triGridZ0;
        if (cx >= 0 && cz >= 0 && cx < td.triGridW && cz < td.triGridH)
        {
            const size_t k = (size_t)cz * (size_t)td.triGridW + (size_t)cx;
            for (uint32_t ti = td.triGridStart[k]; ti < td.triGridStart[k + 1]; ++ti)
            {
                const uint32_t i = td.triGridTris[ti];
                const Vector3& a = td.verts[td.indices[i]];
                const Vector3& b = td.verts[td.indices[i + 1]];
                const Vector3& c = td.verts[td.indices[i + 2]];
                const float v0x = c.m_X - a.m_X, v0z = c.m_Z - a.m_Z;
                const float v1x = b.m_X - a.m_X, v1z = b.m_Z - a.m_Z;
                const float v2x = x - a.m_X, v2z = z - a.m_Z;
                const float dot00 = v0x * v0x + v0z * v0z;
                const float dot01 = v0x * v1x + v0z * v1z;
                const float dot02 = v0x * v2x + v0z * v2z;
                const float dot11 = v1x * v1x + v1z * v1z;
                const float dot12 = v1x * v2x + v1z * v2z;
                const float denom = dot00 * dot11 - dot01 * dot01;
                if (fabsf(denom) < 0.00001f) continue;
                const float invDenom = 1.0f / denom;
                const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
                const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
                if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;
                if (x < fminf(a.m_X, fminf(b.m_X, c.m_X)) - kTerrainAnswerBoxSlack ||
                    x > fmaxf(a.m_X, fmaxf(b.m_X, c.m_X)) + kTerrainAnswerBoxSlack ||
                    z < fminf(a.m_Z, fminf(b.m_Z, c.m_Z)) - kTerrainAnswerBoxSlack ||
                    z > fmaxf(a.m_Z, fmaxf(b.m_Z, c.m_Z)) + kTerrainAnswerBoxSlack) continue;

                outY = a.m_Y + u * (c.m_Y - a.m_Y) + v * (b.m_Y - a.m_Y);
                if (haveNormals)
                {
                    const Vector3& na = td.normals[td.indices[i]];
                    const Vector3& nb = td.normals[td.indices[i + 1]];
                    const Vector3& nc = td.normals[td.indices[i + 2]];
                    outNormal = Vector3(
                        na.m_X + u * (nc.m_X - na.m_X) + v * (nb.m_X - na.m_X),
                        na.m_Y + u * (nc.m_Y - na.m_Y) + v * (nb.m_Y - na.m_Y),
                        na.m_Z + u * (nc.m_Z - na.m_Z) + v * (nb.m_Z - na.m_Z));
                    NormalizeInPlace(outNormal);
                }
                hintTriangle = i;
                return true;
            }
        }
        return false;
    }

    for (uint32_t i = 0; i + 2 < td.iCount; i += 3)
    {
        const Vector3& a = td.verts[td.indices[i]];
        const Vector3& b = td.verts[td.indices[i + 1]];
        const Vector3& c = td.verts[td.indices[i + 2]];

        const float d00 = (c.m_X - a.m_X) * (c.m_X - a.m_X) + (c.m_Z - a.m_Z) * (c.m_Z - a.m_Z);
        const float v0x = c.m_X - a.m_X, v0z = c.m_Z - a.m_Z;
        const float v1x = b.m_X - a.m_X, v1z = b.m_Z - a.m_Z;
        const float v2x = x - a.m_X, v2z = z - a.m_Z;
        const float dot00 = v0x * v0x + v0z * v0z;
        const float dot01 = v0x * v1x + v0z * v1z;
        const float dot02 = v0x * v2x + v0z * v2z;
        const float dot11 = v1x * v1x + v1z * v1z;
        const float dot12 = v1x * v2x + v1z * v2z;
        (void)d00;
        const float denom = dot00 * dot11 - dot01 * dot01;
        if (fabsf(denom) < 0.00001f) continue;
        const float invDenom = 1.0f / denom;
        const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
        const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
        if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;
        if (x < fminf(a.m_X, fminf(b.m_X, c.m_X)) - kTerrainAnswerBoxSlack ||
            x > fmaxf(a.m_X, fmaxf(b.m_X, c.m_X)) + kTerrainAnswerBoxSlack ||
            z < fminf(a.m_Z, fminf(b.m_Z, c.m_Z)) - kTerrainAnswerBoxSlack ||
            z > fmaxf(a.m_Z, fmaxf(b.m_Z, c.m_Z)) + kTerrainAnswerBoxSlack) continue;

        outY = a.m_Y + u * (c.m_Y - a.m_Y) + v * (b.m_Y - a.m_Y);
        if (haveNormals)
        {
            const Vector3& na = td.normals[td.indices[i]];
            const Vector3& nb = td.normals[td.indices[i + 1]];
            const Vector3& nc = td.normals[td.indices[i + 2]];
            outNormal = Vector3(
                na.m_X + u * (nc.m_X - na.m_X) + v * (nb.m_X - na.m_X),
                na.m_Y + u * (nc.m_Y - na.m_Y) + v * (nb.m_Y - na.m_Y),
                na.m_Z + u * (nc.m_Z - na.m_Z) + v * (nb.m_Z - na.m_Z));
            NormalizeInPlace(outNormal);
        }
        hintTriangle = i;
        return true;
    }
    return false;
}

Vector3 QuatRotateVector(const Vector4& q, const Vector3& v)
{
    float x = q.m_X, y = q.m_Y, z = q.m_Z, w = q.m_W;
    float uvx = y * v.m_Z - z * v.m_Y;
    float uvy = z * v.m_X - x * v.m_Z;
    float uvz = x * v.m_Y - y * v.m_X;
    float uuvx = y * uvz - z * uvy;
    float uuvy = z * uvx - x * uvz;
    float uuvz = x * uvy - y * uvx;
    return Vector3(
        v.m_X + 2.0f * (w * uvx + uuvx),
        v.m_Y + 2.0f * (w * uvy + uuvy),
        v.m_Z + 2.0f * (w * uvz + uuvz));
}

static char g_floorSupportName[64] = "none";
static uint32_t g_floorQueries = 0, g_floorTriVisits = 0;
static std::vector<uint32_t> g_floorModelVisits;
static const ModelData* g_floorModelBase = nullptr;

static bool FloorNormalOldRule()
{
    static int s = -1;
    if (s < 0)
    {
        s = 0; char tb[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(tb, 1, sizeof(tb) - 1, f); tb[n] = 0; fclose(f); if (strstr(tb, "floornyold")) s = 1; }
    }
    return s == 1;
}

static bool GetModelFloorHeightAt(const ModelData& md, const PlacedInstance& pi,
    float worldX, float currentWorldY, float worldZ, float& outY,
    float acceptMaxWorldY, float acceptMinWorldY,
    float steepRejectAboveWorldY = 1e30f)
{
    if (md.floorTris.empty() || md.floorGrid.empty()) return false;

    Vector4 invRot(-pi.rotation.m_X, -pi.rotation.m_Y, -pi.rotation.m_Z, pi.rotation.m_W);
    Vector3 localPos = QuatRotateVector(invRot,
        Vector3(worldX - pi.position.m_X, currentWorldY - pi.position.m_Y, worldZ - pi.position.m_Z));

    const int32_t cx = (int32_t)floorf(localPos.m_X / SEGMENT_GRID_CELL);
    const int32_t cz = (int32_t)floorf(localPos.m_Z / SEGMENT_GRID_CELL);
    auto cellIt = md.floorGrid.find(PackGridCell(cx, cz));
    ++g_floorQueries;
    if (cellIt == md.floorGrid.end()) return false;
    g_floorTriVisits += (uint32_t)cellIt->second.size();
    if (g_floorModelBase && &md >= g_floorModelBase && (size_t)(&md - g_floorModelBase) < g_floorModelVisits.size())
        g_floorModelVisits[(size_t)(&md - g_floorModelBase)] += (uint32_t)cellIt->second.size();

    bool found = false;
    float bestLocalY = 0.0f;
    for (uint32_t ti : cellIt->second)
    {
        const CollisionFloorTri& tri = md.floorTris[ti];
        const float v0x = tri.localC.m_X - tri.localA.m_X, v0z = tri.localC.m_Z - tri.localA.m_Z;
        const float v1x = tri.localB.m_X - tri.localA.m_X, v1z = tri.localB.m_Z - tri.localA.m_Z;
        const float v2x = localPos.m_X - tri.localA.m_X, v2z = localPos.m_Z - tri.localA.m_Z;
        const float dot00 = v0x * v0x + v0z * v0z;
        const float dot01 = v0x * v1x + v0z * v1z;
        const float dot02 = v0x * v2x + v0z * v2z;
        const float dot11 = v1x * v1x + v1z * v1z;
        const float dot12 = v1x * v2x + v1z * v2z;
        const float denom = dot00 * dot11 - dot01 * dot01;
        if (fabsf(denom) < 0.00001f) continue;
        const float invDenom = 1.0f / denom;
        const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
        const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
        if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;

        const float localY = tri.localA.m_Y + u * (tri.localC.m_Y - tri.localA.m_Y) + v * (tri.localB.m_Y - tri.localA.m_Y);

        const float worldYHere = pi.position.m_Y + localY;
        if (worldYHere > acceptMaxWorldY || worldYHere < acceptMinWorldY) continue;
        {
            const float ys[3] = { tri.localA.m_Y, tri.localB.m_Y, tri.localC.m_Y };
            const float ySpan = fmaxf(ys[0], fmaxf(ys[1], ys[2])) - fminf(ys[0], fminf(ys[1], ys[2]));
            if (ySpan > 0.25f)
            {
                const float e1x = tri.localB.m_X - tri.localA.m_X, e1y = tri.localB.m_Y - tri.localA.m_Y, e1z = tri.localB.m_Z - tri.localA.m_Z;
                const float e2x = tri.localC.m_X - tri.localA.m_X, e2y = tri.localC.m_Y - tri.localA.m_Y, e2z = tri.localC.m_Z - tri.localA.m_Z;
                const float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
                const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
                if (nl > 1e-6f && !FloorNormalOldRule() && ny / nl <= 0.0f) continue;
            }
        }
        if (worldYHere > steepRejectAboveWorldY)
        {
            const float e1x = tri.localB.m_X - tri.localA.m_X, e1y = tri.localB.m_Y - tri.localA.m_Y, e1z = tri.localB.m_Z - tri.localA.m_Z;
            const float e2x = tri.localC.m_X - tri.localA.m_X, e2y = tri.localC.m_Y - tri.localA.m_Y, e2z = tri.localC.m_Z - tri.localA.m_Z;
            const float nx = e1y * e2z - e1z * e2y, ny = e1z * e2x - e1x * e2z, nz = e1x * e2y - e1y * e2x;
            const float nl = sqrtf(nx * nx + ny * ny + nz * nz);
            if (nl > 1e-6f && fabsf(ny) / nl < AI_WALKABLE_NY_MIN) continue;
        }
        if (!found || localY > bestLocalY) { bestLocalY = localY; found = true; }
    }
    if (!found) return false;
    outY = pi.position.m_Y + bestLocalY;
    return true;
}

static float g_groundStepReachOverride = -1000.0f;
static bool g_hullBounceOld = false;
static float g_lastRefusedY = 0.0f;
static size_t g_lastRefusedPlaced = SIZE_MAX;

bool GetCombinedGroundHeightAt(const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
    const std::vector<PlacedInstance>& placed, float x, float currentY, float z,
    uint32_t& terrainHint, float& outY, Vector3& outNormal, size_t selfIndex,
    bool recordDiag,
    bool aiWalker,
    bool* outRefusedStep)
{
    size_t refusedPlaced = SIZE_MAX;
    float refusedY = -1e30f;
    float terrainY = 0.0f;
    Vector3 terrainN(0.0f, 1.0f, 0.0f);
    const bool terrainFound = GetTerrainHeightAt(terrainData, x, z, terrainY, terrainN, terrainHint);
    bool have = false;

    const float FLOOR_STEP_TOLERANCE = 1.78f;
    const float FLOOR_FALL_TOLERANCE = 8.0f;
    for (size_t fpi = 0; fpi < placed.size(); ++fpi)
    {
        if (fpi == selfIndex) continue;
        const PlacedInstance& fp = placed[fpi];
        if (fp.modelIndex >= uniqueModels.size()) continue;
        const ModelData& fmd = uniqueModels[fp.modelIndex];
        if (fmd.floorTris.empty()) continue;

        Vector3 rc = QuatRotateVector(fp.rotation, fmd.boundCenter);
        float bx = fp.position.m_X + rc.m_X, bz = fp.position.m_Z + rc.m_Z;
        float dx = bx - x, dz = bz - z;
        float reach = fmd.boundRadius + 2.0f;
        if (dx * dx + dz * dz > reach * reach) continue;

        float floorY;
        const float modelStepReach = (g_groundStepReachOverride > -100.0f) ? g_groundStepReachOverride
                                     : aiWalker ? AI_STEP_UP_REACH : FLOOR_STEP_TOLERANCE;
        const bool aiFloorFound = GetModelFloorHeightAt(fmd, fp, x, currentY, z, floorY,
                currentY + modelStepReach, currentY - FLOOR_FALL_TOLERANCE,
                aiWalker ? currentY + 0.05f : 1e30f);
        if (aiWalker && outRefusedStep)
        {
            float legacyY;
            if (GetModelFloorHeightAt(fmd, fp, x, currentY, z, legacyY,
                    currentY + FLOOR_STEP_TOLERANCE, currentY - FLOOR_FALL_TOLERANCE)
                && (!aiFloorFound || legacyY > floorY + 0.05f)
                && legacyY > refusedY)
            {
                refusedY = legacyY;
                refusedPlaced = fpi;
            }
        }
        if (!aiFloorFound) continue;
        if (floorY > currentY + modelStepReach) continue;
        if (floorY < currentY - FLOOR_FALL_TOLERANCE) continue;
        if (!have || floorY > outY)
        {
            outY = floorY;
            outNormal = Vector3(0.0f, 1.0f, 0.0f);
            have = true;
            if (recordDiag) snprintf(g_floorSupportName, sizeof(g_floorSupportName), "%s", fmd.debugName.c_str());
        }
    }

    if (terrainFound && terrainY <= currentY + FLOOR_STEP_TOLERANCE)
    {
        if (!have || terrainY > outY)
        {
            outY = terrainY;
            outNormal = terrainN;
            have = true;
            if (recordDiag) snprintf(g_floorSupportName, sizeof(g_floorSupportName), "terrain");
        }
    }
    if (!have && recordDiag) snprintf(g_floorSupportName, sizeof(g_floorSupportName), "NONE");
    if (outRefusedStep)
    {
        *outRefusedStep = (refusedY > -1e29f) && (!have || refusedY > outY + 0.05f);
        if (*outRefusedStep) { g_lastRefusedY = refusedY; g_lastRefusedPlaced = refusedPlaced; }
    }

    const float LOST_BELOW_WORLD = 100.0f;
    if (!have && terrainFound && currentY < terrainY - LOST_BELOW_WORLD)
    {
        outY = terrainY;
        outNormal = terrainN;
        have = true;
    }
    return have;
}

static bool GetGroundUnderFootprint(const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
    const std::vector<PlacedInstance>& placed, float x, float currentY, float z,
    uint32_t& terrainHint, float& outY, Vector3& outNormal, size_t selfIndex,
    bool recordDiag, bool aiWalker, bool* outRefusedStep)
{
    bool found = GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, x, currentY, z, terrainHint,
                                           outY, outNormal, selfIndex, recordDiag, aiWalker, outRefusedStep);
    if (outRefusedStep && *outRefusedStep) return found;
    const float FOOT_DROP = 0.25f;
    if (found && outY >= currentY - FOOT_DROP) return true;
    const float FOOT_R = 0.3f;
    const float offs[4][2] = { { FOOT_R, 0.0f }, { -FOOT_R, 0.0f }, { 0.0f, FOOT_R }, { 0.0f, -FOOT_R } };
    for (int k = 0; k < 4; ++k)
    {
        float oy = 0.0f; Vector3 on; uint32_t hint = terrainHint;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, x + offs[k][0], currentY, z + offs[k][1], hint,
                                      oy, on, selfIndex, false, aiWalker, nullptr)
            && (!found || oy > outY))
        {
            outY = oy; outNormal = on; found = true;
        }
    }
    return found;
}

static bool GetCeilingHeightAt(const std::vector<ModelData>& uniqueModels,
    const std::vector<PlacedInstance>& placed, float x, float z,
    float fromHeadY, float toHeadY, float& outY, size_t selfIndex = SIZE_MAX)
{
    if (toHeadY <= fromHeadY) return false;
    bool found = false;
    for (size_t fpi = 0; fpi < placed.size(); ++fpi)
    {
        if (fpi == selfIndex) continue;
        const PlacedInstance& fp = placed[fpi];
        if (fp.modelIndex >= uniqueModels.size()) continue;
        const ModelData& fmd = uniqueModels[fp.modelIndex];
        if (fmd.floorTris.empty() || fmd.floorGrid.empty()) continue;

        Vector3 rc = QuatRotateVector(fp.rotation, fmd.boundCenter);
        float bx = fp.position.m_X + rc.m_X, bz = fp.position.m_Z + rc.m_Z;
        float dx = bx - x, dz = bz - z;
        float reach = fmd.boundRadius + 2.0f;
        if (dx * dx + dz * dz > reach * reach) continue;

        Vector4 invRot(-fp.rotation.m_X, -fp.rotation.m_Y, -fp.rotation.m_Z, fp.rotation.m_W);
        Vector3 localPos = QuatRotateVector(invRot,
            Vector3(x - fp.position.m_X, toHeadY - fp.position.m_Y, z - fp.position.m_Z));
        const int32_t cx = (int32_t)floorf(localPos.m_X / SEGMENT_GRID_CELL);
        const int32_t cz = (int32_t)floorf(localPos.m_Z / SEGMENT_GRID_CELL);
        auto cellIt = fmd.floorGrid.find(PackGridCell(cx, cz));
        if (cellIt == fmd.floorGrid.end()) continue;

        for (uint32_t ti : cellIt->second)
        {
            const CollisionFloorTri& tri = fmd.floorTris[ti];
            const float v0x = tri.localC.m_X - tri.localA.m_X, v0z = tri.localC.m_Z - tri.localA.m_Z;
            const float v1x = tri.localB.m_X - tri.localA.m_X, v1z = tri.localB.m_Z - tri.localA.m_Z;
            const float v2x = localPos.m_X - tri.localA.m_X, v2z = localPos.m_Z - tri.localA.m_Z;
            const float dot00 = v0x * v0x + v0z * v0z;
            const float dot01 = v0x * v1x + v0z * v1z;
            const float dot02 = v0x * v2x + v0z * v2z;
            const float dot11 = v1x * v1x + v1z * v1z;
            const float dot12 = v1x * v2x + v1z * v2z;
            const float denom = dot00 * dot11 - dot01 * dot01;
            if (fabsf(denom) < 0.00001f) continue;
            const float invDenom = 1.0f / denom;
            const float u = (dot11 * dot02 - dot01 * dot12) * invDenom;
            const float v = (dot00 * dot12 - dot01 * dot02) * invDenom;
            if (u < -0.001f || v < -0.001f || (u + v) > 1.001f) continue;

            const float localY = tri.localA.m_Y + u * (tri.localC.m_Y - tri.localA.m_Y) + v * (tri.localB.m_Y - tri.localA.m_Y);
            const float worldYHere = fp.position.m_Y + localY;
            if (worldYHere <= fromHeadY || worldYHere > toHeadY) continue;
            if (!found || worldYHere < outY) { outY = worldYHere; found = true; }
        }
    }
    return found;
}

static uint8_t g_axisCentreLX = 128, g_axisCentreLY = 128;
static uint8_t g_axisCentreRX = 128, g_axisCentreRY = 128;
static bool    g_axisCalibrated = false;

static float ReadAxisFrom(uint8_t raw, uint8_t centre)
{
    if (centre < 96 || centre > 160) centre = 128;
    const float span = 128.0f;
    float v = ((float)raw - (float)centre) / span;
    if (v > 1.0f) v = 1.0f;
    if (v < -1.0f) v = -1.0f;
    const float deadzone = 0.15f;
    if (fabsf(v) < deadzone) return 0.0f;
    float sign = (v > 0.0f) ? 1.0f : -1.0f;
    return sign * ((fabsf(v) - deadzone) / (1.0f - deadzone));
}

static float ReadAxis(uint8_t raw) { return ReadAxisFrom(raw, 128); }

Vector3 GetForward(float yaw, float pitch)
{
    return Vector3(-cosf(pitch) * sinf(yaw), sinf(pitch), -cosf(pitch) * cosf(yaw));
}

Vector3 GetRight(float yaw)
{
    return Vector3(cosf(yaw), 0.0f, -sinf(yaw));
}

float g_camRoll = 0.0f, g_camRollAt = -1e9f;
float CamRollNow() { return g_camRoll; }
float g_flyCamTele[12] = { 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f, 0.0f };

static float YawFromForward(float fx, float fz)
{
    return atan2f(-fx, -fz);
}

static void QuatToMatrix(const Vector4& qIn, float m[16])
{
    float x = qIn.m_X, y = qIn.m_Y, z = qIn.m_Z, w = qIn.m_W;
    float len = sqrtf(x * x + y * y + z * z + w * w);
    if (len < 0.00001f) { x = y = z = 0.0f; w = 1.0f; }
    else { x /= len; y /= len; z /= len; w /= len; }

    const float xx = x * x, yy = y * y, zz = z * z;
    const float xy = x * y, xz = x * z, yz = y * z;
    const float wx = w * x, wy = w * y, wz = w * z;

    m[0] = 1.0f - 2.0f * (yy + zz); m[1] = 2.0f * (xy + wz);        m[2] = 2.0f * (xz - wy);        m[3] = 0.0f;
    m[4] = 2.0f * (xy - wz);        m[5] = 1.0f - 2.0f * (xx + zz); m[6] = 2.0f * (yz + wx);        m[7] = 0.0f;
    m[8] = 2.0f * (xz + wy);        m[9] = 2.0f * (yz - wx);        m[10] = 1.0f - 2.0f * (xx + yy); m[11] = 0.0f;
    m[12] = 0.0f;                   m[13] = 0.0f;                   m[14] = 0.0f;                    m[15] = 1.0f;
}

struct Glyph { char c; uint8_t rows[5]; };
static const Glyph FONT_GLYPHS[] = {
    {'0', {7,5,5,5,7}}, {'1', {2,6,2,2,7}}, {'2', {7,1,7,4,7}},
    {'3', {7,1,7,1,7}}, {'4', {5,5,7,1,1}}, {'5', {7,4,7,1,7}},
    {'6', {7,4,7,5,7}}, {'7', {7,1,1,1,1}}, {'8', {7,5,7,5,7}},
    {'9', {7,5,7,1,7}},
    {'A', {2,5,7,5,5}}, {'B', {6,5,6,5,6}}, {'C', {3,4,4,4,3}},
    {'D', {6,5,5,5,6}}, {'E', {7,4,6,4,7}}, {'F', {7,4,7,4,4}},
    {'G', {3,4,5,5,3}}, {'H', {5,5,7,5,5}}, {'I', {7,2,2,2,7}},
    {'J', {1,1,1,5,2}}, {'K', {5,5,6,5,5}}, {'L', {4,4,4,4,7}},
    {'M', {5,7,5,5,5}}, {'N', {5,7,7,5,5}}, {'O', {2,5,5,5,2}},
    {'P', {7,5,7,4,4}}, {'Q', {2,5,5,7,3}}, {'R', {6,5,6,5,5}},
    {'S', {7,4,7,1,7}}, {'T', {7,2,2,2,2}}, {'U', {5,5,5,5,2}},
    {'V', {5,5,5,5,2}}, {'W', {5,5,5,7,5}}, {'X', {5,5,2,5,5}},
    {'Y', {5,5,2,2,2}}, {'Z', {7,1,2,4,7}},
    {':', {0,2,0,2,0}}, {'.', {0,0,0,0,2}}, {'-', {0,0,7,0,0}},
    {' ', {0,0,0,0,0}},
};
static const uint8_t* FindGlyph(char c)
{
    if (c >= 'a' && c <= 'z') c = (char)(c - 'a' + 'A');
    for (size_t i = 0; i < sizeof(FONT_GLYPHS) / sizeof(FONT_GLYPHS[0]); ++i)
    {
        if (FONT_GLYPHS[i].c == c) return FONT_GLYPHS[i].rows;
    }
    return FONT_GLYPHS[sizeof(FONT_GLYPHS) / sizeof(FONT_GLYPHS[0]) - 1].rows;
}

bool g_worldAlphaMask = false;
static bool g_opaqueAlphaWrite = true;
void ApplyPass(const RenderPass& p)
{
    if (p.cull) glEnable(GL_CULL_FACE); else glDisable(GL_CULL_FACE);
    if (p.depthTest) glEnable(GL_DEPTH_TEST); else glDisable(GL_DEPTH_TEST);
    glDepthMask(p.depthWrite ? GL_TRUE : GL_FALSE);
    if (p.blend) { glEnable(GL_BLEND); glBlendFunc(p.blendSrc, p.blendDst); }
    else glDisable(GL_BLEND);
    if (p.lighting) glEnable(GL_LIGHTING); else glDisable(GL_LIGHTING);
    if (p.fog) glEnable(GL_FOG); else glDisable(GL_FOG);
    if (p.texture2D) glEnable(GL_TEXTURE_2D); else glDisable(GL_TEXTURE_2D);
    if (p.alphaTest) glEnable(GL_ALPHA_TEST); else glDisable(GL_ALPHA_TEST);
    glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, g_worldAlphaMask ? GL_FALSE : GL_TRUE);
    glColor4f(p.r, p.g, p.b, p.a);
    glMatrixMode(p.matrixMode);
}

static const RenderPass PASS_SKY =
    { false, false, false, false, false, false, true,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

static const RenderPass PASS_HUD_2D =
    { false, false, false, true, false, false, false,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

static const RenderPass PASS_TERRAIN =
    { false, true, true, false, true, true, false,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

static const RenderPass PASS_INSTANCES =
    { false, true, true, false, true, true, false,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

static const RenderPass PASS_UI =
    { false, false, true, true, false, false, true,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

struct HudMeshInfo { int slot; const char* name; float rx, ry, rz, s; };
static const HudMeshInfo kHudMeshInfo[] = {
    { 1, "hud_vehicle_lasers", 0.804f, 359.994f, 360.000f, 1.2000f },
    { 1, "hud_stealth", 0.002f, 90.580f, 0.000f, 0.3200f },
    { 1, "hud_vehicle_beam_cannon", 0.000f, 0.000f, 0.000f, 1.2000f },
    { 1, "hud_vehicle_chaingun", 0.000f, 0.000f, 0.000f, 1.0000f },
    { 1, "hud_vehicle_guided_rocket", 0.000f, 0.000f, 0.000f, 1.9100f },
    { 1, "hud_geo_turret", 0.000f, 0.000f, 0.000f, 1.9100f },
    { 1, "hud_vehicle_stingers", 0.000f, 0.000f, 0.000f, 1.0000f },
    { 1, "hud_vehicle_torpedo", 0.000f, 0.000f, 0.000f, 1.0000f },
    { 1, "hud_vehicle_missile", 0.000f, 0.000f, 0.000f, 1.0000f },
    { 1, "hud_vehicle_mortar", 0.000f, 0.000f, 0.000f, 1.7100f },
    { 1, "hud_vehicle_flak", 0.000f, 0.000f, 0.000f, 1.5600f },
    { 1, "hud_vehicle_bombs", 0.000f, 0.000f, 0.000f, 1.0000f },
    { 1, "cis_weap_inf_pistol", 0.804f, 90.747f, 360.000f, 0.8000f },
    { 1, "geo_weap_inf_blunderbuss", 325.135f, 90.233f, 342.583f, 1.0000f },
    { 1, "gun_weap_inf_grenadethermal", 0.000f, 0.000f, 0.000f, 1.0000f },
    { 1, "gun_weap_inf_fusioncutter", 124.471f, 68.443f, 177.787f, 0.8729f },
    { 1, "cis_weap_inf_sniperrifle", 0.804f, 90.747f, 360.000f, 1.0000f },
    { 1, "cis_weap_inf_rifle", 0.804f, 90.747f, 360.000f, 1.0000f },
    { 1, "cis_weap_inf_fusioncutter", 355.836f, 135.828f, 69.480f, 1.0000f },
    { 1, "cis_weap_inf_launcher", 0.804f, 90.747f, 360.000f, 0.6600f },
    { 1, "hud_cis_wristblaster", 359.967f, 359.763f, 119.966f, 0.6533f },
    { 1, "hud_cis_trishot", 359.967f, 359.763f, 119.966f, 0.6533f },
    { 1, "hud_lightsaber", 359.967f, 359.763f, 0.004f, 1.1900f },
    { 1, "rep_weap_inf_pistol", 0.804f, 90.747f, 360.000f, 1.1400f },
    { 1, "rep_weap_inf_fusioncutter", 355.836f, 135.828f, 69.480f, 1.0000f },
    { 1, "rep_weap_inf_launcher", 0.804f, 90.747f, 360.000f, 0.6700f },
    { 1, "rep_weap_inf_chaingun", 0.804f, 90.747f, 360.000f, 0.8300f },
    { 1, "com_weap_inf_torpedo", 0.804f, 90.747f, 360.000f, 0.8100f },
    { 1, "rep_weap_inf_sniperrifle", 0.804f, 90.747f, 360.000f, 0.8200f },
    { 1, "rep_weap_inf_rifle", 1.538f, 95.691f, 4.456f, 0.8000f },
    { 1, "hud_imp_flamethrower", 0.014f, 0.000f, 359.992f, 0.2500f },
    { 1, "imp_weap_inf_rifle", 0.804f, 90.747f, 360.000f, 1.0000f },
    { 1, "imp_weap_inf_pistol", 0.804f, 90.747f, 360.000f, 1.2400f },
    { 1, "imp_weap_inf_launcher", 0.804f, 90.747f, 360.000f, 0.6400f },
    { 1, "imp_weap_inf_fusioncutter", 355.836f, 135.828f, 69.480f, 1.0000f },
    { 1, "imp_weap_inf_sniperrifle", 0.804f, 90.747f, 360.000f, 0.8100f },
    { 1, "all_weap_inf_pistol", 0.804f, 90.747f, 360.000f, 0.7200f },
    { 1, "all_weap_inf_lightsabre", 0.804f, 90.747f, 360.000f, 1.0000f },
    { 1, "all_weap_inf_rifle", 0.804f, 90.747f, 360.000f, 1.0000f },
    { 1, "all_weap_inf_launcher", 0.804f, 90.747f, 360.000f, 0.5600f },
    { 1, "all_weap_inf_fusioncutter", 355.836f, 135.828f, 69.480f, 1.0000f },
    { 1, "all_weap_inf_sniperrifle", 0.804f, 90.573f, 360.000f, 1.0000f },
    { 1, "des_weap_inf_fusioncutter", 355.836f, 135.828f, 69.480f, 1.0000f },
    { 1, "tat_weap_tuskrifle", 0.804f, 90.573f, 360.000f, 1.0000f },
    { 1, "all_weap_inf_bowcaster", 353.359f, 99.140f, 1.133f, 0.8300f },
    { 1, "wok_weap_inf_bowcaster", 353.359f, 99.140f, 1.133f, 0.8300f },
    { 1, "wok_weap_inf_fusioncutter", 355.836f, 135.828f, 69.480f, 1.0000f },
    { 1, "all_weap_inf_seeker", 358.812f, 99.140f, 1.133f, 0.9500f },
    { 1, "ewk_spear", 0.804f, 90.747f, 360.000f, 0.6500f },
    { 2, "hud_thermaldetonator", 0.057f, 359.997f, 360.000f, 0.6100f },
    { 2, "wok_weap_inf_thermaldetonator", 0.057f, 359.997f, 360.000f, 1.6539f },
    { 2, "hud_detpack_plunger", 0.057f, 359.997f, 360.000f, 0.4400f },
    { 2, "hud_vehicle_beam_cannon", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_vehicle_chaingun", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_vehicle_guided_rocket", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_vehicle_stingers", 0.000f, 0.000f, 0.000f, 1.4300f },
    { 2, "hud_vehicle_torpedo", 0.000f, 0.000f, 0.000f, 1.2600f },
    { 2, "hud_vehicle_missile", 0.000f, 0.000f, 0.000f, 1.5500f },
    { 2, "hud_vehicle_mortar", 0.000f, 0.000f, 0.000f, 2.0400f },
    { 2, "hud_vehicle_recoiless", 0.000f, 0.000f, 0.000f, 1.2800f },
    { 2, "hud_vehicle_flak", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_vehicle_bombs", 0.000f, 0.000f, 0.000f, 0.7500f },
    { 2, "com_weap_inf_torpedo", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "com_weap_inf_grenadethermal", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "com_weap_inf_thermaldetonator", 0.057f, 359.997f, 360.000f, 1.6539f },
    { 2, "com_weap_inf_seismic_mine", 0.057f, 359.997f, 360.000f, 0.8100f },
    { 2, "com_weap_inf_detpack", 0.057f, 359.997f, 360.000f, 0.8100f },
    { 2, "com_weap_inf_landmine", 302.402f, 288.248f, 359.707f, 0.5000f },
    { 2, "all_weap_inf_powerup_dispenser", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "all_weap_inf_thermaldetonator", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "all_weap_inf_grenadethermal", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "hud_droideka_shield", 0.000f, 0.000f, 0.000f, 0.6400f },
    { 2, "cis_weap_inf_mine_dispenser", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "gun_weap_inf_grenadethermal", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "hud_cis_wristrocket", 0.067f, 0.027f, 0.870f, 0.5000f },
    { 2, "hud_imp_wristrocket", 0.067f, 0.027f, 0.870f, 1.2200f },
    { 2, "rep_weap_inf_grenadethermal", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "rep_weap_inf_landmine", 106.459f, 90.747f, 360.000f, 0.5000f },
    { 2, "rep_weap_inf_powerup_dispenser", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "hud_rep_weap_defense_buff_icon", 0.057f, 359.997f, 360.000f, 0.3400f },
    { 2, "hud_health_regen", 350.751f, 12.552f, 0.870f, 0.5500f },
    { 2, "imp_weap_inf_powerup_dispenser", 0.804f, 90.747f, 360.000f, 0.5000f },
    { 2, "com_item_powerup_dual", 358.138f, 304.922f, 0.000f, 0.5400f },
    { 2, "ewk_rock", 0.057f, 359.997f, 360.000f, 0.5000f },
    { 2, "com_weap_probedroid", 351.883f, 181.737f, 0.000f, 1.1800f },
    { 2, "com_weap_inf_dropturret", 15.797f, 158.639f, 14.374f, 0.6002f },
    { 2, "hud_poison", 0.021f, 359.925f, 360.000f, 0.3300f },
    { 2, "hud_rage", 0.021f, 359.925f, 360.000f, 0.3300f },
    { 2, "hud_rep_defense_buff", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_invun_buff", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_defencebuff", 0.000f, 0.000f, 0.000f, 0.5000f },
    { 2, "hud_force_choke", 0.021f, 359.925f, 360.000f, 1.1200f },
    { 2, "hud_force_saberthrow", 0.021f, 359.925f, 360.000f, 0.1900f },
    { 2, "hud_force_pull", 0.021f, 359.925f, 360.000f, 0.5000f },
    { 2, "hud_force_push", 0.021f, 359.925f, 360.000f, 0.5000f },
    { 2, "hud_force_lightning", 0.021f, 359.925f, 360.000f, 0.6600f },
};
static const HudMeshInfo* FindHudMeshInfo(int slot, const std::string& name)
{
    for (const HudMeshInfo& m : kHudMeshInfo) if (m.slot == slot && strcasecmp(m.name, name.c_str()) == 0) return &m;
    return nullptr;
}
static const float kHudSlotK1 = 77.0f / 0.8f, kHudSlotK2 = 25.5f / 0.5f;
static const float kHudIconPxPerUnit = 120.3f;
static bool g_hudIconSizeOld = false;
static void DrawHudWeaponModel(const std::vector<ModelData>& uniqueModels, size_t modelIndex,
                               float posXFrac, float posYFrac, float targetRadiusPx,
                               bool isIconStyle = false, float xScaleMul = 1.0f, float slotK = 0.0f)
{
    if (modelIndex == (size_t)-1 || modelIndex >= uniqueModels.size()) return;
    const ModelData& md = uniqueModels[modelIndex];
    if (md.segments.empty()) return;
    { static std::set<size_t> s_hudLogged;
      if (s_hudLogged.insert(modelIndex).second)
          checkpointf("CLASSKIT HUD mesh %u \"%s\" icon %d at (%.3f,%.3f) seg0 tex %u \"%s\"", (unsigned)modelIndex, md.debugName.c_str(),
                      (int)isIconStyle, posXFrac, posYFrac, (unsigned)md.segments[0].texId, md.segments[0].texName.c_str()); }

    const float hx = posXFrac * SCREEN_W;
    const float hy = posYFrac * SCREEN_H;

    const HudMeshInfo* hmi = (slotK > 0.0f) ? FindHudMeshInfo(slotK == kHudSlotK2 ? 2 : 1, md.debugName) : nullptr;
    const float iconRadiusPx = hmi ? kHudIconPxPerUnit * md.boundRadius * hmi->s * (SCREEN_W / 960.0f) : 0.0f;
    const float scale = (hmi ? (g_hudIconSizeOld ? slotK * hmi->s * (SCREEN_W / 960.0f) : iconRadiusPx) : targetRadiusPx)
                        / ((md.boundRadius > 0.001f) ? md.boundRadius : 1.0f);
    if (hmi)
    {
        static std::set<size_t> s_sizeLogged;
        if (s_sizeLogged.insert(modelIndex).second)
            checkpointf("CHOKEICON hud mesh \"%s\" bound %.4f m x MeshInfo Scale %.3f -> retail radius %.1f px "
                        "(old %.1f px)%s", md.debugName.c_str(), md.boundRadius, hmi->s, iconRadiusPx,
                        slotK * hmi->s * (SCREEN_W / 960.0f), g_hudIconSizeOld ? " [husizeold]" : "");
    }

    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, SCREEN_W, SCREEN_H, 0, -4000.0, 4000.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    ApplyPass(PASS_HUD_2D);
    GLint prevTexBinding = 0;
    glGetIntegerv(GL_TEXTURE_BINDING_2D, &prevTexBinding);

    {
        const bool flatInX = (md.boundRadius > 0.0f && md.boundHalfX <= 0.05f * md.boundRadius);
        const bool flatIcon = (md.boundRadius > 0.0f && md.boundHalfZ <= 0.05f * md.boundRadius) || flatInX;
        if (flatIcon)
        {
            glTranslatef(hx, hy, 0.0f);
            glScalef(scale * xScaleMul, -scale, scale);
            if (flatInX) glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
            glTranslatef(-md.boundCenter.m_X, -md.boundCenter.m_Y, -md.boundCenter.m_Z);
            glColor4f(1.0f, 1.0f, 1.0f, 0.98f);
            glEnableClientState(GL_VERTEX_ARRAY);
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
            {
                static std::set<size_t> s_iconLogged;
                if (s_iconLogged.insert(modelIndex).second && !md.segments.empty())
                    checkpointf("M452 HUD icon model %u: segs %u verts %p idx %u tex %u \"%s\" uvs %p cols %u scale %.1f at (%.0f,%.0f)",
                        (unsigned)modelIndex, (unsigned)md.segments.size(), (void*)md.segments[0].verts, (unsigned)md.segments[0].iCount,
                        (unsigned)md.segments[0].texId, md.segments[0].texName.c_str(), (void*)md.segments[0].uvs,
                        (unsigned)md.segments[0].hudColors.size(), scale, hx, hy);
            }
            glDisableClientState(GL_VERTEX_ARRAY);
            for (const SegmentData& sd : md.segments)
            {
                if (sd.verts == nullptr || sd.indices == nullptr || sd.iCount < 3) continue;
                const bool plainWhite = (sd.texId == 0 || sd.texName == "hud_white" || sd.texName == "white" || sd.uvs == nullptr);
                if (plainWhite) glDisable(GL_TEXTURE_2D);
                else { glEnable(GL_TEXTURE_2D); glBindTexture(GL_TEXTURE_2D, sd.texId); }
                const bool haveCols = plainWhite && (sd.hudColors.size() == (size_t)sd.vCount * 4);
                const bool haveUv = (sd.uvs != nullptr && sd.uvCount >= sd.vCount);
                auto vtx = [&](uint16_t k) {
                    if (k >= sd.vCount) return;
                    if (haveCols) glColor4f(sd.hudColors[k * 4] / 255.0f, sd.hudColors[k * 4 + 1] / 255.0f,
                                            sd.hudColors[k * 4 + 2] / 255.0f, sd.hudColors[k * 4 + 3] / 255.0f);
                    else if (sd.texName == "black") glColor4f(0.0f, 0.0f, 0.0f, 0.98f);
                    else glColor4f(1.0f, 1.0f, 1.0f, 0.98f);
                    if (haveUv) glTexCoord2f(sd.uvs[k].m_X, sd.uvs[k].m_Y);
                    glVertex3f(sd.verts[k].m_X, sd.verts[k].m_Y, sd.verts[k].m_Z);
                };
                glBegin(GL_TRIANGLES);
                if (sd.glMode == GL_TRIANGLE_STRIP)
                {
                    for (uint32_t t = 2; t < sd.iCount; ++t)
                    {
                        const uint16_t a = sd.indices[t - 2], b = sd.indices[t - 1], c = sd.indices[t];
                        if (a == b || b == c || a == c) continue;
                        vtx(a); vtx(b); vtx(c);
                    }
                }
                else
                    for (uint32_t t = 0; t + 2 < sd.iCount; t += 3) { vtx(sd.indices[t]); vtx(sd.indices[t + 1]); vtx(sd.indices[t + 2]); }
                glEnd();
            }
            glDisableClientState(GL_COLOR_ARRAY);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisableClientState(GL_VERTEX_ARRAY);
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            glBindTexture(GL_TEXTURE_2D, (GLuint)prevTexBinding);
            ApplyPass(PASS_WORLD_BASELINE);
            glMatrixMode(GL_MODELVIEW);
            glPopMatrix();
            glMatrixMode(GL_PROJECTION);
            glPopMatrix();
            glMatrixMode(GL_MODELVIEW);
            return;
        }
    }

    const bool solidIcon = isIconStyle;
    isIconStyle = false;
    if (isIconStyle)
    {
        GLuint texId = 0;
        for (const SegmentData& sd : md.segments) { if (sd.texId != 0) { texId = sd.texId; break; } }
        if (texId != 0)
        {
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, texId);
            glEnableClientState(GL_VERTEX_ARRAY);
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            const float half = targetRadiusPx;
            const float qverts[8] = { hx-half,hy-half, hx+half,hy-half, hx+half,hy+half, hx-half,hy+half };
            const float quvs[8]   = { 0.0f,0.0f, 1.0f,0.0f, 1.0f,1.0f, 0.0f,1.0f };
            glVertexPointer(2, GL_FLOAT, 0, qverts);
            glTexCoordPointer(2, GL_FLOAT, 0, quvs);
            glDrawArrays(GL_TRIANGLE_FAN, 0, 4);
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisableClientState(GL_VERTEX_ARRAY);
        }
        glBindTexture(GL_TEXTURE_2D, (GLuint)prevTexBinding);
        glMatrixMode(GL_PROJECTION);
        glPopMatrix();
        glMatrixMode(GL_MODELVIEW);
        glPopMatrix();
        ApplyPass(PASS_WORLD_BASELINE);
        return;
    }

    glTranslatef(hx, hy, 0.0f);
    glScalef(scale, -scale, scale);
    if (hmi && solidIcon)
    {
        glRotatef(hmi->ry, 0.0f, 1.0f, 0.0f); glRotatef(hmi->rx, 1.0f, 0.0f, 0.0f); glRotatef(hmi->rz, 0.0f, 0.0f, 1.0f);
        glTranslatef(-md.boundCenter.m_X, -md.boundCenter.m_Y, -md.boundCenter.m_Z);
    }
    else
    {
    glRotatef(-20.0f, 1.0f, 0.0f, 0.0f);
    const bool zThinnest = solidIcon && md.boundHalfZ < md.boundHalfX
        && md.boundHalfZ * md.boundHalfZ < md.boundRadius * md.boundRadius - md.boundHalfX * md.boundHalfX - md.boundHalfZ * md.boundHalfZ;
    if (!zThinnest)
    glRotatef(90.0f, 0.0f, 1.0f, 0.0f);
    glTranslatef(-md.boundCenter.m_X, -md.boundCenter.m_Y, -md.boundCenter.m_Z);
    }

    glEnableClientState(GL_VERTEX_ARRAY);
    glEnableClientState(GL_NORMAL_ARRAY);
    for (size_t si = 0; si < md.segments.size(); ++si)
    {
        const SegmentData& sd = md.segments[si];
        if (sd.interleavedVbo == 0 || sd.indexVbo == 0 || sd.iCount == 0) continue;
        glBindBuffer(GL_ARRAY_BUFFER, sd.interleavedVbo);
        glVertexPointer(3, GL_FLOAT, 32, (const void*)0);
        glNormalPointer(GL_FLOAT, 32, (const void*)12);
        if (sd.texId != 0)
        {
            glEnableClientState(GL_TEXTURE_COORD_ARRAY);
            glTexCoordPointer(2, GL_FLOAT, 32, (const void*)24);
            glEnable(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, sd.texId);
        }
        else
        {
            glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisable(GL_TEXTURE_2D);
        }

        if (sd.transparent)
        {
            glEnable(GL_BLEND);
            glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
        }
        else
        {
            glDisable(GL_BLEND);
        }

        const bool vcolWhite = solidIcon && (sd.texName == "hud_white" || sd.texName == "white")
                               && sd.hudColors.size() == (size_t)sd.vCount * 4 && sd.verts && sd.indices && sd.iCount >= 3;
        if (vcolWhite)
        {
            glBindBuffer(GL_ARRAY_BUFFER, 0);
            glDisableClientState(GL_VERTEX_ARRAY); glDisableClientState(GL_NORMAL_ARRAY); glDisableClientState(GL_TEXTURE_COORD_ARRAY);
            glDisable(GL_TEXTURE_2D);
            auto vtx = [&](uint16_t k) {
                if (k >= sd.vCount) return;
                glColor4f(sd.hudColors[k * 4] / 255.0f, sd.hudColors[k * 4 + 1] / 255.0f, sd.hudColors[k * 4 + 2] / 255.0f, sd.hudColors[k * 4 + 3] / 255.0f);
                glVertex3f(sd.verts[k].m_X, sd.verts[k].m_Y, sd.verts[k].m_Z);
            };
            glBegin(GL_TRIANGLES);
            if (sd.glMode == GL_TRIANGLE_STRIP)
            { for (uint32_t t = 2; t < sd.iCount; ++t) { const uint16_t i0 = sd.indices[t - 2], i1 = sd.indices[t - 1], i2 = sd.indices[t]; if (i0 == i1 || i1 == i2 || i0 == i2) continue; vtx(i0); vtx(i1); vtx(i2); } }
            else for (uint32_t t = 0; t + 2 < sd.iCount; t += 3) { vtx(sd.indices[t]); vtx(sd.indices[t + 1]); vtx(sd.indices[t + 2]); }
            glEnd();
            glColor4f(1.0f, 1.0f, 1.0f, 1.0f);
            glEnableClientState(GL_VERTEX_ARRAY); glEnableClientState(GL_NORMAL_ARRAY);
            continue;
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, sd.indexVbo);
        glDrawElements(sd.glMode, sd.iCount, GL_UNSIGNED_SHORT, (const void*)0);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);
        glBindBuffer(GL_ARRAY_BUFFER, 0);
    }
    glDisableClientState(GL_TEXTURE_COORD_ARRAY);
    glDisableClientState(GL_NORMAL_ARRAY);
    glDisableClientState(GL_VERTEX_ARRAY);

    glBindTexture(GL_TEXTURE_2D, (GLuint)prevTexBinding);
    ApplyPass(PASS_WORLD_BASELINE);

    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
}

static void DrawOverlayText(const char* text, float x0, float y0, float pixelSize, float r, float g, float b)
{
    std::vector<float> verts;
    verts.reserve(256);
    float cursorX = x0;
    for (const char* p = text; *p; ++p)
    {
        const uint8_t* rows = FindGlyph(*p);
        for (int row = 0; row < 5; ++row)
        {
            for (int col = 0; col < 3; ++col)
            {
                if (!(rows[row] & (1 << (2 - col)))) continue;
                float x = cursorX + col * pixelSize;
                float y = y0 + row * pixelSize;
                float x1 = x + pixelSize, y1 = y + pixelSize;
                float quad[12] = { x,y, x1,y, x1,y1,  x,y, x1,y1, x,y1 };
                verts.insert(verts.end(), quad, quad + 12);
            }
        }
        cursorX += 4.0f * pixelSize;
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
    glColor4f(r, g, b, 1.0f);
    glEnableClientState(GL_VERTEX_ARRAY);
    glVertexPointer(2, GL_FLOAT, 0, verts.data());
    glDrawArrays(GL_TRIANGLES, 0, (GLsizei)(verts.size() / 2));
    ApplyPass(PASS_WORLD_BASELINE);

    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}

