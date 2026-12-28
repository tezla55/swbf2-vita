#ifndef GF_STEAM_AUTH_H
#define GF_STEAM_AUTH_H

namespace gf
{

class  SteamAuthProvider
{
public:

    SteamAuthProvider() : m_eResult(0), m_bInitialized(false) {}

    bool Init(unsigned int uiAppId, bool& bRestarting);
    void Shutdown();
    int GetEncryptedAppTicket(char* pTicket, int iSize);
    const char* GetPersonaName();

    bool IsInitialized() { return m_bInitialized; }

private:
    int m_eResult;
    bool m_bInitialized;
};

 SteamAuthProvider* _sap();

}

#endif
