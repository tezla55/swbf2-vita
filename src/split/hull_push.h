
#pragma once

extern Vector3 g_playerVehiclePush;
extern bool g_hullPushWallOld; extern uint32_t g_hullPushWallStops;
void PlayerHitMarker(int targetTeam, bool critical);
void UpdateVehicleContacts(float dt, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef);
void ResolveVehicleVehicleContacts(float dt, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef);

extern bool g_vehCollOldDbg;
extern bool g_vehPerfOld;
extern bool g_vehCollDbg;
extern bool g_vehCollAiDbg;
extern bool g_vehCollAabbDbg;
extern unsigned g_vehCollN, g_vehCollWinN;
extern unsigned g_vehCollPlayerHits;
extern float g_vehCollPlayerDmg;
extern float g_vehCollDmg, g_vehCollWinDmg, g_vehCollWinT;

extern bool g_walkNoRecDbg;
extern bool g_walkYieldDbg;
extern bool g_walkTurnClockDbg;
