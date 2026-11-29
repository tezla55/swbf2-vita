
#pragma once
#include "combo.h"
#include <cfloat>
#include <cmath>

namespace combo {

enum { BTN_NONE = 0, BTN_FIRE = 1, BTN_FIRE2 = 2, BTN_JUMP = 3, BTN_SPRINT = 4, BTN_CROUCH = 5, BTN_RELOAD = 6,
       BTN_FIREBOTH = 7, BTN_LIMIT = 8 };

enum Action { ACT_PRESS = 0, ACT_TAP = 1, ACT_HOLD = 2, ACT_HOLD_RELEASE = 3, ACT_TAP_PRESS = 4,
              ACT_DOUBLE_TAP = 5, ACT_TAP_HOLD = 6, ACT_TAP_HOLD_RELEASE = 7, ACT_UP = 8, ACT_RELEASE = 9,
              ACT_DOWN = 10 };

enum { EV_RELEASE = 1, EV_HELD = 2, EV_REPRESS = 4 };

static const float kRepressWindow = 0.25f;
static const float kHoldTime = 0.3f;

struct InputEvent { float time = 0.0f; unsigned char button = 0, state = 0; };

struct InputRing
{
    static const int CAP = 8;
    InputEvent e[CAP];
    int start = 0, count = 0;
    unsigned downMask = 0;

    void Clear() { start = count = 0; downMask = 0; }
    const InputEvent& At(int i) const { return e[(start + i) & (CAP - 1)]; }
    void Push(float t, unsigned char b, unsigned char s)
    {
        InputEvent& ev = e[(start + count) & (CAP - 1)];
        ev.time = t; ev.button = b; ev.state = s;
        if (count < CAP) ++count; else start = (start + 1) & (CAP - 1);
    }
    bool IsDown(int b) const { return b > 0 && b < BTN_LIMIT && (downMask & (1u << b)) != 0; }

    void Update(unsigned buttons, float now)
    {
        for (int b = 1; b < BTN_LIMIT; ++b)
        {
            const unsigned bit = 1u << b;
            int action = -1;
            if (buttons & bit)
            {
                if (!(downMask & bit))
                {
                    action = 0;
                    for (int i = count - 1; i >= 0; --i)
                    {
                        const InputEvent& ev = At(i);
                        if (ev.button != b) continue;
                        if ((ev.state & 3) == EV_RELEASE && ev.time + kRepressWindow >= now) action = EV_REPRESS;
                        break;
                    }
                    downMask |= bit;
                }
                else
                {
                    action = EV_HELD;
                    for (int i = count - 1; i >= 0; --i)
                    {
                        const InputEvent& ev = At(i);
                        if (ev.button != b) continue;
                        const int old = ev.state;
                        if (!(old & EV_RELEASE))
                        {
                            if (!(old & EV_HELD) && now > ev.time + kHoldTime) action = old | EV_HELD;
                            else action = -1;
                        }
                        break;
                    }
                }
            }
            else if (downMask & bit)
            {
                for (int i = count - 1; i >= 0; --i)
                {
                    const InputEvent& ev = At(i);
                    if (ev.button != b) continue;
                    const int old = ev.state;
                    if (!(old & EV_RELEASE))
                        action = ((old & EV_HELD) || now > ev.time + kHoldTime) ? (old | 3) : (old | EV_RELEASE);
                    break;
                }
                downMask &= ~bit;
            }
            if (action >= 0) Push(now, (unsigned char)b, (unsigned char)action);
        }
    }

    int ClearTo(float t)
    {
        int n = 0;
        while (n < count && At(0).time <= t) { start = (start + 1) & (CAP - 1); --count; ++n; }
        return n;
    }

    bool AnyPressedOrReleased(unsigned pressMask, unsigned releaseMask) const
    {
        if (!pressMask && !releaseMask) return true;
        for (int i = 0; i < count; ++i)
        {
            const InputEvent& ev = At(i);
            const unsigned bit = 1u << ev.button;
            if ((bit & pressMask) && !(ev.state & 3)) return true;
            if ((bit & releaseMask) && (ev.state & 1)) return true;
        }
        return false;
    }

    bool EventFor(int button, int action, float begin, float end, float now, float& match) const
    {
        if (action == ACT_DOWN)
        {
            int pressed = -1;
            bool released = false;
            for (int i = 0; i < count; ++i)
            {
                const InputEvent& ev = At(i);
                if (ev.button != button) continue;
                if (ev.time > end) break;
                if (begin > ev.time) pressed = (ev.state & EV_RELEASE) ? -1 : i;
                else
                {
                    if (ev.state & EV_RELEASE) { released = true; break; }
                    match = ev.time;
                    return true;
                }
            }
            if (pressed >= 0 || released) { match = begin; return true; }
            if (begin <= now && now <= end && IsDown(button)) { match = begin; return true; }
            return false;
        }
        if (action == ACT_UP)
        {
            int released = -1;
            bool pressed = false;
            for (int i = 0; i < count; ++i)
            {
                const InputEvent& ev = At(i);
                if (ev.button != button) continue;
                if (ev.time > end) break;
                if (begin > ev.time) released = (ev.state & EV_RELEASE) ? i : -1;
                else
                {
                    if (ev.state & EV_RELEASE) { match = ev.time; return true; }
                    if (!(ev.state & EV_HELD)) { pressed = true; break; }
                }
            }
            if (released >= 0 || pressed) { match = begin; return true; }
            if (begin <= now && now <= end && !IsDown(button)) { match = begin; return true; }
            return false;
        }

        unsigned required = 0, mask = 0;
        if (action == ACT_RELEASE) required = mask = 1;
        else
        {
            if (action & 4) required = mask = 4;
            mask |= 2;
            if (action & 2) required |= 2;
            if (action & 1) { mask |= 1; required |= 1; }
        }
        for (int i = 0; i < count; ++i)
        {
            const InputEvent& ev = At(i);
            if (ev.button != button || (ev.state & mask) != required) continue;
            if (ev.time > end) return false;
            if (begin <= ev.time) { match = ev.time; return true; }
        }
        return false;
    }
};

struct Snapshot
{
    bool down[BTN_LIMIT] = {};
    unsigned soldierState = 0;
    float soldierStateTime = 0.0f;
    float energyNow = 0.0f;
    float thrust = 0.0f;
    float thrustAngDeg = 0.0f;
    float velLocalX = 0.0f, velYLocal = 0.0f, velLocalZ = 0.0f;
    bool inputLock = false;
    float dt = 0.0f;

    unsigned ButtonMask() const
    {
        unsigned m = 0;
        for (int b = 1; b < BTN_LIMIT; ++b) if (down[b]) m |= 1u << b;
        return m;
    }
};

struct Step { int from = -1, to = -1; float at = 0.0f; bool overtime = false; float timerAfter = 0.0f; };

class Runner
{
public:
    int state = -1;
    float timer = 0.0f;
    int prevState = -1;
    float prevDuration = 0.0f;
    float clock = 0.0f;
    bool animatedMove = false;
    InputRing queue;

    void Reset() { state = -1; timer = 0.0f; prevState = -1; prevDuration = 0.0f; clock = 0.0f; animatedMove = false; queue.Clear(); }

    static float StateLength(const Combo& cb, int i, const float* durs, int numDurs, float fallback)
    {
        if (i < 0 || (size_t)i >= cb.states.size()) return 0.0f;
        const State& st = cb.states[(size_t)i];
        if (st.duration.set)
        {
            if (st.duration.fromAnim)
            {
                const float clip = (durs != nullptr && i < numDurs && durs[i] > 0.0f) ? durs[i] : fallback;
                return st.duration.v > 0.0f ? clip * st.duration.v : 0.0f;
            }
            return st.duration.v > 0.0f ? st.duration.v : 0.0f;
        }
        if (durs != nullptr && i < numDurs && durs[i] > 0.0f) return durs[i];
        return fallback;
    }

    int Tick(const Combo& cb, const float* durs, int numDurs, const Snapshot& in, Step* steps, int maxSteps)
    {
        int nSteps = 0;
        if (cb.states.empty()) { state = -1; return 0; }
        if (state < 0 || (size_t)state >= cb.states.size()) { state = cb.idle >= 0 ? cb.idle : 0; timer = 0.0f; prevState = -1; queue.Clear(); }
        if (state < 0) { state = 0; }
        inSnap = in;

        float dt = in.dt;
        if (dt < 0.0f) dt = 0.0f;

        if (in.inputLock) { queue.Clear(); }
        else queue.Update(in.ButtonMask(), clock);

        timer += dt;
        bool done = false;
        int guard = 0;
        while (!done && guard++ < 16)
        {
            const State* pState = &cb.states[(size_t)state];
            const State* pStatePrev = (prevState != state && prevState >= 0 && (size_t)prevState < cb.states.size())
                                        ? &cb.states[(size_t)prevState] : nullptr;
            int eNext = state;
            const Transition* pTransition = nullptr;
            const Cond* pCondition = nullptr;
            float matchTime = FLT_MAX;
            bool overtime = false;
            float duration = StateLength(cb, state, durs, numDurs, 0.4f);
            const bool noDuration = duration <= 0.0f;

            if (!noDuration && timer >= duration)
            {
                if (!pState->transitions.empty())
                {
                    bool later = false;
                    for (const Transition& tr : pState->transitions)
                    {
                        if (!EnergyAllows(tr, in.energyNow)) continue;
                        if (tr.groups.empty() && matchTime > duration) { pTransition = &tr; pCondition = nullptr; matchTime = duration; }
                        for (const Cond& c : tr.groups)
                        {
                            float t = 0.0f;
                            if (TestCondition(c, duration, timer, t) && matchTime > t)
                            { pTransition = &tr; pCondition = &c; matchTime = t; }
                            if (c.tEnd.At(0.0f, duration) > duration) later = true;
                        }
                    }
                    eNext = pState->transitions.back().to;
                    overtime = (pCondition == nullptr) && later;
                }
                else { eNext = cb.idle; matchTime = duration; }
                const float over = timer - duration;
                if (dt > over) {   }
            }
            else
            {
                if (noDuration) duration = timer;
                if (pStatePrev != nullptr)
                {
                    const float prevTimer = prevDuration + timer;
                    for (const Transition& tr : pStatePrev->transitions)
                    {
                        if (!EnergyAllows(tr, in.energyNow)) continue;
                        for (const Cond& c : tr.groups)
                        {
                            float t = 0.0f;
                            if (TestCondition(c, prevDuration, prevTimer, t))
                            {
                                t -= prevDuration;
                                if (matchTime > t) { pTransition = &tr; pCondition = &c; matchTime = t; }
                            }
                        }
                    }
                    if (pCondition != nullptr && pCondition->syncIfOvertime) dt = timer;
                }
                if (pTransition == nullptr)
                {
                    for (const Transition& tr : pState->transitions)
                    {
                        if (!EnergyAllows(tr, in.energyNow)) continue;
                        for (const Cond& c : tr.groups)
                        {
                            float t = 0.0f;
                            if ((c.hasBreak || noDuration) && !(timer < c.brk.At(0.0f, duration)) &&
                                TestCondition(c, duration, timer, t) && matchTime > t)
                            { pTransition = &tr; pCondition = &c; matchTime = t; }
                        }
                    }
                }
                if (pTransition == nullptr && animatedMove)
                {
                    for (const Cond& c : pState->amConds)
                    {
                        float t = 0.0f;
                        if (!(timer < c.brk.At(0.0f, duration)) && TestCondition(c, duration, timer, t)) animatedMove = false;
                    }
                }
            }

            if (pTransition != nullptr)
            {
                eNext = pTransition->to;
                if (pTransition->energyCost > 0.0f) energySpent += pTransition->energyCost;
            }

            if (pTransition != nullptr || eNext != state)
            {
                const float fTimer = timer;
                if (overtime) { prevState = state; prevDuration = duration; pStatePrev = pState; }
                else { prevState = eNext; pStatePrev = nullptr; prevDuration = 0.0f; }
                queue.ClearTo(clock + matchTime - fTimer);
                const int from = state;
                const unsigned animBefore = ClipKey(cb, state);
                Enter(cb, eNext);
                timer += dt;
                if (animBefore == ClipKey(cb, eNext)) timer = fTimer;
                if (nSteps < maxSteps) { steps[nSteps].from = from; steps[nSteps].to = eNext; steps[nSteps].at = fTimer; steps[nSteps].overtime = overtime; steps[nSteps].timerAfter = timer; ++nSteps; }
                if (cb.states[(size_t)eNext].mustShowOneFrame) break;
                continue;
            }

            const unsigned mask = pState->soldierStates;
            if (mask != 0 && (unsigned)in.soldierState < 32 && !(mask & (1u << in.soldierState)))
            {
                prevState = state; prevDuration = 0.0f;
                const int from = state;
                Enter(cb, cb.idle);
                timer += dt;
                if (nSteps < maxSteps) { steps[nSteps].from = from; steps[nSteps].to = cb.idle; steps[nSteps].at = 0.0f; steps[nSteps].timerAfter = timer; ++nSteps; }
                break;
            }
            done = true;
        }
        clock += dt;
        return nSteps;
    }

    float energySpent = 0.0f;

private:
    Snapshot inSnap;

    void Enter(const Combo& cb, int idx)
    {
        if (idx < 0 || (size_t)idx >= cb.states.size()) idx = cb.idle >= 0 ? cb.idle : 0;
        state = idx;
        timer = 0.0f;
        if (idx >= 0 && (size_t)idx < cb.states.size()) animatedMove = cb.states[(size_t)idx].animatedMove;
    }
    static unsigned ClipKey(const Combo& cb, int i)
    {
        if (i < 0 || (size_t)i >= cb.states.size()) return 0u;
        const State& st = cb.states[(size_t)i];
        const std::string& s = !st.anim.empty() ? st.anim : (!st.animLower.empty() ? st.animLower : st.animUpper);
        return s.empty() ? 0u : H(s.c_str());
    }
    bool EnergyAllows(const Transition& tr, float energy) const
    {

        (void)tr; (void)energy;
        return true;
    }
    static bool Op(char op, float v, float ref)
    {
        switch (op) { case '>': return v > ref; case '<': return v < ref; case 'g': return v >= ref; case 'l': return v <= ref; default: return true; }
    }
    static bool AngleIn(float a, float lo, float hi)
    {
        for (float k = -360.0f; k <= 360.0f; k += 360.0f) if (a + k >= lo && a + k <= hi) return true;
        return false;
    }

    bool TestSoldierState(const Cond& c) const
    {
        if (c.postures && !((1u << inSnap.soldierState) & c.postures)) return false;
        if (c.tipOp)
        {
            const bool less = c.tipOp == '<';
            if (less ? (inSnap.soldierStateTime > c.timeInPosture) : (c.timeInPosture > inSnap.soldierStateTime)) return false;
        }
        return true;
    }

    bool TestFields(const Cond& c, float fromEndBase, float curTime) const
    {
        const float start = c.tStart.fromEnd ? c.tStart.At(0.0f, fromEndBase) : c.tStart.v;
        if (start > curTime) return false;
        const float end = c.tEnd.fromEnd ? c.tEnd.At(0.0f, fromEndBase) : c.tEnd.v;
        if (curTime > end) return false;
        if (!TestSoldierState(c)) return false;
        if (c.energyOp && !Op(c.energyOp, inSnap.energyNow, c.energy)) return false;
        const float rad = inSnap.thrustAngDeg * 0.017453293f;
        const float fwd = inSnap.thrust * cosf(rad), side = inSnap.thrust * sinf(rad);
        if (c.thrustOp)
        {
            const float magSq = fwd * fwd + side * side, ref = c.thrust * c.thrust;
            if (c.thrustOp == '<' ? (magSq > ref) : (ref > magSq)) return false;
        }
        if (c.hasAngle && c.angMin != c.angMax)
        {
            const float dir = atan2f(side, fwd) * 57.29578f;
            const float lo = c.angMin + 1.0f, hi = c.angMax + 1.0f;
            if (lo < hi) { if (dir < lo || dir > hi) return false; }
            else if (dir <= lo && dir >= hi) return false;
        }
        if (c.velYOp)
        {
            if (c.velYAbs)
            {
                const float a = inSnap.velYLocal * inSnap.velYLocal, ref = c.velY * c.velY;
                if (c.velYOp == '<' ? (a > ref) : (ref > a)) return false;
            }
            else if (!Op(c.velYOp, inSnap.velYLocal, c.velY)) return false;
        }
        if (c.velXZOp)
        {
            const float magSq = inSnap.velLocalX * inSnap.velLocalX + inSnap.velLocalZ * inSnap.velLocalZ, ref = c.velXZ * c.velXZ;
            if (c.velXZOp == '<' ? (magSq > ref) : (ref > magSq)) return false;
        }
        if (c.hasVelXZAngle && c.velXZAngMin != c.velXZAngMax)
        {
            const float dir = atan2f(inSnap.velLocalX, inSnap.velLocalZ) * 57.29578f;
            if (!AngleIn(dir, c.velXZAngMin, c.velXZAngMax)) return false;
        }
        if ((c.pressedMask || c.releasedMask) && !queue.AnyPressedOrReleased(c.pressedMask, c.releasedMask)) return false;
        (void)curTime;
        return true;
    }

    bool TestCondition(const Cond& c, float prevTime, float curTime, float& match) const
    {
        if (!TestFields(c, prevTime, curTime)) return false;
        const float offset = clock - curTime;
        if (c.button != B_NONE)
        {
            const float end = (c.tEnd.fromEnd ? c.tEnd.At(0.0f, prevTime) : c.tEnd.v);
            const float start = (c.tStart.fromEnd ? c.tStart.At(0.0f, prevTime) : c.tStart.v);
            if (!queue.EventFor(c.button, c.mode, start + offset, end + offset, clock, match)) return false;
            match -= offset;
        }
        else match = c.tStart.fromEnd ? c.tStart.At(0.0f, prevTime) : c.tStart.v;
        return true;
    }
};

}
