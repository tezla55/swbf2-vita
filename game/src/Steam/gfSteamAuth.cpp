#include <stdio.h>
#include <string.h>
#include <chrono>
#include <string>
#include <thread>
#include <unordered_map>

#include "gfGalaxy.h"
#include "gfSteamAuth.h"

namespace
{
#include "steamworks.h"
}

void __fastcall FreeGalaxyGlueObject(void* pBlock);

extern bool gFriendListDirty;
extern bool gGalaxyInitialized;
extern bool gFriendsStarted;

std::string gEncryptedAppTicket;

std::unordered_map<unsigned __int64, std::string> gFriendConnectionStrings;

gf::SteamAuthProvider* gSteamAuthProvider;

galaxy::api::IGalaxyListener* gFriendListListener;

galaxy::api::IGalaxyListener* gGameJoinRequestedListener;

char gUnsignedStringBuffer[256];

char gSignedStringBuffer[256];

void InitializeGalaxyInstance()
{
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::CreateInstance();
    pGalaxy->Init("48393168095086872",
                            "2eb6e8e813464e74a4854c94648b12f07c4a2e2446dfcac4bd83d782c580b31a",
                            ".", false);
}

void ShutdownGalaxyInstance()
{
    if (galaxy::api::GalaxyFactory::GetInstance())
    {
        galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
        pGalaxy->Shutdown();
        galaxy::api::GalaxyFactory::ResetInstance();
    }
}

void* GetGalaxyUserInterface()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->User();
}

void* GetGalaxyFriendsInterface()
{
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        return 0;
    }
    galaxy::api::IGalaxy* pGalaxy = galaxy::api::GalaxyFactory::GetInstance();
    return pGalaxy->Friends();
}

void* GetGalaxyLastError()
{
    galaxy::api::IErrorManager* pErrors = galaxy::api::GalaxyFactory::GetErrorManager();
    return pErrors->GetLastError();
}

namespace
{

inline bool SteamUser_BLoggedOn()
{
    ISteamUser* pUser = SteamUser();
    return pUser->BLoggedOn();
}

class EncryptedAppTicketDownloader
{
public:
    EncryptedAppTicketDownloader(std::string& ticket, int& eResult);
    void OnEncryptedAppTicketResponse(EncryptedAppTicketResponse_t* pResponse, bool bIOFailure);

    CCallResult<EncryptedAppTicketDownloader, EncryptedAppTicketResponse_t> m_callResult;
    std::string* m_pTicket;
    int* m_peResult;
    bool m_bDone;
};

EncryptedAppTicketDownloader::EncryptedAppTicketDownloader(std::string& ticket, int& eResult)
    : m_pTicket(&ticket), m_peResult(&eResult), m_bDone(false)
{
    if (!SteamUser_BLoggedOn())
    {
        *m_peResult = 2;
        m_bDone = true;
    }
    else
    {
        ISteamUser* pUser = SteamUser();
        const SteamAPICall_t hCall = pUser->RequestEncryptedAppTicket(0, 0);
        m_callResult.Set(hCall, this, &EncryptedAppTicketDownloader::OnEncryptedAppTicketResponse);
    }
}

void EncryptedAppTicketDownloader::OnEncryptedAppTicketResponse(EncryptedAppTicketResponse_t* pResponse, bool bIOFailure)
{
    m_bDone = true;
    if (bIOFailure)
    {
        return;
    }
    if (pResponse->m_eResult != 1)
    {
        *m_peResult = pResponse->m_eResult;
        return;
    }
    unsigned char acTicket[1024];
    unsigned int uSize;
    ISteamUser* pUser = SteamUser();
    pUser->GetEncryptedAppTicket(acTicket, sizeof(acTicket), &uSize);
    m_pTicket->reserve(uSize + 1);
    m_pTicket->assign((const char*)acTicket, uSize);
}

class GalaxyFriendListListener
    : public galaxy::api::SelfRegisteringListener<galaxy::api::IFriendListListener>
{
public:

    virtual void OnFriendListRetrieveSuccess()
    {
        gFriendListDirty = true;
        gFriendsStarted = true;
    }

    virtual void OnFriendListRetrieveFailure(int failureReason)
    {
        gFriendsStarted = false;
    }
};

class GalaxyGameJoinRequestedListener
    : public galaxy::api::SelfRegisteringListener<galaxy::api::IGameJoinRequestedListener>
{
public:

    virtual void OnGameJoinRequested(galaxy::api::GalaxyID userID, const char* connectionString)
    {
        if (connectionString)
        {
            const unsigned __int64 key = userID.ToUint64();
            gFriendConnectionStrings[key] = connectionString;
        }
    }
};

}

gf::SteamAuthProvider* gf::_sap()
{
    if (!gSteamAuthProvider)
    {
        gSteamAuthProvider = new SteamAuthProvider;
    }
    return gSteamAuthProvider;
}

void __cdecl OnSteamWarning(int, const char*) {}

bool gf::SteamAuthProvider::Init(unsigned int uiAppId, bool& bRestarting)
{
    m_bInitialized = false;
    bRestarting = false;
#ifdef VITA
    m_bInitialized = true;
    return true;
#endif
    if (SteamAPI_RestartAppIfNecessary(uiAppId))
    {
        bRestarting = true;
        return false;
    }
    if (!SteamAPI_Init())
    {
        return false;
    }

    ISteamUtils* pUtils = SteamUtils();
    pUtils->SetOverlayNotificationPosition(2);
    pUtils = SteamUtils();
    pUtils->SetWarningMessageHook(OnSteamWarning);

    m_bInitialized = true;
    return true;
}

void gf::SteamAuthProvider::Shutdown()
{
    SteamAPI_Shutdown();
}

int gf::SteamAuthProvider::GetEncryptedAppTicket(char* pTicket, int iSize)
{
    if (!SteamUser_BLoggedOn())
    {
        return 0;
    }

    gEncryptedAppTicket.clear();
    EncryptedAppTicketDownloader downloader(gEncryptedAppTicket, m_eResult);
    while (!downloader.m_bDone)
    {
        SteamAPI_RunCallbacks();
        if (downloader.m_bDone)
        {
            break;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(10));
    }

    if (!gEncryptedAppTicket.size() || (unsigned int)iSize < gEncryptedAppTicket.size())
    {
        return 0;
    }
    gEncryptedAppTicket.copy(pTicket, gEncryptedAppTicket.size());
    return (int)gEncryptedAppTicket.size();
}

#ifdef VITA
namespace Lua_Callbacks { const char* R0ProfileNetName(); }
#endif
const char* gf::SteamAuthProvider::GetPersonaName()
{
#ifdef VITA
    return Lua_Callbacks::R0ProfileNetName();
#endif
    if (!SteamUser_BLoggedOn())
    {
        return 0;
    }
    if (!SteamFriends())
    {
        return 0;
    }
    ISteamFriends* pFriends = SteamFriends();
    return pFriends->GetPersonaName();
}

void __fastcall FreeGalaxyGlueObject(void* pBlock)
{
    RedFreeToHeap(GameMemory::GamespyHeap, pBlock, 0);
}

bool gGalaxyInitialized;

bool gf::isInitialized()
{
    return gGalaxyInitialized;
}

bool gf::checkError()

{
    galaxy::api::IError* pError = (galaxy::api::IError*)GetGalaxyLastError();
    if (pError)
    {
        pError->GetMsg();
        return true;
    }
    return false;
}

bool gf::initialize()
{
    gGalaxyInitialized = false;
    if (!gSteamAuthProvider || !gSteamAuthProvider->IsInitialized())
    {
        return false;
    }

    InitializeGalaxyInstance();
    if (!galaxy::api::GalaxyFactory::GetInstance())
    {
        gGalaxyInitialized = false;
        return false;
    }
    if (checkError())
    {
        gGalaxyInitialized = false;
        return false;
    }

    gGalaxyInitialized = true;
    gFriendListListener = Allocate<GalaxyFriendListListener>();
    gGameJoinRequestedListener = Allocate<GalaxyGameJoinRequestedListener>();
    return gGalaxyInitialized;
}

void gf::deinitialize()
{
    if (gFriendListListener)
    {
        FreeGalaxyGlueObject(gFriendListListener);
        gFriendListListener = 0;
    }
    if (gGameJoinRequestedListener)
    {
        FreeGalaxyGlueObject(gGameJoinRequestedListener);
        gGameJoinRequestedListener = 0;
    }
    if (gGalaxyInitialized)
    {
        if (gSteamAuthProvider)
        {
            gSteamAuthProvider->Shutdown();
            if (gSteamAuthProvider)
            {
                FreeGalaxyGlueObject(gSteamAuthProvider);
                gSteamAuthProvider = 0;
            }
        }
        ShutdownGalaxyInstance();
        gGalaxyInitialized = false;
    }
}

const char* gf::utils::ToString(bool bValue)
{
    return bValue ? "1" : "0";
}

const char* gf::utils::ToString(int iValue)
{
    sprintf(gSignedStringBuffer, "%d", iValue);
    return gSignedStringBuffer;
}

const char* gf::utils::ToString(unsigned int uValue)
{
    sprintf(gUnsignedStringBuffer, "%u", uValue);
    return gUnsignedStringBuffer;
}

bool gf::utils::FromString(const char* pcValue, bool bDefault)
{
    if (!strcmp(pcValue, "1"))
    {
        return true;
    }
    if (!strcmp(pcValue, "0"))
    {
        return false;
    }
    return bDefault;
}

int gf::utils::FromString(const char* pcValue, int iDefault)
{
    int value = iDefault;
    sscanf(pcValue, "%d", &value);
    return value;
}

unsigned int gf::utils::FromString(const char* pcValue, unsigned int uDefault)
{
    unsigned int value = uDefault;
    sscanf(pcValue, "%u", &value);
    return value;
}

bool gFriendsStarted;

bool gf::friends::start()
{
    gFriendsStarted = false;
    if (gf::isInitialized())
    {
        galaxy::api::IUser* pUser = (galaxy::api::IUser*)GetGalaxyUserInterface();
        if (pUser->SignedIn())
        {
            galaxy::api::IFriends* pFriends = (galaxy::api::IFriends*)GetGalaxyFriendsInterface();
            pFriends->RequestFriendList();
            return !gf::checkError();
        }
    }
    return false;
}

void gf::friends::stop()
{
    gFriendsStarted = false;
}

void gf::friends::reset()
{
    stop();
    start();
}

unsigned int gf::friends::friendCount()
{
    if (!gf::isInitialized() || !gFriendsStarted)
    {
        return 0;
    }
    void* pFriends = GetGalaxyFriendsInterface();
    return ((galaxy::api::IFriends*)pFriends)->GetFriendCount();
}

galaxy::api::GalaxyID gf::friends::friendByIndex(unsigned int uIndex)
{
    galaxy::api::GalaxyID id;
    if (gf::isInitialized() && gFriendsStarted)
    {
        void* pFriends = GetGalaxyFriendsInterface();

        return ((galaxy::api::IFriends*)pFriends)->GetFriendByIndex(uIndex);
    }
    id.value = 0;
    return id;
}

const char* gf::friends::friendNameByIndex(unsigned int uIndex)
{
    galaxy::api::GalaxyID id = friendByIndex(uIndex);
    if (id.value)
    {
        void* pFriends = GetGalaxyFriendsInterface();
        return ((galaxy::api::IFriends*)pFriends)->GetFriendPersonaName(id);
    }
    return "";
}

bool gFriendListDirty;

bool gf::friends::getAndResetDirty()
{
    const bool bDirty = gFriendListDirty;
    gFriendListDirty = false;
    return bDirty;
}

bool gf::friends::isFriend(const galaxy::api::GalaxyID& id)
{
    for (unsigned int i = 0; i < friendCount(); ++i)
    {
        if (friendByIndex(i).value == id.value)
        {
            return true;
        }
    }
    return false;
}

bool gf::friends::isJoinableByIndex(unsigned int index)
{
    const galaxy::api::GalaxyID id = friendByIndex(index);
    if (id.value)
    {
        if (gFriendConnectionStrings.count(id.ToUint64()))
        {
            return true;
        }
    }
    return false;
}

const char* gf::friends::connectionStringByIndex(unsigned int index)
{
    const galaxy::api::GalaxyID id = friendByIndex(index);
    if (id.value)
    {
        if (gFriendConnectionStrings.count(id.ToUint64()))
        {
            const unsigned __int64 key = id.ToUint64();
            return gFriendConnectionStrings[key].c_str();
        }
    }
    return 0;
}
