#include "port_state.h"
#include "walker.h"

static void DriveWalkerVehicle(size_t vi, float moveX, float moveY, float turnIn, float pitchIn, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef,
    bool aimSteer = false,
    bool boost = false)
{
    VehicleState& v = g_vehicles[vi];
    auto dit = g_vehicleClassDefs.find(v.cls);
    if (dit == g_vehicleClassDefs.end() || v.placedIndex >= placedRef.size() || dt <= 0.0f) return;
    const VehicleClassDef& d = dit->second;
    PlacedInstance& pi = placedRef[v.placedIndex];
    const ModelData* md = (pi.modelIndex < uniqueModels.size()) ? &uniqueModels[pi.modelIndex] : nullptr;
    v.throttleIn = moveY;
    const float curSpd = sqrtf(v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ);
    float turnMax = (curSpd > 0.3f) ? d.walkForwardTurn : d.walkStoppedTurn;
    if (turnMax <= 0.0f) turnMax = (d.walkMaxTurnSpeed > 0.0f) ? d.walkMaxTurnSpeed : 0.6f;
    const float yawLim = fmaxf(fabsf(d.driverYawMin), fabsf(d.driverYawMax)) * 0.01745329f;
    if (aimSteer && d.steerAtYawLimit && yawLim > 0.01f)
    {
        const float D2R = 0.01745329f;
        const float stopTan = tanf(((d.thrustAngleToStop > 0.0f) ? d.thrustAngleToStop : 89.0f) * D2R);
        const float strafeLim = ((d.thrustAngleToStrafe > 0.0f) ? d.thrustAngleToStrafe : 87.0f) * D2R;
        const bool inPlace = stopTan * fabsf(moveY) <= fabsf(moveX) || moveX * moveX + moveY * moveY <= 0.01f;
        const float spd0 = inPlace ? d.walkStoppedTurn : d.walkForwardTurn;
        const float spd = (spd0 > 0.0f) ? spd0 : turnMax;
        const float step = 2.0f * spd * dt;
        float aimRate = (d.walkMaxTurnSpeed > 0.0f) ? d.walkMaxTurnSpeed : 1.0f;
        if (spd < aimRate && turnIn != 0.0f)
        {
            const float room = (turnIn > 0.0f) ? (yawLim - v.aimYawOff) : (yawLim + v.aimYawOff);
            const float f = fminf(1.0f, fmaxf(0.0f, room / yawLim));
            aimRate = f * aimRate + (1.0f - f) * spd;
        }
        v.aimYawOff += turnIn * aimRate * dt;
        if ((int)(&v - &g_vehicles[0]) == g_playerVehicle) v.aimYawOff += g_vehGyroYaw;
        const float limL = yawLim * (turnIn > 0.0f ? (1.0f - 0.8f * fminf(1.0f, turnIn)) : 1.0f);
        const float limR = yawLim * (turnIn < 0.0f ? (1.0f - 0.8f * fminf(1.0f, -turnIn)) : 1.0f);
        float err = 0.0f;
        if (v.aimYawOff > limL) err = v.aimYawOff - limL;
        else if (v.aimYawOff < -limR) err = v.aimYawOff + limR;
        else
        {
            float mx = moveX;
            if (d.reverseBackwardSteering && !inPlace && moveY < 0.0f) mx = -mx;
            float phi = 0.0f; bool want = false;
            if (!inPlace) { phi = fmaxf(-strafeLim, fminf(strafeLim, -atan2f(mx, fabsf(moveY)))); want = true; }
            else if (fabsf(mx) > 0.1f) { phi = (mx > 0.0f) ? -strafeLim : strafeLim; want = true; }
            if (want) err = v.aimYawOff + phi;
        }
        const float turn = fmaxf(-step, fminf(step, err));
        v.turnVel = turn / dt;
        v.yaw += turn;
        if (d.correctAimForSteering) v.aimYawOff -= turn;
        if (turnIn == 0.0f && fabsf(err) >= 0.5f * yawLim && moveY > 0.0f && moveY < 0.5f) moveY = 0.0f;
        if (inPlace) moveY = 0.0f;
    }
    else if (g_walkTurnOldDbg)
    {
        v.turnVel += (turnIn * turnMax - v.turnVel) * fminf(1.0f, 6.0f * dt);
        v.yaw += v.turnVel * dt;
    }
    else
    {
        const float stopTanAi = tanf(((d.thrustAngleToStop > 0.0f) ? d.thrustAngleToStop : 89.0f) * 0.01745329f);
        const bool stoppedAi = stopTanAi * fabsf(moveY) <= fabsf(turnIn) || moveY * moveY + turnIn * turnIn <= 0.01f;
        float rTurnSpeed = stoppedAi ? d.walkStoppedTurn : d.walkForwardTurn;
        if (rTurnSpeed <= 0.0f) rTurnSpeed = turnMax;
        const float maxTurn = dt * rTurnSpeed;
        const float halfYaw = fmaxf(-maxTurn, fminf(maxTurn, maxTurn * turnIn));
        v.turnVel = 2.0f * halfYaw / dt;
        v.yaw += 2.0f * halfYaw;
    }
    float aimPitchIn = pitchIn * dt;
    if (!g_vehGyroPitchOldDbg && (int)(&v - &g_vehicles[0]) == g_playerVehicle) aimPitchIn += g_vehGyroPitch;
    v.aimPitch = fmaxf(d.pitchLimitMin * 0.01745329f, fminf(d.pitchLimitMax * 0.01745329f, v.aimPitch + aimPitchIn));
    const Vector3 f = GetForward(v.yaw, 0.0f), r = GetRight(v.yaw);
    float vf = v.driveVelX * f.m_X + v.driveVelZ * f.m_Z;
    float vr = v.driveVelX * r.m_X + v.driveVelZ * r.m_Z;
    const float acc = ((d.walkAcceleration > 0.0f) ? d.walkAcceleration : 2.0f) * dt;
    float walkTop = d.WalkDriveSpeed();
    if (d.boostSpeed > d.walkMaxSpeed && moveY > 0.0f && moveX * moveX + moveY * moveY > 0.81f
        && (boost || v.walkBoostLatch) && !v.walkBoostExhausted)
    {
        v.boostEnergy -= d.energyBoostDrain * dt;
        if (v.boostEnergy < 0.0f) { v.boostEnergy = 0.0f; v.walkBoostExhausted = true; }
        walkTop = d.boostSpeed; v.walkBoostLatch = true;
    }
    else
    {
        v.walkBoostLatch = false;
        v.boostEnergy = fminf(d.energyBar, v.boostEnergy + d.energyAutoRestore * dt);
        if (v.walkBoostExhausted && v.boostEnergy >= fmaxf(d.energyOverheat, 1.0f)) v.walkBoostExhausted = false;
    }
    const float wantF = moveY * (moveY > 0.0f ? walkTop : d.WalkDriveSpeed() * 0.5f);
    const float wantR = (d.thrustAngleToStrafe > 0.0f) ? 0.0f : moveX * d.walkMaxStrafeSpeed;
    if (g_walkRampDbg) { vf += fmaxf(-acc, fminf(acc, wantF - vf)); vr += fmaxf(-acc, fminf(acc, wantR - vr)); }
    else { vf = wantF; vr = wantR; }
    v.driveVelX = f.m_X * vf + r.m_X * vr;
    v.driveVelZ = f.m_Z * vf + r.m_Z * vr;
    const Vector3 pos = pi.position;
    Vector3 np(pos.m_X + v.driveVelX * dt, pos.m_Y, pos.m_Z + v.driveVelZ * dt);
    const float hull = md ? fmaxf(1.5f, md->boundRadius * 0.25f) : 3.0f;
    ResolveSoldierCollision(np, pos.m_Y - 1.0f, pos.m_Y + 3.0f, uniqueModels, placedRef, nullptr, v.placedIndex, hull, 3.0f);
    {
        const float wantVX = v.driveVelX, wantVZ = v.driveVelZ;
        v.driveVelX = (np.m_X - pos.m_X) / dt; v.driveVelZ = (np.m_Z - pos.m_Z) / dt;
        CapResolvedVelocity(v.driveVelX, v.driveVelZ, wantVX, wantVZ, fmaxf(walkTop, d.walkMaxStrafeSpeed));
    }
    float gy = np.m_Y; Vector3 gn(0.0f, 1.0f, 0.0f);
    const bool onGround = GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, np.m_X, np.m_Y + 3.0f, np.m_Z, v.groundHint, gy, gn, v.placedIndex);
    if (onGround)
    {
        if (v.walkClear < 0.0f) v.walkClear = md ? fmaxf(0.0f, -md->boundMinY) : 0.0f;
        np.m_Y += (gy + v.walkClear - np.m_Y) * fminf(1.0f, 8.0f * dt);
    }
    const float reach = md ? md->boundRadius * 0.3f : 3.0f;
    float h[4] = { gy, gy, gy, gy };
    const Vector3 offs[4] = { Vector3(f.m_X * reach, 0, f.m_Z * reach), Vector3(-f.m_X * reach, 0, -f.m_Z * reach),
                              Vector3(r.m_X * reach, 0, r.m_Z * reach), Vector3(-r.m_X * reach, 0, -r.m_Z * reach) };
    for (int k = 0; k < 4; ++k)
    {
        float hy; Vector3 hn;
        if (GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, np.m_X + offs[k].m_X, np.m_Y + 3.0f, np.m_Z + offs[k].m_Z, v.groundHint, hy, hn, v.placedIndex)) h[k] = hy;
    }
    const float wantPitch = atan2f(h[0] - h[1], 2.0f * reach), wantRoll = -atan2f(h[2] - h[3], 2.0f * reach);
    const float lk = fminf(1.0f, 3.0f * dt);
    v.tiltPitch += (wantPitch - v.tiltPitch) * lk;
    v.tiltRoll += (wantRoll - v.tiltRoll) * lk;
    pi.position = np;
    const Vector4 qPitch(sinf(-v.tiltPitch * 0.5f), 0.0f, 0.0f, cosf(-v.tiltPitch * 0.5f));
    const Vector4 qRoll(0.0f, 0.0f, sinf(v.tiltRoll * 0.5f), cosf(v.tiltRoll * 0.5f));
    pi.rotation = QuatMultiply(VehicleYawQuat(v.yaw), QuatMultiply(qPitch, qRoll));
}

void DriveVehicle(size_t vi, float moveX, float moveY, float turnIn, float pitchIn, bool boost, float dt,
    const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels, std::vector<PlacedInstance>& placedRef)
{
    VehicleState& gv = g_vehicles[vi];
    if (gv.isTurret) return;
    const Vector3 before = (gv.placedIndex < placedRef.size()) ? placedRef[gv.placedIndex].position : Vector3(0.0f, 0.0f, 0.0f);
    auto dit = g_vehicleClassDefs.find(g_vehicles[vi].cls);
    if (dit != g_vehicleClassDefs.end() && dit->second.IsFlyer())
        DriveFlyerVehicle(vi, moveY, moveX, -turnIn, pitchIn, boost, dt, terrainData, uniqueModels, placedRef);
    else if (dit != g_vehicleClassDefs.end() && (dit->second.label == "walker" || dit->second.label == "commandwalker"))
        DriveWalkerVehicle(vi, moveX, moveY, turnIn, pitchIn, dt, terrainData, uniqueModels, placedRef,
                            (int)vi == g_playerVehicle && g_playerSeat == 0,  boost);
    else
        DriveHoverVehicle(vi, moveX, moveY, turnIn, pitchIn, boost, dt, terrainData, uniqueModels, placedRef);
    const bool flyingNow = dit != g_vehicleClassDefs.end() && dit->second.IsFlyer() && gv.flying;
    if (gv.placedIndex < placedRef.size() && !flyingNow)
    {
        static uint32_t s_edgeHint = 0;
        float ty; Vector3 tn;
        const Vector3& now = placedRef[gv.placedIndex].position;
        if (!GetTerrainHeightAt(terrainData, now.m_X, now.m_Z, ty, tn, s_edgeHint)
            && GetTerrainHeightAt(terrainData, before.m_X, before.m_Z, ty, tn, s_edgeHint)
            && !GetCombinedGroundHeightAt(terrainData, uniqueModels, placedRef, now.m_X, now.m_Y + 2.0f, now.m_Z, s_edgeHint, ty, tn, gv.placedIndex))
        {
            placedRef[gv.placedIndex].position = before;
            gv.driveVelX = gv.driveVelZ = 0.0f;
        }
    }
}

void SettleEmptyVehicles(float dt, const TerrainData& terrainData, const std::vector<ModelData>& uniqueModels,
                                std::vector<PlacedInstance>& placedRef)
{
    for (size_t vi = 0; vi < g_vehicles.size(); ++vi)
    {
        VehicleState& v = g_vehicles[vi];
        if (!v.alive || !v.awake || v.pilot != -1) continue;
        DriveVehicle(vi, 0.0f, 0.0f, 0.0f, 0.0f, false, dt, terrainData, uniqueModels, placedRef);
        const bool still = (v.driveVelX * v.driveVelX + v.driveVelZ * v.driveVelZ < 0.01f) && fabsf(v.liftVelY) < 0.05f;
        v.settleSec = still ? v.settleSec + dt : 0.0f;
        if (v.settleSec > 2.0f) v.awake = false;
    }
}

