#include "split/port_state.h"
unsigned int _newlib_heap_size_user = 300 * 1024 * 1024;
#include "split/map_def.h"
#include "split/profile.h"
#include "split/ui.h"
#include "split/font.h"
#include "split/lighting.h"
#include "split/collision_zero.h"
#include "split/soldier_collision.h"
#include "split/anim_channel.h"
#include "split/render_progs.h"
#include "split/scoring.h"
#include "split/weapons.h"
#include "split/sound.h"
#include "split/sound_space.h"
#include "split/vehicle_fx.h"
#include "split/camp_events.h"
#include "split/camp_hud.h"
#include "split/camp_entity.h"
#include "split/camp_audio.h"
#include "split/world_anim.h"
#include "split/abilities.h"
#include "split/vehicles.h"
#include "split/conquest.h"
#include "split/ctf_aigoals.h"
#include "split/soldier_anim.h"
#include "split/fx.h"
#include "split/postfx.h"
#include "split/look.h"
#include "split/ai_aim.h"
#include "split/spawn_flow.h"
#include "split/blast.h"
#include "split/vehicles_live.h"
#include "split/flyers.h"
#include "split/veh_chase_cam.h"
#include "split/walker.h"
#include "split/hull_push.h"
#include "split/engine_sound.h"
#include "split/powerups.h"
#include "split/ordnance.h"
#include "split/heroes.h"
#include "split/hunt_audit.h"
#include "split/conquest_audit.h"
#include "split/camp_kill.h"
#include "split/camp_spawn.h"
#include "split/gc_bonus.h"
#include "split/respawn.h"
#include "split/chatter.h"
#include "split/bolt_light.h"
#include "split/lights.h"
#include "split/melee_ai.h"
#include "split/hero_combo.h"
#include "split/pathing.h"
#include "split/local_flyer.h"
#include "split/ctf_ai.h"
#include "split/ai_goal.h"
#include "split/squad_vo.h"
#include "split/render_queue.h"
#include "split/player_vertical.h"
#include "split/vehicle_guns.h"
#include "split/target_mgr.h"
#include "split/loading.h"
#include "split/ingame_movie.h"
#include "split/settings_ui.h"
#include "split/gc_core.h"
#include "split/gc_galaxy.h"
#include "split/gc_shell.h"
#include "split/gc_purchase.h"
#include "split/gc_stubs.h"
#include "split/profile_ui.h"
#include "split/shell.h"
#include "split/iface_probe.h"
#include "split/iface_ui.h"
#include "split/hud.h"
#include "split/ctf_flag.h"
#include "split/camp_play.h"
#include "split/camp_stubs.h"
#include "split/camp_target_hud.h"
#include "split/camp_bot.h"
#include "split/ctf_ai_impl.h"
#include "split/ai_goal_impl.h"
#include "split/phases.h"
template <class C> static void UiInputPhase(C& c)
{
    auto& beginSoldierDeath = c.beginSoldierDeath_;
    auto& camSecCenterY = c.camSecCenterY_;
    auto& debugCollisionOverlay = c.debugCollisionOverlay_;
    auto& deltaSec = c.deltaSec_;
    auto& gameplayButtons = c.gameplayButtons_;
    auto& placed = c.placed_;
    auto& restartMatch = c.restartMatch_;
    auto& soldier = c.soldier_;
    auto& soldierControlMode = c.soldierControlMode_;
    auto& soldierModelIndex = c.soldierModelIndex_;
    auto& soldierTerrainHint = c.soldierTerrainHint_;
    auto& terrainData = c.terrainData_;
    auto& uiOwnsInput = c.uiOwnsInput_;
    auto& uniqueModels = c.uniqueModels_;
    {
            static bool triWasDown = false;
            {
                assistFrictionX = 1.0f;
                assistFrictionY = 1.0f;
                static bool lockBtnWasDown = false;
                const bool lockBtnNow = (gameplayButtons & SCE_CTRL_SQUARE) != 0 && !(g_playerWeaponValid && g_playerWeapon.isMelee && g_playerWeapon.jedi.idle >= 0);
                bool lockJustToggledOn = false;
                if (g_playerVehicle >= 0 && soldier.lockOn)
                { soldier.lockOn = false; soldier.lockTarget = -1; soldier.lockHeldTime = 0.0f; soldier.lockAcquired = false; }
                if (lockBtnNow && !lockBtnWasDown && !uiOwnsInput && !soldier.dying && g_playerVehicle < 0)
                {
                    soldier.lockOn = !soldier.lockOn;
                    if (!soldier.lockOn)
                    {
                        soldier.lockTarget = -1;
                        soldier.lockHeldTime = 0.0f;
                        soldier.lockAcquired = false;
                    }
                    checkpointf("M232 lock toggled %s", soldier.lockOn ? "ON" : "OFF");
                    lockJustToggledOn = soldier.lockOn;
                    if (lockJustToggledOn) { soldier.lockTarget = -1; soldier.lockHeldTime = 0.0f; soldier.lockAcquired = false; }
                }
                lockBtnWasDown = lockBtnNow;
                if (soldier.dying) soldier.lockOn = false;
                const bool lockHeld = soldier.lockOn;
                const WeaponStats& lw = PlayerWeapon();
                const float lockRange = lw.lockOnRange;
                const float onAngle = lw.lockOnAngle;
                const float offAngle = (lw.lockOffAngle > 0.001f)
                                     ? lw.lockOffAngle
                                     : onAngle * 2.0f;

                const bool hasAngle = (onAngle > 0.001f);
                const bool hasSize  = (lw.autoAimSize > 0.001f);
                if (lockRange <= 0.001f || (!hasAngle && !hasSize))
                {
                    soldier.lockOn = false;
                    soldier.lockTarget = -1;
                    soldier.lockHeldTime = 0.0f;
                    soldier.lockAcquired = false;
                }
                else
                {
                    const Vector3 aimDir = GetForward(soldier.yaw, soldier.pitch);
                    Vector3 eye = soldier.position; eye.m_Y += camSecCenterY;

                    auto angleTo = [&](size_t idx, float& outAng, float& outDist) -> bool {
                        if (idx >= g_aiUnits.size()) return false;
                        const AIUnitState& au = g_aiUnits[idx];
                        if (au.life != AI_LIFE_ALIVE) return false;
                        if (!IsHostile(soldier.team, au.homeTeam)) return false;
                        if (!lw.targetPerson && !lw.targetDroid) return false;
                        if (au.placedIndex >= placed.size()) return false;
                        Vector3 tp = placed[au.placedIndex].position;
                        tp.m_Y += 1.0f;
                        Vector3 d(tp.m_X - eye.m_X, tp.m_Y - eye.m_Y, tp.m_Z - eye.m_Z);
                        const float dist = sqrtf(d.m_X*d.m_X + d.m_Y*d.m_Y + d.m_Z*d.m_Z);
                        if (dist < 0.001f || dist > lockRange) return false;
                        const float dot = (d.m_X*aimDir.m_X + d.m_Y*aimDir.m_Y + d.m_Z*aimDir.m_Z) / dist;
                        outAng = acosf(fmaxf(-1.0f, fminf(1.0f, dot))) * 180.0f / 3.14159265f;
                        outDist = dist;
                        return true;
                    };

                    static const float kLockMinDeg = 8.0f;
                    static const float kLockStickyMult = 2.0f;
                    auto coneAt = [&](float d, float baseDeg) -> float {
                        float c = (baseDeg < kLockMinDeg) ? kLockMinDeg : baseDeg;
                        if (hasSize && d > 0.001f)
                        {
                            const float sizeDeg =
                                atanf(lw.autoAimSize / d) * 180.0f / 3.14159265f;
                            if (sizeDeg > c) c = sizeDeg;
                        }
                        return c;
                    };

                    float ang = 0.0f, dist = 0.0f;
                    bool keep = false;
                    if (soldier.lockOn && !lockJustToggledOn && soldier.lockTarget >= 0)
                    {
                        const bool alive = (size_t)soldier.lockTarget < g_aiUnits.size()
                                        && g_aiUnits[(size_t)soldier.lockTarget].life == AI_LIFE_ALIVE;
                        const bool inRange = alive && angleTo((size_t)soldier.lockTarget, ang, dist);
                        if (inRange) keep = true;
                        else if (alive && g_aimRangeOldDbg) keep = true;
                        else if (alive)
                        {
                            const AIUnitState& lu = g_aiUnits[(size_t)soldier.lockTarget];
                            float outDist = -1.0f;
                            if (lu.placedIndex < placed.size())
                            {
                                const Vector3& lp = placed[lu.placedIndex].position;
                                const float ex = lp.m_X - soldier.position.m_X, ey = lp.m_Y + 1.0f - (soldier.position.m_Y + 1.5f),
                                            ez = lp.m_Z - soldier.position.m_Z;
                                outDist = sqrtf(ex*ex + ey*ey + ez*ez);
                            }
                            soldier.lockOn = false; soldier.lockTarget = -1; soldier.lockHeldTime = 0.0f; soldier.lockAcquired = false;
                            checkpointf("M13 AIMRANGE lock released: target out of the weapon's LockOnRange %.1f m (dist %.1f m, weapon \"%s\")",
                                        lockRange, outDist, lw.name.c_str());
                        }
                        else
                        {
                            soldier.lockOn = false; soldier.lockTarget = -1; soldier.lockHeldTime = 0.0f; soldier.lockAcquired = false;
                            checkpointf("M455 lock released: target died");
                        }
                    }
                    else if (soldier.lockTarget >= 0
                        && angleTo((size_t)soldier.lockTarget, ang, dist)
                        && ang <= coneAt(dist, offAngle))
                        keep = true;

                    if (!keep)
                    {
                        soldier.lockTarget = -1;
                        soldier.lockHeldTime = 0.0f;
                        soldier.lockAcquired = false;
                        float bestAng = 1e9f;
                        for (size_t i = 0; i < g_aiUnits.size(); ++i)
                        {
                            float a = 0.0f, dd = 0.0f;
                            if (!angleTo(i, a, dd)) continue;
                            if (a > coneAt(dd, onAngle)) continue;
                            if (a < bestAng) { bestAng = a; soldier.lockTarget = (int)i; }
                        }
                    }
                    if (lockJustToggledOn && soldier.lockTarget < 0) soldier.lockOn = false;

                    if (soldier.lockTarget >= 0)
                    {
                        if (soldier.lockHeldTime <= 0.0001f)
                            checkpointf("M226 LOCK acquired: target=%d weapon=\"%s\" "
                                        "range=%.1f onAngle=%.1f offAngle=%.1f",
                                        soldier.lockTarget, lw.name.c_str(),
                                        lockRange, onAngle, offAngle);
                        soldier.lockHeldTime += deltaSec;
                        soldier.lockAcquired = true;

                        const AIUnitState& au = g_aiUnits[(size_t)soldier.lockTarget];
                        if (au.placedIndex < placed.size())
                        {
                            Vector3 tp = placed[au.placedIndex].position;
                            tp.m_Y += 1.0f;
                            const float wantYaw = atan2f(-(tp.m_X - eye.m_X), -(tp.m_Z - eye.m_Z));
                            const float dx = tp.m_X - eye.m_X, dy = tp.m_Y - eye.m_Y, dz = tp.m_Z - eye.m_Z;
                            const float horiz = sqrtf(dx*dx + dz*dz);
                            const float wantPitch = atan2f(dy, (horiz > 0.001f) ? horiz : 0.001f);

                            if (lockHeld)
                            {
                                static const float kLockPullPerSec = 6.0f;
                                const float k = fminf(1.0f, kLockPullPerSec * deltaSec);
                                soldier.yaw += AngleDiff(soldier.yaw, wantYaw) * k;
                                soldier.pitch += (wantPitch - soldier.pitch) * k;
                            }

                        }
                    }
                }
            }

            {
                static const float kAssistDegX = 6.0f;
                static const float kAssistDegY = 8.0f;
                static const float kAssistMinScale = 0.35f;
                static const float kAssistMagnetPerSec = 0.45f;
                static const float kAssistStickyFrac = 0.55f;
                static const float kAssistMagnet475 = 1.6f;
                const float assistZoom = (soldier.zoomFactor > 1.0f) ? soldier.zoomFactor : 1.0f;
                const float coneX = kAssistDegX / assistZoom, coneY = kAssistDegY / assistZoom;
                static int s_stickyTarget = -1;
                static float s_stickyYaw = 0.0f, s_stickyPitch = 0.0f;
                int bestIdx = -1;

                const bool lockActiveNow =
                    soldier.lockOn && !soldier.dying && soldier.lockTarget >= 0;

                if (lockActiveNow || g_playerVehicle >= 0 || soldier.dying) s_stickyTarget = -1;
                if (!lockActiveNow)
                {
                const WeaponStats& lwPassive = PlayerWeapon();
                const Vector3 eyeA = Vector3(soldier.position.m_X,
                                             soldier.position.m_Y + 1.5f,
                                             soldier.position.m_Z);
                float bestOffYaw = 1e9f, bestOffPitch = 1e9f, bestCombined = 1e9f;
                float hudBestCombined = 1e9f;
                g_hudTargetAI = -1;
                static const float kHudTargetDeg = 12.0f;
                float bestWantYaw = 0.0f, bestWantPitch = 0.0f;
                for (size_t i = 0; i < g_aiUnits.size(); ++i)
                {
                    const AIUnitState& au = g_aiUnits[i];
                    if (au.life != AI_LIFE_ALIVE) continue;
                    if (au.placedIndex >= placed.size()) continue;
                    if (placed[au.placedIndex].inVehicle) continue;
                    {
                        Vector3 htp = placed[au.placedIndex].position;
                        htp.m_Y += 1.0f;
                        const float hdx = htp.m_X - eyeA.m_X, hdy = htp.m_Y - eyeA.m_Y,
                                    hdz = htp.m_Z - eyeA.m_Z;
                        const float hh = sqrtf(hdx*hdx + hdz*hdz);
                        if (hh > 0.5f && hh < 120.0f)
                        {
                            const float hWantYaw = atan2f(-hdx, -hdz);
                            const float hWantPitch = atan2f(hdy, hh);
                            const float hoY = fabsf(AngleDiff(soldier.yaw, hWantYaw)) * 180.0f / 3.14159265f;
                            const float hoP = fabsf(hWantPitch - soldier.pitch) * 180.0f / 3.14159265f;
                            const float hc = sqrtf(hoY*hoY + hoP*hoP);
                            if (hc < kHudTargetDeg && hc < hudBestCombined)
                            { hudBestCombined = hc; g_hudTargetAI = (int)i; }
                        }
                    }
                    if (!IsHostile(soldier.team, au.homeTeam)) continue;
                    if (au.placedIndex >= placed.size()) continue;
                    Vector3 tp = placed[au.placedIndex].position;
                    tp.m_Y += 1.0f;
                    const float dx = tp.m_X - eyeA.m_X, dy = tp.m_Y - eyeA.m_Y, dz = tp.m_Z - eyeA.m_Z;
                    const float horiz = sqrtf(dx*dx + dz*dz);
                    const float assistRange = (lwPassive.lockOnRange > 0.001f)
                                            ? lwPassive.lockOnRange : 40.0f;
                    if (horiz > assistRange) continue;
                    const float wantYaw = atan2f(-dx, -dz);
                    const float wantPitch = atan2f(dy, (horiz > 0.001f) ? horiz : 0.001f);
                    const float offYaw = fabsf(AngleDiff(wantYaw, soldier.yaw)) * 180.0f / 3.14159265f;
                    const float offPitch = fabsf(wantPitch - soldier.pitch) * 180.0f / 3.14159265f;
                    if (offYaw > coneX || offPitch > coneY) continue;
                    {
                        const float dist3 = sqrtf(dx*dx + dy*dy + dz*dz);
                        if (dist3 > 0.001f)
                        {
                            const Vector3 losDir(dx / dist3, dy / dist3, dz / dist3);
                            float hitDist = 0.0f; Vector3 hitPt;
                            if (FireRayHitTest(eyeA, losDir, dist3, uniqueModels, placed,
                                               hitDist, hitPt)
                                && hitDist < dist3 - 0.5f)
                                continue;
                        }
                    }
                    const float combined = sqrtf(offYaw*offYaw + offPitch*offPitch);
                    if (combined < bestCombined)
                    {
                        bestCombined = combined;
                        bestOffYaw = offYaw; bestOffPitch = offPitch;
                        bestWantYaw = wantYaw; bestWantPitch = wantPitch;
                        bestIdx = (int)i;
                    }
                }

                {
                    static uint64_t lastHudTargetLogUs = 0;
                    const uint64_t nowUs = sceKernelGetProcessTimeWide();
                    if (nowUs - lastHudTargetLogUs > 1000000ull)
                    {
                        lastHudTargetLogUs = nowUs;
                        if (g_hudTargetAI >= 0 && (size_t)g_hudTargetAI < g_aiUnits.size())
                        {
                            const AIUnitState& hau = g_aiUnits[(size_t)g_hudTargetAI];
                            if (kDiagVerbose) checkpointf("M244 HUD target: idx=%d team=%d playerTeam=%d "
                                        "isFriendly=%d life=%d maxHealth=%.1f angle=%.1f",
                                        g_hudTargetAI, hau.homeTeam, soldier.team,
                                        (int)(hau.homeTeam == soldier.team),
                                        (int)hau.life, hau.maxHealth, hudBestCombined);
                        }
                        else
                        {
                            if (kDiagVerbose) checkpointf("M244 HUD target: NONE found this second (cone=%.0f deg)",
                                        kHudTargetDeg);
                        }
                    }
                }

                if (bestCombined < 1e8f && g_playerVehicle < 0 && !soldier.dying && !uiOwnsInput)
                {
                    if (g_optAimAssist)
                    {
                    assistFrictionX = kAssistMinScale
                        + (1.0f - kAssistMinScale) * (bestOffYaw / coneX);
                    assistFrictionY = kAssistMinScale
                        + (1.0f - kAssistMinScale) * (bestOffPitch / coneY);
                    }

                    (void)kAssistMagnetPerSec;
                    const float closeX = 1.0f - (bestOffYaw / coneX);
                    const float closeY = 1.0f - (bestOffPitch / coneY);
                    const float kx = g_optAutoAim ? fminf(1.0f, kAssistMagnet475 * closeX * deltaSec) : 0.0f;
                    const float ky = g_optAutoAim ? fminf(1.0f, kAssistMagnet475 * closeY * deltaSec) : 0.0f;
                    const float yawBefore = soldier.yaw, pitchBefore = soldier.pitch;
                    soldier.yaw += AngleDiff(soldier.yaw, bestWantYaw) * kx;
                    soldier.pitch += (bestWantPitch - soldier.pitch) * ky;
                    if (bestIdx == s_stickyTarget && g_optStickyReticule)
                    {
                        const float dYaw = AngleDiff(s_stickyYaw, bestWantYaw);
                        const float dPitch = bestWantPitch - s_stickyPitch;
                        const float cap = 0.05f;
                        if (fabsf(dYaw) < cap) soldier.yaw += dYaw * kAssistStickyFrac;
                        if (fabsf(dPitch) < cap) soldier.pitch += dPitch * kAssistStickyFrac;
                    }
                    s_stickyTarget = bestIdx; s_stickyYaw = bestWantYaw; s_stickyPitch = bestWantPitch;
                    g_assistNudgeDeg += (fabsf(AngleDiff(yawBefore, soldier.yaw)) + fabsf(soldier.pitch - pitchBefore)) * 57.29578f;
                    static uint64_t lastAssistLogUs = 0;
                    const uint64_t nowUs = sceKernelGetProcessTimeWide();
                    if (nowUs - lastAssistLogUs > 1000000ull)
                    {
                        lastAssistLogUs = nowUs;
                        checkpointf("M229 assist ACTIVE: offYaw=%.2f offPitch=%.2f "
                                    "-> frictionX=%.2f frictionY=%.2f",
                                    bestOffYaw, bestOffPitch, assistFrictionX, assistFrictionY);
                    }
                }
                if (bestCombined >= 1e8f) s_stickyTarget = -1;
                }
            }

            static bool zoomTouchWasDown = false;
            bool zoomTouchNow = g_testZoomHeld;
            {
                SceTouchData tz;
                memset(&tz, 0, sizeof(tz));
                if (sceTouchPeek(SCE_TOUCH_PORT_FRONT, &tz, 1) >= 0)
                {
                    for (uint32_t ti = 0; ti < tz.reportNum; ++ti)
                    {
                        if (tz.report[ti].x >= 960 && tz.report[ti].y > 544)
                        { zoomTouchNow = true; break; }
                    }
                }
            }
            const bool triDown = false;
            {
                const float zMin = g_playerWeaponValid ? g_playerWeapon.zoomMin : 0.0f;
                const bool canZoom = (zMin > 0.001f);
                const bool zoomLockedOut = soldier.rolling || soldier.thrown;
                const float zMaxW = g_playerWeaponValid ? g_playerWeapon.zoomMax : 0.0f;
                if (soldier.zoomed && soldier.zoomWeapon != g_playerWeaponIndex) { soldier.zoomed = false; soldier.zoomAtMax = false; }
                g_zoomPressEdge = zoomTouchNow && !zoomTouchWasDown && !uiOwnsInput;
                if (zoomTouchNow && !zoomTouchWasDown && !uiOwnsInput && !soldier.dying && !zoomLockedOut && canZoom && g_playerVehicle < 0)
                {
                    if (!soldier.zoomed) { soldier.zoomed = true; soldier.zoomAtMax = false; }
                    else if (!soldier.zoomAtMax && fabsf(zMaxW - zMin) > 0.001f && zMaxW > zMin && g_playerWeapon.zoomRate == 0.0f)
                        soldier.zoomAtMax = true;
                    else { soldier.zoomed = false; soldier.zoomAtMax = false; }
                    soldier.zoomWeapon = g_playerWeaponIndex;
                }
                zoomTouchWasDown = zoomTouchNow;
                if (!canZoom || zoomLockedOut) { soldier.zoomed = false; soldier.zoomAtMax = false; soldier.zoomFactor = 1.0f; }
                (void)triDown;

                if (soldier.zoomed && soldier.alertTimer < 0.5f)
                    soldier.alertTimer = 0.5f;
                soldier.zoomFactor = soldier.zoomed ? (soldier.zoomAtMax ? zMaxW : zMin) : 1.0f;
            }

            if (g_uiPendingAction != UI_ACT_NONE)
            {
                switch (g_uiPendingAction)
                {
                    case UI_ACT_RESUME:            UiPop(); break;
                    case UI_ACT_TOGGLE_COLLISION:  debugCollisionOverlay = !debugCollisionOverlay; if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = debugCollisionOverlay ? "On" : "Off"; break;
                    case UI_ACT_TOGGLE_FREECAM:    soldierControlMode = !soldierControlMode; while (UiIsActive()) UiPop(); break;
                    case UI_ACT_TOGGLE_FARSCENE:
                        g_farSceneEnabled = !g_farSceneEnabled;
                        if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = !g_farScene.on ? "None on this map" : g_farSceneEnabled ? "On" : "Off";
                        checkpointf("FARSCENE -> %s", g_farSceneEnabled ? "on" : "off");
                        break;
                    case UI_ACT_TOGGLE_AUTOPRESS:
                        g_autoPressEnabled = !g_autoPressEnabled;
                        if (UiTop()) UiTop()->rows[(size_t)g_uiPendingRow].detail = g_autoPressEnabled ? "On" : "Off";
                        checkpointf("M455 auto menu press %s", g_autoPressEnabled ? "ON" : "OFF");
                        break;
                    case UI_ACT_QUIT_ASK:
                    {
                        UiScreenState q;
                        q.id = UI_SCREEN_DEBUG; q.title = LocString("common.quit", "Quit"); q.pausesGame = true;
                        q.prompt = g_gcBattle.active
                            ? LocString("ifs.pause.warn_quit_meta", "Do you really want to quit this battle? This will be counted as a loss.")
                            : LocString("ifs.pause.warn_quit", "Do you really want to quit this battle?");
                        UiRow r;
                        r = UiRow{}; r.label = LocString("common.no", "No");   r.action = UI_ACT_BACK;     q.rows.push_back(r);
                        r = UiRow{}; r.label = LocString("common.yes", "Yes"); r.action = UI_ACT_QUIT_YES; q.rows.push_back(r);
                        UiPush(q);
                        break;
                    }
                    case UI_ACT_QUIT_YES:
                        if (g_gcBattle.active && !g_missionOver)
                        {
                            std::string other;
                            for (int t = 1; t <= 2 && (size_t)t < g_teams.size(); ++t)
                                if (strcasecmp(g_teams[(size_t)t].name.c_str(), g_gcBattle.playerSide.c_str()) != 0) other = g_teams[(size_t)t].name;
                            if (!other.empty())
                                if (FILE* rf = fopen(GC_RESULT_PATH, "wb")) { fprintf(rf, "mission %s\nwinner %s\n", g_map.mission.c_str(), other.c_str()); fclose(rf); }
                            checkpointf("GCQUIT: the player quit %s - counted as a loss, winner \"%s\"", g_map.mission.c_str(), other.c_str());
                        }
                        LeaveMission(false); break;
                    case UI_ACT_OPEN_DEBUG:
                        UiPush(UiBuildDebugOptions(true, !soldierControlMode, debugCollisionOverlay));
                        break;

                    case UI_ACT_RESPAWN:
                        while (UiIsActive()) UiPop();
                        g_lastPlayerAttackerAi = -1;
                        g_lastPlayerKilledSelf = true;
                        if (soldier.dying) { g_deathCam.done = true; soldier.deathAnimTimer = 0.0f; soldier.thrown = false; checkpoint("RESPAWN: Suicide while dying - to the spawn screens"); }
                        beginSoldierDeath(soldier.position);
                        break;

                    case UI_ACT_RESTART_MATCH:
                        restartMatch();
                        break;

                    case UI_ACT_PICK_FACTION:
                        {
                            static int s_side2 = -1;
                            if (s_side2 < 0) { s_side2 = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t nb = fread(b, 1, sizeof(b) - 1, f); b[nb] = 0; fclose(f); if (strstr(b, "side2")) s_side2 = 1; } }
                            if (s_side2 == 1) g_uiPendingRow = 1;
                        }
                        if (g_uiPendingRow == 2)
                        {
                            int n1 = 0, n2 = 0;
                            for (const AIUnitState& au : g_aiUnits)
                                if (au.life == AI_LIFE_ALIVE && au.placedIndex < placed.size())
                                    { if (placed[au.placedIndex].team == 1) ++n1; else if (placed[au.placedIndex].team == 2) ++n2; }
                            soldier.team = (n2 < n1) ? 2 : 1;
                        }
                        else soldier.team = (g_uiPendingRow == 1) ? 2 : 1;
                        g_playerTeamForScripts = soldier.team;
                        g_playerTeam = soldier.team;
                        checkpointf("MILESTONE 301 - real faction chosen: team %d", soldier.team);
                        UiPop();
                        UiOpenPostSelect(soldier.team);
                        break;

                    case UI_ACT_BACK_TO_POST:
                        UiPop();
                        if (g_changeClassInPlace) { g_changeClassInPlace = false; break; }
                        UiOpenPostSelect(soldier.team);
                        break;

                    case UI_ACT_PICK_UNIT:
                        g_ccPrevClass = g_playerLoadoutClass;
                        g_ccSavePos = soldier.position; g_ccSaveYaw = soldier.yaw;
                        g_ccSaveHpFrac = (PlayerMaxHealthFor(soldier.isDroideka) > 0.0f) ? soldier.health / PlayerMaxHealthFor(soldier.isDroideka) : 1.0f;
                        if (g_uiPendingRow >= 0 && (size_t)g_uiPendingRow < g_uiUnitRoster.size())
                        {
                            g_uiChosenUnitClass = g_uiPendingRow;
                            const std::string forcedCls = AutotestForcedPlayerClass();
                            const std::string cls = forcedCls.empty() ? g_uiUnitRoster[(size_t)g_uiPendingRow] : forcedCls;

                            auto bit = g_classBodyModel.find(cls);
                            if (bit != g_classBodyModel.end() && bit->second != MODEL_LOAD_FAILED)
                                soldierModelIndex = bit->second;

                            auto wit2 = g_unitClassWeapon.find(cls);
                            if (wit2 != g_unitClassWeapon.end()
                                && wit2->second >= 0
                                && (size_t)wit2->second < g_weaponTable.size())
                            {
                                const WeaponStats& ws = g_weaponTable[(size_t)wit2->second];
                                g_weaponModelIndex = ws.modelIsIconOnly ? (size_t)-1 : ws.modelIndex;
                                g_playerWeapon = ws;
                                g_playerWeaponValid = true;
                                g_playerWeaponIndex = wit2->second;

                                InitPlayerLoadout(soldier, cls);
                                g_playerLoadoutClass = cls;
                                soldier.ammoInClip = (int)PlayerClipSize();
                                checkpointf("MILESTONE 144 - spawned as \"%s\": body model %u, weapon \"%s\"",
                                    cls.c_str(), (unsigned)soldierModelIndex, ws.name.c_str());
                            }
                        }
                        {
                            int cpIdx = g_uiChosenPost;
                            if (!UiPostRowFriendly(cpIdx, soldier.team))
                            {
                                const CommandPostState* nf = ChooseNearestFriendlyCP(soldier.team, soldier.position);
                                const int was = cpIdx; cpIdx = nf ? (int)(nf - &g_commandPosts[0]) : -1;
                                checkpointf("SPAWNCP: chosen post %d is no longer ours - spawning at the nearest friendly one (%d)", was, cpIdx);
                            }
                            const int walkerPost = UiPostWalker(cpIdx);
                            if (walkerPost >= 0 || (cpIdx >= 0 && (size_t)cpIdx < g_commandPosts.size()))
                            {
                                float spawnYaw = 0.0f;
                                if (walkerPost >= 0)
                                {
                                    const VehicleState& wv = g_vehicles[(size_t)walkerPost];
                                    soldier.position = VehiclePostSpawnPoint(wv, g_vehicleClassDefs[wv.cls], placed,
                                                                             g_spawnSlotCounter++, spawnYaw);
                                }
                                else
                                soldier.position = ChooseRealSpawnPosition(
                                    g_commandPosts[(size_t)cpIdx], g_spawnSlotCounter++, &spawnYaw);
                                soldier.yaw = spawnYaw;
                                const float rawNodeY = soldier.position.m_Y;
                                float gy; Vector3 gn;
                                const bool gotGround = GetCombinedGroundHeightAt(terrainData, uniqueModels, placed,
                                    soldier.position.m_X, rawNodeY, soldier.position.m_Z,
                                    soldierTerrainHint, gy, gn, SIZE_MAX, true);
                                if (gotGround)
                                {
                                    soldier.position.m_Y = gy;
                                    soldier.groundNormal = gn;
                                }
                                checkpointf("MILESTONE 303 spawn: cp=%d slot=%u rawNodeY=%.2f groundLookup=%s groundY=%.2f finalY=%.2f",
                                    cpIdx, g_spawnSlotCounter - 1, rawNodeY,
                                    gotGround ? "OK" : "FAILED", gotGround ? gy : 0.0f, soldier.position.m_Y);
                                if (g_laatSpawnDbg && walkerPost >= 0)
                                {
                                    const VehicleState& lw = g_vehicles[(size_t)walkerPost];
                                    checkpointf("LAATSPAWN player SPAWNED on vehicle #%d \"%s\" at (%.2f,%.2f,%.2f) floor %s "
                                                "(hull %s at (%.1f,%.1f,%.1f))",
                                                walkerPost, lw.cls.c_str(), soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                                                gotGround ? "FOUND" : "NONE",
                                                lw.flyState == 0 ? "LANDED" : "NOT LANDED",
                                                placed[lw.placedIndex].position.m_X, placed[lw.placedIndex].position.m_Y,
                                                placed[lw.placedIndex].position.m_Z);
                                }
                                LogSpawnSafety("player", -1, soldier.team, soldier.position, placed);
                            }
                        }
                        while (UiIsActive()) UiPop();
                        FireCharacterSpawnEvent((void*)&soldier);
                        {
                            const std::string* hc = HeroClassForTeam(soldier.team);
                            const bool asHero = g_playerIsHero && hc != nullptr && g_playerLoadoutClass == *hc;
                            auto hlit = g_unitClassLoadout.find(g_playerLoadoutClass);
                            const bool pickedHero = hlit != g_unitClassLoadout.end()
                                && (!hlit->second.heroSpawnCue.empty() || g_playerLoadoutClass.find("_hero_") != std::string::npos);
                            g_playerHeroMaxHealth = 0.0f;
                            g_playerHeroEnergyBar = g_playerHeroEnergyRestore = g_playerHeroEnergyRestoreIdle = 0.0f;
                            g_playerHeroEnergyDrainSprint = g_playerHeroEnergyMinSprint = 0.0f;
                            g_playerHeroMaxSpeed = g_playerHeroMaxStrafe = g_playerHeroMaxTurn = g_playerHeroJumpHeight = 0.0f;
                            if (hlit != g_unitClassLoadout.end()) PlayerBuildControlSpeed(hlit->second, hlit->first);
                            else g_playerControlSpeed.clear();
                            if (asHero || pickedHero)
                            {
                                auto lit = (asHero && hc != nullptr) ? g_unitClassLoadout.find(*hc) : hlit;
                                g_playerHeroMaxHealth = (lit != g_unitClassLoadout.end() && lit->second.classMaxHealth > 0.0f) ? lit->second.classMaxHealth : g_soldierMaxHealth;
                                if (lit != g_unitClassLoadout.end())
                                {
                                    const UnitLoadout& lo = lit->second;
                                    g_playerHeroEnergyBar = lo.classEnergyBar > 0.0f ? lo.classEnergyBar : 100.0f;
                                    g_playerHeroEnergyRestore = lo.classEnergyRestore > 0.0f ? lo.classEnergyRestore : 15.0f;
                                    g_playerHeroEnergyRestoreIdle = lo.classEnergyRestoreIdle > 0.0f ? lo.classEnergyRestoreIdle : 25.0f;
                                    g_playerHeroEnergyDrainSprint = lo.classEnergyDrainSprint > 0.0f ? lo.classEnergyDrainSprint : 15.0f;
                                    g_playerHeroEnergyMinSprint = lo.classEnergyMinSprint > 0.0f ? lo.classEnergyMinSprint : 20.0f;
                                    g_playerHeroMaxSpeed = lo.maxSpeed > 0.0f ? lo.maxSpeed : 9.0f;
                                    g_playerHeroMaxStrafe = lo.classMaxStrafeSpeed > 0.0f ? lo.classMaxStrafeSpeed : 6.6f;
                                    g_playerHeroMaxTurn = lo.classMaxTurnSpeed > 0.0f ? lo.classMaxTurnSpeed : 6.0f;
                                    g_playerHeroJumpHeight = lo.classJumpHeight > 0.0f ? lo.classJumpHeight : 3.5f;
                                }
                                soldier.energy = PlayerEnergyBarFor(soldier.isDroideka);
                                if (lit != g_unitClassLoadout.end() && !lit->second.heroSpawnCue.empty())
                                    RequestVoiceOver(lit->second.heroSpawnCue);
                                checkpointf("HEROES the player spawned as \"%s\" (%.0f HP, %.0f energy, restore %.0f/%.0f, speed %.1f/%.1f turn %.1f jump %.1f)", g_playerLoadoutClass.c_str(), g_playerHeroMaxHealth,
                                            PlayerEnergyBarFor(soldier.isDroideka), g_playerHeroEnergyRestore, g_playerHeroEnergyRestoreIdle,
                                            PlayerMaxSpeed(), PlayerMaxStrafeSpeed(), PlayerMaxTurnSpeed(), PlayerJumpHeight());
                            }
                            else if (g_playerIsHero && soldier.team >= 1 && soldier.team < 8)
                            {
                                g_playerIsHero = false; g_heroTeam[soldier.team].sinceDeath = 0.0f;
                                checkpointf("HEROES the player spawned as \"%s\" instead - the hero is given up", g_playerLoadoutClass.c_str());
                            }
                            if (!asHero && !pickedHero && soldier.team >= 1 && soldier.team < 8)
                            {
                                if (g_playerHeroOwned[soldier.team])
                                    checkpointf("HEROES the player spawned as \"%s\" - the owned hero is given up", g_playerLoadoutClass.c_str());
                                g_playerHeroOwned[soldier.team] = false;
                            }
                            g_heroSwapHidden = false;
                        }
                        soldier.health = PlayerMaxHealthFor(soldier.isDroideka) * ((g_changeClassInPlace && !g_playerIsHero) ? fminf(1.0f, fmaxf(0.0f, g_ccSaveHpFrac)) : GcSpawnHealthScale(soldier.team));
                        LogPlayerMaxHealth("spawn", g_playerLoadoutClass, soldier.isDroideka);
                        g_playerChatterStreak = 0; g_playerChatterTarget = -1;
                        ResetSoldierTransientState(soldier);
                        if (g_changeClassInPlace)
                        {
                            g_changeClassInPlace = false;
                            soldier.position = g_ccSavePos; soldier.yaw = g_ccSaveYaw;
                            checkpointf("CHANGECLASS \"%s\" -> \"%s\" in place, health %.0f", g_ccPrevClass.c_str(), g_playerLoadoutClass.c_str(), soldier.health);
                        }
                        g_playerClassName = g_playerLoadoutClass;
                        if (!g_ccPrevClass.empty() && strcasecmp(g_ccPrevClass.c_str(), g_playerLoadoutClass.c_str()) != 0)
                            CampFireChangeClass(g_playerSoldierForScripts);
                        break;

                    case UI_ACT_PICK_POST:
                        if (g_uiPendingRow >= 0 && (size_t)g_uiPendingRow < g_uiPostRows.size())
                            g_uiChosenPost = g_uiPostRows[(size_t)g_uiPendingRow];
                        UiPop();
                        UiOpenUnitSelect(soldier.team);
                        break;

                    default: HandleSettingsAction(g_uiPendingAction); break;
                }
                g_uiPendingAction = UI_ACT_NONE;
            }
    }
}

static void MissingDataScreenIfNeeded(bool force = false)
{
#ifndef SWBF2_HEADLESS
    static const char* const kNeed[] = { "core.lvl", "common.lvl", "ingame.lvl", "shell.lvl", "mission.lvl" };
    std::string missing;
    for (const char* n : kNeed)
        if (!FileExists((std::string(GAME_DATA_ROOT) + n).c_str())) { if (!missing.empty()) missing += ", "; missing += n; }
    if (missing.empty() && !force) return;
    if (missing.empty()) missing = "(none - autotest nodata)";
    logf("NODATA: missing %s under %s - showing the install message\n", missing.c_str(), GAME_DATA_ROOT);
    if (g_log) fflush(g_log);
    LoadRealFont("app0:ZeroesThree.ttf", 26, g_uiFont);
    const char* const lines[] = {
        "Star Wars Battlefront II game data not found.",
        "",
        "Copy the GameData folder from your own PC copy of the game to",
        "ux0:data/swbf2/GameData/",
        "so that this folder exists:",
        "ux0:data/swbf2/GameData/data/_lvl_pc/",
        "",
        "Press X to exit." };
    uint32_t prev = 0xffffffffu;
    for (;;)
    {
        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        UiBeginOverlay();
        float y = SCREEN_H * 0.30f;
        for (const char* ln : lines)
        {
            const float w = RealTextWidth(g_uiFont, ln, 0.8f);
            DrawRealText(g_uiFont, ln, (SCREEN_W - w) * 0.5f, y, 0.8f, 1.0f, 1.0f, 1.0f, 1.0f);
            y += 30.0f;
        }
        const std::string miss = "Missing: " + missing;
        const float mw = RealTextWidth(g_uiFont, miss.c_str(), 0.6f);
        DrawRealText(g_uiFont, miss.c_str(), (SCREEN_W - mw) * 0.5f, y + 20.0f, 0.6f, 0.75f, 0.75f, 0.75f, 1.0f);
        UiEndOverlay();
        static int s_ndFrames = 0;
        if (force && ++s_ndFrames == 30) { SaveScreenshotTGA("nodata"); logf("NODATA: screenshot taken\n"); if (g_log) fflush(g_log); }
        vglSwapBuffers(GL_FALSE);
        if (force && s_ndFrames > 120) { sceKernelExitProcess(0); for (;;) sceKernelDelayThread(1000000); }
        SceCtrlData pad; sceCtrlPeekBufferPositive(0, &pad, 1);
        const uint32_t pressed = pad.buttons & ~prev; prev = pad.buttons;
        if (pressed & (SCE_CTRL_CROSS | SCE_CTRL_CIRCLE | SCE_CTRL_START)) { sceKernelExitProcess(0); for (;;) sceKernelDelayThread(1000000); }
    }
#endif
}

int main(int argc, char *argv[])
{
    {
        FILE* sf = fopen("ux0:data/swbf2/seed.txt", "r");
        if (sf) { unsigned seed = 0; if (fscanf(sf, "%u", &seed) == 1) srand(seed * 7919u + 1u); fclose(sf); }
    }
    if (FileExists("ux0:data/swbf2/netlog.txt") || FileExists("ux0:data/swbf2/autotest.txt")) InitNetLog();

    remove("ux0:data/swbf2/swbf2render.prev.log");
    rename(LOG_PATH, "ux0:data/swbf2/swbf2render.prev.log");
    g_log = fopen(LOG_PATH, "w");
    logf("swbf2render diagnostic log\n");
    logf("BUILD: milestone %d compiled %s %s\n", SWBF2_BUILD_MILESTONE, __DATE__, __TIME__);
    LoadConsoleOverlay();
    logMemory("startup, before Level::FromFile");
    logMallinfo("cold start, before any .lvl load");
    LibSWBF2::Logging::Logger::SetLogfileLevel(LibSWBF2::ELogType::Error);
    g_loadStartTime = sceKernelGetProcessTimeWide();
    logLoadTiming("load sequence started");
    g_modelTexturesUploaded = false;

    {
        std::string autotest;
        if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r"))
        {
            char buf[256] = {0}; const size_t n = fread(buf, 1, sizeof(buf) - 1, af); buf[n] = 0; autotest = buf; fclose(af);
        }
        const bool shellTest = autotest.find("shell") != std::string::npos;
        g_aiProf = autotest.find("aiprof") != std::string::npos;
        g_reinfTrace = autotest.find("reinftrace") != std::string::npos;
        if (autotest.find("pcai") != std::string::npos) AiRulesMode() = AI_RULES_PC;
        g_heroAiDiag = autotest.find("heroai") != std::string::npos;
        g_bargeDiag = autotest.find("barge") != std::string::npos;
        g_rdMenuDbg = autotest.find("rdmenu") != std::string::npos;
        g_menuTextDbg = autotest.find("menutext") != std::string::npos;
        g_uiSndDbg = autotest.find("menusnd") != std::string::npos;
        g_menuSndOld = autotest.find("menusndold") != std::string::npos;
        g_menuTextOldDbg = autotest.find("menutextold") != std::string::npos;
        g_uiBlkWhiteDbg = autotest.find("blkwhite") != std::string::npos;
        g_shellNoMovieDbg = autotest.find("nomovie") != std::string::npos;
        g_uiBlkPushOldDbg = autotest.find("blkpushold") != std::string::npos;
        g_playerGunDbg = autotest.find("playergun") != std::string::npos;
        g_noPlayerWeaponDbg = autotest.find("noweapon") != std::string::npos;
        g_spawnCountOld = autotest.find("spawncountold") != std::string::npos;
        g_vehSpawnOld = autotest.find("vehspawnold") != std::string::npos;
        g_vehSpawnDbg = autotest.find("vehspawn") != std::string::npos;
        g_laatSpawnDbg = autotest.find("laatspawn") != std::string::npos;
        g_laatSpawnOldDbg = autotest.find("laatspawnold") != std::string::npos;
        g_campMusicOldDbg = autotest.find("musicold") != std::string::npos;
        g_musicPickOldDbg = autotest.find("musicpickold") != std::string::npos;
        g_spaMusicOldDbg = autotest.find("spamusicold") != std::string::npos;
        g_musicLvlOldDbg = autotest.find("musiclvlold") != std::string::npos;
        g_soundClipDedupeOldDbg = autotest.find("clipsold") != std::string::npos;
        g_seatKeyOldDbg = autotest.find("seatkeyold") != std::string::npos;
        g_seatPauseOldDbg = autotest.find("seatpauseold") != std::string::npos;
        g_seatEyeOldDbg = autotest.find("seateyeold") != std::string::npos;
        g_laatSeatsDbg = autotest.find("laatseats") != std::string::npos;
        g_laatBallDbg = autotest.find("ball_rig") != std::string::npos;
        g_laatBallOldDbg = autotest.find("ball_sink_old") != std::string::npos;
        g_laatBallPitchOldDbg = autotest.find("ball_axis_old") != std::string::npos;
        g_ballGunnerDbg = autotest.find("ballgunner") != std::string::npos;
        const bool heroOnToken = autotest.find("heroeson") != std::string::npos;
        g_heroAssaultAlways = autotest.find("heroalways") != std::string::npos;
        g_heroProofDbg = autotest.find("heroproof") != std::string::npos;
        g_heroFfOldDbg = autotest.find("heroffold") != std::string::npos;
        g_heroFfDbg = autotest.find("heroffdbg") != std::string::npos;
        g_heatDebug = autotest.find("heatdbg") != std::string::npos;
        {
            const size_t tp = autotest.find("trace=");
            if (tp != std::string::npos)
                for (const char* c = autotest.c_str() + tp + 6; *c >= '0' && *c <= '9';)
                {
                    char* end = nullptr; g_aiTraceSet.insert((size_t)strtoul(c, &end, 10));
                    c = end; if (*c == ',') ++c;
                }
        }
        {
            const size_t bp = autotest.find("blackbox=");
            if (bp != std::string::npos)
                for (const char* c = autotest.c_str() + bp + 9; (*c >= '0' && *c <= '9') || *c == '.';)
                { char* end = nullptr; g_bbAtSec.push_back(strtof(c, &end)); c = end; if (*c == ',') ++c; }
            const size_t up = autotest.find("bbunit=");
            if (up != std::string::npos) g_bbFixedUnit = atoi(autotest.c_str() + up + 7);
            g_bbSamples = autotest.find("samples") != std::string::npos;
            g_ptrackDbg = autotest.find("ptrack") != std::string::npos;
            g_thrownFreezeOldDbg = autotest.find("thrownfreezeold") != std::string::npos;
            g_pilotExposeOldDbg = autotest.find("pilotexposeold") != std::string::npos;
            g_vehDisableOld = autotest.find("vehdisableold") != std::string::npos;
            g_flyBailOldDbg = autotest.find("flybailold") != std::string::npos;
            g_bailAlwaysOldDbg = autotest.find("bailprobold") != std::string::npos;
            g_aiOpenRadOldDbg = autotest.find("openradold") != std::string::npos;
            g_aidiffDbg = autotest.find("aidiff") != std::string::npos;
            g_landExitOldDbg = autotest.find("landexitold") != std::string::npos;
            g_flyCrashOldDbg = autotest.find("flycrashold") != std::string::npos;
            g_seatInitOldDbg = autotest.find("seatinitold") != std::string::npos;
            g_walkTurnOldDbg = autotest.find("walkturnold") != std::string::npos;
            g_vehLegOldDbg = autotest.find("vehlegold") != std::string::npos;
            g_vehHoldOldDbg = autotest.find("vehholdold") != std::string::npos;
            g_vehPostOldDbg = autotest.find("vehpostold") != std::string::npos;
            g_vehPostDbg = autotest.find("vehpost") != std::string::npos;
            g_hoverLegDbg = autotest.find("hoverleg") != std::string::npos;
            g_hoverRetailRadDbg = autotest.find("hoverrad") != std::string::npos;
            g_pinPlayer = autotest.find("pinplayer") != std::string::npos;
            AiScriptModifierOff() = autotest.find("aidiffold") != std::string::npos;
            {
                const size_t dp = autotest.find("aidiff=");
                if (dp != std::string::npos) { const int lv = atoi(autotest.c_str() + dp + 7); AiDifficultyLevel() = (lv == 3) ? 3 : 2; }
            }
        }
        {
            const size_t sp = autotest.find("padsel=");
            if (sp != std::string::npos)
            {
                const char* c = autotest.c_str() + sp + 7;
                while (*c >= '0' && *c <= '9')
                {
                    char* end = nullptr;
                    PadSelPress p; p.frame = (uint32_t)strtoul(c, &end, 10); p.buttons = SCE_CTRL_SELECT; c = end;
                    if (c[0] == '+' && c[1] == 'l' && c[2] == 'r') { p.buttons |= SCE_CTRL_LTRIGGER | SCE_CTRL_RTRIGGER; c += 3; }
                    g_padSelFrames.push_back(p);
                    if (*c != ',') break;
                    ++c;
                }
            }
            g_freeCamBoot = autotest.find("freecamon") != std::string::npos;
        }
        BootHandoffGate();
        const bool shellThisBoot = !FileExists(SHELL_LAUNCH_PATH) && (shellTest || (autotest.empty() && !FileExists("ux0:data/swbf2/mission.txt")));
        g_vglSplashShow = shellThisBoot || autotest.find("vglsplashold") != std::string::npos;
        checkpointf("VGLLOGO: vitaGL boot splash %s (shell this boot %d, launch.txt %d, mission.txt %d, autotest \"%s\")",
                    g_vglSplashShow ? "shown" : "skipped (a mission process is not a boot)",
                    (int)shellThisBoot, (int)FileExists(SHELL_LAUNCH_PATH), (int)FileExists("ux0:data/swbf2/mission.txt"), autotest.c_str());
        InitGraphicsOnce();
        if (heroOnToken) g_heroesEnabled = true;
        logLoadTiming("M532 InitGraphicsOnce");
        MissingDataScreenIfNeeded(autotest.find("nodata") != std::string::npos);
        if (shellThisBoot)
        {
            LoadScreenBegin("shell", "shell", "");
            if (RunShell(shellTest ? autotest : std::string()) != SHELL_LAUNCH_IN_PROCESS) return 0;
        }
    }
    ChooseMission();
    logLoadTiming("M532 ChooseMission");
    {
        const RestartLaunchContext rc = TakeRestartLaunchContext();
        if (rc.present)
        {
            g_restartedRun = true;
            if (rc.rules >= 0 && rc.rules < 4) g_shellGameRules = rc.rules;
            g_fromShell = rc.fromShell != 0;
            checkpointf("RESTARTRELOAD: this run was started by a restart (rules %d, from shell %d)", g_shellGameRules, (int)g_fromShell);
        }
    }
    LoadScreenBegin(g_map.mission, g_map.code, g_map.mode);
    logLoadTiming("M532 LoadScreenBegin");
    RunMissionScriptInit();
    g_playerLoadoutClass = Team1PrimaryClass();

    checkpointf("M480 team 1 primary class: %s", g_playerLoadoutClass.c_str());
    ResetHeroesAndPoints();
    LoadRealPointGains();
    logLoadTiming("mission ScriptInit complete (mission.lvl)");
    if (!FileExists(g_map.worldLvl.c_str()))
    {
        FailForever(("map file does not exist: " + g_map.worldLvl).c_str());
    }
    logf("Loading %s...\n", g_map.worldLvl.c_str());

    Level* lvl = nullptr;
    try
    {
        List<String> subs;
        for (const std::string& n : g_map.worldSubs) subs.Add(String(n.c_str()));
        lvl = TimedLevelFromFile(String(g_map.worldLvl.c_str()), subs.Size() > 0 ? &subs : nullptr);
    }
    catch (const std::exception& e)
    {
        FailForever(("Level::FromFile threw: " + std::string(e.what())).c_str());
    }
    if (lvl == nullptr)
    {
        FailForever("Level::FromFile returned null");
    }
    logLoadTiming("map lvl loaded");
    if (g_map.code.rfind("spa", 0) == 0)
        for (const char* n : { "rep_icon_ass", "cis_icon_ass", "imp_icon_ass", "all_icon_ass",
                               "rep_icon_ass_shield", "cis_icon_ass_shield", "imp_icon_ass_shield", "all_icon_ass_shield",
                               "spa_icon_critsys" })
            GrabLvlTexture(lvl, n);

    const List<World>& allWorlds = lvl->GetWorlds();
    if (allWorlds.Size() == 0) FailForever("no World found in this Level at all");
    const World* world = lvl->GetWorld(String(g_map.code.c_str()));
    if (world == nullptr || world->GetTerrainName().Length() == 0)
        for (size_t w = 0; w < allWorlds.Size(); ++w)
            if (allWorlds[w].GetTerrainName().Length() > 0) { world = &allWorlds[w]; break; }
    if (world == nullptr) world = &allWorlds[0];
    g_mapWorldName = world->GetName().Buffer();
    g_mapTerrainName = world->GetTerrainName().Buffer();
    std::vector<const Instance*> sceneInsts;
    for (size_t w = 0; w < allWorlds.Size(); ++w)
    {
        const List<Instance>& wi = allWorlds[w].GetInstances();
        for (size_t k = 0; k < wi.Size(); ++k) sceneInsts.push_back(&wi[k]);
        logf("M479 world \"%s\": %u instance(s), %u region(s)%s\n", allWorlds[w].GetName().Buffer(), (unsigned)wi.Size(),
             (unsigned)allWorlds[w].GetRegions().Size(), &allWorlds[w] == world ? " (terrain)" : "");
    }
    g_scriptRegions.clear(); g_scriptRegionsByName.clear(); g_rainShadows.clear();
    for (size_t w = 0; w < allWorlds.Size(); ++w)
    {
        const List<Region>& rs = allWorlds[w].GetRegions();
        for (size_t k = 0; k < rs.Size(); ++k)
        {
            DeathRegionInfo r;
            r.name = rs[k].GetName().Buffer();
            r.pos = rs[k].GetPosition();
            r.rot = rs[k].GetRotation();
            r.size = rs[k].GetSize();
            r.type = rs[k].GetType().Buffer();
            std::string lower = r.name;
            for (char& c : lower) c = (char)tolower((unsigned char)c);
            {
                std::string wn = allWorlds[w].GetName().Buffer(); for (char& c : wn) c = (char)tolower((unsigned char)c);
                if (lower.compare(0, 10, "rainshadow") == 0 || wn.find("rainshadow") != std::string::npos)
                    g_rainShadows.push_back(RainShadow{ r.pos, r.rot, r.size, r.type.find("cylinder") != std::string::npos });
            }
            if (g_scriptRegionsByName.find(lower) != g_scriptRegionsByName.end()) continue;
            g_scriptRegionsByName.emplace(lower, (int)g_scriptRegions.size());
            g_scriptRegions.push_back(r);
            logf("AIGOALS region \"%s\" (%s) at (%.1f, %.1f, %.1f) size (%.1f, %.1f, %.1f)\n", r.name.c_str(), r.type.c_str(),
                 r.pos.m_X, r.pos.m_Y, r.pos.m_Z, r.size.m_X, r.size.m_Y, r.size.m_Z);
        }
    }

    std::vector<ModelData> uniqueModels;
    std::unordered_map<std::string, size_t> modelNameToIndex;
    logLoadTiming("M532 worlds gathered");
    g_worldLightFx.clear();
    g_levelOmniLights.clear();
    g_scriptEntities.clear(); g_scriptEntitiesByName.clear();
    g_classMaxHealth.clear();
    g_worldFx.clear();
    g_fxLive.clear(); g_stageFxLive = 0;
    g_damageStages.clear();
    g_pendingFxGeom.clear(); g_fxGeomLinks.clear();
    g_godray.insts.clear();
    CtfFlagsReset();
    std::vector<PlacedInstance> placed;
    g_instAuthoredTeam.clear();
    g_campDormantPlaced.clear();
    uint32_t unresolvedCount = 0;

    for (size_t i = 0; i < sceneInsts.size(); ++i)
    {
        const Instance& inst = *sceneInsts[i];
        const std::string className = inst.GetEntityClassName().Buffer();

        if (inst.GetName().Length() > 0)
        {
            ScriptEntityInfo sei;
            sei.name = inst.GetName().Buffer();
            sei.className = className;
            sei.position = inst.GetPosition();
            sei.rotation = inst.GetRotation();
            std::string lower = sei.name;
            for (char& c : lower) c = (char)tolower((unsigned char)c);
            if (g_scriptEntitiesByName.find(lower) == g_scriptEntitiesByName.end())
            {
                g_scriptEntitiesByName.emplace(lower, (int)g_scriptEntities.size());
                g_scriptEntities.push_back(sei);
            }
        }
        if (ClassLabelOf(lvl, className.c_str()) == "flag")
        {
            CtfRegisterFlagInstance(inst, className, lvl, uniqueModels, modelNameToIndex, placed);
            continue;
        }
        if (g_classMaxHealth.find(className) == g_classMaxHealth.end())
        {
            std::string mh;
            g_classMaxHealth[className] = GetPropertyValueInherited(lvl, className.c_str(), "MaxHealth", mh) ? (float)atof(mh.c_str()) : 0.0f;
        }

        {
            static std::unordered_map<std::string, bool> s_isGodray;
            auto it = s_isGodray.find(className);
            if (it == s_isGodray.end()) it = s_isGodray.emplace(className, ClassLabelOf(lvl, className.c_str()) == "godray").first;
            if (it->second)
            {
                GodrayInst gi; gi.pos = inst.GetPosition(); std::string v;
                if (GetPropertyValueInherited(lvl, className.c_str(), "Radius", v)) gi.radius = (float)atof(v.c_str());
                if (GetPropertyValueInherited(lvl, className.c_str(), "MinLifetime", v)) gi.life0 = (float)atof(v.c_str());
                if (GetPropertyValueInherited(lvl, className.c_str(), "MaxLifetime", v)) gi.life1 = (float)atof(v.c_str());
                if (GetPropertyValueInherited(lvl, className.c_str(), "MinAlpha", v)) gi.a0 = (float)atof(v.c_str());
                if (GetPropertyValueInherited(lvl, className.c_str(), "MaxAlpha", v)) gi.a1 = (float)atof(v.c_str());
                if (GetPropertyValueInherited(lvl, className.c_str(), "Color", v)) { float c[3]; if (sscanf(v.c_str(), "%f %f %f", &c[0], &c[1], &c[2]) == 3) for (int k = 0; k < 3; ++k) gi.col[k] = c[k] / 255.0f; }
                if (GetPropertyValueInherited(lvl, className.c_str(), "NumRays", v)) gi.numRays = std::max(1, atoi(v.c_str()));
                if (GetPropertyValueInherited(lvl, className.c_str(), "SpreadRadius", v)) gi.spread = (float)atof(v.c_str());
                g_godray.insts.push_back(gi);
                continue;
            }
        }
        auto found = modelNameToIndex.find(className);
        size_t modelIdx;
        if (found != modelNameToIndex.end())
        {
            modelIdx = found->second;
        }
        else
        {
            const Model* m = lvl->GetModel(String(className.c_str()));
            std::string geomName = className;
            if (m == nullptr)
            {
                const std::string label = ClassLabelOf(lvl, className.c_str());
                std::string g;
                if ((label == "prop" || label == "building" || label == "destructablebuilding" || label == "animatedprop" || label == "animatedbuilding")
                    && GetPropertyValueInherited(lvl, className.c_str(), "GeometryName", g) && !g.empty())
                {
                    if (g.size() > 4 && strcasecmp(g.c_str() + g.size() - 4, ".msh") == 0) g.resize(g.size() - 4);
                    m = lvl->GetModel(String(g.c_str()));
                    if (m != nullptr) { geomName = g; logf("M530 class \"%s\" (%s) draws its GeometryName \"%s\"\n", className.c_str(), label.c_str(), g.c_str()); }
                }
            }
            if (m == nullptr)
            {
                unresolvedCount++;
                continue;
            }
            ModelData md;
            { const uint64_t bm0 = sceKernelGetProcessTimeWide();
            const CollisionLayerSelect layerSel = ReadCollisionLayers(lvl, className.c_str(), *m);
            BuildModelData(*m, md, nullptr, 0, 0,  true, &layerSel);
            g_m532BuildUs += sceKernelGetProcessTimeWide() - bm0; ++g_m532BuildN; }
            if (md.segments.empty())
            {
                unresolvedCount++;
                continue;
            }
            modelIdx = uniqueModels.size();
            uniqueModels.push_back(md);
            modelNameToIndex[className] = modelIdx;

            const Model* lowdModel = lvl->GetModel(String((geomName + "LOWD").c_str()));
            if (lowdModel != nullptr)
            {
                ModelData lowdMd;
                { const uint64_t bm0 = sceKernelGetProcessTimeWide(); BuildModelData(*lowdModel, lowdMd); g_m532BuildUs += sceKernelGetProcessTimeWide() - bm0; ++g_m532BuildN; }
                if (!lowdMd.segments.empty())
                {
                    size_t lowdIdx = uniqueModels.size();
                    uniqueModels.push_back(lowdMd);
                    uniqueModels[modelIdx].lowdModelIndex = lowdIdx;
                    {
                        ModelData& bm = uniqueModels[modelIdx];
                        uint32_t tris = 0;
                        for (const SegmentData& sg : bm.segments) tris += (sg.glMode == GL_TRIANGLE_STRIP) ? (sg.iCount > 2 ? sg.iCount - 2 : 0) : sg.iCount / 3;
                        if (tris > 0 && bm.boundRadius > 0.0f) bm.lodSwitchDist = bm.boundRadius * sqrtf(208000.0f / (float)tris);
                    }
                    logf("LOD: \"%s\" has a real low-detail variant \"%sLOWD\" (unique model index %u)\n",
                        className.c_str(), className.c_str(), (unsigned)lowdIdx);
                }
            }
        }

        PlacedInstance pi;
        pi.modelIndex = modelIdx;
        pi.position = inst.GetPosition();
        pi.rotation = inst.GetRotation();
        pi.instName = inst.GetName().Buffer();
        pi.worldClass = className;
        {
            std::string vc;
            if (GetPropertyValueInherited(lvl, className.c_str(), "VehicleCollision", vc)
                && (strcasecmp(vc.c_str(), "CLEAR") == 0 || strcasecmp(vc.c_str(), "none") == 0))
            { pi.vehiclePassable = true; logf("MAPPOL: \"%s\" (%s) VehicleCollision \"%s\" - vehicles pass\n", pi.instName.c_str(), className.c_str(), vc.c_str()); }
            std::string sc;
            if (GetPropertyValueInherited(lvl, className.c_str(), "SoldierCollision", sc)
                && (strcasecmp(sc.c_str(), "CLEAR") == 0 || strcasecmp(sc.c_str(), "none") == 0))
            { pi.soldierPassable = true; logf("MAPPOL: \"%s\" (%s) SoldierCollision \"%s\" - soldiers pass\n", pi.instName.c_str(), className.c_str(), sc.c_str()); }
        }
        {
            String tv;
            if (inst.GetProperty(String("Team"), tv) && tv.Length() > 0) g_instAuthoredTeam[(int)placed.size()] = atoi(tv.Buffer());
        }
        const bool isDoorClass = ClassLabelOf(lvl, className.c_str()) == "door";
        if (IsKilledObjectName(pi.instName)) { g_killedPlacedModel[placed.size()] = pi.modelIndex; pi.modelIndex = MODEL_LOAD_FAILED; checkpointf("M525 KillObject(\"%s\"): not placed", pi.instName.c_str()); }
        placed.push_back(pi);
        if (isDoorClass && pi.modelIndex != MODEL_LOAD_FAILED) RegisterDoor(lvl, className, placed.size() - 1, placed, uniqueModels);
        CollectWorldAttachments(lvl, className, pi, uniqueModels[modelIdx]);
        CollectDamageBands(lvl, className, placed.back(), uniqueModels[modelIdx], placed.size() - 1);
    }
    logf("M496 attached lights: %u flare/beam(s) in the world\n", (unsigned)g_worldLightFx.size());
    for (const PendingFxGeom& g : g_pendingFxGeom)
    {
        const Model* m = lvl->GetModel(String(g.model.c_str()));
        if (m == nullptr) { logf("DAMAGEFX geometry \"%s\" for \"%s\": model not in this level\n", g.model.c_str(), g.owner.c_str()); continue; }
        ModelData md;
        BuildModelData(*m, md, nullptr, 0, 0,  false);
        if (md.segments.empty()) continue;
        md.collisionCircles.clear(); md.collisionSegments.clear(); md.floorTris.clear(); md.solidTris.clear(); md.solidBoxes.clear();
        md.segmentGrid = ModelCellGrid(); md.floorGrid = ModelCellGrid(); md.solidGrid = ModelCellGrid(); md.collValid = false;
        PlacedInstance gp; gp.position = g.pos; gp.rotation = g.rot; gp.instName = g.owner + "#fxgeom"; gp.team = -1;
        gp.modelIndex = uniqueModels.size(); uniqueModels.push_back(md);
        RegisterFxGeomLink(placed.size(), gp.modelIndex, g.ownerPlaced);
        placed.push_back(gp);
        logf("DAMAGEFX geometry \"%s\" placed for \"%s\" at (%.1f,%.1f,%.1f), %u segment(s), no collision\n", g.model.c_str(), g.owner.c_str(),
             g.pos.m_X, g.pos.m_Y, g.pos.m_Z, (unsigned)uniqueModels.back().segments.size());
    }

    checkpointf("M532 load profile: BuildModelData %u model(s) %.2f s | shadow casters %.2f, prims+mesh %.2f, grids %.2f, visible-floor %.2f, segments+rest %.2f", g_m532BuildN, g_m532BuildUs / 1e6, g_m532BmdUs[0] / 1e6, g_m532BmdUs[4] / 1e6, g_m532BmdUs[5] / 1e6, g_m532BmdUs[1] / 1e6, g_m532BmdUs[3] / 1e6); logLoadTiming("M532 scene models converted");
    LoadFoliageLayers(lvl, uniqueModels, modelNameToIndex);
    LoadFoliageMask(g_map.worldLvl);
    PlaceLeafPatches(lvl, placed, uniqueModels);
    BuildWorldAnimations(allWorlds, placed);
    logLoadTiming("M532 world animations built");
    logf("Resolved %u placed instance(s) using %u unique model(s); %u instance(s) unresolved (gameplay-logic entities with no direct geometry, expected)\n",
        (unsigned)placed.size(), (unsigned)uniqueModels.size(), (unsigned)unresolvedCount);
    if (getenv("SWBF2_PLACEDUMP"))
        for (const PlacedInstance& pi : placed)
            logf("PLACEDUMP %s %.1f %.1f %.1f r %.1f\n", uniqueModels[pi.modelIndex].debugName.c_str(), pi.position.m_X, pi.position.m_Y, pi.position.m_Z, uniqueModels[pi.modelIndex].boundRadius);
    logLoadTiming("M391 scene instances resolved + models built");

    for (size_t i = 0; i < placed.size() && i < 5; ++i)
    {
        logf("  placed[%u]: modelIndex=%u pos=(%.1f,%.1f,%.1f) rot=(%.2f,%.2f,%.2f,%.2f)\n",
            (unsigned)i, (unsigned)placed[i].modelIndex,
            placed[i].position.m_X, placed[i].position.m_Y, placed[i].position.m_Z,
            placed[i].rotation.m_X, placed[i].rotation.m_Y, placed[i].rotation.m_Z, placed[i].rotation.m_W);
    }

    if (placed.empty())
    {
        FailForever("no instances resolved to a renderable model");
    }

    std::vector<ModelData> skyModels;
    std::vector<SkyDomeModelDef> skyDefs;
    {
        std::vector<SkyDomeModelDef> defs = LoadSkyDomeInfo(lvl);
        LoadSkyStars(lvl->GetConfigs(EConfigType::Skydome));
        const bool spaceSkyNew = !SpaceSkyOldToken();
        Level* skyLvl = (spaceSkyNew && defs.empty()) ? LoadMissionSkyLevel(defs) : nullptr;
        LoadSkySceneInfo(lvl);
        LoadLowResTerrainConfig(lvl);
        LoadLowResSheet(g_map.worldLvl);
        checkpointf("M478 sky: SkyInfo read %d | FogColor %.0f %.0f %.0f FogRange %.1f..%.1f (set %d) -> fog %s | NearSceneRange %d: %.1f %.1f %.1f %.1f -> objects to %.0f m | FarSceneRange %d: %.0f %.0f",
            (int)g_skyScene.read, g_skyScene.fogColor[0] * 255.0f, g_skyScene.fogColor[1] * 255.0f, g_skyScene.fogColor[2] * 255.0f,
            g_skyScene.fogNear, g_skyScene.fogFar, (int)g_skyScene.fogRangeSet, SkyFogOn() ? "ON" : "off",
            g_skyScene.nearSceneN, g_skyScene.nearScene[0], g_skyScene.nearScene[1], g_skyScene.nearScene[2], g_skyScene.nearScene[3],
            SkyObjectDrawDistance(), g_skyScene.farSceneN, g_skyScene.farScene[0], g_skyScene.farScene[1]);
        if (defs.empty())
            for (const char* n : { "geo_sky_dome", "geo_sky_dome_rim", "geo_sky_dome_2" }) { SkyDomeModelDef d; d.geometry = n; d.movementScale = 1.0f; defs.push_back(d); }
        logf("M468 sky: DomeInfo Angle %.1f Ambient %.2f/%.2f/%.2f, %u DomeModel(s)\n",
             g_skyAngleDeg, g_skyAmbient[0], g_skyAmbient[1], g_skyAmbient[2], (unsigned)defs.size());
        for (const SkyDomeModelDef& def : defs)
        {
            const char* name = def.geometry.c_str();
            const Model* m = lvl->GetModel(String(name));
            const Level* modelLvl = lvl;
            if (m == nullptr && skyLvl != nullptr) { m = skyLvl->GetModel(String(name)); if (m != nullptr) modelLvl = skyLvl; }
            if (m == nullptr)
            {
                logf("sky model \"%s\" not found - skipping\n", name);
                continue;
            }
            ModelData md;
            const bool dxtWas = g_modelTexturesDxt; g_modelTexturesDxt = false;
            { const uint64_t sk0 = sceKernelGetProcessTimeWide(); BuildModelData(*m, md); g_m532SkyBuildUs += sceKernelGetProcessTimeWide() - sk0; ++g_m532SkyBuildN; }
            g_modelTexturesDxt = dxtWas;
            if (md.segments.empty())
            {
                logf("sky model \"%s\" found but had no renderable segments - skipping\n", name);
                continue;
            }
            logf("sky model \"%s\": %u segment(s)\n", name, (unsigned)md.segments.size());

            for (SegmentData& s : md.segments)
            {
                if (!s.transparent && !s.hardedged && !s.texName.empty())
                {
                    GrabLvlTexture(modelLvl, s.texName.c_str());
                    auto it = g_lvlTexPixels.find(s.texName);
                    if (it != g_lvlTexPixels.end() && !it->second.px.empty())
                    {
                        double sa = 0.0; const size_t n = it->second.px.size() / 4;
                        for (size_t i = 0; i < n; ++i) sa += it->second.px[i * 4 + 3];
                        s.skyCover = (sa / (double)(n ? n : 1)) < 16.0;
                        logf("FARSCENE sky \"%s\" seg tex %s mean alpha %.0f glow %d -> %s\n", name, s.texName.c_str(), sa / (double)(n ? n : 1),
                             (int)s.glow, s.skyCover ? "covers its footprint" : "texel alpha");
                        if (s.texName != g_lowRes.tex) g_lvlTexPixels.erase(it);
                    }
                }
                float u0 = 1e9f, u1 = -1e9f, v0 = 1e9f, v1 = -1e9f, y0 = 1e9f, y1 = -1e9f;
                if (s.uvs != nullptr)
                    for (uint32_t vv = 0; vv < s.vCount; ++vv)
                    {
                        u0 = fminf(u0, s.uvs[vv].m_X); u1 = fmaxf(u1, s.uvs[vv].m_X);
                        v0 = fminf(v0, s.uvs[vv].m_Y); v1 = fmaxf(v1, s.uvs[vv].m_Y);
                        if (s.verts != nullptr) { y0 = fminf(y0, s.verts[vv].m_Y); y1 = fmaxf(y1, s.verts[vv].m_Y); }
                    }
                logf("M468 sky \"%s\" seg tex=%s transparent=%d hardedged=%d glow=%d scrolling=%d scroll=%.4f/%.4f moveScale=%.3f | %u verts u %.2f..%.2f v %.2f..%.2f y %.1f..%.1f\n",
                     name, s.texName.c_str(), (int)s.transparent, (int)s.hardedged, (int)s.glow, (int)s.scrolling, s.scrollU, s.scrollV, def.movementScale,
                     (unsigned)s.vCount, u0, u1, v0, v1, y0, y1);
            }
            skyModels.push_back(md);
            skyDefs.push_back(def);
        }
        logf("sky: %u of %u dome model(s) resolved\n", (unsigned)skyModels.size(), (unsigned)defs.size());
        BuildSkyStars();
        if (g_skyStars.read)
            logf("SPACESKY Stars: NumStars %d seed %u bright %.0f%% alphaMin %.0f/255 saturation %.2f twinkle %.2f @ %.2f Hz color %d,%d,%d,%d bottom %d (drawn by DrawSkyStars)\n",
                 g_skyStars.numStars, g_skyStars.seed, g_skyStars.brightPct, g_skyStars.alphaMin, g_skyStars.saturation,
                 g_skyStars.twinkleFactor, g_skyStars.twinkleHz,
                 (int)(g_skyStars.color[0] * 255.0f), (int)(g_skyStars.color[1] * 255.0f), (int)(g_skyStars.color[2] * 255.0f), (int)(g_skyStars.color[3] * 255.0f),
                 (int)g_skyStars.bottom);
        for (SkyObjectDef& so : g_skyObjectDefs)
        {
            if (!spaceSkyNew || so.modelIndex != (size_t)-1) continue;
            const Model* sm = lvl->GetModel(String(so.geometry.c_str()));
            if (sm == nullptr) { logf("SPACESKY sky object \"%s\" x%d: no model in the map lvl either - not drawn\n", so.geometry.c_str(), so.count); continue; }
            ModelData smd;
            BuildModelData(*sm, smd);
            if (smd.segments.empty()) { logf("SPACESKY sky object \"%s\": no renderable segments\n", so.geometry.c_str()); continue; }
            smd.debugName = so.geometry;
            uniqueModels.push_back(std::move(smd));
            so.modelIndex = uniqueModels.size() - 1;
            logf("SPACESKY sky object \"%s\" x%d: model from the map lvl, %u segment(s) - drawn in the sky pass\n",
                 so.geometry.c_str(), so.count, (unsigned)uniqueModels[so.modelIndex].segments.size());
        }
        if (skyLvl != nullptr) { ReleaseLevel(skyLvl); skyLvl = nullptr; }
    checkpointf("M532 load profile: sky BuildModelData %u model(s) %.2f s", g_m532SkyBuildN, g_m532SkyBuildUs / 1e6);
    logLoadTiming("M391 sky built");
    }

    Vector3 posMin = placed[0].position;
    Vector3 posMax = placed[0].position;
    for (size_t i = 1; i < placed.size(); ++i)
    {
        const Vector3& p = placed[i].position;
        if (p.m_X < posMin.m_X) posMin.m_X = p.m_X;
        if (p.m_Y < posMin.m_Y) posMin.m_Y = p.m_Y;
        if (p.m_Z < posMin.m_Z) posMin.m_Z = p.m_Z;
        if (p.m_X > posMax.m_X) posMax.m_X = p.m_X;
        if (p.m_Y > posMax.m_Y) posMax.m_Y = p.m_Y;
        if (p.m_Z > posMax.m_Z) posMax.m_Z = p.m_Z;
    }
    const Vector3 center(
        (posMin.m_X + posMax.m_X) * 0.5f,
        (posMin.m_Y + posMax.m_Y) * 0.5f,
        (posMin.m_Z + posMax.m_Z) * 0.5f);
    const float ex = posMax.m_X - posMin.m_X;
    const float ez = posMax.m_Z - posMin.m_Z;
    float radius = 0.5f * sqrtf(ex * ex + ez * ez) + 50.0f;
    logf("scene center=(%.1f,%.1f,%.1f) radius=%.1f\n", center.m_X, center.m_Y, center.m_Z, radius);
    logLoadTiming("M391 scene bounds");

    if (ENABLE_PLACEHOLDER_CHARACTERS)
    {
        size_t geonosianIdx = LoadExternalModel(GEO_LVL_PATH, "gen_inf_geonosian", uniqueModels);
        if (geonosianIdx != MODEL_LOAD_FAILED)
        {
            PlacedInstance cpi;
            cpi.modelIndex = geonosianIdx;
            cpi.position = Vector3(center.m_X, center.m_Y, center.m_Z + radius * 0.6f);
            cpi.rotation = Vector4(0.0f, 0.0f, 0.0f, 1.0f);
            placed.push_back(cpi);
            logf("character \"gen_inf_geonosian\" placed at (%.1f,%.1f,%.1f)\n",
                cpi.position.m_X, cpi.position.m_Y, cpi.position.m_Z);
        }
    }

    static const CRCChecksum IDLE_ANIM_CRC = 4218981781u;

    if (ENABLE_PLACEHOLDER_CHARACTERS)
    {
        const AnimationBank* humanAnimBank = LoadExternalAnimationBank(INGAME_LVL_PATH, "human_0");
        size_t trooperIdx = LoadExternalModel(REPSHELL_LVL_PATH, "rep_inf_ep3trooper", uniqueModels,
            humanAnimBank, IDLE_ANIM_CRC, 0);
        if (trooperIdx != MODEL_LOAD_FAILED)
        {
            const World* conquestWorld = lvl->GetWorld(String((g_map.code + "_conquest").c_str()));
            if (conquestWorld == nullptr)
            {
                logf("World \"geo1_conquest\" not found - can't place clone troopers at real spawn positions\n");
            }
            else
            {
                PlaceAtRealInstances(conquestWorld, "com_bldg_controlzone", trooperIdx, placed);
            }
        }
    }

    TerrainData terrainData;
    const Terrain* terr = lvl->GetTerrain(world->GetTerrainName());
    if (terr != nullptr)
    {
        uint32_t rawTVCount = 0; Vector3* rawTVerts = nullptr;
        terr->GetVertexBuffer(rawTVCount, rawTVerts);
        if (rawTVerts != nullptr && rawTVCount > 0)
        {
            terrainData.vCount = rawTVCount;
            terrainData.verts = new Vector3[rawTVCount];
            memcpy(terrainData.verts, rawTVerts, sizeof(Vector3) * rawTVCount);
        }

        uint32_t rawTUVCount = 0; Vector2* rawTUVs = nullptr;
        terr->GetUVBuffer(rawTUVCount, rawTUVs);
        if (rawTUVs != nullptr && rawTUVCount > 0)
        {
            terrainData.uvCount = rawTUVCount;
            terrainData.uvs = new Vector2[rawTUVCount];
            memcpy(terrainData.uvs, rawTUVs, sizeof(Vector2) * rawTUVCount);
        }

        uint32_t rawTICount = 0; uint32_t* rawTIndices = nullptr;
        bool gotIdx = terr->GetIndexBuffer(ETopology::TriangleList, rawTICount, rawTIndices);
        if (gotIdx && rawTIndices != nullptr && rawTICount > 0)
        {
            terrainData.iCount = rawTICount;
            terrainData.indices = new uint32_t[rawTICount];
            memcpy(terrainData.indices, rawTIndices, sizeof(uint32_t) * rawTICount);
        }
        terrainData.valid = gotIdx && terrainData.verts != nullptr && terrainData.iCount > 0;
        logLoadTiming("M393 terrain buffers fetched from LibSWBF2");

        if (terrainData.valid)
        {
            auto triCells = [&](uint32_t i, int32_t& cx0, int32_t& cx1, int32_t& cz0, int32_t& cz1) {
                const Vector3& ta = terrainData.verts[terrainData.indices[i]];
                const Vector3& tb = terrainData.verts[terrainData.indices[i + 1]];
                const Vector3& tc = terrainData.verts[terrainData.indices[i + 2]];
                cx0 = (int32_t)floorf(fminf(ta.m_X, fminf(tb.m_X, tc.m_X)) / TERRAIN_GRID_CELL);
                cx1 = (int32_t)floorf(fmaxf(ta.m_X, fmaxf(tb.m_X, tc.m_X)) / TERRAIN_GRID_CELL);
                cz0 = (int32_t)floorf(fminf(ta.m_Z, fminf(tb.m_Z, tc.m_Z)) / TERRAIN_GRID_CELL);
                cz1 = (int32_t)floorf(fmaxf(ta.m_Z, fmaxf(tb.m_Z, tc.m_Z)) / TERRAIN_GRID_CELL);
            };
            int32_t gx0 = INT32_MAX, gx1 = INT32_MIN, gz0 = INT32_MAX, gz1 = INT32_MIN;
            for (uint32_t i = 0; i + 2 < terrainData.iCount; i += 3)
            {
                int32_t a0, a1, b0, b1; triCells(i, a0, a1, b0, b1);
                gx0 = std::min(gx0, a0); gx1 = std::max(gx1, a1); gz0 = std::min(gz0, b0); gz1 = std::max(gz1, b1);
            }
            if (gx0 <= gx1 && gz0 <= gz1)
            {
                terrainData.triGridX0 = gx0; terrainData.triGridZ0 = gz0;
                terrainData.triGridW = gx1 - gx0 + 1; terrainData.triGridH = gz1 - gz0 + 1;
                const size_t cells = (size_t)terrainData.triGridW * (size_t)terrainData.triGridH;
                std::vector<uint32_t>& start = terrainData.triGridStart;
                start.assign(cells + 1, 0);
                for (uint32_t i = 0; i + 2 < terrainData.iCount; i += 3)
                {
                    int32_t a0, a1, b0, b1; triCells(i, a0, a1, b0, b1);
                    for (int32_t cz = b0; cz <= b1; ++cz)
                    for (int32_t cx = a0; cx <= a1; ++cx)
                        ++start[(size_t)(cz - gz0) * terrainData.triGridW + (size_t)(cx - gx0) + 1];
                }
                for (size_t k = 0; k < cells; ++k) start[k + 1] += start[k];
                terrainData.triGridTris.assign(start[cells], 0);
                std::vector<uint32_t> fill(start.begin(), start.end() - 1);
                for (uint32_t i = 0; i + 2 < terrainData.iCount; i += 3)
                {
                    int32_t a0, a1, b0, b1; triCells(i, a0, a1, b0, b1);
                    for (int32_t cz = b0; cz <= b1; ++cz)
                    for (int32_t cx = a0; cx <= a1; ++cx)
                        terrainData.triGridTris[fill[(size_t)(cz - gz0) * terrainData.triGridW + (size_t)(cx - gx0)]++] = i;
                }
            }
            logf("MILESTONE 68/394: real terrain triangle grid built - %u triangle(s) into %dx%d cell(s), %u entries\n",
                (unsigned)(terrainData.iCount / 3), terrainData.triGridW, terrainData.triGridH,
                (unsigned)terrainData.triGridTris.size());

            logLoadTiming("M392 terrain buffers + triangle grid");
            ComputeSmoothTerrainNormals(terrainData.verts, terrainData.vCount,
                terrainData.indices, terrainData.iCount, terrainData.smoothNormals);
            terrainData.normals = terrainData.smoothNormals.data();
            terrainData.nCount = (uint32_t)terrainData.smoothNormals.size();
            {
                uint32_t cc = 0; LibSWBF2::Types::Color4u8* cols = nullptr;
                terr->GetColorBuffer(cc, cols);
                if (cc == terrainData.vCount && cols != nullptr)
                {
                    terrainData.bakedColors.resize((size_t)cc * 4);
                    for (uint32_t i = 0; i < cc; ++i)
                    {
                        terrainData.bakedColors[i * 4 + 0] = cols[i].m_Red;  terrainData.bakedColors[i * 4 + 1] = cols[i].m_Green;
                        terrainData.bakedColors[i * 4 + 2] = cols[i].m_Blue; terrainData.bakedColors[i * 4 + 3] = 255;
                    }
                    checkpointf("M457 terrain baked lighting: %u vertex colours", cc);
                    double sum = 0; uint32_t n = 0;
                    for (uint32_t i = 0; i < cc; ++i)
                    {
                        const int b = (cols[i].m_Red + cols[i].m_Green + cols[i].m_Blue) / 3;
                        if (b < 200) { sum += b; ++n; }
                    }
                    if (n > 0) { g_shadowFactor = (float)(sum / n / 255.0); g_shadowFactorFromBake = true; }
                    checkpointf("M459 shadow darkening from the bake: %.3f (%u baked-dark vertices)", g_shadowFactor, n);
                    g_terrainBakePs2Grid = false;
                    {
                        std::string cp = std::string("ux0:data/swbf2/ps2_terrain/") + g_map.code + ".colr";
                        FILE* cf = fopen(cp.c_str(), "rb");
                        if (cf != nullptr)
                        {
                            char mg[4] = {}; uint32_t gn = 0; float ggu = 0.0f;
                            std::vector<uint16_t> grid;
                            if (fread(mg, 1, 4, cf) == 4 && memcmp(mg, "COLR", 4) == 0 && fread(&gn, 4, 1, cf) == 1 && fread(&ggu, 4, 1, cf) == 1
                                && gn > 0 && gn <= 1024 && ggu > 0.0f)
                            {
                                grid.resize((size_t)gn * gn);
                                if (fread(grid.data(), 2, grid.size(), cf) != grid.size()) grid.clear();
                                char dk[4] = {};
                                if (!grid.empty() && fread(dk, 1, 4, cf) == 4 && memcmp(dk, "DARK", 4) == 0)
                                { g_terrainColorDarkening = true; logf("SHADOWS: the PS2 sky sets TerrainColorDarkening - soldiers take the LUMI tint\n"); }
                            }
                            fclose(cf);
                            if (!grid.empty())
                            {
                                const LibSWBF2::Types::Vector3* vp = terrainData.verts;
                                auto sampleAt = [&](float x, float z, bool mirror) -> uint16_t {
                                    if (mirror) z = -z;
                                    int ix = (int)lroundf((x + 0.5f * gn * ggu) / ggu), iz = (int)lroundf((z + (0.5f * gn - 1.0f) * ggu) / ggu);
                                    ix = ix < 0 ? 0 : ix >= (int)gn ? (int)gn - 1 : ix; iz = iz < 0 ? 0 : iz >= (int)gn ? (int)gn - 1 : iz;
                                    return grid[(size_t)iz * gn + (size_t)ix]; };
                                double corr[2] = { 0, 0 };
                                for (int m = 0; m < 2; ++m)
                                {
                                    double sa = 0, sb = 0, saa = 0, sbb = 0, sab = 0; uint32_t k = 0;
                                    for (uint32_t i = 0; i < cc; i += 7, ++k)
                                    {
                                        const double a = (double)((sampleAt(vp[i].m_X, vp[i].m_Z, m == 1) >> 5) & 31), b = cols[i].m_Green;
                                        sa += a; sb += b; saa += a * a; sbb += b * b; sab += a * b;
                                    }
                                    const double va = saa - sa * sa / k, vb = sbb - sb * sb / k;
                                    corr[m] = (va > 0 && vb > 0) ? (sab - sa * sb / k) / sqrt(va * vb) : 0.0;
                                }
                                const bool mirror = corr[1] > corr[0] + 0.1;
                                g_ps2ColrGrid = grid; g_ps2ColrN = gn; g_ps2ColrGu = ggu; g_ps2ColrMirror = mirror;
                                g_terrainBakePs2Grid = true;
                                for (uint32_t i = 0; i < cc; ++i)
                                {
                                    const uint16_t c = sampleAt(vp[i].m_X, vp[i].m_Z, mirror);
                                    terrainData.bakedColors[i * 4 + 0] = (uint8_t)((c & 31) << 2);
                                    terrainData.bakedColors[i * 4 + 1] = (uint8_t)(((c >> 5) & 31) << 2);
                                    terrainData.bakedColors[i * 4 + 2] = (uint8_t)(((c >> 10) & 31) << 2);
                                }
                                checkpointf("SHADOWS: the PS2 bake (%s, n %u gu %.0f) replaces the PC's - correlation with the PC bake %.2f as read, %.2f z-mirrored -> %s",
                                            cp.c_str(), gn, ggu, corr[0], corr[1], mirror ? "mirrored" : "as read");
                                double s2 = 0; uint32_t n2 = 0;
                                for (uint32_t i = 0; i < cc; ++i)
                                {
                                    const int b = (terrainData.bakedColors[i * 4] + terrainData.bakedColors[i * 4 + 1] + terrainData.bakedColors[i * 4 + 2]) / 3;
                                    if (b < 100) { s2 += b; ++n2; }
                                }
                                if (n2 > 0) g_shadowFactor = (float)(s2 / n2 / 124.0);
                            }
                        }
                    }
                }
                else checkpointf("M457 terrain baked lighting MISSING (colours %u, verts %u) - terrain draws unshaded", cc, terrainData.vCount);
            }
            checkpoint("checkpoint: terrain smooth normals computed (position-welded, patch seams closed)");
            logLoadTiming("M392 terrain smooth normals");
            const List<String>& layers = terr->GetLayerTextures();
            const Texture* layerTex = (layers.Size() > 0) ? lvl->GetTexture(layers[0]) : nullptr;
            if (layerTex != nullptr)
            {
                const uint8_t* rawTPixels = nullptr;
                if (layerTex->GetImageData(ETextureFormat::R8_G8_B8_A8, 0, terrainData.tw, terrainData.th, rawTPixels) && rawTPixels != nullptr)
                {
                    size_t byteCount = (size_t)terrainData.tw * (size_t)terrainData.th * 4;
                    uint8_t* owned = new uint8_t[byteCount];
                    memcpy(owned, rawTPixels, byteCount);
                    terrainData.pixels = owned;
                }
            }
            logf("terrain \"%s\": verts=%u indices=%u layer0Texture=%s (%ux%u)\n",
                world->GetTerrainName().Buffer(), (unsigned)terrainData.vCount, (unsigned)terrainData.iCount,
                terrainData.pixels ? layers[0].Buffer() : "none", (unsigned)terrainData.tw, (unsigned)terrainData.th);

            uint32_t bDim = 0, bNumLayers = 0;
            uint8_t* blendData = nullptr;
            logLoadTiming("M392 terrain base texture");
            terr->GetBlendMap(bDim, bNumLayers, blendData);

            if (blendData != nullptr && bDim > 0 && bNumLayers > 0 && layers.Size() >= bNumLayers)
            {
                std::vector<int> slotToUnique(bNumLayers, -1);
                std::vector<std::string> uniqueNames;
                for (uint32_t slot = 0; slot < bNumLayers; ++slot)
                {
                    std::string name = layers[slot].Buffer();
                    int uniqueIdx = -1;
                    for (size_t u = 0; u < uniqueNames.size(); ++u)
                    {
                        if (uniqueNames[u] == name) { uniqueIdx = (int)u; break; }
                    }
                    if (uniqueIdx < 0)
                    {
                        if ((int)uniqueNames.size() >= TerrainData::MAX_BLEND_LAYERS)
                        {
                            logf("terrain blend: layer slot %u (\"%s\") exceeds MAX_BLEND_LAYERS=%d - ignored\n",
                                slot, name.c_str(), TerrainData::MAX_BLEND_LAYERS);
                            continue;
                        }
                        uniqueIdx = (int)uniqueNames.size();
                        uniqueNames.push_back(name);
                    }
                    slotToUnique[slot] = uniqueIdx;
                }
                {
                    TerrainTexInfo ti;
                    if (LoadTerrainTexInfo(g_map.worldLvl, ti))
                    {
                        const float portRepeat = (float)(ti.patchEdge + 1) * ti.gu * 0.5f;
                        if (!ti.dtlx.empty())
                        {
                            terrainData.detailName = ti.dtlx;
                            terrainData.detailScale = 1.0f / ti.gu;
                            GrabLvlTexture(lvl, ti.dtlx.c_str());
                            checkpointf("TERRDTLX %s \"%s\": one repeat per %.1f m (scale %.4f)", g_map.code.c_str(),
                                        ti.dtlx.c_str(), ti.gu, terrainData.detailScale);
                        }
                        else logf("TERRDTLX %s: no DTLX chunk\n", g_map.code.c_str());
                        g_texDumpNames.assign(uniqueNames.begin(), uniqueNames.end());
                        if (!terrainData.detailName.empty()) g_texDumpNames.push_back(terrainData.detailName);
                        for (size_t u = 0; u < uniqueNames.size(); ++u)
                        {
                            int slot = -1;
                            for (int s = 0; s < (int)slotToUnique.size(); ++s)
                                if (slotToUnique[(size_t)s] == (int)u) { slot = s; break; }
                            if (slot < 0 || slot >= (int)ti.scal.size()) continue;
                            const float sc = ti.scal[(size_t)slot];
                            const int ax = slot < (int)ti.axis.size() ? ti.axis[(size_t)slot] : 0;
                            if (sc <= 0.0f) continue;
                            if (ax != 0)
                            {
                                checkpointf("TERRUV %s layer %u \"%s\": SCAL %.1f m but AXIS %d - old UV kept",
                                            g_map.code.c_str(), (unsigned)u, uniqueNames[u].c_str(), sc, ax);
                                continue;
                            }
                            terrainData.layerScale[u] = sc;
                            terrainData.layerOffU[u] = 0.5f * (float)ti.grid * ti.gu / sc;
                            terrainData.layerOffV[u] = (0.5f * (float)ti.grid - 1.0f) * ti.gu / sc;
                            terrainData.layerAxis[u] = ax;
                            terrainData.layerUVValid[u] = true;
                            terrainData.uvOriginU = 0.5f * (float)ti.grid * ti.gu;
                            terrainData.uvOriginV = (0.5f * (float)ti.grid - 1.0f) * ti.gu;
                            terrainData.layerInv[u] = 1.0f / sc;
                            checkpointf("TERRUV %s layer %u \"%s\": SCAL %.1f m/repeat (old %.1f m) -> %.2fx detail",
                                        g_map.code.c_str(), (unsigned)u, uniqueNames[u].c_str(), sc, portRepeat, portRepeat / sc);
                        }
                        if (terrainData.vCount > 0 && terrainData.layerUVValid[0] && terrainData.uvs != nullptr)
                            checkpointf("TERRUV %s sample v0 world %.1f,%.1f oldUV %.3f,%.3f newUV %.3f,%.3f",
                                        g_map.code.c_str(), terrainData.verts[0].m_X, terrainData.verts[0].m_Z,
                                        terrainData.uvs[0].m_X, terrainData.uvs[0].m_Y,
                                        terrainData.verts[0].m_X / terrainData.layerScale[0] + terrainData.layerOffU[0],
                                        terrainData.verts[0].m_Z / terrainData.layerScale[0] + terrainData.layerOffV[0]);
                    }
                    else logf("TERRUV %s: no SCAL/AXIS in the .lvl - old mesh UV kept\n", g_map.code.c_str());
                }
                terrainData.numBlendLayers = (int)uniqueNames.size();
                logf("terrain blend: %u raw layer slot(s) -> %d unique texture(s):\n", bNumLayers, terrainData.numBlendLayers);
                for (size_t u = 0; u < uniqueNames.size(); ++u)
                {
                    logf("  [%u] \"%s\"\n", (unsigned)u, uniqueNames[u].c_str());
                    const Texture* utex = lvl->GetTexture(String(uniqueNames[u].c_str()));
                    if (utex != nullptr)
                    {
                        const uint8_t* rawLPixels = nullptr;
                        if (utex->GetImageData(ETextureFormat::R8_G8_B8_A8, 0,
                            terrainData.layerTw[u], terrainData.layerTh[u], rawLPixels) && rawLPixels != nullptr)
                        {
                            size_t byteCount = (size_t)terrainData.layerTw[u] * (size_t)terrainData.layerTh[u] * 4;
                            uint8_t* owned = new uint8_t[byteCount];
                            memcpy(owned, rawLPixels, byteCount);
                            terrainData.layerPixels[u] = owned;
                        }
                    }
                }

                float minX = terrainData.verts[0].m_X, maxX = minX;
                float minZ = terrainData.verts[0].m_Z, maxZ = minZ;
                for (uint32_t i = 1; i < terrainData.vCount; ++i)
                {
                    float x = terrainData.verts[i].m_X, z = terrainData.verts[i].m_Z;
                    if (x < minX) minX = x; if (x > maxX) maxX = x;
                    if (z < minZ) minZ = z; if (z > maxZ) maxZ = z;
                }
                float rangeX = (maxX - minX) > 0.001f ? (maxX - minX) : 1.0f;
                float rangeZ = (maxZ - minZ) > 0.001f ? (maxZ - minZ) : 1.0f;

                logLoadTiming("M392 terrain layer textures");
                terrainData.blendWeights.resize((size_t)terrainData.vCount * TerrainData::MAX_BLEND_LAYERS, 0.0f);
                uint32_t noCoverageCount = 0;
                float sumMin = 1e9f, sumMax = -1e9f, sumTotal = 0.0f;
                for (uint32_t i = 0; i < terrainData.vCount; ++i)
                {
                    const Vector3& p = terrainData.verts[i];
                    int gx = (int)(((p.m_X - minX) / rangeX) * (bDim - 1) + 0.5f);
                    int gz = (int)(((p.m_Z - minZ) / rangeZ) * (bDim - 1) + 0.5f);
                    if (gx < 0) gx = 0; if (gx >= (int)bDim) gx = bDim - 1;
                    if (gz < 0) gz = 0; if (gz >= (int)bDim) gz = bDim - 1;

                    float* outW = &terrainData.blendWeights[(size_t)i * TerrainData::MAX_BLEND_LAYERS];
                    const uint8_t* cell = blendData + ((size_t)gz * bDim + gx) * bNumLayers;
                    float sum = 0.0f;
                    for (uint32_t slot = 0; slot < bNumLayers; ++slot)
                    {
                        int u = slotToUnique[slot];
                        if (u < 0) continue;
                        float w = cell[slot] / 255.0f;
                        outW[u] += w;
                        sum += w;
                    }
                    if (sum < sumMin) sumMin = sum;
                    if (sum > sumMax) sumMax = sum;
                    sumTotal += sum;
                    if (sum > 0.001f)
                    {
                        for (int u = 0; u < terrainData.numBlendLayers; ++u) outW[u] /= sum;
                    }
                    else
                    {
                        outW[0] = 1.0f;
                        noCoverageCount++;
                    }
                }
                logf("terrain blend: computed per-vertex weights for %u vertices\n", (unsigned)terrainData.vCount);
                logf("terrain blend diag: bbox X=[%.1f,%.1f] Z=[%.1f,%.1f] bDim=%u\n", minX, maxX, minZ, maxZ, bDim);
                logf("terrain blend diag: raw weight sum min=%.3f max=%.3f avg=%.3f, %u vertex/vertices (%.1f%%) had NO coverage (fell back to layer0=1.0)\n",
                    sumMin, sumMax, sumTotal / (float)terrainData.vCount,
                    (unsigned)noCoverageCount, 100.0f * (float)noCoverageCount / (float)terrainData.vCount);
                {
                    uint32_t hist[TerrainData::MAX_BLEND_LAYERS + 1] = {0};
                    uint32_t perLayer[TerrainData::MAX_BLEND_LAYERS] = {0};
                    float maxW[TerrainData::MAX_BLEND_LAYERS] = {0.0f};
                    for (uint32_t i = 0; i < terrainData.vCount; ++i)
                    {
                        const float* w = &terrainData.blendWeights[(size_t)i * TerrainData::MAX_BLEND_LAYERS];
                        int n = 0;
                        for (uint32_t k = 0; k < TerrainData::MAX_BLEND_LAYERS; ++k)
                            if (w[k] > 0.0f) { ++n; ++perLayer[k]; if (w[k] > maxW[k]) maxW[k] = w[k]; }
                        ++hist[n];
                    }
                    checkpointf("M535 terrain weights: %u unique layer(s) | vertices by active layers 0:%u 1:%u 2:%u 3:%u 4:%u 5:%u | vertices touching L0..L4 %u/%u/%u/%u/%u | max weight %.2f/%.2f/%.2f/%.2f/%.2f",
                        (unsigned)terrainData.numBlendLayers,
                        hist[0], hist[1], hist[2], hist[3], hist[4], hist[5],
                        perLayer[0], perLayer[1], perLayer[2], perLayer[3], perLayer[4],
                        maxW[0], maxW[1], maxW[2], maxW[3], maxW[4]);
                }
            }
            else
            {
                logf("terrain blend: blend map unavailable or layer count mismatch - staying on single-texture terrain\n");
            }
        }
        else
        {
            logf("terrain \"%s\" found but had no usable vertex/index data\n", world->GetTerrainName().Buffer());
        }

        if (terrainData.valid && g_lowRes.loaded)
        {
            std::vector<float> dSame, dMirror; uint32_t hint = 0; Vector3 n;
            for (size_t k = 0; k < g_lowRes.vtx.size(); k += 5 * 37)
            {
                float y = 0.0f;
                if (GetTerrainHeightAt(terrainData, g_lowRes.vtx[k], g_lowRes.vtx[k + 2], y, n, hint)) dSame.push_back(fabsf(y - g_lowRes.vtx[k + 1]));
                if (GetTerrainHeightAt(terrainData, g_lowRes.vtx[k], -g_lowRes.vtx[k + 2], y, n, hint)) dMirror.push_back(fabsf(y - g_lowRes.vtx[k + 1]));
            }
            auto med = [](std::vector<float>& v) { if (v.empty()) return -1.0f; std::sort(v.begin(), v.end()); return v[v.size() / 2]; };
            const float ms = med(dSame), mm = med(dMirror);
            logf("FARSCENE sheet vs heightfield: median |dy| %.2f m as read (%u samples), %.2f m z-mirrored (%u)\n", ms, (unsigned)dSame.size(), mm, (unsigned)dMirror.size());
        }
    }
    else
    {
        logf("no terrain resolved for this world\n");
    }
    LoadWorldLighting(lvl);
    LoadEffectDefs(lvl, "the map lvl", nullptr);
    LoadWorldPostFx(lvl);
    {
        const Terrain* wt = (world != nullptr && world->GetTerrainName().Length() > 0) ? lvl->GetTerrain(world->GetTerrainName()) : nullptr;
        if (wt == nullptr && lvl->GetTerrains().Size() > 0) wt = &lvl->GetTerrains()[0];
        uint32_t grid = 0; float ext = 0.0f; const List<float>* hs = nullptr; const List<uint8_t>* wm = nullptr;
        float infoCell = 0.0f; uint32_t info5 = 1;
        bool haveWater = wt != nullptr && wt->GetWater(grid, ext, hs, wm);
        if (haveWater) wt->GetWaterInfo(infoCell, info5);
        else haveWater = lvl->GetLevelWater(grid, ext, hs, wm, infoCell, info5);
        if (haveWater && grid > 0 && ext > 0.0f && wm->Size() >= (size_t)grid * grid / 2)
        {
            WaterFx& w = g_water; w.height = (*hs)[0];
            const float cell = 2.0f * ext / (float)grid, x0 = -ext, z0 = -ext;
            if (infoCell <= 0.0f) infoCell = cell;
            if (info5 == 0) info5 = 1;
            w.info5 = (float)info5;
            for (int a = 0; a < 2; ++a) w.uvPerM[a] = w.tile[a] * (float)info5 / fmaxf(cell, 0.01f);
            const int div = std::max(1, std::min(16, (int)(w.patchDiv * (float)info5 + 0.5f)));
            const float sub = cell / (float)div;
            auto lut = [&](int gx, int gz) {
                uint32_t hsh = (uint32_t)gx * 73856093u ^ (uint32_t)gz * 19349663u; hsh ^= hsh >> 13; hsh *= 0x5bd1e995u; hsh ^= hsh >> 15;
                return (float)(hsh % 11u) / 10.0f; };
            int cells = 0;
            w.wetGrid = (int)grid; w.wetCell = cell; w.wetX0 = x0; w.wetZ0 = z0; w.wet.assign((size_t)grid * grid, 0);
            for (int r = 0; r < (int)grid; ++r) for (int c = 0; c < (int)grid; ++c)
            {
                const uint8_t b = (*wm)[(size_t)r * grid / 2 + c / 2];
                const int nib = (c & 1) ? (b & 15) : (b >> 4);
                if (nib == 0) continue;
                w.wet[(size_t)r * grid + c] = 1;
                WaterFx::Cell wc;
                wc.cx = x0 + ((float)c + 0.5f) * cell; wc.cz = z0 + ((float)r + 0.5f) * cell;
                wc.r = cell * 0.75f; wc.first = (uint32_t)(w.verts.size() / 4);
                for (int sz = 0; sz < div; ++sz) for (int sx = 0; sx < div; ++sx)
                {
                    const int gx = c * div + sx, gz = r * div + sz;
                    const int q[6][2] = { { 0, 0 }, { 1, 0 }, { 1, 1 }, { 0, 0 }, { 1, 1 }, { 0, 1 } };
                    for (const auto& v : q)
                    {
                        w.verts.push_back(x0 + (float)(gx + v[0]) * sub); w.verts.push_back(w.height);
                        w.verts.push_back(z0 + (float)(gz + v[1]) * sub); w.verts.push_back(lut(gx + v[0], gz + v[1]));
                    }
                }
                wc.count = (uint32_t)(w.verts.size() / 4) - wc.first;
                w.cells.push_back(wc);
                ++cells;
            }
            w.nVerts = (int)(w.verts.size() / 4); w.on = w.nVerts > 0;
            checkpointf("M530 water: layer height %.2f, grid %u (INFO cell %.1f, INFO5 %u, %.1f m cells), origin %.1f, tile %.3f/m, %d cell(s) drawn",
                w.height, grid, infoCell, info5, cell, x0, w.uvPerM[0], cells);
        }
    }
    logLoadTiming("static scene models + sky + terrain data built (from geo1.lvl)");

    RunMissionScriptPostLoad();
    logLoadTiming("mission scripts complete (mission.lvl)");
    ResolveSpaceCriticalSystemDeath(lvl, uniqueModels);
    CollectSpaceDestructibleProps(lvl);

    std::vector<VehicleReq> vehicleReqs;
    std::vector<CommandPostInfo> commandPosts;
    std::vector<VehicleReq> turretReqs;
    GatherRealSpawnRequests(lvl, vehicleReqs, commandPosts, turretReqs);
    if (commandPosts.empty()) logf("M479: no command posts in any loaded world of %s\n", g_map.worldLvl.c_str());
    GatherPowerupStations(lvl);

    BuildSpawnPathsFromLevel(lvl);
    BuildBattlefieldBoundaryFromLevel(lvl);
    BuildNavGraphFromLevel(lvl);
    NavApplyTokens();

    if (g_map.mode == "c" || g_gameRules == 2) CtfCacheFlagClasses(lvl, uniqueModels, modelNameToIndex);
    ReleaseLevel(lvl);
    logMemory("after destroying lvl (geo1.lvl) - freed BEFORE opening rep.lvl/cis.lvl/geo.lvl, not after");

    size_t soldierModelIndex = MODEL_LOAD_FAILED;
    logMallinfo("right before SpawnRealVehiclesAndUnits (rep.lvl/cis.lvl/ingame.lvl/tur.lvl)");
    SpawnRealVehiclesAndUnits(vehicleReqs, commandPosts, turretReqs, uniqueModels, placed, soldierModelIndex, terrainData);
    logMallinfo("right after SpawnRealVehiclesAndUnits");
    PruneNavArcsBlockedByWorld(uniqueModels, placed);

    for (size_t i = 0; i < placed.size(); ++i)
    {
        if (placed[i].isSoldier)
        {
            AIUnitState nu;
            nu.placedIndex = i;
            nu.terrainHint = 0;
            { uint32_t s = (uint32_t)i * 2654435761u; s ^= s >> 13; s *= 0x5bd1e995u; s ^= s >> 15; nu.ctrlSeed = (int)(s % 101u); }
            g_aiUnits.push_back(nu);
        }
    }
    logf("main: MILESTONE 63 - %u real AI-movable unit(s) registered\n", (unsigned)g_aiUnits.size());
    {
        uint32_t ok = 0; for (const AIUnitState& a : g_aiUnits) if ((a.ctrlSeed & 3) == 0) ++ok;
        logf("AIDIFF controller seeds: %u of %u AI controllers have (seed & 3) == 0 (the low-health bail-out gate)\n",
             (unsigned)ok, (unsigned)g_aiUnits.size());
    }

    ResolveCommandPostClassTimings();
    logLoadTiming("M382 ResolveCommandPostClassTimings done");
    ResolveSoldierClassProperties();
    logLoadTiming("M382 ResolveSoldierClassProperties done");

    auto heroHpOld = []() -> bool
    {
        static int s = -1;
        if (s < 0)
        {
            s = 0;
            if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r"))
            { char b[256] = {}; const size_t n = fread(b, 1, sizeof(b) - 1, f); fclose(f); if (strstr(b, "herohpold")) s = 1; }
        }
        return s != 0;
    };
    const bool hpOld = heroHpOld();
    auto HuntHpOldToken = []() { char kb[512] = {}; bool r = false; if (FILE* kf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t kn = fread(kb, 1, sizeof(kb) - 1, kf); kb[kn] = 0; fclose(kf); r = strstr(kb, "hunthpold") != nullptr; } return r; };
    CampApplyClassOverrides();
    for (AIUnitState& au : g_aiUnits)
    {
        au.maxHealth = (au.placedIndex < placed.size() && placed[au.placedIndex].isDroideka)
            ? REAL_DROIDEKA_MAX_HEALTH : g_soldierMaxHealth;
        if (au.placedIndex < placed.size())
        {
            const PlacedInstance& ap = placed[au.placedIndex];
            const bool isHeroCls = ap.unitClass.find("_hero_") != std::string::npos
                || std::any_of(g_teams.begin(), g_teams.end(),
                               [&](const TeamInfo& ti) { return ti.heroClass == ap.unitClass; });
            const bool huntHp = g_map.mode == "hunt" && !hpOld && !HuntHpOldToken();
            if (ap.team >= 1 && (!IsCapturingTeam(ap.team) || (isHeroCls && !hpOld) || huntHp))
            {
                auto lit = g_unitClassLoadout.find(ap.unitClass);
                if (lit != g_unitClassLoadout.end() && lit->second.classMaxHealth > 0.0f) au.maxHealth = lit->second.classMaxHealth;
                if (isHeroCls)
                    logf("HERODMG hero \"%s\" (team %d): MaxHealth %.0f from its class (was the shared %.0f)%s\n",
                         ap.unitClass.c_str(), ap.team, au.maxHealth, g_soldierMaxHealth, hpOld ? " [herohpold]" : "");
            }
        }
        au.health = au.maxHealth;
        au.homeTeam = (au.placedIndex < placed.size()) ? placed[au.placedIndex].team : -1;
    }
    {
        std::map<int, int> perCp;
        for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
        {
            AIUnitState& au = g_aiUnits[ui];
            const bool huntTeam = g_map.mode == "hunt" && au.homeTeam >= 1 && IsCapturingTeam(au.homeTeam) && TeamDeathmatchOnly(au.homeTeam);
            if (au.placedIndex >= placed.size() || au.homeTeam < 1 || (IsCapturingTeam(au.homeTeam) && !huntTeam)) continue;
            PlacedInstance& lp = placed[au.placedIndex];
            auto lit = g_unitClassLoadout.find(lp.unitClass);
            if (lit != g_unitClassLoadout.end())
            {
                au.flyer = lit->second.hasJet && lit->second.jetPush > 0.0f;
            }
            au.flyAlt = 5.0f + (float)(ui % 5);
            au.flyOrbit = (float)ui * 1.3f;
            auto ait = g_initialAllyCp.find(au.placedIndex);
            au.allyCp = (ait != g_initialAllyCp.end()) ? ait->second : -1;
            const int cap = g_initialAllyCount.count(au.allyCp) ? g_initialAllyCount[au.allyCp] : 0;
            (void)perCp;
            if (au.allyCp >= 0)
            {
                au.life = AI_LIFE_RESPAWNING; au.respawnTimer = 1.0f + (float)ui * 0.5f;
                lp.team = -1; lp.position.m_Y = -10000.0f;
            }
            logf("  M476 local unit %u \"%s\": health %.0f flyer %d ally post %d (AllyCount %d)%s\n", (unsigned)ui, lp.unitClass.c_str(),
                au.maxHealth, (int)au.flyer, au.allyCp, cap, (au.life == AI_LIFE_RESPAWNING) ? " - waiting" : "");
        }
    }

    {
        unsigned nWait = 0;
        for (AIUnitState& au : g_aiUnits)
        {
            if (au.placedIndex >= placed.size() || au.homeTeam < 1 || !IsCapturingTeam(au.homeTeam)) continue;
            au.life = AI_LIFE_RESPAWNING; au.waveSpawn = true; au.spawnCycleSet = true; au.spawnCycle = 0; au.deathAnimTimer = 0.0f;
            placed[au.placedIndex].team = -1; placed[au.placedIndex].position.m_Y = -10000.0f;
            ++nWait;
        }
        logf("  M509: %u AI wait at the retail spawn gate (cap %d alive per team%s)\n", nWait, g_aiAliveCap, g_uberMode ? ", uber: off" : "");
    }
    if (!CampDormantOldToken())
    {
        unsigned nDormant = 0, nBarred = 0;
        for (AIUnitState& au : g_aiUnits)
        {
            if (au.placedIndex >= placed.size()) continue;
            if (g_campDormantPlaced.count(au.placedIndex)) { au.scriptOnly = true; ++nDormant; }
            const bool barred = au.homeTeam >= 0 && (size_t)au.homeTeam < g_teams.size() && !g_teams[(size_t)au.homeTeam].allowAiSpawn;
            if (!au.scriptOnly && !barred) continue;
            if (barred && !au.scriptOnly) ++nBarred;
            au.life = AI_LIFE_RESPAWNING; au.waveSpawn = true; au.deathAnimTimer = 0.0f; au.respawnTimer = 0.0f;
            placed[au.placedIndex].team = -1; placed[au.placedIndex].position.m_Y = -10000.0f;
        }
        if (nDormant || nBarred) logf("  CAMPSPAWN: %u dormant script-only unit(s), %u unit(s) of AllowAISpawn(false) teams held\n", nDormant, nBarred);
    }

    ResolveWeaponProperties();
    logLoadTiming("M382 ResolveWeaponProperties done");
    ResolveHudAssets();
    logLoadTiming("PROBE resolve* done");
    LoadSoldierAnimationBanks();
    logLoadTiming("PROBE LoadSoldierAnimationBanks done (2x ingame.lvl open)");
    LoadAnimatedSoldierModel(uniqueModels, soldierModelIndex);
    logLoadTiming("PROBE LoadAnimatedSoldierModel done (re-opens rep.lvl + cis.lvl)");
    ActivateAIUnitWalkAnimation(uniqueModels, placed, soldierModelIndex);
    g_bazookaBodyModels.clear();
    for (const auto& cb : g_classBodyModel)
    {
        auto wq = g_unitClassWeapon.find(cb.first);
        if (wq == g_unitClassWeapon.end() || wq->second < 0) continue;
        if ((size_t)wq->second >= g_weaponTable.size()) continue;
        if (g_weaponTable[(size_t)wq->second].animBank == "bazooka")
            g_bazookaBodyModels.insert(cb.second);
    }
    logf("MILESTONE 160: %u real body model(s) resolved as bazooka carriers (AI over-the-shoulder carry)\n",
         (unsigned)g_bazookaBodyModels.size());

    BuildAIPoseVariants(uniqueModels, placed, soldierModelIndex);
    logMallinfo("M480 after BuildAIPoseVariants");
    for (AIUnitState& au : g_aiUnits)
        if (au.placedIndex < placed.size()) au.baseModelIndex = placed[au.placedIndex].modelIndex;
    BuildPerUnitAnimModels(uniqueModels, placed);
    logMallinfo("M480 after BuildPerUnitAnimModels");
    BuildPlayerDroidekaBody(uniqueModels, placed);
    logMallinfo("M480 after BuildPlayerDroidekaBody");
    logLoadTiming("PROBE ActivateAIUnitWalkAnimation done");
    InitCommandPostStates(commandPosts);
    bool killLateOld = false;
    { char kb[512] = {}; if (FILE* kf = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t kn = fread(kb, 1, sizeof(kb) - 1, kf); kb[kn] = 0; fclose(kf); killLateOld = strstr(kb, "killlateold") != nullptr; } }
    if (!killLateOld)
        for (size_t i = 0; i < placed.size(); ++i)
        {
            if (placed[i].stationIndex >= 0 && IsKilledObjectName(placed[i].instName)) continue;
            if (placed[i].modelIndex != MODEL_LOAD_FAILED && IsKilledObjectName(placed[i].instName))
            {
                g_killedPlacedModel[i] = placed[i].modelIndex;
                placed[i].modelIndex = MODEL_LOAD_FAILED;
                g_rscWorld.SetObjectCollision((int32_t)i, false);
                KillPlacedVehicleObject(placed[i].instName);
                checkpointf("KILLLATE KillObject(\"%s\") applied to placed #%u (the script ran before the placed list was handed over)", placed[i].instName.c_str(), (unsigned)i);
            }
        }
    for (size_t i = 0; i < placed.size(); ++i)
        if (placed[i].instName.find("shield") != std::string::npos || placed[i].instName.find("echoback") != std::string::npos)
            checkpointf("FIELDLOG placed #%u \"%s\" at (%.1f, %.1f, %.1f) %s", (unsigned)i, placed[i].instName.c_str(),
                placed[i].position.m_X, placed[i].position.m_Y, placed[i].position.m_Z, placed[i].modelIndex == MODEL_LOAD_FAILED ? "REMOVED" : "placed");
    SaveMatchWorldSnapshot(placed);
    g_matchStateDump = BuildMatchStateDump(1, "load", placed);
    g_timersAtSnapshot = g_timers.size();
    logf("MILESTONE 269: real match-restart snapshot captured (%u placed instance(s), %u AI unit(s))\n",
        (unsigned)g_matchWorld.placed.size(), (unsigned)g_matchWorld.aiUnits.size());
    g_placedForScripts = &placed;
    g_uniqueModelsForSpawn = &uniqueModels;
    g_uniqueModelsForAnim = &uniqueModels;
    CtfResolveAssets();
    ResolveSpaceDestructibleProps(g_map.worldLvl, uniqueModels, placed);
    logLoadTiming("vehicles/units/turrets/command-posts loaded+placed (rep.lvl/cis.lvl/geo.lvl/ingame.lvl/tur.lvl)");

    {
        std::vector<std::string> keys = { "ifs.sideselect.chooseteam", "ifs.sideselect.autoassign",
            "common.sides.rep.name", "common.sides.cis.name", "game.spawndisplay.unitcount",
            "game.spawndisplay.commandpost", "game.spawndisplay.spawnpointtitle",
            "game.spawndisplay.needmorepoints",
            MapObjectiveKey(), "common.back", "common.accept", "common.select",
            "common.quit", "common.yes", "common.no", "ifs.pause.warn_quit", "ifs.pause.warn_quit_meta", "game.popup.objectiveTitle", "game.popup.hintTitle", "game.popup.pressToContinue",
            "game.tooltips.leaving_battlefield",
            "common.victoryin", "common.defeatin",
            "game.infomsg.killed", "game.infomsg.teamkill", "game.infomsg.suicide", "game.infomsg.died",
            "ifs.main.options", "ifs.Main.options", "ifs.GameOpt.title", "ifs.controls.controlmodes", "ifs.Controls.Soldier.title",
            "ifs.Controls.Vehicle.title", "ifs.Controls.Flyer.title", "ifs.Controls.Jedi.title", "ifs.Controls.Turret.title",
            "common.on", "common.off" };
        for (const char* sd : { "all", "rep", "cis", "imp", "neu" })
            for (int i = 1; i <= 64; ++i)
            {
                char k[96];
                snprintf(k, sizeof(k), "common.sides.%s.firstnames.%02d", sd, i); keys.push_back(k);
                snprintf(k, sizeof(k), "common.sides.%s.lastnames.%02d", sd, i); keys.push_back(k);
            }
        for (const TeamInfo& t : g_teams)
        {
            if (!t.name.empty()) keys.push_back("common.sides." + t.name + ".name");
            if (!t.name.empty()) for (const std::string& wn : { g_mapWorldName, g_mapTerrainName, g_map.code })
                { keys.push_back("level." + wn + "." + t.name); keys.push_back("level." + wn + ".locals"); }
            for (const char* sd : { "heroes", "villains", "all", "imp", "rep", "cis" }) keys.push_back(std::string("common.sides.") + sd + ".name");
            for (const std::string& c : t.unitClasses)
            {
                keys.push_back(LocKeyForClass(c, false));
                std::string p = c; for (int g = 0; g < 6; ++g) { auto it = g_classParentOf.find(p); if (it == g_classParentOf.end()) break; p = it->second; keys.push_back(LocKeyForClass(p, false)); }
            }
            if (!t.heroClass.empty()) keys.push_back(LocKeyForClass(t.heroClass, false));
        }
        for (const auto& bm : g_classBodyModel)
        {
            keys.push_back(LocKeyForClass(bm.first, false));
            std::string p = bm.first; for (int g = 0; g < 6; ++g) { auto it = g_classParentOf.find(p); if (it == g_classParentOf.end()) break; p = it->second; keys.push_back(LocKeyForClass(p, false)); }
        }
        for (const WeaponStats& ws : g_weaponTable) keys.push_back(LocKeyForClass(ws.name, true));
        for (const char* mk : { "gunslinger", "frenzy", "demolition", "technician", "marksman",
                                "regulator", "endurance", "guardian", "warhero" })
            keys.push_back(std::string("game.awards.medal.") + mk);
        for (const auto& vd : g_vehicleClassDefs) keys.push_back(LocKeyForClass(vd.first, false));
        for (const PlacedInstance& pp : placed) if (!pp.unitClass.empty()) keys.push_back(LocKeyForClass(pp.unitClass, false));
        for (const PlacedInstance& pp : placed) if (!pp.worldClass.empty()) keys.push_back(LocKeyForClass(pp.worldClass, false));
        for (const PowerupStationState& st : g_stations) keys.push_back(LocKeyForClass(st.cls, false));
        std::sort(keys.begin(), keys.end()); keys.erase(std::unique(keys.begin(), keys.end()), keys.end());
        LoadLocalizedStrings(keys);
        if (const char* cd = getenv("SWBF2_COLLDUMP"))
        {
            float cx = 0.0f, cz = 0.0f, rr = 0.0f;
            if (sscanf(cd, "%f,%f,%f", &cx, &cz, &rr) == 3)
            {
                logf("COLLDUMP at (%.1f,%.1f) r %.1f\n", cx, cz, rr);
                for (size_t pi2 = 0; pi2 < placed.size(); ++pi2)
                {
                    const PlacedInstance& pi = placed[pi2];
                    if (pi.modelIndex >= uniqueModels.size()) continue;
                    const ModelData& md = uniqueModels[pi.modelIndex];
                    for (const CollisionCircle& cc : md.collisionCircles)
                    {
                        const Vector3 rc = QuatRotateVector(pi.rotation, cc.localCenter);
                        const float wx = pi.position.m_X + rc.m_X, wz = pi.position.m_Z + rc.m_Z;
                        const float d = sqrtf((wx - cx) * (wx - cx) + (wz - cz) * (wz - cz));
                        if (d > rr + cc.radius) continue;
                        logf("  circle %-28s r %.2f at (%.1f,%.1f) y %.1f..%.1f d %.2f inst %u\n",
                             md.debugName.c_str(), cc.radius, wx, wz,
                             pi.position.m_Y + cc.localMinY, pi.position.m_Y + cc.localMaxY, d, (unsigned)pi2);
                    }
                    int nearSeg = 0; float best = 1e9f;
                    for (const CollisionSegment& cs : md.collisionSegments)
                    {
                        const Vector3 ra = QuatRotateVector(pi.rotation, cs.localA);
                        const Vector3 rc2 = QuatRotateVector(pi.rotation, cs.isTri ? cs.localC : cs.localB);
                        const float mx = pi.position.m_X + (ra.m_X + rc2.m_X) * 0.5f;
                        const float mz = pi.position.m_Z + (ra.m_Z + rc2.m_Z) * 0.5f;
                        const float d = sqrtf((mx - cx) * (mx - cx) + (mz - cz) * (mz - cz));
                        if (d < best) best = d;
                        if (d <= rr) ++nearSeg;
                    }
                    if (nearSeg > 0)
                        logf("  segments %-26s %d within r, nearest mid %.2f inst %u\n", md.debugName.c_str(), nearSeg, best, (unsigned)pi2);
                }
            }
        }
        if (const char* rs = getenv("SWBF2_RAYSPOT"))
        {
            const std::string all(rs);
            size_t from = 0;
            while (from <= all.size())
            {
                const size_t sep = all.find(';', from);
                const std::string one = all.substr(from, sep == std::string::npos ? std::string::npos : sep - from);
                float x = 0.0f, y = 0.0f, z = 0.0f;
                if (sscanf(one.c_str(), "%f,%f,%f", &x, &y, &z) == 3)
                {
                    static uint32_t s_raySpotHint = 0;
                    int atMuzzle = 0, terrCloser = 0, worldHit = 0, clean = 0;
                    float minTerr = 1.0e9f;
                    float spotTerrY = 0.0f; Vector3 spotN; uint32_t spotHint = 0;
                    const bool spotTerrOk = GetTerrainHeightAt(terrainData, x, z, spotTerrY, spotN, spotHint);
                    for (int k = 0; k < 72; ++k)
                    {
                        const float a = (float)k * 6.2831853f / 72.0f;
                        const Vector3 d(-sinf(a), 0.0f, -cosf(a));
                        const Vector3 o(x, y + 1.6f, z);
                        float hd = 0.0f; Vector3 hp; size_t hpi = SIZE_MAX;
                        const bool w = FireRayHitTest(o, d, 120.0f, uniqueModels, placed, hd, hp, SIZE_MAX, true, &hpi);
                        const float td = RayTerrainImpactDist(o, d, 120.0f, terrainData, s_raySpotHint);
                        if (w && getenv("SWBF2_RAYSPOTV") && hpi < placed.size())
                            logf("RAYSPOT ray %d d %.2f hit (%.2f,%.2f,%.2f) \"%s\" model %s\n", k, hd, hp.m_X, hp.m_Y, hp.m_Z,
                                 placed[hpi].instName.c_str(), placed[hpi].modelIndex < uniqueModels.size() ? uniqueModels[placed[hpi].modelIndex].debugName.c_str() : "?");
                        if (w && getenv("SWBF2_RAYSPOTV") && hpi < placed.size() && placed[hpi].modelIndex < uniqueModels.size() && placed[hpi].instName.find(getenv("SWBF2_RAYSPOTV")) != std::string::npos)
                        {
                            const PlacedInstance& sp = placed[hpi]; const ModelData& sm = uniqueModels[sp.modelIndex];
                            logf("RAYSPOT inst pos (%.2f,%.2f,%.2f) rot (%.3f,%.3f,%.3f,%.3f) solidTris %u\n", sp.position.m_X, sp.position.m_Y, sp.position.m_Z,
                                 sp.rotation.m_X, sp.rotation.m_Y, sp.rotation.m_Z, sp.rotation.m_W, (unsigned)sm.solidTris.size());
                            for (size_t ti = 0; ti < sm.solidTris.size() && ti < 24; ++ti)
                            {
                                const CollisionFloorTri& t = sm.solidTris[ti];
                                Vector3 q[3] = { t.localA, t.localB, t.localC };
                                for (Vector3& v : q) { const Vector3 r = QuatRotateVector(sp.rotation, v); v = Vector3(r.m_X + sp.position.m_X, r.m_Y + sp.position.m_Y, r.m_Z + sp.position.m_Z); }
                                logf("RAYSPOT tri %u (%.1f,%.1f,%.1f) (%.1f,%.1f,%.1f) (%.1f,%.1f,%.1f)\n", (unsigned)ti, q[0].m_X, q[0].m_Y, q[0].m_Z, q[1].m_X, q[1].m_Y, q[1].m_Z, q[2].m_X, q[2].m_Y, q[2].m_Z);
                            }
                        }
                        const bool th = td < 120.0f - 0.01f && td < (w ? hd : 120.0f) - 0.01f;
                        if (w) ++worldHit;
                        if (th) { ++terrCloser; if (td < minTerr) minTerr = td; if (td <= 2.0f) ++atMuzzle; }
                        if (!w && !th) ++clean;
                    }
                    logf("RAYSPOT (%.1f,%.1f,%.1f) eye %.1f terrY=%.2f(%d): 72 rays, terrAtMuzzle=%d terrCloser=%d worldHit=%d clean=%d minTerr=%.2f\n",
                         x, y, z, y + 1.6f, spotTerrY, spotTerrOk ? 1 : 0, atMuzzle, terrCloser, worldHit, clean, minTerr);
                }
                if (sep == std::string::npos) break;
                from = sep + 1;
            }
        }
        logf("LOC medals: endurance \"%s\" guardian \"%s\" warhero \"%s\"\n",
             LocString("game.awards.medal.endurance", "?endurance").c_str(),
             LocString("game.awards.medal.guardian", "?guardian").c_str(),
             LocString("game.awards.medal.warhero", "?warhero").c_str());
    }
    ReleaseUnusedSharedLevels();
    logMallinfo("M488 before vglInit, after releasing unused shared levels");
    logf("Starting vitaGL now.\n");
    logMemory("right before vglInit()");

    const GLboolean resolutionWasClamped = InitGraphicsOnce();
#ifndef SWBF2_HEADLESS
    checkpointf("VGLLOGO: %.1f s into the mission load the vitaGL splash thread is %s (is_splashscreen_active=%d)",
                (double)((sceKernelGetProcessTimeWide() - g_loadStartTime) / 1000000.0),
                is_splashscreen_active ? "STILL RUNNING - it covers the loading screen" : "not running",
                (int)is_splashscreen_active);
#endif
    checkpoint(resolutionWasClamped
        ? "checkpoint: vglInit() done (resolution was clamped to display max)"
        : "checkpoint: vglInit() done (resolution used as requested - normal)");
    logMemory("right after vglInit()");
    logMallinfo("right after vglInit()");
    logLoadTiming("vglInit() done");
    LoadRealFont("app0:ZeroesThree.ttf", 26, g_uiFont);
    UploadLvlTextures();
    if (!terrainData.detailName.empty())
    {
        terrainData.detailTexId = LvlTex(terrainData.detailName.c_str());
        if (terrainData.detailTexId != 0)
        {
            glBindTexture(GL_TEXTURE_2D, terrainData.detailTexId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
            glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_LOD_BIAS, -0.5f);
            glGenerateMipmap(GL_TEXTURE_2D);
            glBindTexture(GL_TEXTURE_2D, 0);
        }
        checkpointf("TERRDTLX %s: texture %u (%s), scale %.4f/m", g_map.code.c_str(), terrainData.detailTexId,
                    terrainData.detailTexId ? "READY" : "MISSING", terrainData.detailScale);
    }
    LoadUiChrome();
    if (!g_mapPixels.empty())
    {
        glGenTextures(1, &g_mapTex);
        glBindTexture(GL_TEXTURE_2D, g_mapTex);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_mapPixW, g_mapPixH, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_mapPixels.data());
        std::vector<uint8_t>().swap(g_mapPixels);
    }

    shark_install_log_cb(SharkLogCallback);
    logLoadTiming("M391 font + UI chrome");
    checkpoint("checkpoint: shark log callback installed");

    {
        const char* paths[] = {
            "app0:/sce_module/libshacccg.suprx",
            "ur0:/data/libshacccg.suprx",
            "ur0:data/external/libshacccg.suprx"
        };
        bool shark_ok = g_sharkReady;
        for (int i = 0; i < 3 && !shark_ok; ++i)
        {
            int result = shark_init(paths[i]);
            FILE* f = fopen(LOG_PATH, "a");
            if (f)
            {
                fprintf(f, "shark_init(\"%s\") = %d (0x%08x)\n", paths[i], result, (unsigned)result);
                fflush(f);
                fclose(f);
            }
            shark_ok = (result >= 0);
        }
    }

    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG_WIDE);
    {
        const int tr = sceTouchSetSamplingState(SCE_TOUCH_PORT_FRONT, SCE_TOUCH_SAMPLING_STATE_START);
        logf("MILESTONE 200: front touch sampling start -> 0x%08X\n", (unsigned)tr);
    }

    glEnable(GL_DEPTH_TEST);
    checkpoint("checkpoint: GL_DEPTH_TEST enabled");

    GLfloat maxAnisotropy = 1.0f;
    glGetFloatv(GL_MAX_TEXTURE_MAX_ANISOTROPY_EXT, &maxAnisotropy);
    if (maxAnisotropy > 4.0f) maxAnisotropy = 4.0f;
    g_mipTexAniso = maxAnisotropy; g_mipTextures.clear(); g_ps2TexFilter = false;
    checkpointf("checkpoint: MILESTONE 46 - anisotropic filtering: using %.1fx (driver max reported, clamped to 4x)", maxAnisotropy);

    glEnable(GL_LIGHTING);
    glEnable(GL_LIGHT0);
    glEnable(GL_COLOR_MATERIAL);
    glShadeModel(GL_SMOOTH);
    GLfloat sunDir[4] = { 0.4f, 0.85f, 0.35f, 0.0f };
    GLfloat sunDiffuse[4] = { 1.0f, 0.95f, 0.85f, 1.0f };
    GLfloat sunAmbient[4] = { 0.35f, 0.38f, 0.45f, 1.0f };
    {
        glLightfv(GL_LIGHT0, GL_POSITION, sunDir);
        glLightfv(GL_LIGHT0, GL_DIFFUSE, sunDiffuse);
        glLightfv(GL_LIGHT0, GL_AMBIENT, sunAmbient);
    }
    checkpoint("checkpoint: directional lighting enabled");

    const bool skyFogOn = SkyFogOn();
    {
        const float fsr = g_skyScene.farSceneN > 0 ? g_skyScene.farScene[g_skyScene.farSceneN - 1] : 0.0f;
        g_farScene = FarSceneRule();
        if (!g_skyScene.depthFade && g_skyScene.nearSceneN >= 3 && g_skyScene.nearScene[2] > g_skyScene.nearScene[1] && fsr > g_skyScene.nearScene[1])
        {
            g_farScene.on = true; g_farScene.b = g_skyScene.nearScene[1]; g_farScene.c = g_skyScene.nearScene[2]; g_farScene.far = fsr;
            g_farScene.fogOn = skyFogOn; g_farScene.fogNear = g_skyScene.fogNear; g_farScene.fogFar = g_skyScene.fogFar;
        }
        checkpointf("FARSCENE: %s (b %.0f c %.0f far %.0f, far fog %s)", g_farScene.on ? "the far image (sky + LOWD copies + sheet)" : "off",
                    g_farScene.b, g_farScene.c, g_farScene.far, g_farScene.fogOn ? "on" : "off");
    }
    const bool depthFadeFog = (g_skyScene.depthFade || g_farScene.on) && g_skyScene.nearSceneN >= 3 && g_skyScene.nearScene[2] > g_skyScene.nearScene[1];
    const bool depthFadeColour = (g_skyScene.fogColor[0] + g_skyScene.fogColor[1] + g_skyScene.fogColor[2]) > 0.0f;
    g_fogBand[0] = 0.0f; g_fogBand[1] = 0.0f;
    if (depthFadeFog) TERRAIN_FAR_SCENE_RANGE = fmaxf(g_skyScene.nearScene[2], 20.0f);
    else if (g_skyScene.farSceneN > 0 && g_skyScene.farScene[g_skyScene.farSceneN - 1] > 0.0f) TERRAIN_FAR_SCENE_RANGE = g_skyScene.farScene[g_skyScene.farSceneN - 1];
    const float FOG_START = depthFadeFog ? g_skyScene.nearScene[1] : skyFogOn ? g_skyScene.fogNear : 1.0e5f;
    const float FOG_END = depthFadeFog ? g_skyScene.nearScene[2] : skyFogOn ? g_skyScene.fogFar : 1.0e5f + 1.0f;
    const float OBJECT_DRAW_DIST = SkyObjectDrawDistance();
    GLfloat fogColor[3] = { 0.65f, 0.60f, 0.50f };
    if (g_skyScene.read) { fogColor[0] = g_skyScene.fogColor[0]; fogColor[1] = g_skyScene.fogColor[1]; fogColor[2] = g_skyScene.fogColor[2]; }
    glEnable(GL_FOG);
    glFogi(GL_FOG_MODE, GL_LINEAR);
    g_nearFfpFog[0] = (depthFadeFog && !depthFadeColour) ? 1.0e5f : g_fogBand[1] > 0.0f ? fmaxf(FOG_START, g_fogBand[0]) : FOG_START;
    g_nearFfpFog[1] = (depthFadeFog && !depthFadeColour) ? 1.0e5f + 1.0f : FOG_END;
    glFogf(GL_FOG_START, g_nearFfpFog[0]);
    glFogf(GL_FOG_END, g_nearFfpFog[1]);
    {
        GLfloat fogColor4[4] = { fogColor[0], fogColor[1], fogColor[2], 1.0f };
        glFogfv(GL_FOG_COLOR, fogColor4);
    }
    checkpointf("checkpoint: MILESTONE 46 - GL_FOG enabled, start=%.0f end=%.0f (real scene radius logged separately)", FOG_START, FOG_END);
    checkpointf("M541 fog rule: %s, %.0f..%.0f m%s", depthFadeFog ? (g_farScene.on ? "near scene fades into the far image" : "near scene fades into the sky (no far scene)") : skyFogOn ? "FogColor on the far scene" : "none",
                FOG_START, FOG_END, g_fogBand[1] > 0.0f ? " x the near/far band" : "");
    InitGpuSkinning(sunDir, sunAmbient, sunDiffuse, fogColor, FOG_START, FOG_END);
    InitWorldProgram();
    InitShadowProgram();
    InitShadowMap();
    InitWorldPostFx();
    logMallinfo("M480 after GPU programs");

    glCullFace(GL_BACK);
    logLoadTiming("M391 GPU skinning shaders");
    glFrontFace(GL_CCW);
    checkpoint("checkpoint: cull mode set (GL_BACK, GL_CCW front-face, unverified) - not yet enabled globally, per-segment only");

    {
        const float aspect = (float)SCREEN_W / (float)SCREEN_H;
        const float fovY = CurrentThirdPersonFovDeg() * 3.14159265f / 180.0f;
        const float top = tanf(fovY * 0.5f) * 0.1f;
        const float right = top * aspect;

        glMatrixMode(GL_PROJECTION);
        glLoadIdentity();
        glFrustum(-right, right, -top, top, 0.1, 4000.0);
    }
    checkpoint("checkpoint: projection matrix set");
    {
        const float v = CurrentThirdPersonFovDeg();
        const float h = 2.0f * atanf(tanf(v * 0.5f * 3.14159265f / 180.0f) * ((float)SCREEN_W / (float)SCREEN_H)) * 180.0f / 3.14159265f;
        checkpointf("FOV: PS2 soldier camera %.1f h x %.2f v (4:3) -> %.2f v on %dx%d (%.1f horizontal, Hor+)",
                    kPs2SoldierFovHDeg, HorizontalToVerticalFov4x3(kPs2SoldierFovHDeg), v, SCREEN_W, SCREEN_H, h);
    }

    float projectionMatrix[16];
    glGetFloatv(GL_PROJECTION_MATRIX, projectionMatrix);

    GLuint terrainProgram = LoadTerrainShader("terrain");
    GLint terrainMVPLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "modelViewProj") : -1;
    GLint terrainTexLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "layer0") : -1;
    GLint terrainLightDirLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "lightDir") : -1;
    GLint terrainLightDiffuseLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "lightDiffuse") : -1;
    GLint terrainLightAmbientLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "lightAmbient") : -1;
    GLint terrainCameraPosLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "cameraPos") : -1;
    GLint terrainFogStartLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "fogStart") : -1;
    GLint terrainFogEndLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "fogEnd") : -1;
    GLint terrainFogColorLoc = (terrainProgram != 0) ? glGetUniformLocation(terrainProgram, "fogColor") : -1;
    checkpoint(terrainProgram != 0
        ? "checkpoint: terrain round-1 (single-texture) shader loaded and linked successfully"
        : "checkpoint: terrain round-1 shader FAILED to load/compile/link - falling back to fixed-function for terrain");

    GLuint terrainBlendProgram = LoadTerrainShader("terrain_blend");
    logLoadTiming("M391 terrain shaders");
    checkpointf("M532 shader cache: hits=%u compiled+saved=%u bad files=%u, %.2f s in shader compiles/loads so far",
                g_shaderCacheHits, g_shaderCacheMisses, g_shaderCacheFails, (double)g_shaderCacheUs / 1e6);
    GLint terrainBlendMVPLoc = -1;
    GLint terrainBlendTexLoc[TerrainData::MAX_BLEND_LAYERS] = { -1, -1, -1, -1, -1 };
    GLint terrainBlendLightDirLoc = -1, terrainBlendLightDiffuseLoc = -1, terrainBlendLightAmbientLoc = -1;
    GLint terrainBlendCameraPosLoc = -1, terrainBlendFogStartLoc = -1, terrainBlendFogEndLoc = -1, terrainBlendFogColorLoc = -1;
    GLint terrainBlendDynPosLoc = -1, terrainBlendDynColLoc = -1;
    GLint terrainBlendShadowMatLoc = -1, terrainBlendShadowPLoc = -1, terrainBlendShadowTexLoc = -1;
    GLint terrainBlendStaticMatLoc = -1, terrainBlendStaticPLoc = -1, terrainBlendStaticTexLoc = -1;
    if (terrainBlendProgram != 0)
    {
        terrainBlendMVPLoc = glGetUniformLocation(terrainBlendProgram, "modelViewProj");
        g_terrainGateLoc = glGetUniformLocation(terrainBlendProgram, "Ugate");
        g_terrainDgLoc = glGetUniformLocation(terrainBlendProgram, "Udg");
        const char* samplerNames[TerrainData::MAX_BLEND_LAYERS] = { "layer0", "layer1", "layer2", "layer3", "layer4" };
        for (int i = 0; i < TerrainData::MAX_BLEND_LAYERS; ++i)
        {
            terrainBlendTexLoc[i] = glGetUniformLocation(terrainBlendProgram, samplerNames[i]);
        }
        terrainBlendLightDirLoc = glGetUniformLocation(terrainBlendProgram, "lightDir");
        terrainBlendLightDiffuseLoc = glGetUniformLocation(terrainBlendProgram, "lightDiffuse");
        terrainBlendLightAmbientLoc = glGetUniformLocation(terrainBlendProgram, "lightAmbient");
        terrainBlendCameraPosLoc = glGetUniformLocation(terrainBlendProgram, "cameraPos");
        terrainBlendDynPosLoc = glGetUniformLocation(terrainBlendProgram, "dynPos");
        terrainBlendDynColLoc = glGetUniformLocation(terrainBlendProgram, "dynCol");
        terrainBlendShadowMatLoc = glGetUniformLocation(terrainBlendProgram, "shadowMat");
        terrainBlendShadowPLoc = glGetUniformLocation(terrainBlendProgram, "shadowP");
        terrainBlendShadowTexLoc = glGetUniformLocation(terrainBlendProgram, "shadowMap");
        terrainBlendStaticMatLoc = glGetUniformLocation(terrainBlendProgram, "staticMat");
        terrainBlendStaticPLoc = glGetUniformLocation(terrainBlendProgram, "staticP");
        terrainBlendStaticTexLoc = glGetUniformLocation(terrainBlendProgram, "staticShadow");
        terrainBlendFogStartLoc = glGetUniformLocation(terrainBlendProgram, "fogStart");
        terrainBlendFogEndLoc = glGetUniformLocation(terrainBlendProgram, "fogEnd");
        terrainBlendFogColorLoc = glGetUniformLocation(terrainBlendProgram, "fogColor");
        g_terrainUterrLoc = glGetUniformLocation(terrainBlendProgram, "Uterr");
        g_terrainUVLoc = glGetUniformLocation(terrainBlendProgram, "Uuv");
        g_terrainDetailPLoc = glGetUniformLocation(terrainBlendProgram, "UdetailP");
        g_terrainUvMLoc = glGetUniformLocation(terrainBlendProgram, "UuvM");
        g_terrainLayLoc = glGetUniformLocation(terrainBlendProgram, "Ulay");
        g_terrainLay4Loc = glGetUniformLocation(terrainBlendProgram, "Ulay4");
        g_terrainClipLoc = glGetUniformLocation(terrainBlendProgram, "clipPlane");
        g_terrainSkyFarLoc = glGetUniformLocation(terrainBlendProgram, "UskyFar");
        g_terrainSkyTexLoc = glGetUniformLocation(terrainBlendProgram, "UskyTex");
        g_terrainCanopyPLoc = glGetUniformLocation(terrainBlendProgram, "UcanopyP");
        g_terrainCanopyALoc = glGetUniformLocation(terrainBlendProgram, "UcanopyA");
        g_terrainCanopyLLoc = glGetUniformLocation(terrainBlendProgram, "UcanopyL");
        g_terrainCanopyTexLoc = glGetUniformLocation(terrainBlendProgram, "canopyTex");
        g_terrainCamFwdLoc = glGetUniformLocation(terrainBlendProgram, "camFwd");
        g_terrainFogBandLoc = glGetUniformLocation(terrainBlendProgram, "fogBand");
        static const char* const kBaseDefs[4] = {
            "#define TERR_BASE 1\n#define TERR_SINGLE 1\n", "#define TERR_BASE 1\n",
            "#define TERR_BASE 1\n#define TERR_SINGLE 1\n#define TERR_STATIC 1\n", "#define TERR_BASE 1\n#define TERR_STATIC 1\n" };
        g_terrAddOk = true;
        for (int v = 0; v < 8; ++v)
        {
            TerrainBaseProg& b = g_terrainBase[v];
            b = TerrainBaseProg();
            std::string defs = kBaseDefs[v & 3];
            if (v & 4) defs += "#define TERR_SHADOW 1\n";
            b.prog = LoadTerrainShader("terrain_blend", defs.c_str());
            if (b.prog == 0) continue;
            b.mvp = glGetUniformLocation(b.prog, "modelViewProj");
            for (int i = 0; i < TerrainData::MAX_BLEND_LAYERS; ++i) b.tex[i] = glGetUniformLocation(b.prog, samplerNames[i]);
            b.lightDir = glGetUniformLocation(b.prog, "lightDir");
            b.lightDiffuse = glGetUniformLocation(b.prog, "lightDiffuse");
            b.lightAmbient = glGetUniformLocation(b.prog, "lightAmbient");
            b.camPos = glGetUniformLocation(b.prog, "cameraPos");
            b.fogStart = glGetUniformLocation(b.prog, "fogStart");
            b.fogEnd = glGetUniformLocation(b.prog, "fogEnd");
            b.fogColor = glGetUniformLocation(b.prog, "fogColor");
            b.uterr = glGetUniformLocation(b.prog, "Uterr");
            b.uv = glGetUniformLocation(b.prog, "Uuv");
            b.detailP = glGetUniformLocation(b.prog, "UdetailP");
            b.dg = glGetUniformLocation(b.prog, "Udg");
            b.uvM = glGetUniformLocation(b.prog, "UuvM");
            b.lay = glGetUniformLocation(b.prog, "Ulay");
            b.lay4 = glGetUniformLocation(b.prog, "Ulay4");
            b.clip = glGetUniformLocation(b.prog, "clipPlane");
            b.staticMat = glGetUniformLocation(b.prog, "staticMat");
            b.staticTex = glGetUniformLocation(b.prog, "staticShadow");
            b.shadowP = glGetUniformLocation(b.prog, "shadowP");
            b.skyFar = glGetUniformLocation(b.prog, "UskyFar");
            b.skyTex = glGetUniformLocation(b.prog, "UskyTex");
            b.canopyP = glGetUniformLocation(b.prog, "UcanopyP");
            b.canopyA = glGetUniformLocation(b.prog, "UcanopyA");
            b.canopyL = glGetUniformLocation(b.prog, "UcanopyL");
            b.canopyTex = glGetUniformLocation(b.prog, "canopyTex");
            b.camFwd = glGetUniformLocation(b.prog, "camFwd");
            b.fogBand = glGetUniformLocation(b.prog, "fogBand");
            b.shadowMat = glGetUniformLocation(b.prog, "shadowMat");
        }
        for (int v = 0; v < 8; ++v) if (g_terrainBase[v].prog == 0) g_terrAddOk = false;
        {
            TerrainLightProg& lp = g_terrLightProg;
            lp.prog = LoadTerrainShader("terrain_blend", "#define TERR_BASE 1\n#define TERR_ADD 1\n");
            if (lp.prog == 0) g_terrAddOk = false;
            else
            {
                lp.mvp = glGetUniformLocation(lp.prog, "modelViewProj");
                lp.clip = glGetUniformLocation(lp.prog, "clipPlane");
                lp.light = glGetUniformLocation(lp.prog, "UtLight");
                lp.col = glGetUniformLocation(lp.prog, "UtLightC");
            }
        }
        checkpointf("M541 terrain base programs: %u %u %u %u | KAS shadow/add variants %s", g_terrainBase[0].prog, g_terrainBase[1].prog, g_terrainBase[2].prog, g_terrainBase[3].prog,
                    g_terrAddOk ? "all built (the full program is not drawn)" : "INCOMPLETE - the full program draws the lit patches");
        checkpointf("TERRUV uniforms: full %d, base %d/%d/%d/%d (a -1 here means that program falls back to the mesh UV)",
                    g_terrainUVLoc, g_terrainBase[0].uv, g_terrainBase[1].uv, g_terrainBase[2].uv, g_terrainBase[3].uv);
    }
    checkpoint(terrainBlendProgram != 0
        ? "checkpoint: terrain round-2 (multi-layer blend) shader loaded and linked successfully"
        : "checkpoint: terrain round-2 blend shader FAILED to load/compile/link - will use round-1 single-texture shader instead");

    uint32_t textureCount = 0;
    std::unordered_map<std::string, GLuint> texByName;
    uint32_t texShared = 0, texShrunk = 0; uint64_t texSharedBytes = 0;
    auto texKey = [](const SegmentData& sd) -> std::string {
        if (sd.texName.empty()) return std::string();
        char b[48]; snprintf(b, sizeof(b), "|%ux%u|%x", (unsigned)sd.tw, (unsigned)sd.th, sd.dxtLevels ? (unsigned)sd.dxtFormat : 0u);
        return sd.texName + b;
    };
    auto gpuFree = []() -> uint64_t {
        return (uint64_t)vglMemFree(VGL_MEM_VRAM) + vglMemFree(VGL_MEM_RAM) + vglMemFree(VGL_MEM_PHYCONT);
    };
    static const uint64_t kGpuReserve = 12ull * 1024 * 1024;
    logVglMemory("M489 before model textures");
    for (size_t mi = 0; mi < uniqueModels.size(); ++mi)
    {
        if (mi % 200 == 0 && mi > 0) { char lb[48]; snprintf(lb, sizeof(lb), "M489 after %u models", (unsigned)mi); logVglMemory(lb); }
        const size_t shareBase = uniqueModels[mi].textureShareBase;
        if (shareBase != (size_t)-1 && shareBase < mi)
        {
            const ModelData& baseMd = uniqueModels[shareBase];
            for (size_t si = 0; si < uniqueModels[mi].segments.size() && si < baseMd.segments.size(); ++si)
                uniqueModels[mi].segments[si].texId = baseMd.segments[si].texId;
            continue;
        }
        for (size_t si = 0; si < uniqueModels[mi].segments.size(); ++si)
        {
            SegmentData& sd = uniqueModels[mi].segments[si];
            const std::string key = texKey(sd);
            if (g_texShareByName && !key.empty() && (sd.dxtLevels || sd.pixels != nullptr))
            {
                auto it = texByName.find(key);
                if (it != texByName.end())
                {
                    sd.texId = it->second; ++texShared;
                    if (sd.dxtLevels) for (const auto& d : *sd.dxtLevels) texSharedBytes += d.size();
                    else texSharedBytes += RgbaTextureBytes((uint32_t)sd.tw, (uint32_t)sd.th);
                    continue;
                }
            }
            if (sd.dxtLevels && !sd.dxtLevels->empty())
            {
                glGenTextures(1, &sd.texId);
                glBindTexture(GL_TEXTURE_2D, sd.texId);
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
                if (maxAnisotropy > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy);
                size_t nLv = 0; uint64_t chain = 0;
                { uint32_t w = sd.tw, h = sd.th;
                  for (size_t L = 0; L < sd.dxtLevels->size(); ++L) { if (L > 0 && (w < 8 || h < 8)) break; ++nLv; chain += (*sd.dxtLevels)[L].size(); w /= 2; h /= 2; } }
                size_t first = 0;
                while (first + 1 < nLv && gpuFree() < chain * 2 + kGpuReserve) { chain -= (*sd.dxtLevels)[first].size(); ++first; }
                if (first > 0) { ++texShrunk; static int s_s = 0; if (s_s++ < 4) checkpointf("M489 GPU memory low: %s starts %u level(s) down", uniqueModels[mi].debugName.c_str(), (unsigned)first); }
                const uint32_t bw = sd.tw >> first, bh = sd.th >> first;
                std::vector<size_t> order; order.push_back(0);
                if (g_dxtUploadMode == 1) for (size_t L = 1; L < nLv - first; ++L) order.push_back(L);
                else if (g_dxtUploadMode == 0)
                {
                    if (nLv - first > 1) order.push_back(nLv - first - 1);
                    for (size_t L = 1; L + 1 < nLv - first; ++L) order.push_back(L);
                }
                int levels = 0;
                for (size_t L : order)
                {
                    const std::vector<uint8_t>& d = (*sd.dxtLevels)[first + L];
                    const uint32_t w = std::max(1u, bw >> L), h = std::max(1u, bh >> L);
                    glCompressedTexImage2D(GL_TEXTURE_2D, (GLint)L, sd.dxtFormat, (GLsizei)w, (GLsizei)h, 0, (GLsizei)d.size(), d.data());
                    if (glGetError() != GL_NO_ERROR) { static int s_e = 0; if (s_e++ < 4) checkpointf("M488 DXT %s level %u (%ux%u) rejected", uniqueModels[mi].debugName.c_str(), (unsigned)L, w, h); if (L == 0) break; continue; }
                    g_gpuTexBytes += d.size(); g_modelGpuCost[uniqueModels[mi].debugName].texBytes += d.size();
                    ++levels;
#ifndef SWBF2_HEADLESS
                    if (L == 0 && order.size() > 1) sceGxmTransferFinish();
#endif
                }
                glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, levels > 1 ? GL_LINEAR_MIPMAP_LINEAR : GL_LINEAR);
                if (levels > 1) RecordMipTexture();
                if (!key.empty()) texByName[key] = sd.texId;
                { static int s_l = 0; if (s_l++ < 3) checkpointf("M488 DXT %s %ux%u fmt 0x%x: %d level(s)", uniqueModels[mi].debugName.c_str(), sd.tw, sd.th, sd.dxtFormat, levels); }
                textureCount++;
                continue;
            }
            if (sd.pixels == nullptr) continue;
            glGenTextures(1, &sd.texId);
            glBindTexture(GL_TEXTURE_2D, sd.texId);
            const bool tinyRgba = sd.tw < 64 || sd.th < 64;
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, tinyRgba ? GL_LINEAR : GL_LINEAR_MIPMAP_LINEAR);
            if (!tinyRgba) RecordMipTexture();
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            if (maxAnisotropy > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy);
            { static int s_t = 0; if (tinyRgba && s_t++ < 6) checkpointf("M491 small RGBA %s %ux%u (\"%s\")", uniqueModels[mi].debugName.c_str(), (unsigned)sd.tw, (unsigned)sd.th, sd.texName.c_str()); }
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sd.tw, sd.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, sd.pixels);
            if (!tinyRgba) glGenerateMipmap(GL_TEXTURE_2D);
            {
                const uint64_t b = RgbaTextureBytes((uint32_t)sd.tw, (uint32_t)sd.th);
                g_gpuTexBytes += b;
                g_modelGpuCost[uniqueModels[mi].debugName].texBytes += b;
            }
            if (!key.empty()) texByName[key] = sd.texId;
            textureCount++;
        }
        CreateSegmentVBOs(uniqueModels[mi]);
    }
    checkpoint("checkpoint: per-segment textures created for all unique models");
    if (getenv("SWBF2_LOWDTEX"))
        for (const ModelData& md : uniqueModels)
            if (md.debugName.find("LOWD") != std::string::npos)
                for (const SegmentData& sd : md.segments)
                    logf("LOWDTEX %s seg \"%s\" %ux%u tex %u dxt 0x%x verts %u\n", md.debugName.c_str(), sd.texName.c_str(), sd.tw, sd.th, sd.texId, sd.dxtFormat, sd.vCount);
    checkpointf("M488 model textures: %u DXT segment(s), %u RGBA", g_dxtSegments, g_rgbaSegments);
    checkpointf("M489 textures: %u uploaded, %u shared by name (%u KB not duplicated), %u shrunk for GPU memory, %u KB on GPU",
        textureCount, texShared, (unsigned)(texSharedBytes / 1024), texShrunk, (unsigned)(g_gpuTexBytes / 1024));
    logVglMemory("M489 after model textures");
    g_modelTexturesUploaded = true;
    if (terrainData.vCount > 0 && terrainData.verts != nullptr)
    {
        Vector3 bmin(1e30f, 1e30f, 1e30f), bmax(-1e30f, -1e30f, -1e30f);
        for (uint32_t i = 0; i < terrainData.vCount; ++i)
        {
            const Vector3& v = terrainData.verts[i];
            bmin = Vector3(fminf(bmin.m_X, v.m_X), fminf(bmin.m_Y, v.m_Y), fminf(bmin.m_Z, v.m_Z));
            bmax = Vector3(fmaxf(bmax.m_X, v.m_X), fmaxf(bmax.m_Y, v.m_Y), fmaxf(bmax.m_Z, v.m_Z));
        }
        bmax.m_Y += 60.0f;
        BuildStaticShadowMap(placed, uniqueModels, bmin, bmax);
        PrepareGodrays(placed, uniqueModels, terrainData);
        PlaceFoliage(terrainData, uniqueModels);
    }
    {
        std::unordered_set<const uint8_t*> freed;
        size_t bytes = 0;
        for (ModelData& md : uniqueModels)
            for (SegmentData& sd : md.segments)
            {
                if (sd.pixels != nullptr && freed.insert(sd.pixels).second) { bytes += (size_t)sd.tw * sd.th * 4; delete[] sd.pixels; }
                sd.pixels = nullptr;
                sd.dxtLevels.reset();
            }
        logMallinfo("M480 after freeing uploaded scene texture copies");
        checkpointf("M480 freed %u scene texture copies (%u KB) after upload", (unsigned)freed.size(), (unsigned)(bytes / 1024));
    }
    logLoadTiming("M391 scene textures");
    logMemory("after creating all scene textures");
    logVglMemory("after creating all scene textures");
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "checkpoint: %u texture(s) created across %u unique model(s), %u placed instance(s)",
            (unsigned)textureCount, (unsigned)uniqueModels.size(), (unsigned)placed.size());
        checkpoint(msg);
    }
    checkpoint("checkpoint: MILESTONE 35 - per-segment VBOs created for all unique models");
    logLoadTiming("M391 scene VBOs");
    logMemory("after creating all scene VBOs");
    logVglMemory("after creating all scene VBOs");

    {
        checkpointf("M218 mip drop: %u texture(s) at half resolution, %u had no mip 1 (left at full)",
                    g_texMipDropApplied, g_texMipDropSkipped);
        checkpointf("M217 GPU TOTAL: textures %u KB + buffers %u KB = %u KB across %u model(s)",
                    (unsigned)(g_gpuTexBytes / 1024), (unsigned)(g_gpuVboBytes / 1024),
                    (unsigned)((g_gpuTexBytes + g_gpuVboBytes) / 1024),
                    (unsigned)uniqueModels.size());
        checkpointf("M217 vitaGL heaps: VRAM %u KB + RAM %u KB + PHYCONT %u KB = %u KB total",
                    (unsigned)(vglMemTotal(VGL_MEM_VRAM) / 1024),
                    (unsigned)(vglMemTotal(VGL_MEM_RAM) / 1024),
                    (unsigned)(vglMemTotal(VGL_MEM_PHYCONT) / 1024),
                    (unsigned)((vglMemTotal(VGL_MEM_VRAM) + vglMemTotal(VGL_MEM_RAM)
                                + vglMemTotal(VGL_MEM_PHYCONT)) / 1024));
        std::vector<std::pair<uint64_t, std::string>> ranked;
        for (const auto& kv : g_modelGpuCost)
            ranked.push_back({ kv.second.texBytes + kv.second.vboBytes, kv.first });
        std::sort(ranked.begin(), ranked.end(),
                  [](const std::pair<uint64_t, std::string>& a,
                     const std::pair<uint64_t, std::string>& b) { return a.first > b.first; });
        for (size_t i = 0; i < ranked.size() && i < 10; ++i)
            checkpointf("M217 biggest[%u]: %-34s %u KB", (unsigned)i,
                        ranked[i].second.c_str(), (unsigned)(ranked[i].first / 1024));
        const char* kWeaponModels[] = {
            "rep_weap_inf_rifle", "rep_weap_inf_sniperrifle", "rep_weap_inf_launcher",
            "rep_weap_inf_chaingun", "cis_weap_inf_rifle", "cis_weap_inf_sniperrifle",
            "cis_weap_inf_launcher", "com_weap_inf_torpedo", "com_weap_missile",
            "com_weap_inf_grenadethermal_ord"
        };
        uint64_t weapTotal = 0; unsigned weapCount = 0;
        for (const char* wn : kWeaponModels)
        {
            auto it2 = g_modelGpuCost.find(wn);
            if (it2 == g_modelGpuCost.end()) continue;
            const uint64_t b = it2->second.texBytes + it2->second.vboBytes;
            weapTotal += b; ++weapCount;
            checkpointf("M217 weapon: %-34s tex %u KB + vbo %u KB = %u KB",
                        wn, (unsigned)(it2->second.texBytes / 1024),
                        (unsigned)(it2->second.vboBytes / 1024), (unsigned)(b / 1024));
        }
        if (weapCount)
            checkpointf("M217 weapon AVERAGE: %u KB over %u resident weapon model(s)"
                        " -> 5 more would cost about %u KB",
                        (unsigned)((weapTotal / weapCount) / 1024), weapCount,
                        (unsigned)(((weapTotal / weapCount) * 5) / 1024));
    }

    if (terrainData.valid && terrainData.pixels != nullptr)
    {
        glGenTextures(1, &terrainData.texId);
        glBindTexture(GL_TEXTURE_2D, terrainData.texId);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
        RecordMipTexture();
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        if (maxAnisotropy > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, terrainData.tw, terrainData.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, terrainData.pixels);
        glGenerateMipmap(GL_TEXTURE_2D);
    }
    checkpoint("checkpoint: terrain round-1 texture created");
    logLoadTiming("M391 terrain texture");
    logMemory("after creating terrain round-1 texture");

    if (g_hudBarPixels != nullptr)
    {
        glGenTextures(1, &g_hudBarTexId);
        glBindTexture(GL_TEXTURE_2D, g_hudBarTexId);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
        glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, g_hudBarW, g_hudBarH, 0, GL_RGBA, GL_UNSIGNED_BYTE, g_hudBarPixels);
        checkpointf("checkpoint: MILESTONE 61 - real HUD bar texture created (%ux%u)", (unsigned)g_hudBarW, (unsigned)g_hudBarH);
    }

    g_laserTexRed = LvlTex("com_sfx_laser_red");
    g_laserTexBlue = LvlTex("com_sfx_laser_blue");

    int terrainBlendTexturesReady = 0;
    if (terrainData.valid)
    {
        for (int i = 0; i < terrainData.numBlendLayers; ++i)
        {
            if (terrainData.layerPixels[i] == nullptr) continue;
            glGenTextures(1, &terrainData.layerTexId[i]);
            glBindTexture(GL_TEXTURE_2D, terrainData.layerTexId[i]);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            RecordMipTexture();
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            if (maxAnisotropy > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, terrainData.layerTw[i], terrainData.layerTh[i], 0, GL_RGBA, GL_UNSIGNED_BYTE, terrainData.layerPixels[i]);
            glGenerateMipmap(GL_TEXTURE_2D);
            terrainBlendTexturesReady++;
        }
    }
    {
        char msg[128];
        snprintf(msg, sizeof(msg), "checkpoint: terrain round-2 blend textures created: %d of %d unique layer(s)",
            terrainBlendTexturesReady, terrainData.numBlendLayers);
        checkpoint(msg);
    }
    logMemory("after creating terrain round-2 blend textures");

    if (terrainData.valid)
    {
        glGenBuffers(1, &terrainData.vertVbo);
        glBindBuffer(GL_ARRAY_BUFFER, terrainData.vertVbo);
        glBufferData(GL_ARRAY_BUFFER, terrainData.vCount * sizeof(Vector3), terrainData.verts, GL_STATIC_DRAW);

        if (terrainData.uvs != nullptr)
        {
            glGenBuffers(1, &terrainData.uvVbo);
            glBindBuffer(GL_ARRAY_BUFFER, terrainData.uvVbo);
            glBufferData(GL_ARRAY_BUFFER, terrainData.uvCount * sizeof(Vector2), terrainData.uvs, GL_STATIC_DRAW);
        }

        if (terrainData.normals != nullptr && terrainData.nCount == terrainData.vCount)
        {
            glGenBuffers(1, &terrainData.normalVbo);
            glBindBuffer(GL_ARRAY_BUFFER, terrainData.normalVbo);
            glBufferData(GL_ARRAY_BUFFER, terrainData.nCount * sizeof(Vector3), terrainData.normals, GL_STATIC_DRAW);
        }

        if (!terrainData.bakedColors.empty())
        {
            glGenBuffers(1, &terrainData.colorVbo);
            glBindBuffer(GL_ARRAY_BUFFER, terrainData.colorVbo);
            glBufferData(GL_ARRAY_BUFFER, terrainData.bakedColors.size(), terrainData.bakedColors.data(), GL_STATIC_DRAW);
        }
        if (!terrainData.blendWeights.empty())
        {
            glGenBuffers(1, &terrainData.blendVbo);
            glBindBuffer(GL_ARRAY_BUFFER, terrainData.blendVbo);
            glBufferData(GL_ARRAY_BUFFER, terrainData.blendWeights.size() * sizeof(float), terrainData.blendWeights.data(), GL_STATIC_DRAW);
        }

        glBindBuffer(GL_ARRAY_BUFFER, 0);

        glGenBuffers(1, &terrainData.indexVbo);
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, terrainData.indexVbo);
        {
            std::vector<uint32_t> patchOrdered;
            g_terrainPatchMeters = (terrainData.indices != nullptr && terrainData.verts != nullptr)
                ? TERRAIN_PS2_PATCH_CELLS * TerrainCellMeters(terrainData) : TERRAIN_PATCH_METERS;
            BuildTerrainPatches(terrainData, patchOrdered);
            SplitTerrainPatchesByLayer(terrainData, patchOrdered);
            glBufferData(GL_ELEMENT_ARRAY_BUFFER, patchOrdered.size() * sizeof(uint32_t), patchOrdered.data(), GL_STATIC_DRAW);
        }
        glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, 0);

        checkpoint("checkpoint: MILESTONE 34 - terrain VBOs created (vert/uv/normal/blend/index)");
        logMemory("after creating terrain VBOs");
    logVglMemory("after creating terrain VBOs");
    }

    const bool useTerrainBlend = (terrainBlendProgram != 0)
        && (terrainData.numBlendLayers > 0)
        && (terrainBlendTexturesReady == terrainData.numBlendLayers)
        && !terrainData.blendWeights.empty();
    checkpoint(useTerrainBlend
        ? "checkpoint: using round-2 multi-layer blend terrain rendering"
        : "checkpoint: round-2 blend NOT usable - falling back to round-1 single-texture terrain");

    bool fogColorSampled = g_skyScene.read;
    logLoadTiming("M532 terrain extras");
    for (size_t mi = 0; mi < skyModels.size(); ++mi)
    {
        for (size_t si = 0; si < skyModels[mi].segments.size(); ++si)
        {
            SegmentData& sd = skyModels[mi].segments[si];
            if (sd.pixels == nullptr) continue;
            if (!fogColorSampled)
            {
                uint64_t sumR = 0, sumG = 0, sumB = 0;
                size_t texelCount = (size_t)sd.tw * (size_t)sd.th;
                for (size_t px = 0; px < texelCount; ++px)
                {
                    sumR += sd.pixels[px * 4 + 0];
                    sumG += sd.pixels[px * 4 + 1];
                    sumB += sd.pixels[px * 4 + 2];
                }
                if (texelCount > 0)
                {
                    fogColor[0] = (float)sumR / (float)texelCount / 255.0f;
                    fogColor[1] = (float)sumG / (float)texelCount / 255.0f;
                    fogColor[2] = (float)sumB / (float)texelCount / 255.0f;
                    GLfloat fogColor4[4] = { fogColor[0], fogColor[1], fogColor[2], 1.0f };
                    glFogfv(GL_FOG_COLOR, fogColor4);
                    checkpointf("checkpoint: MILESTONE 46 - real fog color sampled from sky texture: (%.2f, %.2f, %.2f)", fogColor[0], fogColor[1], fogColor[2]);
                    fogColorSampled = true;
                }
            }

            glGenTextures(1, &sd.texId);
            glBindTexture(GL_TEXTURE_2D, sd.texId);
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
            RecordMipTexture();
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
            if (maxAnisotropy > 1.0f) glTexParameterf(GL_TEXTURE_2D, GL_TEXTURE_MAX_ANISOTROPY_EXT, maxAnisotropy);
            GLint wrapS = GL_MIRRORED_REPEAT;
            if (sd.tw > 2 && sd.th > 0)
            {
                double edge = 0.0, inner = 0.0;
                for (uint32_t y = 0; y < sd.th; ++y)
                    for (int k = 0; k < 3; ++k)
                    {
                        const uint8_t* row = sd.pixels + (size_t)y * sd.tw * 4;
                        edge += abs((int)row[k] - (int)row[(sd.tw - 1) * 4 + k]);
                        inner += abs((int)row[k] - (int)row[4 + k]);
                    }
                if (SkyTextureTiles(edge / sd.th, inner / sd.th)) wrapS = GL_REPEAT;
                logf("M468 sky texture %s %ux%u: edge %.1f inner %.1f -> %s\n", sd.texName.c_str(), sd.tw, sd.th,
                     edge / sd.th, inner / sd.th, wrapS == GL_REPEAT ? "REPEAT" : "MIRRORED_REPEAT");
            }
            const bool horizonTex = sd.texName.find("horizin") != std::string::npos || sd.texName.find("horizon") != std::string::npos;
            if ((!g_skyClearSet || horizonTex) && sd.tw > 0 && sd.th > 0 && sd.pixels != nullptr)
            {
                const size_t row = (size_t)(sd.th - 1) * sd.tw;
                double r = 0.0, gg = 0.0, b = 0.0;
                for (uint32_t x = 0; x < sd.tw; ++x)
                {
                    const uint8_t* q = &sd.pixels[(row + x) * 4];
                    r += q[0]; gg += q[1]; b += q[2];
                }
                g_skyClearCol[0] = (float)(r / sd.tw / 255.0); g_skyClearCol[1] = (float)(gg / sd.tw / 255.0);
                g_skyClearCol[2] = (float)(b / sd.tw / 255.0); g_skyClearSet = true;
                checkpointf("FOG SEAM: sky \"%s\" bottom row %.2f %.2f %.2f fills the background under the dome",
                            sd.texName.c_str(), g_skyClearCol[0], g_skyClearCol[1], g_skyClearCol[2]);
            }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, wrapS);
            GLint wrapT = GL_CLAMP_TO_EDGE;
            static int s_cloudOld = -1;
            if (s_cloudOld < 0) { s_cloudOld = 0; char b[512] = {}; if (FILE* f = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t n = fread(b, 1, sizeof(b) - 1, f); b[n] = 0; fclose(f); if (strstr(b, "cloudold")) s_cloudOld = 1; } }
            if (sd.uvs != nullptr && s_cloudOld == 0)
            {
                float vmin = 1e9f, vmax = -1e9f;
                for (uint32_t vv = 0; vv < sd.vCount; ++vv) { vmin = fminf(vmin, sd.uvs[vv].m_Y); vmax = fmaxf(vmax, sd.uvs[vv].m_Y); }
                if (vmin < -0.01f || vmax > 1.01f)
                {
                    wrapT = GL_REPEAT;
                    logf("SPACECLOUD sky texture %s: v %.2f..%.2f leaves [0,1] -> T REPEAT\n", sd.texName.c_str(), vmin, vmax);
                }
            }
            glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, wrapT);
            glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, sd.tw, sd.th, 0, GL_RGBA, GL_UNSIGNED_BYTE, sd.pixels);
            glGenerateMipmap(GL_TEXTURE_2D);
        }
        CreateSegmentVBOs(skyModels[mi]);
    }
    checkpoint("checkpoint: sky dome textures created");
    logMemory("after creating sky dome textures");
    checkpoint("checkpoint: MILESTONE 35 - per-segment VBOs created for sky models");
    logMemory("after creating sky VBOs");
    logVglMemory("after creating sky VBOs");
    SetPs2TextureFilter(true);
    ApplyTerrainTextureFilter(terrainData, g_terrainPCFilter);
    g_terrainPs2Light = g_ps2Lighting;
    checkpointf("M541 PS2 settings: texture filter bilinear nearest-mip, no anisotropy (%u textures); terrain %s; terrain rule %s",
                (unsigned)g_mipTextures.size(), g_terrainPCFilter ? "trilinear + LOD -0.75" : "PS2 nearest-mip",
                g_terrainPs2Light ? "ON" : "off (Debug Options > Ground Lighting)");

    Vector3 camPos(center.m_X, center.m_Y + radius * 0.15f, center.m_Z + radius);
    float camYaw = 0.0f;
    float camPitch = 0.0f;
    const float MOVE_SPEED = radius * 0.01f + 0.3f;
    const float TURN_SPEED = 0.035f;
    const float PITCH_LIMIT = 1.55f;

    float camSecCenterY = kSoldierCam[CAMSEC_STAND].trackCenterY;
    float camSecLateral = kSoldierCam[CAMSEC_STAND].offLateral;
    float camSecHeight  = kSoldierCam[CAMSEC_STAND].offHeight;
    float camSecBack    = kSoldierCam[CAMSEC_STAND].offBack;
    float camSecTilt    = kSoldierCam[CAMSEC_STAND].tiltDeg;

    PlayerSoldierState soldier;
    g_playerSoldierState = &soldier;
    uint32_t soldierTerrainHint = 0;
    List<Bone> soldierBlendedBones;
    List<Bone> soldierLayer1BlendedBones;
    {
        const CommandPostState* spawnCp = ChooseNearestFriendlyCP(soldier.team, soldier.position);
        if (spawnCp != nullptr)
        {
            {
                float spawnYaw = 0.0f;
                soldier.position = ChooseRealSpawnPosition(*spawnCp, g_spawnSlotCounter++, &spawnYaw);
                soldier.yaw = spawnYaw;
            }
            checkpointf("checkpoint: MILESTONE 47 - soldier spawn point: real CommandPost \"%s\" (team=%d)", spawnCp->name.c_str(), spawnCp->team);

            {
                const std::string forced = AutotestForcedPlayerClass();
                if (!forced.empty())
                {
                    g_playerLoadoutClass = forced;
                    soldierModelIndex = g_classBodyModel[forced];
                    checkpointf("JETTROOP autotest class: forced \"%s\" (body %u)", forced.c_str(), (unsigned)soldierModelIndex);
                }
            }
            InitPlayerLoadout(soldier, g_playerLoadoutClass);
        }
        else
        {
            soldier.position = camPos;
            checkpoint("checkpoint: MILESTONE 47 - no real CommandPost found for soldier spawn - using free-cam start position as fallback");
        }
        float groundY;
        Vector3 groundN;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed,
                                      soldier.position.m_X, soldier.position.m_Y + 2.0f,
                                      soldier.position.m_Z, soldierTerrainHint,
                                      groundY, groundN, SIZE_MAX)
            || GetTerrainHeightAt(terrainData, soldier.position.m_X, soldier.position.m_Z, groundY, groundN, soldierTerrainHint))
        {
            soldier.position.m_Y = groundY;
            soldier.groundNormal = groundN;
        }
        soldier.energy = g_soldierEnergyBar;
        soldier.health = PlayerMaxHealthFor(soldier.isDroideka) * GcSpawnHealthScale(soldier.team);
        LogPlayerMaxHealth("first spawn", g_playerLoadoutClass, soldier.isDroideka);
        soldier.ammoInClip = (int)PlayerClipSize();
        soldier.currentAnim = ANIM_IDLE;
        LogSpawnSafety("player", -1, soldier.team, soldier.position, placed);

        g_playerSoldierForScripts = (void*)&soldier;
        g_playerTeamForScripts = soldier.team;
    }

    auto beginSoldierDeath = [&](const Vector3& fromAttacker)
    {
        if (soldier.dying) return;
        soldier.deathElapsed = 0.0f;
        g_attackerHintTimer = 0.0f;
        checkpointf("MILESTONE 63 - soldier died (team=%d) - firing real OnCharacterDeath", soldier.team);
        CampFireObjectKill(soldier.loadoutClass, std::string(), soldier.team, g_lastPlayerAttackerAi >= 0 ? g_lastPlayerAttackerAi + 1 : -1, nullptr);
        if (g_playerVehicle < 0)
            DropItemOnDeath(soldier.loadoutClass, soldier.position, ModelQuatFromFacingYaw(soldier.yaw), 99991u);
        if (g_spawnDistDbg) checkpointf("SPAWNDEATH t=%.2f player -1 team=%d", g_aiClock, soldier.team);
        if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
        {
            VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
            if (pv.pilot == -2) pv.pilot = -1;
            for (int g = 0; g < MAX_GUN_SEATS; ++g) if (pv.gunner[g] == -2) pv.gunner[g] = -1;
            pv.awake = true; pv.settleSec = 0.0f;
            checkpointf("M456 player died in vehicle #%d \"%s\" - seat released", g_playerVehicle, pv.cls.c_str());
        }
        g_playerVehicle = -1; g_playerSeat = 0; g_playerVehiclePush = Vector3(0.0f, 0.0f, 0.0f);
        g_playerRemoteTerminal = -1;
        {
            const int killer = (g_lastPlayerAttackerAi >= 0 && (size_t)g_lastPlayerAttackerAi < g_aiUnits.size()) ? g_lastPlayerAttackerAi : -2;
            {
                const std::string me = ProfileName().empty() ? std::string("Player 1") : ProfileName();
                if (killer >= 0)
                {
                    const int kt = g_aiUnits[(size_t)killer].homeTeam;
                    const std::string kn = AiDisplayName((size_t)killer, kt);
                    if (kt == soldier.team) PushEventLine(FormatEventLine(LocString("game.infomsg.teamkill", "%s killed %s - [TK]"), kn, me), kt, soldier.team);
                    else PushEventLine(FormatEventLine(LocString("game.infomsg.killed", "%s killed %s"), kn, me), kt, soldier.team);
                }
                else if (g_lastPlayerKilledSelf) PushEventLine(FormatEventLine(LocString("game.infomsg.suicide", "%s killed himself"), me), soldier.team, soldier.team);
                else PushEventLine(FormatEventLine(LocString("game.infomsg.died", "%s died"), me), 0, soldier.team);
                g_lastPlayerKilledSelf = false;
            }
            AwardKill(killer, killer >= 0 ? g_aiUnits[(size_t)killer].homeTeam : -1, -1, soldier.team, g_playerIsHero);
            {   auto hd = g_unitClassLoadout.find(soldier.loadoutClass);
                if (hd != g_unitClassLoadout.end() && !hd->second.heroDefeatCue.empty())
                    RequestVoiceOver(hd->second.heroDefeatCue); }
            if (g_playerIsHero && soldier.team >= 1 && soldier.team < 8)
            {
                g_playerIsHero = false; g_playerHeroMaxHealth = 0.0f;
                g_heroTeam[soldier.team].sinceDeath = 0.0f;
                checkpointf("HEROES team %d: the player's hero died - next offer in %.0f s", soldier.team, kHeroRespawnSec);
            }
        }
        {
            void* killerHandle = nullptr;
            if (g_lastPlayerAttackerAi >= 0 && (size_t)g_lastPlayerAttackerAi < g_aiUnits.size())
                killerHandle = AIUnitHandle(g_lastPlayerAttackerAi);
            FireCharacterDeathEvent(g_onCharacterDeathRefs, g_playerSoldierForScripts, killerHandle);
        }
        g_playerChatterStreak = 0;
        g_playerChatterTarget = -1;
        if (soldier.team >= 1 && soldier.team <= 2)
            PlayTroopVoice(ClassPainVoice(soldier.loadoutClass, soldier.team, true), SOUND_OWNER_PLAYER_VOICE, 1.0f, VOICE_DEATH);
        if (HeroDeathRigToken())
        {
            auto vit = g_unitClassLoadout.find(soldier.loadoutClass);
            const TroopVoiceData& v = ClassPainVoice(soldier.loadoutClass, soldier.team, true);
            checkpointf("HERODEATH rig PLAYER \"%s\" team %d: flee %.0f, DeathSound \"%s\", hero spawn cue \"%s\", death voice %u clip(s)",
                        soldier.loadoutClass.c_str(), soldier.team, vit == g_unitClassLoadout.end() ? -1.0f : vit->second.fleeLikeAHero,
                        vit == g_unitClassLoadout.end() ? "?" : vit->second.deathSound.c_str(),
                        vit == g_unitClassLoadout.end() ? "?" : vit->second.heroSpawnCue.c_str(), (unsigned)v.clips.size());
        }

        const float fwdX = -sinf(soldier.yaw), fwdZ = -cosf(soldier.yaw);
        const float rgtX = -fwdZ,              rgtZ = fwdX;
        float ax = fromAttacker.m_X - soldier.position.m_X;
        float az = fromAttacker.m_Z - soldier.position.m_Z;
        const float alen = sqrtf(ax * ax + az * az);
        if (alen > 0.001f) { ax /= alen; az /= alen; }
        const float dotF = ax * fwdX + az * fwdZ;
        const float dotR = ax * rgtX + az * rgtZ;
        if (fabsf(dotF) >= fabsf(dotR))
        {
            soldier.deathAnim     = (dotF > 0.0f) ? ANIM_DEATH_BACKWARD
                                                  : ANIM_DEATH_FORWARD;
            soldier.deathAnimName = (dotF > 0.0f) ? "stand_death_backward"
                                                  : "stand_death_forward";
        }
        else
        {
            soldier.deathAnim     = (dotR > 0.0f) ? ANIM_DEATH_LEFT
                                                  : ANIM_DEATH_RIGHT;
            soldier.deathAnimName = (dotR > 0.0f) ? "stand_death_left"
                                                  : "stand_death_right";
        }

        g_playerHeroFlee = false; g_playerHeroFleeKeep = 1.0f;
        {
            auto hf = g_unitClassLoadout.find(soldier.loadoutClass);
            if (!HeroDeathOldToken() && hf != g_unitClassLoadout.end() && hf->second.fleeLikeAHero >= 0.5f && soldier.grounded && !soldier.thrown)
            {
                g_playerHeroFlee = true;
                soldier.deathAnimName = "stand_deadhero";
                checkpointf("HERODEATH player \"%s\": HERO_FLEE (stand_deadhero)", soldier.loadoutClass.c_str());
            }
        }
        float clipSec = 1.33f;
        if (g_soldierAnimBank0 != nullptr)
        {
            uint32_t frames = 0, bones = 0;
            if (g_soldierAnimBank0->GetAnimationMetadata(soldier.deathAnim, frames, bones) && frames > 0)
                clipSec = (float)frames / 30.0f;
        }
        soldier.dying = true;
        soldier.deathAnimTimer = clipSec;
        soldier.respawnTimer = REAL_SPAWN_DELAY_BASE;
        soldier.velForward = 0.0f; soldier.velStrafe = 0.0f;
        soldier.sprinting = false; soldier.crouching = false; soldier.rolling = false;
        soldier.reloading = false; soldier.reloadTimer = 0.0f;
        soldier.layer1Active = false;
        soldier.zoomed = false; soldier.zoomFactor = 1.0f;
    };

    auto finishSoldierRespawn = [&]()
    {
        g_attackerHintTimer = 0.0f;
        g_heroSwapHidden = false;
        const CommandPostState* spawnCp = ChooseNearestFriendlyCP(soldier.team, soldier.position);
        if (spawnCp != nullptr)
        {
            float spawnYaw = 0.0f;
            soldier.position = ChooseRealSpawnPosition(*spawnCp, g_spawnSlotCounter++, &spawnYaw);
            soldier.yaw = spawnYaw;
        }
        float groundY; Vector3 groundN;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed,
                                      soldier.position.m_X, soldier.position.m_Y + 2.0f,
                                      soldier.position.m_Z, soldierTerrainHint,
                                      groundY, groundN, SIZE_MAX)
            || GetTerrainHeightAt(terrainData, soldier.position.m_X, soldier.position.m_Z, groundY, groundN, soldierTerrainHint))
        {
            soldier.position.m_Y = groundY;
            soldier.groundNormal = groundN;
        }
        soldier.health = PlayerMaxHealthFor(soldier.isDroideka) * GcSpawnHealthScale(soldier.team);
        LogPlayerMaxHealth("respawn", soldier.loadoutClass, soldier.isDroideka);
        soldier.ammoInClip = (int)PlayerClipSize();
        ResetSoldierTransientState(soldier);
        LogSpawnSafety("player", -1, soldier.team, soldier.position, placed);
        checkpoint("MILESTONE 63 - real (interim, undelayed) respawn complete");
    };

    const PlayerSoldierState soldierAtStart = soldier;
    auto restartMatch = [&](bool freshLoad = true)
    {
        if (freshLoad && !RestartInPlaceToken())
        {
            checkpointf("RESTARTRELOAD restart \"%s\": a fresh mission load (%u mission(s) left in the playlist, rules %d)",
                        g_map.mission.c_str(), (unsigned)g_playlistRest.size(), g_shellGameRules);
            if (!GcRestartOldToken()) GcBattleWriteRecord();
            WriteRestartLaunch(g_map.mission, g_playlistRest, g_shellGameRules, g_fromShell);
            RelaunchApp("restart match (fresh mission load)");
            return;
        }
        if (RestartInPlaceToken()) checkpoint("RESTARTRELOAD restartinplace: the old in-place snapshot path (A/B token)");
        checkpointf("M550 restart: match restarted - placed %u -> %u, %u health/ammo droid(s) restored to initial, %u AI goal team(s) re-armed",
            (unsigned)placed.size(), (unsigned)g_matchWorld.placed.size(), (unsigned)g_matchWorld.stations.size(),
            (unsigned)g_matchWorld.aiGoalsByTeam.size());
        RestoreMatchWorldSnapshot(placed);
        CtfDropCreatedFlags(placed.size());
        ResetSpaceAssaultForRestart();
        g_playerVehicle = -1; g_playerSeat = 0; g_playerVehicleKilled = false;
        g_playerRemoteTerminal = -1;
        TmgrClear(); g_playerPilotDeleted = false;
        g_playerVehiclePush = Vector3(0.0f, 0.0f, 0.0f);
        InitCommandPostStates(commandPosts);
        for (TeamInfo& t : g_teams)
        {
            if (t.startingReinforcementCount >= 0) t.reinforcementCount = t.startingReinforcementCount;
            t.score = 0;
        }
        g_missionOver = false;
        g_missionWinningTeam = 0;
        g_hudTimerSlot = HudTimerSlot();
        g_hudObjectiveTimerIdx = -1;
        for (BleedingVoReg& r : g_bleedingVoRegs) { r.wasBleeding = false; r.repeatTimer = 0.0f; }
        for (LowReinfVoReg& r : g_lowReinfVoRegs) r.fired = false;
        for (OobVoReg& r : g_oobVoRegs) r.wasOutside = false;
        if (g_music.valid)
        {
            sceKernelLockMutex(g_streamingMutex, 1, nullptr);
            g_music.desiredMissionOver = false;
            g_music.stingerActive = false;
            sceKernelUnlockMutex(g_streamingMutex, 1);
        }
        else g_music.stingerActive = false;
        {
            const int keepTeam = soldier.team;
            soldier = soldierAtStart;
            soldier.team = keepTeam;
        }
        ResetSoldierTransientState(soldier);
        g_aiPoisonForPlayer.timer = 0.0f; g_aiBuffForPlayer.timer = 0.0f; g_aiRegenForPlayer.timer = 0.0f; g_aiOffenseForPlayer.timer = 0.0f;
        g_activeOrdnance.clear(); g_activeTracers.clear(); g_blastFlashes.clear(); g_beams.clear();
        g_cpLostEvents.clear(); g_cpCapturedEvents.clear();
        ResetHeroesAndPoints();
        g_playerBlastDamagePending = 0.0f; g_playerBlastPushPending = Vector3(0.0f, 0.0f, 0.0f);
        g_reticuleHitTimer = 0.0f; g_reticuleCritTimer = 0.0f;
        g_boundsWarnT = -1.0f;
        for (HintNodeData& hn : g_hintNodes) hn.mined = false;
        if (g_audioMutex >= 0)
        {
            sceKernelLockMutex(g_audioMutex, 1, nullptr);
            for (int vi2 = 0; vi2 < MAX_VOICES; ++vi2) g_voices[vi2].active = false;
            sceKernelUnlockMutex(g_audioMutex, 1);
        }
        while (UiIsActive()) UiPop();
        UiOpenFactionSelect();
        if (!UiIsActive()) finishSoldierRespawn();
        checkpoint("MILESTONE 269 - real match restarted");
        if (g_restartStateLog)
        {
            static unsigned s_matchNo = 1;
            checkpoint(BuildMatchStateDump(++s_matchNo, "restart", placed).c_str());
        }
    };

    auto applySoldierDamage = [&](float damage, const char* cause)
    {
        if (damage <= 0.0f) return;
        if (g_autoPlayerNoDamage) return;
        if (soldier.defenseBuffTimer > 0.0f) damage *= soldier.defenseBuffMult;
        if (g_damageByAi >= 0 && (size_t)g_damageByAi < g_aiUnits.size() && g_aiUnits[(size_t)g_damageByAi].offenseBuffTimer > 0.0f)
            damage *= g_aiUnits[(size_t)g_damageByAi].offenseBuffMult;
        damage = PlayerShieldAbsorb(damage);
        if (damage <= 0.0f) return;
        soldier.health -= damage;
        checkpointf("MILESTONE 63 - soldier took %.1f real damage (%s) - health %.1f/%.1f",
            damage, cause, soldier.health, PlayerMaxHealthFor(soldier.isDroideka));
        if (soldier.health <= 0.0f)
        {
            soldier.health = 0.0f;
            if (strcmp(cause, "explosion") != 0) g_lastPlayerAttackerAi = -1;
            beginSoldierDeath(soldier.position);
        }
        else if (soldier.team >= 1 && soldier.team <= 2)
        {
            PlayTroopVoice(ClassPainVoice(soldier.loadoutClass, soldier.team, false), SOUND_OWNER_PLAYER_VOICE, 1.0f, VOICE_HURT);
        }
    };

    auto tickOfficerEffects = [&](float deltaSec)
    {
        if (soldier.offenseBuffTimer > 0.0f && (soldier.offenseBuffTimer -= deltaSec) <= 0.0f) { soldier.offenseBuffTimer = 0.0f; soldier.offenseBuffMult = 1.0f; }
        g_playerOffenseMult = soldier.offenseBuffTimer > 0.0f ? soldier.offenseBuffMult : 1.0f;
        if (soldier.defenseBuffTimer > 0.0f)
        {
            soldier.defenseBuffTimer -= deltaSec;
            if (soldier.defenseBuffTimer <= 0.0f) { soldier.defenseBuffTimer = 0.0f; soldier.defenseBuffMult = 1.0f; }
        }
        if (g_aiRegenForPlayer.timer > 0.0f && !soldier.dying)
        {
            soldier.regenTimer = fmaxf(soldier.regenTimer, g_aiRegenForPlayer.timer); soldier.regenRate = g_aiRegenForPlayer.value;
            g_aiRegenForPlayer.timer = 0.0f;
        }
        if (soldier.regenTimer > 0.0f && !soldier.dying)
        {
            soldier.regenTimer -= deltaSec;
            ApplyPlayerHeal(soldier, soldier.regenRate * deltaSec);
            if (soldier.regenTimer <= 0.0f) { soldier.regenTimer = 0.0f; soldier.regenRate = 0.0f; }
        }
        if (g_aiOffenseForPlayer.timer > 0.0f)
        {
            soldier.offenseBuffTimer = g_aiOffenseForPlayer.timer; soldier.offenseBuffMult = g_aiOffenseForPlayer.value;
            g_aiOffenseForPlayer.timer = 0.0f;
        }
        if (g_aiBuffForPlayer.timer > 0.0f)
        {
            soldier.defenseBuffTimer = g_aiBuffForPlayer.timer; soldier.defenseBuffMult = g_aiBuffForPlayer.value;
            g_aiBuffForPlayer.timer = 0.0f;
        }
        if (g_aiPoisonForPlayer.timer > 0.0f && !soldier.dying)
        {
            soldier.poisonTimer = g_aiPoisonForPlayer.timer; soldier.poisonRate = g_aiPoisonForPlayer.value;
            g_aiPoisonForPlayer.timer = 0.0f;
        }
        if (soldier.poisonTimer > 0.0f && !soldier.dying)
        {
            soldier.poisonTimer -= deltaSec;
            applySoldierDamage(soldier.poisonRate * deltaSec, "poison debuff");
            if (soldier.poisonTimer <= 0.0f) { soldier.poisonTimer = 0.0f; soldier.poisonRate = 0.0f; }
        }
        if (g_playerIsHero && g_playerHeroMaxHealth > 0.0f && !soldier.dying)
        {
            soldier.defenseBuffTimer = 0.0f; soldier.defenseBuffMult = 1.0f;
            soldier.regenTimer = soldier.regenRate = 0.0f;
            soldier.poisonTimer = soldier.poisonRate = 0.0f;
            const float heal = HeroHealOld() ? (float)g_heroKillHeals * kHeroKillHealFrac * g_playerHeroMaxHealth : g_heroKillHealHp;
            const float hpBefore = soldier.health;
            soldier.health = fminf(g_playerHeroMaxHealth, soldier.health - kHeroDrainPerSec * (UiPausesGame() ? 0.0f : deltaSec) + heal);
            if (g_heroProofDbg && (heal > 0.0f || g_heroKillHeals > 0))
                checkpointf("HEROPROOF heal applied +%.0f (queued %.0f): health %.0f -> %.0f / %.0f, kills this spawn %d",
                            fmaxf(0.0f, soldier.health - (hpBefore - kHeroDrainPerSec * (UiPausesGame() ? 0.0f : deltaSec))),
                            heal, hpBefore, soldier.health, g_playerHeroMaxHealth, g_playerHeroKillsSpawn);
            g_heroKillHeals = 0; g_heroKillHealHp = 0.0f;
            if (soldier.health <= 0.0f)
            {
                soldier.health = 0.0f;
                g_lastPlayerAttackerAi = -1;
                checkpoint("HEROES the player's hero ran out of health (the drain)");
                beginSoldierDeath(soldier.position);
            }
        }
    };

    auto startPlayerReload = [&]()
    {
        if (soldier.thrown || soldier.dying) return;
        {
            static int s_aoOld2 = -1;
            if (s_aoOld2 < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_aoOld2 = strstr(ab, "ammooutold") ? 1 : 0; }
            const int sl = soldier.weaponSlot;
            if (!s_aoOld2 && PlayerClipSize() > 0.0f && sl >= 0 && (size_t)sl < soldier.slotReserve.size() && soldier.slotReserve[(size_t)sl] <= 0) return;
        }
        soldier.reloading = true;
        soldier.reloadTimer = PlayerReloadTime();
        soldier.zoomed = false; soldier.zoomAtMax = false;
        if (g_playerWeaponValid && g_playerWeapon.reloadSoundClip >= 0)
            PlaySoundClip(g_playerWeapon.reloadSoundClip, 1.0f, SOUND_OWNER_PLAYER_RELOAD);
    };

    auto UpdatePickupOrdnance = [&]()
    {
        if (!g_pickCorpseOld && (soldier.dying || soldier.health <= 0.0f)) return;
        static const float PICKUP_RADIUS = PLAYER_COLLISION_RADIUS + 1.0f;
        for (auto oit = g_activeOrdnance.begin(); oit != g_activeOrdnance.end(); )
        {
            if (!oit->stuck || oit->weaponIndex < 0 || (size_t)oit->weaponIndex >= g_weaponTable.size())
            { ++oit; continue; }
            const WeaponStats& pw = g_weaponTable[(size_t)oit->weaponIndex];
            if (!pw.isPickupType) { ++oit; continue; }
            const float dx = oit->pos.m_X - soldier.position.m_X;
            const float dy = oit->pos.m_Y - soldier.position.m_Y;
            const float dz = oit->pos.m_Z - soldier.position.m_Z;
            if (dx*dx + dy*dy + dz*dz > PICKUP_RADIUS * PICKUP_RADIUS) { ++oit; continue; }

            const bool needsHealth = pw.pickupHealth > 0.0f && soldier.health < PlayerMaxHealthFor(soldier.isDroideka) && !g_playerIsHero;
            const bool needsAmmo = pw.pickupAmmo > 0.0f && soldier.weaponSlot >= 0
                && (size_t)soldier.weaponSlot < soldier.slotReserve.size()
                && (size_t)soldier.weaponSlot < soldier.slotReserveMax.size()
                && soldier.slotReserve[(size_t)soldier.weaponSlot] < soldier.slotReserveMax[(size_t)soldier.weaponSlot];
            if (g_heroProofDbg && pw.pickupHealth > 0.0f && g_playerIsHero)
            {
                static float s_hpPickClock = 0.0f;
                s_hpPickClock += (1.0f / 30.0f);
                if (s_hpPickClock >= 0.5f)
                {
                    s_hpPickClock = 0.0f;
                    checkpointf("HEROPROOF pack in reach \"%s\": health +%.0f refused for the hero (hp %.0f/%.0f), ammo %.0f energy %.0f -> %s",
                                pw.name.c_str(), pw.pickupHealth, soldier.health, PlayerMaxHealthFor(soldier.isDroideka),
                                pw.pickupAmmo, pw.pickupEnergy,
                                (needsHealth || needsAmmo || (pw.pickupEnergy > 0.0f && soldier.energy < PlayerEnergyBarFor(soldier.isDroideka))) ? "taken" : "left in place");
                }
            }
            const float eMax = PlayerEnergyBarFor(soldier.isDroideka);
            const bool needsEnergy = !g_dropItemOld && pw.pickupEnergy > 0.0f && soldier.energy < eMax;
            const bool takesBuff = !g_dropItemOld && (pw.pickupOffT > 0.0f || pw.pickupDefT > 0.0f);
            if (!needsHealth && !needsAmmo && !needsEnergy && !takesBuff) { ++oit; continue; }
            if (needsEnergy) soldier.energy = fminf(eMax, soldier.energy + pw.pickupEnergy);
            if (takesBuff && pw.pickupOffT > 0.0f) { soldier.offenseBuffTimer = pw.pickupOffT; soldier.offenseBuffMult = pw.pickupOffMult; }
            if (takesBuff && pw.pickupDefT > 0.0f) { soldier.defenseBuffTimer = pw.pickupDefT; soldier.defenseBuffMult = pw.pickupDefMult; }

            if (needsHealth)
            {
                soldier.health += pw.pickupHealth;
                if (soldier.health > PlayerMaxHealthFor(soldier.isDroideka)) soldier.health = PlayerMaxHealthFor(soldier.isDroideka);
            }
            if (needsAmmo)
            {
                soldier.slotReserve[(size_t)soldier.weaponSlot] += (int)(pw.pickupAmmo * fmaxf(1.0f, PlayerWeapon().roundsPerClip) + 0.5f);
                if (soldier.slotReserve[(size_t)soldier.weaponSlot] > soldier.slotReserveMax[(size_t)soldier.weaponSlot])
                    soldier.slotReserve[(size_t)soldier.weaponSlot] = soldier.slotReserveMax[(size_t)soldier.weaponSlot];
            }
            if (pw.pickupSoundClip >= 0)
                PlaySoundClip(pw.pickupSoundClip, 1.0f, SOUND_OWNER_NONE);
            checkpointf("MILESTONE 280: real powerup PICKUP \"%s\" - health+=%.0f (now %.0f/%.0f) ammo+=%.0f energy+=%.0f buff off %.0f s def %.0f s",
                        pw.name.c_str(), needsHealth ? pw.pickupHealth : 0.0f, soldier.health, PlayerMaxHealthFor(soldier.isDroideka),
                        needsAmmo ? pw.pickupAmmo : 0.0f, needsEnergy ? pw.pickupEnergy : 0.0f, takesBuff ? pw.pickupOffT : 0.0f, takesBuff ? pw.pickupDefT : 0.0f);
            oit = g_activeOrdnance.erase(oit);
        }
    };

    auto UpdatePowerupStations = [&](float dt)
    {
        {
            static int s_hso = -1;
            if (s_hso < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_hso = strstr(ab, "healserveold") ? 1 : 0; }
            g_heroServeOldDbg = (s_hso == 1);
        }
        static int s_pupTokens = -1;
        if (s_pupTokens < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); }
            s_pupTokens = (strstr(ab, "pupfxold") ? 1 : 0) | (strstr(ab, "pupfxtrace") ? 2 : 0); }
        const bool pupFxOld = (s_pupTokens & 1) != 0, pupFxTrace = (s_pupTokens & 2) != 0;        {
            static int s_cutClip = -2;
            if (s_cutClip == -2) { auto it = g_soundClipIndexByName.find("wpn_fusionCutter_lp"); s_cutClip = (it != g_soundClipIndexByName.end()) ? it->second : -1; }
            if (g_playerRepairLoopSec > 0.0f && s_cutClip >= 0) { SetOwnerVoice(SOUND_OWNER_PLAYER_REPAIR, s_cutClip, 1.0f, 1.0f, true); g_playerRepairLoopSec -= dt; }
            else { StopOwnerVoices(SOUND_OWNER_PLAYER_REPAIR); g_playerRepairLoopSec = 0.0f; }
        }
        const bool playerServed = g_playerTeam >= 1 && !soldier.dying && soldier.health > 0.0f && g_playerVehicle < 0;
        static float s_gateLogClock = 0.0f;
        s_gateLogClock += dt;
        const bool gateLog = s_gateLogClock >= 1.0f;
        if (gateLog) s_gateLogClock = 0.0f;
        auto falloffGain = [&](const Vector3& at, float minDist, float rollOff, float maxDist) -> float {
            const float dx = at.m_X - soldier.position.m_X, dy = at.m_Y - soldier.position.m_Y, dz = at.m_Z - soldier.position.m_Z;
            const float d = sqrtf(dx * dx + dy * dy + dz * dz);
            if (maxDist > 0.0f && d > maxDist) return 0.0f;
            return (d <= minDist) ? 1.0f : minDist / (minDist + rollOff * (d - minDist));
        };
        auto playNamed = [&](const char* name, float gain, float delay) {
            if (gain <= 0.01f) return;
            auto it = g_soundClipIndexByName.find(name);
            if (it == g_soundClipIndexByName.end()) return;
            if (delay > 0.0f) g_delayedSounds.push_back(DelayedSound{ it->second, gain, delay });
            else PlaySoundClip(it->second, gain);
        };
        static float s_stateSec = 0.0f, s_stateClock = 0.0f;
        static std::vector<size_t> s_lastDrawn;
        if (g_droidStateLog && s_lastDrawn.size() != g_stations.size()) s_lastDrawn.assign(g_stations.size(), SIZE_MAX);
        if (g_droidStateLog)
        {
            for (size_t si = 0; si < g_stations.size(); ++si)
            {
                if (g_stations[si].placedIndex >= placed.size()) continue;
                const size_t d = placed[g_stations[si].placedIndex].modelIndex;
                if (s_lastDrawn[si] != SIZE_MAX && s_lastDrawn[si] != d)
                    checkpointf("M550 droidstate model change t=%.2f #%u %s: %u -> %u | alive %d hp %.0f | by %s",
                        s_stateSec, (unsigned)si, g_stations[si].cls.c_str(), (unsigned)s_lastDrawn[si], (unsigned)d,
                        (int)g_stations[si].alive, fmaxf(g_stations[si].hitPoints, 0.0f),
                        g_stationModelWriteTag == (int)si ? "the station's own writer"
                            : (g_stationModelWriteTag == -2 ? "the match restart" : "AN OUTSIDE WRITER"));
                s_lastDrawn[si] = d;
            }
            g_stationModelWriteTag = -1;
            static bool s_stateArmed = false;
            if (!s_stateArmed) { s_stateArmed = true; checkpointf("M550 droidstate armed (%u station(s), %.1f s clock)", (unsigned)g_stations.size(), s_stateSec); }
            s_stateSec += dt;
            s_stateClock += dt;
            if (s_stateClock >= 10.0f)
            {
                s_stateClock = 0.0f;
                for (size_t si = 0; si < g_stations.size(); ++si)
                {
                    const PowerupStationState& st = g_stations[si];
                    const bool placedOk = st.placedIndex < placed.size();
                    const unsigned drawn = placedOk ? (unsigned)placed[st.placedIndex].modelIndex : 0xffffffffu;
                    const char* kind = "?";
                    if (!placedOk) kind = "unplaced";
                    else if (drawn == (unsigned)st.liveModel) kind = "live";
                    else if (st.deadModel != SIZE_MAX && drawn == (unsigned)st.deadModel) kind = "dead";
                    else if (st.unbuiltModel != SIZE_MAX && drawn == (unsigned)st.unbuiltModel) kind = "unbuilt";
                    const char* bad = "-";
                    if (!placedOk) bad = "UNPLACED";
                    else if (st.alive && st.deadModel != SIZE_MAX && drawn == (unsigned)st.deadModel) bad = "ALIVE-BUT-WRECK";
                    else if (!st.alive && drawn == (unsigned)st.liveModel) bad = "DEAD-BUT-LIVE-MODEL";
                    else if (st.alive && st.hitPoints <= 0.0f) bad = "ALIVE-AT-ZERO-HP";
                    const float dx = st.position.m_X - soldier.position.m_X, dy = st.position.m_Y - soldier.position.m_Y, dz = st.position.m_Z - soldier.position.m_Z;
                    checkpointf("M550 droidstate t=%.0f #%u %s alive %d hp %.0f/%.0f rebuild %.0f tick %.2f | drawn %s model %u (live %u dead %u unbuilt %u) | serves %u (player %u) | player %.1f m hp %.0f/%.0f | %s",
                        s_stateSec, (unsigned)si, st.cls.c_str(), (int)st.alive, fmaxf(st.hitPoints, 0.0f), st.maxHealth, st.rebuild, st.tickClock,
                        kind, drawn, (unsigned)st.liveModel, st.deadModel == SIZE_MAX ? 0xffffffffu : (unsigned)st.deadModel,
                        st.unbuiltModel == SIZE_MAX ? 0xffffffffu : (unsigned)st.unbuiltModel,
                        st.serves, st.servesPlayer, sqrtf(dx * dx + dy * dy + dz * dz), soldier.health, PlayerMaxHealthFor(soldier.isDroideka), bad);
                }
            }
        }
        static float s_pupTraceAge = -1.0f, s_pupTraceNext = 0.0f;
        static Vector3 s_pupTraceOrigin;
        static std::string s_pupTraceFx;
        for (size_t si = 0; si < g_stations.size(); ++si)
        {
            PowerupStationState& st = g_stations[si];
            const float r2 = st.radius * st.radius;
            auto inRange = [&](const Vector3& p)
            {
                const float dx = p.m_X - st.position.m_X, dy = p.m_Y - st.position.m_Y, dz = p.m_Z - st.position.m_Z;
                return dx * dx + dy * dy + dz * dz <= r2;
            };
            if (gateLog && inRange(soldier.position))
                checkpointf("M470 droid gate #%u %s: alive %d placed %d tick %.2f/%.2f | player team %d dying %d health %.0f/%.0f vehicle %d served %d",
                    (unsigned)si, st.cls.c_str(), (int)st.alive, (int)(st.placedIndex != SIZE_MAX), st.tickClock, st.powerupDelay,
                    g_playerTeam, (int)soldier.dying, soldier.health, PlayerMaxHealthFor(soldier.isDroideka), g_playerVehicle, (int)playerServed);
            if (!st.alive || st.placedIndex == SIZE_MAX) continue;
            if (!st.ambientSound.empty())
            {
                st.chatterClock += dt;
                if (st.chatterClock >= 1.0f)
                {
                    st.chatterClock -= 1.0f;
                    if (rand() % 100 < 5) playNamed("crt_medicalDroid04", falloffGain(st.position, 1.0f, 1.0f, 20.0f), 0.0f);
                }
            }
            st.tickClock += dt;
            if (st.tickClock < st.powerupDelay) continue;
            st.tickClock -= st.powerupDelay;
            const bool isHealth = st.soldierHealth > 0.0f;
            bool servedAnyone = false, servedPlayer = false;
            if (playerServed && inRange(soldier.position))
            {
                const float maxH = PlayerMaxHealthFor(soldier.isDroideka);
                if (isHealth && soldier.health < maxH)
                {
                    if (!g_playerIsHero) { ApplyPlayerHeal(soldier, st.soldierHealth); servedPlayer = true; }
                    else if (g_heroServeOldDbg) servedPlayer = true;
                    else if (g_heroProofDbg)
                        checkpointf("HEROPROOF droid #%u tick: hero in range, hp %.0f/%.0f - health refused (T1d PowerupUtility::ApplyHealth), serve NOT counted",
                                    (unsigned)si, soldier.health, maxH);
                }
                if (st.soldierAmmo > 0.0f)
                {
                    bool anyReserve = false;
                    auto lit = g_unitClassLoadout.find(soldier.loadoutClass);
                    for (size_t k = 0; k < soldier.slotReserve.size() && k < soldier.slotReserveMax.size(); ++k)
                        if (soldier.slotReserve[k] < soldier.slotReserveMax[k])
                        {
                            int perClip = 1;
                            if (lit != g_unitClassLoadout.end() && k < lit->second.slotWeapon.size())
                            {
                                const int wi = lit->second.slotWeapon[k];
                                if (wi >= 0 && (size_t)wi < g_weaponTable.size() && g_weaponTable[(size_t)wi].roundsPerClip >= 1.0f)
                                    perClip = (int)g_weaponTable[(size_t)wi].roundsPerClip;
                            }
                            const int add = std::max(1, (int)(st.soldierAmmo * (float)perClip + 0.5f));
                            soldier.slotReserve[k] = std::min(soldier.slotReserveMax[k], soldier.slotReserve[k] + add);
                            servedPlayer = anyReserve = true;
                        }
                    const int clipMax = (int)PlayerWeapon().roundsPerClip;
                    if (!anyReserve && clipMax > 0 && soldier.ammoInClip >= 0 && soldier.ammoInClip < clipMax && !soldier.reloading)
                    {
                        soldier.ammoInClip = clipMax;
                        if (soldier.weaponSlot >= 0 && (size_t)soldier.weaponSlot < soldier.slotClip.size()) soldier.slotClip[(size_t)soldier.weaponSlot] = clipMax;
                        servedPlayer = true;
                    }
                }
                if (servedPlayer)
                {
                    const char* pupFx = isHealth ? "com_sfx_powerup_green" : "com_sfx_powerup_red";
                    if (pupFxOld) SpawnEffect(pupFx, soldier.position, 40);
                    else PowerupFxArm_(POWERUP_FX_PLAYER, pupFx);
                    s_pupTraceAge = 0.0f; s_pupTraceNext = 0.0f; s_pupTraceOrigin = soldier.position; s_pupTraceFx = pupFx;
                    g_playerPowerupServes++;
                    std::string sl;
                    for (size_t k = 0; k < soldier.slotReserve.size(); ++k)
                        sl += " " + std::to_string(k) + ":" + std::to_string(k < soldier.slotClip.size() ? soldier.slotClip[k] : -1) + "/"
                            + std::to_string(soldier.slotReserve[k]) + "/" + std::to_string(k < soldier.slotReserveMax.size() ? soldier.slotReserveMax[k] : -1);
                    checkpointf("M469 station #%u %s served the player: health %.0f | held slot %d clip %d | slots clip/reserve/full:%s",
                        (unsigned)si, st.cls.c_str(), soldier.health, soldier.weaponSlot, soldier.ammoInClip, sl.c_str());
                }
            }
            servedAnyone = servedPlayer;
            if (isHealth)
                for (AIUnitState& au : g_aiUnits)
                {
                    if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size() || au.health >= au.maxHealth) continue;
                    const PlacedInstance& pi = placed[au.placedIndex];
                    if (pi.inVehicle || !inRange(pi.position)) continue;
                    if (UnitClassIsHero(pi.unitClass, au.homeTeam)) continue;
                    au.health = fminf(au.maxHealth, au.health + st.soldierHealth);
                    const uint32_t aiIdx = (uint32_t)(&au - g_aiUnits.data());
                    if (pupFxOld) SpawnEffect("com_sfx_powerup_green", pi.position, 20);
                    else PowerupFxArm_(aiIdx, "com_sfx_powerup_green");
                    servedAnyone = true;
                }
            if (servedAnyone)
            {
                st.serves++;
                if (servedPlayer) st.servesPlayer++;
                st.activeTimer = st.powerupDelay + 0.25f;
                char clip[32];
                if (isHealth)
                {
                    const float g = falloffGain(st.position, 8.0f, 1.0f, 0.0f);
                    snprintf(clip, sizeof(clip), "droid_fx7_recharge_%02d", 1 + rand() % 4); playNamed(clip, g, 0.0f);
                    if (rand() % 2 == 0) { snprintf(clip, sizeof(clip), "droid_fx7_chatter_%02d", 1 + rand() % 4); playNamed(clip, g, 0.3f); }
                }
                else
                {
                    snprintf(clip, sizeof(clip), "droid_gonk_%02d", 1 + rand() % 4);
                    playNamed(clip, falloffGain(st.position, 10.0f, 1.0f, 0.0f), 0.0f);
                }
            }
        }
        PowerupFxTick(POWERUP_FX_PLAYER, soldier.position);
        {
            std::vector<uint32_t> aiArms;
            for (const auto& kv : g_pupFxArmed) { const uint32_t ai = kv.first & 0x03FFFFFFu; if (ai != POWERUP_FX_PLAYER) aiArms.push_back(ai); }
            for (uint32_t ai : aiArms)
            {
                if (ai >= g_aiUnits.size() || g_aiUnits[ai].life != AI_LIFE_ALIVE || g_aiUnits[ai].placedIndex >= placed.size())
                { PowerupFxDisarm(ai); continue; }
                PowerupFxTick(ai, placed[g_aiUnits[ai].placedIndex].position);
            }
        }
        if (pupFxTrace && s_pupTraceAge >= 0.0f)
        {
            s_pupTraceAge += dt;
            if (s_pupTraceAge >= s_pupTraceNext)
            {
                s_pupTraceNext += 0.25f;
                float rp[3]; const bool live = !pupFxOld && PowerupFxPos(POWERUP_FX_PLAYER, rp);
                const Vector3 ring = live ? Vector3(rp[0], rp[1], rp[2]) : s_pupTraceOrigin;
                const float rx = ring.m_X - soldier.position.m_X, ry = ring.m_Y - soldier.position.m_Y, rz = ring.m_Z - soldier.position.m_Z;
                checkpointf("PUPFX t=%.2f fx \"%s\" ring %s (%.2f,%.2f,%.2f) player (%.2f,%.2f,%.2f) d=%.2f",
                            MissionClockSec(), s_pupTraceFx.c_str(), live ? "live" : (pupFxOld ? "world" : "spent"),
                            ring.m_X, ring.m_Y, ring.m_Z, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z,
                            sqrtf(rx * rx + ry * ry + rz * rz));
                if (s_pupTraceAge > 8.0f) s_pupTraceAge = -1.0f;
            }
        }
    };

    auto PlayerRepairShot = [&](const Vector3& eye, const Vector3& aimDir, bool fireDown = true) -> bool
    {
        const WeaponStats& w = PlayerWeapon();
        const float range = (w.lockOnRange > 0.0f) ? w.lockOnRange : 4.0f;
        const float cosHalf = cosf(((w.lockOnAngle > 0.0f) ? w.lockOnAngle : 90.0f) * 0.5f * 0.017453293f);
        int best = -1, bestVeh = -1;
        float bestD = 1e9f;
        int nearSt = -1; float nearD = 1e9f, nearAng = 0.0f;
        const float halfAng = acosf(cosHalf);
        if (g_repairLockOldDbg)
        {
        for (size_t si = 0; si < g_stations.size(); ++si)
        {
            const PowerupStationState& st = g_stations[si];
            if (st.placedIndex == SIZE_MAX || st.placedIndex >= placed.size()) continue;
            const PlacedInstance& spi = placed[st.placedIndex];
            Vector3 c(st.position.m_X, st.position.m_Y + 0.5f, st.position.m_Z); float r = 0.5f;
            if (spi.modelIndex < uniqueModels.size())
            {
                const ModelData& smd = uniqueModels[spi.modelIndex];
                const Vector3 rc = QuatRotateVector(spi.rotation, smd.boundCenter);
                c = Vector3(spi.position.m_X + rc.m_X, spi.position.m_Y + rc.m_Y, spi.position.m_Z + rc.m_Z);
                r = fmaxf(0.3f, smd.boundRadius);
            }
            const float dx = c.m_X - eye.m_X, dy = c.m_Y - eye.m_Y, dz = c.m_Z - eye.m_Z;
            const float d = sqrtf(dx * dx + dy * dy + dz * dz);
            const float surf = fmaxf(0.0f, d - r);
            const float ang = (d > 0.01f) ? acosf(fmaxf(-1.0f, fminf(1.0f, (dx * aimDir.m_X + dy * aimDir.m_Y + dz * aimDir.m_Z) / d))) : 0.0f;
            const float angR = (d > r) ? asinf(r / d) : 1.5707963f;
            if (surf < nearD) { nearD = surf; nearSt = (int)si; nearAng = ang - angR; }
            if (surf > range || surf >= bestD) continue;
            if (ang - angR > halfAng) continue;
            best = (int)si; bestD = surf;
        }
        for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
        {
            const VehicleState& vv = g_vehicles[vi];
            if (vv.placedIndex >= placed.size() || (!vv.alive && !vv.isTurret) || (int)vi == g_playerVehicle) continue;
            const PlacedInstance& vpi = placed[vv.placedIndex];
            if (vpi.modelIndex >= uniqueModels.size()) continue;
            const ModelData& vmd = uniqueModels[vpi.modelIndex];
            const Vector3 rc = QuatRotateVector(vpi.rotation, vmd.boundCenter);
            const Vector3 c(vpi.position.m_X + rc.m_X, vpi.position.m_Y + rc.m_Y, vpi.position.m_Z + rc.m_Z);
            const float r = fmaxf(0.3f, vmd.boundRadius * 0.8f);
            const float dx = c.m_X - eye.m_X, dy = c.m_Y - eye.m_Y, dz = c.m_Z - eye.m_Z;
            const float d = sqrtf(dx * dx + dy * dy + dz * dz), surf = fmaxf(0.0f, d - r);
            const float ang = (d > 0.01f) ? acosf(fmaxf(-1.0f, fminf(1.0f, (dx * aimDir.m_X + dy * aimDir.m_Y + dz * aimDir.m_Z) / d))) : 0.0f;
            const float angR = (d > r) ? asinf(r / d) : 1.5707963f;
            if (surf > range || surf >= bestD || ang - angR > halfAng) continue;
            bestVeh = (int)vi; bestD = surf; best = -1;
        }
        }
        else
        {
            const int kHtVehicle = 3, kHtBuilding = 4, kHtBuildingDead = 5;
            const float kD2R = 0.017453293f;
            const float fAngle = ((w.lockOnAngle > 0.0f) ? w.lockOnAngle : 0.0f) * kD2R + (fireDown ? 0.78539819f : 0.0f);
            const float fRange = range;
            float bestPrio = 1e30f; float bestOff = 0.0f, bestAlong = 0.0f;
            int cands = 0, passedSides = 0, passedTypes = 0, passedCone = 0, passedRepair = 0;
            int rejType = -1, rejSide = -1; float rejAng = 0.0f;
            int pickKind = 0;
            int logKind = 0;
            int logIdx = -1;
            bool bestRepairable = false;
            for (int kind = 1; kind <= 2; ++kind)
            {
                const size_t n = (kind == 1) ? g_stations.size() : g_vehicles.size();
                for (size_t k = 0; k < n; ++k)
                {
                    Vector3 c; float r = 0.5f; int hpType = kHtBuilding; int aff = 1; bool repairable = false; int idx = (int)k;
                    if (kind == 1)
                    {
                        const PowerupStationState& st = g_stations[k];
                        if (st.placedIndex == SIZE_MAX || st.placedIndex >= placed.size()) continue;
                        const PlacedInstance& spi = placed[st.placedIndex];
                        c = Vector3(st.position.m_X, st.position.m_Y + 0.5f, st.position.m_Z);
                        if (spi.modelIndex < uniqueModels.size())
                        {
                            const ModelData& smd = uniqueModels[spi.modelIndex];
                            const Vector3 rc = QuatRotateVector(spi.rotation, smd.boundCenter);
                            c = Vector3(spi.position.m_X + rc.m_X, spi.position.m_Y + rc.m_Y, spi.position.m_Z + rc.m_Z);
                            r = fmaxf(0.3f, smd.boundRadius);
                        }
                        hpType = st.alive ? kHtBuilding : kHtBuildingDead;
                        aff = 0;
                        const float hp = w.repairAddHealth[(st.alive ? kHtBuilding : kHtBuildingDead)];
                        const float am = w.repairAddAmmo[(st.alive ? kHtBuilding : kHtBuildingDead)];
                        repairable = st.alive ? ((hp > 0.0f && st.hitPoints < st.maxHealth) || am > 0.0f)
                                              : (hp > 0.0f && st.rebuild < st.maxHealth);
                    }
                    else
                    {
                        const VehicleState& vv = g_vehicles[k];
                        if (vv.placedIndex >= placed.size() || (int)k == g_playerVehicle) continue;
                        if (!vv.alive && !vv.isTurret) continue;
                        const PlacedInstance& vpi = placed[vv.placedIndex];
                        if (vpi.modelIndex >= uniqueModels.size()) continue;
                        const ModelData& vmd = uniqueModels[vpi.modelIndex];
                        const Vector3 rc = QuatRotateVector(vpi.rotation, vmd.boundCenter);
                        c = Vector3(vpi.position.m_X + rc.m_X, vpi.position.m_Y + rc.m_Y, vpi.position.m_Z + rc.m_Z);
                        r = fmaxf(0.3f, vmd.boundRadius * 0.8f);
                        hpType = vv.isTurret ? (vv.alive ? kHtBuilding : kHtBuildingDead) : kHtVehicle;
                        if (vv.isTurret && !vv.alive) continue;
                        aff = (vv.team <= 0) ? 0 : (IsHostile(soldier.team, vv.team) ? -1 : 1);
                        auto vdit = g_vehicleClassDefs.find(vv.cls);
                        const float maxH = (vdit != g_vehicleClassDefs.end()) ? vdit->second.maxHealth : 1000.0f;
                        const float hp = w.repairAddHealth[hpType], am = w.repairAddAmmo[hpType];
                        repairable = (hp > 0.0f && vv.hitPoints < maxH) || am > 0.0f;
                    }
                    ++cands;
                    const int sideBit = 1 << (aff + 1);
                    if ((sideBit & w.targetSides) == 0) { rejSide = aff; continue; }
                    ++passedSides;
                    if (((1 << hpType) & w.lockTypesMask) == 0) { rejType = hpType; continue; }
                    ++passedTypes;
                    const float dx = c.m_X - eye.m_X, dy = c.m_Y - eye.m_Y, dz = c.m_Z - eye.m_Z;
                    const float along = dx * aimDir.m_X + dy * aimDir.m_Y + dz * aimDir.m_Z;
                    if (along < 0.0f || along > r + fRange) { rejAng = 90.0f; continue; }
                    const float ox = dx - aimDir.m_X * along, oy = dy - aimDir.m_Y * along, oz = dz - aimDir.m_Z * along;
                    const float off2 = ox * ox + oy * oy + oz * oz;
                    const float cone = along * fAngle + r;
                    if (off2 > cone * cone)
                    { rejAng = atan2f(sqrtf(off2), fmaxf(along, 0.01f)) * 57.29578f; continue; }
                    ++passedCone;
                    if (repairable) ++passedRepair;
                    const float prio = off2 * 16.0f + along;
                    if (prio < bestPrio)
                    {
                        bestPrio = prio; bestOff = sqrtf(off2); bestAlong = along; logKind = kind; logIdx = idx;
                        bestRepairable = repairable;
                        pickKind = repairable ? kind : 0;
                        if (kind == 1) { best = repairable ? idx : -1; bestVeh = -1; }
                        else { bestVeh = repairable ? idx : -1; best = -1; }
                    }
                }
            }
            if (g_repairLockLog)
            {
                const char* logCls = (logKind == 1 && logIdx >= 0 && (size_t)logIdx < g_stations.size()) ? g_stations[(size_t)logIdx].cls.c_str()
                                   : (logKind == 2 && logIdx >= 0 && (size_t)logIdx < g_vehicles.size()) ? g_vehicles[(size_t)logIdx].cls.c_str() : "";
                checkpointf("REPAIRLOCK shot: pick %s%s%s (repairable %d), cands %d (sides %d, types %d, cone %d, repairable %d) | cone %.2f rad (%.1f deg half), range %.1f | off %.2f along %.2f prio %.1f | sides 0x%x types 0x%x%s",
                            logKind == 1 ? "station " : (logKind == 2 ? "vehicle " : "NONE "), logCls,
                            (logKind == 0 && rejType >= 0) ? " (a candidate failed the TYPE mask)" : "",
                            (int)bestRepairable, cands, passedSides, passedTypes, passedCone, passedRepair, fAngle,
                            atanf(fAngle) * 57.29578f, fRange, bestOff, bestAlong, bestPrio,
                            (unsigned)w.targetSides, (unsigned)w.lockTypesMask,
                            g_repairLockOldDbg ? " [replockold]" : "");
            }
            (void)rejType; (void)rejSide; (void)rejAng;
        }
        if (g_repairLockOldDbg && g_repairLockLog)
            checkpointf("REPAIRLOCK old shot: %s%s%s (cone half %.1f deg, range %.1f)", best >= 0 ? "station" : "",
                        bestVeh >= 0 ? "vehicle" : "", (best < 0 && bestVeh < 0) ? "NONE" : "", halfAng * 57.29578f, range);
        if (bestVeh >= 0)
        {
            VehicleState& vv = g_vehicles[(size_t)bestVeh];
            auto vdit = g_vehicleClassDefs.find(vv.cls);
            const float maxH = (vdit != g_vehicleClassDefs.end()) ? vdit->second.maxHealth : 1000.0f;
            const float vstep = 1.0f;
            bool worked = false;
            if (!vv.alive)
            {
                if (w.repairBuildingRebuild > 0.0f)
                {
                    vv.rebuild += w.repairBuildingRebuild * vstep; worked = true;
                    if (vv.rebuild >= maxH) RestoreTurret((size_t)bestVeh, placed, "rebuilt by the fusion cutter");
                }
            }
            else
            {
                const float rate = vv.isTurret ? w.repairBuildingHealth : w.repairVehicleHealth;
                if (rate > 0.0f && vv.hitPoints < maxH) { vv.hitPoints = fminf(maxH, vv.hitPoints + rate * vstep); worked = true; }
            }
            if (worked) checkpointf("M472 repair shot on vehicle #%d %s: %s %.0f/%.0f", bestVeh, vv.cls.c_str(),
                                    vv.alive ? "health" : "rebuild", vv.alive ? vv.hitPoints : vv.rebuild, maxH);
            return worked;
        }
        if (best < 0 && nearSt >= 0 && nearD < range + 3.0f)
            checkpointf("M472 repair shot found no droid: nearest #%d %.2f m from its surface (range %.1f), %.0f deg outside it (cone half %.0f)",
                nearSt, nearD, range, nearAng * 57.29578f, halfAng * 57.29578f);
        {
            const float sd = (w.shotDelay > 0.0f) ? w.shotDelay : 0.5f;
            g_playerRepairLoopSec = sd + 0.1f;
            const Vector3 fx(eye.m_X + aimDir.m_X * 0.3f, eye.m_Y + aimDir.m_Y * 0.3f, eye.m_Z + aimDir.m_Z * 0.3f);
            SpawnEffect("com_sfx_repair", fx, 32);
        }
        if (best < 0) return false;
        const float step = 1.0f;
        const bool worked = RepairStation((size_t)best, w.repairBuildingRebuild * step, w.repairBuildingHealth * step, placed);
        if (worked)
        {
            const PowerupStationState& st = g_stations[(size_t)best];
            checkpointf("M469 repair shot on station #%u %s: %s %.0f/%.0f", (unsigned)best, st.cls.c_str(),
                st.alive ? "health" : "rebuild", st.alive ? st.hitPoints : st.rebuild, st.maxHealth);
        }
        return worked;
    };

    bool soldierControlMode = !g_freeCamBoot;
    bool selectWasDownLastFrame = false;
    bool jumpWasDownLastFrame = false;
    bool crouchWasDownLastFrame = false;
    bool debugCollisionOverlay = false;
    bool startWasDownLastFrame = false;

    logLoadTiming("M532 sky model textures");
    logMallinfo("M480 before LoadRealSoundClips");
    LoadRealSoundClips();
    logLoadTiming("M532 sound clips (common.bnk etc.)");
    ResolveFireSoundClipsForAllWeapons();
    ResolveReloadSoundClipsForAllWeapons();
    ResolvePickupSoundClipsForAllWeapons();
    logLoadTiming("M532 weapon sound resolution");
    InitAmbience(placed, uniqueModels);
    {
        const std::string ambStream = CampAmbientStreamFromCues();
        checkpointf("MUSICERA: mission \"%s\" names stream \"%s\" (%s)", g_map.mission.c_str(),
                    ambStream.empty() ? "cw_music" : ambStream.c_str(),
                    ambStream.empty() ? "no ambient cue this mission - the old pool" : "the mission's own ambient music");
        InitMusic(::GLOBAL_LVL_PATH, ambStream.empty() ? "cw_music" : ambStream.c_str());
    }
    logLoadTiming("M532 ambience + music");
    InitVoiceOver();
    g_streamingThreadRunning = true;
    g_streamingThreadId = sceKernelCreateThread("audio_streaming_thread", StreamingThreadMain, 0x10000100, 0x10000, 0, 0, nullptr);
    if (g_streamingThreadId >= 0) sceKernelStartThread(g_streamingThreadId, 0, nullptr);
    else checkpointf("MILESTONE 260: sceKernelCreateThread FAILED (0x%08x) - ambience/music streaming disabled this session", g_streamingThreadId);

    checkpoint("checkpoint: camera initialized, entering render loop");
    ReleaseUnusedSharedLevels();
    logLoadTiming("M532 VO + release shared levels");
    logMallinfo("M386 after releasing unused shared levels");
    if (g_log != nullptr) { fclose(g_log); g_log = nullptr; }
    logLoadTiming("all textures/VBOs created, about to enter render loop");

    uint64_t lastFrameTime = sceKernelGetProcessTimeWide();
    uint64_t fpsWindowStart = lastFrameTime;
    uint32_t fpsWindowFrames = 0;
    float currentFPS = 0.0f;

    uint32_t culledWindow = 0, drawnWindow = 0;

    uint64_t usClear = 0, usSky = 0, usTerrain = 0, usAnim = 0, usInstances = 0, usOverlay = 0, usSwap = 0, usCPTick = 0;
    uint64_t usCollision = 0;
    uint64_t usSoldier = 0, usAIUpdate = 0, usFrameTotal = 0;
    uint64_t usAICombat = 0;
    uint64_t usSoldAnim = 0;
    uint64_t usSoldColl = 0;
    uint64_t usSoldFire = 0;
    uint64_t usCombatThink = 0;
    uint64_t usCombatFire = 0;
    uint32_t instanceDrawCallsWindow = 0;

    uint32_t animResetCountWindow = 0;
    CRCChecksum lastWantAnim = 0, lastCurrentAnim = 0;
    float lastWalkValue = 0.0f;
    uint16_t lastTargetFrame = 0;

    float animClockSec = 0.0f;
    const float ANIM_FPS = 30.0f;

    bool firstFrame = true;
    while (1)
    {
        uint64_t nowTime = sceKernelGetProcessTimeWide();
        float deltaSec = (float)(nowTime - lastFrameTime) / 1000000.0f;
        lastFrameTime = nowTime;
        if (deltaSec > 0.0667f) deltaSec = 0.0667f;
        if (g_kasFreeze) deltaSec = 0.0f;
        if (!UiPausesGame()) animClockSec += deltaSec;
        const uint64_t frameT0 = sceKernelGetProcessTimeWide();
        const uint64_t frameRealT0 = g_spkFrameDbg ? PerfRealUs() : 0;
        g_spkMark[0] = frameRealT0;
        uint64_t spkPeriodicUs = 0;
        if (deltaSec > 0.0001f) currentFPS = 1.0f / deltaSec;
        fpsWindowFrames++;
        static uint32_t s_ftOver45 = 0, s_ftOver70 = 0; static float s_ftMaxMs = 0.0f, s_ftMinMs = 1e9f;
        { const float ms = deltaSec * 1000.0f; if (ms > 45.0f) ++s_ftOver45; if (ms > 70.0f) ++s_ftOver70;
          if (ms > s_ftMaxMs) s_ftMaxMs = ms; if (ms < s_ftMinMs) s_ftMinMs = ms; }
        if (nowTime - fpsWindowStart >= 1000000)
        {
            struct PeriodicReportPhaseCtx { decltype(animResetCountWindow)& animResetCountWindow_; decltype(culledWindow)& culledWindow_; decltype(drawnWindow)& drawnWindow_; decltype(fpsWindowFrames)& fpsWindowFrames_; decltype(fpsWindowStart)& fpsWindowStart_; decltype(instanceDrawCallsWindow)& instanceDrawCallsWindow_; decltype(lastCurrentAnim)& lastCurrentAnim_; decltype(lastTargetFrame)& lastTargetFrame_; decltype(lastWalkValue)& lastWalkValue_; decltype(lastWantAnim)& lastWantAnim_; decltype(nowTime)& nowTime_; decltype(placed)& placed_; decltype(s_ftMaxMs)& s_ftMaxMs_; decltype(s_ftMinMs)& s_ftMinMs_; decltype(s_ftOver45)& s_ftOver45_; decltype(s_ftOver70)& s_ftOver70_; decltype(soldier)& soldier_; decltype(soldierControlMode)& soldierControlMode_; decltype(spkPeriodicUs)& spkPeriodicUs_; decltype(terrainData)& terrainData_; decltype(uniqueModels)& uniqueModels_; decltype(usAICombat)& usAICombat_; decltype(usAIUpdate)& usAIUpdate_; decltype(usAnim)& usAnim_; decltype(usCPTick)& usCPTick_; decltype(usClear)& usClear_; decltype(usCollision)& usCollision_; decltype(usCombatFire)& usCombatFire_; decltype(usCombatThink)& usCombatThink_; decltype(usFrameTotal)& usFrameTotal_; decltype(usInstances)& usInstances_; decltype(usOverlay)& usOverlay_; decltype(usSky)& usSky_; decltype(usSoldAnim)& usSoldAnim_; decltype(usSoldColl)& usSoldColl_; decltype(usSoldFire)& usSoldFire_; decltype(usSoldier)& usSoldier_; decltype(usSwap)& usSwap_; decltype(usTerrain)& usTerrain_; };
            PeriodicReportPhaseCtx periodicReportPhaseCtx{ animResetCountWindow, culledWindow, drawnWindow, fpsWindowFrames, fpsWindowStart, instanceDrawCallsWindow, lastCurrentAnim, lastTargetFrame, lastWalkValue, lastWantAnim, nowTime, placed, s_ftMaxMs, s_ftMinMs, s_ftOver45, s_ftOver70, soldier, soldierControlMode, spkPeriodicUs, terrainData, uniqueModels, usAICombat, usAIUpdate, usAnim, usCPTick, usClear, usCollision, usCombatFire, usCombatThink, usFrameTotal, usInstances, usOverlay, usSky, usSoldAnim, usSoldColl, usSoldFire, usSoldier, usSwap, usTerrain };
            PeriodicReportPhase(periodicReportPhaseCtx);
        }
        const uint64_t spk0Anim = usAnim, spk0Inst = usInstances, spk0Over = usOverlay, spk0Swap = usSwap,
                       spk0Sold = usSoldier, spk0AI = usAIUpdate, spk0Comb = usAICombat, spk0Coll = usCollision,
                       spk0CP = usCPTick;

        SceCtrlData pad;
        sceCtrlPeekBufferPositive(0, &pad, 1);
        {
            static uint32_t s_padSelFrame = 0;
            for (const PadSelPress& p : g_padSelFrames) if (p.frame == s_padSelFrame) pad.buttons |= p.buttons;
            ++s_padSelFrame;
        }
        KeepAwakeForTests();
        {
            struct AutotestPhaseCtx { decltype(beginSoldierDeath)& beginSoldierDeath_; decltype(camPos)& camPos_; decltype(camYaw)& camYaw_; decltype(camPitch)& camPitch_; decltype(debugCollisionOverlay)& debugCollisionOverlay_; decltype(deltaSec)& deltaSec_; decltype(pad)& pad_; decltype(placed)& placed_; decltype(restartMatch)& restartMatch_; decltype(soldier)& soldier_; decltype(soldierModelIndex)& soldierModelIndex_; decltype(terrainData)& terrainData_; decltype(uniqueModels)& uniqueModels_; };
            AutotestPhaseCtx autotestPhaseCtx{ beginSoldierDeath, camPos, camYaw, camPitch, debugCollisionOverlay, deltaSec, pad, placed, restartMatch, soldier, soldierModelIndex, terrainData, uniqueModels };
            AutotestPhase(autotestPhaseCtx);
        }

        if (IgmFrame(pad.buttons))
        {
            if (g_lsMem) LoadScreenStop();
            vglSwapBuffers(GL_FALSE);
            if (g_lsMem) LoadScreenFree();
            continue;
        }

        static uint32_t uiPrevButtons = 0;
        UiHandleInput(pad.buttons, uiPrevButtons);
        const bool uiOwnsInput = UiIsActive();
        if (uiOwnsInput) g_uiOpenAnimSec += deltaSec;
        if (!UiPausesGame()) TickHeroManager(deltaSec, soldier.team, placed, !soldier.dying);
        if (!UiPausesGame()) GcBonusTick(deltaSec, placed);
        {
            static uint32_t s_heroPrev = 0, s_heroSwallow = 0;
            const uint32_t down = pad.buttons & ~s_heroPrev;
            s_heroPrev = pad.buttons;
            s_heroSwallow &= pad.buttons;
            const int ht = soldier.team;
            const bool promptUp = ht >= 1 && ht < 8 && g_heroTeam[ht].offered && !soldier.dying && !uiOwnsInput && soldierControlMode;
            if (g_campAcceptHeroHandle >= 0 && ht >= 1 && ht < 8 && !soldier.dying && !uiOwnsInput)
            {
                const int want = g_campAcceptHeroHandle;
                g_campAcceptHeroHandle = -1;
                const std::string* hc = HeroClassForTeam(ht);
                if (hc == nullptr)
                    checkpointf("CAMP4 AcceptHero(%d): team %d has no hero class - nothing to accept", want, ht);
                else if (!g_heroTeam[ht].unlocked)
                    checkpointf("CAMP4 AcceptHero(%d): team %d's hero is not unlocked - retail's netHeroNextPlayerID test refuses", want, ht);
                else if (g_playerIsHero)
                    checkpointf("CAMP4 AcceptHero(%d): the player already holds \"%s\" - no unit to vanish", want, hc->c_str());
                else
                {
                    HeroTeamState& h = g_heroTeam[ht];
                    h.offered = false; h.available = false; h.playerDeclined = false;
                    g_campHeroRules.firstUnlocked[ht] = false;
                    g_playerHeroOwned[ht] = true;
                    checkpointf("HEROOWN set team %d: script AcceptHero(0) - ownership survives the hero's death t=%.2f", ht, MissionClockSec());
                    g_playerIsHero = true; g_heroSwapHidden = true; g_playerHeroKillsSpawn = 0; g_heroKillHealHp = 0.0f;
                    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
                    {
                        VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                        if (pv.pilot == -2) pv.pilot = -1;
                        for (int g = 0; g < MAX_GUN_SEATS; ++g) if (pv.gunner[g] == -2) pv.gunner[g] = -1;
                        pv.awake = true; pv.settleSec = 0.0f;
                    }
                    g_playerVehicle = -1; g_playerSeat = 0;
                    soldier.velForward = soldier.velStrafe = 0.0f;
                    UiOpenPostSelect(ht);
                    checkpointf("CAMP4 AcceptHero(%d): \"%s\" is the player's now (T1d NetGame::AcceptHero + InstantVanish) - the spawn screens open, no death event t=%.2f", want, hc->c_str(), MissionClockSec());
                }
            }
            if (!g_spawnSelOldDbg && ht >= 1 && ht < 8 && g_heroTeam[ht].offered && soldier.dying && !g_playerIsHero && !uiOwnsInput)
            {
                HeroTeamState& h = g_heroTeam[ht];
                h.offered = false; h.available = false; h.playerDeclined = false;
                g_playerHeroOwned[ht] = true;
                checkpointf("HEROOWN set team %d: accept on death t=%.2f", ht, MissionClockSec());
                g_playerIsHero = true; g_playerHeroKillsSpawn = 0; g_heroKillHealHp = 0.0f;
                checkpointf("SPAWNSEL hero: the player died inside the offer - accepted (T1p re-bf2-hero-flow §3); the class screen lists \"%s\"",
                            HeroClassForTeam(ht) ? HeroClassForTeam(ht)->c_str() : "?");
            }
            if (promptUp && (down & SCE_CTRL_LEFT))
            {
                HeroTeamState& h = g_heroTeam[ht];
                h.offered = false; h.available = false; h.playerDeclined = false;
                g_playerHeroOwned[ht] = true;
                checkpointf("HEROOWN set team %d: prompt accept t=%.2f", ht, MissionClockSec());
                g_playerIsHero = true; g_heroSwapHidden = true; g_playerHeroKillsSpawn = 0; g_heroKillHealHp = 0.0f;
                if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
                {
                    VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                    if (pv.pilot == -2) pv.pilot = -1;
                    for (int g = 0; g < MAX_GUN_SEATS; ++g) if (pv.gunner[g] == -2) pv.gunner[g] = -1;
                    pv.awake = true; pv.settleSec = 0.0f;
                }
                g_playerVehicle = -1; g_playerSeat = 0;
                soldier.dying = true; soldier.deathAnimTimer = 0.0f; soldier.deathElapsed = 0.0f; soldier.thrown = false;
                soldier.velForward = soldier.velStrafe = 0.0f;
                g_deathCam = DeathCamState(); g_deathCam.active = true; g_deathCam.done = true;
                checkpointf("HEROES the player accepted \"%s\" - to the spawn screens", HeroClassForTeam(ht) ? HeroClassForTeam(ht)->c_str() : "?");
            }
            else if (promptUp && (down & SCE_CTRL_RIGHT))
            {
                g_heroTeam[ht].offered = false; g_heroTeam[ht].playerDeclined = true;
                checkpointf("HEROES the player declined the hero (team %d)", ht);
            }
            if (promptUp) s_heroSwallow |= pad.buttons & (SCE_CTRL_LEFT | SCE_CTRL_RIGHT);
            pad.buttons &= ~s_heroSwallow;
        }
        g_uiSwallowButtons &= pad.buttons;
        uint32_t gameplayButtons = pad.buttons & ~g_uiSwallowButtons;
        if (g_autoTriPress) { gameplayButtons |= SCE_CTRL_TRIANGLE; g_autoTriPress = false; }
        {
            struct UiInputPhaseCtx { decltype(beginSoldierDeath)& beginSoldierDeath_; decltype(camSecCenterY)& camSecCenterY_; decltype(debugCollisionOverlay)& debugCollisionOverlay_; decltype(deltaSec)& deltaSec_; decltype(gameplayButtons)& gameplayButtons_; decltype(placed)& placed_; decltype(restartMatch)& restartMatch_; decltype(soldier)& soldier_; decltype(soldierControlMode)& soldierControlMode_; decltype(soldierModelIndex)& soldierModelIndex_; decltype(soldierTerrainHint)& soldierTerrainHint_; decltype(terrainData)& terrainData_; decltype(uiOwnsInput)& uiOwnsInput_; decltype(uniqueModels)& uniqueModels_; };
            UiInputPhaseCtx uiInputPhaseCtx{ beginSoldierDeath, camSecCenterY, debugCollisionOverlay, deltaSec, gameplayButtons, placed, restartMatch, soldier, soldierControlMode, soldierModelIndex, soldierTerrainHint, terrainData, uiOwnsInput, uniqueModels };
            UiInputPhase(uiInputPhaseCtx);
        }
        uiPrevButtons = pad.buttons;
        LaatSpawnCensus(deltaSec, placed, uniqueModels, terrainData);

        const bool inputBlocked = soldier.dying || uiOwnsInput || soldier.thrown;
        if (!g_axisCalibrated)
        {
            static int calFrames = 0;
            if (++calFrames >= 8)
            {
                g_axisCentreLX = pad.lx; g_axisCentreLY = pad.ly;
                g_axisCentreRX = pad.rx; g_axisCentreRY = pad.ry;
                g_axisCalibrated = true;
                checkpointf("M192 stick calibrated: L(%u,%u) R(%u,%u) - assumed centre was 128",
                    (unsigned)g_axisCentreLX, (unsigned)g_axisCentreLY,
                    (unsigned)g_axisCentreRX, (unsigned)g_axisCentreRY);
            }
        }
        float moveX = inputBlocked ? 0.0f : ReadAxisFrom(pad.lx, g_axisCentreLX);
        float moveY = inputBlocked ? 0.0f : -ReadAxisFrom(pad.ly, g_axisCentreLY);
        static const bool kComboAnimatedMove = true;
        if (kComboAnimatedMove && g_pc.st >= 0 && g_pc.move && !soldier.dying && g_playerVehicle < 0)
        {
            const float rel = AngleDiff(soldier.yaw, soldier.bodyYaw);
            const float f = g_pc.moveFwd / 8.0f, sd = g_pc.moveSide / 8.0f;
            moveY = fmaxf(-1.0f, fminf(1.0f, f * cosf(rel) - sd * sinf(rel)));
            moveX = fmaxf(-1.0f, fminf(1.0f, f * sinf(rel) + sd * cosf(rel)));
        }
        if (g_autoWalk && MissionClockSec() >= g_autoWalkFrom && !inputBlocked && !soldier.dying && g_playerVehicle < 0)
        {
            const float wx = g_autoWalkX - soldier.position.m_X, wz = g_autoWalkZ - soldier.position.m_Z;
            if (wx * wx + wz * wz > 0.25f)
            {
                soldier.yaw = atan2f(-wx, -wz);
                moveX = 0.0f; moveY = 1.0f;
            }
            else { moveX = 0.0f; moveY = 0.0f; }
            static float s_wtT = 0.0f, s_wtClock = 0.0f;
            s_wtT += deltaSec;
            if (s_wtT > 0.5f)
            {
                s_wtT = 0.0f; s_wtClock += 0.5f;
                static float s_lastDist = 1e9f; static bool s_dumped = false;
                if (!s_dumped && s_lastDist - sqrtf(wx * wx + wz * wz) < 0.02f)
                {
                    s_dumped = true;
                    const rsc::CellList itL = g_rscWorld.grid.Cell((int)floorf(soldier.position.m_X / g_rscWorld.cell),
                                                                   (int)floorf(soldier.position.m_Z / g_rscWorld.cell));
                    checkpointf("WALKTO blocked at (%.2f,%.2f,%.2f): cell has %u item(s)", soldier.position.m_X,
                                soldier.position.m_Y, soldier.position.m_Z, itL.empty() ? 0u : (unsigned)itL.size());
                    for (uint32_t id : itL)
                    {
                        if (id & 0xC0000000u) continue;
                        const rsc::V3 a = g_rscWorld.tri[id * 3], c1 = g_rscWorld.tri[id * 3 + 1], c2 = g_rscWorld.tri[id * 3 + 2];
                        const uint32_t ow = id < g_rscTriOwner.size() ? g_rscTriOwner[id] : 0xffffffffu;
                        const char* mn = (ow < placed.size() && placed[ow].modelIndex < uniqueModels.size())
                                       ? uniqueModels[placed[ow].modelIndex].debugName.c_str() : "terrain";
                        checkpointf("  WALKTO tri y %.2f..%.2f x %.1f..%.1f z %.1f..%.1f %s",
                                    fminf(a.y, fminf(c1.y, c2.y)), fmaxf(a.y, fmaxf(c1.y, c2.y)),
                                    fminf(a.x, fminf(c1.x, c2.x)), fmaxf(a.x, fmaxf(c1.x, c2.x)),
                                    fminf(a.z, fminf(c1.z, c2.z)), fmaxf(a.z, fmaxf(c1.z, c2.z)), mn);
                    }
                }
                s_lastDist = sqrtf(wx * wx + wz * wz);
                checkpointf("WALKTO t=%.1f pos=(%.2f,%.2f,%.2f) dist=%.2f vf=%.2f vs=%.2f block=%d dying=%d grounded=%d",
                            s_wtClock, soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z, sqrtf(wx * wx + wz * wz),
                            soldier.velForward, soldier.velStrafe, (int)inputBlocked, (int)soldier.dying, (int)soldier.grounded);
            }
        }
        int ctrlMode = g_playerIsHero ? CTRL_MODE_JEDI : CTRL_MODE_SOLDIER;
        if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
        {
            const VehicleState& cv = g_vehicles[(size_t)g_playerVehicle];
            auto cd = g_vehicleClassDefs.find(cv.cls);
            ctrlMode = (cv.isTurret || g_playerSeat > 0) ? CTRL_MODE_TURRET
                     : (cd != g_vehicleClassDefs.end() && cd->second.IsFlyer()) ? CTRL_MODE_FLYER : CTRL_MODE_VEHICLE;
        }
        float lookX = 0.0f, lookY = 0.0f;
        if (!inputBlocked)
        {
            if (ctrlMode == CTRL_MODE_SOLDIER || ctrlMode == CTRL_MODE_JEDI || ctrlMode == CTRL_MODE_TURRET)
                PlayerLookStick(pad.rx, pad.ry, g_axisCentreRX, g_axisCentreRY, ctrlMode, lookX, lookY);
            else
            {
                lookX = -ReadAxisFrom(pad.rx, g_axisCentreRX);
                lookY = -ReadAxisFrom(pad.ry, g_axisCentreRY);
                if (!g_lookOldRule)
                {
                    float& turnAx = (ctrlMode == CTRL_MODE_FLYER) ? moveX : lookX;
                    float& pitchAx = (ctrlMode == CTRL_MODE_FLYER) ? moveY : lookY;
                    turnAx = RetailLookSensitivity(turnAx, g_optLookScaleX[ctrlMode]);
                    pitchAx = RetailLookSensitivity(pitchAx, g_optLookScaleY[ctrlMode]);
                    if (g_optFlipY[ctrlMode] != kRetailFlipY[ctrlMode]) pitchAx = -pitchAx;
                }
            }
        }
        {
            static int s_rampMode = -1, s_rampVeh = -2, s_rampSeat = -1;
            if (ctrlMode != s_rampMode || g_playerVehicle != s_rampVeh || g_playerSeat != s_rampSeat || soldier.dying)
                g_lookBuildup = 0.0f;
            s_rampMode = ctrlMode; s_rampVeh = g_playerVehicle; s_rampSeat = g_playerSeat;
            if (!soldier.dying) UpdateLookBuildup(lookX, lookY, deltaSec);
        }

        {
            static float rsAcc = 0.0f;
            static int   rsFrames = 0, rsPastDead = 0;
            static uint8_t rsMinY = 255, rsMaxY = 0, rsMinX = 255, rsMaxX = 0;
            rsAcc += deltaSec;
            rsFrames++;
            if (pad.ry < rsMinY) rsMinY = pad.ry;
            if (pad.ry > rsMaxY) rsMaxY = pad.ry;
            if (pad.rx < rsMinX) rsMinX = pad.rx;
            if (pad.rx > rsMaxX) rsMaxX = pad.rx;
            if (fabsf(ReadAxisFrom(pad.ry, g_axisCentreRY)) > 0.0f) rsPastDead++;
            if (rsAcc >= 1.0f)
            {
                if (kDiagVerbose) checkpointf("M191 rstick: rawX=%u rawY=%u (centre 128) | 1s window: Xmin=%u Xmax=%u Ymin=%u Ymax=%u | pastDeadzoneY=%d/%d | pitch=%+.3f",
                    (unsigned)pad.rx, (unsigned)pad.ry,
                    (unsigned)rsMinX, (unsigned)rsMaxX, (unsigned)rsMinY, (unsigned)rsMaxY,
                    rsPastDead, rsFrames, soldier.pitch);
                rsAcc = 0.0f; rsFrames = 0; rsPastDead = 0;
                rsMinY = rsMinX = 255; rsMaxY = rsMaxX = 0;
            }
        }

        static bool reloadWasDownLastFrame = false;
        const bool selectDownNow = (pad.buttons & SCE_CTRL_SELECT) != 0;
        const bool bbCombo = (pad.buttons & SCE_CTRL_LTRIGGER) && (pad.buttons & SCE_CTRL_RTRIGGER);
        if (selectDownNow && !selectWasDownLastFrame && !uiOwnsInput)
        {
            if (bbCombo) BlackBoxDump(placed, soldier.position, soldier.yaw, g_bbMatchSec, "button");
            else if (!g_missionOver)
            {
                g_largeMapOn = !g_largeMapOn;
                checkpointf("LARGEMAP %s", g_largeMapOn ? "opened" : "closed");
            }
        }
        selectWasDownLastFrame = selectDownNow;
        LMProbeTick(MissionClockSec());
        {
            const float bbPrev = g_bbMatchSec;
            g_bbMatchSec += deltaSec;
            if (g_bbTraceLeft > 0.0f) g_bbTraceLeft -= deltaSec;
            for (float at : g_bbAtSec) if (bbPrev < at && g_bbMatchSec >= at) BlackBoxDump(placed, soldier.position, soldier.yaw, g_bbMatchSec, "autotest");
            if (g_ptrackDbg && (int)(bbPrev * 4.0f) != (int)(g_bbMatchSec * 4.0f))
            {
                static FILE* s_pt = nullptr;
                if (s_pt == nullptr && (s_pt = fopen("ux0:data/swbf2/ptrack.csv", "w")) != nullptr)
                    fprintf(s_pt, "row,id,gen,t,x,y,z,team,cls,a,b,c,d,e,f,g,h,i,j\n");
                if (s_pt)
                {
                    for (size_t i = 0; i < g_aiUnits.size(); ++i)
                    {
                        const AIUnitState& a = g_aiUnits[i];
                        if (a.life != AI_LIFE_ALIVE || a.placedIndex >= placed.size()) continue;
                        const PlacedInstance& q = placed[a.placedIndex];
                        fprintf(s_pt, "S,%u,%u,%.3f,%.2f,%.2f,%.2f,%d,-,%d,%d,%d,%.1f,%d,%d,%u\n", (unsigned)i, (unsigned)a.lifeGen, g_bbMatchSec,
                            q.position.m_X, q.position.m_Y, q.position.m_Z, q.team, q.inVehicle ? a.vehicle : -1, a.vehicleSeat, (int)a.why, a.goalD,
                            a.vehicleClaim, (a.rwActive ? 1 : 0) | (!a.navPath.empty() ? 2 : 0) | ((!a.navPath.empty() && a.navPathIndex >= a.navPath.size()) ? 4 : 0) | (a.flyer ? 8 : 0),
                            (unsigned)a.rnStuck);
                    }
                    for (size_t i = 0; i < g_vehicles.size(); ++i)
                    {
                        const VehicleState& v = g_vehicles[i];
                        if (!v.alive || v.isTurret || v.isRemoteTerminal || v.placedIndex >= placed.size()) continue;
                        const Vector3& vpos = placed[v.placedIndex].position;
                        const AIUnitState* drv = (v.pilot >= 0 && (size_t)v.pilot < g_aiUnits.size()) ? &g_aiUnits[(size_t)v.pilot] : nullptr;
                        float cpD = -1.0f;
                        if (drv && drv->vehPathCp >= 0 && (size_t)drv->vehPathCp < g_commandPosts.size())
                        { const Vector3& c = g_commandPosts[(size_t)drv->vehPathCp].position; cpD = sqrtf((c.m_X - vpos.m_X) * (c.m_X - vpos.m_X) + (c.m_Z - vpos.m_Z) * (c.m_Z - vpos.m_Z)); }
                        const CommandPostState* gcpP = (drv && drv->vehPathCp >= 0 && (size_t)drv->vehPathCp < g_commandPosts.size())
                                                       ? &g_commandPosts[(size_t)drv->vehPathCp] : nullptr;
                        const int inReg = (gcpP && gcpP->hasCaptureRegion && PointInRegion(gcpP->captureRegionPos, gcpP->captureRegionRot,
                                                                                           gcpP->captureRegionSize, gcpP->captureRegionType, vpos)) ? 1 : 0;
                        float goalXZ = -1.0f;
                        if (gcpP)
                        { const Vector3& c = gcpP->hasCaptureRegion ? gcpP->captureRegionPos : gcpP->position;
                          goalXZ = sqrtf((c.m_X - vpos.m_X) * (c.m_X - vpos.m_X) + (c.m_Z - vpos.m_Z) * (c.m_Z - vpos.m_Z)); }
                        fprintf(s_pt, "V,%u,0,%.3f,%.2f,%.2f,%.2f,%d,%s,%d,%d,%d,%.1f,%d,%d,%d,%s,%d,%.1f\n", (unsigned)i, g_bbMatchSec, vpos.m_X, vpos.m_Y, vpos.m_Z, v.team, v.cls.c_str(),
                            v.pilot, (int)(v.throttleIn * 100.0f), v.aiHolding ? 1 : 0, cpD, v.flyState,
                            drv ? ((drv->vehReverseSec > 0.0f ? 1 : 0) | (drv->vehAvoidSec > 0.0f ? 2 : 0) | (!drv->vehPath.empty() ? 4 : 0)) : 0, drv ? drv->vehPathCp : -1,
                            gcpP ? gcpP->name.c_str() : "-", inReg, goalXZ);
                    }
                    fflush(s_pt);
                }
            }
            if (g_bbSamples && (int)(bbPrev * 4.0f) != (int)(g_bbMatchSec * 4.0f))
            {
                static FILE* s_smp = nullptr;
                if (s_smp == nullptr && (s_smp = fopen("ux0:data/swbf2/samples.csv", "w")) != nullptr)
                    fprintf(s_smp, "human,unit,gen,t,x,y,z,team,veh,target,goal_cp,cp,steer,slide,hold,beh,player_dmg,shots,hits,targeters,hp\n");
                if (s_smp)
                {
                    for (size_t i = 0; i < g_aiUnits.size(); ++i)
                    {
                        const AIUnitState& a = g_aiUnits[i];
                        if (a.life != AI_LIFE_ALIVE || a.placedIndex >= placed.size()) continue;
                        const PlacedInstance& q = placed[a.placedIndex];
                        const bool hold = a.why >= 6 && a.why <= 10;
                        const char* beh = a.why == 8 ? "capture" : a.targetIsDefend ? "guard" : q.inVehicle ? "ride" : "move";
                        fprintf(s_smp, "0,%u,%u,%.3f,%.3f,%.3f,%.3f,%d,%d,%d,%d,%d,%s,%d,%d,%s,,,,,%.1f\n", (unsigned)i, (unsigned)a.lifeGen, g_bbMatchSec,
                            q.position.m_X, q.position.m_Y, q.position.m_Z, q.team, q.inVehicle ? 0 : -1, a.haveCachedTarget ? 1 : -1,
                            a.cachedTargetCpIndex, a.cachedTargetCpIndex, a.sideStep ? "side" : a.rwActive ? "random" : a.hintKind == 1 ? (a.hintAt ? "snipe@" : "snipe") : a.hintKind == 2 ? (a.hintAt ? "cover@" : "cover") : (a.apArrived && a.apTested) ? "wander" : a.cmMode == 3 ? "circle" : "follow", (int)a.sideStep, (int)hold, beh, a.health);
                    }
                    if (!soldier.dying && !UiSpawnFlowActive())
                    {
                        int targeters = 0;
                        for (const AIUnitState& a : g_aiUnits) if (a.life == AI_LIFE_ALIVE && a.haveCachedTarget && a.cachedTargetIsPlayer) ++targeters;
                        fprintf(s_smp, "1,999,0,%.3f,%.3f,%.3f,%.3f,%d,%d,-1,-1,-1,follow,0,0,move,%.2f,%u,%u,%d,%.1f\n", g_bbMatchSec,
                            soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z, soldier.team, g_playerVehicle >= 0 ? 0 : -1, g_pinDmgAcc,
                            (unsigned)g_smpShotsAtPlayer, (unsigned)g_smpHitsOnPlayer, targeters, soldier.health);
                    }
                    g_pinDmgAcc = 0.0f; g_smpShotsAtPlayer = g_smpHitsOnPlayer = 0;
                    fflush(s_smp);
                }
            }
        }

        const bool startDownNow = (pad.buttons & SCE_CTRL_START) != 0;
        if (startDownNow && !startWasDownLastFrame && !uiOwnsInput)
        {
            UiOpenPauseMenu();
        }
        startWasDownLastFrame = startDownNow;

        BoneWorldTransform hpWeaponsTransform;
        bool hpWeaponsFound = false;

        const uint64_t soldierT0 = sceKernelGetProcessTimeWide();
        Vector3 vehCamHullPos(0.0f, 0.0f, 0.0f);
        {
            static bool triPrev = false;
            const bool triNow = (gameplayButtons & SCE_CTRL_TRIANGLE) != 0;
            const bool triPressed = triNow && !triPrev && !uiOwnsInput && !soldier.dying && soldierControlMode;
            triPrev = triNow;
            const int vehBeforeTri = g_playerVehicle;
            bool playerMayEnter = true;
            { auto lit = g_unitClassLoadout.find(soldier.loadoutClass); if (lit != g_unitClassLoadout.end() && lit->second.noEnterVehicles) playerMayEnter = false; }
            if (triPressed && g_playerVehicle < 0)
                checkpointf("M434 board: TRIANGLE (mayEnter %d, %u vehicle(s))", (int)playerMayEnter, (unsigned)g_vehicles.size());
            if (triPressed && g_playerVehicle < 0 && playerMayEnter)
            {
                int best = -1; float bestD = 1e9f;
                for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
                {
                    const VehicleState& v = g_vehicles[vi];
                    const bool friendlyAi = v.pilot >= 0 && (size_t)v.pilot < g_aiUnits.size() && v.team == soldier.team;
                    auto gdit = g_vehicleClassDefs.find(v.cls);
                    const bool gunnerFree = gdit != g_vehicleClassDefs.end() && FirstFreeGunSeat(v, gdit->second) > 0
                                            && (v.pilot == -1 || v.team == soldier.team);
                    if (!v.alive || (v.pilot != -1 && !friendlyAi && !gunnerFree) || v.placedIndex >= placed.size()) continue;
                    if (v.isTurret)
                    {
                        const bool friendlyGunner = v.gunner[0] >= 0 && (size_t)v.gunner[0] < g_aiUnits.size() && v.team == soldier.team;
                        if (!gunnerFree && !friendlyGunner) continue;
                    }
                    auto dit = g_vehicleClassDefs.find(v.cls);
                    if (dit == g_vehicleClassDefs.end()) continue;
                    const float dd = VehicleBoardingGap(vi, soldier.position, uniqueModels, placed);
                    if (dd <= 1.5f && dd < bestD) { best = (int)vi; bestD = dd; }
                }
                checkpointf("M434 board: best=%d gap=%.2f player at (%.1f,%.1f,%.1f)", best, bestD,
                            soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z);
                if (best >= 0)
                {
                    VehicleState& v = g_vehicles[(size_t)best];
                    if (v.isRemoteTerminal)
                    {
                        if (v.remoteGun < 0 || (size_t)v.remoteGun >= g_vehicles.size() || !g_vehicles[(size_t)v.remoteGun].alive)
                        {
                            checkpointf("SPACEROOM remote terminal \"%s\": no usable remote gun (%d) - cannot man it",
                                        placed[v.placedIndex].instName.c_str(), v.remoteGun);
                        }
                        else
                        {
                            VehicleState& gv = g_vehicles[(size_t)v.remoteGun];
                            auto gdt = g_vehicleClassDefs.find(gv.cls);
                            if (gdt == g_vehicleClassDefs.end() || gdt->second.gunSeats.empty())
                            {
                                checkpointf("SPACEROOM remote terminal \"%s\": gun \"%s\" has no seat",
                                            placed[v.placedIndex].instName.c_str(), gv.cls.c_str());
                            }
                            else
                            {
                                v.pilot = -2; v.awake = true;
                                gv.team = soldier.team; gv.autoTurret = false; gv.awake = true;
                                gv.gunner[0] = -2;
                                g_playerRemoteTerminal = best;
                                g_playerVehicle = v.remoteGun; g_playerSeat = 1;
                                soldier.zoomed = false; soldier.zoomFactor = 1.0f;
                                soldier.velForward = soldier.velStrafe = 0.0f; soldier.jetting = false;
                                checkpointf("SPACEROOM player ENTERED remote terminal \"%s\" -> gun \"%s\" (#%d) as GUNNER (team %d)",
                                            placed[v.placedIndex].instName.c_str(), gv.cls.c_str(), v.remoteGun, soldier.team);
                            }
                        }
                    }
                    else
                    {
                    auto sdit = g_vehicleClassDefs.find(v.cls);
                    const int freeGun = (sdit != g_vehicleClassDefs.end()) ? FirstFreeGunSeat(v, sdit->second) : 0;
                    g_playerSeat = 0;
                    static int s_seatOld = -1;
                    if (s_seatOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_seatOld = strstr(ab, "seatretailold") ? 1 : 0; }
                    if (v.pilot != -1 && freeGun > 0 && (s_seatOld || v.pilot < 0 || (size_t)v.pilot >= g_aiUnits.size())) g_playerSeat = freeGun;
                    else if (!s_seatOld && !v.isTurret && v.pilot >= 0 && (size_t)v.pilot < g_aiUnits.size() && freeGun > 0)
                    {
                        AIUnitState& oau = g_aiUnits[(size_t)v.pilot];
                        oau.vehicleSeat = freeGun; oau.vehPath.clear(); oau.vehPathCp = -1;
                        v.gunner[freeGun - 1] = v.pilot;
                        checkpointf("SEATRETAIL player takes the wheel of vehicle #%d; AI unit %d cycles to gun seat %d", best, v.pilot, freeGun);
                        v.pilot = -1;
                    }
                    if (v.isTurret && freeGun > 0) g_playerSeat = freeGun;
                    if (v.isTurret && freeGun == 0 && v.gunner[0] >= 0 && (size_t)v.gunner[0] < g_aiUnits.size())
                    {
                        AIUnitState& gau = g_aiUnits[(size_t)v.gunner[0]];
                        gau.vehicle = -1; gau.vehicleSeat = 0; gau.vehicleThinkSec = 15.0f;
                        if (gau.placedIndex < placed.size()) { placed[gau.placedIndex].inVehicle = false; placed[gau.placedIndex].riderVisible = false; placed[gau.placedIndex].riderExposed = false; }
                        checkpointf("M474 AI unit %d hands turret #%d to the player", v.gunner[0], best);
                        v.gunner[0] = -1;
                        g_playerSeat = 1;
                    }
                    if (g_playerSeat >= 1)
                    {
                        v.gunner[g_playerSeat - 1] = -2; v.awake = true;
                        if (v.team != soldier.team) v.team = soldier.team;
                        g_playerVehicle = best;
                        soldier.zoomed = false; soldier.zoomFactor = 1.0f;
                        soldier.velForward = soldier.velStrafe = 0.0f; soldier.jetting = false;
                        checkpointf("M441 player ENTERED vehicle #%d \"%s\" as GUNNER (seat %d)", best, v.cls.c_str(), g_playerSeat);
                    }
                    else
                    {
                    if (v.pilot >= 0 && (size_t)v.pilot < g_aiUnits.size())
                    {
                        AIUnitState& oau = g_aiUnits[(size_t)v.pilot];
                        oau.vehicle = -1; oau.vehicleThinkSec = 15.0f; oau.vehPath.clear();
                        if (oau.placedIndex < placed.size())
                        {
                            const Vector3 rgt = GetRight(v.yaw);
                            const float side = g_vehicleClassDefs[v.cls].hullRadius + 1.0f;
                            PlacedInstance& opi = placed[oau.placedIndex];
                            opi.inVehicle = false; opi.riderVisible = false; opi.riderExposed = false;
                            opi.position = Vector3(opi.position.m_X + rgt.m_X * side, opi.position.m_Y, opi.position.m_Z + rgt.m_Z * side);
                        }
                        checkpointf("M440 player took vehicle #%d from friendly AI unit %d", best, v.pilot);
                    }
                    v.pilot = -2; v.awake = true; v.decaying = false; v.enemyIdleSec = 0.0f;
                    if (v.team != soldier.team) checkpointf("M434 player took an enemy \"%s\"", v.cls.c_str());
                    v.team = soldier.team;
                    g_playerVehicle = best;
                    soldier.zoomed = false; soldier.zoomFactor = 1.0f;
                    soldier.velForward = soldier.velStrafe = 0.0f; soldier.jetting = false;
                    checkpointf("M434 player ENTERED vehicle #%d \"%s\" (%.1fm from its hull)", best, v.cls.c_str(), bestD);
                    }
                    }
                }
            }
            else if (triPressed && g_playerVehicle >= 0)
            {
                if (g_playerRemoteTerminal >= 0)
                {
                    if ((size_t)g_playerRemoteTerminal < g_vehicles.size())
                    {
                        VehicleState& term = g_vehicles[(size_t)g_playerRemoteTerminal];
                        if (term.pilot == -2) term.pilot = -1;
                        term.awake = true;
                        if (term.remoteGun >= 0 && (size_t)term.remoteGun < g_vehicles.size())
                        {
                            VehicleState& gv = g_vehicles[(size_t)term.remoteGun];
                            if (gv.gunner[0] == -2) gv.gunner[0] = -1;
                            gv.team = 0; gv.awake = true;
                        }
                        const Vector3 chairPos = (term.placedIndex < placed.size()) ? placed[term.placedIndex].position : soldier.position;
                        if (g_chairExitOldDbg)
                        {
                            checkpointf("SPACEROOM player LEFT remote terminal \"%s\" (gun #%d) at the chair",
                                        placed[term.placedIndex].instName.c_str(), term.remoteGun);
                        }
                        else
                        {
                            auto tdit = g_vehicleClassDefs.find(term.cls);
                            const float chairR = (tdit != g_vehicleClassDefs.end()) ? tdit->second.hullRadius : 2.0f;
                            Vector3 collC = chairPos; float collR = chairR;
                            VehicleExitSphere(term, placed, uniqueModels, collC, collR);
                            if (collR <= 0.0f) { collC = chairPos; collR = chairR; }
                            const ExitSpot es = RetailExitSpot(chairPos, term.yaw, collC, collR,
                                                              ClassCollisionRootScale(soldier.loadoutClass),
                                                              terrainData, uniqueModels, placed, term.placedIndex);
                            soldier.position = es.pos;
                            float gy = es.pos.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
                            if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, es.pos.m_X, chairPos.m_Y + 2.0f, es.pos.m_Z, hint, gy, gn))
                                soldier.position.m_Y = gy;
                            ResetSoldierTransientState(soldier);
                            soldier.yaw = term.yaw; soldier.pitch = 0.0f;
                            const Vector3 sp = soldier.position;
                            const float d = sqrtf((sp.m_X - chairPos.m_X) * (sp.m_X - chairPos.m_X) +
                                                  (sp.m_Y - chairPos.m_Y) * (sp.m_Y - chairPos.m_Y) +
                                                  (sp.m_Z - chairPos.m_Z) * (sp.m_Z - chairPos.m_Z));
                            checkpointf("TURRETEXIT player LEFT remote terminal \"%s\" (gun #%d): chair (%.2f,%.2f,%.2f) exit (%.2f,%.2f,%.2f) d=%.2f m cand %d floor %d (T1d ExitVehicle(bForce,bEject) ring on mCharacter->mVehicle = the chair)",
                                        placed[term.placedIndex].instName.c_str(), term.remoteGun,
                                        chairPos.m_X, chairPos.m_Y, chairPos.m_Z, sp.m_X, sp.m_Y, sp.m_Z, d, es.cand, (int)es.ground);
                        }
                    }
                    g_playerRemoteTerminal = -1;
                    g_playerVehicle = -1;
                    g_playerSeat = 0;
                }
                else
                {
                VehicleState& v = g_vehicles[(size_t)g_playerVehicle];
                auto dit = g_vehicleClassDefs.find(v.cls);
                const float side = (dit != g_vehicleClassDefs.end()) ? dit->second.hullRadius + 1.0f : 3.0f;
                const Vector3 vp = placed[v.placedIndex].position;
                const bool isFlyer = (dit != g_vehicleClassDefs.end()) && dit->second.IsFlyer();
                if (isFlyer && v.flyState != 0 && !g_exitAnywhereDbg)
                {
                    checkpointf("SPACEEXIT \"%s\": exit refused, flyer state %d (not LANDED; T1d EntityFlyer::Update)", v.cls.c_str(), v.flyState);
                }
                else
                {
                Vector3 out;
                int exitCand = -1;
                if (g_exitOldDbg)
                    out = ExitSpotOld(vp, v.yaw, side, terrainData, uniqueModels, placed, v.cls.c_str());
                else
                {
                    const float hullR = (dit != g_vehicleClassDefs.end()) ? dit->second.hullRadius : 2.0f;
                    Vector3 collC = vp; float collR = hullR;
                    if (isFlyer && !g_exitHullDbg)
                    {
                        VehicleExitSphere(v, placed, uniqueModels, collC, collR);
                        if (collR <= 0.0f) { collC = vp; collR = hullR; }
                    }
                    const ExitSpot es = RetailExitSpot(vp, v.yaw, collC, collR, ClassCollisionRootScale(soldier.loadoutClass), terrainData, uniqueModels, placed, v.placedIndex);
                    out = es.pos; exitCand = es.cand;
                    if (g_exitGeoDbg)
                        checkpointf("SPACEEXIT sphere \"%s\" (flyer %d state %d): centre (%.1f,%.1f,%.1f) radius %.2f (class hullRadius %.2f) -> cand %d",
                                    v.cls.c_str(), (int)isFlyer, v.flyState, collC.m_X, collC.m_Y, collC.m_Z, collR, hullR, exitCand);
                }
                float gy = out.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f); uint32_t hint = 0;
                if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, out.m_X, vp.m_Y + 2.0f, out.m_Z, hint, gy, gn)) out.m_Y = gy;
                if (g_exitGeoDbg)
                    checkpointf("EXITGEO exit \"%s\" from (%.1f,%.1f,%.1f) yaw %.0f: cand %d at (%.2f,%.2f,%.2f), wall overlap %.2f",
                                v.cls.c_str(), vp.m_X, vp.m_Y, vp.m_Z, v.yaw * 57.2958f, exitCand,
                                out.m_X, out.m_Y, out.m_Z, StaticOverlapAt(out, ClassCollisionRootScale(soldier.loadoutClass), false));
                soldier.position = out;
                ResetSoldierTransientState(soldier);
                soldier.yaw = v.yaw; soldier.pitch = 0.0f;
                if (v.pilot == -2) v.pilot = -1;
                for (int g = 0; g < MAX_GUN_SEATS; ++g) if (v.gunner[g] == -2) v.gunner[g] = -1;
                v.awake = true; v.settleSec = 0.0f;
                if (!g_aiBoardOldDbg)
                {
                    v.holdForPlayerUntil = g_aiClock + 30.0f;
                    checkpointf("AIBOARD player LEFT \"%s\": held for the player until t=%.1f (30 s, T1d ReserveForPlayer)",
                                v.cls.c_str(), v.holdForPlayerUntil);
                }
                checkpointf("M434 player LEFT vehicle #%d \"%s\" at (%.1f,%.1f,%.1f)", g_playerVehicle, v.cls.c_str(), out.m_X, out.m_Y, out.m_Z);
                g_playerVehicle = -1;
                }
                }
            }
            if (vehBeforeTri < 0 && g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()
                && g_vehicles[(size_t)g_playerVehicle].placedIndex < placed.size())
                CampFireEnterVehicle(g_playerSoldierForScripts, placed[g_vehicles[(size_t)g_playerVehicle].placedIndex].instName);
            else if (triPressed && vehBeforeTri < 0 && g_playerVehicle < 0 && !g_playerIsHero && !UiIsActive())
            {
                const Vector3 eyeDir = GetForward(soldier.yaw, soldier.pitch);
                const Vector3 me(soldier.position.m_X, soldier.position.m_Y + 1.0f, soldier.position.m_Z);
                int post = -1;
                for (size_t ci = 0; ci < g_commandPosts.size() && post < 0; ++ci)
                {
                    const CommandPostState& cp = g_commandPosts[ci];
                    if (cp.team != soldier.team || !cp.hasCaptureRegion) continue;
                    if (!PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, soldier.position)) continue;
                    const float dx = cp.position.m_X - me.m_X, dy = cp.position.m_Y + 1.0f - me.m_Y, dz = cp.position.m_Z - me.m_Z;
                    const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (d > 0.0001f && (eyeDir.m_X * dx + eyeDir.m_Y * dy + eyeDir.m_Z * dz) / d > 0.15f) post = (int)ci;
                }
                static int s_crOld = -1;
                if (s_crOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_crOld = strstr(ab, "classradiusold") ? 1 : 0; }
                for (size_t ci = 0; ci < g_commandPosts.size() && post < 0 && !s_crOld; ++ci)
                {
                    const CommandPostState& cp = g_commandPosts[ci];
                    if (cp.team != soldier.team) continue;
                    const float dx = cp.position.m_X - soldier.position.m_X, dy = cp.position.m_Y - soldier.position.m_Y, dz = cp.position.m_Z - soldier.position.m_Z;
                    const float d = sqrtf(dx * dx + dy * dy + dz * dz);
                    if (d > 0.0001f && d < 5.0f && (eyeDir.m_X * dx + eyeDir.m_Y * dy + eyeDir.m_Z * dz) / d > 0.15f) post = (int)ci;
                }
                if (post >= 0)
                {
                    g_changeClassInPlace = true;
                    checkpointf("CHANGECLASS at post \"%s\": the class list opens (in place)", g_commandPosts[(size_t)post].name.c_str());
                    UiOpenUnitSelect(soldier.team);
                }
            }
        }
        if (g_playerVehicleKilled)
        {
            g_playerVehicleKilled = false;
            g_playerVehicle = -1;
            g_playerRemoteTerminal = -1;
            if (!soldier.dying) g_playerBlastDamagePending += 1.0e6f;
        }
        if (g_tmgr.active && (g_playerVehicle < 0 || g_playerSeat != 0)) TmgrClear();
        if (g_playerPilotDeleted)
        {
            if (!soldier.dying && g_playerBlastDamagePending <= 0.0f) g_playerPilotDeleted = false;
            else { soldier.position = g_playerPilotDeletedAt; soldier.velForward = soldier.velStrafe = 0.0f; soldier.thrown = false; }
        }
        float rdMoveX = moveX, rdMoveY = moveY, rdLookX = lookX, rdLookY = lookY;
        uint32_t rdButtons = gameplayButtons;
        const uint32_t rdPadButtons = pad.buttons;
        const bool remoteFlying = soldierControlMode && (g_remoteDroid.active || g_guided.active) && g_playerVehicle < 0;
        g_padPlayerPos = soldier.position; g_padPlayerOnFoot = soldierControlMode && g_playerVehicle < 0 && !soldier.dying;
        if (remoteFlying) { moveX = moveY = lookX = lookY = 0.0f; gameplayButtons = 0; pad.buttons = 0; }
        if (!(soldierControlMode && g_playerVehicle >= 0)) g_camRoll = 0.0f;
        g_vehCamDroveVeh = -1;
        if (soldierControlMode && g_playerVehicle >= 0)
        {
            struct UpdatePlayerVehiclePhaseCtx { decltype(camPitch)& camPitch_; decltype(camPos)& camPos_; decltype(camYaw)& camYaw_; decltype(deltaSec)& deltaSec_; decltype(gameplayButtons)& gameplayButtons_; decltype(lookX)& lookX_; decltype(lookY)& lookY_; decltype(moveX)& moveX_; decltype(moveY)& moveY_; decltype(placed)& placed_; decltype(soldier)& soldier_; decltype(terrainData)& terrainData_; decltype(tickOfficerEffects)& tickOfficerEffects_; decltype(uniqueModels)& uniqueModels_; decltype(vehCamHullPos)& vehCamHullPos_; };
            UpdatePlayerVehiclePhaseCtx updatePlayerVehiclePhaseCtx{ camPitch, camPos, camYaw, deltaSec, gameplayButtons, lookX, lookY, moveX, moveY, placed, soldier, terrainData, tickOfficerEffects, uniqueModels, vehCamHullPos };
            UpdatePlayerVehiclePhase(updatePlayerVehiclePhaseCtx);
        }
        else if (soldierControlMode)
        {
            struct UpdatePlayerOnFootPhaseCtx { decltype(ANIM_FPS)& ANIM_FPS_; decltype(PITCH_LIMIT)& PITCH_LIMIT_; decltype(PlayerRepairShot)& PlayerRepairShot_; decltype(animResetCountWindow)& animResetCountWindow_; decltype(applySoldierDamage)& applySoldierDamage_; decltype(camPitch)& camPitch_; decltype(camPos)& camPos_; decltype(camSecBack)& camSecBack_; decltype(camSecCenterY)& camSecCenterY_; decltype(camSecHeight)& camSecHeight_; decltype(camSecLateral)& camSecLateral_; decltype(camSecTilt)& camSecTilt_; decltype(camYaw)& camYaw_; decltype(crouchWasDownLastFrame)& crouchWasDownLastFrame_; decltype(deltaSec)& deltaSec_; decltype(gameplayButtons)& gameplayButtons_; decltype(hpWeaponsFound)& hpWeaponsFound_; decltype(hpWeaponsTransform)& hpWeaponsTransform_; decltype(inputBlocked)& inputBlocked_; decltype(jumpWasDownLastFrame)& jumpWasDownLastFrame_; decltype(lastCurrentAnim)& lastCurrentAnim_; decltype(lastTargetFrame)& lastTargetFrame_; decltype(lastWalkValue)& lastWalkValue_; decltype(lastWantAnim)& lastWantAnim_; decltype(lookX)& lookX_; decltype(lookY)& lookY_; decltype(moveX)& moveX_; decltype(moveY)& moveY_; decltype(pad)& pad_; decltype(placed)& placed_; decltype(reloadWasDownLastFrame)& reloadWasDownLastFrame_; decltype(soldier)& soldier_; decltype(soldierBlendedBones)& soldierBlendedBones_; decltype(soldierLayer1BlendedBones)& soldierLayer1BlendedBones_; decltype(soldierModelIndex)& soldierModelIndex_; decltype(soldierTerrainHint)& soldierTerrainHint_; decltype(startPlayerReload)& startPlayerReload_; decltype(terrainData)& terrainData_; decltype(tickOfficerEffects)& tickOfficerEffects_; decltype(uiOwnsInput)& uiOwnsInput_; decltype(uniqueModels)& uniqueModels_; decltype(usCollision)& usCollision_; decltype(usSoldAnim)& usSoldAnim_; decltype(usSoldColl)& usSoldColl_; decltype(usSoldFire)& usSoldFire_; };
            UpdatePlayerOnFootPhaseCtx updatePlayerOnFootPhaseCtx{ ANIM_FPS, PITCH_LIMIT, PlayerRepairShot, animResetCountWindow, applySoldierDamage, camPitch, camPos, camSecBack, camSecCenterY, camSecHeight, camSecLateral, camSecTilt, camYaw, crouchWasDownLastFrame, deltaSec, gameplayButtons, hpWeaponsFound, hpWeaponsTransform, inputBlocked, jumpWasDownLastFrame, lastCurrentAnim, lastTargetFrame, lastWalkValue, lastWantAnim, lookX, lookY, moveX, moveY, pad, placed, reloadWasDownLastFrame, soldier, soldierBlendedBones, soldierLayer1BlendedBones, soldierModelIndex, soldierTerrainHint, startPlayerReload, terrainData, tickOfficerEffects, uiOwnsInput, uniqueModels, usCollision, usSoldAnim, usSoldColl, usSoldFire };
            UpdatePlayerOnFootPhase(updatePlayerOnFootPhaseCtx);
            if (remoteFlying)
            {
                moveX = rdMoveX; moveY = rdMoveY; lookX = rdLookX; lookY = rdLookY; gameplayButtons = rdButtons; pad.buttons = rdPadButtons;
                if (g_guided.active)
                    UpdateGuidedRocket(UiPausesGame() ? 0.0f : deltaSec, rdMoveX, rdMoveY, rdLookX, rdLookY, rdPadButtons, soldier.dying,
                                       terrainData, uniqueModels, placed, camPos, camYaw, camPitch);
                else
                UpdateRemoteDroid(deltaSec, rdMoveX, rdMoveY, rdLookX, rdLookY, rdButtons, soldier.dying,
                                  terrainData, uniqueModels, placed, camPos, camYaw, camPitch);
            }
        }
        else
        {
            camYaw += lookX * TURN_SPEED;
            camPitch += lookY * TURN_SPEED;
            if (camPitch > PITCH_LIMIT) camPitch = PITCH_LIMIT;
            if (camPitch < -PITCH_LIMIT) camPitch = -PITCH_LIMIT;

            const Vector3 fwd = GetForward(camYaw, camPitch);
            const Vector3 rgt = GetRight(camYaw);
            camPos.m_X += (fwd.m_X * moveY + rgt.m_X * moveX) * MOVE_SPEED;
            camPos.m_Y += (fwd.m_Y * moveY + rgt.m_Y * moveX) * MOVE_SPEED;
            camPos.m_Z += (fwd.m_Z * moveY + rgt.m_Z * moveX) * MOVE_SPEED;
            if (pad.buttons & SCE_CTRL_LTRIGGER) camPos.m_Y -= MOVE_SPEED;
            if (pad.buttons & SCE_CTRL_RTRIGGER) camPos.m_Y += MOVE_SPEED;
        }

        if (soldier.dying && g_playerVehicle < 0 && !UiSpawnFlowActive())
        {
            DeathCamState& dc = g_deathCam;
            const float dt = UiPausesGame() ? 0.0f : deltaSec;
            if (!dc.active)
            {
                dc = DeathCamState();
                dc.active = true; dc.pos = camPos; dc.yaw = camYaw; dc.pitch = camPitch;
                dc.zoom = g_camZoomFactor > 0.01f ? g_camZoomFactor : 1.0f;
                dc.killer = g_lastPlayerAttackerAi;
                checkpointf("M463 death camera: killer AI %d", dc.killer);
            }
            dc.t += dt;
            static int s_dcOld = -1, s_dcNoCol = -1;
            if (s_dcOld < 0) { char ab[512] = {}; if (FILE* af = fopen("ux0:data/swbf2/autotest.txt", "r")) { const size_t an = fread(ab, 1, sizeof(ab) - 1, af); ab[an] = 0; fclose(af); } s_dcOld = strstr(ab, "deathcamold") ? 1 : 0; s_dcNoCol = strstr(ab, "deathcamnocol") ? 1 : 0; g_deathCamDbg = strstr(ab, "deathcamdbg") ? 1 : 0; }
            if (!s_dcOld)
            {
                static Vector3 s_mid, s_back;
                if (dc.t <= dt + 1e-5f)
                {
                    const Vector3 f = GetForward(dc.yaw, dc.pitch);
                    float bx = -f.m_X, bz = -f.m_Z; const float bl = sqrtf(bx * bx + bz * bz) + 1e-5f; bx /= bl; bz /= bl;
                    s_back = Vector3(bx, 0.5f, bz);
                    s_mid = Vector3(soldier.position.m_X + bx, soldier.position.m_Y + 1.0f + 0.5f, soldier.position.m_Z + bz);
                    if (g_playerIsHero) dc.killer = -1;
                    checkpointf("DEATHCAM retail camera: killer AI %d", dc.killer);
                }
                const Vector3 deathPos(soldier.position.m_X, soldier.position.m_Y + 0.8f, soldier.position.m_Z);
                Vector3 eye = s_mid, target = deathPos;
                float blend = dc.t < 1.0f ? dc.t : 1.0f;
                const bool killerOk = dc.killer >= 0 && (size_t)dc.killer < g_aiUnits.size() && g_aiUnits[(size_t)dc.killer].placedIndex < placed.size();
                if (dc.t > 1.5f && killerOk)
                {
                    blend = fminf((dc.t - 1.5f) * 0.5f, 1.0f);
                    const PlacedInstance& kp = placed[g_aiUnits[(size_t)dc.killer].placedIndex];
                    eye = deathPos; target = Vector3(kp.position.m_X, kp.position.m_Y + 1.8f, kp.position.m_Z);
                }
                float dx = target.m_X - eye.m_X, dy = target.m_Y - eye.m_Y, dz = target.m_Z - eye.m_Z;
                const float dl = sqrtf(dx * dx + dy * dy + dz * dz);
                if (dl > 1e-4f)
                {
                    dx /= dl; dy /= dl; dz /= dl;
                    const Vector3 back(-dx, -dy, -dz);
                    float hu = 6.0f, hl = 6.0f; Vector3 hp;
                    const Vector3 up(eye.m_X, eye.m_Y + 0.75f, eye.m_Z), lo(eye.m_X, eye.m_Y - 0.75f, eye.m_Z);
                    if (!s_dcNoCol)
                    {
                        auto TerrainRay = [&](const Vector3& o, const Vector3& d, float maxRange) -> float
                        {
                            static uint32_t s_dcTerrHint = 0;
                            float gy0 = 0.0f; Vector3 gn0;
                            if (!GetTerrainHeightAt(terrainData, o.m_X, o.m_Z, gy0, gn0, s_dcTerrHint)) return maxRange;
                            const bool above = o.m_Y >= gy0;
                            for (float t = 0.5f; t <= maxRange; t += 0.5f)
                            {
                                float gy = 0.0f; Vector3 gn;
                                if (GetTerrainHeightAt(terrainData, o.m_X + d.m_X * t, o.m_Z + d.m_Z * t, gy, gn, s_dcTerrHint)
                                    && ((o.m_Y + d.m_Y * t) >= gy) != above) return t;
                            }
                            return maxRange;
                        };
                        if (!FireRayHitTest(up, back, 6.0f, uniqueModels, placed, hu, hp, SIZE_MAX, true, nullptr, false, true)) hu = 6.0f;
                        if (!FireRayHitTest(lo, back, 6.0f, uniqueModels, placed, hl, hp, SIZE_MAX, true, nullptr, false, true)) hl = 6.0f;
                        hu = fminf(hu, TerrainRay(up, back, 6.0f));
                        hl = fminf(hl, TerrainRay(lo, back, 6.0f));
                    }
                    else
                    {
                        if (!FireRayHitTest(up, back, 6.0f, uniqueModels, placed, hu, hp)) hu = 6.0f;
                        if (!FireRayHitTest(lo, back, 6.0f, uniqueModels, placed, hl, hp)) hl = 6.0f;
                    }
                    const float dist = fminf(hu, hl) - 1.0f;
                    const Vector3 want(eye.m_X - dx * dist, eye.m_Y - dy * dist, eye.m_Z - dz * dist);
                    dc.pos = Vector3(dc.pos.m_X + (want.m_X - dc.pos.m_X) * blend, dc.pos.m_Y + (want.m_Y - dc.pos.m_Y) * blend, dc.pos.m_Z + (want.m_Z - dc.pos.m_Z) * blend);
                    const float wy = atan2f(-dx, -dz), wp = asinf(fmaxf(-1.0f, fminf(1.0f, dy)));
                    dc.yaw += AngleDiff(dc.yaw, wy) * blend; dc.pitch += (wp - dc.pitch) * blend;
                    if (g_deathCamDbg)
                    {
                        static int s_dcFrames = 0, s_dcBelow = 0, s_dcOcc = 0;
                        if (dc.t <= dt + 1e-5f) { s_dcFrames = s_dcBelow = s_dcOcc = 0; }
                        float ty = 0.0f; Vector3 tn; static uint32_t s_dcLogHint = 0;
                        const bool hasT = GetTerrainHeightAt(terrainData, dc.pos.m_X, dc.pos.m_Z, ty, tn, s_dcLogHint);
                        const float above = hasT ? dc.pos.m_Y - ty : 0.0f;
                        bool below = hasT && above < -0.01f;
                        bool occ = below;
                        {
                            float gy = dc.pos.m_Y; Vector3 gn; static uint32_t s_dcGh = 0;
                            if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placed, dc.pos.m_X, dc.pos.m_Y - 0.05f, dc.pos.m_Z, s_dcGh, gy, gn)
                                && dc.pos.m_Y < gy - 0.01f) occ = true;
                        }
                        ++s_dcFrames; if (below) ++s_dcBelow; if (occ) ++s_dcOcc;
                        checkpointf("DEATHCAMRC pose %d t %.2f cam (%.2f %.2f %.2f) terrain %.2f above %+.2f %s%s",
                                    g_deathCamRigPose, dc.t, dc.pos.m_X, dc.pos.m_Y, dc.pos.m_Z, ty, above,
                                    below ? "BELOW" : "grounded", occ ? " OCCLUDED" : "");
                    }
                }
                dc.zoom = 1.0f;
                if (!soldier.thrown && soldier.deathAnimTimer <= 0.0f) dc.holdT += dt;
                if (dc.holdT >= (killerOk ? 4.0f : 1.5f) && !dc.done) { dc.done = true; checkpointf("DEATHCAM done at %.1fs (killer %d)", dc.t, killerOk ? dc.killer : -1); }
                camPos = dc.pos; camYaw = dc.yaw; camPitch = dc.pitch;
                g_camZoomFactor = dc.zoom;
            }
            else
            {
            auto lookAt = [&](const Vector3& from, const Vector3& to, float& yaw, float& pitch)
            {
                float fx = to.m_X - from.m_X, fy = to.m_Y - from.m_Y, fz = to.m_Z - from.m_Z;
                const float l = sqrtf(fx * fx + fy * fy + fz * fz);
                if (l < 0.01f) return;
                fx /= l; fy /= l; fz /= l;
                yaw = atan2f(-fx, -fz);
                pitch = asinf(fmaxf(-1.0f, fminf(1.0f, fy)));
            };
            auto turnTo = [&](float& cur, float want, float k) { cur += AngleDiff(cur, want) * k; };
            const Vector3 body(soldier.position.m_X, soldier.position.m_Y + 0.9f, soldier.position.m_Z);
            const bool landed = !soldier.thrown;
            if (dc.phase == 0)
            {
                float ox = dc.pos.m_X - body.m_X, oy = dc.pos.m_Y - body.m_Y, oz = dc.pos.m_Z - body.m_Z;
                float ol = sqrtf(ox * ox + oy * oy + oz * oz);
                if (ol < 0.01f) { ox = 0.0f; oy = 1.0f; oz = 1.0f; ol = 1.4142f; }
                ox /= ol; oy /= ol; oz /= ol;
                if (oy < 0.35f) { oy = 0.35f; const float hl = sqrtf(ox * ox + oz * oz) + 1e-4f, hs = sqrtf(1.0f - oy * oy); ox = ox / hl * hs; oz = oz / hl * hs; }
                const float want = landed ? DEATHCAM_BODY_REST_M : DEATHCAM_BODY_CLOSE_M;
                const Vector3 goal(body.m_X + ox * want, body.m_Y + oy * want, body.m_Z + oz * want);
                const float k = fminf(1.0f, (landed ? 2.0f : 6.0f) * dt);
                dc.pos = Vector3(dc.pos.m_X + (goal.m_X - dc.pos.m_X) * k, dc.pos.m_Y + (goal.m_Y - dc.pos.m_Y) * k, dc.pos.m_Z + (goal.m_Z - dc.pos.m_Z) * k);
                float wy = dc.yaw, wp = dc.pitch; lookAt(dc.pos, body, wy, wp);
                turnTo(dc.yaw, wy, fminf(1.0f, 8.0f * dt)); dc.pitch += (wp - dc.pitch) * fminf(1.0f, 8.0f * dt);
                dc.zoom += (1.0f - dc.zoom) * fminf(1.0f, 4.0f * dt);
                if (landed && soldier.deathAnimTimer <= 0.0f)
                {
                    dc.holdT += dt;
                    if (dc.holdT >= DEATHCAM_BODY_HOLD_SEC)
                    {
                        const bool killerOk = dc.killer >= 0 && (size_t)dc.killer < g_aiUnits.size()
                                           && g_aiUnits[(size_t)dc.killer].placedIndex < placed.size()
                                           && g_aiUnits[(size_t)dc.killer].life == AI_LIFE_ALIVE;
                        if (killerOk) { dc.phase = 1; dc.holdT = 0.0f; }
                        else dc.done = true;
                        checkpointf("M463 death camera: body view done at %.1fs -> %s", dc.t, killerOk ? "killer" : "spawn screens");
                    }
                }
            }
            else if (dc.phase == 1 && g_aiUnits[(size_t)dc.killer].life != AI_LIFE_ALIVE)
            {
                dc.phase = 2; dc.holdT = 0.0f;
                checkpointf("M463 death camera: killer died at %.1fs - back to the body", dc.t);
            }
            else if (dc.phase == 2)
            {
                float wy = dc.yaw, wp = dc.pitch; lookAt(dc.pos, body, wy, wp);
                turnTo(dc.yaw, wy, fminf(1.0f, 3.0f * dt)); dc.pitch += (wp - dc.pitch) * fminf(1.0f, 3.0f * dt);
                dc.zoom += (1.0f - dc.zoom) * fminf(1.0f, 3.0f * dt);
                dc.holdT += dt;
                if (dc.holdT >= DEATHCAM_BODY_HOLD_SEC) dc.done = true;
            }
            else
            {
                const PlacedInstance& kp = placed[g_aiUnits[(size_t)dc.killer].placedIndex];
                const Vector3 kc(kp.position.m_X, kp.position.m_Y + 1.2f, kp.position.m_Z);
                {
                    float kx = kc.m_X - body.m_X, kz = kc.m_Z - body.m_Z;
                    const float kl = sqrtf(kx * kx + kz * kz) + 1e-4f; kx /= kl; kz /= kl;
                    const Vector3 goal(body.m_X - kx * 4.0f, body.m_Y + 5.0f, body.m_Z - kz * 4.0f);
                    const float k = fminf(1.0f, 2.0f * dt);
                    dc.pos = Vector3(dc.pos.m_X + (goal.m_X - dc.pos.m_X) * k, dc.pos.m_Y + (goal.m_Y - dc.pos.m_Y) * k, dc.pos.m_Z + (goal.m_Z - dc.pos.m_Z) * k);
                }
                float wy = dc.yaw, wp = dc.pitch; lookAt(dc.pos, kc, wy, wp);
                turnTo(dc.yaw, wy, fminf(1.0f, 3.0f * dt)); dc.pitch += (wp - dc.pitch) * fminf(1.0f, 3.0f * dt);
                const float dx = kc.m_X - dc.pos.m_X, dy = kc.m_Y - dc.pos.m_Y, dz = kc.m_Z - dc.pos.m_Z;
                const float wantZoom = fmaxf(1.0f, fminf(DEATHCAM_KILLER_MAX_ZOOM, sqrtf(dx * dx + dy * dy + dz * dz) / 8.0f));
                if (dc.holdT > 0.8f) dc.zoom += (wantZoom - dc.zoom) * fminf(1.0f, 2.5f * dt);
                dc.holdT += dt;
                if (dc.holdT >= DEATHCAM_KILLER_HOLD_SEC) { dc.done = true; checkpointf("M463 death camera: killer view done at %.1fs (zoom %.1f, killer %.0f m)", dc.t, dc.zoom, sqrtf(dx * dx + dy * dy + dz * dz)); }
            }
            camPos = dc.pos; camYaw = dc.yaw; camPitch = dc.pitch;
            g_camZoomFactor = dc.zoom;
            }
        }
        else if (!soldier.dying) g_deathCam.active = false;

        if (UiSpawnFlowActive() && !g_cameraShots.empty())
        {
            static float s_shotClock = 0.0f;
            s_shotClock += deltaSec;
            const CameraShot& cs = g_cameraShots[(size_t)(s_shotClock / 10.0f) % g_cameraShots.size()];
            const Vector3 f = QuatRotateVector(Vector4(cs.qx, cs.qy, cs.qz, cs.qw), Vector3(0.0f, 0.0f, -1.0f));
            camPos = cs.pos;
            const float fx = f.m_X, fy = f.m_Y, fz = f.m_Z;
            camYaw = atan2f(-fx, -fz);
            camPitch = asinf(fmaxf(-1.0f, fminf(1.0f, fy)));
        }
        if (g_camShakeLeft > 0.0f && !UiPausesGame())
        {
            g_camShakeLeft -= deltaSec;
            static float s_shakeClock = 0.0f; s_shakeClock += deltaSec;
            const float a = g_camShakeAmp * fmaxf(0.0f, g_camShakeLeft / g_camShakeLen) * SHAKE_DEG_PER_UNIT * (3.14159265f / 180.0f);
            camPitch += a * sinf(s_shakeClock * 113.0f);
            camYaw   += a * 0.6f * sinf(s_shakeClock * 89.0f + 1.3f);
        }
        if (firstFrame) logLoadTiming("M532 first frame - about to glClear");
        uint64_t phaseT0 = sceKernelGetProcessTimeWide();
        glClearColor(0.08f, 0.08f, 0.12f, 1.0f);
        {
            const float aspectZ = (float)SCREEN_W / (float)SCREEN_H;
            const float fovYZ = CurrentThirdPersonFovDeg() * 3.14159265f / 180.0f;
            const float zSrc = soldier.dying ? soldier.zoomFactor : g_camZoomFactor;
            const float zf = (zSrc > 0.01f) ? zSrc : 1.0f;
            const float topZ = (tanf(fovYZ * 0.5f) / zf) * 0.1f;
            const float rightZ = topZ * aspectZ;
            glMatrixMode(GL_PROJECTION);
            glLoadIdentity();
            glFrustum(-rightZ, rightZ, -topZ, topZ, 0.1, 4000.0);

            glGetFloatv(GL_PROJECTION_MATRIX, projectionMatrix);

            glMatrixMode(GL_MODELVIEW);
        }

        {
            const Vector3 cf = GetForward(camYaw, 0.0f);
            if (g_unitShadowMode == 1) RenderShadowMap(Vector3(camPos.m_X + cf.m_X * 15.0f, camPos.m_Y, camPos.m_Z + cf.m_Z * 15.0f));
            else g_smActive = false;
        }
        const bool skyFarNow = g_skyFadeEnabled && g_skyFarFbo != 0 && g_postOk && (g_skyScene.depthFade || g_farScene.on) && FOG_END < 1.0e4f &&
                               !skyModels.empty() && !(g_dbgSkip & 128);
        {
            static bool s_farGateLogged = false;
            if (!s_farGateLogged && g_farScene.on)
            {
                s_farGateLogged = true;
                checkpointf("FARSCENE gate: fade %d fbo %u postOk %d depthFade %d farOn %d fogEnd %.0f skyModels %u skip128 %d -> far pass %d",
                            (int)g_skyFadeEnabled, (unsigned)g_skyFarFbo, (int)g_postOk, (int)g_skyScene.depthFade,
                            (int)g_farScene.on, FOG_END, (unsigned)skyModels.size(), (int)((g_dbgSkip & 128) != 0), (int)skyFarNow);
            }
        }
        if (skyFarNow)
        {
            g_worldAlphaMask = false;
            glBindFramebuffer(GL_FRAMEBUFFER, g_skyFarFbo);
            glViewport(0, 0, g_skyFarW, g_skyFarH);
            ApplyPass(PASS_WORLD_BASELINE);
            GLfloat skySaveClear[4]; glGetFloatv(GL_COLOR_CLEAR_VALUE, skySaveClear);
            g_skyDateMask = g_farScene.on && g_farSceneEnabled && g_lowRes.loaded && !(g_farDbg & 16);
            if (g_skyClearSet) glClearColor(g_skyClearCol[0], g_skyClearCol[1], g_skyClearCol[2], g_skyDateMask ? 0.0f : 1.0f);
            else if (g_skyDateMask) glClearColor(skySaveClear[0], skySaveClear[1], skySaveClear[2], 0.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glClearColor(skySaveClear[0], skySaveClear[1], skySaveClear[2], skySaveClear[3]);
            struct DrawSkyPhaseCtx { decltype(animClockSec)& animClockSec_; decltype(camPitch)& camPitch_; decltype(camPos)& camPos_; decltype(camYaw)& camYaw_; decltype(deltaSec)& deltaSec_; decltype(phaseT0)& phaseT0_; decltype(skyDefs)& skyDefs_; decltype(skyModels)& skyModels_; decltype(uniqueModels)& uniqueModels_; decltype(usSky)& usSky_; };
            DrawSkyPhaseCtx skyFarCtx{ animClockSec, camPitch, camPos, camYaw, deltaSec, phaseT0, skyDefs, skyModels, uniqueModels, usSky };
            DrawSkyPhase(skyFarCtx);
            g_skyDateMask = false;
            DrawFarScenePass(placed, uniqueModels, camPos, camYaw, camPitch, animClockSec);
        }
        BeginWorldPostFxFrame(deltaSec);
        if (skyFarNow)
        {
            const float tw = g_postActive ? (float)g_postW[0] : (float)SCREEN_W, th = g_postActive ? (float)g_postH[0] : (float)SCREEN_H;
            g_skyFarU[0] = 1.0f; g_skyFarU[1] = 1.0f / tw; g_skyFarU[2] = 1.0f / th; g_skyFarU[3] = 0.0f;
            glActiveTexture(GL_TEXTURE7); glBindTexture(GL_TEXTURE_2D, g_skyFarTex); glActiveTexture(GL_TEXTURE0);
        }
        else g_skyFarU[0] = 0.0f;
        ApplyPass(PASS_WORLD_BASELINE);
        if (g_worldAlphaMask)
        {
            GLfloat cc[4]; glGetFloatv(GL_COLOR_CLEAR_VALUE, cc);
            glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_TRUE); glClearColor(cc[0], cc[1], cc[2], 0.0f);
            glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
            glClearColor(cc[0], cc[1], cc[2], cc[3]); glColorMask(GL_TRUE, GL_TRUE, GL_TRUE, GL_FALSE);
        }
        else glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        usClear += sceKernelGetProcessTimeWide() - phaseT0;
        if (firstFrame) logLoadTiming("M532 first frame - glClear returned");

        UpdateDynLights(UiPausesGame() ? 0.0f : deltaSec, camPos);
        g_listenerPos = camPos; g_listenerValid = true; UpdateListenerSoundSpace(camPos);
        g_listenerFwd = GetForward(camYaw, camPitch);
        if (skyFarNow) DrawSkyFarBackground();
        else if (!skyModels.empty() && !(g_dbgSkip & 128))
        {
            if (firstFrame) logLoadTiming("M532 first frame - about to draw sky");
            struct DrawSkyPhaseCtx { decltype(animClockSec)& animClockSec_; decltype(camPitch)& camPitch_; decltype(camPos)& camPos_; decltype(camYaw)& camYaw_; decltype(deltaSec)& deltaSec_; decltype(phaseT0)& phaseT0_; decltype(skyDefs)& skyDefs_; decltype(skyModels)& skyModels_; decltype(uniqueModels)& uniqueModels_; decltype(usSky)& usSky_; };
            DrawSkyPhaseCtx drawSkyPhaseCtx{ animClockSec, camPitch, camPos, camYaw, deltaSec, phaseT0, skyDefs, skyModels, uniqueModels, usSky };
            DrawSkyPhase(drawSkyPhaseCtx);
            if (firstFrame) logLoadTiming("M532 first frame - sky drawn");
        }

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotatef(CamRollNow() * 180.0f / 3.14159265f, 0.0f, 0.0f, 1.0f);
        glRotatef(-camPitch * 180.0f / 3.14159265f, 1.0f, 0.0f, 0.0f);
        glRotatef(-camYaw * 180.0f / 3.14159265f, 0.0f, 1.0f, 0.0f);
        glTranslatef(-camPos.m_X, -camPos.m_Y, -camPos.m_Z);

        FrustumPlane frustumPlanes[6];
        {
            float modelViewMatrix[16];
            glGetFloatv(GL_MODELVIEW_MATRIX, modelViewMatrix);
            float sceneMVP[16];
            Mat4Multiply(projectionMatrix, modelViewMatrix, sceneMVP);
            ExtractFrustumPlanes(sceneMVP, frustumPlanes);
            for (int fp = 0; fp < 6; ++fp)
            { g_camFrustumPlanes[fp][0] = frustumPlanes[fp].a; g_camFrustumPlanes[fp][1] = frustumPlanes[fp].b; g_camFrustumPlanes[fp][2] = frustumPlanes[fp].c; g_camFrustumPlanes[fp][3] = frustumPlanes[fp].d; }
            g_camFrustumValid = true;
        }

        if (terrainData.valid)
        {
            if (firstFrame) logLoadTiming("M532 first frame - about to draw terrain");
            struct DrawTerrainPhaseCtx { decltype(FOG_END)& FOG_END_; decltype(FOG_START)& FOG_START_; decltype(camPos)& camPos_; decltype(fogColor)& fogColor_; decltype(frustumPlanes)& frustumPlanes_; decltype(phaseT0)& phaseT0_; decltype(projectionMatrix)& projectionMatrix_; decltype(sunAmbient)& sunAmbient_; decltype(sunDiffuse)& sunDiffuse_; decltype(sunDir)& sunDir_; decltype(terrainBlendCameraPosLoc)& terrainBlendCameraPosLoc_; decltype(terrainBlendDynColLoc)& terrainBlendDynColLoc_; decltype(terrainBlendDynPosLoc)& terrainBlendDynPosLoc_; decltype(terrainBlendFogColorLoc)& terrainBlendFogColorLoc_; decltype(terrainBlendFogEndLoc)& terrainBlendFogEndLoc_; decltype(terrainBlendFogStartLoc)& terrainBlendFogStartLoc_; decltype(terrainBlendLightAmbientLoc)& terrainBlendLightAmbientLoc_; decltype(terrainBlendLightDiffuseLoc)& terrainBlendLightDiffuseLoc_; decltype(terrainBlendLightDirLoc)& terrainBlendLightDirLoc_; decltype(terrainBlendMVPLoc)& terrainBlendMVPLoc_; decltype(terrainBlendProgram)& terrainBlendProgram_; decltype(terrainBlendShadowMatLoc)& terrainBlendShadowMatLoc_; decltype(terrainBlendShadowPLoc)& terrainBlendShadowPLoc_; decltype(terrainBlendShadowTexLoc)& terrainBlendShadowTexLoc_; decltype(terrainBlendStaticMatLoc)& terrainBlendStaticMatLoc_; decltype(terrainBlendStaticPLoc)& terrainBlendStaticPLoc_; decltype(terrainBlendStaticTexLoc)& terrainBlendStaticTexLoc_; decltype(terrainBlendTexLoc)& terrainBlendTexLoc_; decltype(terrainCameraPosLoc)& terrainCameraPosLoc_; decltype(terrainData)& terrainData_; decltype(terrainFogColorLoc)& terrainFogColorLoc_; decltype(terrainFogEndLoc)& terrainFogEndLoc_; decltype(terrainFogStartLoc)& terrainFogStartLoc_; decltype(terrainLightAmbientLoc)& terrainLightAmbientLoc_; decltype(terrainLightDiffuseLoc)& terrainLightDiffuseLoc_; decltype(terrainLightDirLoc)& terrainLightDirLoc_; decltype(terrainMVPLoc)& terrainMVPLoc_; decltype(terrainProgram)& terrainProgram_; decltype(terrainTexLoc)& terrainTexLoc_; decltype(usTerrain)& usTerrain_; decltype(useTerrainBlend)& useTerrainBlend_; };
            DrawTerrainPhaseCtx drawTerrainPhaseCtx{ FOG_END, FOG_START, camPos, fogColor, frustumPlanes, phaseT0, projectionMatrix, sunAmbient, sunDiffuse, sunDir, terrainBlendCameraPosLoc, terrainBlendDynColLoc, terrainBlendDynPosLoc, terrainBlendFogColorLoc, terrainBlendFogEndLoc, terrainBlendFogStartLoc, terrainBlendLightAmbientLoc, terrainBlendLightDiffuseLoc, terrainBlendLightDirLoc, terrainBlendMVPLoc, terrainBlendProgram, terrainBlendShadowMatLoc, terrainBlendShadowPLoc, terrainBlendShadowTexLoc, terrainBlendStaticMatLoc, terrainBlendStaticPLoc, terrainBlendStaticTexLoc, terrainBlendTexLoc, terrainCameraPosLoc, terrainData, terrainFogColorLoc, terrainFogEndLoc, terrainFogStartLoc, terrainLightAmbientLoc, terrainLightDiffuseLoc, terrainLightDirLoc, terrainMVPLoc, terrainProgram, terrainTexLoc, usTerrain, useTerrainBlend };
            DrawTerrainPhase(drawTerrainPhaseCtx);
            if (firstFrame) logLoadTiming("M532 first frame - terrain drawn");
        }

        glMatrixMode(GL_MODELVIEW);
        glLoadIdentity();
        glRotatef(CamRollNow() * 180.0f / 3.14159265f, 0.0f, 0.0f, 1.0f);
        glRotatef(-camPitch * 180.0f / 3.14159265f, 1.0f, 0.0f, 0.0f);
        glRotatef(-camYaw * 180.0f / 3.14159265f, 0.0f, 1.0f, 0.0f);
        glTranslatef(-camPos.m_X, -camPos.m_Y, -camPos.m_Z);

        if (firstFrame) logLoadTiming("M532 first frame - about to update animated models");
        struct UpdateAnimatedModelsPhaseCtx { decltype(ANIM_FPS)& ANIM_FPS_; decltype(animClockSec)& animClockSec_; decltype(camPos)& camPos_; decltype(deltaSec)& deltaSec_; decltype(frustumPlanes)& frustumPlanes_; decltype(phaseT0)& phaseT0_; decltype(placed)& placed_; decltype(soldierModelIndex)& soldierModelIndex_; decltype(uniqueModels)& uniqueModels_; decltype(usAnim)& usAnim_; };
        UpdateAnimatedModelsPhaseCtx updateAnimatedModelsPhaseCtx{ ANIM_FPS, animClockSec, camPos, deltaSec, frustumPlanes, phaseT0, placed, soldierModelIndex, uniqueModels, usAnim };
        UpdateAnimatedModelsPhase(updateAnimatedModelsPhaseCtx);
        if (firstFrame) logLoadTiming("M532 first frame - animated models updated");

        if (firstFrame) logLoadTiming("M532 first frame - about to update AI units");
        usSoldier += sceKernelGetProcessTimeWide() - soldierT0;
        SpkMark(1);
        {
            uint64_t aiT0 = sceKernelGetProcessTimeWide();
            if (UiPausesGame()) StopPlayerJetEngine();
            if (!UiPausesGame())
            {
                uint64_t tq = sceKernelGetProcessTimeWide();
                g_playerAliveForAI = !soldier.dying && soldier.health > 0.0f && !UiSpawnFlowActive();
                CtfRigTick(soldier, deltaSec, terrainData, uniqueModels);
                UpdateAIUnits(placed, uniqueModels, terrainData, deltaSec, soldier.position, soldier.yaw);
                TankLogTick(deltaSec, placed);
                { static bool s_fireSoundLogged = false; if (!s_fireSoundLogged && g_aiClock > 10.0f) { s_fireSoundLogged = true; LogMissingUnitFireSoundClips(placed); } }
                g_spkAIUnitsUs = sceKernelGetProcessTimeWide() - tq;
                if (g_spkFrameDbg) g_spkAiPart[0] = PerfRealUs();
                if (g_playerVehicle >= 0 && g_playerSeat >= 1 && soldierControlMode)
                {
                    const Vector3& np = placed[g_vehicles[(size_t)g_playerVehicle].placedIndex].position;
                    camPos.m_X += np.m_X - vehCamHullPos.m_X; camPos.m_Y += np.m_Y - vehCamHullPos.m_Y; camPos.m_Z += np.m_Z - vehCamHullPos.m_Z;
                    soldier.position = np;
                }
                tq = sceKernelGetProcessTimeWide();
                UpdateRealOrdnance(deltaSec, uniqueModels, placed, terrainData);
                UpdatePickupOrdnance();
                UpdatePowerupStations(deltaSec);
                UpdateCtfFlags(deltaSec);
                g_spkOrdUs = sceKernelGetProcessTimeWide() - tq; tq = sceKernelGetProcessTimeWide();
                if (g_spkFrameDbg) g_spkAiPart[1] = PerfRealUs();
                if (g_spkFrameDbg) { checkpointf("TURPERF scan=%.2f fire=%.2f shots=%u rays=%u flyground=%.2f flyN=%u", g_turUs[0] / 1000.0f, g_turUs[1] / 1000.0f, g_turShotsN, g_turRaysN, g_flyGroundUs / 1000.0f, g_flyGroundN); g_turUs[0] = g_turUs[1] = 0; g_turShotsN = 0; g_turRaysN = 0; g_flyGroundUs = 0; g_flyGroundN = 0; checkpointf("BOARDCONTACT boards=%u givenup=%u", g_boardContactN[0], g_boardContactN[1]); checkpointf("ORDPERF rays=%u walked=%u pastXZ=%u tris=%u", g_rayCnt[0], g_rayCnt[1], g_rayCnt[2], g_rayCnt[3]); g_rayCnt[0] = g_rayCnt[1] = g_rayCnt[2] = g_rayCnt[3] = 0; checkpointf("SPKORD live=%u tested=%u ai=%.2f world=%.2f terr=%.2f all=%.2f det=%.2f detN=%u vehblast=%.2f erase=%.2f", (unsigned)g_activeOrdnance.size(), g_ordN, g_ordUs[0] / 1000.0f, g_ordUs[1] / 1000.0f, g_ordUs[2] / 1000.0f, (g_spkAiPart[1] - g_spkAiPart[0]) / 1000.0f, g_ordUs[3] / 1000.0f, g_ordDetN, g_ordRestUs[0] / 1000.0f, g_ordEraseUs / 1000.0f); g_ordUs[0] = g_ordUs[1] = g_ordUs[2] = g_ordUs[3] = 0; g_ordN = 0; g_ordDetN = 0; g_ordRestUs[0] = 0; g_ordEraseUs = 0; }
                UpdateVehicles(deltaSec, placed);
                if (g_spkFrameDbg) g_spkAiPart[3] = PerfRealUs();
                UpdateAutoTurrets(deltaSec, placed, uniqueModels, soldier.position);
                {
                    g_campChars.clear();
                    std::string playerObjName;
                    if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
                    {
                        const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                        if (pv.placedIndex < placed.size()) playerObjName = placed[pv.placedIndex].instName;
                    }
                    if (g_playerAliveForAI) g_campChars.push_back({ (void*)&soldier, soldier.position, soldier.team, playerObjName });
                    for (size_t ai = 0; ai < g_aiUnits.size(); ++ai)
                    {
                        const AIUnitState& au = g_aiUnits[ai];
                        if (au.life != AI_LIFE_ALIVE || au.placedIndex >= placed.size()) continue;
                        Vector3 p = placed[au.placedIndex].position;
                        std::string objName = placed[au.placedIndex].instName;
                        if (au.vehicle >= 0 && (size_t)au.vehicle < g_vehicles.size() && g_vehicles[(size_t)au.vehicle].placedIndex < placed.size())
                        {
                            p = placed[g_vehicles[(size_t)au.vehicle].placedIndex].position;
                            objName = placed[g_vehicles[(size_t)au.vehicle].placedIndex].instName;
                        }
                        g_campChars.push_back({ AIUnitHandle(ai), p, placed[au.placedIndex].team, objName });
                    }
                    UpdateCampRegions();
                }
                if (g_spkFrameDbg) g_spkAiPart[4] = PerfRealUs();
                static uint64_t s_vrestUs[4] = {};
                uint64_t vr0 = g_spkFrameDbg ? PerfRealUs() : 0, vr1 = 0;
                for (TowCableState& tc : g_towCables) UpdateTowCableOne(tc, deltaSec, placed, uniqueModels);
                if (g_spkFrameDbg) { vr1 = PerfRealUs(); s_vrestUs[0] = vr1 - vr0; vr0 = vr1; }
                SettleEmptyVehicles(deltaSec, terrainData, uniqueModels, placed);
                PilotSwapWatch(placed);
                if (g_spkFrameDbg) { vr1 = PerfRealUs(); s_vrestUs[1] = vr1 - vr0; vr0 = vr1; }
                UpdateRetailVehicleBodies(uniqueModels, placed, soldier.position);
                UpdateVehicleContacts(deltaSec, uniqueModels, placed);
                if (g_spkFrameDbg) { vr1 = PerfRealUs(); s_vrestUs[2] = vr1 - vr0; vr0 = vr1; }
                ResolveVehicleVehicleContacts(deltaSec, uniqueModels, placed);
                if (g_spkFrameDbg) { vr1 = PerfRealUs(); s_vrestUs[3] = vr1 - vr0;
                    if (s_vrestUs[1] + s_vrestUs[2] + s_vrestUs[3] > 5000) checkpointf("VRESTPERF tow=%.2f settle=%.2f contacts=%.2f vehveh=%.2f", s_vrestUs[0] / 1000.0f, s_vrestUs[1] / 1000.0f, s_vrestUs[2] / 1000.0f, s_vrestUs[3] / 1000.0f); }
                g_spkVehUs = sceKernelGetProcessTimeWide() - tq;
                if (g_spkFrameDbg) g_spkAiPart[2] = PerfRealUs();
                UpdateVehicleHeat(deltaSec);
                SyncVehicleRiders(uniqueModels, placed);
                UpdateVehicleEngineSounds(deltaSec, camPos, placed);
                UpdateSaberAmbient();
            }
            usAIUpdate += sceKernelGetProcessTimeWide() - aiT0;
            SpkMark(2);
        }
        if (firstFrame) logLoadTiming("M532 first frame - AI units updated");

        if (firstFrame) logLoadTiming("M532 first frame - about to update AI combat");
        {
            uint64_t aiCombatT0 = sceKernelGetProcessTimeWide();
            if (!soldier.dying && g_playerHeroFlee) { g_playerHeroFlee = false; g_playerHeroFleeKeep = 1.0f; }
            if (soldier.dying)
            {
                if (!UiPausesGame()) soldier.deathElapsed += deltaSec;
                if (g_playerHeroFlee) g_playerHeroFleeKeep = soldier.deathElapsed > 3.1f ? fmaxf(0.0f, 4.0f - soldier.deathElapsed) : 1.0f;
                if (soldier.thrown && soldier.deathElapsed > 4.0f) { soldier.thrown = false; soldier.thrownPhase = 0; checkpoint("RESPAWN: the body never landed - counted as landed after 4 s"); }
                if (soldier.deathElapsed > 12.0f && !UiIsActive())
                {
                    checkpointf("RESPAWN watchdog: %.1f s into the death without the spawn screens - opening them", soldier.deathElapsed);
                    g_deathCam.done = true; soldier.deathAnimTimer = 0.0f; soldier.deathElapsed = 0.0f;
                }
                if (soldier.deathAnimTimer > 0.0f && !soldier.thrown) soldier.deathAnimTimer -= deltaSec;
                else if (!UiIsActive() && (g_deathCam.done || g_playerVehicle >= 0 || !g_deathCam.active))
                {
                    UiOpenPostSelect(soldier.team);
                    if (!UiIsActive()) finishSoldierRespawn();
                }
            }

            bool aiKilledPlayer = false;
            const bool playerInWorld = !(UiSpawnFlowActive() || soldier.dying);
            g_combatPhaseUs[0] = g_combatPhaseUs[1] = g_combatPhaseUs[2] = 0; g_combatWorstUs = 0;
            if (!UiPausesGame())
            {
                PlayerBubbleInput pbi = { playerInWorld, soldier.rolling, soldier.sprinting, soldier.jetting,
                                          !soldier.grounded, soldier.velY > 0.5f, PlayerMaxSpeed(), 0.0f };
                Vector3 bubblePos = soldier.position;
                if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size())
                {
                    const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                    auto pd = g_vehicleClassDefs.find(pv.cls);
                    pbi.rolling = pbi.sprinting = pbi.jetting = pbi.airborne = false;
                    if (pv.placedIndex < placed.size()) bubblePos = placed[pv.placedIndex].position;
                    if (pd != g_vehicleClassDefs.end())
                    {
                        const VehicleClassDef& d = pd->second;
                        pbi.maxSpeed = fmaxf(fmaxf(d.forwardSpeed, d.walkMaxSpeed), 0.1f);
                        pbi.width = 2.0f * d.hullRadius;
                        pbi.flyer = d.IsFlyer();
                        pbi.flyerTrick = pbi.flyer && (fabsf(pv.flyTrickRem) > 1e-4f || pv.flyInFlip);
                        if (pbi.flyer && !g_flyBubbleOld2 && pv.placedIndex < placed.size() && placed[pv.placedIndex].modelIndex < uniqueModels.size())
                        {
                            const ModelData& fm = uniqueModels[placed[pv.placedIndex].modelIndex];
                            const float r = 0.5f * sqrtf(fm.boundHalfX * fm.boundHalfX + fm.boundHalfZ * fm.boundHalfZ);
                            if (r > 0.1f) pbi.width = 2.0f * r;
                        }
                        if (pbi.flyer && !g_flyBubbleOld) pbi.width *= 2.0f;
                        { static std::string s_bl; if (s_bl != pv.cls) { s_bl = pv.cls; checkpointf("FLYERBUBBLE2 player in \"%s\": bubble width %.1f m (hullRadius %.1f)", pv.cls.c_str(), pbi.width, d.hullRadius); } }
                    }
                }
                UpdateAimBubbles(placed, deltaSec, bubblePos, pbi);
                TickAISpread(placed, deltaSec);
                { const Vector3 pf = GetForward(soldier.yaw, 0.0f); g_aiPlayerFwdX = pf.m_X; g_aiPlayerFwdZ = pf.m_Z; }
                float pinHealth = PlayerMaxHealthFor(false);
                UpdateAICombat(placed, uniqueModels, deltaSec, soldier.position, playerInWorld ? soldier.team : -1, g_pinPlayer ? pinHealth : soldier.health, aiKilledPlayer, terrainData,
                               ModelQuatFromFacingYaw(soldier.yaw), soldier.crouching);
                if (g_pinPlayer) { if (playerInWorld) g_pinDmgAcc += PlayerMaxHealthFor(false) - pinHealth; aiKilledPlayer = false; }
            }
            usAICombat += sceKernelGetProcessTimeWide() - aiCombatT0;
            SpkMark(3);
            if (!UiPausesGame() && playerInWorld && soldierControlMode && g_playerVehicle < 0)
                for (const DeathRegionInfo& dr : g_deathRegions)
                    if (PointInRegion(dr.pos, dr.rot, dr.size, dr.type, soldier.position))
                    {
                        checkpointf("M480 player entered a death region at (%.1f, %.1f, %.1f)", soldier.position.m_X, soldier.position.m_Y, soldier.position.m_Z);
                        applySoldierDamage(1.0e6f, "death region");
                        break;
                    }
            if (!UiPausesGame() && playerInWorld && soldierControlMode)
            {
                static int s_dmgRegionLog = 0;
                if (s_dmgRegionLog > 0) --s_dmgRegionLog;
                int pv = -1;
                Vector3 p = soldier.position;
                if (g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size()
                    && g_vehicles[(size_t)g_playerVehicle].placedIndex < placed.size())
                {
                    pv = g_playerVehicle;
                    p = placed[g_vehicles[(size_t)pv].placedIndex].position;
                }
                const DamageRegionInfo* hitRegion = nullptr;
                const float dmg = DamageRegionDamageAt(p, deltaSec, pv >= 0 ? 3 : 0, &hitRegion);
                if (dmg > 0.0f)
                {
                    if (s_dmgRegionLog <= 0)
                    {
                        checkpointf("LAVA player inside damage region \"%s\" at (%.1f, %.1f, %.1f), %.1f/s%s",
                            hitRegion ? hitRegion->name.c_str() : "?", p.m_X, p.m_Y, p.m_Z,
                            hitRegion ? hitRegion->rate * hitRegion->scale[pv >= 0 ? 3 : 0] : 0.0f,
                            pv >= 0 ? " (mounted - the vehicle goes too)" : "");
                        s_dmgRegionLog = 30;
                    }
                    if (pv >= 0) ApplyDamageToVehicle((size_t)pv, dmg, placed, "damage region");
                    else applySoldierDamage(dmg, "damage region");
                }
            }
            if (!UiPausesGame() && playerInWorld && soldierControlMode)
            {
                float bx = soldier.position.m_X, bz = soldier.position.m_Z;
                bool outside = IsOutsideBattlefield(bx, bz);
                const bool mounted = g_playerVehicle >= 0 && (size_t)g_playerVehicle < g_vehicles.size();
                if (mounted)
                {
                    const VehicleState& pv = g_vehicles[(size_t)g_playerVehicle];
                    if (pv.placedIndex < placed.size())
                    {
                        bx = placed[pv.placedIndex].position.m_X; bz = placed[pv.placedIndex].position.m_Z;
                        outside = outside || IsOutsideBattlefield(bx, bz);
                    }
                }
                if (BoundsTimerTick(g_boundsWarnT, deltaSec, outside))
                {
                    ++g_boundsKillsPlayer;
                    checkpointf("BOUNDS player killed after %.1f s outside the boundary at (%.1f, %.1f, %.1f)%s",
                        BOUNDS_TIMER_SEC, bx, soldier.position.m_Y, bz, mounted ? " (mounted - the vehicle goes too)" : "");
                    if (mounted) { g_vehicleShooter = -2; ApplyDamageToVehicle((size_t)g_playerVehicle, 1.0e6f, placed, "out of bounds"); }
                    else applySoldierDamage(1.0e6f, "out of bounds");
                }
            }
            if (!UiPausesGame()) UpdateAmbienceDecision(soldier.position);
            if (!UiPausesGame()) UpdateMusicDecision(g_missionOver, g_missionWinningTeam, soldier.team);
            if (!UiPausesGame()) CampSkipTick(deltaSec);
            if (!UiPausesGame()) CampAmbientMusicTick(soldier.team);
            if (!UiPausesGame())
            {
                UpdateBleedingVO(soldier.team, deltaSec);
                UpdateLowReinforcementsVO(soldier.team);
                UpdateOutOfBoundsVO(soldier.team, g_boundsWarnT >= 0.0f);
                g_playerClassName = soldier.loadoutClass;
                UpdateBattleChatter(deltaSec, placed);
                UpdateSquadOrderVoice(placed);
            }
            if (g_missionOver)
            {
                if (g_matchOverAutoRestartTimer < 0.0f)
                {
                    if (g_gameRules == 2 && g_missionWinningTeam == soldier.team)
                    {
                        int idx = -1; char nm[64] = { 0 };
                        if (FILE* cf = fopen(ProfileFile("campaign.txt", SHELL_CAMPAIGN_SAVE).c_str(), "rb")) { if (fscanf(cf, "lastmission %d %63s", &idx, nm) != 2) idx = -1; fclose(cf); }
                        if (idx >= 0 && strcasecmp(nm, g_map.mission.c_str()) == 0 && idx < 17)
                        {
                            if (FILE* cf = fopen(ProfileFile("campaign.txt", SHELL_CAMPAIGN_SAVE).c_str(), "wb")) { fprintf(cf, "lastmission %d -\n", idx + 1); fclose(cf); }
                            checkpointf("CAMPNEXT campaign \"%s\" (#%d) won - the campaign screen opens on #%d next", nm, idx, idx + 1);
                        }
                    }
                    if (g_gcBattle.active)
                    {
                        const int wt = g_missionWinningTeam;
                        const std::string side = (wt >= 1 && (size_t)wt < g_teams.size()) ? g_teams[(size_t)wt].name : std::string();
                        if (FILE* rf = fopen(GC_RESULT_PATH, "wb")) { fprintf(rf, "mission %s\nwinner %s\n", g_map.mission.c_str(), side.c_str()); fclose(rf); }
                        checkpointf("GALCON3 battle over: team %d \"%s\" won %s - result written for the galaxy screen", wt, side.c_str(), g_map.mission.c_str());
                    }
                    g_matchOverAutoRestartTimer = 8.0f;
                    while (UiIsActive()) UiPop();
                    UiScreenState es; es.id = UI_SCREEN_MISSIONEND; es.title = "Mission End"; es.pausesGame = true;
                    UiPush(es);
                }
                else
                {
                    g_matchOverAutoRestartTimer -= deltaSec;
                    static bool s_endMoviePlayed = false;
                    if (!g_missionOver) s_endMoviePlayed = false;
                    if (g_matchOverAutoRestartTimer <= 0.0f && !s_endMoviePlayed && g_gameRules == 2 && g_missionWinningTeam == 1
                        && !g_campEndMovie.name.empty())
                    {
                        s_endMoviePlayed = true;
                        IgmQueue(g_campEndMovie.mvs.c_str(), g_campEndMovie.name.c_str());
                        g_matchOverAutoRestartTimer = 0.5f;
                    }
                    else if (g_matchOverAutoRestartTimer <= 0.0f) { s_endMoviePlayed = false; if (g_fromShell) LeaveMission(true); else restartMatch(false); }
                }
            }
            else
            {
                g_matchOverAutoRestartTimer = -1.0f;
            }
            if (aiKilledPlayer) beginSoldierDeath(g_lastPlayerAttackerPos);
        }
        if (firstFrame) logLoadTiming("M532 first frame - AI combat updated");

        const bool playerPresencePushed = soldierControlMode && g_playerVehicle < 0 && !soldier.dying && !ConquestAuditParkPlayer();
        if (playerPresencePushed)
        {
            PlacedInstance playerPresence;
            playerPresence.modelIndex = MODEL_LOAD_FAILED;
            playerPresence.position = soldier.position;
            playerPresence.team = soldier.team;
            placed.push_back(playerPresence);
        }

        if (firstFrame) logLoadTiming("M532 first frame - about to update command posts");
        phaseT0 = sceKernelGetProcessTimeWide();
        if (!PauseAllFrozen())
        for (CommandPostState& cp : g_commandPosts)
        {
            UpdateCommandPost(cp, placed, deltaSec);
        }
        usCPTick += sceKernelGetProcessTimeWide() - phaseT0;
        SpkMark(4);
        if (firstFrame) logLoadTiming("M532 first frame - command posts updated");

        if (playerPresencePushed) placed.pop_back();
        if (!PauseAllFrozen())
        {
        for (int ci : g_cpCapturedEvents)
        {
            const CommandPostState& cp = g_commandPosts[(size_t)ci];
            const bool playerThere = playerPresencePushed && soldier.team == cp.team
                && PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, soldier.position);
            if (playerThere) AwardPoints(-1, PS_CON_CAPTURE);
            for (size_t ui = 0; ui < g_aiUnits.size(); ++ui)
            {
                const AIUnitState& au = g_aiUnits[ui];
                if (au.placedIndex >= placed.size() || au.life != AI_LIFE_ALIVE) continue;
                const PlacedInstance& pi = placed[au.placedIndex];
                if (pi.team != cp.team || pi.inVehicle) continue;
                if (PointInRegion(cp.captureRegionPos, cp.captureRegionRot, cp.captureRegionSize, cp.captureRegionType, pi.position))
                    AwardPoints((int)ui, PS_CON_ASSIST);
            }
        }
        g_cpCapturedEvents.clear();
        }

        phaseT0 = sceKernelGetProcessTimeWide();
        if (!PauseAllFrozen()) TickMissionTimers(deltaSec);
        if (!UiPausesGame()) UpdateWorldAnimations(deltaSec);
        if (!UiPausesGame()) UpdateDoors(deltaSec, placed, uniqueModels, soldier.position, !soldier.dying);
        usCPTick += sceKernelGetProcessTimeWide() - phaseT0;
        SpkMark(4);
        if (firstFrame) logLoadTiming("M532 first frame - mission timers ticked");

        bool soldierAppended = false;
        size_t rocketsAppended = 0;
        if ((g_missileModelIndex != (size_t)-1 && g_missileModelIndex < uniqueModels.size())
            || (g_grenadeModelIndex != (size_t)-1 && g_grenadeModelIndex < uniqueModels.size()))
        {
            for (const ActiveTracer& tr : g_activeTracers)
            {
                if (!tr.isRocket) continue;
                const float frontDist = fminf(tr.totalDist, REAL_BOLT_VELOCITY * tr.elapsed);
                PlacedInstance rocketPi;
                rocketPi.modelIndex = g_missileModelIndex;
                rocketPi.position = Vector3(tr.origin.m_X + tr.dir.m_X * frontDist,
                                            tr.origin.m_Y + tr.dir.m_Y * frontDist,
                                            tr.origin.m_Z + tr.dir.m_Z * frontDist);
                const float ryaw = atan2f(-tr.dir.m_X, -tr.dir.m_Z);
                const float rh = ryaw * 0.5f;
                rocketPi.rotation = Vector4(0.0f, sinf(rh), 0.0f, cosf(rh));
                rocketPi.team = -1;
                placed.push_back(rocketPi);
                rocketsAppended++;
            }
            for (const ActiveOrdnance& o : g_activeOrdnance)
            {
                if (o.visualOnly) continue;
                if (o.tracerSerial != 0) continue;
                PlacedInstance ordPi;
                size_t realOrdModel = (size_t)-1;
                if (o.weaponIndex >= 0 && (size_t)o.weaponIndex < g_weaponTable.size())
                    realOrdModel = g_weaponTable[(size_t)o.weaponIndex].ordModelIndex;
                if (realOrdModel != (size_t)-1)
                    ordPi.modelIndex = realOrdModel;
                else
                    ordPi.modelIndex = (o.isThrown && g_grenadeModelIndex != (size_t)-1)
                                     ? g_grenadeModelIndex : g_missileModelIndex;
                if (ordPi.modelIndex == (size_t)-1) continue;
                ordPi.position = o.pos;
                float dx = o.vel.m_X, dz = o.vel.m_Z;
                const float ryaw = (fabsf(dx) + fabsf(dz) > 0.0001f) ? atan2f(-dx, -dz) : 0.0f;
                const float rh = ryaw * 0.5f;
                ordPi.rotation = Vector4(0.0f, sinf(rh), 0.0f, cosf(rh));
                ordPi.team = -1;
                ordPi.isActiveOrdnance = true;
                placed.push_back(ordPi);
                rocketsAppended++;
            }
        }

        size_t aiWeaponsAppended = 0;
        g_flashDraws.clear();
        {
            static std::map<std::string, std::string> s_aiWeaponCensus;
            const size_t livingCount = placed.size();
            for (size_t pIdx = 0; pIdx < livingCount && SaberTokenRead("attachdbg"); ++pIdx)
            {
                const PlacedInstance& pi = placed[pIdx];
                if (!pi.isSoldier || pi.team < 0 || pi.inVehicle) continue;
                char why[160];
                const char* wname = (pi.weaponIndex >= 0 && (size_t)pi.weaponIndex < g_weaponTable.size()) ? g_weaponTable[(size_t)pi.weaponIndex].name.c_str() : "-";
                if (pi.weaponIndex < 0 || (size_t)pi.weaponIndex >= g_weaponTable.size()) snprintf(why, sizeof(why), "weaponIndex %d", pi.weaponIndex);
                else if (g_weaponTable[(size_t)pi.weaponIndex].modelIsIconOnly) snprintf(why, sizeof(why), "iconOnly");
                else
                {
                    const size_t wm = g_weaponTable[(size_t)pi.weaponIndex].modelIndex;
                    if (wm >= uniqueModels.size()) snprintf(why, sizeof(why), "model %u out of range", (unsigned)wm);
                    else if (uniqueModels[wm].debugName.rfind("hud_", 0) == 0) snprintf(why, sizeof(why), "hud_ model \"%s\"", uniqueModels[wm].debugName.c_str());
                    else if (pi.modelIndex >= uniqueModels.size()) snprintf(why, sizeof(why), "body out of range");
                    else if (!uniqueModels[pi.modelIndex].hpWeaponsValid) snprintf(why, sizeof(why), "body has no hp_weapons");
                    else snprintf(why, sizeof(why), "drawn model %u \"%s\"", (unsigned)wm, uniqueModels[wm].debugName.c_str());
                }
                snprintf(why + strlen(why), sizeof(why) - strlen(why), " [%s]", wname);
                s_aiWeaponCensus[pi.unitClass] = why;
            }
            static float s_cenT = 0.0f; s_cenT += deltaSec;
            if (SaberTokenRead("attachdbg") && s_cenT >= 2.0f && !s_aiWeaponCensus.empty())
            {
                s_cenT = 0.0f;
                for (const auto& kv : s_aiWeaponCensus)
                    checkpointf("ATTACH aiweapon class \"%s\": %s", kv.first.c_str(), kv.second.c_str());
            }
        }
        {
            static bool s_handCensusDone = false;
            if (!s_handCensusDone && SaberTokenRead("handcensus"))
            {
                s_handCensusDone = true;
                checkpointf("HANDCENSUS classes %u (one line per soldier class)", (unsigned)g_unitClassLoadout.size());
                for (const auto& kv : g_unitClassLoadout)
                {
                    const std::string& cls = kv.first;
                    const UnitLoadout& lo = kv.second;
                    const int wi = lo.slotWeapon.empty() ? -1 : lo.slotWeapon[0];
                    size_t body = MODEL_LOAD_FAILED;
                    auto bit = g_classBodyModel.find(cls);
                    if (bit != g_classBodyModel.end()) body = bit->second;
                    const bool bodyOk = body < uniqueModels.size();
                    const bool bodyHpw = bodyOk && uniqueModels[body].hpWeaponsValid;
                    const bool wValid = (wi >= 0 && (size_t)wi < g_weaponTable.size());
                    const char* wn = wValid ? g_weaponTable[(size_t)wi].name.c_str() : "-";
                    const bool iconOnly = wValid && g_weaponTable[(size_t)wi].modelIsIconOnly;
                    const size_t wm = wValid ? g_weaponTable[(size_t)wi].modelIndex : MODEL_LOAD_FAILED;
                    const bool wOk = wm < uniqueModels.size();
                    unsigned segs = wOk ? (unsigned)uniqueModels[wm].segments.size() : 0u, vbos = 0u;
                    if (wOk) for (const SegmentData& sd : uniqueModels[wm].segments) if (sd.interleavedVbo != 0 || sd.skinVbo != 0) ++vbos;
                    std::string geom = "-";
                    { auto git = g_weaponGeometry.find(wn); if (git != g_weaponGeometry.end()) geom = git->second; }
                    checkpointf("HANDCENSUS class \"%s\" body %u \"%s\" hpw %d cache %d attachIdx %d | weapon \"%s\" geom \"%s\" model %u \"%s\" loaded %d iconOnly %d segs %u vbo %u",
                        cls.c_str(), (unsigned)body, bodyOk ? uniqueModels[body].debugName.c_str() : "-", (int)bodyHpw,
                        bodyOk ? (int)uniqueModels[body].boneCacheBuilt : -1, bodyOk ? uniqueModels[body].attachBoneIdx : -2,
                        wn, geom.c_str(), (unsigned)wm, wOk ? uniqueModels[wm].debugName.c_str() : "-",
                        (int)(wOk && wm != MODEL_LOAD_FAILED), (int)iconOnly, segs, vbos);
                }
            }
        }
        {
            const size_t livingCount = placed.size();
            for (size_t pIdx = 0; pIdx < livingCount; ++pIdx)
            {
                const PlacedInstance& pi = placed[pIdx];
                if (!pi.isSoldier || pi.team < 0 || pi.inVehicle) continue;
                if (pi.weaponIndex < 0 || (size_t)pi.weaponIndex >= g_weaponTable.size()) continue;
                if (g_weaponTable[(size_t)pi.weaponIndex].modelIsIconOnly) continue;
                const size_t wModel = g_weaponTable[(size_t)pi.weaponIndex].modelIndex;
                if (wModel < uniqueModels.size() && uniqueModels[wModel].debugName.rfind("hud_", 0) == 0) continue;
                if (wModel == (size_t)-1 || wModel >= uniqueModels.size()) continue;
                if (pi.modelIndex >= uniqueModels.size()) continue;
                const ModelData& bodyMd = uniqueModels[pi.modelIndex];
                const std::string hiltBone = MeleePrimaryHiltBone(g_weaponTable[(size_t)pi.weaponIndex]);
                if (!bodyMd.hpWeaponsValid && hiltBone.empty()) continue;

                PlacedInstance wPi;
                wPi.modelIndex = wModel;
                wPi.cullRadius = bodyMd.boundRadius;
                if (!hiltBone.empty())
                {
                    if (!MeleeHiltPose(pi, bodyMd, hiltBone, wPi.position, wPi.rotation)) continue;
                }
                else
                {
                Vector3 off = QuatRotateVector(pi.rotation, bodyMd.hpWeapons.position);
                wPi.position = Vector3(pi.position.m_X + off.m_X,
                                       pi.position.m_Y + off.m_Y,
                                       pi.position.m_Z + off.m_Z);
                wPi.rotation = QuatMultiply(pi.rotation, bodyMd.hpWeapons.rotation);
                }
                wPi.team = pi.team;
                if (pi.flashEnd > g_flashClock)
                {
                    const ModelData& fwm = uniqueModels[wModel];
                    const Vector3 to = fwm.hpFireValid ? QuatRotateVector(wPi.rotation, fwm.hpFire) : Vector3(0.0f, 0.0f, 0.0f);
                    QueueMuzzleFlash(g_weaponTable[(size_t)pi.weaponIndex], pi.flashEnd,
                                     Vector3(wPi.position.m_X + to.m_X, wPi.position.m_Y + to.m_Y, wPi.position.m_Z + to.m_Z), pi.flashDir);
                }
                const PlacedInstance piCopy = pi;
                placed.push_back(wPi);
                aiWeaponsAppended++;
                aiWeaponsAppended += AppendMeleeHilts(placed, piCopy, bodyMd, g_weaponTable[(size_t)piCopy.weaponIndex], placed.size() - 1);
            }
        }
        {
            const size_t livingCount = placed.size();
            for (size_t pIdx = 0; pIdx < livingCount; ++pIdx)
            {
                const PlacedInstance& pi = placed[pIdx];
                if (!pi.isSoldier || pi.team < 0 || pi.inVehicle) continue;
                bool air = false, hover = false; int pose = -1;
                for (const AIUnitState& au2 : g_aiUnits)
                    if (au2.placedIndex == pIdx) { air = au2.flyer && au2.airborne && au2.life == AI_LIFE_ALIVE; pose = (int)au2.currentPose; hover = au2.currentPose == AIPOSE_HOVER; break; }
                const PlacedInstance piWings = pi;
                aiWeaponsAppended += AppendJetWings(placed, uniqueModels, pIdx, piWings.unitClass, piWings.position, piWings.rotation,
                                                    piWings.modelIndex, piWings.team, air, camPos, deltaSec, hover, pose);
            }
        }

        bool weaponAppended = false;
        Vector3 playerSeatPos; bool playerSeatShown = false, playerDriverShown = false;
        if (g_playerVehicle >= 0 && g_playerSeat >= 1)
        {
            auto sd2 = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls);
            if (sd2 != g_vehicleClassDefs.end())
                playerSeatShown = ((size_t)g_playerSeat > sd2->second.gunSeats.size() || sd2->second.gunSeats[(size_t)g_playerSeat - 1].pilotExposed || g_seatVisOldDbg || g_seatTiltOldDbg)
                                  && GunnerSeatWorld(g_vehicles[(size_t)g_playerVehicle], sd2->second, g_playerSeat, uniqueModels, placed, playerSeatPos);
        }
        else if (g_playerVehicle >= 0 && g_playerSeat == 0)
        {
            auto sd2 = g_vehicleClassDefs.find(g_vehicles[(size_t)g_playerVehicle].cls);
            if (sd2 != g_vehicleClassDefs.end())
                playerSeatShown = playerDriverShown = (sd2->second.drvPilotExposed || g_seatVisOldDbg || g_seatTiltOldDbg) && DriverSeatWorld(g_vehicles[(size_t)g_playerVehicle], sd2->second, uniqueModels, placed, playerSeatPos);
        }
        const bool playerBodyShown = !(UiSpawnFlowActive() && !soldier.dying) && !g_heroSwapHidden && !g_playerPilotDeleted;
        if (soldierControlMode && playerBodyShown && soldierModelIndex != MODEL_LOAD_FAILED && (g_playerVehicle < 0 || playerSeatShown))
        {
            PlacedInstance soldierPi;
            soldierPi.modelIndex = soldierModelIndex;
            soldierPi.position = playerSeatShown ? playerSeatPos : soldier.position;
            float modelYaw = (playerSeatShown ? g_vehicles[(size_t)g_playerVehicle].yaw + (playerDriverShown ? 0.0f : g_vehicles[(size_t)g_playerVehicle].gunYaw[g_playerSeat - 1])
                                              : soldier.renderBodyYaw) + 3.14159265f;
            const bool seatRot = playerSeatShown;
            float halfYaw = modelYaw * 0.5f;
            soldierPi.rotation = Vector4(0.0f, sinf(halfYaw), 0.0f, cosf(halfYaw));
            if (seatRot)
            {
                soldierPi.rotation = playerDriverShown ? placed[g_vehicles[(size_t)g_playerVehicle].placedIndex].rotation
                                                       : GunnerSeatRotation(g_vehicles[(size_t)g_playerVehicle], g_playerSeat, placed);
                ModelData& pmd = uniqueModels[soldierModelIndex];
                if (g_humanBank4 != nullptr && pmd.bindBones.Size() > 0)
                {
                    List<Bone> gb = pmd.bindBones;
                    const VehicleClassDef& cd = g_vehicleClassDefs[g_vehicles[(size_t)g_playerVehicle].cls];
                    static const VehicleClassDef::GunSeat s_noSeat;
                    const VehicleClassDef::GunSeat& pgs = (!playerDriverShown && g_playerSeat >= 1 && (size_t)g_playerSeat <= cd.gunSeats.size())
                                                          ? cd.gunSeats[(size_t)g_playerSeat - 1] : s_noSeat;
                    const std::string& seatAnim = playerDriverShown ? cd.drvPilotAnimation : pgs.pilotAnimation;
                    const bool oneFrame = !seatAnim.empty();
                    const CRCChecksum pc = oneFrame ? CRC::CalcLowerCRC(("human_" + seatAnim).c_str())
                                         : (!pgs.pilot9Pose.empty() ? CRC::CalcLowerCRC(("human_" + pgs.pilot9Pose).c_str()) : ANIM_MINIGUN_9POSE);
                    float nf1 = 4.0f, nf2 = 4.0f, nw = 0.0f;
                    if (!oneFrame && !playerDriverShown) SeatNinePoseFrames(g_vehicles[(size_t)g_playerVehicle], pgs, g_playerSeat - 1, nf1, nf2, nw);
                    ApplyAnimationToSkeleton(gb, *g_humanBank4, pc, oneFrame ? 0.0f : nf1, nullptr, 0.0f, true);
                    if (!oneFrame && nw > 0.001f)
                    {
                        List<Bone> gb2 = pmd.bindBones;
                        ApplyAnimationToSkeleton(gb2, *g_humanBank4, pc, nf2, nullptr, 0.0f, true);
                        for (size_t bi = 0; bi < gb.Size() && bi < gb2.Size(); ++bi)
                        {
                            gb[bi].m_Rotation = QuatSlerp(gb[bi].m_Rotation, gb2[bi].m_Rotation, nw);
                            gb[bi].m_Position = Vector3(gb[bi].m_Position.m_X + (gb2[bi].m_Position.m_X - gb[bi].m_Position.m_X) * nw,
                                                        gb[bi].m_Position.m_Y + (gb2[bi].m_Position.m_Y - gb[bi].m_Position.m_Y) * nw,
                                                        gb[bi].m_Position.m_Z + (gb2[bi].m_Position.m_Z - gb[bi].m_Position.m_Z) * nw);
                        }
                    }
                    ReskinModelFromBones(pmd, gb, 0, nullptr, nullptr);
                }
            }
            if (g_ballGunnerDbg && g_ballGunnerMountSeat == g_playerSeat && (size_t)g_playerVehicle < g_vehicles.size())
            {
                static float s_bgbT = 0.0f; s_bgbT += deltaSec;
                if (s_bgbT >= 0.25f)
                {
                    s_bgbT = 0.0f;
                    const VehicleState& bgv = g_vehicles[(size_t)g_playerVehicle];
                    const Vector4 hullQ = placed[bgv.placedIndex].rotation;
                    const Vector3 mzL = QuatRotateVector(g_ballGunnerMountQ, Vector3(0.0f, 0.0f, 1.0f));
                    const Vector3 myL = QuatRotateVector(g_ballGunnerMountQ, Vector3(0.0f, 1.0f, 0.0f));
                    const Vector3 mzW = QuatRotateVector(hullQ, mzL);
                    const Vector3 myW = QuatRotateVector(hullQ, myL);
                    const Vector3 rzW = QuatRotateVector(soldierPi.rotation, Vector3(0.0f, 0.0f, 1.0f));
                    const Vector3 ryW = QuatRotateVector(soldierPi.rotation, Vector3(0.0f, 1.0f, 0.0f));
                    const float dz = fmaxf(-1.0f, fminf(1.0f, mzW.m_X * rzW.m_X + mzW.m_Y * rzW.m_Y + mzW.m_Z * rzW.m_Z));
                    const float dy = fmaxf(-1.0f, fminf(1.0f, myW.m_X * ryW.m_X + myW.m_Y * ryW.m_Y + myW.m_Z * ryW.m_Z));
                    checkpointf("BALLGUNNER body seat %d \"%s\" | seat yaw %.1f pitch %.1f | mount/hull +Z (%.2f,%.2f,%.2f) +Y (%.2f,%.2f,%.2f) | body +Z (%.2f,%.2f,%.2f) +Y (%.2f,%.2f,%.2f) | fwd err %.2f deg up err %.2f deg | DRAWN",
                                g_playerSeat, bgv.cls.c_str(), bgv.gunYaw[g_playerSeat - 1] * 57.29578f, bgv.gunPitch[g_playerSeat - 1] * 57.29578f,
                                mzW.m_X, mzW.m_Y, mzW.m_Z, myW.m_X, myW.m_Y, myW.m_Z,
                                rzW.m_X, rzW.m_Y, rzW.m_Z, ryW.m_X, ryW.m_Y, ryW.m_Z,
                                acosf(dz) * 57.29578f, acosf(dy) * 57.29578f);
                }
            }
            soldierPi.team = soldier.team;
            soldierPi.unitClass = g_playerLoadoutClass;
            placed.push_back(soldierPi);
            g_playerPlacedIdx = placed.size() - 1;
            soldierAppended = true;

            const bool saberAway = g_saberThrow.active && g_playerWeaponValid && g_playerWeapon.isMelee;
            if (saberAway && g_saberThrow.hasRot && g_weaponModelIndex != (size_t)-1)
            {
                PlacedInstance tPi; tPi.modelIndex = g_weaponModelIndex; tPi.position = g_saberThrow.pos; tPi.rotation = SaberThrowRot(g_saberThrow); tPi.team = soldier.team;
                placed.push_back(tPi);
                g_playerWeaponPlacedIdx = placed.size() - 1;
                weaponAppended = true;
            }
            const std::string playerHiltBone = g_playerWeaponValid ? MeleePrimaryHiltBone(g_playerWeapon) : std::string();
            if ((hpWeaponsFound || !playerHiltBone.empty()) && g_weaponModelIndex != (size_t)-1 && !soldier.isDroideka && !saberAway)
            {
                PlacedInstance weaponPi;
                weaponPi.modelIndex = g_weaponModelIndex;
                if (soldierModelIndex < uniqueModels.size()) weaponPi.cullRadius = uniqueModels[soldierModelIndex].boundRadius;
                Vector3 rotatedOffset = QuatRotateVector(soldierPi.rotation, hpWeaponsTransform.position);
                weaponPi.position = Vector3(
                    soldierPi.position.m_X + rotatedOffset.m_X,
                    soldierPi.position.m_Y + rotatedOffset.m_Y,
                    soldierPi.position.m_Z + rotatedOffset.m_Z);
                weaponPi.rotation = QuatMultiply(soldierPi.rotation, hpWeaponsTransform.rotation);
                weaponPi.team = soldier.team;
                if (g_noPlayerWeaponDbg) weaponPi.modelIndex = (size_t)-1;
                placed.push_back(weaponPi);
                g_playerWeaponPlacedIdx = placed.size() - 1;
                if (g_playerWeaponValid && soldierModelIndex < uniqueModels.size())
                    g_playerHiltsAppended = AppendMeleeHilts(placed, PlacedInstance(soldierPi), uniqueModels[soldierModelIndex], g_playerWeapon, placed.size() - 1);

                const ModelData& wMd = uniqueModels[g_weaponModelIndex];
                const Vector3 tipOff = wMd.hpFireValid ? QuatRotateVector(weaponPi.rotation, wMd.hpFire) : Vector3(0.0f, 0.0f, 0.0f);
                const Vector3 tip(weaponPi.position.m_X + tipOff.m_X, weaponPi.position.m_Y + tipOff.m_Y, weaponPi.position.m_Z + tipOff.m_Z);
                if (g_playerWeaponValid) QueueMuzzleFlash(g_playerWeapon, g_playerFlashEnd, tip, g_playerFlashDir);
                for (ActiveTracer& t : g_activeTracers)
                {
                    if (!t.playerAnchor) continue;
                    t.playerAnchor = false;
                    const Vector3 end(t.origin.m_X + t.dir.m_X * t.totalDist, t.origin.m_Y + t.dir.m_Y * t.totalDist, t.origin.m_Z + t.dir.m_Z * t.totalDist);
                    const Vector3 d(end.m_X - tip.m_X, end.m_Y - tip.m_Y, end.m_Z - tip.m_Z);
                    const float len = sqrtf(d.m_X * d.m_X + d.m_Y * d.m_Y + d.m_Z * d.m_Z);
                    if (len < 0.01f) continue;
                    t.origin = tip;
                    t.dir = Vector3(d.m_X / len, d.m_Y / len, d.m_Z / len);
                    t.totalDist = len;
                }
                weaponAppended = true;
                if (SaberTokenRead("attachdbg"))
                {
                    static float s_wd = 0.0f; s_wd += deltaSec;
                    if (s_wd >= 1.0f)
                    {
                        s_wd = 0.0f;
                        checkpointf("ATTACH weapon: class \"%s\" model %u \"%s\" segs %u iconOnly %d body %u \"%s\" hpBone %d | grip (%.2f,%.2f,%.2f) world (%.2f,%.2f,%.2f) | mesh box centre (%.2f,%.2f,%.2f) r %.2f",
                                    g_playerLoadoutClass.c_str(), (unsigned)g_weaponModelIndex, wMd.debugName.c_str(),
                                    (unsigned)wMd.segments.size(), (int)g_playerWeapon.modelIsIconOnly,
                                    (unsigned)soldierModelIndex, uniqueModels[soldierModelIndex].debugName.c_str(),
                                    (int)uniqueModels[soldierModelIndex].hpWeaponsValid,
                                    hpWeaponsTransform.position.m_X, hpWeaponsTransform.position.m_Y, hpWeaponsTransform.position.m_Z,
                                    weaponPi.position.m_X, weaponPi.position.m_Y, weaponPi.position.m_Z,
                                    wMd.boundCenter.m_X, wMd.boundCenter.m_Y, wMd.boundCenter.m_Z, wMd.boundRadius);
                        {
                            BoneWorldTransform rb; const bool rbok = AttachRibcageBone(uniqueModels[soldierModelIndex], rb);
                            checkpointf("ATTACH thrust point: ribcage %s (%.3f,%.3f,%.3f) vs the port's old point (0.000,1.300,-0.250 behind) = %.2f m apart",
                                        rbok ? "bone" : "MISSING", rb.position.m_X, rb.position.m_Y, rb.position.m_Z,
                                        rbok ? sqrtf(rb.position.m_X * rb.position.m_X + (rb.position.m_Y - 1.3f) * (rb.position.m_Y - 1.3f)
                                                     + (rb.position.m_Z + 0.25f) * (rb.position.m_Z + 0.25f)) : -1.0f);
                        }
                        for (size_t ws = 0; ws < wMd.segments.size(); ++ws)
                        {
                            const SegmentData& wd = wMd.segments[ws];
                            checkpointf("ATTACH   weapon seg %u \"%s\": texId %u %ux%u verts %u idx %u | normals %d skin %d gpuSkin %d glow %d transp %d baked %u",
                                        (unsigned)ws, wd.texName.c_str(), (unsigned)wd.texId, (unsigned)wd.tw, (unsigned)wd.th,
                                        (unsigned)wd.vCount, (unsigned)wd.iCount, (int)(wd.normals != nullptr),
                                        (int)(wd.vertexBoneIndices != nullptr), (int)wMd.gpuSkin,
                                        (int)wd.glow, (int)wd.transparent, (unsigned)wd.bakedColors.size());
                        }
                    }
                }
            }
            else if (SaberTokenRead("attachdbg"))
            {
                static float s_wd2 = 0.0f; s_wd2 += deltaSec;
                if (s_wd2 >= 1.0f)
                {
                    s_wd2 = 0.0f;
                    checkpointf("ATTACH weapon SKIPPED: class \"%s\" weapon model %u iconOnly %d body %u hpFound %d hilt \"%s\" droideka %d saberAway %d | body cache %d attachIdx %d",
                                g_playerLoadoutClass.c_str(), (unsigned)g_weaponModelIndex, (int)g_playerWeapon.modelIsIconOnly,
                                (unsigned)soldierModelIndex, (int)hpWeaponsFound, playerHiltBone.c_str(),
                                (int)soldier.isDroideka, (int)saberAway,
                                (soldierModelIndex < uniqueModels.size()) ? (int)uniqueModels[soldierModelIndex].boneCacheBuilt : -1,
                                (soldierModelIndex < uniqueModels.size()) ? uniqueModels[soldierModelIndex].attachBoneIdx : -2);
                }
            }
        }

        size_t menuUnitsAppended = 0;
        static float s_ringRot = 0.0f; static bool s_ringWas = false;
        if (!(UiSpawnFlowActive() && UiTop()->id == UI_SCREEN_UNIT)) s_ringWas = false;
        if (UiSpawnFlowActive() && (UiTop()->id == UI_SCREEN_FACTION || UiTop()->id == UI_SCREEN_UNIT))
        {
            const UiScreenState& ms = *UiTop();
            struct MenuUnit { std::string cls; float sx; float D = 3.8f; float dx = 0.0f; };
            std::vector<MenuUnit> shown;
            float feetY = 0.765f;
            if (ms.id == UI_SCREEN_FACTION)
            {
                const int t = (ms.cursor == 1) ? 2 : 1;
                if ((size_t)t < g_teams.size() && !g_teams[(size_t)t].unitClasses.empty())
                    shown.push_back({ g_teams[(size_t)t].unitClasses[0], 0.405f });
            }
            else if (!g_uiUnitRoster.empty())
            {
                feetY = 0.73f;
                const int n = (int)g_uiUnitRoster.size(), c = ms.cursor;
                const float nf = (float)n;
                if (!s_ringWas) s_ringRot = (float)c;
                s_ringWas = true;
                float rd = (float)c - s_ringRot;
                while (rd >  nf * 0.5f) rd -= nf;
                while (rd < -nf * 0.5f) rd += nf;
                s_ringRot += rd * fminf(1.0f, 7.0f * deltaSec);
                while (s_ringRot < 0.0f) s_ringRot += nf;
                while (s_ringRot >= nf) s_ringRot -= nf;
                const float ringR = fminf(0.75f, 0.15f * (float)n);
                for (int i = 0; i < n; ++i)
                {
                    float rel = (float)i - s_ringRot;
                    while (rel >  nf * 0.5f) rel -= nf;
                    while (rel < -nf * 0.5f) rel += nf;
                    const float th = rel * 6.2831853f / nf;
                    MenuUnit mu; mu.cls = g_uiUnitRoster[(size_t)i]; mu.sx = 0.25f;
                    mu.dx = ringR * sinf(th); mu.D = 3.8f + ringR * (1.0f - cosf(th));
                    shown.push_back(mu);
                }
            }
            const float tanWorld = tanf(CurrentThirdPersonFovDeg() * 0.5f * 3.14159265f / 180.0f);
            const float tanV = tanf(g_menuUnitFovDeg * 0.5f * 3.14159265f / 180.0f);
            const float kD = tanWorld / tanV;
            const float D = 3.8f * kD;
            for (MenuUnit& mu : shown) { mu.D *= kD; mu.dx *= kD; }
            const float tanH = tanV * (float)SCREEN_W / (float)SCREEN_H;
            const Vector3 cf = GetForward(camYaw, camPitch), cr = GetRight(camYaw);
            const Vector3 cu(cr.m_Y * cf.m_Z - cr.m_Z * cf.m_Y, cr.m_Z * cf.m_X - cr.m_X * cf.m_Z, cr.m_X * cf.m_Y - cr.m_Y * cf.m_X);
            static float s_menuAnimClock = 0.0f;
            s_menuAnimClock += deltaSec;
            for (const MenuUnit& mu : shown)
            {
                auto bm = g_classBodyModel.find(mu.cls);
                if (bm == g_classBodyModel.end() || bm->second == MODEL_LOAD_FAILED || bm->second >= uniqueModels.size()) continue;
                ModelData& umd = uniqueModels[bm->second];
                if (umd.bindBones.Size() == 0) continue;
                std::string charType;
                for (const PlacedInstance& pp : placed) if (pp.unitClass == mu.cls) { charType = pp.animCharacterType; break; }
                const int wt = g_bazookaBodyModels.count(bm->second) ? AWT_BAZOOKA : AWT_RIFLE;
                const LayeredAnim& la = ResolveSoldierAnimForCharacter(ACAT_MOVEMENT, charType.empty() ? nullptr : charType.c_str(), wt, AP_STAND, "idle_emote");
                List<Bone> mb = umd.bindBones;
                uint32_t dekaFrames = 0, dekaBones = 0;
                if (mu.cls == "cis_inf_droideka" && g_droidekaAnimBank != nullptr
                    && g_droidekaAnimBank->GetAnimationMetadata(ANIM_DROIDEKA_IDLE, dekaFrames, dekaBones) && dekaFrames > 0)
                    ApplyAnimationToSkeleton(mb, *g_droidekaAnimBank, ANIM_DROIDEKA_IDLE, (uint16_t)((uint32_t)(s_menuAnimClock * 30.0f) % dekaFrames));
                else if (la.valid && la.base.valid && la.base.bank != nullptr && la.base.frames > 0)
                    ApplyAnimationToSkeleton(mb, *la.base.bank, la.base.crc, (uint16_t)((uint32_t)(s_menuAnimClock * 30.0f) % la.base.frames), nullptr, umd.rootScale != 1.0f ? umd.rootScale : 0.0f, true);
                BoneWorldTransform attach; bool attachFound = false;
                ReskinModelFromBones(umd, mb, HP_WEAPONS_BONE_CRC, &attach, &attachFound);
                const float lat = (mu.sx * 2.0f - 1.0f) * tanH * D + mu.dx, vert = -(feetY * 2.0f - 1.0f) * tanV * D;
                PlacedInstance upi;
                upi.modelIndex = bm->second;
                upi.position = Vector3(camPos.m_X + cf.m_X * mu.D + cr.m_X * lat + cu.m_X * vert,
                                       camPos.m_Y + cf.m_Y * mu.D + cr.m_Y * lat + cu.m_Y * vert,
                                       camPos.m_Z + cf.m_Z * mu.D + cr.m_Z * lat + cu.m_Z * vert);
                upi.rotation = ModelQuatFromFacingYaw(camYaw + 3.14159265f + 0.45f);
                {
                    const float ax = cu.m_Z, ay = 0.0f, az = -cu.m_X;
                    const float al = sqrtf(ax * ax + ay * ay + az * az);
                    const float cosA = fmaxf(-1.0f, fminf(1.0f, cu.m_Y));
                    if (al > 1e-4f)
                    {
                        const float a = acosf(cosA), sh = sinf(a * 0.5f) / al;
                        upi.rotation = QuatMultiply(Vector4(ax * sh, ay * sh, az * sh, cosf(a * 0.5f)), upi.rotation);
                    }
                }
                upi.team = soldier.team;
                upi.menuLocked = (ms.id == UI_SCREEN_UNIT) && UiUnitClassLocked(mu.cls);
                placed.push_back(upi); ++menuUnitsAppended;
                auto wq = g_unitClassWeapon.find(mu.cls);
                if (attachFound && wq != g_unitClassWeapon.end() && wq->second >= 0 && (size_t)wq->second < g_weaponTable.size()
                    && g_weaponTable[(size_t)wq->second].modelIndex != (size_t)-1
                    && !g_weaponTable[(size_t)wq->second].modelIsIconOnly)
                {
                    PlacedInstance wpi;
                    wpi.modelIndex = g_weaponTable[(size_t)wq->second].modelIndex;
                    const Vector3 ro = QuatRotateVector(upi.rotation, attach.position);
                    wpi.position = Vector3(upi.position.m_X + ro.m_X, upi.position.m_Y + ro.m_Y, upi.position.m_Z + ro.m_Z);
                    wpi.rotation = QuatMultiply(upi.rotation, attach.rotation);
                    wpi.team = soldier.team;
                    wpi.menuLocked = upi.menuLocked;
                    placed.push_back(wpi); ++menuUnitsAppended;
                }
            }
        }

        if (firstFrame) logLoadTiming("M532 first frame - about to draw placed instances");
        struct DrawInstancesPhaseCtx { decltype(OBJECT_DRAW_DIST)& OBJECT_DRAW_DIST_; decltype(aiWeaponsAppended)& aiWeaponsAppended_; decltype(animClockSec)& animClockSec_; decltype(camPitch)& camPitch_; decltype(camPos)& camPos_; decltype(camYaw)& camYaw_; decltype(culledWindow)& culledWindow_; decltype(debugCollisionOverlay)& debugCollisionOverlay_; decltype(deltaSec)& deltaSec_; decltype(drawnWindow)& drawnWindow_; decltype(frustumPlanes)& frustumPlanes_; decltype(instanceDrawCallsWindow)& instanceDrawCallsWindow_; decltype(menuUnitsAppended)& menuUnitsAppended_; decltype(phaseT0)& phaseT0_; decltype(placed)& placed_; decltype(rocketsAppended)& rocketsAppended_; decltype(soldier)& soldier_; decltype(soldierAppended)& soldierAppended_; decltype(terrainData)& terrainData_; decltype(uniqueModels)& uniqueModels_; decltype(usInstances)& usInstances_; decltype(weaponAppended)& weaponAppended_; };
        DrawInstancesPhaseCtx drawInstancesPhaseCtx{ OBJECT_DRAW_DIST, aiWeaponsAppended, animClockSec, camPitch, camPos, camYaw, culledWindow, debugCollisionOverlay, deltaSec, drawnWindow, frustumPlanes, instanceDrawCallsWindow, menuUnitsAppended, phaseT0, placed, rocketsAppended, soldier, soldierAppended, terrainData, uniqueModels, usInstances, weaponAppended };
        DrawInstancesPhase(drawInstancesPhaseCtx);
        SpkMark(5);
        if (firstFrame) logLoadTiming("M532 first frame - all instances drawn");
        struct HudCtx { decltype(camPitch)& camPitch_; decltype(camPos)& camPos_; decltype(camYaw)& camYaw_; decltype(currentFPS)& currentFPS_; decltype(deltaSec)& deltaSec_; decltype(phaseT0)& phaseT0_; decltype(placed)& placed_; decltype(soldier)& soldier_; decltype(soldierControlMode)& soldierControlMode_; decltype(uniqueModels)& uniqueModels_; decltype(usOverlay)& usOverlay_; };
        HudCtx hudCtx{ camPitch, camPos, camYaw, currentFPS, deltaSec, phaseT0, placed, soldier, soldierControlMode, uniqueModels, usOverlay };
        g_hudHiddenForPopup = UiTop() && UiTop()->id == UI_SCREEN_OBJECTIVE && !g_campPopupOld;
        DrawHudPhase(hudCtx);
        SpkMark(6);
        if (firstFrame) logLoadTiming("M532 first frame - real HUD drawn");

        if (!(g_dbgSkip & 16)) UiDraw((float)SCREEN_W, (float)SCREEN_H);

        if (g_ifUiOn) IfUiFrame(deltaSec, pad.buttons);

        if (!g_shotRequest.empty()) { SaveScreenshotTGA(g_shotRequest); g_shotRequest.clear(); }
        if (g_lsMem) LoadScreenStop();
        {
            const uint64_t now = sceKernelGetProcessTimeWide();
            if (!g_fpsCap30 || g_capVblankUs == 0 || now > g_capVblankUs + 33333u) g_capVblankUs = now;
            else if (now < g_capVblankUs) sceKernelDelayThread((SceUInt)(g_capVblankUs - now));
            g_capVblankUs += 33333u;
        }
        phaseT0 = sceKernelGetProcessTimeWide();
        vglSwapBuffers(GL_FALSE);
        usSwap += sceKernelGetProcessTimeWide() - phaseT0;
        SpkMark(7);
        if (g_twoTargets) g_worldTarget ^= 1;
        if (g_lsMem) LoadScreenFree();
        usFrameTotal += sceKernelGetProcessTimeWide() - frameT0;
        {
            const uint64_t fus = sceKernelGetProcessTimeWide() - frameT0;
            if (g_spkFrameDbg && !firstFrame)
            {
                static uint32_t s_spkFrameNo = 0;
                ++s_spkFrameNo;
                const uint64_t rus = PerfRealUs() - frameRealT0;
                checkpointf("SPKFRAME f=%u t=%.2f ms=%.2f periodic=%.1f anim=%.1f inst=%.1f overlay=%.1f swap=%.1f soldier=%.1f ai=%.1f aicombat=%.1f coll=%.1f cptick=%.1f | mid=%.2f ai2=%.2f comb=%.2f cp=%.2f instd=%.2f hud=%.2f sw=%.2f tail=%.2f",
                    (unsigned)s_spkFrameNo, g_aiClock, rus / 1000.0f, spkPeriodicUs / 1000.0f,
                    (usAnim - spk0Anim) / 1000.0f, (usInstances - spk0Inst) / 1000.0f, (usOverlay - spk0Over) / 1000.0f,
                    (usSwap - spk0Swap) / 1000.0f, (usSoldier - spk0Sold) / 1000.0f, (usAIUpdate - spk0AI) / 1000.0f,
                    (usAICombat - spk0Comb) / 1000.0f, (usCollision - spk0Coll) / 1000.0f, (usCPTick - spk0CP) / 1000.0f,
                    (g_spkMark[1] - g_spkMark[0]) / 1000.0f, (g_spkMark[2] - g_spkMark[1]) / 1000.0f,
                    (g_spkMark[3] - g_spkMark[2]) / 1000.0f, (g_spkMark[4] - g_spkMark[3]) / 1000.0f,
                    (g_spkMark[5] - g_spkMark[4]) / 1000.0f, (g_spkMark[6] - g_spkMark[5]) / 1000.0f,
                    (g_spkMark[7] - g_spkMark[6]) / 1000.0f, (PerfRealUs() - g_spkMark[7]) / 1000.0f);
                checkpointf("SPKAI f=%u units=%.2f ord=%.2f veh=%.2f tail=%.2f vupd=%.2f turr=%.2f vrest=%.2f",
                    (unsigned)s_spkFrameNo, (g_spkAiPart[0] - g_spkMark[1]) / 1000.0f,
                    (g_spkAiPart[1] - g_spkAiPart[0]) / 1000.0f, (g_spkAiPart[2] - g_spkAiPart[1]) / 1000.0f,
                    (g_spkMark[2] - g_spkAiPart[2]) / 1000.0f, (g_spkAiPart[3] - g_spkAiPart[1]) / 1000.0f,
                    (g_spkAiPart[4] - g_spkAiPart[3]) / 1000.0f, (g_spkAiPart[2] - g_spkAiPart[4]) / 1000.0f);
                if (g_vehPerfDbg)
                {
                    checkpointf("VEHPERF f=%u live=%u bodies=%u built=%u xfn=%u aabb=%u tris=%u build=%.3f dyn=%.3f dynB=%u dynTris=%u dynQ=%u dynCand=%u dynPick=%u",
                        (unsigned)s_spkFrameNo, (unsigned)g_vehHullLive, (unsigned)g_vehHullBodies, (unsigned)g_vehHullRebuilds,
                        (unsigned)g_vehHullXfN, (unsigned)g_vehHullAabbs, (unsigned)g_vehHullTris,
                        g_vehHullUs / 1000.0f, rsc::DynUs() / 1000.0f, (unsigned)rsc::DynBodiesTested(), (unsigned)rsc::DynTrisTested(),
                        (unsigned)rsc::DynQueries(), (unsigned)rsc::DynCandidates(), (unsigned)rsc::DynPicks());
                    g_vehHullUs = 0; rsc::DynUs() = 0; rsc::DynBodiesTested() = 0; rsc::DynTrisTested() = 0;
                    rsc::DynQueries() = 0; rsc::DynCandidates() = 0; rsc::DynPicks() = 0;
                    g_vehHullRebuilds = 0; g_vehHullXfN = 0; g_vehHullAabbs = 0;
                }
            }
            if (fus > 48000 && !firstFrame)
                checkpointf("M455 SPIKE frame %.0f ms: periodic %.1f anim %.1f inst %.1f overlay %.1f swap %.1f soldier %.1f ai %.1f aicombat %.1f coll %.1f | ui %d",
                    fus / 1000.0f, spkPeriodicUs / 1000.0f, (usAnim - spk0Anim) / 1000.0f, (usInstances - spk0Inst) / 1000.0f,
                    (usOverlay - spk0Over) / 1000.0f, (usSwap - spk0Swap) / 1000.0f, (usSoldier - spk0Sold) / 1000.0f,
                    (usAIUpdate - spk0AI) / 1000.0f, (usAICombat - spk0Comb) / 1000.0f, (usCollision - spk0Coll) / 1000.0f,
                    UiIsActive() ? (int)UiTop()->id : 0);
            if (fus > 48000 && !firstFrame)
                checkpointf("M455 SPIKE ai split: units %.1f (local plans %.1f) ordnance %.1f vehicles %.1f | combat abilities %.1f think %.1f fire %.1f ms", g_spkAIUnitsUs / 1000.0f,
                            g_localPlanUsThisFrame / 1000.0f, g_spkOrdUs / 1000.0f, g_spkVehUs / 1000.0f,
                            g_combatPhaseUs[0] / 1000.0f, g_combatPhaseUs[1] / 1000.0f, g_combatPhaseUs[2] / 1000.0f);
                if (fus > 48000 && !firstFrame && g_aiuWorstUnit < g_aiUnits.size())
                {
                    const AIUnitState& wu = g_aiUnits[g_aiuWorstUnit];
                    checkpointf("M456 SPIKE ai units: nav %.1f ms (%u calls) ai vehicles %.1f ms | worst unit %u \"%s\" %.1f ms life %d vehicle %d pathLen %u localPath %u",
                        g_aiuNavUs / 1000.0f, g_aiuNavCalls, g_aiuVehUs / 1000.0f, (unsigned)g_aiuWorstUnit,
                        wu.placedIndex < placed.size() ? placed[wu.placedIndex].unitClass.c_str() : "?", g_aiuWorstUs / 1000.0f,
                        (int)wu.life, wu.vehicle, (unsigned)wu.navPath.size(), (unsigned)wu.localPath.size());
                }
                if (fus > 48000 && !firstFrame)
                {
                    const bool wOk = g_rayWorstPlaced < placed.size() && placed[g_rayWorstPlaced].modelIndex < uniqueModels.size();
                    const PlacedInstance* wp = wOk ? &placed[g_rayWorstPlaced] : nullptr;
                    checkpointf("M470 SPIKE rays: %u calls, %u march steps, %u tri tests | worst instance #%u \"%s\" %u tris (solidTris %u, grid cells %u) at (%.1f,%.1f,%.1f) ray range %.1f from (%.1f,%.1f,%.1f) | placed %u",
                        g_rayCalls, g_rayMarch, g_rayTris, (unsigned)g_rayWorstPlaced, wOk ? uniqueModels[wp->modelIndex].debugName.c_str() : "-", g_rayWorstTris,
                        wOk ? (unsigned)uniqueModels[wp->modelIndex].solidTris.size() : 0u, wOk ? (unsigned)uniqueModels[wp->modelIndex].solidGrid.size() : 0u,
                        wOk ? wp->position.m_X : 0.0f, wOk ? wp->position.m_Y : 0.0f, wOk ? wp->position.m_Z : 0.0f,
                        g_rayWorstRange, g_rayWorstOrigin.m_X, g_rayWorstOrigin.m_Y, g_rayWorstOrigin.m_Z, (unsigned)placed.size());
                }
                if (g_combatWorstUs > 50000 && g_combatWorstUnit < g_aiUnits.size())
                {
                    const AIUnitState& wu = g_aiUnits[g_combatWorstUnit];
                    const bool wpOk = wu.placedIndex < placed.size();
                    const char* wcls = wpOk ? placed[wu.placedIndex].unitClass.c_str() : "?";
                    checkpointf("M456 SPIKE combat unit %u \"%s\" %.1f ms, ended in phase %d: life %d vehicle %d seat %d target %d weapon %d",
                                (unsigned)g_combatWorstUnit, wcls, g_combatWorstUs / 1000.0f, g_combatWorstPhase, (int)wu.life, wu.vehicle, wu.vehicleSeat,
                                (int)wu.haveCachedTarget, wpOk ? placed[wu.placedIndex].weaponIndex : -1);
                }
        }
        if (firstFrame)
        {
            checkpoint("checkpoint: first frame - vglSwapBuffers returned, frame complete");
            logLoadTiming("first frame complete - real total load time");
            firstFrame = false;
            UiOpenFactionSelect();
        }
    }

    return 0;
}
