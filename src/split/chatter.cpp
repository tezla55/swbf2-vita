#include <map>
#include "port_state.h"
bool g_beamCreditOld = false;
#include "chatter.h"
uint32_t g_teamHits[4] = {}; double g_teamDmg[4] = {}; std::map<std::string, uint32_t> g_hitsOnClass;

std::string g_playerClassName;
std::string g_playerLoadoutClass = "rep_inf_ep2_rifleman";
std::string AutotestForcedPlayerClass()
{
    static bool s_read = false;
    static std::string s_script;
    if (!s_read)
    {
        s_read = true;
        char b[256] = {};
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r"))
        { const size_t n = fread(b, 1, sizeof(b) - 1, f); s_script.assign(b, n); fclose(f); }
    }
    if (s_script.find("meleeradcls=") != std::string::npos)
    {
        const size_t p = s_script.find("meleeradcls=") + 12;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("animtrace=") != std::string::npos)
    {
        const size_t p = s_script.find("animtrace=") + 10;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("staminarun=") != std::string::npos)
    {
        const size_t p = s_script.find("staminarun=") + 11;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("spycloak=") != std::string::npos)
    {
        const size_t p = s_script.find("spycloak=") + 9;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("herodmg=") != std::string::npos)
    {
        const size_t p = s_script.find("herodmg=") + 8;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("heroff=") != std::string::npos)
    {
        const size_t p = s_script.find("heroff=") + 7;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("gcbcol=") != std::string::npos)
    {
        const size_t p = s_script.find("gcbcol=") + 7;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("herosprint=") != std::string::npos)
    {
        const size_t p = s_script.find("herosprint=") + 11;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("guidedtest") != std::string::npos) return "all_hero_chewbacca";
    if (s_script.find("guidedsteer") != std::string::npos) return "all_hero_chewbacca";
    if (s_script.find("offhandraw=") != std::string::npos)
    {
        const size_t p = s_script.find("offhandraw=") + 11; size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        if (e > p) return s_script.substr(p, e - p);
    }
    if (s_script.find("heroforce=") != std::string::npos)
    {
        if (s_script.find("heroforce=pull") != std::string::npos) return "rep_hero_aalya";
        if (s_script.find("heroforce=choke") != std::string::npos) return "imp_hero_darthvader";
        if (s_script.find("heroforce=lightning") != std::string::npos) return "imp_hero_emperor";
        if (s_script.find("heroforce=emperorchoke") != std::string::npos) return "imp_hero_emperor";
        return "all_hero_luke_jedi";
    }
    if (s_script.find("mauldmg=") != std::string::npos)
    {
        const size_t p = s_script.find("mauldmg=") + 8;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("playerhp=") != std::string::npos)
    {
        const size_t p = s_script.find("playerhp=") + 9;
        size_t e = p;
        while (e < s_script.size() && (isalnum((unsigned char)s_script[e]) || s_script[e] == '_')) ++e;
        const std::string cls = s_script.substr(p, e - p);
        if (!cls.empty()) return cls;
    }
    if (s_script.find("darkjet") != std::string::npos) return "imp_inf_dark_trooper";
    if (s_script.find("jet") != std::string::npos)
        for (const char* c : { "rep_inf_ep3_jettrooper", "rep_inf_ep2_jettrooper" })
            if (g_classBodyModel.count(c) && g_classBodyModel[c] != MODEL_LOAD_FAILED) return c;
    if (s_script.find("deka") != std::string::npos) return "cis_inf_droideka";
    return std::string();
}
float g_chatterClock = 0.0f, g_chatterQuietUntil = 0.0f;
int g_playerChatterStreak = 0;
int g_playerChatterTarget = -1;
static std::unordered_map<int, float> g_chatterNextOk;
bool g_damageHeadshot = false;
ChatterCtx ChatterTargetCtx(const std::string& targetCls, float speakerY, float targetY)
{
    ChatterCtx c;
    auto it = g_unitClassLoadout.find(targetCls);
    if (it != g_unitClassLoadout.end()) c.targetVoType = it->second.voUnitType;
    c.targetSniper = targetCls.find("sniper") != std::string::npos;
    c.targetAbove = targetY > speakerY + 4.0f;
    return c;
}
bool TryChatter(const std::string& speakerCls, const Vector3& at, const char* event, const ChatterCtx& ctx)
{
    if (g_chatterClock < g_chatterQuietUntil || !g_listenerValid) return false;
    auto lit = g_unitClassLoadout.find(speakerCls);
    if (lit == g_unitClassLoadout.end() || lit->second.voRows.empty()) return false;
    const UnitLoadout::VoRow* pick = nullptr; int bestScore = -1, ties = 0;
    for (const UnitLoadout::VoRow& r : lit->second.voRows)
    {
        if (r.event != event) continue;
        int score = 0; bool ok = true;
        for (const std::string& c : r.conds)
        {
            if (c.compare(0, 9, "VOUnitNum") == 0) { ok &= atoi(c.c_str() + 9) == ctx.targetVoType; score += 2; }
            else if (c == "IsSniper") { ok &= ctx.targetSniper; ++score; }
            else if (c == "Above") { ok &= ctx.targetAbove; ++score; }
            else ok = false;
            if (!ok) break;
        }
        if (!ok) continue;
        if (score > bestScore) { bestScore = score; pick = &r; ties = 1; }
        else if (score == bestScore && rand() % ++ties == 0) pick = &r;
    }
    if (pick == nullptr) return false;
    const int ci = VoGenFind(pick->cue);
    if (ci < 0) return false;
    const VoGenCue& c = kVoGenCues[ci];
    const float dx = at.m_X - g_listenerPos.m_X, dy = at.m_Y - g_listenerPos.m_Y, dz = at.m_Z - g_listenerPos.m_Z;
    const float d = sqrtf(dx * dx + dy * dy + dz * dz);
    float gain = c.gain;
    if (c.pos3d)
    {
        if (c.maxDist > 0.0f && d > c.maxDist) return false;
        if (d > c.minDist) gain *= c.minDist / (c.minDist + 3.0f * (d - c.minDist));
    }
    if (gain < 0.08f) return false;
    auto nx = g_chatterNextOk.find(ci);
    if (nx != g_chatterNextOk.end() && g_chatterClock < nx->second) return false;
    if (c.probability < 1.0f && (float)rand() / (float)RAND_MAX > c.probability) return false;
    if (!VoiceOverQueueIdle()) return false;
    RequestVoiceOver(pick->cue, gain);
    g_chatterNextOk[ci] = g_chatterClock + fmaxf(0.0f, c.interval + ((float)rand() / (float)RAND_MAX * 2.0f - 1.0f) * c.intervalDev);
    g_chatterQuietUntil = g_chatterClock + 4.0f;
    static int s_logN = 0;
    if (s_logN < 40) { ++s_logN; checkpointf("M491 chatter %s: \"%s\" says %s (target VOUnitType %d) gain %.2f at %.0f m", event, speakerCls.c_str(), pick->cue.c_str(), ctx.targetVoType, gain, d); }
    return true;
}
void UpdateBattleChatter(float dt, const std::vector<PlacedInstance>& placedRef)
{
    g_chatterClock += dt;
    static float s_scan = 0.0f;
    s_scan -= dt;
    if (s_scan > 0.0f) return;
    s_scan = 0.25f;
    for (ActiveOrdnance& o : g_activeOrdnance)
    {
        if (o.visualOnly || o.chatterWarned || o.weaponIndex < 0 || (size_t)o.weaponIndex >= g_weaponTable.size()) continue;
        const WeaponStats& w = g_weaponTable[(size_t)o.weaponIndex];
        const bool grenade = o.isThrown;
        if (!grenade && !w.hasExplosion) continue;
        int team = o.ownerTeam;
        if (team < 0) team = o.fromPlayer ? g_playerTeamForScripts
                           : (o.ownerAiIndex < g_aiUnits.size() && g_aiUnits[o.ownerAiIndex].placedIndex < placedRef.size())
                           ? placedRef[g_aiUnits[o.ownerAiIndex].placedIndex].team : -1;
        const float R = grenade ? 8.0f : 20.0f;
        for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
        {
            const AIUnitState& au = g_aiUnits[ui];
            if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
            const PlacedInstance& up = placedRef[au.placedIndex];
            if (up.team < 1 || up.inVehicle || (team >= 1 && !IsHostile(team, up.team))) continue;
            const float dx = up.position.m_X - o.pos.m_X, dy = up.position.m_Y + 1.0f - o.pos.m_Y, dz = up.position.m_Z - o.pos.m_Z;
            if (dx * dx + dy * dy + dz * dz > R * R) continue;
            if (!grenade && (o.vel.m_X * dx + o.vel.m_Y * dy + o.vel.m_Z * dz) <= 0.0f) continue;
            o.chatterWarned = true;
            TryChatter(up.unitClass, up.position, grenade ? "Grenade" : "MissileIncoming");
            break;
        }
    }
}
static void ChatterOnDeath(size_t victimAi, const std::vector<PlacedInstance>& placedRef)
{
    if (victimAi >= g_aiUnits.size() || g_aiUnits[victimAi].placedIndex >= placedRef.size()) return;
    const PlacedInstance& vp = placedRef[g_aiUnits[victimAi].placedIndex];
    if (g_damageByPlayer && IsHostile(g_playerTeamForScripts, vp.team))
    {
        ++g_playerChatterStreak;
        if (g_playerChatterStreak == 4 && TryChatter(g_playerLoadoutClass, g_listenerPos, "KillingSpree4")) return;
        if (g_playerChatterStreak == 8 && TryChatter(g_playerLoadoutClass, g_listenerPos, "KillingSpree8")) return;
    }
    if (g_damageByAi >= 0 && (size_t)g_damageByAi < g_aiUnits.size() && g_aiUnits[(size_t)g_damageByAi].placedIndex < placedRef.size())
    {
        AIUnitState& k = g_aiUnits[(size_t)g_damageByAi];
        const PlacedInstance& kp = placedRef[k.placedIndex];
        if (IsHostile(kp.team, vp.team))
        {
            ++k.killStreak;
            if (g_damageHeadshot && TryChatter(kp.unitClass, kp.position, "HeadshotKill")) return;
            if (k.killStreak == 4 && TryChatter(kp.unitClass, kp.position, "KillingSpree4")) return;
            if (k.killStreak == 8 && TryChatter(kp.unitClass, kp.position, "KillingSpree8")) return;
        }
    }
    float best = 12.0f * 12.0f; size_t who = SIZE_MAX;
    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        if (ui == victimAi || (int)ui == g_damageByAi) continue;
        const AIUnitState& au = g_aiUnits[ui];
        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& up = placedRef[au.placedIndex];
        if (up.team < 1 || up.inVehicle) continue;
        const float dx = up.position.m_X - vp.position.m_X, dz = up.position.m_Z - vp.position.m_Z;
        const float d2 = dx * dx + dz * dz;
        if (d2 < best) { best = d2; who = ui; }
    }
    if (who == SIZE_MAX) return;
    const PlacedInstance& wp = placedRef[g_aiUnits[who].placedIndex];
    TryChatter(wp.unitClass, wp.position, IsHostile(wp.team, vp.team) ? "NearbyEnemySlaughter" : "NearbyFriendlySlaughter");
}

void ApplyDamageToAIUnit(size_t aiUnitIndex, float damage, std::vector<PlacedInstance>& placedRef)
{
    if (damage <= 0.0f) return;
    AIUnitState& au = g_aiUnits[aiUnitIndex];
    if (au.placedIndex >= placedRef.size()) return;
    if (placedRef[au.placedIndex].team < 0) return;
    if (g_damageByPlayer || g_damageByAi >= 0)
    {
        au.agentHitBy = g_damageByPlayer ? -1 : g_damageByAi;
        au.agentHitT = g_aiClock;
        if (g_damageByPlayer) { au.agentHitX = g_listenerPos.m_X; au.agentHitZ = g_listenerPos.m_Z; }
        else if ((size_t)g_damageByAi < g_aiUnits.size() && g_aiUnits[(size_t)g_damageByAi].placedIndex < placedRef.size())
        {
            const PlacedInstance& ap = placedRef[g_aiUnits[(size_t)g_damageByAi].placedIndex];
            au.agentHitX = ap.position.m_X; au.agentHitZ = ap.position.m_Z;
        }
    }
    if (placedRef[au.placedIndex].unitClass.find("wampa") != std::string::npos)
    {
        static std::map<std::string, std::pair<int, float>> s_tot; static float s_next = 60.0f;
        auto& e = s_tot[g_damageSource ? g_damageSource : "-"]; ++e.first; e.second += damage;
        if (MissionClockSec() >= s_next)
        {
            s_next = MissionClockSec() + 60.0f;
            for (const auto& kv : s_tot) checkpointf("HUNTDMG t=%.0f %s hits %d dmg %.0f", MissionClockSec(), kv.first.c_str(), kv.second.first, kv.second.second);
        }
    }
    {
        const bool byPlayer = g_damageByPlayer || (g_damageSource != nullptr && strncmp(g_damageSource, "player", 6) == 0);
        if (byPlayer && (int)aiUnitIndex != g_playerChatterTarget)
        {
            g_playerChatterTarget = (int)aiUnitIndex;
            TryChatter(g_playerLoadoutClass, g_listenerPos, "AcquiredTarget");
        }
    }
    if (g_damageByPlayer || (g_damageSource != nullptr && strncmp(g_damageSource, "player", 6) == 0))
        AiOnDamagedByPlayer(aiUnitIndex, placedRef);
    else if (!(g_fightOff & 64) && g_damageByAi >= 0 && (size_t)g_damageByAi < g_aiUnits.size() && (size_t)g_damageByAi != aiUnitIndex && !au.haveCachedTarget && au.vehicle < 0)
    {
        const AIUnitState& at = g_aiUnits[(size_t)g_damageByAi];
        if (at.placedIndex < placedRef.size())
        {
            const PlacedInstance& ap = placedRef[at.placedIndex]; const PlacedInstance& vp = placedRef[au.placedIndex];
            const float dx = ap.position.m_X - vp.position.m_X, dz = ap.position.m_Z - vp.position.m_Z;
            const float view = (1.0f * 20.0f + 30.0f) * g_aiViewMultiplierLua;
            if (IsHostile(vp.team, ap.team) && dx * dx + dz * dz < view * view && dx * dx + dz * dz > 15.0f * 15.0f)
            { au.noiseSec = 10.0f; au.noiseX = ap.position.m_X; au.noiseZ = ap.position.m_Z; au.noiseStop = 15.0f; au.lookSec = 0.0f; ++au.noiseSerial; }
        }
    }
    if (au.defenseBuffTimer > 0.0f) damage *= au.defenseBuffMult;
    if (g_damageByPlayer) damage *= g_playerOffenseMult;
    else if (g_damageByAi >= 0 && (size_t)g_damageByAi < g_aiUnits.size() && g_aiUnits[(size_t)g_damageByAi].offenseBuffTimer > 0.0f)
        damage *= g_aiUnits[(size_t)g_damageByAi].offenseBuffMult;
    if (au.shieldRaised && au.shieldPool > 0.0f)
    {
        const float absorbed = (damage < au.shieldPool) ? damage : au.shieldPool;
        au.shieldPool -= absorbed;
        damage -= absorbed;
        if (au.shieldPool <= 0.0f) { au.shieldPool = 0.0f; au.shieldRaised = false; }
        if (damage <= 0.0f) return;
    }
    if (au.life != AI_LIFE_ALIVE) return;
    if (g_heroFfDbg)
    {
        int atkTeam = -1;
        if (g_damageByPlayer || g_damageByAi == -1) atkTeam = g_playerTeamForScripts;
        else if (g_damageByAi >= 0 && (size_t)g_damageByAi < g_aiUnits.size()
                 && g_aiUnits[(size_t)g_damageByAi].placedIndex < placedRef.size())
            atkTeam = placedRef[g_aiUnits[(size_t)g_damageByAi].placedIndex].team;
        const int victimTeam = placedRef[au.placedIndex].team;
        if (atkTeam >= 1 && victimTeam >= 1 && !IsHostile(atkTeam, victimTeam))
        {
            static int s_hits = 0; static float s_dmg = 0.0f; static float s_next = 60.0f;
            ++s_hits; s_dmg += damage;
            checkpointf("HEROFF friendly hit: team %d -> AI %u (team %d \"%s\") %.0f dmg (hp %.0f/%.0f, source \"%s\")",
                        atkTeam, (unsigned)aiUnitIndex, victimTeam, placedRef[au.placedIndex].unitClass.c_str(),
                        damage, au.health, au.maxHealth, g_damageSource ? g_damageSource : "-");
            if (MissionClockSec() >= s_next)
            {
                checkpointf("HEROFF t=%.0f friendly hits %d damage %.0f", MissionClockSec(), s_hits, s_dmg);
                s_next = MissionClockSec() + 60.0f;
            }
        }
    }
    au.advanceSec = 0.0f;
    if (g_damageByAi >= 0 && (size_t)g_damageByAi < g_aiUnits.size())
    { const int at = g_aiUnits[(size_t)g_damageByAi].homeTeam; if (at >= 1 && at <= 3) { ++g_teamHits[at]; g_teamDmg[at] += damage; } 
      if (au.placedIndex < placedRef.size()) ++g_hitsOnClass[placedRef[au.placedIndex].unitClass]; }
    au.health -= damage;
    checkpointf("MILESTONE 71 - AI unit took %.1f real damage - health %.1f/%.1f",
        damage, au.health, au.maxHealth);
    if (g_damageByAi >= -1)
    {
        const int st = (g_damageByAi == -1) ? g_playerTeamForScripts
                     : ((size_t)g_damageByAi < g_aiUnits.size() && g_aiUnits[(size_t)g_damageByAi].placedIndex < placedRef.size())
                     ? placedRef[g_aiUnits[(size_t)g_damageByAi].placedIndex].team : -1;
        const PlacedInstance& vp = placedRef[au.placedIndex];
        if (st >= 1 && st == vp.team && au.health > 0.0f) TryChatter(vp.unitClass, vp.position, "FriendlyFire");
    }
    if (au.health <= 0.0f)
    {
        au.health = 0.0f;
        ChatterOnDeath(aiUnitIndex, placedRef);
        HandleAIUnitDeath(aiUnitIndex, placedRef);
    }
    else
    {
        const int team = placedRef[au.placedIndex].team;
        if (team >= 1)
        {
            const Vector3& pos = placedRef[au.placedIndex].position;
            const float dx = pos.m_X - g_playerBlastPos.m_X, dz = pos.m_Z - g_playerBlastPos.m_Z;
            const float dist = sqrtf(dx * dx + dz * dz);
            const float kMinDist = 10.0f, kMaxDist = 50.0f, kRollOff = 3.0f;
            if (dist < kMaxDist)
            {
                const float gain = (dist <= kMinDist) ? 1.0f : kMinDist / (kMinDist + kRollOff * (dist - kMinDist));
                PlayTroopVoice(ClassPainVoice(placedRef[au.placedIndex].unitClass, team, false), AI_VOICE_OWNER_BASE + (int)aiUnitIndex, gain, VOICE_HURT);
            }
        }
    }
}

bool FireRayHitAIUnit(const Vector3& origin, const Vector3& dir, float maxRange,
    std::vector<PlacedInstance>& placedRef, size_t& outAIUnitIndex, float& outHitDist, bool& outHeadshot,
    size_t skipAIUnitIndex)
{
    outHitDist = maxRange;
    bool hitAnything = false;
    const float HIT_RADIUS = 0.4f;
    const float HIT_TOP_Y = 1.85f;

    const float DROIDEKA_HIT_RADIUS = 1.14f;
    const float DROIDEKA_HIT_BOTTOM_Y = 0.0f;
    const float DROIDEKA_HIT_TOP_Y = 2.09f;

    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        if (ui == skipAIUnitIndex) continue;
        const AIUnitState& au = g_aiUnits[ui];
        if (au.life != AI_LIFE_ALIVE) continue;
        if (au.placedIndex >= placedRef.size()) continue;
        const PlacedInstance& pi = placedRef[au.placedIndex];
        if (pi.team < 0) continue;
        if (au.life != AI_LIFE_ALIVE) continue;
        if (pi.inVehicle && !pi.riderExposed) continue;

        const float unitRadius = pi.isDroideka ? DROIDEKA_HIT_RADIUS : HIT_RADIUS;
        const float unitBottomY = pi.isDroideka ? DROIDEKA_HIT_BOTTOM_Y : 0.0f;
        const float crouchDrop = (!pi.isDroideka && au.currentPose == AIPOSE_CROUCH) ? 0.3f : 0.0f;
        const float unitTopY = (pi.isDroideka ? DROIDEKA_HIT_TOP_Y : HIT_TOP_Y) - crouchDrop;
        float ox = origin.m_X - pi.position.m_X, oz = origin.m_Z - pi.position.m_Z;
        float a = dir.m_X * dir.m_X + dir.m_Z * dir.m_Z;
        if (a < 0.0000001f) continue;
        float b = 2.0f * (ox * dir.m_X + oz * dir.m_Z);
        float c = ox * ox + oz * oz - unitRadius * unitRadius;
        float disc = b * b - 4.0f * a * c;
        if (disc < 0.0f) continue;

        float sqrtDisc = sqrtf(disc);
        float t0 = (-b - sqrtDisc) / (2.0f * a);
        float t1 = (-b + sqrtDisc) / (2.0f * a);
        float t = (t0 >= 0.0f) ? t0 : t1;
        if (t < 0.0f || t > outHitDist) continue;

        float hitY = origin.m_Y + t * dir.m_Y;
        float relY = hitY - pi.position.m_Y;
        if (relY < unitBottomY || relY > unitTopY) continue;

        outHitDist = t;
        outAIUnitIndex = ui;
        outHeadshot = (relY >= HIT_HEAD_MIN_Y - crouchDrop);
        hitAnything = true;
    }
    return hitAnything;
}

bool FireRayHitPlayer(const Vector3& origin, const Vector3& dir, float maxRange,
    const Vector3& playerPos, float& outHitDist, bool& outHeadshot)
{
    if (g_playerVehicle >= 0) return false;
    const float HIT_RADIUS = 0.4f;
    const float HIT_TOP_Y = 1.85f;

    float ox = origin.m_X - playerPos.m_X, oz = origin.m_Z - playerPos.m_Z;
    float a = dir.m_X * dir.m_X + dir.m_Z * dir.m_Z;
    if (a < 0.0000001f) return false;
    float b = 2.0f * (ox * dir.m_X + oz * dir.m_Z);
    float c = ox * ox + oz * oz - HIT_RADIUS * HIT_RADIUS;
    float disc = b * b - 4.0f * a * c;
    if (disc < 0.0f) return false;

    float sqrtDisc = sqrtf(disc);
    float t0 = (-b - sqrtDisc) / (2.0f * a);
    float t1 = (-b + sqrtDisc) / (2.0f * a);
    float t = (t0 >= 0.0f) ? t0 : t1;
    if (t < 0.0f || t > maxRange) return false;

    float hitY = origin.m_Y + t * dir.m_Y;
    float relY = hitY - playerPos.m_Y;
    if (relY < 0.0f || relY > HIT_TOP_Y) return false;

    outHitDist = t;
    outHeadshot = (relY >= HIT_HEAD_MIN_Y);
    return true;
}

std::vector<std::array<float, 8>> g_boltImpactLights;
std::vector<ActiveTracer> g_activeTracers;
std::vector<MuzzleFlashDraw> g_flashDraws;
float g_playerFlashEnd = -1.0f; Vector3 g_playerFlashDir(0.0f, 0.0f, 1.0f);
float g_flashClock = 0.0f;
void QueueMuzzleFlash(const WeaponStats& w, float flashEnd, const Vector3& tip, const Vector3& dir)
{
    if (w.flashRadius <= 0.0f || w.flashLength <= 0.0f) return;
    const float t = (flashEnd - g_flashClock) / w.flashLength;
    if (t <= 0.0f) return;
    const float A = w.flashColor[3] / 255.0f;
    g_flashDraws.push_back({ tip, dir, w.flashRadius, w.flashColor[0] / 255.0f, w.flashColor[1] / 255.0f, w.flashColor[2] / 255.0f,
                             fminf(A, 2.0f * A * t) });
}

bool g_aibeamDbg = false;
bool g_beamOneShotDbg = false;

std::vector<ActiveBeam> g_beams;
Vector3 g_beamLastFired(0.0f, 0.0f, 0.0f);

static void ApplyBeamDamageFrame(ActiveBeam& bm, float step, std::vector<PlacedInstance>& placedRef)
{
    if (bm.dps <= 0.0f || step <= 0.0f) return;
    if (g_beamOneShotDbg && bm.age > 0.0f) return;
    const float dmg = (g_beamOneShotDbg && bm.dps > 0.0f) ? (bm.dps * bm.life) : (bm.dps * step);
    const bool byP = bm.byPlayer;
    size_t bAi = SIZE_MAX; float bAiD = bm.range; bool bHead = false;
    const bool bHitAI = FireRayHitAIUnit(bm.origin, bm.dir, bm.range, placedRef, bAi, bAiD, bHead, SIZE_MAX);
    for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
    {
        if (ui == bAi || g_aiUnits[ui].life != AI_LIFE_ALIVE || g_aiUnits[ui].placedIndex >= placedRef.size()) continue;
        const PlacedInstance& up = placedRef[g_aiUnits[ui].placedIndex];
        if (up.inVehicle || up.team < 0) continue;
        const float cx = up.position.m_X - bm.origin.m_X, cy = up.position.m_Y + 1.0f - bm.origin.m_Y, cz = up.position.m_Z - bm.origin.m_Z;
        const float t = cx * bm.dir.m_X + cy * bm.dir.m_Y + cz * bm.dir.m_Z;
        if (t < 0.0f || t > bm.range) continue;
        const float px = cx - bm.dir.m_X * t, py = cy - bm.dir.m_Y * t, pz = cz - bm.dir.m_Z * t;
        if (px * px + py * py + pz * pz > 0.36f) continue;
        const float before = g_aiUnits[ui].health;
        g_damageSource = byP ? "player vehicle beam" : "vehicle beam";
        ApplyDamageToAIUnit(ui, dmg, placedRef);
        g_damageSource = nullptr;
        bm.dealt += fmaxf(0.0f, before - g_aiUnits[ui].health); ++bm.hits;
        if (g_aibeamDbg && bm.logs < 12)
        { ++bm.logs; checkpointf("HAILFIRE aibeam beam frame: soldier %u at %.1f m: %.1f damage, health %.0f -> %.0f (age %.2f s)",
                                 (unsigned)ui, t, dmg, before, g_aiUnits[ui].health, bm.age); }
    }
    if (bHitAI)
    {
        if (byP && g_aiUnits[bAi].placedIndex < placedRef.size()) PlayerHitMarker(placedRef[g_aiUnits[bAi].placedIndex].team, bHead);
        const float before = g_aiUnits[bAi].health;
        g_damageSource = byP ? "player vehicle beam" : "vehicle beam";
        ApplyDamageToAIUnit(bAi, dmg, placedRef);
        g_damageSource = nullptr;
        bm.dealt += fmaxf(0.0f, before - g_aiUnits[bAi].health); ++bm.hits;
        if (g_aibeamDbg && bm.logs < 12)
        { ++bm.logs; checkpointf("HAILFIRE aibeam beam frame: soldier %u at %.1f m: %.1f damage, health %.0f -> %.0f (age %.2f s)",
                                 (unsigned)bAi, bAiD, dmg, before, g_aiUnits[bAi].health, bm.age); }
    }
    else if (bm.hitPlaced != SIZE_MAX)
    {
        if (g_laatBallDbg && byP && bm.logs == 0 && bm.hitPlaced < placedRef.size())
        {
            ++bm.logs;
            const PlacedInstance& hpi = placedRef[bm.hitPlaced];
            checkpointf("LAATBALL beam \"%s\": first frame hits placed #%d \"%s\" (%s) at %.1f m | vehicle %d | dmg/frame %.0f x bldg %.2f",
                        bm.weapon, (int)bm.hitPlaced, hpi.instName.c_str(), hpi.worldClass.c_str(), bm.range, bm.hitVehicle, dmg, bm.buildingScale);
        }
        bool beamConsumed = false;
        if (!g_laatBallOldDbg)
        {
            int sysTeam = 0;
            const bool sysHit = SpaceSystemDamageHit(bm.hitPlaced, dmg * bm.buildingScale, bm.ownerTeam, bm.weapon, &sysTeam, byP);
            if (sysHit)
            {
                if (byP) PlayerHitMarker(sysTeam, false);
                bm.dealt += dmg * bm.buildingScale; ++bm.hits; beamConsumed = true;
            }
        }
        if (!beamConsumed && bm.hitVehicle >= 0)
        {
            if (g_vehicles[(size_t)bm.hitVehicle].team != bm.ownerTeam)
            {
                if (byP) PlayerHitMarker(g_vehicles[(size_t)bm.hitVehicle].team, false);
                const float before = g_vehicles[(size_t)bm.hitVehicle].hitPoints;
                g_vehicleShooter = byP ? -1 : (g_beamCreditOld ? -2 : bm.ownerAi);
                ApplyDamageToVehicle((size_t)bm.hitVehicle, dmg * bm.vehicleScale, placedRef, bm.weapon);
                g_vehicleShooter = -2;
                bm.dealt += fmaxf(0.0f, before - g_vehicles[(size_t)bm.hitVehicle].hitPoints); ++bm.hits;
                beamConsumed = true;
            }
        }
        if (!beamConsumed && DirectHitStation(bm.hitPlaced, dmg, bm.buildingScale, placedRef, bm.weapon))
        {
            if (byP) PlayerHitMarker(0, false);
            bm.dealt += dmg; ++bm.hits;
            beamConsumed = true;
        }
        if (!beamConsumed && !g_laatBallOldDbg
            && SpaceBuildingDamageHit(bm.hitPlaced, dmg * bm.buildingScale, bm.ownerTeam, bm.weapon, byP))
        {
            if (byP) PlayerHitMarker(0, false);
            bm.dealt += dmg * bm.buildingScale; ++bm.hits;
            if (g_laatBallDbg && byP && bm.hits == 1 && bm.hitPlaced < placedRef.size())
                checkpointf("LAATBALL beam \"%s\": BUILDING hit \"%s\" for %.0f x bldg %.2f", bm.weapon,
                            placedRef[bm.hitPlaced].instName.c_str(), dmg, bm.buildingScale);
        }
    }
    if (!byP && g_playerAliveForAI && g_playerBlastPosValid && g_playerTeamForScripts >= 1 && IsHostile(bm.ownerTeam, g_playerTeamForScripts))
    {
        float pbd = bm.range; bool pHead = false;
        if (FireRayHitPlayer(bm.origin, bm.dir, bm.range, g_playerBlastPos, pbd, pHead))
        {
            const float pdmg = ApplyHitLocation(dmg, pHead, byP);
            g_playerBlastDamagePending += pdmg;
            NoteAttackerHint(-1, bm.origin);
            bm.dealt += pdmg; ++bm.hits;
            if (g_aibeamDbg && bm.logs < 12)
            { ++bm.logs; checkpointf("HAILFIRE aibeam beam frame: player at %.1f m: %.1f damage, %.0f pending (age %.2f s)",
                                     pbd, pdmg, g_playerBlastDamagePending, bm.age); }
        }
    }
}

void AdvanceActiveTracers(float deltaSec, std::vector<PlacedInstance>& placedRef)
{
    for (size_t bi = 0; bi < g_beams.size(); )
    {
        ActiveBeam& bm = g_beams[bi];
        if (!UiPausesGame())
        {
            ApplyBeamDamageFrame(bm, fminf(deltaSec, fmaxf(0.0f, bm.life - bm.age)), placedRef);
            bm.age += deltaSec;
        }
        if (bm.age >= bm.life)
        {
            if (bm.dealt > 0.0f)
                checkpointf("M551 HAILFIRE beam \"%s\" from vehicle #%d: %.0f damage in %d hit(s) over %.2f s",
                            bm.weapon, bm.ownerVehicle, bm.dealt, bm.hits, bm.age);
            g_beams.erase(g_beams.begin() + (long)bi);
        }
        else ++bi;
    }
    for (size_t ti = 0; ti < g_activeTracers.size(); )
    {
        ActiveTracer& tr = g_activeTracers[ti];
        tr.prevElapsed = tr.elapsed;
        tr.elapsed += UiPausesGame() ? 0.0f : deltaSec;
        const float vel = tr.isRocket ? REAL_BOLT_VELOCITY : tr.vel;
        const float travelTime = tr.totalDist / vel;
        if (tr.elapsed >= travelTime && !tr.impactDone)
        {
            if (!tr.impactFx.empty() && !tr.isRocket)
                SpawnEffect(tr.impactFx, Vector3(tr.origin.m_X + tr.dir.m_X * tr.totalDist, tr.origin.m_Y + tr.dir.m_Y * tr.totalDist,
                                                 tr.origin.m_Z + tr.dir.m_Z * tr.totalDist),  16);
            if (tr.impactSnd >= 0 && !tr.isRocket && g_listenerValid)
            {
                const float ix = tr.origin.m_X + tr.dir.m_X * tr.totalDist - g_listenerPos.m_X, iy = tr.origin.m_Y + tr.dir.m_Y * tr.totalDist - g_listenerPos.m_Y,
                            iz = tr.origin.m_Z + tr.dir.m_Z * tr.totalDist - g_listenerPos.m_Z;
                static uint32_t s_impN = 0, s_impPlayed = 0; ++s_impN;
                const float impD = sqrtf(ix * ix + iy * iy + iz * iz);
                const bool impPlayed = PlayExplosionSound(tr.impactSnd, impD);
                if (impPlayed) ++s_impPlayed;
                if ((s_impN & (s_impN - 1)) == 0 && s_impN >= 64) checkpointf("SOUNDPASS bolt impacts: %u, sound played %u (rest past MaxDistance 60 m)", s_impN, s_impPlayed);
                if (g_hitVehSndDbg && tr.hitSurf >= 0)
                {
                    static uint32_t s_sfN[6] = {}, s_sfPlayed[6] = {};
                    ++s_sfN[tr.hitSurf]; if (impPlayed) ++s_sfPlayed[tr.hitSurf];
                    uint32_t sfTot = 0; for (int k = 0; k < 6; ++k) sfTot += s_sfN[k];
                    if (sfTot >= 64 && (sfTot & (sfTot - 1)) == 0)
                        checkpointf("HITMETAL impacts %u: terrain %u/%u static %u/%u vehicle %u/%u soldier %u/%u ordnance %u/%u expire %u/%u (played/total) | last \"%s\" on surf %d",
                                    sfTot, s_sfPlayed[1], s_sfN[1], s_sfPlayed[2], s_sfN[2], s_sfPlayed[3], s_sfN[3],
                                    s_sfPlayed[4], s_sfN[4], s_sfPlayed[5], s_sfN[5], s_sfPlayed[0], s_sfN[0],
                                    kExpSoundDefs[tr.impactSnd].name, tr.hitSurf);
                }
                if (g_hitVehSndDbg && tr.hitVeh >= 0)
                {
                    static uint32_t s_vN = 0, s_vPlayed = 0; ++s_vN; if (impPlayed) ++s_vPlayed;
                    checkpointf("HITSND vehicle hit #%u: \"%s\" -> veh #%d \"%s\" at %.1f m from the camera | CollisionSound \"%s\" played %d (%u of %u vehicle hits played)",
                                s_vN, kExpSoundDefs[tr.impactSnd].name, tr.hitVeh,
                                ((size_t)tr.hitVeh < g_vehicles.size() ? g_vehicles[(size_t)tr.hitVeh].cls.c_str() : "?"),
                                impD, kExpSoundDefs[tr.impactSnd].name, (int)impPlayed, s_vPlayed, s_vN);
                }
            }
            else if (g_hitVehSndDbg && tr.hitVeh >= 0)
            {
                static uint32_t s_vN0 = 0; ++s_vN0;
                if (s_vN0 <= 20 || (s_vN0 & (s_vN0 - 1)) == 0)
                    checkpointf("HITSND vehicle hit #%u: veh #%d \"%s\" | NO sound attempted (CollisionSound def %d, rocket %d, listener %d)",
                                s_vN0, tr.hitVeh, ((size_t)tr.hitVeh < g_vehicles.size() ? g_vehicles[(size_t)tr.hitVeh].cls.c_str() : "?"),
                                tr.impactSnd, (int)tr.isRocket, (int)g_listenerValid);
            }
            tr.impactDone = true;
            if (!tr.isRocket && tr.lightR > 0.0f && g_boltImpactLights.size() < 16)
            {
                const Vector3 hit(tr.origin.m_X + tr.dir.m_X * tr.totalDist, tr.origin.m_Y + tr.dir.m_Y * tr.totalDist, tr.origin.m_Z + tr.dir.m_Z * tr.totalDist);
                Vector3 nrm(-tr.dir.m_X, -tr.dir.m_Y, -tr.dir.m_Z);
                float gy = 0.0f; Vector3 gn; uint32_t hint = 0;
                if (g_rscTerrain && GetTerrainHeightAt(*g_rscTerrain, hit.m_X, hit.m_Z, gy, gn, hint) && fabsf(hit.m_Y - gy) < 0.25f) nrm = gn;
                const float t = tr.fadeLight ? fminf(1.0f, tr.elapsed / fmaxf(0.01f, tr.life)) : 0.0f;
                std::array<float, 8> L = { hit.m_X + 0.5f * nrm.m_X, hit.m_Y + 0.5f * nrm.m_Y, hit.m_Z + 0.5f * nrm.m_Z, tr.lightR, 0, 0, 0, 1.0f };
                for (int k = 0; k < 3; ++k) L[4 + k] = tr.light[k] + (tr.endLight[k] - tr.light[k]) * t;
                const float al = tr.lightA + (tr.endLightA - tr.lightA) * t;
                L[7] = al > 0.0f ? 1.0f / al : 1.0f;
                g_boltImpactLights.push_back(L);
            }
        }
        bool gone;
        if (tr.isRocket) gone = tr.elapsed >= travelTime;
        else
        {
            if (tr.impactDone && !UiPausesGame())
            {
                ++tr.postHit;
                if (tr.fadeOut > 0.0f && tr.postHit > 0) tr.fade -= deltaSec / tr.fadeOut;
            }
            gone = tr.impactDone && (tr.fadeOut > 0.0f ? tr.fade <= 0.0f : tr.postHit >= 2);
        }
        if (gone)
        {
            g_activeTracers.erase(g_activeTracers.begin() + (long)ti);
        }
        else ++ti;
    }
    UpdateBoltHums();
}

void AddActiveTracer(const Vector3& origin, const Vector3& dir, float totalDist, float r, float g, float b, GLuint texId, bool isRocket,
                            const std::string& impactFx)
{
    if (g_activeTracers.size() >= MAX_ACTIVE_TRACERS)
    {
        size_t far = 0; float farD = -1.0f;
        for (size_t k = 0; k < g_activeTracers.size(); ++k)
        {
            const ActiveTracer& t = g_activeTracers[k];
            const float d = fminf(t.elapsed * t.vel, t.totalDist);
            const float hx = t.origin.m_X + t.dir.m_X * d - g_listenerPos.m_X, hy = t.origin.m_Y + t.dir.m_Y * d - g_listenerPos.m_Y,
                        hz = t.origin.m_Z + t.dir.m_Z * d - g_listenerPos.m_Z;
            const float dd = hx * hx + hy * hy + hz * hz;
            if (dd > farD) { farD = dd; far = k; }
        }
        g_activeTracers.erase(g_activeTracers.begin() + (long)far);
    }
    g_activeTracers.push_back(ActiveTracer{ origin, dir, totalDist, 0.0f, r, g, b, texId, isRocket, false, impactFx });
    static uint32_t s_serial = 0;
    g_activeTracers.back().serial = ++s_serial;
    if (s_serial == 0) g_activeTracers.back().serial = s_serial = 1;
}
void CutTracerBySerial(uint32_t serial, const Vector3& at)
{
    for (ActiveTracer& t : g_activeTracers)
        if (t.serial == serial)
        {
            const float dx = at.m_X - t.origin.m_X, dy = at.m_Y - t.origin.m_Y, dz = at.m_Z - t.origin.m_Z;
            t.totalDist = fminf(t.totalDist, sqrtf(dx * dx + dy * dy + dz * dz));
            return;
        }
}
void SetNewestTracerShape(const WeaponStats& w)
{
    if (g_activeTracers.empty()) return;
    ActiveTracer& tr = g_activeTracers.back();
    tr.impactSnd = w.ordCollisionSnd;
    if (w.boltVelocity > 0.1f) tr.vel = w.boltVelocity;
    if (w.laserLength > 0.01f) tr.len = w.laserLength;
    if (w.laserWidth > 0.001f) tr.wid = w.laserWidth;
    tr.fadeOut = w.fadeOutTime;
    tr.hum = w.ordHum;
    tr.humPitch = (w.ordHum == 2 ? 0.8f : 1.0f) * (1.0f + (((float)rand() / (float)RAND_MAX) * 2.0f - 1.0f) * 0.15f);
    if (w.ordLightRadius > 0.0f && w.ordLightColor[3] > 0.0f)
    {
        tr.lightR = w.ordLightRadius;
        const float a = w.ordLightColor[3] / 255.0f, ea = w.ordEndLightColor[3] / 255.0f;
        for (int k = 0; k < 3; ++k) { tr.light[k] = w.ordLightColor[k] / 255.0f * a; tr.endLight[k] = w.ordEndLightColor[k] / 255.0f * ea; }
        tr.lightA = a; tr.endLightA = ea;
        tr.fadeLight = w.ordFadeLightColor;
        if (w.ordLifeSpan > 0.01f) tr.life = w.ordLifeSpan;
    }
}
