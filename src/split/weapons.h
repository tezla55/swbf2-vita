

static bool AiProjOldToken()
{
    static const bool s = AutotestHas("aiprojold");
    return s;
}
bool JetRocketTrace()
{
    static const bool s = AutotestHas("jetrocket");
    return s;
}
static bool JetMarkerOldToken()
{
    static const bool s = AutotestHas("markerfireold");
    return s;
}

float g_playerBlastDamagePending = 0.0f;
Vector3 g_playerBlastPushPending(0.0f, 0.0f, 0.0f);
Vector3 g_playerBlastPos(0.0f, 0.0f, 0.0f);
bool    g_playerBlastPosValid = false;
int     g_playerTeam = -1;

float RealExplosionFalloff(float dist, float inner, float outer)
{
    if (outer <= 0.0f) return 0.0f;
    if (dist >= outer) return 0.0f;
    if (dist <= inner) return 1.0f;
    if (outer <= inner) return 1.0f;
    return 1.0f - (dist - inner) / (outer - inner);
}

static bool GetFloatPropertyInherited(Level* lvl, const char* className, const char* propName, float& out);

static bool GetPropertyValueInherited(Level* lvl, const char* className, const char* propName, std::string& out);
static void LoadRealExplosion(Level* lvl, const std::string& expName, RealExplosion& out)
{
    if (expName.empty()) return;
    out.name = expName;
    out.valid = true;

    float health = 0.0f, armor = 0.0f;
    if (GetFloatPropertyInherited(lvl, expName.c_str(), "HealthScale", health))
    { out.personScale = out.animalScale = out.droidScale = health; }
    if (GetFloatPropertyInherited(lvl, expName.c_str(), "ArmorScale", armor))
    { out.vehicleScale = out.buildingScale = armor; }

    GetFloatPropertyInherited(lvl, expName.c_str(), "Damage",    out.damage);
    GetFloatPropertyInherited(lvl, expName.c_str(), "MaxDamage", out.damage);
    GetFloatPropertyInherited(lvl, expName.c_str(), "PersonScale",   out.personScale);
    GetFloatPropertyInherited(lvl, expName.c_str(), "AnimalScale",   out.animalScale);
    GetFloatPropertyInherited(lvl, expName.c_str(), "DroidScale",    out.droidScale);
    GetFloatPropertyInherited(lvl, expName.c_str(), "VehicleScale",  out.vehicleScale);
    GetFloatPropertyInherited(lvl, expName.c_str(), "BuildingScale", out.buildingScale);
    GetFloatPropertyInherited(lvl, expName.c_str(), "ShieldScale",   out.shieldScale);

    GetFloatPropertyInherited(lvl, expName.c_str(), "DamageRadiusInner", out.dmgRadiusInner);
    GetFloatPropertyInherited(lvl, expName.c_str(), "DamageRadiusOuter", out.dmgRadiusOuter);
    GetFloatPropertyInherited(lvl, expName.c_str(), "DamageRadius",      out.dmgRadiusOuter);

    GetFloatPropertyInherited(lvl, expName.c_str(), "Push",             out.push);
    GetFloatPropertyInherited(lvl, expName.c_str(), "PushRadiusInner",  out.pushRadiusInner);
    GetFloatPropertyInherited(lvl, expName.c_str(), "PushRadiusOuter",  out.pushRadiusOuter);
    GetFloatPropertyInherited(lvl, expName.c_str(), "PushRadius",       out.pushRadiusOuter);

    GetFloatPropertyInherited(lvl, expName.c_str(), "Shake",            out.shake);
    GetFloatPropertyInherited(lvl, expName.c_str(), "ShakeRadiusInner", out.shakeRadiusInner);
    GetFloatPropertyInherited(lvl, expName.c_str(), "ShakeRadiusOuter", out.shakeRadiusOuter);
    GetFloatPropertyInherited(lvl, expName.c_str(), "ShakeRadius",      out.shakeRadiusOuter);
    GetFloatPropertyInherited(lvl, expName.c_str(), "ShakeLength",      out.shakeLength);
    GetPropertyValueInherited(lvl, expName.c_str(), "Effect", out.effect);
    {
        std::string sp;
        if (GetPropertyValueInherited(lvl, expName.c_str(), "SoundProperty", sp)) out.soundDef = FindExpSoundDef(sp);
    }
    {
        std::string lc;
        if (GetPropertyValueInherited(lvl, expName.c_str(), "LightColor", lc))
            sscanf(lc.c_str(), "%f %f %f %f", &out.lightColor[0], &out.lightColor[1], &out.lightColor[2], &out.lightColor[3]);
        GetFloatPropertyInherited(lvl, expName.c_str(), "LightRadius",   out.lightRadius);
        GetFloatPropertyInherited(lvl, expName.c_str(), "LightDuration", out.lightDuration);
        logf("  M462 explosion \"%s\" light: (%.0f %.0f %.0f %.0f) r=%.1f dur=%.2f effect=%s\n", expName.c_str(),
             out.lightColor[0], out.lightColor[1], out.lightColor[2], out.lightColor[3], out.lightRadius, out.lightDuration, out.effect.c_str());
    }

    float f = 0.0f;
    if (GetFloatPropertyInherited(lvl, expName.c_str(), "PushDeadOnly", f)) out.pushDeadOnly = (f >= 0.5f);
    if (GetFloatPropertyInherited(lvl, expName.c_str(), "HurtOwner",    f)) out.hurtOwner    = (f >= 0.5f);

    logf("  M170 explosion \"%s\": Dmg=%.0f dmgR %.1f/%.1f | Push=%.1f pushR %.1f/%.1f | Shake=%.2f len=%.2f shakeR %.1f/%.1f"
         " | person=%.2f droid=%.2f veh=%.2f bldg=%.2f shield=%.2f | pushDeadOnly=%d hurtOwner=%d\n",
         expName.c_str(), out.damage, out.dmgRadiusInner, out.dmgRadiusOuter,
         out.push, out.pushRadiusInner, out.pushRadiusOuter,
         out.shake, out.shakeLength, out.shakeRadiusInner, out.shakeRadiusOuter,
         out.personScale, out.droidScale, out.vehicleScale, out.buildingScale, out.shieldScale,
         (int)out.pushDeadOnly, (int)out.hurtOwner);
}

struct PowerupStationState
{
    std::string cls, name;
    std::string liveGeometry, deadGeometry;
    std::string unbuiltGeometry;
    Vector3 position;
    Vector4 rotation;
    size_t placedIndex = SIZE_MAX;
    size_t liveModel = SIZE_MAX, deadModel = SIZE_MAX, unbuiltModel = SIZE_MAX;
    float radius = 5.0f;
    float maxHealth = 0.0f, hitPoints = 0.0f;
    float powerupDelay = 0.5f;
    float soldierHealth = 0.0f, soldierAmmo = 0.0f;
    float tickClock = 0.0f;
    float rebuild = 0.0f;
    bool alive = true;
    RealExplosion explosion;
    float idleRotateSpeed = 0.0f, idleWaitTime = 0.0f, idleWobbleFactor = 0.0f;
    std::string wobbleNode, wobbleFootL, wobbleFootR, spinNode, ambientSound;
    std::vector<std::string> activeNodes;
    size_t poseModel = SIZE_MAX;
    List<Bone> poseBones;
    int boneRoot = -1, boneWobble = -1, boneFootL = -1, boneFootR = -1, boneSpin = -1;
    std::vector<int> boneActive;
    float rootYaw = 0.0f, rootTargetYaw = 0.0f, idleWait = 0.0f, wobbleAmt = 0.0f, wobblePhase = 0.0f;
    float spinAngle = 0.0f;
    std::vector<float> activeAngle, activeTarget;
    float activeTimer = 0.0f;
    float chatterClock = 0.0f;
    uint32_t serves = 0, servesPlayer = 0;
};
static std::vector<PowerupStationState> g_stations;
static uint32_t g_playerPowerupServes = 0;
static bool g_droidStateLog = false;
static int g_stationModelWriteTag = -1;

static int SaberTokenRead(const char* want)
{
    return AutotestHas(want) ? 1 : 0;
}
bool SaberOldToken() { return SaberTokenRead("saberold") != 0; }
bool GrievOldToken() { return SaberTokenRead("grievold") != 0; }

std::vector<WeaponStats> g_weaponTable;
static std::map<std::string, std::string> g_weaponGeometry;
static std::map<std::string, bool> g_classIsScout;

struct HudNameMesh { const char* weapon; const char* mesh; };
static const HudNameMesh kHudNameMesh[] = {
    { "cis_weap_inf_wrist_blaster", "hud_cis_wristblaster" },
    { "cis_weap_inf_wrist_trishot", "hud_cis_trishot" },
    { "cis_weap_inf_wrist_rocket",  "hud_cis_wristrocket" },
    { nullptr, nullptr },
};
static std::map<std::string, std::string> g_weaponHudMesh;
static size_t g_hudInfiniteAmmoModel = (size_t)-1;
static size_t g_hudWeaponBackdropModel[2] = { (size_t)-1, (size_t)-1 };
static std::map<std::string, size_t> g_hudIconMeshIndex;
static std::map<std::string, std::string> g_ordnanceGeometry;
static std::map<std::string, int> g_unitClassWeapon;
static std::map<std::string, int> g_classUnlockCost;
static void ReadClassUnlockCost(Level* lvl, const std::string& cls)
{
    if (lvl == nullptr || g_classUnlockCost.count(cls)) return;
    std::string up;
    g_classUnlockCost[cls] = GetPropertyValueInherited(lvl, cls.c_str(), "PointsToUnlock", up) ? atoi(up.c_str()) : 0;
    logf("UNLOCK: class \"%s\" PointsToUnlock %d\n", cls.c_str(), g_classUnlockCost[cls]);
}

static std::map<std::string, std::string> g_unitClassSkeleton;
static std::map<std::string, std::string> g_unitClassAnimName;
static std::map<std::string, float> g_unitClassRootScale;
struct SkeletonBankRequest
{
    std::string lvlPath;
    std::vector<std::string> classes;
};
static std::map<std::string, SkeletonBankRequest> g_skeletonBankRequests;
static std::map<std::string, const AnimationBank*> g_characterAnimBanks;
static std::string LowerStr(const std::string& in);

