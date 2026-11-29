
#pragma once

struct ChatterCtx { int targetVoType = -1; bool targetSniper = false, targetAbove = false; };

struct ActiveTracer { Vector3 origin, dir; float totalDist, elapsed; float r, g, b; GLuint texId; bool isRocket = false; bool playerAnchor = false;
                     std::string impactFx; bool endOnGlow = false; int impactSnd = -1;

                     float vel = 300.0f, len = 1.0f, wid = 0.1f; bool impactDone = false;
                     int hum = 0; bool humDone = false; float humPitch = 1.0f; uint32_t serial = 0;

                     float lightR = 0.0f, light[3] = { 0, 0, 0 }, endLight[3] = { 0, 0, 0 }, life = 0.8f; bool fadeLight = false;
                     float prevElapsed = 0.0f; float lightA = 1.0f, endLightA = 1.0f;

                     float fade = 1.0f, fadeOut = 0.0f; int postHit = -1;

                     int hitVeh = -1;

                     int hitSurf = -1; };

struct MuzzleFlashDraw { Vector3 p, d; float radius; float r, g, b, a; };

static const size_t MAX_ACTIVE_TRACERS = 48;
static const float REAL_BOLT_VELOCITY = 300.0f;
static const float REAL_LASER_LENGTH = 1.0f;

static const float REAL_LASER_WIDTH = 0.1f;
static const float REAL_GLOW_LENGTH = 3.0f;
static const float REAL_BLUR_LENGTH = 5.0f;

struct ActiveBeam
{
    Vector3 a, b; float age = 0.0f, life = 0.75f, width = 0.4f, r = 1, g = 1, bl = 1; GLuint tex = 0; bool noFlare = false;

    float dps = 0.0f;
    Vector3 origin, dir;
    float range = 0.0f;
    int ownerTeam = -1, ownerVehicle = -1;
    int ownerAi = -2;
    bool byPlayer = false;
    float vehicleScale = 1.0f, buildingScale = 1.0f;
    size_t hitPlaced = SIZE_MAX;
    int hitVehicle = -1;
    char weapon[40] = {};
    float dealt = 0.0f;
    int hits = 0;
    int logs = 0;
};

std::string AutotestForcedPlayerClass();
ChatterCtx ChatterTargetCtx(const std::string& targetCls, float speakerY, float targetY);
bool TryChatter(const std::string& speakerCls, const Vector3& at, const char* event, const ChatterCtx& ctx = ChatterCtx());
void UpdateBattleChatter(float dt, const std::vector<PlacedInstance>& placedRef);

bool FireRayHitAIUnit(const Vector3& origin, const Vector3& dir, float maxRange,
    std::vector<PlacedInstance>& placedRef, size_t& outAIUnitIndex, float& outHitDist, bool& outHeadshot,
    size_t skipAIUnitIndex = SIZE_MAX);
bool FireRayHitPlayer(const Vector3& origin, const Vector3& dir, float maxRange,
    const Vector3& playerPos, float& outHitDist, bool& outHeadshot);

void QueueMuzzleFlash(const WeaponStats& w, float flashEnd, const Vector3& tip, const Vector3& dir);
void AdvanceActiveTracers(float deltaSec, std::vector<PlacedInstance>& placedRef);
void AddActiveTracer(const Vector3& origin, const Vector3& dir, float totalDist, float r, float g, float b,
                     GLuint texId, bool isRocket = false, const std::string& impactFx = std::string());
void CutTracerBySerial(uint32_t serial, const Vector3& at);
void SetNewestTracerShape(const WeaponStats& w);

extern std::string g_playerClassName;
extern std::string g_playerLoadoutClass;
extern float g_chatterClock, g_chatterQuietUntil;
extern int g_playerChatterStreak;
extern int g_playerChatterTarget;
extern bool g_damageHeadshot;
extern std::vector<std::array<float, 8>> g_boltImpactLights;
extern std::vector<ActiveTracer> g_activeTracers;
extern std::vector<MuzzleFlashDraw> g_flashDraws;
extern float g_playerFlashEnd;
extern Vector3 g_playerFlashDir;
extern float g_flashClock;
extern bool g_aibeamDbg;
extern bool g_beamOneShotDbg;
extern std::vector<ActiveBeam> g_beams;
extern Vector3 g_beamLastFired;
