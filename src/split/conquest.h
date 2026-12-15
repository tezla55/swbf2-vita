#pragma once

struct HudTimerSlot
{
    int timerIdx = -1;
    int kind = 0;
    int team = 0;
};

extern HudTimerSlot g_hudTimerSlot;
extern bool g_noVictoryTimerDbg;
extern bool g_hudTimerOldDbg;
extern bool g_hudTimerLogDbg;
extern int g_hudObjectiveTimerIdx;
extern bool g_showTimerOldDbg;
extern bool g_showTimerLogDbg;
extern int g_missionWinningTeam;
extern bool g_missionOver;
extern float g_matchOverAutoRestartTimer;
extern std::vector<int> g_onFinishCaptureRefs;
extern std::vector<int> g_onFinishNeutralizeRefs;
extern std::vector<int> g_onCharacterDeathRefs;
extern std::vector<int> g_onTicketCountChangeRefs;

CommandPostState* FindCommandPostByName(const char* name);
int HudTimerEvent(int viewerTeam, float& outSeconds, bool& outRunning);
void HudObjectiveTimerSet(int timerIdx);
int HudObjectiveTimerEvent(float& outSeconds, bool& outRunning);
int Lua_GetCommandPostBleedValue(lua_State* L);
int Lua_GetObjectTeam(lua_State* L);
int Lua_IsObjectAlive(lua_State* L);
int Lua_GetReinforcementCount(lua_State* L);
int Lua_GetNumTeamMembersAlive(lua_State* L);
int Lua_GetEntityName(lua_State* L);
int Lua_MissionVictory(lua_State* L);
int Lua_MissionDefeat(lua_State* L);
int Lua_SetDefeatTimer(lua_State* L);
int Lua_SetVictoryTimer(lua_State* L);
int Lua_SetMissionTimer(lua_State* L);
int Lua_OnFinishCapture(lua_State* L);
int Lua_OnFinishNeutralize(lua_State* L);
int Lua_OnCommandPostRespawn(lua_State* L);
int Lua_OnCommandPostKill(lua_State* L);
int Lua_OnCharacterDeath(lua_State* L);
int Lua_OnTicketCountChange(lua_State* L);
int Lua_ScriptCB_GetCONMaxTimeLimit(lua_State* L);
int Lua_ScriptCB_GetCONNumBots(lua_State* L);
int Lua_ScriptCB_SetNumBots(lua_State* L);
int ConOptionClockMinutes();
int ConOptionReinforcementMult();
int ConMaxTimeLimitSeconds();
