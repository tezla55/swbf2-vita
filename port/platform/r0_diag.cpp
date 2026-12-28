#include <stdio.h>

#define private public
#define protected public
#include "Battlefront2/Source/Character.h"
#include "Battlefront2/Source/GameObject.h"
#include <math.h>
#include "Battlefront2/Platform/Pc/pcSpawnDisplay.h"
#include "Battlefront2/Source/FLInputManager.h"
#include "RedEngineFL/Interface/RedBitmapElement.h"
#include "Battlefront2/Source/LuaHelper.h"
#include "Battlefront2/Source/Controllable.h"
#include "RedEngineFL/input/RedJoystick.h"
#include "RedEngineFL/Graphics/RedCamera.h"
#include "RedEngineFL/Graphics/PC/pcRedRenderer.h"
#include "RedEngineFL/Application/pc/pcFLRender.h"
#include "Battlefront2/Source/Tracker.h"
namespace FLRenderer { extern RedCamera* m_pViewCamera[1]; }
#include "RedEngineFL/Interface/RedHotSpot.h"
#include "RedEngineFL/Interface/RedGroupElement.h"
#include "RedEngineFL/Interface/RedInterfaceScreen.h"
#include <string.h>
#include <math.h>
#undef private
#undef protected
extern "C" void Stage4Log(const char* fmt, ...);
extern bool gInvincibleAll;
extern "C" void R0SetIface(int v);
int g_r0IfaceUntilSpawn = 0;
int g_r0Diag = 0;
class NetGame { public: static unsigned int GetNumLocalPlayers(); static Character* GetLocalPlayer(unsigned int uLocal); };

static void ScanTree(const char* root, RedInterfaceElement* e, int depth)
{
    if (!e || depth > 6) return;
    if (e->m_pHotSpot)
    {
        int a0 = 99999, b0 = 99999, a1 = -1, b1 = -1;
        const int w = (int)RedInterfaceScreen::GetScreenWidth(), h = (int)RedInterfaceScreen::GetScreenHeight();
        for (int y = 0; y < h; y += 4)
            for (int x = 0; x < w; x += 4)
                if (e->TestHotSpot((float)x, (float)y))
                { if (x < a0) a0 = x; if (y < b0) b0 = y; if (x > a1) a1 = x; if (y > b1) b1 = y; }
        const RedHotSpot* hs = e->m_pHotSpot;
        Stage4Log("R0HOT %s depth=%d elem=%p en=%d box=[%d,%d..%d,%d] rect=%.1f,%.1f,%.1f,%.1f w=%.3f,%.3f,%.3f/%.3f,%.3f,%.3f/%.3f,%.3f,%.3f",
                  root, depth, (void*)e, (int)e->m_bEnabled, a0, b0, a1, b1, hs->m_fLeft, hs->m_fTop, hs->m_fRight,
                  hs->m_fBottom, hs->m_mWorld[0][0], hs->m_mWorld[0][1], hs->m_mWorld[0][2], hs->m_mWorld[1][0],
                  hs->m_mWorld[1][1], hs->m_mWorld[1][2], hs->m_mWorld[2][0], hs->m_mWorld[2][1], hs->m_mWorld[2][2]);
    }
    if (e->IsGroup())
    {
        RedGroupElement* g = (RedGroupElement*)e;
        PblList<RedInterfaceElement>& l = g->GetChildrenList();
        for (PblList<RedInterfaceElement>::Node* n = l.GetFirst(); n && n->_pObject; n = n->_pNext)
            ScanTree(root, n->_pObject, depth + 1);
    }
}

static float g_r0SceneFactor = -1.0f;
extern "C" void R0SetSceneFactor(float f) { g_r0SceneFactor = f; }
static void R0SceneTick(unsigned frame)
{
    RenderOptionsT& o = RedRenderer::m_renderOptions;
    if (g_r0SceneFactor >= 0.0f) { o.mNearSceneFadeFactor = g_r0SceneFactor; o.mFarSceneRangeFactor = g_r0SceneFactor; }
    if (frame == 600 || frame == 1500)
        Stage4Log("R0SCENE near=%.2f far=%.2f tier=%d master=%d tex=%d terr=%d water=%d part=%d shadow=%d spec=%d bump=%d hdr=%d | fadeStart=%.1f fadeEnd=%.1f farRange=%.1f",
                  o.mNearSceneFadeFactor, o.mFarSceneRangeFactor, o.mGraphicsTier, o.masterQuality, (int)o.textureDetail,
                  (int)o.terrainQuality, (int)o.waterQuality, (int)o.particleQuality, (int)o.shadowQuality, (int)o.specularQuality,
                  (int)o.bumpMapping, (int)o.mEnableHDR,
                  FLRenderer::GetNearSceneFadeStart(), FLRenderer::GetNearSceneFadeEnd(), FLRenderer::GetFarSceneRange());
}

static GameObject* R0PlayerObject()
{
    for (int i = 0; i < Character::sCharacterLimit; ++i)
    {
        Character* c = Character::GetPtr(i);
        if (c && c->IsPlayer() && c->mUnit && !c->mVehicle && !c->mRemote) return c->mUnit->GetGameObject();
    }
    return 0;
}
static int R0GetPlayerPose(float* out)
{
    GameObject* o = R0PlayerObject();
    if (!o) return 0;
    const PblMatrix& m = o->GetMatrix();
    out[0] = m.m[3][0]; out[1] = m.m[3][1]; out[2] = m.m[3][2]; out[3] = m.m[2][0]; out[4] = m.m[2][2];
    return 1;
}
static int R0SetPlayerPose(float x, float y, float z, float yawRad)
{
    GameObject* o = R0PlayerObject();
    if (!o) return 0;
    const float s = sinf(yawRad), c = cosf(yawRad);
    PblMatrix m(PblVector3(c, 0.0f, -s), PblVector3(0.0f, 1.0f, 0.0f), PblVector3(s, 0.0f, c), PblVector3(x, y, z));
    o->SetMatrix(m);
    return 1;
}
static int g_r0PoseOn = 0, g_r0PoseLog = 0; static float g_r0Pose[4];
extern "C" void R0SetPose(float x, float y, float z, float yawDeg) { g_r0PoseOn = 1; g_r0Pose[0] = x; g_r0Pose[1] = y; g_r0Pose[2] = z; g_r0Pose[3] = yawDeg * 0.0174532925f; }
extern "C" void R0SetPoseLog(int v) { g_r0PoseLog = v; }

extern bool gInvincibleAll;
static int g_r0Tour = 0; extern "C" void R0SetTour(int n) { g_r0Tour = n; }
static float g_r0TourSpin = 0.0f; extern "C" void R0SetTourSpin(float d) { g_r0TourSpin = d; }

static int g_r0TourAB = 0; extern "C" void R0SetTourAB(int n) { g_r0TourAB = n; }
extern bool g_r0PauseMode __asm__("_ZN8GameLoop10sPauseModeE");
extern "C" void R0SetClearMerge(int); extern "C" void R0AddCapFrame(unsigned); extern int g_r0FlareMerge;
static void R0TourAB(unsigned frame)
{
    const unsigned q = (frame - 700) % 40, base = frame - q;
    if (q == 0) { g_r0PauseMode = false; R0AddCapFrame(base + 24); R0AddCapFrame(base + 31); R0AddCapFrame(base + 38); }
    if (q == 17) g_r0PauseMode = true;
    if (q == 18 || q == 32) { R0SetClearMerge(0); g_r0FlareMerge = 0; }
    if (q == 25) { R0SetClearMerge(1); g_r0FlareMerge = 1; }
}
static void R0PoseTick(unsigned frame)
{
    if (g_r0Tour > 0 && frame >= 700)
    {
        gInvincibleAll = true;
        if (g_r0TourAB) R0TourAB(frame);
        static float s_p[64][4]; static int s_n = -1;
        if (s_n < 0)
        {
            s_n = 0;
            if (FILE* f = fopen("ux0:data/swbf2/r0_tour.txt", "r"))
            {
                while (s_n < 64 && fscanf(f, " %f,%f,%f,%f", &s_p[s_n][0], &s_p[s_n][1], &s_p[s_n][2], &s_p[s_n][3]) == 4) ++s_n;
                fclose(f);
            }
            Stage4Log("R0TOUR %d poses, %d frames each", s_n, g_r0Tour);
        }
        if (s_n > 0)
        {
            const int k = (int)((frame - 700) / g_r0Tour) % s_n;
            const int ok = R0SetPlayerPose(s_p[k][0], s_p[k][1], s_p[k][2], (s_p[k][3] + g_r0TourSpin * ((frame - 700) % g_r0Tour)) * 0.0174532925f);
            if ((frame - 700) % g_r0Tour == 0) Stage4Log("R0TOUR frame=%u pose=%d ok=%d", frame, k, ok);
        }
    }
    if (g_r0PoseOn && frame >= 700)
    {
        gInvincibleAll = true;
        const int ok = R0SetPlayerPose(g_r0Pose[0], g_r0Pose[1], g_r0Pose[2], g_r0Pose[3]);
        static int s_said = -1;
        if (ok != s_said) { Stage4Log("R0POSE frame=%u pinned=%d", frame, ok); s_said = ok; }
    }
    if (g_r0PoseLog && frame % 300 == 0)
    {
        for (int i = 0, n = 0; i < Character::sCharacterLimit && n < 40; ++i)
        {
            Character* c = Character::GetPtr(i);
            if (!c || !c->mUnit || c->mVehicle || c->mRemote) continue;
            const PblMatrix& m = c->mUnit->GetGameObject()->GetMatrix();
            Stage4Log("R0POSEALL frame=%u i=%d pos=%.2f,%.2f,%.2f,%.1f", frame, i, m.m[3][0], m.m[3][1], m.m[3][2], atan2f(m.m[2][0], m.m[2][2]) * 57.2957795f); ++n;
        }
        float p[5];
        if (R0GetPlayerPose(p)) Stage4Log("R0POSE frame=%u pos=%.2f,%.2f,%.2f yaw=%.1f", frame, p[0], p[1], p[2], atan2f(p[3], p[4]) * 57.2957795f);
    }
}
extern "C" void R0FxLoadTick(unsigned frame);
extern "C" void R0PadTick(unsigned frame)
{
    R0FxLoadTick(frame);
    R0SceneTick(frame);
    R0PoseTick(frame);
    if (!g_r0Diag && !g_r0IfaceUntilSpawn) return;
    if (g_r0Diag && frame >= 400 && frame <= 800 && frame % 20 == 0)
    {
        Character* cp = NetGame::GetLocalPlayer(0);
        ProcessedInputs* pi = FLInputManager::s_instance.GetPlayerInputs(0);
        if (cp && cp->mUnit)
        {
            const PblMatrix& m = cp->mUnit->GetMatrix();
            Stage4Log("R0MOVE frame=%u pos=%.2f,%.2f,%.2f fwd=%.3f,%.3f,%.3f in=%.2f,%.2f,%.2f,%.2f bits=%08x",
                      frame, m.m[3][0], m.m[3][1], m.m[3][2], m.m[2][0], m.m[2][1], m.m[2][2],
                      pi ? pi->mFloatInputs[0] : -9.f, pi ? pi->mFloatInputs[1] : -9.f, pi ? pi->mFloatInputs[2] : -9.f,
                      pi ? pi->mFloatInputs[3] : -9.f, pi ? *(unsigned*)&pi->bits : 0u);
            RedCamera* cam = FLRenderer::m_pViewCamera[0];
            Tracker* tr = Tracker::GetTracker(cp->mPlayerId);
            if (cam)
            {
                const PblMatrix& cm = cam->GetMatrix();
                Stage4Log("R0CAM frame=%u cam=%.2f,%.2f,%.2f fwd=%.3f,%.3f,%.3f firstPerson=%d dist=%.2f", frame,
                          cm.m[3][0], cm.m[3][1], cm.m[3][2], cm.m[2][0], cm.m[2][1], cm.m[2][2],
                          tr ? (int)tr->mIsFirstPersonView : -1,
                          sqrtf((cm.m[3][0] - m.m[3][0]) * (cm.m[3][0] - m.m[3][0]) + (cm.m[3][1] - m.m[3][1]) * (cm.m[3][1] - m.m[3][1]) +
                                (cm.m[3][2] - m.m[3][2]) * (cm.m[3][2] - m.m[3][2])));
            }
            RawControllerInputs* rj = FLInputManager::s_instance.GetPlayerJoystick(0);
            if (rj)
            {
                const unsigned md = rj->mMode;
                Stage4Log("R0MOVE  rj=%p mode=%u dest=%p pi=%p raw48..57=%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f,%.2f b30=%04x b31=%04x b32=%04x b0=%04x,%04x",
                          (void*)rj, md, (void*)rj->mProcessDestination, (void*)pi, rj->mRawInputFloat[0][48],
                          rj->mRawInputFloat[0][49], rj->mRawInputFloat[0][50], rj->mRawInputFloat[0][51],
                          rj->mRawInputFloat[0][52], rj->mRawInputFloat[0][53], rj->mRawInputFloat[0][54],
                          rj->mRawInputFloat[0][55], rj->mRawInputFloat[0][56], rj->mRawInputFloat[0][57],
                          md < 5 ? rj->mCurKeyboardBindings[md][30].mKey[0] : 0, md < 5 ? rj->mCurKeyboardBindings[md][31].mKey[0] : 0,
                          md < 5 ? rj->mCurKeyboardBindings[md][32].mKey[0] : 0, md < 5 ? rj->mCurKeyboardBindings[md][0].mKey[0] : 0,
                          md < 5 ? rj->mCurKeyboardBindings[md][0].mKey[1] : 0);
                RedJoystick* j0 = rj->_redJoystick[0];
                Stage4Log("R0MOVE  joy0=%p connected=%d axis0..4=%.2f,%.2f,%.2f,%.2f,%.2f buttons=%llx",
                          (void*)j0, j0 ? (int)j0->m_connected : -1, j0 ? j0->m_fAxis[0] : 0.f, j0 ? j0->m_fAxis[1] : 0.f,
                          j0 ? j0->m_fAxis[2] : 0.f, j0 ? j0->m_fAxis[3] : 0.f, j0 ? j0->m_fAxis[4] : 0.f,
                          j0 ? (unsigned long long)j0->m_uiDownButtons : 0ull);
            }
        }
    }
    bool window = (frame >= 296 && frame <= 440);
    if (frame >= 356 && frame <= 380)
    {
        Character* c0 = NetGame::GetLocalPlayer(0);
        Stage4Log("R0SPAWNWATCH frame=%u unit=%p", frame, c0 ? (void*)c0->mUnit : 0);
    }
    if ((frame % 60 != 0 && !window) || frame > 1500) return;
    if (!g_r0Diag && !g_r0IfaceUntilSpawn) return;
    Character* c = NetGame::GetLocalPlayer(0);
    if (g_r0IfaceUntilSpawn && c && c->mUnit)
    {
        static int s_off = 0;
        if (!s_off) { s_off = 1; R0SetIface(0); Stage4Log("R0IFACE off at spawn frame=%u", frame); }
    }
    if (!g_r0Diag) return;
    if (!c) { Stage4Log("R0PLAYER frame=%u no local player", frame); return; }
    Stage4Log("R0PLAYER frame=%u id=%d team=%d class=%d unit=%p veh=%p spawnReady=%d delay=%.2f cycle=%d",
              frame, c->mPlayerId, c->mTeamNumber, c->mClassIndex, (void*)c->mUnit, (void*)c->mVehicle,
              (int)c->mSpawnReady, c->mDelayTimer, c->mSpawnCycle);
    SpawnDisplay* sd = SpawnDisplay::Instance(0);
    GUIInputs* gi = FLInputManager::s_instance.GetPlayerGuiInputs(0);
    if (window && gi)
    {
        char cur[32] = "";
        LuaHelper::GetGlobal("ifs_sideselect1");
        if (!LuaHelper::IsNil(-1)) LuaHelper::TableReadVal("CurButton", cur, sizeof(cur), true);
        else strcpy(cur, "<no ifs_sideselect1>");
        LuaHelper::Pop(1);
        Stage4Log("R0GUI frame=%u acc=%.2f/%.2f up=%.2f down=%.2f left=%.2f right=%.2f cur=%s mode=%d",
                  frame, gi->mGUIInputs[eGUIINPUT_Accept], gi->mProcessedGUIInputs[eGUIINPUT_Accept],
                  gi->mProcessedGUIInputs[eGUIINPUT_Up], gi->mProcessedGUIInputs[eGUIINPUT_Down],
                  gi->mProcessedGUIInputs[eGUIINPUT_Left], gi->mProcessedGUIInputs[eGUIINPUT_Right], cur,
                  sd ? (int)sd->mMode : -1);
        if (frame % 60 != 0) return;
    }
    if (sd)
    {
        static const char* kNames[] = { "ifs_sideselect1.buttons.team1", "ifs_sideselect1.buttons.team2",
                                        "ifs_sideselect1.buttons.auto", "ifs_sideselect1.buttons" };
        for (int n = 0; n < 4; ++n)
        {
            RedInterfaceElement* e = RedInterfaceElement::Find(kNames[n]);
            int a0 = 99999, b0 = 99999, a1 = -1, b1 = -1;
            if (e)
                for (int y = 0; y < 1200; y += 4)
                    for (int x = 0; x < 1600; x += 4)
                        if (e->TestHotSpot((float)x, (float)y))
                        { if (x < a0) a0 = x; if (y < b0) b0 = y; if (x > a1) a1 = x; if (y > b1) b1 = y; }
            Stage4Log("R0SPAWN elem %s=%p hot=%p box=[%d,%d..%d,%d]", kNames[n], (void*)e, e ? (void*)e->m_pHotSpot : 0,
                      a0, b0, a1, b1);
        }
        if (frame == 240)
            for (int n = 0; n < 3; ++n) ScanTree(kNames[n], RedInterfaceElement::Find(kNames[n]), 0);
        Stage4Log("R0SPAWN screen=%ux%u cotfov=%.3f,%.3f", RedInterfaceScreen::GetScreenWidth(),
                  RedInterfaceScreen::GetScreenHeight(), RedHotSpot::s_fCotHalfFOVx, RedHotSpot::s_fCotHalfFOVy);

        int x0 = 99999, y0 = 99999, x1 = -1, y1 = -1;
        if (sd->m_AcceptBox)
            for (int y = 0; y < 1200; y += 4)
                for (int x = 0; x < 1600; x += 4)
                    if (sd->m_AcceptBox->TestHotSpot((float)x, (float)y))
                    { if (x < x0) x0 = x; if (y < y0) y0 = y; if (x > x1) x1 = x; if (y > y1) y1 = y; }
        Stage4Log("R0SPAWN mode=%d visible=%d canRender=%d ready=%d team=%d class=%d accept=[%d,%d..%d,%d] mouse=%d,%d acceptIn=%.2f",
                  (int)sd->mMode, (int)sd->mVisible, (int)sd->mCanRender, (int)sd->mSpawnReady, sd->mTeamNumber,
                  sd->mClassIndex, x0, y0, x1, y1, gi ? (int)gi->mMouseCoords.mPosX : -1,
                  gi ? (int)gi->mMouseCoords.mPosY : -1, gi ? gi->mProcessedGUIInputs[eGUIINPUT_Accept] : -1.0f);
    }
}
