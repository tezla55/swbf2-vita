#pragma once

#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <psp2/ctrl.h>
#include <psp2/touch.h>
#include <psp2/motion.h>
#include <psp2/io/fcntl.h>
#include <sys/stat.h>
#include <psp2/io/stat.h>
#include <psp2/net/net.h>
#include <psp2/net/netctl.h>
#include <psp2/sysmodule.h>
#include <psp2/appmgr.h>
#include <psp2/audioout.h>
#include <vitaGL.h>
#ifndef SWBF2_HEADLESS
#include <psp2/gxm.h>
#endif
#include <cmath>
#ifdef SWBF2_HEADLESS
extern "C" uint64_t swbf2_headless_real_us(void);
static inline uint64_t PerfRealUs() { return swbf2_headless_real_us(); }
#else
static inline uint64_t PerfRealUs() { return sceKernelGetProcessTimeWide(); }
#endif
#include <atomic>
#include <cstdio>
#include <cstdarg>
#include <cstring>
#include <cctype>
#include "retail_soldier_collision.h"
#include "game_rules.h"
#include <cstdlib>
#include <malloc.h>
#include <array>
#include <vector>
#include <string>
#include <unordered_map>
#include <sstream>
#include <unordered_set>
#include <queue>
#include <deque>
#include <functional>
#include <algorithm>
#include "retail_barrier_leg.h"
#include "combo.h"
#include "combo_run.h"
#include "retail_ai_aim.h"
#include <set>
#include <strings.h>
#include <map>

#include <LibSWBF2/LibSWBF2.h>
#include <LibSWBF2/Hashing.h>
#include <LibSWBF2/Wrappers/Config.h>
#include <LibSWBF2/Wrappers/AnimationSkeleton.h>
#include <LibSWBF2/Wrappers/Sound.h>
#include <LibSWBF2/Wrappers/SoundBank.h>
#include <LibSWBF2/Chunks/LVL/sound/SampleBankData.h>
#include <LibSWBF2/Wrappers/SoundStream.h>
#include <LibSWBF2/IO/MemoryMappedReader.h>

extern "C" {
#include "lua.h"
#include "lauxlib.h"
#include "lualib.h"
}

using LibSWBF2::Wrappers::Level;
using LibSWBF2::Wrappers::Model;
using LibSWBF2::Wrappers::Segment;
using LibSWBF2::Wrappers::Material;
using LibSWBF2::Wrappers::Texture;
using LibSWBF2::Wrappers::World;
using LibSWBF2::Wrappers::Instance;
using LibSWBF2::Wrappers::Region;
using LibSWBF2::Wrappers::Terrain;
using LibSWBF2::Wrappers::Script;
using LibSWBF2::Wrappers::EntityClass;
using LibSWBF2::Wrappers::Config;
using LibSWBF2::Wrappers::Field;
using LibSWBF2::EConfigType;
using LibSWBF2::Types::List;
using LibSWBF2::Types::String;
using LibSWBF2::Types::Vector3;
using LibSWBF2::Types::Vector4;
using LibSWBF2::Types::Vector2;
using LibSWBF2::ETopology;
using LibSWBF2::ETextureFormat;
using LibSWBF2::EMaterialFlags;
using LibSWBF2::Wrappers::Bone;
using LibSWBF2::Wrappers::CollisionMesh;
using LibSWBF2::Wrappers::CollisionPrimitive;
using LibSWBF2::ECollisionPrimitiveType;
using LibSWBF2::Wrappers::VertexWeight;
using LibSWBF2::Wrappers::AnimationBank;
using LibSWBF2::Wrappers::Sound;
using LibSWBF2::Wrappers::SoundBank;
using LibSWBF2::Wrappers::SoundStream;
using LibSWBF2::MemoryMappedReader;
using LibSWBF2::ESoundFormat;
using LibSWBF2::CRC;
using LibSWBF2::CRCChecksum;

inline constexpr int SCREEN_W = 960;
inline constexpr int SCREEN_H = 544;
inline constexpr const char* LOG_PATH = "ux0:data/swbf2/swbf2render.log";

inline constexpr const char* GAME_DATA_ROOT = "ux0:data/swbf2/GameData/data/_lvl_pc/";
inline const std::string GEO_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/geo.lvl";
extern std::set<std::string> g_localSideLvls;
inline const std::string REPSHELL_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/repshell.lvl";
inline const std::string INGAME_LVL_PATH = std::string(GAME_DATA_ROOT) + "ingame.lvl";
inline const std::string CORE_LVL_PATH = std::string(GAME_DATA_ROOT) + "core.lvl";
inline const std::string MISSION_LVL_PATH = std::string(GAME_DATA_ROOT) + "mission.lvl";

inline const std::string CIS_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/cis.lvl";
inline const std::string REP_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/rep.lvl";

inline const std::string TUR_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/tur.lvl";
inline const std::string JED_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/jed.lvl";
inline const std::string ALL_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/all.lvl";
inline const std::string IMP_LVL_PATH = std::string(GAME_DATA_ROOT) + "side/imp.lvl";

inline const std::string GEO_SOUND_LVL_PATH = std::string(GAME_DATA_ROOT) + "sound/geo.lvl";

inline const std::string COMMON_BNK_PATH = std::string(GAME_DATA_ROOT) + "sound/common.bnk";

inline const std::string GLOBAL_LVL_PATH = std::string(GAME_DATA_ROOT) + "sound/global.lvl";

inline constexpr bool ENABLE_PLACEHOLDER_CHARACTERS = false;

extern uint64_t g_throwTouchUs;

inline constexpr const char* NET_LOG_PC_IP = "192.168.0.2";

#define SWBF2_BUILD_MILESTONE 547
inline constexpr uint16_t NET_LOG_PORT = 9999;

void InitNetLog();
void NetLogSend(const char* text);

extern FILE* g_log;

void logf(const char* fmt, ...);
void checkpoint(const char* msg);
void checkpointf(const char* fmt, ...);

extern std::vector<std::string> g_pendingCheckpoints;

inline constexpr bool kDiagVerbose = false;
extern bool g_heroAiDiag;
extern bool g_meleePrevOld;
extern bool g_poseDump;
extern bool g_vehPoseOldDbg;
extern bool g_staminaOldDbg;
extern bool g_sprintFireOldDbg;
extern bool g_bargeDiag;
extern bool g_animProbe;
extern bool g_holdHeroMove;
extern bool g_walkStrideCapDbg;

extern uint64_t g_loadStartTime;

struct DataFileRequest
{
    std::string lvlFile;
    std::vector<std::string> subResources;
};
extern std::vector<DataFileRequest> g_dataFileManifest;
extern std::vector<DataFileRequest> g_audioManifest;

void logMallinfo(const char* label);

struct SharedLevel
{
    std::string key;
    Level* lvl = nullptr;
    bool whole = false;
    std::set<uint32_t> loaded;
    std::set<uint32_t> inFile;
    uint32_t served = 0, released = 0;
};
extern std::vector<SharedLevel> g_sharedLevels;

std::string NormalizeLvlKey(const char* path);

struct LvlTexPixels { uint16_t w = 0, h = 0; std::vector<uint8_t> px; };
extern std::map<std::string, LvlTexPixels> g_lvlTexPixels;
void GrabLvlTexture(const Level* lvl, const char* name);

#include "port_types.h"

Vector4 QuatMultiply(const Vector4& a, const Vector4& b);
inline constexpr float SEGMENT_GRID_CELL = 4.0f;
extern bool g_flyBubbleOld;
extern bool g_boardLiveOldDbg;
bool PointInRegion(const Vector3& regionPos, const Vector4& regionRot, const Vector3& regionSize,
    const std::string& regionType, const Vector3& worldPoint);
Vector3 QuatRotateVector(const Vector4& q, const Vector3& v);
int64_t PackGridCell(int32_t cx, int32_t cz);
bool SaberOldToken();
bool GrievOldToken();
const LayeredAnim& ResolveSoldierAnimForCharacter(AnimCategory cat, const char* characterType,
                                                  int weaponType, AnimPosture posture, const char* anim);
const ResolvedAnim& PickSingleLayerClip(const LayeredAnim& la);
int AnimWeaponTypeForWeapon(const WeaponStats& w);

void DriveFlyerVehicle(size_t vi, float thr, float str, float trn, float pit, bool boost, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef);
void DriveHoverVehicle(size_t vi, float moveX, float moveY, float turnIn, float pitchIn, bool boost, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef);
void CapResolvedVelocity(float& vx, float& vz, float wantX, float wantZ, float topSpeed);
Vector4 VehicleYawQuat(float yaw);
void ResolveSoldierCollision(Vector3& pos, float feetY, float headY,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    const char* debugTag, size_t selfIndex, float radius, float stepReach);
bool GetTerrainHeightAt(const TerrainData& td, float x, float z, float& outY, Vector3& outNormal, uint32_t& hintTriangle);
bool GetCombinedGroundHeightAt(const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
    const std::vector<PlacedInstance>& placed, float x, float currentY, float z,
    uint32_t& terrainHint, float& outY, Vector3& outNormal, size_t selfIndex = SIZE_MAX,
    bool recordDiag = false, bool aiWalker = false, bool* outRefusedStep = nullptr);
Vector3 GetForward(float yaw, float pitch);
Vector3 GetRight(float yaw);
extern float g_camRoll, g_camRollAt;
float CamRollNow();

extern std::map<std::string, VehicleClassDef> g_vehicleClassDefs;
extern std::vector<VehicleState> g_vehicles;
extern int g_playerVehicle;
extern int g_playerSeat;
extern bool g_walkRampDbg;

extern std::vector<float> g_ivNormalX, g_ivNormalZ;
extern std::vector<int8_t> g_ivDir;
extern bool g_infVehDbg;
extern bool g_infVehOldDbg;
extern uint32_t g_ivContactFrames, g_ivOverlapFrames, g_ivPushFrames, g_ivContactUnits, g_ivPushUnits, g_ivSteerFrames;
extern std::vector<float> g_ivHull;
extern uint32_t g_ivInsideFrames, g_ivTouchFrames;
extern std::vector<uint16_t> g_ivPushRun;
extern std::vector<uint8_t> g_ivPushGap;
extern std::vector<uint8_t> g_ivPushTold;
extern std::vector<uint16_t> g_ivPushSteer;
extern uint32_t g_ivLongPush;
extern float g_ivPushRunMax;
extern std::vector<int32_t> g_ivHullIdx;

extern bool g_failSteerOn;
extern bool g_failSteerDbg;
extern uint32_t g_fsFailPlans;
extern uint32_t g_fsHalts;
extern uint32_t g_fsRepicks;
extern uint32_t g_fsDirTests;
extern uint32_t g_fsDirHalts;
extern bool g_fsVehOnly;

void ApplyDamageToAIUnit(size_t aiUnitIndex, float damage, std::vector<PlacedInstance>& placedRef);
void ApplyDamageToVehicle(size_t vi, float damage, std::vector<PlacedInstance>& placedRef, const char* source);
void FireObjectKillNameExternal(const std::string& name, int killerChar = -1);
extern bool g_beamCreditOld;
extern std::map<std::string, unsigned> g_flyHitsBySrc;
extern std::map<std::string, float> g_playerDmgBySrc; extern std::map<int, float> g_playerDmgByShooter;
float MissionClockSec();
void SetReticuleHitColorForTeam(int team);
extern const char* g_damageSource;
extern float g_playerBlastDamagePending;
extern Vector3 g_playerBlastPushPending;
extern Vector3 g_playerBlastPos;
extern bool g_playerBlastPosValid;
extern int g_playerTeamForScripts;
extern float g_reticuleHitTimer, g_reticuleCritTimer;

extern float g_aiClock;
int TeamAliveForSpawnGate(int team);
int TeamTicketsLeft(int team);
extern int g_aiAliveCap;
extern bool g_spaceAssaultOn;
extern int g_damageByAi;
extern bool g_damageByPlayer;
extern bool g_respawnDbg;
extern std::vector<CommandPostState> g_commandPosts;
extern std::vector<VehicleSpawnState> g_vehicleSpawns;
extern SpawnClock g_spawnClock[8];
extern uint32_t g_spawnRefuse[8][4];

extern std::vector<TeamInfo> g_teams;
enum GcBonusId { GCB_NONE = 0, GCB_ENERGY, GCB_SUPPLIES, GCB_GARRISON, GCB_AUTOTURRETS, GCB_BACTA, GCB_SHIELDING, GCB_SABOTAGE, GCB_BLASTERS, GCB_LEADER, GCB_COUNT };
int GcBonusOf(int team);
bool GcTeamBonus(int team, int bonus);
float GcSpawnHealthScale(int team);
int GcSuppliesClipScale(int team);
float GcEnergyRestoreScale(int team);
bool GcSabotageHits(int vehicleTeam);
extern int g_bonusDmgTeam;
struct BonusDamageScope { int keep; explicit BonusDamageScope(int team) : keep(g_bonusDmgTeam) { g_bonusDmgTeam = team; } ~BonusDamageScope() { g_bonusDmgTeam = keep; } };
void GcBonusResetHook();
extern std::vector<TimerState> g_timers;
extern std::vector<CriticalSystemState> g_criticalSystems;
extern std::vector<ScriptEntityInfo> g_scriptEntities;
extern std::map<std::string, int> g_scriptEntitiesByName;
extern std::set<std::string> g_killedObjectNames;
extern bool g_padKillOld;
extern std::map<std::string, int> g_scriptObjectTeam;
extern std::map<std::string, float> g_cpBleedValueByFaction;
extern std::vector<PlacedInstance> const* g_placedForScripts;
extern const std::vector<PlacedInstance> g_emptyPlaced;
int CriticalSystemByName(const std::string& name);
void MatchEndLog(const char* what, int team, int score);
enum SpacePtsSrc { SPTS_SYSTEM = 0, SPTS_VEHICLE = 1, SPTS_INFANTRY = 2, SPTS_SCRIPT = 3, SPTS_OTHER = 4, SPTS_SRC_COUNT = 5 };
void SpacePtsCredit(int team, int pts, int src, const char* who);
void SpacePtsReport(const char* when);
struct CtfFlagState;
CtfFlagState* CtfFlagByName(const char* name);
void CtfResetFlag(CtfFlagState& f, const char* why);
void CtfKillFlagObject(CtfFlagState& f);

inline constexpr int REAL_AI_ALIVE_CAP_DEFAULT = 16;

inline constexpr int MAX_VOICES = 24;
inline constexpr size_t MAX_BLAST_FLASHES = 16;
inline constexpr float VEHICLE_PARK_Y = -10000.0f;
inline constexpr int SOUND_OWNER_NONE = -1;
extern ActiveVoice g_voices[MAX_VOICES];
extern SceUID g_audioMutex;
extern std::map<std::string, int> g_soundClipIndexByName;
float EvalGraph(const EngineGraph& g, float x);
extern const EngineGraph kTurnOnGain, kTurnOnPitch, kTurnOffGain, kTurnOffPitch;
extern const EngineDef kEngineDefs[];
extern const int kEngineDefCount;
enum VehicleCue { VEH_CUE_TAKEOFF, VEH_CUE_LAND, VEH_CUE_TURN_ON, VEH_CUE_TURNING_OFF, VEH_CUE_TURN_OFF,
                  VEH_CUE_TRICK, VEH_CUE_FLIP, VEH_CUE_COLLISION, VEH_CUE_COUNT };
const EngineDef* FindEngineDef(const std::string& cls);
bool PlayVehicleCue(const std::string& cls, VehicleCue cue, float gain = 1.0f, float pitch = 1.0f,
                    const Vector3* srcPos = nullptr, bool fromPlayer = false);
void NotePlayerCue(VehicleCue cue);
void FlyerBoostSounds(const std::string& cls, float speedNorm, float prevSpeedNorm,
                      const Vector3* srcPos = nullptr);
extern bool g_flySoundDbg;
extern bool g_flySoundOldDbg;
extern bool g_cueDistOldDbg;
bool PlaySoundClip(int clipIndex, float volume = 1.0f, int ownerId = SOUND_OWNER_NONE, float rate = 1.0f);
Vector4 QuatSlerp(const Vector4& a, const Vector4& bIn, float t);
void ReskinModelFromBones(ModelData& md, const List<Bone>& bones,
    CRCChecksum attachBoneCRC, BoneWorldTransform* outAttachTransform, bool* outFound,
    CRCChecksum extraBoneCRC = 0, BoneWorldTransform* outExtra = nullptr, bool* outExtraFound = nullptr);
std::vector<BoneWorldTransform> ComputeBoneWorldTransforms(const List<Bone>& bones);
bool VehicleHasGunnerAboard(const VehicleState& v);
extern CRCChecksum g_riderClipByPlaced[4096];
extern const CRCChecksum ANIM_MINIGUN_9POSE;
extern bool g_taunRateOldDbg;
extern bool g_taunSeatStaticDbg;
extern bool g_taunAiSeatDbg;
extern bool g_riderExposeOldDbg;
extern bool g_seatVisOldDbg;
extern bool g_seatTiltOldDbg;
extern bool g_pilotDeleteOldDbg;
extern bool g_playerPilotDeleted;
extern Vector3 g_playerPilotDeletedAt;
extern bool g_laatBallDbg;
extern bool g_laatBallOldDbg;
extern bool g_laatBallPitchOldDbg;
extern bool g_ballGunnerDbg;
extern Vector4 g_ballGunnerMountQ;
extern int g_ballGunnerMountSeat;
extern bool g_taunRideDbg;
extern std::map<std::string, UnitLoadout> g_unitClassLoadout;
bool IsFriend(int a, int b);
bool IsHostile(int a, int b);
bool IsCombatTeam(int team);
bool IsCapturingTeam(int team);
int ConOptionReinforcementMult();
bool PointBlockedByBarrier(float x, float z, float unitRadius);
Vector4 ModelQuatFromFacingYaw(float facingYaw);
bool FireRayHitTest(const Vector3& origin, const Vector3& dir, float maxRange,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    float& outHitDist, Vector3& outHitPoint, size_t selfIndex = SIZE_MAX,
    bool blockOnWalkable = true, size_t* outPlacedIndex = nullptr,
    bool frontOnly = false, bool staticsOnly = false, bool exactCells = false,
    bool vehicleLayer = false, bool anyHit = false);
void AwardVehicleKill(const VehicleState& v, bool empty);
extern int g_playerTeam;
extern WeaponStats g_playerWeapon;
extern bool g_playerWeaponValid;
extern bool g_playerAliveForAI;
extern float g_maxFlyHeight;
extern uint32_t g_whyHist[2][32];
extern uint32_t g_whyTgt[8];
extern uint32_t g_hintAtFrames, g_hintPicks, g_hintGiveUps;
extern std::vector<AIUnitState> g_aiUnits;
extern std::vector<BlastFlash> g_blastFlashes;
void ApplyRealExplosion(const Vector3& centre, const WeaponStats& wpn,
                        std::vector<PlacedInstance>& placedRef,
                        size_t shooterAiIndex, bool excludePlayerOwner);
int FindExpSoundDef(const std::string& prop);
bool PlayExplosionSound(int def, float dist);
void PlayVehicleHurtSound(const std::string& prop, const Vector3& at);
extern bool g_collideAsVehicle;
extern int g_lastPlayerAttackerAi;
extern int g_vehicleShooter;
extern bool g_playerVehicleKilled;
extern bool g_spawnCountOld;
extern bool g_vehSpawnOld;
extern bool g_vehSpawnDbg;

enum TroopVoiceMode { VOICE_ANY = 0, VOICE_HURT = 1, VOICE_DEATH = 2 };
struct TroopVoiceData;
void UpdateBoltHums();
float PlayerShieldAbsorb(float damage);
void AiOnDamagedByPlayer(size_t victim, const std::vector<PlacedInstance>& placedRef);
const TroopVoiceData& ClassPainVoice(const std::string& cls, int team, bool death);
void PlayTroopVoice(const TroopVoiceData& data, int ownerId, float volume, int mode = VOICE_ANY);
bool RequestVoiceOver(const std::string& cueName, float gain = 1.0f);
bool VoiceOverQueueIdle();
bool VoiceStreamComplete(const std::string& streamName, bool& known);
int VoGenFind(const std::string& n);
void SpawnEffect(const std::string& name, const Vector3& at, size_t maxLive = 24);
bool UiPausesGame();
void HandleAIUnitDeath(size_t aiUnitIndex, std::vector<PlacedInstance>& placedRef);
void CampFireObjectKill(const std::string& cls, const std::string& name, int team, int killerChar, const char* weapon);
bool CampKillRecordTeam(lua_State* L, int i, int& team);
void CampFireChangeClass(void* character);
void CampFireEnterVehicle(void* character, const std::string& vehicleName);
void CampFireObjectRepair(const std::string& name, int characterIdx);
void CampFireFinishCaptureName(const char* cpName);
extern float g_vehGyroYaw, g_vehGyroPitch;
extern bool g_vehGyroPitchOldDbg;
extern bool g_repairLockOldDbg, g_repairLockLog;
bool RespawnKilledObject(const std::string& name);
void CampFireObjectRespawn(const std::string& name);
void CampFireLandedFlyer(void* character, const std::string& flyerName);
void CampFireObjectInit(const std::string& name);
void NoteAttackerHint(int ai, const Vector3& at);
bool DirectHitStation(size_t placedIdx, float damage, float buildingScale,
                      std::vector<PlacedInstance>& placedRef, const char* source);
void PlayerHitMarker(int targetTeam, bool critical);
bool JetRocketTrace();
extern std::vector<ActiveOrdnance> g_activeOrdnance;
extern const TerrainData* g_rscTerrain;
extern std::vector<WeaponStats> g_weaponTable;
extern std::map<std::string, size_t> g_classBodyModel;
extern float g_aiViewMultiplierLua;
extern float g_playerOffenseMult;
extern Vector3 g_listenerPos;
extern bool g_listenerValid;
extern bool g_hitVehSndDbg;
extern const int g_fightOff;
extern const VoGenCue kVoGenCues[];
extern const ExpSoundDef kExpSoundDefs[];

inline constexpr size_t MODEL_LOAD_FAILED = (size_t)-1;
inline constexpr int AI_VOICE_OWNER_BASE = 3000000;

inline const RenderPass PASS_WORLD_BASELINE =
    { false, true, true, false, true, true, false,
      GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };
inline const RenderPass PASS_TRACER =
    { false, true, true, true, false, true, true,
      GL_SRC_ALPHA, GL_ONE, 1.0f, 1.0f, 1.0f, 1.0f, GL_MODELVIEW };

void ApplyPass(const RenderPass& p);
extern bool g_worldAlphaMask;
void Mat4MultiplySm(const float a[16], const float b[16], float out[16]);
bool CompileSkinShader(GLuint sh, const char* src, const char* what);
GLuint LvlTex(const char* name);
void GodrayDir(float d[3]);
extern FogCloudFx g_fogCloud;
extern bool g_fogCloudEnabled;
extern PrecipFx g_precip;
extern WindFx g_wind;
struct RainShadow { Vector3 pos; Vector4 rot; Vector3 size; bool cyl; }; extern std::vector<RainShadow> g_rainShadows;
extern WaterFx g_water;
extern GodrayFx g_godray;
extern bool g_godCover;
extern SkySceneInfo g_skyScene;
extern float g_sunWorldDir[3];
extern float g_fogColor[4];
extern float g_fogStart;
extern float g_fogEnd;
extern float g_skyFarU[4];
extern float g_fogBand[2];
extern int g_dbgSkip;
extern int g_waterDbg;
extern int g_ordHumClip[2][2];

float RealExplosionFalloff(float dist, float inner, float outer);

void CampInstallEntities(lua_State* L);
bool CampIsAIUnitPlaced(size_t placedIdx);
void ResolvePlacedDestructibles();
bool SpaceSystemDamageHit(size_t placedIdx, float damage, int attackerTeam, const char* source, int* outTeam, bool byPlayer);
bool SpaceBuildingDamageHit(size_t placedIdx, float damage, int attackerTeam, const char* source, bool byPlayer);
extern std::vector<PlacedDestructibleState> g_placedDestructibles;
extern void* g_playerSoldierForScripts;
inline void PushCharacter(lua_State* L, void* h)
{
    if (h == nullptr) lua_pushnil(L);
    else if (h == g_playerSoldierForScripts) lua_pushnumber(L, 0);
    else lua_pushnumber(L, (lua_Number)(uintptr_t)h);
}
inline void* ReadCharacter(lua_State* L, int idx)
{
    if (lua_type(L, idx) == LUA_TNUMBER)
    {
        const int n = (int)lua_tonumber(L, idx);
        if (n == 0) return g_playerSoldierForScripts;
        return n > 0 ? (void*)(uintptr_t)n : nullptr;
    }
    if (lua_type(L, idx) == LUA_TLIGHTUSERDATA) return lua_touserdata(L, idx);
    return nullptr;
}
extern rsc::World g_rscWorld;
void UpdateRetailVehicleBodies(const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
                               const Vector3& playerPos);
bool DeepestVehicleContact(int vi, const Vector3& pos, float r, Vector3& nOut, float& depthOut);

static const std::string& AutotestText()
{
    static std::string s_text;
    static bool s_read = false;
    if (!s_read)
    {
        s_read = true;
        if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r"))
        {
            char buf[4096];
            size_t n = 0;
            while (s_text.size() < 65536 && (n = fread(buf, 1, sizeof(buf), f)) > 0) s_text.append(buf, n);
            fclose(f);
        }
    }
    return s_text;
}
static bool AutotestHas(const char* want) { return AutotestText().find(want) != std::string::npos; }

extern uint32_t g_mgObjHits[8];
extern double g_mgObjDamage[8];
