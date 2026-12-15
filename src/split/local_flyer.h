#pragma once

struct DekaLow { uint32_t crc = 0; int loco = 0; float lo = 1e30f, hi = -1e30f; uint32_t n = 0; };

void UpdateLocalFlyer(size_t n, AIUnitState& au, PlacedInstance& pi, std::vector<PlacedInstance>& placedRef,
                      const std::vector<ModelData>& uniqueModels, const TerrainData& terrainData, float dt,
                      const Vector3& playerPos);
void UpdateSaberAmbient();

int AiEngageMode(int styleN, float dist, float range, float openRadius);
void AiHearNoise(const Vector3& pos, int team, float r, size_t emitterAi,
                 const std::vector<PlacedInstance>& placedRef);
bool CaptureAgentIgnoresCombat(const AIUnitState& au, const std::vector<PlacedInstance>& placedRef,
                               const Vector3& playerPos);
void RandomWalkPick(AIUnitState& au);
void RetailNavFail(AIUnitState& au, int hub, const char* why = "");
int SquadFollowerCount();
void DekaLowNote(uint32_t crc, float lo, int loco);

extern DekaLow g_dekaLow[8];
extern int g_dekaLowN;
extern uint32_t g_aiFrameNo;
extern uint32_t g_autoFollowJoins;
extern bool g_dmHuntOldDbg;
extern uint32_t g_dmHuntOrders, g_dmHuntEnds;
extern bool g_dmHuntTrace;
extern bool g_retailNav;
extern uint32_t g_rnStuckEvents, g_rnBlockedEvents, g_rnArrivals;
extern uint32_t g_rwStarts, g_rwDone, g_rwTimeouts;
extern int g_squadCap;
extern bool g_squadHoldDone;
extern float g_squadHoldSec;
extern bool g_squadOldDbg;
extern bool g_squadTrace;
