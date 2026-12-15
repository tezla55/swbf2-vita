
struct LoadedSoundClip
{
    std::vector<int16_t> pcm;
    uint32_t sampleRate = 44100;
};
static std::vector<LoadedSoundClip> g_soundClips;
int g_ordHumClip[2][2] = { { -1, -1 }, { -1, -1 } };
std::map<std::string, int> g_soundClipIndexByName;

float EvalGraph(const EngineGraph& g, float x)
{
    if (g.n <= 0) return 1.0f;
    if (x <= g.x[0]) return g.y[0];
    for (int i = 1; i < g.n; ++i)
        if (x <= g.x[i]) { const float t = (x - g.x[i - 1]) / fmaxf(1e-4f, g.x[i] - g.x[i - 1]); return g.y[i - 1] + (g.y[i] - g.y[i - 1]) * t; }
    return g.y[g.n - 1];
}
extern const EngineGraph kTurnOnGain  = { 2, { 0.0f, 1.5f }, { 0.0f, 1.0f } };
extern const EngineGraph kTurnOnPitch = { 2, { 0.0f, 3.0f }, { 0.5f, 1.0f } };
extern const EngineGraph kTurnOffGain = { 2, { 0.0f, 3.0f }, { 1.0f, 0.0f } };
extern const EngineGraph kTurnOffPitch = { 3, { 0.0f, 2.0f, 3.0f }, { 1.0f, 0.6f, 0.3f } };
#include "engine_sounds_gen.h"
bool g_flySoundDbg = false;
bool g_flySoundOldDbg = false;
bool g_cueDistOldDbg = false;

#include "fire_sounds_gen.h"
#include "glyphs_gen.h"
#include "console_data_gen.h"
#include "reload_sounds_gen.h"
static std::set<std::string> g_fireSoundGenOnly;
static const std::map<std::string, std::string> g_realFireClipByWeapon = []{ std::map<std::string, std::string> m = {
    { "imp_weap_inf_rifle",            "wpn_imp_blaster_fire" },
    { "imp_weap_inf_pistol",           "wpn_imp_pistol_fire" },
    { "imp_weap_inf_rocket_launcher",  "wpn_all_torpLauncher_fire" },
    { "imp_weap_inf_wrist_rocket",     "wpn_all_torpLauncher_fire" },
    { "imp_weap_inf_shotgun",          "com_weap_shotgun_fire" },
    { "imp_weap_inf_sniper_rifle",     "wep_All_sniper_01" },
    { "imp_weap_inf_sonic_blaster",    "wpn_cis_sonicblaster_fire" },
    { "imp_weap_inf_commando_pistol",  "com_cpistol_fire" },
    { "imp_weap_inf_arccaster",        "force_lightning_fire01" },
    { "imp_weap_inf_mortar_launcher",  "com_mortar_launcher_fire" },
    { "all_weap_inf_rifle",            "wpn_all_blaster_fire" },
    { "all_weap_inf_pistol",           "wpn_all_pistol_fire" },
    { "all_weap_inf_rocket_launcher",  "wpn_all_torpLauncher_fire" },
    { "all_weap_inf_shotgun",          "com_weap_shotgun_fire" },
    { "all_weap_inf_sniper_rifle",     "wep_All_sniper_01" },
    { "all_weap_inf_commando_pistol",  "com_cpistol_fire" },
    { "all_weap_inf_bowcaster",        "wpn_all_bowcaster_fire" },
    { "all_weap_inf_incinerator",   "rep_inf_jetpack" },
    { "all_weap_inf_mortar_launcher",  "com_mortar_launcher_fire" },
    { "rep_weap_hover_fightertank_cannon",  "wpn_IFT_blaster_fire" },
    { "rep_weap_hover_fightertank_missile", "wpn_IFT_missile_fire" },
    { "cis_weap_hover_stap_cannon",         "wpn_stap_blaster_fire" },
    { "cis_weap_tread_hailfire_missile",    "wpn_hailfire_missile_fire" },
    { "rep_weap_hover_fightertank_laser",  "wpn_gunship_laser_fire" },
    { "tur_weap_geoturret",                "wpn_cis_sonicblaster_fire" },
    { "tur_weap_recoilless_rifle",         "wpn_IFT_blaster_fire" },
    { "geo_weap_inf_blunderbuss",          "wpn_cis_sonicblaster_fire" },
    { "cis_weap_walk_spider_beam",         "wpn_spderWalker_laser_fire" },
    { "rep_weap_walk_atte_laser",          "wpn_ATTE_frontBlaster_fire" },
    { "rep_weap_walk_atte_recoilless",     "wpn_ATTE_trtBlaster_fire" },
    { "rep_weap_walk_atte_turret_cannon",  "wpn_ATTE_trtBlaster_fire" },
    { "rep_weap_inf_rifle",           "wpn_rep_blaster_fire" },
    { "rep_weap_inf_pistol",          "wpn_rep_pistol_fire" },
    { "rep_weap_inf_rocket_launcher", "wpn_cis_rcktlauncher_fire" },
    { "cis_weap_inf_rifle",           "wpn_cis_blaster_fire" },
    { "cis_weap_inf_pistol",          "wpn_cis_pistol_fire" },
    { "cis_weap_inf_wrist_blaster",   "wpn_cis_blaster_fire" },

    { "cis_weap_inf_bulldog",           "bulldog_fire" },
    { "cis_weap_inf_commando_pistol",   "com_cpistol_fire" },
    { "cis_weap_inf_rocket_launcher",   "wpn_cis_rcktlauncher_fire" },
    { "cis_weap_inf_shotgun",           "com_weap_shotgun_fire" },
    { "cis_weap_inf_sniper_rifle",      "wep_All_sniper_01" },
    { "cis_weap_inf_repeater",          "wpn_droideka_blaster_fire" },
    { "cis_weap_inf_wrist_rocket",      "wpn_cis_rcktlauncher_fire" },
    { "cis_weap_inf_wrist_trishot",     "com_weap_triburst_fire" },
    { "cis_weap_inf_mortar_launcher",   "wpn_rep_grenadelaunch_fire" },

    { "rep_weap_inf_shotgun",         "com_weap_shotgun_fire" },
    { "rep_weap_inf_sniper_rifle",    "wep_All_sniper_01" },
    { "rep_weap_inf_emp_launcher",    "wpn_cis_rcktlauncher_fire" },
    { "rep_weap_inf_commando_pistol", "com_cpistol_fire" },

    { "rep_weap_inf_buff_defense",    "com_buff_fire" },
    { "cis_weap_inf_debuff_poison",   "com_buff_fire" },

    { "rep_weap_inf_chaingun",        "wpn_chaingun_fire01" },
};
    for (const auto& g : kFireSoundGen) if (m.emplace(g[0], g[1]).second) g_fireSoundGenOnly.insert(g[0]);
    return m; }();

static const std::map<std::string, std::string> g_realReloadClipByWeapon = {
    { "rep_weap_inf_rifle",              "com_reload_medium" },
    { "rep_weap_inf_shotgun",            "com_reload_medium" },
    { "rep_weap_inf_sniper_rifle",       "com_reload_medium" },
    { "rep_weap_inf_rocket_launcher",    "com_reload_large" },
    { "rep_weap_inf_chaingun",           "com_reload_large" },
    { "rep_weap_inf_emp_launcher",       "com_reload_large" },
    { "rep_weap_inf_thermaldetonator",   "com_equip_small" },
    { "rep_weap_inf_powerup_dispenser",  "com_equip_medium" },
    { "rep_weap_inf_autoturret_dispenser","com_equip_medium" },
    { "rep_weap_inf_remotedroid",        "com_equip_medium" },
    { "cis_weap_inf_rifle",              "com_reload_medium" },
    { "cis_weap_inf_wrist_blaster",      "com_equip_medium" },
    { "cis_weap_inf_wrist_trishot",      "com_equip_medium" },
    { "cis_weap_inf_wrist_rocket",       "com_equip_large" },
    { "cis_weap_inf_shotgun",            "com_reload_medium" },
    { "cis_weap_inf_sniper_rifle",       "com_reload_medium" },
    { "cis_weap_inf_rocket_launcher",    "com_reload_large" },
    { "cis_weap_inf_bulldog",            "com_reload_large" },
    { "cis_weap_inf_mortar_launcher",    "com_reload_large" },
    { "cis_weap_inf_thermaldetonator",   "com_equip_small" },
    { "cis_weap_inf_mine_dispenser",     "com_equip_small" },
    { "cis_weap_inf_powerup_dispenser",  "com_equip_small" },
    { "cis_weap_inf_autoturret_dispenser","com_equip_medium" },
    { "cis_weap_inf_remotedroid",        "com_equip_medium" },
};

struct TroopVoiceData
{
    std::vector<const char*> clips;
    float playProbability;
};
static const TroopVoiceData g_hurtVoiceByTeam[3] = {
    { {}, 0.0f },
    { { "RICOM401", "RICOM402", "RICOM403" }, 0.85f },
    { { "CICOM401", "CICOM408", "CICOM409" }, 0.85f },
};
static const TroopVoiceData g_deathVoiceByTeam[3] = {
    { {}, 0.0f },
    { { "RICOM404", "RICOM405", "RICOM406" }, 1.0f },
    { { "drd_droid_hit_01", "drd_droid_hit_02", "drd_droid_hit_03",
        "drd_droid_hit_04", "drd_droid_hit_05", "drd_droid_hit_06" }, 1.0f },
};

static const int SOUND_OWNER_PLAYER_VOICE = -6;

static const char* const g_realRocketExplosionClips[] = {
    "exp_ord_rocket_med01", "exp_ord_rocket_med02", "exp_ord_rocket_med03",
    "exp_ord_rocket_large01", "exp_ord_rocket_large02", "exp_ord_rocket_large03",
};
static int g_rocketExplosionClipIndex[6] = { -1, -1, -1, -1, -1, -1 };

#include "explosion_sounds_gen.h"
static const char* const kExpSoundDecode[] = {
    "com_weap_thermaldetonator_exp", "com_weap_rocket_small_exp", "com_weap_detpack_exp",
    "com_weap_obj_small_exp", "com_weap_inf_gas_exp", "com_weap_mine_expire",
    "imp_weap_ord_exp", "com_veh_laser_imp_exp", "tauntaundie",
    "imp_weap_ord_exp_lg" };
static int g_expSampleClip[sizeof(kExpSamples) / sizeof(kExpSamples[0])];
static bool ExpLayerDecoded(const ExpSoundLayer& L)
{
    return strstr(L.prop, "distant") == nullptr && strstr(L.prop, "echo") == nullptr;
}
static bool ExpDefDecoded(const ExpSoundDef& d)
{
    for (const char* n : kExpSoundDecode) if (strcmp(n, d.name) == 0) return true;
    return false;
}
int FindExpSoundDef(const std::string& prop)
{
    const std::string name = prop.substr(0, prop.find(' '));
    for (int i = 0; i < (int)(sizeof(kExpSoundDefs) / sizeof(kExpSoundDefs[0])); ++i)
        if (name == kExpSoundDefs[i].name) return i;
    return -1;
}
Vector3 g_listenerPos(0.0f, 0.0f, 0.0f);
static Vector3 g_listenerFwd(0.0f, 0.0f, -1.0f);
bool g_listenerValid = false;
bool g_hitVehSndDbg = false;
struct DelayedSound { int clip; float gain, t; };
static std::vector<DelayedSound> g_delayedSounds;

struct FootstepArchetype { const char* foleyFXClass; const char* clipToken; };
static const FootstepArchetype g_footstepArchetypes[] = {
    { "rep_inf_trooper", "trooper" },
    { "cis_inf_droid",   "bdroid"  },
};
static const int FOOTSTEP_ARCHETYPE_COUNT = sizeof(g_footstepArchetypes) / sizeof(g_footstepArchetypes[0]);

static const std::unordered_map<std::string, const char*> g_classToFootstepArchetype = {
    { "rep_inf_default", "trooper" }, { "rep_inf_default_engineer", "trooper" }, { "rep_inf_ep2_engineer", "trooper" },
    { "rep_inf_default_jettrooper", "trooper" }, { "rep_inf_ep2_jettrooper", "trooper" }, { "rep_inf_ep2_jettrooper_training", "trooper" },
    { "rep_inf_ep2_jettrooper_rifleman", "trooper" }, { "rep_inf_ep2_jettrooper_sniper", "trooper" },
    { "rep_inf_default_pilot", "trooper" }, { "rep_inf_ep2_pilot", "trooper" },
    { "rep_inf_default_rifleman", "trooper" }, { "rep_inf_ep2_rifleman", "trooper" },
    { "rep_inf_default_rocketeer", "trooper" }, { "rep_inf_ep2_rocketeer", "trooper" }, { "rep_inf_ep2_rocketeer_chaingun", "trooper" },
    { "rep_inf_default_sniper", "trooper" }, { "rep_inf_ep2_sniper", "trooper" },
    { "rep_inf_default_marine", "trooper" }, { "rep_inf_ep2_marine", "trooper" },
    { "rep_inf_ep3_engineer", "trooper" }, { "rep_inf_ep3_jettrooper", "trooper" }, { "rep_inf_default_officer", "trooper" },
    { "rep_inf_ep3_officer", "trooper" }, { "rep_inf_ep3_pilot", "trooper" }, { "rep_inf_ep3_rifleman", "trooper" },
    { "rep_inf_ep3_marine", "trooper" }, { "rep_inf_ep3_rocketeer", "trooper" }, { "rep_inf_ep3_sniper", "trooper" },
    { "rep_inf_ep3_sniper_felucia", "trooper" },
    { "cis_hero_jangofett", "trooper" },
    { "cis_inf_droideka", "bdroid" }, { "cis_inf_default", "bdroid" },
    { "cis_inf_default_rifleman", "bdroid" }, { "cis_inf_rifleman", "bdroid" },
    { "cis_inf_default_rocketeer", "bdroid" }, { "cis_inf_rocketeer", "bdroid" },
    { "cis_inf_default_sniper", "bdroid" }, { "cis_inf_sniper", "bdroid" },
    { "cis_inf_default_engineer", "bdroid" }, { "cis_inf_engineer", "bdroid" },
    { "cis_inf_default_officer", "bdroid" }, { "cis_inf_officer", "bdroid" }, { "cis_inf_officer_hunt", "bdroid" },
    { "cis_inf_default_pilot", "bdroid" }, { "cis_inf_pilot", "bdroid" },
    { "cis_inf_default_marine", "bdroid" }, { "cis_inf_marine", "bdroid" },
};

enum FootSurface { SURFACE_DIRT = 0, SURFACE_STONE = 1, SURFACE_METAL = 2, SURFACE_COUNT = 3 };
static const char* const g_footstepSurfaceNames[SURFACE_COUNT] = { "dirt", "stone", "metal" };

static const float FOOTSTEP_STRIDE_WALK = 1.4f;
static const float FOOTSTEP_STRIDE_RUN = 2.0f;
static const float FOOTSTEP_GAIN = 0.8f;
static bool g_footstepNextIsLeft = true;
static float g_footstepLastPhase = 0.0f;
static bool g_footstepLastPhaseValid = false;

static int ResolveFootstepClip(int archetype, int surface, bool running, bool isLeft, int variant1to4)
{
    if (archetype < 0 || archetype >= FOOTSTEP_ARCHETYPE_COUNT || surface < 0 || surface >= SURFACE_COUNT) return -1;
    char name[64];
    snprintf(name, sizeof(name), "mvt_%s_%s_%s_%s%02d",
        g_footstepArchetypes[archetype].clipToken,
        running ? "run" : "walk",
        g_footstepSurfaceNames[surface],
        isLeft ? "L" : "R",
        variant1to4);
    auto it = g_soundClipIndexByName.find(name);
    return (it != g_soundClipIndexByName.end()) ? it->second : -1;
}

static int ResolveFootstepArchetype(const std::string& className)
{
    auto it = g_classToFootstepArchetype.find(className);
    if (it == g_classToFootstepArchetype.end()) return -1;
    for (int i = 0; i < FOOTSTEP_ARCHETYPE_COUNT; ++i)
        if (strcmp(g_footstepArchetypes[i].clipToken, it->second) == 0) return i;
    return -1;
}

static int DetermineFootSurfaceAt(const Vector3& pos);

static const uint32_t AUDIO_OUT_RATE = 44100;
static const int AUDIO_OUT_GRAIN = 512;
static const int VO_VOICE_SLOT = MAX_VOICES - 1;
static const int PLAYER_WEAPON_VOICE_SLOT = MAX_VOICES - 2;
static const int PLAYER_THROW_VOICE_SLOT = MAX_VOICES - 3;
static const int PLAYER_RELOAD_VOICE_SLOT = MAX_VOICES - 4;
ActiveVoice g_voices[MAX_VOICES];
SceUID g_audioMutex = -1;
static SceUID g_audioThreadId = -1;
static volatile bool g_audioThreadRunning = false;

static SceUID g_streamingMutex = -1;
static SceUID g_streamingThreadId = -1;
static volatile bool g_streamingThreadRunning = false;

static const int SOUND_OWNER_PLAYER = -2;
static const int SOUND_OWNER_PLAYER_FOOTSTEPS = -4;
static const int SOUND_OWNER_VO = -5;
static const int SOUND_OWNER_PLAYER_THROW = -7;
static const int SOUND_OWNER_PLAYER_JET = -9;
static const int SOUND_OWNER_PLAYER_REPAIR = -10;
static float g_playerRepairLoopSec = 0.0f;
static const int SOUND_OWNER_PLAYER_RELOAD = -8;
static const int SOUND_OWNER_PLAYER_HULL = -11;

bool PlaySoundClip(int clipIndex, float volume, int ownerId, float rate)
{
    if (clipIndex < 0 || (size_t)clipIndex >= g_soundClips.size()) return false;
    if (g_audioMutex < 0) return false;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    int slot = -1;
    if (ownerId == SOUND_OWNER_VO)
    {
        slot = VO_VOICE_SLOT;
    }
    else if (ownerId == SOUND_OWNER_PLAYER)
    {
        slot = PLAYER_WEAPON_VOICE_SLOT;
    }
    else if (ownerId == SOUND_OWNER_PLAYER_THROW)
    {
        slot = PLAYER_THROW_VOICE_SLOT;
    }
    else if (ownerId == SOUND_OWNER_PLAYER_RELOAD)
    {
        slot = PLAYER_RELOAD_VOICE_SLOT;
    }
    else
    {
        static const int GENERAL_POOL_SIZE = MAX_VOICES - 4;
        if (ownerId != SOUND_OWNER_NONE)
        {
            for (int i = 0; i < GENERAL_POOL_SIZE; ++i)
                if (g_voices[i].active && g_voices[i].ownerId == ownerId && g_voices[i].clipIndex == clipIndex) { slot = i; break; }
        }
        if (slot < 0) for (int i = 0; i < GENERAL_POOL_SIZE; ++i) if (!g_voices[i].active) { slot = i; break; }
        if (slot < 0)
        {
            int q = -1; float qv = 1e9f;
            for (int i = 0; i < GENERAL_POOL_SIZE; ++i) if (g_voices[i].volume < qv) { qv = g_voices[i].volume; q = i; }
            if (q < 0 || volume <= qv) { sceKernelUnlockMutex(g_audioMutex, 1); return false; }
            slot = q;
        }
    }
    g_voices[slot].clipIndex = clipIndex;
    g_voices[slot].posF = 0.0f;
    g_voices[slot].rate = rate;
    g_voices[slot].volume = volume;
    g_voices[slot].active = true;
    g_voices[slot].ownerId = ownerId;
    sceKernelUnlockMutex(g_audioMutex, 1);
    return true;
}

static float RandomWeaponFirePitchRate()
{
    return 1.0f + ((float)(rand() % 1000) / 1000.0f - 0.5f) * 0.10f;
}

struct FireSoundAttrib { float gain, minDist, maxDist, muteDist, rollOff, rollIn; };
static const FireSoundAttrib kFireTemplateAttrib = { 0.7f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f };
static const std::map<std::string, FireSoundAttrib> kFireAttribByWeapon = {
    { "cis_weap_inf_repeater",        { 0.4f, 5.0f, 400.0f, 400.0f, 3.0f, 0.0f } },
    { "rep_weap_inf_shotgun",         { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "cis_weap_inf_shotgun",         { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "all_weap_inf_shotgun",         { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "all_weap_award_shotgun",       { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "rep_weap_award_shotgun",       { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "cis_weap_award_shotgun",       { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "all_weap_inf_bowcaster",       { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "wok_weap_inf_bowcaster",       { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "geo_weap_inf_blunderbuss",     { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
    { "tur_weap_geoturret",           { 1.0f, 5.0f, 400.0f, 400.0f, 3.5f, 0.0f } },
};
static const FireSoundAttrib& FireAttribForWeapon(const std::string& weaponName)
{
    auto it = kFireAttribByWeapon.find(weaponName);
    return (it != kFireAttribByWeapon.end()) ? it->second : kFireTemplateAttrib;
}
static float RetailFireLevel(float dist, const FireSoundAttrib& a)
{
    if (dist >= a.muteDist) return 0.0f;
    const float k = 10.0f * a.rollOff;
    float level;
    if (a.rollIn > 0.0f && dist < a.rollIn) level = dist / ((a.rollIn - dist) * k + a.rollIn);
    else if (dist <= a.minDist) level = 1.0f;
    else { const float R = a.maxDist - a.minDist, x = dist - a.minDist; level = (R - x) / (x * k + R); }
    return fmaxf(0.0f, level) * a.gain;
}
static bool CisFireTokenRead(const char* tok)
{
    static int s_old = -1, s_dbg = -1;
    static char b[512] = {};
    if (s_old < 0)
    {
        s_old = 0; s_dbg = 0;
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); }
        if (strstr(b, "cisfireold")) s_old = 1;
        if (strstr(b, "cisfire2")) s_dbg = 1;
    }
    return strcmp(tok, "cisfireold") == 0 ? s_old == 1 : s_dbg == 1;
}
static bool CisFireOldToken() { return CisFireTokenRead("cisfireold"); }
static bool CisFireDbgToken() { return CisFireTokenRead("cisfire2"); }
struct CisFireTally { unsigned shots = 0, played = 0; float gainSum = 0.0f, gainMin = 1e9f, oldSum = 0.0f, distSum = 0.0f, distMin = 1e9f; };
static std::map<std::pair<int, std::string>, CisFireTally> g_cisFireTally;
static std::set<std::string> g_cisFireAttribLogged;
static float g_cisFireNextReport = 30.0f;
static void CisFireRecord(int team, const std::string& weaponName, float gain, float oldGain, float dist, bool played, float gameClock)
{
    if (!CisFireDbgToken()) return;
    if (g_cisFireAttribLogged.insert(weaponName).second)
    {
        const FireSoundAttrib& a = FireAttribForWeapon(weaponName);
        checkpointf("CISFIRE2 attrib \"%s\": gain %.2f min %.1f max %.1f mute %.1f roll %.1f rollin %.1f | level x gain at 5/11/20/30/50/100/200 m = %.3f %.3f %.3f %.3f %.3f %.3f %.3f%s",
                    weaponName.c_str(), a.gain, a.minDist, a.maxDist, a.muteDist, a.rollOff, a.rollIn,
                    RetailFireLevel(5.0f, a), RetailFireLevel(11.0f, a), RetailFireLevel(20.0f, a),
                    RetailFireLevel(30.0f, a), RetailFireLevel(50.0f, a), RetailFireLevel(100.0f, a),
                    RetailFireLevel(200.0f, a), CisFireOldToken() ? " [cisfireold]" : "");
    }
    CisFireTally& t = g_cisFireTally[std::make_pair(team, weaponName)];
    ++t.shots; if (played) ++t.played;
    t.gainSum += gain; t.gainMin = fminf(t.gainMin, gain);
    t.oldSum += oldGain;
    t.distSum += dist; t.distMin = fminf(t.distMin, dist);
    if (gameClock >= g_cisFireNextReport)
    {
        g_cisFireNextReport = gameClock + 30.0f;
        for (const auto& kv : g_cisFireTally)
        {
            const CisFireTally& v = kv.second;
            checkpointf("CISFIRE2 t %.0f team %d \"%s\": shots %u played %u (%.1f%%) gain min %.3f mean %.3f (old law mean %.3f, x%.2f) | dist min %.1f mean %.1f",
                        gameClock, kv.first.first, kv.first.second.c_str(), v.shots, v.played,
                        v.shots ? 100.0f * (float)v.played / (float)v.shots : 0.0f,
                        v.gainMin, v.shots ? v.gainSum / (float)v.shots : 0.0f,
                        v.shots ? v.oldSum / (float)v.shots : 0.0f,
                        v.oldSum > 0.0f ? v.gainSum / v.oldSum : 1.0f,
                        v.distMin, v.shots ? v.distSum / (float)v.shots : 0.0f);
        }
    }
}

static bool HeroDeathRigToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "deathrig")) s = 1; } }
    return s == 1;
}
void PlayTroopVoice(const TroopVoiceData& data, int ownerId, float volume, int mode)
{
    if (HeroDeathRigToken() && mode != VOICE_ANY)
        checkpointf("HERODEATH rig voice: mode %s owner %d gain %.2f list %u clip(s)%s", mode == VOICE_DEATH ? "death" : "hurt",
                    ownerId, volume, (unsigned)data.clips.size(), data.clips.empty() ? " - NOTHING PLAYS" : "");
    if (data.clips.empty()) return;
    if (mode != VOICE_ANY)
    {
        bool busy = false;
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (int i = 0; i < MAX_VOICES; ++i)
        {
            if (!g_voices[i].active || g_voices[i].ownerId != ownerId) continue;
            if (mode == VOICE_DEATH) g_voices[i].active = false; else busy = true;
        }
        sceKernelUnlockMutex(g_audioMutex, 1);
        if (busy) return;
    }
    if (data.playProbability < 1.0f && (float)(rand() % 1000) / 1000.0f >= data.playProbability) return;
    const char* name = data.clips[(size_t)rand() % data.clips.size()];
    if (HeroDeathRigToken() && mode != VOICE_ANY) checkpointf("HERODEATH rig voice: plays sample \"%s\"", name);
    auto it = g_soundClipIndexByName.find(name);
    if (it == g_soundClipIndexByName.end()) return;
    PlaySoundClip(it->second, volume, ownerId);
}

struct UiSfxData
{
    std::vector<const char*> clips;
    float pitch;
};
static const UiSfxData g_uiSfxTable[4] = {
      { { "ui_menuMove" }, 1.5f },
      { { "ui_planetzoom" }, 1.1f },
      { { "ui_menuBack" }, 0.8f },
      { { "ui_cancel" }, 1.0f },
};
static void PlayUiSoundEffect(UiSoundEvent event)
{
    const UiSfxData& data = g_uiSfxTable[(size_t)event];
    if (data.clips.empty()) return;
    const char* name = data.clips[(size_t)rand() % data.clips.size()];
    auto it = g_soundClipIndexByName.find(name);
    if (g_uiSndDbg)
    {
        static int s_seq = 0;
        static const char* const evName[4] = { "navigate", "confirm", "cancel", "error" };
        checkpointf("MENUSND ui cue #%d %s sample \"%s\" (%s)", ++s_seq, evName[(size_t)event], name,
                    it == g_soundClipIndexByName.end() ? "clip not loaded - silent" : "playing");
    }
    if (it == g_soundClipIndexByName.end()) return;
    PlaySoundClip(it->second, 1.0f, SOUND_OWNER_NONE, data.pitch);
}

static const char* const g_realThrowClips[5] = {
    "wpn_throw01", "wpn_throw02", "wpn_throw03", "wpn_throw04", "wpn_throw05",
};
static void PlayRealThrowSound()
{
    const char* name = g_realThrowClips[rand() % 5];
    auto it = g_soundClipIndexByName.find(name);
    if (it == g_soundClipIndexByName.end()) return;
    const float rate = 1.0f + ((float)(rand() % 1000) / 1000.0f - 0.5f) * 0.20f;
    PlaySoundClip(it->second, 1.0f, SOUND_OWNER_PLAYER_THROW, rate);
}

static void PlayRealThrowSoundFrom(float distToListener, int ownerId)
{
    if (distToListener >= 30.0f) return;
    const char* name = g_realThrowClips[rand() % 5];
    auto it = g_soundClipIndexByName.find(name);
    if (it == g_soundClipIndexByName.end()) return;
    const float gain = 0.9f * (distToListener <= 6.0f ? 1.0f : 6.0f / (6.0f + 3.0f * (distToListener - 6.0f)));
    const float rate = 1.0f + ((float)(rand() % 1000) / 1000.0f - 0.5f) * 0.20f;
    PlaySoundClip(it->second, gain, ownerId, rate);
}

enum JetSoundEvent { JET_SOUND_ON, JET_SOUND_OFF, JET_SOUND_ENGINE };
static bool JetSndOldToken()
{
    static int s = -1;
    if (s < 0) { s = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "jetsndold")) s = 1; } }
    return s == 1;
}
static void StopPlayerJetEngine()
{
    auto eit = g_soundClipIndexByName.find("rep_inf_jetpack");
    if (eit == g_soundClipIndexByName.end() || g_audioMutex < 0) return;
    sceKernelLockMutex(g_audioMutex, 1, nullptr);
    for (int i = 0; i < MAX_VOICES; ++i)
        if (g_voices[i].active && g_voices[i].ownerId == SOUND_OWNER_PLAYER_JET && g_voices[i].clipIndex == eit->second) g_voices[i].active = false;
    sceKernelUnlockMutex(g_audioMutex, 1);
}
static void PlayPlayerJetSound(JetSoundEvent ev)
{
    static const char* const names[3] = { "rep_weap_jetpack_turnon", "rep_weap_jetpack_turnoff", "rep_inf_jetpack" };
    static const float gains[3] = { 0.7f, 0.6f, 0.7f };
    auto it = g_soundClipIndexByName.find(names[ev]);
    if (it == g_soundClipIndexByName.end() || g_audioMutex < 0) return;
    const int clip = it->second;
    if (ev == JET_SOUND_ENGINE)
    {
        bool playing = false;
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (int i = 0; i < MAX_VOICES; ++i)
            if (g_voices[i].active && g_voices[i].ownerId == SOUND_OWNER_PLAYER_JET && g_voices[i].clipIndex == clip) { playing = true; break; }
        sceKernelUnlockMutex(g_audioMutex, 1);
        if (playing) return;
        PlaySoundClip(clip, gains[ev], SOUND_OWNER_PLAYER_JET, 1.0f);
        return;
    }
    if (ev == JET_SOUND_OFF)
    {
        auto eit = g_soundClipIndexByName.find(names[JET_SOUND_ENGINE]);
        sceKernelLockMutex(g_audioMutex, 1, nullptr);
        for (int i = 0; i < MAX_VOICES; ++i)
            if (g_voices[i].active && g_voices[i].ownerId == SOUND_OWNER_PLAYER_JET && eit != g_soundClipIndexByName.end() && g_voices[i].clipIndex == eit->second)
                g_voices[i].active = false;
        sceKernelUnlockMutex(g_audioMutex, 1);
    }
    const float rate = 1.1f + ((float)(rand() % 1000) / 1000.0f - 0.5f) * 0.2f;
    PlaySoundClip(clip, gains[ev], SOUND_OWNER_PLAYER_JET, rate);
}

static float g_soundSpaceMul = 1.0f;
static void PlayRandomRocketExplosionSound(float volume = 1.0f)
{
    int tries = 6;
    int pick = rand() % 6;
    while (tries-- > 0 && g_rocketExplosionClipIndex[pick] < 0) pick = rand() % 6;
    if (g_rocketExplosionClipIndex[pick] >= 0)
        PlaySoundClip(g_rocketExplosionClipIndex[pick], volume * g_soundSpaceMul);
}

bool PlayExplosionSound(int def, float dist)
{
    if (def < 0) return false;
    const ExpSoundDef& d = kExpSoundDefs[def];
    bool any = false;
    for (int li = d.firstLayer; li < d.firstLayer + d.layerCount; ++li)
    {
        const ExpSoundLayer& L = kExpLayers[li];
        if (dist >= L.maxDist) continue;
        float total = 0.0f;
        for (int si = L.first; si < L.first + L.count; ++si) if (g_expSampleClip[si] >= 0) total += kExpSamples[si].weight;
        if (total <= 0.0f) continue;
        float r = ((float)(rand() % 10000) / 10000.0f) * total; int clip = -1;
        for (int si = L.first; si < L.first + L.count; ++si)
        {
            if (g_expSampleClip[si] < 0) continue;
            clip = g_expSampleClip[si];
            r -= kExpSamples[si].weight; if (r <= 0.0f) break;
        }
        const float gain = g_soundSpaceMul * L.gain * ((dist <= L.minDist) ? 1.0f : L.minDist / (L.minDist + L.rollOff * (dist - L.minDist)));
        if (L.delay > 0.001f) g_delayedSounds.push_back(DelayedSound{ clip, gain, L.delay });
        else PlaySoundClip(clip, gain);
        any = true;
    }
    return any;
}
static void TickDelayedSounds(float dt)
{
    for (size_t i = 0; i < g_delayedSounds.size(); )
    {
        g_delayedSounds[i].t -= dt;
        if (g_delayedSounds[i].t <= 0.0f) { PlaySoundClip(g_delayedSounds[i].clip, g_delayedSounds[i].gain); g_delayedSounds.erase(g_delayedSounds.begin() + (long)i); }
        else ++i;
    }
}

