
#pragma once

inline float Vec3Dot(const Vector3& a, const Vector3& b)
{
    return a.m_X * b.m_X + a.m_Y * b.m_Y + a.m_Z * b.m_Z;
}
inline Vector3 Vec3Cross(const Vector3& a, const Vector3& b)
{
    return Vector3(a.m_Y * b.m_Z - a.m_Z * b.m_Y,
                   a.m_Z * b.m_X - a.m_X * b.m_Z,
                   a.m_X * b.m_Y - a.m_Y * b.m_X);
}
inline Vector3 Vec3Sub(const Vector3& a, const Vector3& b)
{
    return Vector3(a.m_X - b.m_X, a.m_Y - b.m_Y, a.m_Z - b.m_Z);
}
inline Vector3 Vec3Add(const Vector3& a, const Vector3& b)
{
    return Vector3(a.m_X + b.m_X, a.m_Y + b.m_Y, a.m_Z + b.m_Z);
}
inline Vector3 Vec3Scale(const Vector3& a, float s)
{
    return Vector3(a.m_X * s, a.m_Y * s, a.m_Z * s);
}

bool FindClosestCollisionZero(const Vector3& pos, const Vector3& moveDir, float radius,
    const std::vector<ModelData>& uniqueModels, const std::vector<PlacedInstance>& placed,
    size_t selfIndex, Vector3& outPoint, Vector3& outNormal,
    const std::vector<uint32_t>* candidates = nullptr,
    float ignoreBelowWorldY = -1e30f);

struct PlayerMoveTrace
{
    float reqTravel = 0.0f, gotTravel = 0.0f;
    float resolverLift = 0.0f;
    uint32_t resolverHits = 0, reverts = 0, terrainWalls = 0, antiLock = 0;
    Vector3 firstN;
    float preSnapY = 0.0f, groundY = 0.0f; bool groundFound = false;
    int branch = 0;
    float snapResolveDY = 0.0f;
};

extern uint32_t g_fccCalls, g_fccInstQueries, g_fccTriVisits;
extern std::vector<uint32_t> g_fccModelVisits;
extern const char* g_resolveCandidateName;
extern uint32_t g_resolveHits;
extern Vector3 g_resolveFirstN;

extern Vector3 g_resolveSumN;
extern const char* g_resolveFirstName;
extern bool g_resolveReverted;
extern uint32_t g_resolveAntiLock;
extern PlayerMoveTrace g_pmt;
