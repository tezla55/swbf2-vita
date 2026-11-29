
#pragma once

struct VcBasis { Vector3 r, u, b; };

static inline VcBasis VcFromQuat(const Vector4& q)
{
    VcBasis m;
    m.r = QuatRotateVector(q, Vector3(1.0f, 0.0f, 0.0f));
    m.u = QuatRotateVector(q, Vector3(0.0f, 1.0f, 0.0f));
    m.b = QuatRotateVector(q, Vector3(0.0f, 0.0f, 1.0f));
    return m;
}
static inline Vector4 VcToQuat(const VcBasis& m) { return QuatFromRows(m.r, m.u, m.b); }

static inline VcBasis VcDirection(const Vector3& back, const Vector3& upHint)
{
    VcBasis m;
    m.b = V3Norm(back);
    Vector3 r = Vec3Cross(upHint, m.b);
    if (Vec3Dot(r, r) < 1e-8f) r = Vec3Cross(Vector3(0.0f, 0.0f, 1.0f), m.b);
    if (Vec3Dot(r, r) < 1e-8f) r = Vec3Cross(Vector3(1.0f, 0.0f, 0.0f), m.b);
    m.r = V3Norm(r);
    m.u = Vec3Cross(m.b, m.r);
    return m;
}

struct VehChaseCam
{
    bool valid = false;
    Vector3 pos = Vector3(0.0f, 0.0f, 0.0f);
    Vector4 q = Vector4(0.0f, 0.0f, 0.0f, 1.0f);
    float mTimer = 1.0f;
    float castDist[5] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
    int corner = 0;
    float trackDist = 1.0f;
    Vector3 ambShift = Vector3(0.0f, 0.0f, 0.0f), ambTarget = Vector3(0.1f, 0.08f, 0.06f), ambSpeed = Vector3(0.0f, 0.0f, 0.0f);
    int veh = -1, seat = -1; float at = -1.0e9f;
};

struct VcTrackIn
{
    Vector3 center;
    Vector3 safe;
    Vector3 targetUp;
    Vector3 aim;
    Vector3 offset;
    float tilt = 0.0f;
    float aimTension = 3.4e38f;
    float move[6] = { 30.0f, 30.0f, 30.0f, 30.0f, 30.0f, 30.0f };
    float nearDist = 0.1f;
};

static inline float VcUpdateTrackDistance(float& track, float dist, float dt)
{
    if (track > dist) track = dist;
    else if (dist == 1.0f || dist > track + 0.15f) track = fminf(dt * 0.75f + track, dist);
    return track;
}

template <class Ray>
static void VcSetupCameraTrackMatrix(VehChaseCam& c, const VcTrackIn& in, float dt, Ray&& ray)
{
    const Vector4 qCurrent = c.q;
    const Vector3 vCurrent = c.pos;
    const Vector3 toCenter = Vec3Sub(in.center, vCurrent);
    const bool bSnap = !c.valid || Vec3Dot(toCenter, toCenter) > 62500.0f;

    VcBasis t = VcDirection(Vector3(-in.aim.m_X, -in.aim.m_Y, -in.aim.m_Z), in.targetUp);
    {
        const float ct = cosf(in.tilt), st = sinf(in.tilt);
        const Vector3 f(-t.b.m_X, -t.b.m_Y, -t.b.m_Z);
        const Vector3 f2 = Vec3Sub(Vec3Scale(f, ct), Vec3Scale(t.u, st));
        const Vector3 u2 = Vec3Add(Vec3Scale(t.u, ct), Vec3Scale(f, st));
        t.b = Vector3(-f2.m_X, -f2.m_Y, -f2.m_Z); t.u = u2;
    }
    const Vector4 qTarget = VcToQuat(t);
    const float aimK = expf(-fminf(in.aimTension * dt, 80.0f));
    Vector4 q = (bSnap || aimK < 1e-6f) ? qTarget : QuatSlerp(qTarget, qCurrent, aimK);
    {
        const float ql = sqrtf(q.m_X * q.m_X + q.m_Y * q.m_Y + q.m_Z * q.m_Z + q.m_W * q.m_W);
        if (ql > 1e-9f) q = Vector4(q.m_X / ql, q.m_Y / ql, q.m_Z / ql, q.m_W / ql);
    }
    const VcBasis cam = VcFromQuat(q);

    Vector3 vCamera = Vec3Add(in.center, Vec3Add(Vec3Add(Vec3Scale(cam.r, in.offset.m_X), Vec3Scale(cam.u, in.offset.m_Y)),
                                                 Vec3Scale(cam.b, in.offset.m_Z)));
    Vector3 vRay = Vec3Sub(vCamera, in.safe);
    if (Vec3Dot(vRay, vRay) > 0.0001f)
    {
        vRay = V3Norm(vRay);
        const Vector3 vNear = Vec3Sub(vCamera, Vec3Scale(vRay, in.nearDist));
        Vector3 corner(0.0f, 0.0f, 0.0f);
        switch (c.corner)
        {
        case 1: corner = Vec3Add(Vec3Scale(cam.u, 0.4f), Vec3Scale(cam.r, 0.4f)); break;
        case 2: corner = Vec3Add(Vec3Scale(cam.u, 0.4f), Vec3Scale(cam.r, -0.4f)); break;
        case 3: corner = Vec3Add(Vec3Scale(cam.u, -0.4f), Vec3Scale(cam.r, 0.4f)); break;
        case 4: corner = Vec3Add(Vec3Scale(cam.u, -0.4f), Vec3Scale(cam.r, -0.4f)); break;
        default: break;
        }
        c.castDist[c.corner] = ray(Vec3Add(in.safe, corner), Vec3Add(vNear, corner));
        float fDistance = 1.0f;
        for (int i = 0; i < 5; ++i) if (c.castDist[i] < fDistance) fDistance = c.castDist[i];
        fDistance = VcUpdateTrackDistance(c.trackDist, fDistance, dt);
        vCamera = Vec3Add(Vec3Add(Vec3Scale(Vec3Sub(vNear, in.safe), fDistance), in.safe), Vec3Scale(vRay, in.nearDist));
        if (++c.corner > 4) c.corner = 0;
    }

    if (!bSnap)
    {
        const Vector3 mv = Vec3Sub(vCamera, vCurrent);
        const Vector3 axes[3] = { cam.r, cam.u, cam.b };
        Vector3 eye = vCurrent;
        for (int a = 0; a < 3; ++a)
        {
            const float step = Vec3Dot(mv, axes[a]);
            const float tension = in.move[a * 2 + (step > 0.0f ? 0 : 1)];
            eye = Vec3Add(eye, Vec3Scale(axes[a], step * (1.0f - expf(-fminf(tension * dt, 80.0f)))));
        }
        vCamera = eye;
    }
    c.q = q; c.pos = vCamera; c.valid = true;
}

static inline void VcAmbientShiftComponent(float& shift, float& target, float& speed, float maxSpeed, float dt)
{
    if ((target > 0.0f && shift > target) || (target < 0.0f && target > shift))
    {
        if (speed == 0.0f) target = -target;
        else { speed -= maxSpeed * 2.0f * dt; if (speed < 0.0f) speed = 0.0f; }
    }
    else { speed += maxSpeed * 2.0f * dt; if (speed > maxSpeed) speed = maxSpeed; }
    if (fabsf(target) > 0.0001f) shift += speed * (target < 0.0f ? -1.0f : 1.0f) * dt;
    else shift = 0.0f;
}
static inline void VcAmbientShift(VehChaseCam& c, float maxSpeed, float dt)
{
    VcAmbientShiftComponent(c.ambShift.m_X, c.ambTarget.m_X, c.ambSpeed.m_X, maxSpeed, dt);
    VcAmbientShiftComponent(c.ambShift.m_Y, c.ambTarget.m_Y, c.ambSpeed.m_Y, maxSpeed, dt);
    VcAmbientShiftComponent(c.ambShift.m_Z, c.ambTarget.m_Z, c.ambSpeed.m_Z, maxSpeed, dt);
}

template <class Ray>
static void VcChaseSetupCamera(VehChaseCam& c, const Vector4& qOld, const Vector3& vOld, bool hadOld, float dt, float refHz,
                               const Vector3& ownerPos, Ray&& ray)
{
    const float fBlend = c.mTimer * 2.0f;
    const float fRotBlend = fBlend * fBlend;
    if (!hadOld || !(fBlend < 1.0f)) return;
    const Vector3 vPos = c.pos;
    const Vector3 vDelta = Vec3Sub(vPos, vOld);
    if (!(Vec3Dot(vDelta, vDelta) < 900.0f)) { c.mTimer = 1.0f; return; }
    const float n = dt * refHz;
    const float kPos = 1.0f - powf(fmaxf(0.0f, 1.0f - fBlend), n);
    const float kRot = 1.0f - powf(fmaxf(0.0f, 1.0f - fRotBlend), n);
    const Vector4 qNew = c.q;
    c.q = QuatSlerp(qOld, qNew, kRot);
    const Vector3 mid = Vec3Scale(Vec3Add(vPos, vOld), 0.5f);
    const Vector3 midZ = QuatRotateVector(QuatSlerp(qOld, qNew, 0.5f), Vector3(0.0f, 0.0f, 1.0f));
    const float fSwing = sqrtf(Vec3Dot(vDelta, vDelta)) * 0.5f * (1.0f - fBlend);
    const Vector3 swingPt = Vec3Add(mid, Vec3Scale(midZ, fSwing));
    c.pos = Vec3Add(Vec3Scale(Vec3Sub(swingPt, vOld), kPos), vOld);
    const Vector3 start(ownerPos.m_X, ownerPos.m_Y + 1.5f, ownerPos.m_Z);
    const Vector3 toCam = Vec3Sub(c.pos, start);
    if (Vec3Dot(toCam, toCam) > 0.0f) c.pos = Vec3Add(start, Vec3Scale(toCam, ray(start, c.pos)));
}

static inline void VcToYawPitchRoll(const Vector4& q, float& yaw, float& pitch, float& roll)
{
    const VcBasis m = VcFromQuat(q);
    const Vector3 f(-m.b.m_X, -m.b.m_Y, -m.b.m_Z);
    pitch = asinf(fmaxf(-1.0f, fminf(1.0f, f.m_Y)));
    if (f.m_X * f.m_X + f.m_Z * f.m_Z > 1e-10f) yaw = atan2f(-f.m_X, -f.m_Z);
    else yaw = atan2f(m.u.m_X * (f.m_Y > 0.0f ? 1.0f : -1.0f), m.u.m_Z * (f.m_Y > 0.0f ? 1.0f : -1.0f));
    const Vector3 r0 = GetRight(yaw), f0 = GetForward(yaw, pitch);
    const Vector3 up0 = Vec3Cross(Vector3(-f0.m_X, -f0.m_Y, -f0.m_Z), r0);
    roll = atan2f(Vec3Dot(m.u, r0), Vec3Dot(m.u, up0));
}
