#include <stdio.h>

#include "QOSDisplay.h"
#include "GameLoop.h"
#include "NetComm.h"
#include "NetGame.h"
#include "PlayerProfile.h"
#include "RedEngineFL/Graphics/RedColor.h"
#include "RedEngineFL/Interface/RedBitmapElement.h"
#include "RedEngineFL/Interface/RedFont.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include "RedEngineFL/Interface/RedTextElement.h"
#include "RedEngineFL/Util/RedCommandConsole.h"

class RedConsole;

namespace FLRenderer
{
void AddInterfaceElement(RedScreenGroupElement* pElement, float fX, float fY,
                         bool bUseSafeZone);
void RemoveInterfaceElement(RedScreenGroupElement* pElement);
}

extern int netCurMaxPlayers;
extern float netSecondsPerTurn;
extern unsigned int clientTurnNumber;
extern int netTurnsPerSecond;
extern int clientAhead;
extern unsigned int clientHostTurnNumber;
extern int clientUpdateCount;
extern bool netIsClient;

bool QosEnable;

bool QosTextEnable;

unsigned char QosIconAlpha = 0x80;

int QosValue[3][2] = { { 4, 8 }, { 6, 6 }, { 8, 4 } };

const int QosValue20[3] = { 8, 6, 4 };

QOSDisplayThread* displayThread;

RedScreenGroupElement msgGroup;

RedTextElement hostQosText;

RedTextElement clientQosText1;

RedTextElement clientQosText2;

RedBitmapElement QosIcon;

int ToggleQosText(RedConsole* pConsole, unsigned int uArgc, const char* pcArgs)
{
    QosTextEnable = !QosTextEnable;
    return 0;
}

RedCommandConsole qosText("net.toggleqostext", ToggleQosText);

RedCommandConsole qosTextDbg("debugmenu.ToggleQosDisplay", ToggleQosText);

QOSDisplayThread::QOSDisplayThread()
{
    timer = 0.0f;
    lastClientUpdateCount = clientUpdateCount;
    for (int i = 0; i < 64; ++i)
    {
        lastUpdates[i] = 0;
        lastFills[i] = 0;
    }
    lastInBytes = 0;
    lastOutBytes = 0;
}

void QOSDisplay::Create()
{
    displayThread = 0;
}

void QOSDisplay::Destroy()
{
}

void QOSDisplay::InitClient()
{
    if (!NetGame::IsEnabled())
    {
        return;
    }

    for (int i = 0; i < 3; ++i)
    {
        QosValue[i][1] = (int)(QosValue20[i] * 0.05f / netSecondsPerTurn);
    }

    displayThread = new QOSDisplayThread;
    displayThread->ActivateThread(0, PER_FRAME);

    msgGroup.Enable(false);
    msgGroup.SetPosition(0.0f, 0.0f);

    hostQosText.Enable(false);
    hostQosText.SetFont(RedFont::GAMEFONT_MEDIUM);
    hostQosText.SetIntercharacterSpacing(0);
    hostQosText.m_eStyle = RedGlyphCacheElement::TEXT_STYLE_SHADOW;
    hostQosText.SetTextAlign(RedTextElement::TEXT_HALIGN_RIGHT, RedTextElement::TEXT_VALIGN_BOTTOM);
    msgGroup.AddElement(&hostQosText);

    clientQosText1.Enable(false);
    clientQosText1.SetFont(RedFont::GAMEFONT_MEDIUM);
    clientQosText1.SetIntercharacterSpacing(0);
    clientQosText1.m_eStyle = RedGlyphCacheElement::TEXT_STYLE_SHADOW;
    clientQosText1.SetTextAlign(RedTextElement::TEXT_HALIGN_RIGHT, RedTextElement::TEXT_VALIGN_BOTTOM);
    msgGroup.AddElement(&clientQosText1);

    clientQosText2.Enable(false);
    clientQosText2.SetFont(RedFont::GAMEFONT_MEDIUM);
    clientQosText2.SetIntercharacterSpacing(0);
    clientQosText2.m_eStyle = RedGlyphCacheElement::TEXT_STYLE_SHADOW;
    clientQosText2.SetTextAlign(RedTextElement::TEXT_HALIGN_RIGHT, RedTextElement::TEXT_VALIGN_BOTTOM);
    msgGroup.AddElement(&clientQosText2);

    QosIcon.Enable(false);
    QosIcon.m_eStyle = RedBitmapElement::BITMAP_STYLE_NORMAL;
    RedColor white = { 0xff, 0xff, 0xff, 0xff };
    QosIcon.m_color = white;
    QosIcon.SetPosition(-110.0f, -100.0f);
    QosIcon.SetRect(64.0f, 64.0f, RedBitmapElement::BITMAP_HALIGN_LEFT,
                    RedBitmapElement::BITMAP_VALIGN_TOP);
    QosIcon.m_color.a = QosIconAlpha;
    QosIcon.SetTexture(0x298058FEu  );
    msgGroup.AddElement(&QosIcon);

    FLRenderer::AddInterfaceElement(&msgGroup, RedInterfaceScreen::RIGHT,
                                    RedInterfaceScreen::BOTTOM, false);
}

void QOSDisplay::InitHost()
{
    if (NetGame::IsEnabled() && NetGame::IsDedicated() && displayThread)
    {
        displayThread->DeactivateThread();
        displayThread->ActivateThread(0, PER_FRAME);
    }
}

void QOSDisplay::Reset()
{
    if (displayThread)
    {
        delete displayThread;
        displayThread = 0;
        hostQosText.SetFont((const char*)0);
        clientQosText1.SetFont((const char*)0);
        clientQosText2.SetFont((const char*)0);
        QosIcon.Cleanup();
        msgGroup.RemoveAllElements();
        FLRenderer::RemoveInterfaceElement(&msgGroup);
    }
}

bool QOSDisplayThread::Update(float fDeltaTime)
{
    QosIconAlpha -= 20;
    timer -= fDeltaTime;
    if (QosEnable)
    {
        QosIcon.m_color.a = QosIconAlpha;
    }

    if (timer < 0.0f)
    {
        timer += 1.0f;

        char text1[64];
        char text2[64];
        if (netIsClient)
        {
            const int iUpdates = clientUpdateCount - lastClientUpdateCount;
            lastClientUpdateCount = clientUpdateCount;
            int iLag = (int)(clientTurnNumber - clientHostTurnNumber);
            if (iLag < netTurnsPerSecond)
            {
                iLag = clientAhead;
            }

            if (NetGame::IsHost())
            {
                _snprintf(text1, sizeof(text1), "U-%d, L-%d", iUpdates, iLag);
            }
            else
            {
                unsigned int uIn;
                unsigned int uOut;
                NetComm::GetBytes(uIn, uOut);
                const int iIn = uIn - lastInBytes;
                lastInBytes = uIn;
                const int iOut = uOut - lastOutBytes;
                lastOutBytes = uOut;

                unsigned int uUpdates;
                unsigned int uFills;
                int iLoss;
                NetGame::GetPlayerQOS(NetComm::GetLocalIndex(0), uUpdates, uFills, iLoss);
                _snprintf(text1, sizeof(text1), "P-%d, IO-%d/%d, L-%d",
                          NetComm::GetPing(NetComm::GetLocalIndex(0)),
                          iIn * 8 / 1024, iOut * 8 / 1024, iLoss);
                _snprintf(text2, sizeof(text2), "U-%d, L-%d, TS-%.2f", iUpdates, iLag,
                          NetGame::GetTimeScale());
                DisplayIcon(fDeltaTime, iUpdates, iLag);
            }

            if (QosTextEnable)
            {
                clientQosText1.m_color = RedColor::RED;
                clientQosText1.m_color.a = 0xff;
                clientQosText1.SetText(text1, true);
                clientQosText1.SetPosition(-60.0f, -200.0f);
                clientQosText2.m_color = RedColor::RED;
                clientQosText2.m_color.a = 0xff;
                clientQosText2.SetText(text2, true);
                clientQosText2.SetPosition(-60.0f, -220.0f);
            }
            clientQosText1.Enable(QosTextEnable);
            clientQosText2.Enable(QosTextEnable);
        }

        if (NetGame::IsHost())
        {
            int iPlaying = 0;
            int iTotal = 0;
            for (int i = 0; i < netCurMaxPlayers; ++i)
            {
                if (NetGame::IsPlaying(i, false))
                {
                    ++iPlaying;
                    unsigned int uUpdates;
                    unsigned int uFills;
                    int iLoss;
                    NetGame::GetPlayerQOS(i, uUpdates, uFills, iLoss);
                    iTotal += uUpdates - lastUpdates[i];
                    lastUpdates[i] = uUpdates;
                    lastFills[i] = uFills;
                }
            }
            if (!iPlaying)
            {
                iPlaying = 1;
            }

            unsigned int uIn;
            unsigned int uOut;
            NetComm::GetBytes(uIn, uOut);
            const int iIn = uIn - lastInBytes;
            lastInBytes = uIn;
            const int iOut = uOut - lastOutBytes;
            lastOutBytes = uOut;

            const int iAverage = iTotal / iPlaying;
            _snprintf(text1, sizeof(text1), "U-%d, IO-%dK/%dK", iAverage,
                      iIn * 8 / 1024, iOut * 8 / 1024);
            DisplayIcon(fDeltaTime, iAverage, 0);

            if (QosTextEnable)
            {
                hostQosText.m_color = RedColor::RED;
                hostQosText.m_color.a = 0xff;
                hostQosText.SetText(text1, true);
                hostQosText.SetPosition(-170.0f, -95.0f);
            }
            hostQosText.Enable(QosTextEnable);
        }

        msgGroup.Enable(true);
    }
    return true;
}

bool QOSDisplayThread::DisplayIcon(float fDeltaTime, int iUpdates, int iLag)
{
    QosEnable = false;
    PlayerProfile::tProfile* pProfile = PlayerProfile::GetCurProfile();
    const bool bOnlineIcon = pProfile ? pProfile->mOnlineOptions.mOnlineIcon != 0 : false;
    if (bOnlineIcon && clientUpdateCount > 48
        && !GameLoop::IsGameOver()
        && (iUpdates < QosValue[0][0] || iLag > QosValue[0][1]))
    {
        QosEnable = true;
        QosIcon.SetTexture(0xF5BDCDDEu  );
    }
    QosIcon.Enable(QosEnable);
    return true;
}
