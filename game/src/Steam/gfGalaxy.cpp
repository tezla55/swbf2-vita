#include <string.h>

#include "Battlefront2/Source/NetSetup.h"
#include "PebbleFL/Common/PblUnicode.h"
#include "gfGalaxy.h"
#include "gfSteamAuth.h"
#include "Battlefront2/Source/NetMatch.h"

extern bool netLoginPending;
extern bool netLobbyRequestPending;
extern bool netLeavingLobby;
extern int netConnectState;
extern int netLoginFailureReason;
extern int netLobbyState;
extern int updatePercent;
extern unsigned __int64 netEnteredLobbyId;
extern unsigned __int64 netCreatedLobbyId;
extern char gLoginName[256];

namespace StatsManager
{
void Init();
}
void RemoveFoundGameByAddress(const NetAddr* address);
int __cdecl DecodeBase64(unsigned char* pOutput, unsigned int uiOutputCapacity, unsigned int* pOutputSize,
                       const unsigned char* pSource, unsigned int uiSourceSize);

unsigned int gListedLobbyCount;

void* GetGalaxyUser()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->User();
}

void* GetGalaxyFriends()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Friends();
}

void* GetGalaxyMatchmaking()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Matchmaking();
}

void* GetGalaxyStats()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Stats();
}

void* GetGalaxyNetworkingInterface()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Networking();
}

gf::GalaxyLobbyDataListener* gGalaxyLobbyDataListener;

gf::GalaxyLobbyCreatedListener* gGalaxyLobbyCreatedListener;

gf::GalaxyAuthListener* gGalaxyAuthListener;

gf::GalaxyLobbyListListener* gGalaxyLobbyListListener;

gf::GalaxyLobbyMemberStateListener* gGalaxyLobbyMemberStateListener;

gf::GalaxyLobbyLeftListener* gGalaxyLobbyLeftListener;

gf::GalaxyLobbyEnteredListener* gGalaxyLobbyEnteredListener;

gf::GalaxyLobbyOwnerChangeListener* gGalaxyLobbyOwnerChangeListener;

void gf::GalaxyAuthListener::OnAuthSuccess()
{
    netLoginPending = false;
    netLoginFailureReason = 0;
    strlcpy(&gLoginName[m_iViewport << 8], NetMatch::GetLoginOverrideName(m_iViewport), 256);

    void* pUser = GetGalaxyUser();

    NetMatch::SetLocalGSID(((galaxy::api::IUser*)pUser)->GetGalaxyID().ToUint64());

    StatsManager::Init();
    gf::friends::start();

    void* pFriends = GetGalaxyFriends();
    ((galaxy::api::IFriends*)pFriends)->DeleteRichPresence("connect");

    void* pStats = GetGalaxyStats();
    galaxy::api::GalaxyID self;
    self.value = 0;
    ((galaxy::api::IStats*)pStats)->RequestUserStatsAndAchievements(self);
}

void gf::GalaxyAuthListener::OnAuthFailure(int failureReason)
{
    netLoginPending = false;
    netLoginFailureReason = failureReason;
    gf::friends::stop();
}

void gf::GalaxyAuthListener::OnAuthLost()
{
    netLoginPending = false;
    netLoginFailureReason = 0;
    gf::friends::stop();
}

void gf::GalaxyLobbyCreatedListener::OnLobbyCreated(const galaxy::api::GalaxyID& lobbyID, int result)
{
    netLobbyRequestPending = false;
    if (!result)
    {
        netCreatedLobbyId = lobbyID.value;
    }
}

void gf::GalaxyLobbyLeftListener::OnLobbyLeft(const galaxy::api::GalaxyID& lobbyID, bool ioFailure)
{
    if (!netEnteredLobbyId)
    {
        netLobbyRequestPending = false;
        return;
    }
    if (netEnteredLobbyId != lobbyID.value)
    {
        return;
    }

    netLobbyRequestPending = false;
    netLobbyState = 0;
    netEnteredLobbyId = 0;
    netCreatedLobbyId = 0;
    if (!netLeavingLobby)
    {
        NetSetup::SetErrorMode(true);
        NetMatch::SetGameError("ifs.mp.joinerrors.connectlost", 6);
    }
    netLeavingLobby = false;
}

void gf::GalaxyLobbyMemberStateListener::OnLobbyMemberStateChanged(const galaxy::api::GalaxyID& lobbyID,
                                                                    const galaxy::api::GalaxyID& memberID,
                                                                    int memberStateChange)
{
}

void gf::GalaxyLobbyEnteredListener::OnLobbyEntered(const galaxy::api::GalaxyID& lobbyID, int result)
{
    if (netLobbyState != 3)
    {
        return;
    }
    netLobbyState = 0;
    netLobbyRequestPending = false;
    netConnectState = result;
    if (!result)
    {
        netEnteredLobbyId = lobbyID.value;
    }
}

void gf::GalaxyLobbyListListener::OnLobbyList(unsigned int lobbyCount, bool ioFailure)
{
    if (netLobbyState != 1)
    {
        return;
    }
    updatePercent = 0;
    netLobbyState = 2;
    gListedLobbyCount = lobbyCount;
    if (ioFailure)
    {
        return;
    }

    for (unsigned int i = 0; i < lobbyCount; ++i)
    {
        void* pMatchmaking = GetGalaxyMatchmaking();
        galaxy::api::GalaxyID lobby = ((galaxy::api::IMatchmaking*)pMatchmaking)->GetLobbyByIndex(i);
        NetAddr address;
        address.mGalaxyId = lobby;
        NetSetupP::AddGame(address);
        pMatchmaking = GetGalaxyMatchmaking();
        ((galaxy::api::IMatchmaking*)pMatchmaking)->RequestLobbyData(lobby);
    }
}

void gf::GalaxyLobbyDataListener::OnLobbyDataUpdated(const galaxy::api::GalaxyID& lobbyID,
                                                     const galaxy::api::GalaxyID& memberID)
{
    if (netLobbyState != 2 || !gListedLobbyCount)
    {
        return;
    }
    updatePercent += 100u / gListedLobbyCount;

    void* pMatchmaking = GetGalaxyMatchmaking();
    const unsigned int uCount = ((galaxy::api::IMatchmaking*)pMatchmaking)->GetLobbyDataCount(lobbyID);

    NetAddr address;
    address.mGalaxyId = lobbyID;
    FindGameData data;
    memset(&data, 0, sizeof(data));
    data.mNumPlayers = -1;
    FindGameRules rules;
    memset(&rules, 0, sizeof(rules));
    NetSessionId session;
    NetSetup::GetPrevSessionId(&session);
    NetKey key;

    bool bDrop = false;
    for (unsigned int i = 0; i < uCount; ++i)
    {
        char acKey[512] = "";
        char acValue[512] = "";
        pMatchmaking = GetGalaxyMatchmaking();
        if (!((galaxy::api::IMatchmaking*)pMatchmaking)->GetLobbyDataByIndex(
                lobbyID, i, acKey, sizeof(acKey), acValue, sizeof(acValue)))
        {
            continue;
        }

        if (!strcmp(acKey, "fgd_str_host_name"))
        {
            strncpy(data.mName, acValue, sizeof(data.mName));
        }
        else if (!strcmp(acKey, "fgd_str_game_type"))
        {
            strncpy(data.mMapType, acValue, sizeof(data.mMapType));
        }
        else if (!strcmp(acKey, "fgd_str_map_name"))
        {
            strncpy(data.mMapName, acValue, sizeof(data.mMapName));
        }
        else if (!strcmp(acKey, "fgr_bool_netAutoAim"))
        {
            rules.mAimAssist = gf::utils::FromString(acValue, rules.mAimAssist);
        }
        else if (!strcmp(acKey, "fgr_bool_netAutoAssignTeams"))
        {
            rules.mAutoTeams = gf::utils::FromString(acValue, rules.mAutoTeams);
        }
        else if (!strcmp(acKey, "fgr_bool_netTeamDamage"))
        {
            rules.mTeamDamage = gf::utils::FromString(acValue, rules.mTeamDamage);
        }
        else if (!strcmp(acKey, "fgd_bool_has_password"))
        {
            data.mLocked = gf::utils::FromString(acValue, data.mLocked);
        }
        else if (!strcmp(acKey, "fgr_int_netNumBots"))
        {
            rules.mNumAIUnits = gf::utils::FromString(acValue, rules.mNumAIUnits);
        }
        else if (!strcmp(acKey, "fgr_int_r0"))
        {
            rules.mNumReinforcements1 = gf::utils::FromString(acValue, rules.mNumReinforcements1);
        }
        else if (!strcmp(acKey, "fgr_int_r1"))
        {
            rules.mNumReinforcements2 = gf::utils::FromString(acValue, rules.mNumReinforcements2);
        }
        else if (!strcmp(acKey, "fgd_int_numPlayers"))
        {
            data.mNumPlayers = gf::utils::FromString(acValue, data.mNumPlayers);
        }
        else if (!strcmp(acKey, "fgd_int_netPlayerLimit"))
        {
            data.mMaxPlayers = gf::utils::FromString(acValue, data.mMaxPlayers);
        }
        else if (!strcmp(acKey, "fgd_int_serverType"))
        {
            data.mServerType = gf::utils::FromString(acValue, data.mServerType);
        }
        else if (!strcmp(acKey, "fgd_int_turns_per_second"))
        {
            gf::utils::FromString(acValue, 0);
        }
        else if (!strcmp(acKey, "fgr_int_netMinPlayersToAutoLaunchDedicated"))
        {
            rules.mMinPlayers = gf::utils::FromString(acValue, rules.mMinPlayers);
        }
        else if (!strcmp(acKey, "fgr_int_mDifficulty"))
        {
            rules.mAIDifficulty = gf::utils::FromString(acValue, rules.mAIDifficulty);
        }
        else if (!strcmp(acKey, "fgr_int_netShowNames"))
        {
            rules.mShowPlayerNames = gf::utils::FromString(acValue, rules.mShowPlayerNames);
        }
        else if (!strcmp(acKey, "fgr_int_gSpawnInvicibility"))
        {
            rules.mSpawnInvincibilityTime = gf::utils::FromString(acValue, rules.mSpawnInvincibilityTime);
        }
        else if (!strcmp(acKey, "fgr_int_netHeroesEnabled"))
        {
            rules.mHeroes = gf::utils::FromString(acValue, rules.mHeroes);
        }
        else if (!strcmp(acKey, "fgr_uint_netHeroRuleUnlock"))
        {
            rules.mHeroUnlockRule = gf::utils::FromString(acValue, rules.mHeroUnlockRule);
        }
        else if (!strcmp(acKey, "fgr_int_netHeroRuleUnlockVal"))
        {
            rules.mHeroUnlockRuleVal = gf::utils::FromString(acValue, rules.mHeroUnlockRuleVal);
        }
        else if (!strcmp(acKey, "fgr_uint_netHeroRuleTeam"))
        {
            rules.mHeroTeamRule = gf::utils::FromString(acValue, rules.mHeroTeamRule);
        }
        else if (!strcmp(acKey, "fgr_uint_netHeroRulePlayer"))
        {
            rules.mHeroPlayerRule = gf::utils::FromString(acValue, rules.mHeroPlayerRule);
        }
        else if (!strcmp(acKey, "fgr_uint_netHeroRuleRespawn"))
        {
            rules.mHeroRespawnRule = gf::utils::FromString(acValue, rules.mHeroRespawnRule);
        }
        else if (!strcmp(acKey, "fgr_uint_netHeroRuleRespawnVal"))
        {
            rules.mHeroRespawnRuleVal = gf::utils::FromString(acValue, rules.mHeroRespawnRuleVal);
        }
        else if (!strcmp(acKey, "galaxy_revision"))
        {
            data.mbVerMatch = gf::utils::FromString(acValue, 0) == 1;
        }
        else if (!strcmp(acKey, "galaxy_lobby_cancelled"))
        {
            bDrop = gf::utils::FromString(acValue, false);
            if (bDrop)
            {
                break;
            }
        }
        else if (!strcmp(acKey, "galaxy_lobby_password"))
        {
            unsigned int uHashSize = 0;
            DecodeBase64((unsigned char*)data.mGalaxyLobbyPasswordData, sizeof(data.mGalaxyLobbyPasswordData), &uHashSize,
                       (const unsigned char*)acValue, strlen(acValue));
            if (uHashSize != 64)
            {
                bDrop = true;
                break;
            }
        }
    }

    data.mName[sizeof(data.mName) - 1] = 0;
    data.mMapType[sizeof(data.mMapType) - 1] = 0;
    data.mMapName[sizeof(data.mMapName) - 1] = 0;
    pMatchmaking = GetGalaxyMatchmaking();
    const unsigned int uLobbyQuery = ((galaxy::api::IMatchmaking*)pMatchmaking)->GetNumLobbyMembers(lobbyID);

    if (bDrop || !uLobbyQuery || data.mNumPlayers < 0 || data.mServerType <= 0 || !data.mMapName[0])
    {
        RemoveFoundGameByAddress(&address);
        return;
    }
    data.mPingTime = 0.0f;
    NetSetupP::UpdateGame(address, &key, &session, NetSetup::GetGameVersion(), data, &rules);
}

void gf::GalaxyLobbyOwnerChangeListener::OnLobbyOwnerChanged(const galaxy::api::GalaxyID& lobbyID,
                                                             const galaxy::api::GalaxyID& newOwnerID)
{
    if (lobbyID.value != netEnteredLobbyId)
    {
        return;
    }
    void* pMatchmaking = GetGalaxyMatchmaking();
    ((galaxy::api::IMatchmaking*)pMatchmaking)->LeaveLobby(lobbyID);
}

void NetMatch::StartLogin(int iViewport, bool bArg2, char const* pcArg3, char const* pcArg4,
                char const* pcArg5, bool bArg6)
{
    if (!gf::isInitialized() && gf::initialize())
    {
        gGalaxyAuthListener = gf::Allocate<gf::GalaxyAuthListener>(iViewport);
        gGalaxyLobbyCreatedListener = gf::Allocate<gf::GalaxyLobbyCreatedListener>();
        gGalaxyLobbyLeftListener = gf::Allocate<gf::GalaxyLobbyLeftListener>();
        gGalaxyLobbyMemberStateListener = gf::Allocate<gf::GalaxyLobbyMemberStateListener>();
        gGalaxyLobbyEnteredListener = gf::Allocate<gf::GalaxyLobbyEnteredListener>();
        gGalaxyLobbyListListener = gf::Allocate<gf::GalaxyLobbyListListener>();
        gGalaxyLobbyDataListener = gf::Allocate<gf::GalaxyLobbyDataListener>();
        gGalaxyLobbyOwnerChangeListener = gf::Allocate<gf::GalaxyLobbyOwnerChangeListener>();
    }
    netLoginFailureReason = 0;
    if (!gf::isInitialized())
    {
        return;
    }

    void* pUser = GetGalaxyUser();
    if (((galaxy::api::IUser*)pUser)->SignedIn() || netLoginPending)
    {
        return;
    }

    netLoginPending = true;
    NetMatch::SetLocalGSID(0);
#ifdef VITA
    pUser = GetGalaxyUser();
    ((galaxy::api::IUser*)pUser)->SignInWithSteam("", 0, gf::_sap()->GetPersonaName());
    return;
#endif
    if (gf::_sap())
    {
        const char* pcPersonaName = gf::_sap()->GetPersonaName();
        char acTicket[256] = { 0 };
        const int iTicketSize = gf::_sap()->GetEncryptedAppTicket(acTicket, sizeof(acTicket));
        if (pcPersonaName && iTicketSize > 0)
        {
            pUser = GetGalaxyUser();
            ((galaxy::api::IUser*)pUser)->SignInWithSteam(acTicket, iTicketSize, pcPersonaName);
            if (!gf::checkError())
            {
                return;
            }
        }
    }
    netLoginPending = false;
    netLoginFailureReason = 0;
}
