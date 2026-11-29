
#pragma once

extern const char* const kDifficultyName[4];

enum { BUBBLE_EV_ROLL = 0, BUBBLE_EV_SPRINT = 1, BUBBLE_EV_JUMP = 2, BUBBLE_EV_JET = 3, BUBBLE_EV_FLYERTRICK = 4 };

float BubbleSkillF(bool ownerOnPlayerTeam);
extern bool g_dodgeBubOld;
void BubbleEvent(AimBubble& b, int ev, float skillF);
void BubbleUpdate(AimBubble& b, const Vector3& pos, float maxSpeed, float dt, float skillF, float width, bool flyer = false);
Vector3 BubbleAimPointOffset(const AimBubble& b, const Vector3& eye, const Vector3& aim, float sizeMult, float distDiv, float clampK,
                             bool targetCarriesHuman, bool shooterWithHuman);
void AIBeginThrown(AIUnitState& au, const PlacedInstance& pi, const Vector3& push);

Vector3 AimDumbDown(Vector3& aim, Vector3& angVel, bool& on, const Vector3& want, float dt, float skillF, bool cannon);

static inline float AiSpreadTri() { return ((float)rand() / (float)RAND_MAX) - ((float)rand() / (float)RAND_MAX); }

static const float THROWN_REST_SEC = 1.5f;
static inline float ThrownGetupSec(bool front) { return (front ? 58.0f : 53.0f) / 30.0f; }

static const float THROWN_FLAIL_AFTER_SEC = 0.6f;
static inline const char* ThrownAnimName(int phase, bool front, int dir, bool sliding, float airSec)
{

    (void)dir; (void)sliding; (void)airSec;
    if (phase <= 1) return front ? "thrown_tumblefront" : "thrown_tumbleback";
    if (phase == 2) return front ? "thrown_restfrontsoft" : "thrown_restbacksoft";
    return front ? "stand_getupfront" : "stand_getupback";
}

static inline int ThrownDirFromPush(const Vector3& push, const Vector3& fwd)
{
    const float f = push.m_X * fwd.m_X + push.m_Z * fwd.m_Z;
    const float r = push.m_X * -fwd.m_Z + push.m_Z * fwd.m_X;
    if (fabsf(r) > fabsf(f)) return (r > 0.0f) ? 3 : 2;
    return (f >= 0.0f) ? 0 : 1;
}

extern AimBubble g_playerBubble;
extern uint32_t g_bubbleDiagShots;
extern uint32_t g_smpShotsAtPlayer, g_smpHitsOnPlayer;
extern uint32_t g_cisInfShotsAtPlayer;
extern float g_bubbleDiagOffSum;
extern std::vector<AIUnitState> g_aiUnits;
extern uint32_t g_faceFlipPair[16][16];
extern uint32_t g_flip66By[8];
extern uint32_t g_faceSnaps, g_faceFlips, g_faceFrames, g_faceForeign, g_faceAimReset, g_faceSnapAim;
extern uint32_t g_deadTgtSkipped, g_deadTgtDropped;
