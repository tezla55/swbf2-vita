
#pragma once

float VehicleBoardingGap(size_t vi, const Vector3& p, const std::vector<ModelData>& uniqueModels,
                         const std::vector<PlacedInstance>& placedRef);
bool RetailBoardContact(size_t vi, const Vector3& p, const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placedRef);
bool RetailSeatContact(size_t vi, const Vector3& p, const std::vector<ModelData>& uniqueModels,
                       const std::vector<PlacedInstance>& placedRef);
int VehicleIndexForPlaced(size_t placedIdx);
void DestroyVehicle(size_t vi, std::vector<PlacedInstance>& placedRef, const char* why);
void RestoreTurret(size_t vi, std::vector<PlacedInstance>& placedRef, const char* why);
void UpdateVehicles(float deltaSec, std::vector<PlacedInstance>& placedRef);

bool SpaceHitFxOldToken();
extern float g_playerDamageFlashT, g_playerDamageFlashDur, g_playerDamageFlashAlpha;

extern bool g_hoverCapOldDbg;
extern bool g_spaceSpawnDbg;

extern std::vector<TowCableState> g_towCables;
TowCableState& TowCableFor(int vehicle);
bool TowLegColumns(const VehicleState& w, const PlacedInstance& wp, const std::vector<ModelData>& uniqueModels,
                   Vector3 legs[4], float& topY);
void UpdateTowCableOne(TowCableState& towCable, float dt, std::vector<PlacedInstance>& placedRef,
                       const std::vector<ModelData>& uniqueModels);
