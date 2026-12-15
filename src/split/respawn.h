#pragma once

void RespawnNoteVehicleDeath(size_t vi);
void RespawnNoteVehicleSpawned(int vi);
void RespawnNoteAiDeath(size_t aiIndex);
void RespawnNoteAiAlive(size_t aiIndex);
void RespawnInstrument(float dt, std::vector<PlacedInstance>& placedRef);

void VehSpawnInstrument(float dt, const std::vector<PlacedInstance>& placedRef);
extern bool g_aiBoardDbg;
extern bool g_aiBoardOldDbg;
extern std::vector<float> g_aiBoardSpawnT;
extern std::vector<char>  g_aiBoardTaken;
extern bool g_aiBoardHoldDbg;
extern int  g_aiBoardHoldRefusals;
void AiBoardNoteSpawn(int vi);
void AiBoardNoteAllSpawned();
void AiBoardInstrument(float dt);
float PointSegDistXZ(const Vector3& p, const Vector3& a, const Vector3& b);

extern bool g_laatCrewDbg;
extern bool g_laatCrewOldDbg;
extern unsigned g_laatCrewGate[8];
extern unsigned g_laatCrewShots[3];
extern unsigned g_laatCrewBoards;
extern unsigned g_laatCrewProbe;
extern unsigned g_laatCrewShotLines;
void LaatCrewInstrument(float dt, const std::vector<PlacedInstance>& placedRef);
extern bool g_board3Dbg;
extern float g_board3Stuck[3];
extern unsigned g_board3Boards[3];
void Board3Instrument(float dt, const std::vector<PlacedInstance>& placedRef);

extern bool g_seatGunDbg;
extern bool g_seatGunOldDbg;
extern float g_seatGunGunSec;
extern unsigned g_seatGunThinks, g_seatGunCandVeh, g_seatGunAcqVeh, g_seatGunAcq, g_seatGunShots;
void SeatGunInstrument(float dt);
