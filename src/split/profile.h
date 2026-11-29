
struct ProfileEntry { std::string name; int difficulty = 2; bool trainingDone = false; int id = 0; };
struct ProfileStore { bool loaded = false; std::vector<ProfileEntry> list; int current = -1; int nextId = 1; };
static ProfileStore g_prof;
static const char* const PROFILE_LIST_PATH = "ux0:data/swbf2/profiles.txt";
static const size_t PROFILE_MAX = 8;

static void ProfilesLoad()
{
    if (g_prof.loaded) return;
    g_prof.loaded = true;
    FILE* f = fopen(PROFILE_LIST_PATH, "rb");
    if (f == nullptr) return;
    char line[256]; std::string cur;
    while (fgets(line, sizeof line, f))
    {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (s.compare(0, 8, "current\t") == 0) { cur = s.substr(8); continue; }
        if (s.compare(0, 7, "nextid\t") == 0) { g_prof.nextId = atoi(s.c_str() + 7); continue; }
        if (s.compare(0, 8, "profile\t") != 0) continue;

        ProfileEntry e; char nm[128] = { 0 }; int tr = 0;
        if (sscanf(s.c_str() + 8, "%d\t%d\t%d\t%127[^\n]", &e.id, &e.difficulty, &tr, nm) >= 3)
        {
            e.trainingDone = tr != 0; e.name = nm;
            if (e.difficulty != 3) e.difficulty = 2;
            g_prof.list.push_back(e);
            if (e.id >= g_prof.nextId) g_prof.nextId = e.id + 1;
        }
    }
    fclose(f);
    for (size_t i = 0; i < g_prof.list.size(); ++i) if (g_prof.list[i].name == cur) g_prof.current = (int)i;
}
static void ProfilesSave()
{
    sceIoRemove(PROFILE_LIST_PATH);
    FILE* f = fopen(PROFILE_LIST_PATH, "wb");
    if (f == nullptr) { checkpointf("PROFILES: cannot write %s", PROFILE_LIST_PATH); return; }
    fprintf(f, "nextid\t%d\n", g_prof.nextId);
    for (const ProfileEntry& e : g_prof.list) fprintf(f, "profile\t%d\t%d\t%d\t%s\n", e.id, e.difficulty, e.trainingDone ? 1 : 0, e.name.c_str());
    if (g_prof.current >= 0 && (size_t)g_prof.current < g_prof.list.size()) fprintf(f, "current\t%s\n", g_prof.list[(size_t)g_prof.current].name.c_str());
    fclose(f);
}
static const ProfileEntry* ProfileCurrent()
{
    ProfilesLoad();
    return (g_prof.current >= 0 && (size_t)g_prof.current < g_prof.list.size()) ? &g_prof.list[(size_t)g_prof.current] : nullptr;
}

static std::string ProfileDir()
{
    const ProfileEntry* p = ProfileCurrent();
    if (p == nullptr) return std::string();
    const std::string d = "ux0:data/swbf2/profiles/" + std::to_string(p->id);
    sceIoMkdir("ux0:data/swbf2/profiles", 0777);
    sceIoMkdir(d.c_str(), 0777);
    return d;
}

static std::string ProfileFile(const char* name, const char* legacy)
{
    const std::string d = ProfileDir();
    return d.empty() ? std::string(legacy) : d + "/" + name;
}
static std::string ProfileName() { const ProfileEntry* p = ProfileCurrent(); return p ? p->name : std::string(); }
static bool ProfileNameTaken(const std::string& n)
{
    ProfilesLoad();
    for (const ProfileEntry& e : g_prof.list) if (strcasecmp(e.name.c_str(), n.c_str()) == 0) return true;
    return false;
}

static std::string ProfileUniqueDefaultName()
{
    for (int i = 1; i < 100; ++i) { const std::string n = "Player " + std::to_string(i); if (!ProfileNameTaken(n)) return n; }
    return "Player";
}
static int ProfileAdd(const std::string& name, int difficulty)
{
    ProfilesLoad();
    ProfileEntry e; e.name = name; e.difficulty = (difficulty == 3) ? 3 : 2; e.id = g_prof.nextId++;
    g_prof.list.push_back(e);
    g_prof.current = (int)g_prof.list.size() - 1;
    ProfilesSave();
    checkpointf("PROFILES: created \"%s\" (%s), id %d", name.c_str(), e.difficulty == 3 ? "Elite" : "Normal", e.id);
    return g_prof.current;
}
static void ProfileDelete(int idx)
{
    ProfilesLoad();
    if (idx < 0 || (size_t)idx >= g_prof.list.size()) return;
    const std::string d = "ux0:data/swbf2/profiles/" + std::to_string(g_prof.list[(size_t)idx].id);

    for (const char* n : { "galactic.txt", "campaign.txt" }) sceIoRemove((d + "/" + n).c_str());
    for (int k = 1; k <= 16; ++k) sceIoRemove((d + "/gcsave" + std::to_string(k) + ".txt").c_str());
    checkpointf("PROFILES: deleted \"%s\"", g_prof.list[(size_t)idx].name.c_str());
    g_prof.list.erase(g_prof.list.begin() + idx);
    if (g_prof.current == idx) g_prof.current = -1; else if (g_prof.current > idx) --g_prof.current;
    ProfilesSave();
}

static void LoadDebugOptions(); static void SaveDebugOptions();
static void ProfileSelect(int idx)
{
    ProfilesLoad();
    if (idx < 0 || (size_t)idx >= g_prof.list.size()) return;
    g_prof.current = idx;
    ProfilesSave();

    const std::string opt = "ux0:data/swbf2/profiles/" + std::to_string(g_prof.list[(size_t)idx].id) + "/options.txt";
    SceIoStat st;
    const bool has = sceIoGetstat(opt.c_str(), &st) >= 0;
    if (has) LoadDebugOptions();
    AiDifficultyLevel() = g_prof.list[(size_t)idx].difficulty;
    SaveDebugOptions();
    checkpointf("PROFILES: \"%s\" logged in (%s)", g_prof.list[(size_t)idx].name.c_str(), AiDifficultyLevel() == 3 ? "Elite" : "Normal");
}
static void ProfileSetTrainingDone()
{
    ProfilesLoad();
    if (g_prof.current < 0) return;
    g_prof.list[(size_t)g_prof.current].trainingDone = true;
    ProfilesSave();
}
