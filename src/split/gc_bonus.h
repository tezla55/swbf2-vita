
const char* const kGcBonusName[GCB_COUNT] = { "", "energy_boost", "supplies", "garrison", "autoturrets", "bacta_tanks",
                                              "combat_shielding", "sabotage", "advanced_blasters", "leader" };
int g_gcTeamBonus[8] = {};
int g_bonusDmgTeam = 0;
static float g_gcBonusVoTimer = 5.0f;
static bool  g_gcGarrisonUsed[8] = {};
static bool  g_gcBactaLogged[8] = {};
static bool  g_gcLeaderLogged[8] = {};
static float g_gcLeaderTimer[8] = {};
static bool  g_gcBonusLogged = false;
static std::vector<char> g_gcSabotageSeen;
struct GcCpTurret { int vi = -1; float respawn = 0.0f; };
static std::vector<GcCpTurret> g_gcCpTurrets;

int GcBonusOf(int team) { return (team >= 1 && team < 8) ? g_gcTeamBonus[team] : GCB_NONE; }
bool GcTeamBonus(int team, int bonus) { return bonus != GCB_NONE && GcBonusOf(team) == bonus; }

bool g_gcbColOldDbg = false;
static std::vector<std::string> g_gcbColLogged;
inline void GcBonusTintBolt(int team, float br, float bg, float bb, const char* what, float& r, float& g, float& b)
{
    if (br >= 0.999f && bg >= 0.999f && bb >= 0.999f) return;
    bool bonus = GcTeamBonus(team, GCB_BLASTERS);
    const float r0 = r, g0 = g, b0 = b;
    if (bonus && !g_gcbColOldDbg) { r *= br; g *= bg; b *= bb; }
    char key[192]; snprintf(key, sizeof key, "%d:%s:%d", team, what ? what : "?", (int)bonus);
    bool seen = false; for (const auto& s : g_gcbColLogged) if (s == key) { seen = true; break; }
    if (!seen)
    {
        g_gcbColLogged.push_back(key);
        checkpointf("GALCON5 advanced_blasters colour: team %d \"%s\" bonus %d%s (%.3f %.3f %.3f) -> (%.3f %.3f %.3f)",
                    team, what ? what : "?", (int)bonus, (bonus && g_gcbColOldDbg) ? " [old rule]" : "", r0, g0, b0, r, g, b);
    }
}

static void GcBonusReset()
{
    for (int t = 0; t < 8; ++t) { g_gcTeamBonus[t] = GCB_NONE; g_gcGarrisonUsed[t] = false; g_gcLeaderTimer[t] = 0.0f; g_gcBactaLogged[t] = false; g_gcLeaderLogged[t] = false; }
    g_gcSabotageSeen.clear(); g_gcCpTurrets.clear();
    g_gcBonusVoTimer = 5.0f; g_gcBonusLogged = false; g_bonusDmgTeam = 0; g_gcHeroOverride = -1;
}
void GcBonusResetHook() { GcBonusReset(); }
static void GcBonusResolve()
{
    if (!g_gcBattle.active) return;
    {
        bool leader = false; for (const auto& kv : g_gcBattle.bonus) if (kv.second == "leader") leader = true;
        g_gcHeroOverride = leader ? 1 : 0;
    }
    if (g_gcBattle.bonus.empty()) return;
    for (size_t t = 1; t < g_teams.size() && t < 8; ++t)
    {
        g_gcTeamBonus[t] = GCB_NONE;
        for (const auto& kv : g_gcBattle.bonus)
            if (strcasecmp(kv.first.c_str(), g_teams[t].name.c_str()) == 0)
                for (int b = 1; b < GCB_COUNT; ++b) if (kv.second == kGcBonusName[b]) g_gcTeamBonus[t] = b;
    }
    if (!g_gcBonusLogged)
    {
        g_gcBonusLogged = true;
        for (size_t t = 1; t < g_teams.size() && t < 8; ++t)
            if (g_gcTeamBonus[t]) checkpointf("GALCON5 bonus: team %u \"%s\" plays team_bonus_%s%s", (unsigned)t, g_teams[t].name.c_str(), kGcBonusName[g_gcTeamBonus[t]],
                                              "");
    }
}

static void GcBonusVO(const char* bonus, int team)
{
    const int pt = g_playerTeamForScripts;
    if (pt < 1 || (size_t)pt >= g_teams.size()) return;
    const std::string n = std::string("team_bonus_") + bonus + (pt == team ? "_us_" : "_them_") + g_teams[(size_t)pt].name;
    checkpointf("GALCON5 bonus VO \"%s\"", n.c_str());
    RequestVoiceOver(n.c_str());
}

static void GcSabotageFirstSpawns();
static void GcBonusTick(float dt, std::vector<PlacedInstance>& placedRef)
{
    GcBonusResolve();
    GcSabotageFirstSpawns();
    bool any = false; for (int t = 1; t < 8; ++t) if (g_gcTeamBonus[t]) any = true;
    if (!any) return;
    if (g_gcBonusVoTimer >= 0.0f && (g_gcBonusVoTimer -= dt) < 0.0f)
        for (int t = 1; t <= 2; ++t) if (g_gcTeamBonus[t]) GcBonusVO(kGcBonusName[g_gcTeamBonus[t]], t);
    for (int t = 1; t <= 2 && (size_t)t < g_teams.size(); ++t)
    {
        if (g_gcTeamBonus[t] == GCB_BACTA)
        {
            int healed = 0; float worst = 0.0f;
            for (AIUnitState& au : g_aiUnits)
                if (au.life == AI_LIFE_ALIVE && au.placedIndex < placedRef.size() && placedRef[au.placedIndex].team == t && au.health > 0.0f && au.health < au.maxHealth)
                {
                    au.health = fminf(au.maxHealth, au.health + au.maxHealth * 0.01f * dt);
                    ++healed; worst = fmaxf(worst, au.maxHealth - au.health);
                }
            if (healed > 0 && !g_gcBactaLogged[t])
            {
                g_gcBactaLogged[t] = true;
                checkpointf("GALCON5 bacta_tanks: team %d heals %d AI member(s) at +1%% MaxHealth/s (worst missing %.0f)", t, healed, worst);
            }
        }
        if (g_gcTeamBonus[t] == GCB_GARRISON && !g_gcGarrisonUsed[t])
        {
            TeamInfo& ti = g_teams[(size_t)t];
            if (ti.startingReinforcementCount > 0 && ti.reinforcementCount >= 0 && ti.reinforcementCount <= (int)(ti.startingReinforcementCount * 0.2f))
            {
                const int add = (int)(ti.startingReinforcementCount * 0.2f);
                ti.reinforcementCount += add;
                g_gcGarrisonUsed[t] = true;
                checkpointf("GALCON5 garrison: team %d +%d reinforcements (now %d)", t, add, ti.reinforcementCount);
                GcBonusVO("garrison_used_by", t);
            }
        }
        {
            const bool on = GcTeamBonus(t, GCB_AUTOTURRETS);
            if (g_gcCpTurrets.size() != g_commandPosts.size()) g_gcCpTurrets.resize(g_commandPosts.size());
            for (size_t ci = 0; ci < g_commandPosts.size(); ++ci)
            {
                const CommandPostState& cp = g_commandPosts[ci];
                GcCpTurret& ct = g_gcCpTurrets[ci];
                VehicleState* tv = (ct.vi >= 0 && (size_t)ct.vi < g_vehicles.size()) ? &g_vehicles[(size_t)ct.vi] : nullptr;
                if (on && cp.team == t)
                {
                    if (tv == nullptr)
                    {
                        if (!g_vehicleClassDefs.count("com_bldg_inf_defenseturret")) continue;
                        DeployAutoturret("com_bldg_inf_defenseturret", cp.position, t, 0.0f, placedRef);
                        ct.vi = (int)g_vehicles.size() - 1; g_vehicles.back().autoLifeSec = -1.0f; ct.respawn = 30.0f;
                        checkpointf("GALCON5 autoturrets: team %d turret at post %s", t, cp.name.c_str());
                    }
                    else if (!tv->alive && (ct.respawn -= dt) <= 0.0f)
                    {
                        auto dit = g_vehicleClassDefs.find(tv->cls);
                        tv->alive = true; tv->hitPoints = dit != g_vehicleClassDefs.end() ? dit->second.maxHealth : 200.0f; tv->team = t; ct.respawn = 30.0f;
                        if (tv->placedIndex < placedRef.size()) { placedRef[tv->placedIndex].team = t; placedRef[tv->placedIndex].position = cp.position; }
                    }
                    else if (tv->alive) ct.respawn = 30.0f;
                }
                else if (tv != nullptr && tv->team == t && cp.team != t)
                {
                    tv->alive = false; tv->hitPoints = 0.0f;
                    if (tv->placedIndex < placedRef.size()) placedRef[tv->placedIndex].position.m_Y = -2000.0f;
                    ct.respawn = 0.0f; tv->team = 0;
                }
            }
        }
        if (g_gcTeamBonus[t] == GCB_LEADER)
        {
            g_campHeroRules.enabled = true; g_campHeroRules.unlockRule = 7; g_campHeroRules.respawnRule = 2; g_campHeroRules.respawnVal = 120;
            if (!g_gcLeaderLogged[t]) { g_gcLeaderLogged[t] = true; checkpointf("GALCON5 leader: team %d heroes on (unlock 7, respawn 2/120 s), firstUnlocked %d", t, (int)g_campHeroRules.firstUnlocked[t]); }
            if (!g_campHeroRules.firstUnlocked[t] && (g_gcLeaderTimer[t] -= dt) < 0.0f)
            {
                g_gcLeaderTimer[t] = 120.0f;
                g_campHeroRules.unlocked[t] = g_campHeroRules.firstUnlocked[t] = true;
                CampUnlockTeamHero(t);
            }
        }
    }
}

float GcSpawnHealthScale(int team)
{
    if (!GcTeamBonus(team, GCB_SHIELDING)) return 1.0f;
    static int s_n = 0; if (s_n++ < 3) checkpointf("GALCON5 combat_shielding: team %d spawns at 125 %% health", team);
    return 1.25f;
}
int GcSuppliesClipScale(int team)
{
    if (!GcTeamBonus(team, GCB_SUPPLIES)) return 1;
    static int s_n = 0; if (s_n++ < 3) checkpointf("GALCON5 supplies: team %d weapon clips x 2", team);
    return 2;
}
float GcEnergyRestoreScale(int team)
{
    if (!GcTeamBonus(team, GCB_ENERGY)) return 1.0f;
    static int s_n = 0; if (s_n++ < 1) checkpointf("GALCON5 energy_boost: team %d energy restore x 3", team);
    return 3.0f;
}
bool GcSabotageHits(int vehicleTeam) { for (int t = 1; t <= 2; ++t) if (t != vehicleTeam && GcTeamBonus(t, GCB_SABOTAGE)) return true; return false; }

static void GcSabotageOnSpawn(size_t vi)
{
    if (vi >= g_vehicles.size()) return;
    VehicleState& v = g_vehicles[vi];
    if (!GcSabotageHits(v.team)) return;
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end()) return;
    const std::string& lb = dit->second.label;
    if (lb != "hover" && lb != "treaded" && lb != "commandhover" && lb != "walker" && lb != "commandwalker" && lb != "flyer" && lb != "commandflyer") return;
    v.hitPoints -= dit->second.maxHealth * 0.75f;
    if (g_placedForScripts && v.placedIndex < g_placedForScripts->size())
    {
        const Vector3 c = (*g_placedForScripts)[v.placedIndex].position;
        if (g_blastFlashes.size() >= MAX_BLAST_FLASHES) g_blastFlashes.erase(g_blastFlashes.begin());
        g_blastFlashes.push_back(BlastFlash{ Vector3(c.m_X, c.m_Y + 1.0f, c.m_Z), 6.0f, 0.0f, 0.8f, 1.0f, 0.6f, 0.25f });
    }
    checkpointf("GALCON5 sabotage: vehicle #%u \"%s\" (team %d) spawned at %.0f / %.0f", (unsigned)vi, v.cls.c_str(), v.team, v.hitPoints, dit->second.maxHealth);
}
static void GcSabotageFirstSpawns()
{
    bool any = false; for (int t = 1; t <= 2; ++t) if (GcTeamBonus(t, GCB_SABOTAGE)) any = true;
    if (!any) return;
    if (g_gcSabotageSeen.size() != g_vehicles.size()) g_gcSabotageSeen.assign(g_vehicles.size(), 0);
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        const VehicleState& v = g_vehicles[vi];
        if (!v.alive) { g_gcSabotageSeen[vi] = 0; continue; }
        if (g_gcSabotageSeen[vi] || v.team < 1 || v.team > 2) continue;
        g_gcSabotageSeen[vi] = 1;
        GcSabotageOnSpawn(vi);
    }
}
