#include "split/port_state.h"

std::set<std::string> g_localSideLvls;

uint32_t g_mgObjHits[8] = {};
double g_mgObjDamage[8] = {};

uint64_t g_throwTouchUs = 0;

static int g_netLogSock = -1;
static SceNetSockaddrIn g_netLogAddr;
static char g_netInitMem[256 * 1024];

void InitNetLog()
{
    if (sceSysmoduleLoadModule(SCE_SYSMODULE_NET) < 0) return;

    SceNetInitParam netInitParam;
    netInitParam.memory = g_netInitMem;
    netInitParam.size = sizeof(g_netInitMem);
    netInitParam.flags = 0;
    if (sceNetInit(&netInitParam) < 0) return;
    if (sceNetCtlInit() < 0) return;

    g_netLogSock = sceNetSocket("netlog", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);
    if (g_netLogSock < 0) { g_netLogSock = -1; return; }

    memset(&g_netLogAddr, 0, sizeof(g_netLogAddr));
    g_netLogAddr.sin_family = SCE_NET_AF_INET;
    g_netLogAddr.sin_port = sceNetHtons(NET_LOG_PORT);
    if (sceNetInetPton(SCE_NET_AF_INET, NET_LOG_PC_IP, &g_netLogAddr.sin_addr) <= 0)
    {
        sceNetSocketClose(g_netLogSock);
        g_netLogSock = -1;
    }
}

static int  g_netLogStrikes = 0;
static bool g_netLogDisabled = false;

void NetLogSend(const char* text)
{
    if (g_netLogSock < 0 || g_netLogDisabled) return;
    const uint64_t t0 = sceKernelGetProcessTimeWide();
    sceNetSendto(g_netLogSock, text, (unsigned int)strlen(text), 0,
        (SceNetSockaddr*)&g_netLogAddr, sizeof(g_netLogAddr));
    const uint64_t elapsedUs = sceKernelGetProcessTimeWide() - t0;
    if (elapsedUs > 2000)
    {
        if (++g_netLogStrikes >= 8)
        {
            g_netLogDisabled = true;
        }
    }
    else if (g_netLogStrikes > 0)
    {
        g_netLogStrikes--;
    }
}

FILE* g_log = nullptr;

static std::atomic_flag g_logWriteLock = ATOMIC_FLAG_INIT;
struct LogWriteGuard { LogWriteGuard() { while (g_logWriteLock.test_and_set(std::memory_order_acquire)) sceKernelDelayThread(50); } ~LogWriteGuard() { g_logWriteLock.clear(std::memory_order_release); } };
static bool LoadLogBuffered()
{
    static int s = -1;
    if (s < 0) { SceIoStat st; s = sceIoGetstat("ux0:data/swbf2/syncload", &st) >= 0 ? 0 : 1; }
    if (s == 0) return false;
    static uint64_t s_last = 0;
    const uint64_t now = sceKernelGetProcessTimeWide();
    if (now - s_last > 2000000) { s_last = now; return false; }
    return true;
}
void logf(const char* fmt, ...)
{
    if (g_log == nullptr) return;
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    { LogWriteGuard lg;
      fputs(buf, g_log);
      if (!LoadLogBuffered()) fflush(g_log); }
    NetLogSend(buf);
}

std::vector<std::string> g_pendingCheckpoints;

void checkpoint(const char* msg)
{
    if (g_log != nullptr)
    {
        NetLogSend(msg);
        LogWriteGuard lg;
        fprintf(g_log, "%s\n", msg);
        if (!LoadLogBuffered()) fflush(g_log);
        return;
    }
    if (g_pendingCheckpoints.size() < 512)
    {
        g_pendingCheckpoints.push_back(msg);
    }
}

void checkpointf(const char* fmt, ...)
{
    char buf[512];
    va_list args;
    va_start(args, fmt);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    checkpoint(buf);
}

bool g_heroAiDiag = false;
bool g_meleePrevOld = false;
bool g_staminaOldDbg = false;
bool g_sprintFireOldDbg = false;
bool g_bargeDiag = false;
bool g_animProbe = false;
bool g_holdHeroMove = false;
bool g_walkStrideCapDbg = false;
bool g_heroFfOldDbg = false;
bool g_heroFfDbg = false;

uint64_t g_loadStartTime = 0;

std::vector<DataFileRequest> g_dataFileManifest;
std::vector<DataFileRequest> g_audioManifest;

std::vector<SharedLevel> g_sharedLevels;

std::string NormalizeLvlKey(const char* path)
{
    std::string k = path ? path : "";
    for (char& c : k) { if (c == '\\') c = '/'; c = (char)tolower((unsigned char)c); }
    const size_t at = k.find("_lvl_pc/");
    if (at != std::string::npos) k = k.substr(at + 8);
    return k;
}

std::map<std::string, LvlTexPixels> g_lvlTexPixels;

std::vector<float> g_ivNormalX, g_ivNormalZ;
std::vector<int8_t> g_ivDir;
bool g_infVehDbg = false;
bool g_infVehOldDbg = false;
uint32_t g_ivContactFrames = 0, g_ivOverlapFrames = 0, g_ivPushFrames = 0, g_ivContactUnits = 0, g_ivPushUnits = 0, g_ivSteerFrames = 0;
std::vector<float> g_ivHull;
uint32_t g_ivInsideFrames = 0, g_ivTouchFrames = 0;
std::vector<uint16_t> g_ivPushRun;
std::vector<uint8_t> g_ivPushGap;
std::vector<uint8_t> g_ivPushTold;
std::vector<uint16_t> g_ivPushSteer;
uint32_t g_ivLongPush = 0;
float g_ivPushRunMax = 0.0f;
std::vector<int32_t> g_ivHullIdx;

bool g_failSteerOn = false;
bool g_failSteerDbg = false;
uint32_t g_fsFailPlans = 0, g_fsHalts = 0, g_fsRepicks = 0, g_fsDirTests = 0, g_fsDirHalts = 0;
bool g_fsVehOnly = false;

bool g_seatInitOldDbg = false;
bool g_pilotExposeOldDbg = false;
bool g_seatVisOldDbg = false;
bool g_seatTiltOldDbg = false;
bool g_pilotDeleteOldDbg = false;
bool g_playerPilotDeleted = false;
Vector3 g_playerPilotDeletedAt = Vector3(0.0f, 0.0f, 0.0f);
bool g_laatBallDbg = false;
bool g_laatBallOldDbg = false;
bool g_laatBallPitchOldDbg = false;
bool g_ballGunnerDbg = false;
Vector4 g_ballGunnerMountQ;
int g_ballGunnerMountSeat = -1;
bool g_vehDisableOld = false;
float g_vehGyroYaw = 0.0f, g_vehGyroPitch = 0.0f;
bool g_vehGyroPitchOldDbg = false;
bool g_repairLockOldDbg = false;
bool g_repairLockLog = false;
bool g_flyBailOldDbg = false;
bool g_bailAlwaysOldDbg = false;
bool g_aiOpenRadOldDbg = false;
bool g_aidiffDbg = false;
bool g_landExitOldDbg = false;
size_t g_playerHiltsAppended = 0;
Vector3 g_padPlayerPos = Vector3(0.0f, 0.0f, 0.0f); bool g_padPlayerOnFoot = false;
bool g_flyCrashOldDbg = false;
bool g_pilotSwapOldDbg = false;
bool g_pilotSwapDbg = false;
bool g_aiEvadeOldDbg = false;
bool g_aiEvadeDbg = false;
bool g_walkTurnOldDbg = false;
