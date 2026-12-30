
#include <windows.h>
#include <dsound.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <stdint.h>
#include <math.h>
#include <psp2/audioout.h>
#include <psp2/kernel/threadmgr.h>
#include <psp2/kernel/processmgr.h>

extern "C" void Stage4Log(const char* fmt, ...);
extern "C" int R0DSFail(void);

int g_r0SndWrap = 0;
namespace {

struct DSStats
{
    unsigned long buffers;
    unsigned long primary;
    unsigned long secondary;
    unsigned long threeD;
    unsigned long plays;
    unsigned long stops;
    unsigned long locks;
    unsigned long unlocks;
    unsigned long long lockBytes;
    unsigned long getpos;
    unsigned long query3d;
    unsigned long queryListener;
    unsigned long releases;
    unsigned long playingNow;
    unsigned long playingMax;
    unsigned long streams;
    unsigned long streamLocks;
    unsigned long releases2;
};

DSStats g_st;
unsigned long g_playing = 0;
unsigned long g_tickPlays = 0, g_tickLocks = 0, g_tickStreamLocks = 0;
unsigned long long g_tickBytes = 0;
uint64_t g_lastTick = 0;
int g_started = 0;

#define R0_SYS_ALLOC \
    static void* operator new(size_t n) { void* p = malloc(n ? n : 1); if (!p) abort(); return p; } \
    static void operator delete(void* p) { free(p); }

class FakeDSBuffer;
FakeDSBuffer* g_bufList[64];
int g_bufCount = 0;

FakeDSBuffer* g_zombieList[64];
int g_zombieCount = 0;

static const int MIX_OUT_RATE = 44100;
static const int MIX_GRAIN = 512;
static SceUID g_mixLock = -1;
static SceUID g_mixTid = -1;
static volatile int g_mixRun = 0;
static volatile int g_mixStarted = 0;
static volatile int g_mixOff = 0;
static double g_mixDumpStart = 15.0;
static double g_mixDumpDur = 20.0;
static volatile double g_mixDumpParsed = -1.0;
static int g_mixDumpOn = 0;

static int g_mixDumpStateMode = 0;
static int g_dsZombieOn = 0;

static int g_dsFix = 0;
static int g_dsFixA = 0;
static int g_dsFixB = 0;

static int g_dsClock = 1;

static int g_dsHwMix = 1;

static int g_mainTid = -1;
static unsigned g_dsTraceN = 0;
static const char* kDsOps[] = { "idle", "Advance", "GetCurrentPosition", "SetFrequency",
                                "Lock", "Unlock", "Play", "Stop", "GetStatus",
                                "SetCurrentPosition" };
static const char* DsOpName(int op)
{
    return (op >= 0 && op < (int)(sizeof(kDsOps) / sizeof(kDsOps[0]))) ? kDsOps[op] : "?";
}
static void DsTrace(const char* what, unsigned long long uid, int a, int b, int c)
{
    if (g_mainTid < 0 || sceKernelGetThreadId() != g_mainTid) return;
    if (g_dsTraceN >= 400) return;
    ++g_dsTraceN;
    Stage4Log("R0DSFIX %s uid=%llu a=%d b=%d c=%d", what, uid, a, b, c);
}
static unsigned long long g_nextUid = 1;
static unsigned long g_deleted = 0;
static unsigned long g_useAfter = 0;
static char g_stateLabel[24] = "boot";
static unsigned long g_stateCreated0 = 0;
static unsigned long g_stateDeleted0 = 0;
static unsigned long g_stateMaxLive = 0;
static unsigned long g_stateMaxPlaying = 0;

static volatile int g_evSeq = 0;
static volatile int g_evConsumed = 0;
static char g_evLabel[2][16];
static int g_evKind[2];

uint64_t NowMs()
{
    return (uint64_t)GetTickCount();
}

void Tick(int force)
{
    uint64_t now = NowMs();
    if (!g_started) { g_started = 1; g_lastTick = now; if (!force) return; }
    if (!force && now - g_lastTick < 10000) return;
    unsigned long dPlays = g_st.plays - g_tickPlays;
    unsigned long dLocks = g_st.locks - g_tickLocks;
    unsigned long dStreamLocks = g_st.streamLocks - g_tickStreamLocks;
    unsigned long long dBytes = g_st.lockBytes - g_tickBytes;
    Stage4Log("R0DSND t=%lums buffers=%lu (primary=%lu secondary=%lu 3d=%lu streams=%lu) "
              "playing=%lu maxPlaying=%lu plays=%lu (+%lu/10s) stops=%lu locks=%lu (+%lu/10s "
              "stream +%lu/10s) lockKB=%lu (+%lu/10s) getpos=%lu q3d=%lu qLis=%lu rel=%lu",
              (unsigned long)(now - g_lastTick),
              g_st.buffers, g_st.primary, g_st.secondary, g_st.threeD, g_st.streams,
              g_playing, g_st.playingMax, g_st.plays, dPlays, g_st.stops,
              g_st.locks, dLocks, dStreamLocks,
              (unsigned long)(g_st.lockBytes / 1024),
              (unsigned long)(dBytes / 1024),
              g_st.getpos, g_st.query3d, g_st.queryListener, g_st.releases);
    g_lastTick = now;
    g_tickPlays = g_st.plays;
    g_tickLocks = g_st.locks;
    g_tickStreamLocks = g_st.streamLocks;
    g_tickBytes = g_st.lockBytes;
}

void PlayCount(int on)
{
    if (on) { ++g_playing; if (g_playing > g_st.playingMax) g_st.playingMax = g_playing; }
    else if (g_playing) --g_playing;
}

class FakeDS3DBuffer : public IDirectSound3DBuffer
{
public:
    R0_SYS_ALLOC
    FakeDS3DBuffer()
    {
        mParams.dwSize = sizeof(mParams);
        memset(&mParams.vPosition, 0, sizeof(mParams.vPosition));
        memset(&mParams.vVelocity, 0, sizeof(mParams.vVelocity));
        memset(&mParams.vConeOrientation, 0, sizeof(mParams.vConeOrientation));
        mParams.dwInsideConeAngle = 360;
        mParams.dwOutsideConeAngle = 360;
        mParams.lConeOutsideVolume = 0;
        mParams.flMinDistance = DS3D_DEFAULTMINDISTANCE;
        mParams.flMaxDistance = DS3D_DEFAULTMAXDISTANCE;
        mParams.dwMode = DS3DMODE_NORMAL;
    }

    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** ppv)
    {
        if (ppv) *ppv = 0;
        return E_NOINTERFACE;
    }
    virtual ULONG STDMETHODCALLTYPE AddRef() { return (ULONG)++m_r0ref; }
    virtual ULONG STDMETHODCALLTYPE Release() { const LONG r = --m_r0ref; if (r <= 0) delete this; return (ULONG)(r > 0 ? r : 0); }
    LONG m_r0ref = 1;

    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DBUFFER p)
    { if (!p) return E_POINTER; *p = mParams; p->dwSize = sizeof(DS3DBUFFER); return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetConeAngles(LPDWORD in, LPDWORD out)
    { *in = mParams.dwInsideConeAngle; *out = mParams.dwOutsideConeAngle; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetConeOrientation(LPD3DVECTOR v) { *v = mParams.vConeOrientation; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetConeOutsideVolume(LPLONG v) { *v = mParams.lConeOutsideVolume; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetMaxDistance(LPD3DVALUE v) { *v = mParams.flMaxDistance; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetMinDistance(LPD3DVALUE v) { *v = mParams.flMinDistance; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetMode(LPDWORD v) { *v = mParams.dwMode; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetPosition(LPD3DVECTOR v) { *v = mParams.vPosition; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(LPD3DVECTOR v) { *v = mParams.vVelocity; return DS_OK; }

    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DBUFFER p, DWORD)
    { if (!p) return E_POINTER; mParams = *p; mParams.dwSize = sizeof(DS3DBUFFER); return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetConeAngles(DWORD in, DWORD out, DWORD)
    { mParams.dwInsideConeAngle = in; mParams.dwOutsideConeAngle = out; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetConeOrientation(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
    { mParams.vConeOrientation.x = x; mParams.vConeOrientation.y = y; mParams.vConeOrientation.z = z; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetConeOutsideVolume(LONG v, DWORD)
    { mParams.lConeOutsideVolume = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetMaxDistance(D3DVALUE v, DWORD)
    { mParams.flMaxDistance = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetMinDistance(D3DVALUE v, DWORD)
    { mParams.flMinDistance = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetMode(DWORD v, DWORD) { mParams.dwMode = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
    { mParams.vPosition.x = x; mParams.vPosition.y = y; mParams.vPosition.z = z; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
    { mParams.vVelocity.x = x; mParams.vVelocity.y = y; mParams.vVelocity.z = z; return DS_OK; }

private:
    DS3DBUFFER mParams;
};

class FakeDSListener : public IDirectSound3DListener
{
public:
    R0_SYS_ALLOC
    FakeDSListener()
    {
        memset(&mParams, 0, sizeof(mParams));
        mParams.dwSize = sizeof(mParams);
        mParams.vOrientFront.z = 1.0f;
        mParams.vOrientTop.y = 1.0f;
        mParams.flDistanceFactor = 1.0f;
        mParams.flRolloffFactor = 1.0f;
        mParams.flDopplerFactor = 1.0f;
    }

    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID, void** ppv)
    { if (ppv) *ppv = 0; return E_NOINTERFACE; }
    virtual ULONG STDMETHODCALLTYPE AddRef() { return (ULONG)++m_r0ref; }
    virtual ULONG STDMETHODCALLTYPE Release() { const LONG r = --m_r0ref; if (r <= 0) delete this; return (ULONG)(r > 0 ? r : 0); }
    LONG m_r0ref = 1;

    virtual HRESULT STDMETHODCALLTYPE GetAllParameters(LPDS3DLISTENER p)
    { if (!p) return E_POINTER; *p = mParams; p->dwSize = sizeof(DS3DLISTENER); return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetDistanceFactor(LPD3DVALUE v) { *v = mParams.flDistanceFactor; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetDopplerFactor(LPD3DVALUE v) { *v = mParams.flDopplerFactor; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetOrientation(LPD3DVECTOR f, LPD3DVECTOR t)
    { *f = mParams.vOrientFront; *t = mParams.vOrientTop; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetPosition(LPD3DVECTOR v) { *v = mParams.vPosition; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetRolloffFactor(LPD3DVALUE v) { *v = mParams.flRolloffFactor; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetVelocity(LPD3DVECTOR v) { *v = mParams.vVelocity; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetAllParameters(LPCDS3DLISTENER p, DWORD)
    { if (!p) return E_POINTER; mParams = *p; mParams.dwSize = sizeof(DS3DLISTENER); return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetDistanceFactor(D3DVALUE v, DWORD) { mParams.flDistanceFactor = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetDopplerFactor(D3DVALUE v, DWORD) { mParams.flDopplerFactor = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetOrientation(D3DVALUE fx, D3DVALUE fy, D3DVALUE fz,
                                                     D3DVALUE tx, D3DVALUE ty, D3DVALUE tz, DWORD)
    {
        mParams.vOrientFront.x = fx; mParams.vOrientFront.y = fy; mParams.vOrientFront.z = fz;
        mParams.vOrientTop.x = tx; mParams.vOrientTop.y = ty; mParams.vOrientTop.z = tz;
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE SetPosition(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
    { mParams.vPosition.x = x; mParams.vPosition.y = y; mParams.vPosition.z = z; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetRolloffFactor(D3DVALUE v, DWORD) { mParams.flRolloffFactor = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetVelocity(D3DVALUE x, D3DVALUE y, D3DVALUE z, DWORD)
    { mParams.vVelocity.x = x; mParams.vVelocity.y = y; mParams.vVelocity.z = z; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE CommitDeferredSettings() { return DS_OK; }

private:
    DS3DLISTENER mParams;
};

class FakeDS;

class FakeDSBuffer : public IDirectSoundBuffer8
{
public:
    R0_SYS_ALLOC
    FakeDSBuffer(FakeDS* ds, const DSBUFFERDESC* desc, bool primary)
        : m_ds(ds), m_data(0), m_bytes(0), m_flags(0), m_volume(0), m_pan(0),
          m_freq(44100), m_primary(primary), m_playing(0), m_loop(0),
          m_startMs(0), m_startPos(0), m_pos(0), m_format(0), m_fmtLen(0),
          m_everLocked(0), m_isStream(0), m_mixPos(0.0), m_mixValid(0), m_mixDriven(0), m_mixPeak(0), m_ref(1),
          m_uid(++g_nextUid), m_dead(0),
          m_writeTotal(0), m_readTotal(0), m_dryWrite(0), m_laps(0), m_lockPos(0), m_endPos(0), m_dryMs(0), m_dry(0), m_filledOnce(0), m_frameBytes(4), m_rateHz(0),
          m_underrunGrains(0), m_underrunFrames(0), m_resyncs(0),
          m_cursorCalls(0), m_cursorAdv(0), m_prevReportPos(0), m_op(0), m_opMs(0)
    {
        if (desc)
        {
            m_flags = desc->dwFlags;
            m_bytes = desc->dwBufferBytes;
            if (desc->lpwfxFormat)
            {
                unsigned len = sizeof(WAVEFORMATEX) + desc->lpwfxFormat->cbSize;
                if (len < sizeof(WAVEFORMATEX)) len = sizeof(WAVEFORMATEX);
                m_format = (WAVEFORMATEX*)malloc(len);
                if (m_format) { memcpy(m_format, desc->lpwfxFormat, len); m_fmtLen = len; }
                if (desc->lpwfxFormat->nSamplesPerSec)
                    m_freq = desc->lpwfxFormat->nSamplesPerSec;
                if (desc->lpwfxFormat->nBlockAlign)
                    m_frameBytes = desc->lpwfxFormat->nBlockAlign;
            }
            else if (primary)
            {

                memset(&m_primaryFmt, 0, sizeof(m_primaryFmt));
                m_primaryFmt.wFormatTag = WAVE_FORMAT_PCM;
                m_primaryFmt.nChannels = 2;
                m_primaryFmt.nSamplesPerSec = 48000;
                m_primaryFmt.wBitsPerSample = 16;
                m_primaryFmt.nBlockAlign = 4;
                m_primaryFmt.nAvgBytesPerSec = 48000 * 4;
                m_format = &m_primaryFmt;
                m_fmtLen = sizeof(WAVEFORMATEX);
            }
        }
        if (m_bytes)
        {
            m_data = calloc(1, m_bytes);
            if (!m_data) { m_bytes = 0; m_flags = 0; }
        }
        m_isStream = (m_bytes >= 16384) ? 1 : 0;
    }

    ~FakeDSBuffer()
    {
        Unlink();
        if (m_data) free(m_data);
        if (m_format && m_format != &m_primaryFmt) free(m_format);
    }

    void Unlink()
    {
        if (g_mixLock >= 0) sceKernelLockMutex(g_mixLock, 1, NULL);
        for (int i = 0; i < g_bufCount; ++i)
            if (g_bufList[i] == this)
            {
                for (int j = i; j + 1 < g_bufCount; ++j) g_bufList[j] = g_bufList[j + 1];
                --g_bufCount;
                break;
            }
        if (g_mixLock >= 0) sceKernelUnlockMutex(g_mixLock, 1);
    }
    void Retire()
    {
        Unlink();
        m_dead = 1;
        if (g_zombieCount < 64) { g_zombieList[g_zombieCount++] = this; return; }
        delete this;
    }
    void DeadCheck(const char* what)
    {
        if (!m_dead) return;
        ++g_useAfter;
        Stage4Log("R0DSERR use-after-release uid=%llu op=%s live=%d (the owner already Released it)",
                  m_uid, what, g_bufCount);
    }

    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv)
    {
        if (!ppv) return E_POINTER;
        *ppv = 0;
        if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, IID_IDirectSoundBuffer) ||
            IsEqualGUID(riid, IID_IDirectSoundBuffer8))
        {
            *ppv = (IDirectSoundBuffer8*)this;
            AddRef();
            return DS_OK;
        }
        if (IsEqualGUID(riid, IID_IDirectSound3DBuffer))
        {
            ++g_st.query3d;
            *ppv = (IDirectSound3DBuffer*)new FakeDS3DBuffer();
            return DS_OK;
        }
        if (IsEqualGUID(riid, IID_IDirectSound3DListener) && m_primary)
        {
            ++g_st.queryListener;
            *ppv = (IDirectSound3DListener*)new FakeDSListener();
            return DS_OK;
        }

        return E_NOINTERFACE;
    }
    virtual ULONG STDMETHODCALLTYPE AddRef() { return (ULONG)++m_ref; }
    virtual ULONG STDMETHODCALLTYPE Release()
    {
        LONG r = --m_ref;
        ++g_st.releases;
        if (r <= 0)
        {
            ++g_deleted;
            if (g_dsZombieOn) Retire(); else delete this;
        }
        return (ULONG)r;
    }

    virtual HRESULT STDMETHODCALLTYPE GetCaps(LPDSBCAPS p)
    {
        if (g_dsFixA) DsTrace("GetCaps", m_uid, (int)m_bytes, 0, 0);
        if (!p) return E_POINTER;
        memset(p, 0, sizeof(*p));
        p->dwSize = sizeof(*p);
        p->dwFlags = m_flags;
        p->dwBufferBytes = m_bytes;
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE GetCurrentPosition(LPDWORD play, LPDWORD write)
    {
        DeadCheck("GetCurrentPosition");
        ++g_st.getpos;
        EnterOp(2);
        if (g_dsFixA) DsTrace("GetPos-in", m_uid, m_playing, (int)m_pos, (int)m_bytes);
        Advance();
        Tick(0);

        ++m_cursorCalls;
        if (m_bytes)
        {
            const DWORD d = (m_pos >= m_prevReportPos) ? (m_pos - m_prevReportPos)
                                                       : (m_pos + m_bytes - m_prevReportPos);
            m_cursorAdv += d;
        }
        m_prevReportPos = m_pos;
        if (play) *play = m_pos;
        if (write) *write = NextPos();
        if (g_dsFixA) DsTrace("GetPos-out", m_uid, m_playing, (int)m_pos, write ? (int)*write : -1);
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE GetFormat(LPWAVEFORMATEX wfx, DWORD size, LPDWORD written)
    {
        const unsigned len = m_fmtLen ? m_fmtLen : sizeof(WAVEFORMATEX);
        if (written) *written = len;
        if (!wfx || size == 0) return DS_OK;
        if (!m_format || size < len) return E_INVALIDARG;
        memcpy(wfx, m_format, len);
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE GetVolume(LPLONG v) { if (v) *v = m_volume; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetPan(LPLONG v) { if (v) *v = m_pan; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetFrequency(LPDWORD v) { if (v) *v = m_freq; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetStatus(LPDWORD v)
    {
        EnterOp(8);
        if (g_dsFixA) DsTrace("GetStatus-in", m_uid, m_playing, (int)m_pos, 0);
        Advance();
        if (v)
        {
            *v = 0;
            if (m_playing) *v |= DSBSTATUS_PLAYING | (m_loop ? DSBSTATUS_LOOPING : 0);
            *v |= DSBSTATUS_LOCSOFTWARE;
        }
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Initialize(LPDIRECTSOUND, LPCDSBUFFERDESC) { return DS_OK; }

    virtual HRESULT STDMETHODCALLTYPE Lock(DWORD offset, DWORD bytes,
                                           LPVOID* p1, LPDWORD n1, LPVOID* p2, LPDWORD n2,
                                           DWORD flags)
    {
        DeadCheck("Lock");
        EnterOp(4);
        if (g_dsFixA) DsTrace("Lock", m_uid, (int)offset, (int)bytes, (int)flags);
        ++g_st.locks;
        if (!m_data || !m_bytes)
        {
            if (p1) *p1 = 0; if (n1) *n1 = 0;
            if (p2) *p2 = 0; if (n2) *n2 = 0;
            ExitOp();
            return DS_OK;
        }
        if (flags & DSBLOCK_ENTIREBUFFER) { offset = 0; bytes = m_bytes; }
        if (offset >= m_bytes) { ExitOp(); return E_INVALIDARG; }

        if (!g_r0SndWrap && bytes > m_bytes - offset) bytes = m_bytes - offset;
        if (bytes > m_bytes) bytes = m_bytes;
        DWORD first = bytes;
        DWORD second = 0;
        if (offset + bytes > m_bytes)
        {
            first = m_bytes - offset;
            second = bytes - first;
        }
        if (p1) *p1 = (unsigned char*)m_data + offset;
        if (n1) *n1 = first;
        if (p2) *p2 = second ? m_data : 0;
        if (n2) *n2 = second;
        g_st.lockBytes += bytes; m_lockPos = offset;
        if (!m_everLocked) { m_everLocked = 1; ++g_st.streams; }
        if (m_isStream) ++g_st.streamLocks;
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Play(DWORD a1, DWORD a2, DWORD flags)
    {
        DeadCheck("Play");
        EnterOp(6);
        if (g_dsFixA) DsTrace("Play", m_uid, (int)flags, (int)m_pos, (int)a1);
        ++g_st.plays;
        const int was = m_playing;
        m_loop = (flags & DSBPLAY_LOOPING) ? 1 : 0;
        if (!m_playing) { m_playing = 1; if (!was) PlayCount(1); }
        m_startMs = NowMs();
        m_startPos = m_pos;
        if (!was) m_mixValid = 0;
        Tick(0);
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE SetCurrentPosition(DWORD pos)
    {
        EnterOp(9);
        if (g_dsFixA) DsTrace("SetCurPos", m_uid, (int)pos, (int)m_pos, 0);
        m_pos = (m_bytes && pos >= m_bytes) ? m_bytes - 1 : pos;
        m_mixValid = 0;
        m_startMs = NowMs();
        m_startPos = m_pos;

        m_readTotal = (m_writeTotal > m_bytes) ? (m_writeTotal - m_bytes) : 0;
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE SetFormat(LPCWAVEFORMATEX wfx)
    {
        if (!wfx) return E_POINTER;
        unsigned len = sizeof(WAVEFORMATEX) + wfx->cbSize;
        if (len < sizeof(WAVEFORMATEX)) len = sizeof(WAVEFORMATEX);
        if (m_format && m_format != &m_primaryFmt) free(m_format);
        if (m_primary && wfx->nAvgBytesPerSec == 0)
        {
            memcpy(&m_primaryFmt, wfx, sizeof(WAVEFORMATEX));
            m_format = &m_primaryFmt;
            m_fmtLen = sizeof(WAVEFORMATEX);
        }
        else
        {
            m_format = (WAVEFORMATEX*)malloc(len);
            if (!m_format) return E_OUTOFMEMORY;
            memcpy(m_format, wfx, len);
            m_fmtLen = len;
        }
        if (wfx->nSamplesPerSec) m_freq = wfx->nSamplesPerSec;
        if (wfx->nBlockAlign) m_frameBytes = wfx->nBlockAlign;
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE SetVolume(LONG v) { DeadCheck("SetVolume"); m_volume = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetPan(LONG v) { m_pan = v; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetFrequency(DWORD v)
    {
        if (!v) return DS_OK;
        EnterOp(3);
        if (g_dsFixA) DsTrace("SetFreq", m_uid, (int)v, m_playing, (int)m_pos);

        m_freq = v;
        if (g_dsFixA) DsTrace("SetFreq-out", m_uid, (int)v, m_startPos, m_startMs);
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Stop()
    {
        DeadCheck("Stop");
        EnterOp(7);
        if (g_dsFixA) DsTrace("Stop", m_uid, m_playing, (int)m_pos, 0);
        ++g_st.stops;
        if (m_playing) { m_playing = 0; PlayCount(0); }
        Advance();
        Tick(0);
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Unlock(LPVOID, DWORD n1, LPVOID, DWORD n2)
    {
        DeadCheck("Unlock");
        EnterOp(5);
        ++g_st.unlocks;

        m_endPos = m_bytes ? (DWORD)((m_lockPos + n1 + n2) % m_bytes) : 0;
        m_writeTotal += (uint64_t)n1 + (uint64_t)n2;
        if (m_writeTotal >= (uint64_t)m_bytes) m_filledOnce = 1;
        ExitOp();
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE Restore() { return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetFX(DWORD, LPDSEFFECTDESC, LPDWORD)
    { return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE AcquireResources(DWORD, DWORD, LPDWORD)
    { return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetObjectInPath(REFGUID, DWORD, REFGUID, LPVOID* ppv)
    { if (ppv) *ppv = 0; return E_NOTIMPL; }

    void DataStats(unsigned long& nz, unsigned long& total, int& peak) const
    {
        nz = 0; total = 0; peak = 0;
        if (!m_data || m_bytes < 2) return;
        const short* s = (const short*)m_data;
        const unsigned long n = m_bytes / 2;
        for (unsigned long i = 0; i < n; ++i)
        {
            int v = s[i];
            if (v) ++nz;
            if (v > peak) peak = v;
            if (-v > peak) peak = -v;
        }
        total = n;
    }

    void MixInto(int32_t* mix, int frames, int outRate, int* playingCount)
    {
        if (!m_data || m_bytes < 8 || !m_playing || m_primary) return;
        Advance();
        if (!m_playing) return;
        const int ch = (m_format && m_format->nChannels) ? (int)m_format->nChannels : 1;
        const int bits = (m_format && m_format->wBitsPerSample) ? (int)m_format->wBitsPerSample : 16;
        if (bits != 16 || ch < 1 || ch > 2) return;
        const int frameBytes = ch * 2;
        const int nFrames = (int)(m_bytes / (unsigned)frameBytes);
        if (nFrames < 2) return;

        double step = (double)m_freq / (double)outRate;
        if (step <= 0.0) step = 1.0;
        if (step > 16.0) step = 16.0;

        double cursor = (double)m_pos / (double)frameBytes;
        if (g_dsClock)
        {
            if (!m_mixValid || !m_mixDriven) { m_mixPos = cursor; m_mixValid = 1; }
            m_mixDriven = 1;
        }
        else if (g_dsFixB)
        {

            m_mixPos = cursor;
            m_mixValid = 1;
        }
        else if (!m_mixValid) { m_mixPos = cursor; m_mixValid = 1; }
        else
        {
            double d = cursor - m_mixPos;
            while (d >  nFrames * 0.5) d -= nFrames;
            while (d < -nFrames * 0.5) d += nFrames;
            const double lim = 0.060 * (double)outRate;
            if (d > lim || d < -lim) { m_mixPos = cursor; ++m_resyncs; }
        }

        int mixFrames = frames;

        if (m_dry && m_writeTotal != m_dryWrite && m_filledOnce && m_loop && m_bytes)
        {
            const uint64_t lead = ((uint64_t)m_endPos + m_bytes - (uint64_t)(cursor * frameBytes) % m_bytes) % m_bytes;
            const uint64_t have = (m_writeTotal > m_readTotal) ? (m_writeTotal - m_readTotal) : 0;
            const bool lap = lead > have + m_bytes / 4 && m_writeTotal >= lead;
            if (lap) { m_readTotal = m_writeTotal - lead; ++m_laps; }
            Stage4Log("R0SNDLAP t=%.3f s buffer=%d dry for %.0f ms %s, lead now %.0f ms", NowMs() / 1000.0, m_uid, (double)((DWORD)NowMs() - m_dryMs), lap ? "one ring lost" : "caught up", (double)lead / frameBytes * 1000.0 / (m_freq ? m_freq : 1));
            m_dry = 0;
        }
        {
            const uint64_t avail = (m_writeTotal > m_readTotal) ? (m_writeTotal - m_readTotal) : 0;
            const uint64_t cap = (avail > (uint64_t)m_bytes) ? (uint64_t)m_bytes : avail;
            const double needBytes = (double)frames * step * (double)frameBytes;
            if ((double)cap < needBytes)
            {
                ++m_underrunGrains;
                if (!m_dry && m_filledOnce && m_loop) { m_dry = 1; m_dryWrite = m_writeTotal; m_dryMs = (DWORD)NowMs(); }
                m_underrunFrames += (unsigned long)(frames - (int)((double)cap / (step * (double)frameBytes)));
                if (g_dsFixB && !m_filledOnce)
                {
                    mixFrames = (int)((double)cap / (step * (double)frameBytes));
                    if (mixFrames < 0) mixFrames = 0;
                }
            }
        }
        m_readTotal += (uint64_t)((double)mixFrames * step * (double)frameBytes);
        {
            const uint64_t lead = (m_writeTotal > m_readTotal) ? (m_writeTotal - m_readTotal) : 0;
            m_leadSum += (double)(lead > (uint64_t)m_bytes ? (uint64_t)m_bytes : lead); ++m_leadN; }

        float vg = powf(10.0f, (float)m_volume / 2000.0f);
        if (vg > 1.0f) vg = 1.0f;
        const float gl = vg * powf(10.0f, (m_pan > 0 ? -(float)m_pan : 0.0f) / 2000.0f);
        const float gr = vg * powf(10.0f, (m_pan < 0 ?  (float)m_pan : 0.0f) / 2000.0f);
        const int16_t* s16 = (const int16_t*)m_data;
        double p = m_mixPos;
        for (int i = 0; i < mixFrames; ++i)
        {
            while (p >= (double)nFrames) p -= (double)nFrames;
            if (p < 0.0) p = 0.0;
            const int i0 = (int)p;
            int i1 = i0 + 1;
            if (i1 >= nFrames) { if (!m_loop) i1 = i0; else i1 = 0; }
            const float fr = (float)(p - (double)i0);
            float l0, r0, l1, r1;
            if (ch == 2)
            {
                l0 = (float)s16[(size_t)i0 * 2]; r0 = (float)s16[(size_t)i0 * 2 + 1];
                l1 = (float)s16[(size_t)i1 * 2]; r1 = (float)s16[(size_t)i1 * 2 + 1];
            }
            else { l0 = r0 = (float)s16[i0]; l1 = r1 = (float)s16[i1]; }
            const int32_t sl = (int32_t)((l0 + (l1 - l0) * fr) * gl);
            const int32_t sr = (int32_t)((r0 + (r1 - r0) * fr) * gr);
            mix[i * 2 + 0] += sl;
            mix[i * 2 + 1] += sr;

            const unsigned long al = (unsigned long)(sl < 0 ? -sl : sl);
            const unsigned long ar = (unsigned long)(sr < 0 ? -sr : sr);
            if (al > m_mixPeak) m_mixPeak = al;
            if (ar > m_mixPeak) m_mixPeak = ar;
            p += step;
            if (p >= (double)nFrames && !m_loop)
            {
                m_playing = 0;
                break;
            }
        }
        m_mixPos = p;
        if (g_dsClock)
        {

            if (m_playing)
            {
                double q = p;
                while (q >= (double)nFrames) q -= (double)nFrames;
                m_pos = (DWORD)q * (DWORD)frameBytes;
            }
            else
            {
                m_pos = m_bytes;
                PlayCount(0);
            }
        }
        ++*playingCount;
    }
private:
    DWORD BytesPerMs() const
    {
        if (!m_format || m_format->nAvgBytesPerSec == 0) return m_bytes ? 192 : 0;
        DWORD b = m_format->nAvgBytesPerSec / 1000;
        return b ? b : 1;
    }
    DWORD FrameBytes() const { return m_frameBytes ? m_frameBytes : 2; }

    double BytesPerMsAtFreq() const
    {
        return (double)m_freq * (double)FrameBytes() / 1000.0;
    }
    void Advance()
    {
        if (!m_playing || !m_bytes) return;
        if (g_dsClock && m_mixDriven && g_mixRun) return;
        const uint64_t now = NowMs();
        if (g_dsFixA)
        {
            DsTrace("Advance", m_uid, (int)m_bytes, m_playing, (int)m_pos);

            if (m_freq != m_rateHz) { m_rateHz = m_freq; m_startPos = m_pos; m_startMs = now; }
            uint64_t dt = (now >= m_startMs) ? (now - m_startMs) : 0;
            if (now < m_startMs) { m_startMs = now; m_startPos = m_pos; }
            const uint64_t adv = (dt * (uint64_t)m_freq * (uint64_t)FrameBytes()) / 1000ull;
            const uint64_t total = (uint64_t)m_startPos + adv;
            if (m_loop)
            {
                m_pos = (DWORD)(total % (uint64_t)m_bytes);
            }
            else if (total >= (uint64_t)m_bytes)
            {
                m_pos = m_bytes;
                m_playing = 0;
                PlayCount(0);
            }
            else
            {
                m_pos = (DWORD)total;
            }
            if (g_dsFixA) DsTrace("Advance-out", m_uid, m_playing, (int)m_pos, 0);
            return;
        }
        const uint64_t adv = (now - m_startMs) * (uint64_t)BytesPerMs();
        const uint64_t total = (uint64_t)m_startPos + adv;
        if (m_loop)
        {
            m_pos = (DWORD)(total % m_bytes);
        }
        else if (total >= m_bytes)
        {
            m_pos = m_bytes;
            m_playing = 0;
            PlayCount(0);
        }
        else
        {
            m_pos = (DWORD)total;
        }
    }
    DWORD NextPos() const
    {
        if (!m_bytes || !m_playing) return m_pos;
        if (g_dsFixA)
        {

            double lat = BytesPerMsAtFreq() * 15.0;
            DWORD p = m_pos + (DWORD)lat;
            return p % m_bytes;
        }
        DWORD p = m_pos + BytesPerMs() * 5;
        return p % m_bytes;
    }

public:
    double MixLeadMsTake() { const double ms = (m_leadN && BytesPerMs()) ? m_leadSum / m_leadN / (double)BytesPerMs() : 0.0;
                             m_leadSum = 0.0; m_leadN = 0; return ms; }
    int MixPlaying() const { return m_playing; }
    LONG MixVolume() const { return m_volume; }
    LONG MixPan() const { return m_pan; }
    DWORD MixFreq() const { return m_freq; }
    unsigned MixBytes() const { return m_bytes; }
    int MixChannels() const { return (m_format && m_format->nChannels) ? (int)m_format->nChannels : 0; }
    int MixRate() const { return (m_format && m_format->nSamplesPerSec) ? (int)m_format->nSamplesPerSec : 0; }
    unsigned long MixPeakTake() { const unsigned long p = m_mixPeak; m_mixPeak = 0; return p; }

    unsigned long MixUnderrunGrains() const { return m_underrunGrains; }
    unsigned long MixLaps() const { return m_laps; }
    unsigned long MixUnderrunFrames() const { return m_underrunFrames; }
    unsigned long MixResyncs() const { return m_resyncs; }
    unsigned long MixCursorCalls() const { return m_cursorCalls; }
    unsigned long long MixUid() const { return m_uid; }

    int MixStuckOp(unsigned long long* ageMs) const
    {
        if (ageMs) *ageMs = m_op ? (NowMs() - m_opMs) : 0;
        return m_op;
    }
    void EnterOp(int op) { if (g_dsFix) { m_op = op; m_opMs = NowMs(); } }
    void ExitOp() { if (g_dsFix) m_op = 0; }
    double MixCursorMsPerCall() const
    {
        if (!m_cursorCalls) return 0.0;
        const double bytes = (double)m_cursorAdv / (double)m_cursorCalls;
        const double rate = BytesPerMsAtFreq();
        return rate > 0.0 ? bytes / rate : 0.0;
    }

    double m_mixPos;
    int m_mixValid;
    double m_leadSum = 0.0; unsigned long m_leadN = 0;
    volatile int m_mixDriven;
    unsigned long m_mixPeak;

private:
    FakeDS* m_ds;
    void* m_data;
    DWORD m_bytes;
    DWORD m_flags;
    LONG m_volume;
    LONG m_pan;
    DWORD m_freq;
    int m_primary;
    int m_playing;
    int m_loop;
    uint64_t m_startMs;
    DWORD m_startPos;
    DWORD m_pos;
    WAVEFORMATEX* m_format;
    unsigned m_fmtLen;
    WAVEFORMATEX m_primaryFmt;
    int m_everLocked;
    int m_isStream;
    LONG m_ref;
    unsigned long long m_uid;
    int m_dead;

    uint64_t m_writeTotal;
    uint64_t m_readTotal;
    uint64_t m_dryWrite; unsigned long m_laps; DWORD m_lockPos, m_endPos, m_dryMs; int m_dry;
    int m_filledOnce;
    DWORD m_frameBytes;
    DWORD m_rateHz;
    unsigned long m_underrunGrains, m_underrunFrames;
    unsigned long m_resyncs;
    unsigned long m_cursorCalls;
    unsigned long long m_cursorAdv;
    DWORD m_prevReportPos;
    volatile int m_op;
    volatile uint64_t m_opMs;
};

class FakeDS : public IDirectSound8
{
public:
    R0_SYS_ALLOC
    FakeDS() : m_ref(1), m_speaker(DSSPEAKER_STEREO) {}

    virtual HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv)
    {
        if (!ppv) return E_POINTER;
        *ppv = 0;
        if (IsEqualGUID(riid, IID_IUnknown) || IsEqualGUID(riid, IID_IDirectSound) ||
            IsEqualGUID(riid, IID_IDirectSound8))
        {
            *ppv = (IDirectSound8*)this;
            AddRef();
            return DS_OK;
        }
        return E_NOINTERFACE;
    }
    virtual ULONG STDMETHODCALLTYPE AddRef() { return (ULONG)++m_ref; }
    virtual ULONG STDMETHODCALLTYPE Release()
    {
        LONG r = --m_ref;
        if (r <= 0) { delete this; return 0; }
        return (ULONG)r;
    }

    virtual HRESULT STDMETHODCALLTYPE CreateSoundBuffer(LPCDSBUFFERDESC desc,
                                                        LPDIRECTSOUNDBUFFER* out,
                                                        IUnknown*)
    {
        if (!desc || !out) return E_POINTER;
        *out = 0;
        const bool primary = (desc->dwFlags & DSBCAPS_PRIMARYBUFFER) != 0;
        if (!primary && !desc->lpwfxFormat) return E_INVALIDARG;
        FakeDSBuffer* b = new FakeDSBuffer(this, desc, primary);
        if (!b) return E_OUTOFMEMORY;
        *out = (IDirectSoundBuffer*)b;
        ++g_st.buffers;
        if (primary) ++g_st.primary; else ++g_st.secondary;
        if (!primary && (desc->dwFlags & DSBCAPS_CTRL3D)) ++g_st.threeD;
        if (!primary && g_bufCount < 64)
        {
            if (g_mixLock >= 0) sceKernelLockMutex(g_mixLock, 1, NULL);
            if (g_bufCount < 64) g_bufList[g_bufCount++] = b;
            if (g_mixLock >= 0) sceKernelUnlockMutex(g_mixLock, 1);
        }
        if (g_st.buffers <= 24 || (g_st.buffers % 64) == 0)
        {
            Stage4Log("R0DSND BUF #%lu %s bytes=%lu flags=0x%lx fmt=%s ch=%u rate=%u",
                      g_st.buffers, primary ? "primary" : "secondary",
                      (unsigned long)desc->dwBufferBytes, (unsigned long)desc->dwFlags,
                      desc->lpwfxFormat
                          ? (desc->lpwfxFormat->wBitsPerSample == 8 ? "pcm8" : "pcm16")
                          : "none",
                      desc->lpwfxFormat ? (unsigned)desc->lpwfxFormat->nChannels : 0u,
                      desc->lpwfxFormat ? (unsigned)desc->lpwfxFormat->nSamplesPerSec : 0u);
        }
        Tick(0);
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE GetCaps(LPDSCAPS p)
    {
        if (!p) return E_POINTER;
        memset(p, 0, sizeof(*p));
        p->dwSize = sizeof(*p);

        p->dwFlags = DSCAPS_PRIMARY8BIT | DSCAPS_PRIMARY16BIT | DSCAPS_PRIMARYMONO |
                     DSCAPS_PRIMARYSTEREO | DSCAPS_SECONDARY8BIT | DSCAPS_SECONDARY16BIT |
                     DSCAPS_SECONDARYMONO | DSCAPS_SECONDARYSTEREO;
        p->dwPrimaryBuffers = 1;
        p->dwMinSecondarySampleRate = 100;
        p->dwMaxSecondarySampleRate = 200000;
        p->dwMaxHwMixingAllBuffers = g_dsHwMix ? 1 : 0;
        p->dwMaxHwMixingStaticBuffers = 0;
        p->dwMaxHwMixingStreamingBuffers = 0;
        p->dwFreeHwMixingAllBuffers = 0;
        p->dwFreeHwMixingStaticBuffers = 0;
        p->dwFreeHwMixingStreamingBuffers = 0;
        p->dwMaxHw3DAllBuffers = 0;
        p->dwMaxHw3DStaticBuffers = 0;
        p->dwMaxHw3DStreamingBuffers = 0;
        p->dwFreeHw3DAllBuffers = 0;
        p->dwFreeHw3DStaticBuffers = 0;
        p->dwFreeHw3DStreamingBuffers = 0;
        p->dwTotalHwMemBytes = 0;
        p->dwFreeHwMemBytes = 0;
        p->dwUnlockTransferRateHwBuffers = 0;
        p->dwPlayCpuOverheadSwBuffers = 0;
        return DS_OK;
    }
    virtual HRESULT STDMETHODCALLTYPE DuplicateSoundBuffer(LPDIRECTSOUNDBUFFER,
                                                           LPDIRECTSOUNDBUFFER* out)
    { if (out) *out = 0; return E_NOTIMPL; }
    virtual HRESULT STDMETHODCALLTYPE SetCooperativeLevel(HWND, DWORD) { return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE Compact() { return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE GetSpeakerConfig(LPDWORD p)
    { if (p) *p = m_speaker; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE SetSpeakerConfig(DWORD cfg) { m_speaker = cfg; return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE Initialize(LPCGUID) { return DS_OK; }
    virtual HRESULT STDMETHODCALLTYPE VerifyCertification(LPDWORD p)
    { if (p) *p = 0; return DS_OK; }

private:
    LONG m_ref;
    DWORD m_speaker;
};

struct MixStats
{
    unsigned long long frames;
    unsigned long long mixUs;
    unsigned long buffersMixed;
    unsigned long peak;
    unsigned long clipped;
    unsigned long errors;
    unsigned long long dumpFrames;
    double beat;
};

static MixStats g_mx;
static FILE* g_mixWav = 0;
static unsigned long g_mixWavBytes = 0;

static char g_dumpLabel[16] = "";
static double g_dumpStartAudio = 0.0, g_dumpEndAudio = 0.0;
static unsigned long long g_dumpPeak = 0, g_dumpNonzero = 0, g_dumpSamples = 0, g_dumpClip = 0;
static int g_menuDone = 0;
static int g_menuPending = 0;
static double g_menuAtAudio = 0.0;
static int g_matchPending = 0, g_matchReset = 0;
static char g_matchLabel[16] = "";
static double g_matchEventAudio = 0.0;

extern "C" double Stage4StatusMissionTime(void);

static int TokFlag(const char* b, const char* t)
{
    const size_t n = strlen(t);
    const char* p = b;
    while ((p = strstr(p, t)))
    {
        const char c = p[n];
        if (c == 0 || c == ' ' || c == '\n' || c == '\r' || c == '\t') return 1;
        p += n;
    }
    return 0;
}

static void CmdValues(void)
{
    if (g_mixDumpParsed >= 0.0) return;
    g_mixDumpParsed = 15.0;
    char b[4096] = {};
    FILE* f = fopen("ux0:data/swbf2/decomp_cmd.txt", "r");
    if (!f) return;
    const size_t n = fread(b, 1, sizeof(b) - 1, f);
    b[n] = 0;
    fclose(f);
    if (strstr(b, "/r0mixoff")) g_mixOff = 1;
    if (strstr(b, "/r0dszombie")) g_dsZombieOn = 1;
    if (TokFlag(b, "/r0dsfix")) { g_dsFixA = 1; g_dsFixB = 1; }
    if (TokFlag(b, "/r0dsclockoff")) g_dsClock = 0;
    if (TokFlag(b, "/r0dshw0")) g_dsHwMix = 0;
    if (TokFlag(b, "/r0dsfixa")) g_dsFixA = 1;
    if (TokFlag(b, "/r0dsfixb")) g_dsFixB = 1;
    if (g_dsFixA || g_dsFixB) g_dsFix = 1;
    const char* d = strstr(b, "/r0mixdump=");
    if (d)
    {
        if (!strncmp(d + 11, "state", 5))
        {
            double dur = 15.0;
            const char* comma = strchr(d + 11, ',');
            if (comma) { double v = 0; if (sscanf(comma + 1, "%lf", &v) == 1 && v > 0) dur = v; }
            g_mixDumpStateMode = 1;
            g_mixDumpDur = dur;
            g_mixDumpOn = 1;
        }
        else
        {
            double s = 0, dur = 0;
            if (sscanf(d + 11, "%lf,%lf", &s, &dur) == 2 && dur > 0)
            {
                g_mixDumpStart = s;
                g_mixDumpDur = dur;
                g_mixDumpOn = 1;
            }
        }
    }
}

static void WavHeader(FILE* f, unsigned long dataBytes, int rate, int channels)
{
    const unsigned long byteRate = (unsigned long)rate * channels * 2;
    unsigned char h[44];
    memset(h, 0, sizeof(h));
    memcpy(h + 0, "RIFF", 4);
    const unsigned long riff = 36 + dataBytes;
    h[4] = (unsigned char)(riff); h[5] = (unsigned char)(riff >> 8);
    h[6] = (unsigned char)(riff >> 16); h[7] = (unsigned char)(riff >> 24);
    memcpy(h + 8, "WAVEfmt ", 8);
    h[16] = 16; h[17] = 0; h[18] = 0; h[19] = 0;
    h[20] = 1; h[21] = 0;
    h[22] = (unsigned char)channels; h[23] = 0;
    h[24] = (unsigned char)(rate); h[25] = (unsigned char)(rate >> 8);
    h[26] = (unsigned char)(rate >> 16); h[27] = (unsigned char)(rate >> 24);
    h[28] = (unsigned char)(byteRate); h[29] = (unsigned char)(byteRate >> 8);
    h[30] = (unsigned char)(byteRate >> 16); h[31] = (unsigned char)(byteRate >> 24);
    h[32] = (unsigned char)(channels * 2); h[33] = 0;
    h[34] = 16; h[35] = 0;
    memcpy(h + 36, "data", 4);
    h[40] = (unsigned char)(dataBytes); h[41] = (unsigned char)(dataBytes >> 8);
    h[42] = (unsigned char)(dataBytes >> 16); h[43] = (unsigned char)(dataBytes >> 24);
    fseek(f, 0, SEEK_SET);
    fwrite(h, 1, 44, f);
}

static void MixLogLine(void)
{
    const double secs = (double)g_mx.frames / (double)MIX_OUT_RATE;
    const double cpuMs = (double)g_mx.mixUs / 1000.0;
    const double perSec = (secs > 0.0) ? cpuMs / secs : 0.0;
    int playing = 0, count = 0;
    if (g_mixLock >= 0) sceKernelLockMutex(g_mixLock, 1, NULL);
    for (int i = 0; i < g_bufCount; ++i)
    {
        ++count;
        if (g_bufList[i]->MixPlaying()) ++playing;
    }
    if (g_mixLock >= 0) sceKernelUnlockMutex(g_mixLock, 1);
    if ((unsigned long)count > g_stateMaxLive) g_stateMaxLive = (unsigned long)count;
    if (g_playing > g_stateMaxPlaying) g_stateMaxPlaying = g_playing;
    Stage4Log("R0MIX t=%.1fs frames=%llu buffers=%d playing=%d mix_ms=%.1f cpu=%.3fms/audio-s "
              "peak=%lu clip=%lu err=%lu wav_frames=%llu",
              secs, g_mx.frames, count, playing, cpuMs, perSec,
              g_mx.peak, g_mx.clipped, g_mx.errors, g_mx.dumpFrames);
    for (int i = 0; i < g_bufCount && i < 24; ++i)
    {
        Stage4Log("R0MIX BUF #%d bytes=%u %dch/%dHz freq=%u vol=%d pan=%d playing=%d peak10s=%lu "
                  "underrun=%lu underrun_frames=%lu resync=%lu poscalls=%lu posms=%.2f lead_ms=%.0f laps=%lu",
                  i + 1, g_bufList[i]->MixBytes(), g_bufList[i]->MixChannels(),
                  g_bufList[i]->MixRate(), (unsigned)g_bufList[i]->MixFreq(),
                  (int)g_bufList[i]->MixVolume(), (int)g_bufList[i]->MixPan(),
                  g_bufList[i]->MixPlaying(), g_bufList[i]->MixPeakTake(),
                  g_bufList[i]->MixUnderrunGrains(), g_bufList[i]->MixUnderrunFrames(),
                  g_bufList[i]->MixResyncs(), g_bufList[i]->MixCursorCalls(),
                  g_bufList[i]->MixCursorMsPerCall(), g_bufList[i]->MixLeadMsTake(), g_bufList[i]->MixLaps());
    }

    for (int i = 0; i < g_bufCount; ++i)
    {
        unsigned long long age = 0;
        const int op = g_bufList[i]->MixStuckOp(&age);
        if (op && age > 1000)
            Stage4Log("R0DSFIX STUCK uid=%llu op=%s age_ms=%llu",
                      g_bufList[i]->MixUid(), DsOpName(op), age);
    }
}

static void StateTableLine(const char* label)
{
    const unsigned long live = (unsigned long)g_bufCount;
    const unsigned long created = g_st.buffers - g_stateCreated0;
    const unsigned long released = g_deleted - g_stateDeleted0;
    Stage4Log("R0DSSTATE state=%s live=%lu created=%lu released=%lu playing=%lu "
              "maxLive=%lu maxPlaying=%lu useafter=%lu",
              label, live, created, released, g_playing,
              g_stateMaxLive, g_stateMaxPlaying, g_useAfter);
}

static void StateBegin(const char* label)
{
    StateTableLine(g_stateLabel);
    snprintf(g_stateLabel, sizeof(g_stateLabel), "%s", label);
    g_stateCreated0 = g_st.buffers;
    g_stateDeleted0 = g_deleted;
    g_stateMaxLive = (unsigned long)g_bufCount;
    g_stateMaxPlaying = g_playing;
    Stage4Log("R0DSSTATE begin state=%s live=%lu (from the game's PRESTATE breadcrumb)",
              g_stateLabel, (unsigned long)g_bufCount);
}

static void DumpClose(const char* why)
{
    if (!g_mixWav) return;
    WavHeader(g_mixWav, g_mixWavBytes, MIX_OUT_RATE, 2);
    fclose(g_mixWav);
    g_mixWav = 0;
    if (g_mixDumpStateMode)
    {
        const unsigned long pct = g_dumpSamples ? (unsigned long)((g_dumpNonzero * 100) / g_dumpSamples) : 0;
        Stage4Log("R0MIXSTATE WAV state=%s why=%s bytes=%lu frames=%llu peak=%llu "
                  "nonzero=%llu/%llu (%lu%%) clipped=%llu",
                  g_dumpLabel, why, g_mixWavBytes, g_mx.dumpFrames, g_dumpPeak,
                  g_dumpNonzero, g_dumpSamples, pct, g_dumpClip);
    }
    else
        Stage4Log("R0MIX WAV closed bytes=%lu frames=%llu (%.1fs)",
                  g_mixWavBytes, g_mx.dumpFrames,
                  (double)g_mx.dumpFrames / (double)MIX_OUT_RATE);
}

static void DumpOpenState(const char* label)
{
    if (g_mixWav) DumpClose("replaced");
    char path[96];
    snprintf(path, sizeof(path), "ux0:data/swbf2/r0mix_%s.wav", label);
    g_mixWav = fopen(path, "wb");
    if (!g_mixWav) { Stage4Log("R0MIXSTATE WAV open FAILED state=%s", label); return; }
    WavHeader(g_mixWav, 0, MIX_OUT_RATE, 2);
    g_mixWavBytes = 0;
    g_dumpPeak = g_dumpNonzero = g_dumpSamples = g_dumpClip = 0;
    snprintf(g_dumpLabel, sizeof(g_dumpLabel), "%s", label);
    const double start = (double)g_mx.frames / (double)MIX_OUT_RATE;
    g_dumpStartAudio = start;
    g_dumpEndAudio = start + g_mixDumpDur;
    Stage4Log("R0MIXSTATE WAV open state=%s path=%s start=%.2fs dur=%.2fs",
              label, path, start, g_mixDumpDur);
}

extern "C" void R0MovieMixInto(int* acc, int frames, int outRate);

extern "C" void R0MixSync(void) { if (g_mixLock >= 0) { sceKernelLockMutex(g_mixLock, 1, NULL); sceKernelUnlockMutex(g_mixLock, 1); } }
static int MixThread(SceSize, void*)
{
    CmdValues();
    int port = -1;
    if (!g_mixOff)
    {
        port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_BGM, MIX_GRAIN, MIX_OUT_RATE,
                                   SCE_AUDIO_OUT_MODE_STEREO);
        if (port < 0)
            Stage4Log("R0MIX BGM port failed 0x%08x - WAV only, wall-clock paced", (unsigned)port);
        else
            Stage4Log("R0MIX port open type=BGM grain=%d rate=%d stereo port=%d",
                      MIX_GRAIN, MIX_OUT_RATE, port);
    }
    else
        Stage4Log("R0MIX /r0mixoff: silent device (SOUND1 behaviour)");

    static int32_t acc[MIX_GRAIN * 2];
    static int16_t out[2][MIX_GRAIN * 2];
    int bi = 0;
    const uint64_t grainUs = (uint64_t)MIX_GRAIN * 1000000ull / (uint64_t)MIX_OUT_RATE;
    uint64_t clock0 = sceKernelGetProcessTimeWide();
    unsigned long long framesAtClock0 = 0;
    double nextLine = 10.0;

    if (!g_mixOff && g_mixDumpOn && !g_mixDumpStateMode)
    {
        g_mixWav = fopen("ux0:data/swbf2/r0mix.wav", "wb");
        if (g_mixWav)
        {
            WavHeader(g_mixWav, 0, MIX_OUT_RATE, 2);
            Stage4Log("R0MIX WAV dump ux0:data/swbf2/r0mix.wav start=%.1fs dur=%.1fs rate=%d stereo",
                      g_mixDumpStart, g_mixDumpDur, MIX_OUT_RATE);
        }
    }
    if (!g_mixOff && g_mixDumpStateMode)
        Stage4Log("R0MIXSTATE enabled: one r0mix_<state>.wav per PRESTATE state, %.1fs each",
                  g_mixDumpDur);

    while (g_mixRun)
    {
        const uint64_t t0 = sceKernelGetProcessTimeWide();
        memset(acc, 0, sizeof(acc));
        int playing = 0;
        if (g_mixLock >= 0) sceKernelLockMutex(g_mixLock, 1, NULL);
        for (int i = 0; i < g_bufCount; ++i)
            g_bufList[i]->MixInto(acc, MIX_GRAIN, MIX_OUT_RATE, &playing);
        R0MovieMixInto((int*)acc, MIX_GRAIN, MIX_OUT_RATE);
        if (g_mixLock >= 0) sceKernelUnlockMutex(g_mixLock, 1);
        g_mx.buffersMixed += (unsigned long)playing;

        unsigned long grainClip = 0;
        for (int i = 0; i < MIX_GRAIN * 2; ++i)
        {
            int32_t v = acc[i];
            if (v > 32767) { v = 32767; ++g_mx.clipped; ++grainClip; }
            else if (v < -32768) { v = -32768; ++g_mx.clipped; ++grainClip; }
            const unsigned long a = (unsigned long)(v < 0 ? -v : v);
            if (a > g_mx.peak) g_mx.peak = a;
            out[bi][i] = (int16_t)v;
        }
        g_mx.frames += (unsigned long long)MIX_GRAIN;
        g_mx.mixUs += sceKernelGetProcessTimeWide() - t0;
        const double now = (double)g_mx.frames / (double)MIX_OUT_RATE;

        if (g_evConsumed != g_evSeq)
        {
            __sync_synchronize();
            const int idx = g_evConsumed & 1;
            char lbl[16];
            int k = 0;
            for (; k < 15 && g_evLabel[idx][k]; ++k) lbl[k] = g_evLabel[idx][k];
            lbl[k] = 0;
            const int kind = g_evKind[idx];
            ++g_evConsumed;
            StateBegin(lbl);
            if (kind == 0)
            {
                if (!g_menuDone && g_mixDumpStateMode && !g_mixOff)
                { g_menuPending = 1; g_menuAtAudio = now + 25.0; }
            }
            else if (g_mixDumpStateMode && !g_mixOff)
            {
                g_matchPending = 1;
                g_matchReset = 1;
                g_matchEventAudio = now;
                snprintf(g_matchLabel, sizeof(g_matchLabel), "%s", lbl);
            }
        }
        if (g_menuPending && now >= g_menuAtAudio)
        {
            g_menuPending = 0;
            g_menuDone = 1;
            DumpOpenState("menu");
        }
        if (g_matchPending)
        {
            const double mt = Stage4StatusMissionTime();
            if (g_matchReset) { if (mt < 5.0) g_matchReset = 0; }
            else if (mt >= 12.0 || now - g_matchEventAudio > 60.0)
            {
                g_matchPending = 0;
                DumpOpenState(g_matchLabel);
            }
        }

        if (g_mixWav)
        {
            if (g_mixDumpStateMode)
            {
                if (now >= g_dumpStartAudio && now < g_dumpEndAudio)
                {
                    const size_t n = fwrite(out[bi], 1, sizeof(int16_t) * 2 * MIX_GRAIN, g_mixWav);
                    g_mixWavBytes += (unsigned long)n;
                    g_mx.dumpFrames += MIX_GRAIN;
                    g_dumpSamples += MIX_GRAIN * 2;
                    g_dumpClip += grainClip;
                    for (int i = 0; i < MIX_GRAIN * 2; ++i)
                    {
                        const int v = out[bi][i];
                        if (v) ++g_dumpNonzero;
                        const unsigned long a = (unsigned long)(v < 0 ? -v : v);
                        if (a > g_dumpPeak) g_dumpPeak = a;
                    }
                }
                else if (now >= g_dumpEndAudio)
                    DumpClose("window end");
            }
            else if (now >= g_mixDumpStart && now < g_mixDumpStart + g_mixDumpDur)
            {
                const size_t want = (size_t)(g_mixDumpDur * MIX_OUT_RATE) * 4;
                if (g_mixWavBytes < want)
                {
                    const size_t n = fwrite(out[bi], 1, sizeof(int16_t) * 2 * MIX_GRAIN, g_mixWav);
                    g_mixWavBytes += (unsigned long)n;
                    g_mx.dumpFrames += MIX_GRAIN;
                }
            }
            else if (now >= g_mixDumpStart + g_mixDumpDur)
                DumpClose("window end");
        }

        if (port >= 0)
        {
            const int rc = sceAudioOutOutput(port, out[bi]);
            if (rc < 0) ++g_mx.errors;
            bi ^= 1;
        }
        else
        {
            const uint64_t target = clock0 + ((g_mx.frames - framesAtClock0) * 1000000ull)
                                              / (uint64_t)MIX_OUT_RATE;
            const uint64_t nowUs = sceKernelGetProcessTimeWide();
            if (target > nowUs + 2000 && target - nowUs < 200000)
                sceKernelDelayThread((SceUInt)(target - nowUs));
            else if (nowUs > target + 200000)
            {

                clock0 = nowUs;
                framesAtClock0 = g_mx.frames;
            }
        }

        const double secs = (double)g_mx.frames / (double)MIX_OUT_RATE;
        if (secs >= nextLine)
        {
            MixLogLine();
            nextLine += 10.0;
        }
    }

    if (g_mixWav) DumpClose("exit");
    if (port >= 0) sceAudioOutReleasePort(port);
    (void)grainUs;
    return 0;
}

static void StartMixer(void)
{
    if (g_mixStarted) return;
    g_mixStarted = 1;
    CmdValues();
    if (g_mixOff)
    {

        Stage4Log("R0MIX /r0mixoff: silent device (SOUND1 behaviour), no mixer thread");
        return;
    }
    if (g_mixLock < 0) g_mixLock = sceKernelCreateMutex("r0mix", 0, 0, NULL);
    g_mixRun = 1;

    g_mixTid = sceKernelCreateThread("r0mix", MixThread, 0x100000E0, 0x8000, 0,
                                     SCE_KERNEL_CPU_MASK_USER_1 | SCE_KERNEL_CPU_MASK_USER_2, NULL);
    Stage4Log("THREAD r0mix uid=0x%08x affinity=0x%08x creatorAffinity=0x%08x", (unsigned)g_mixTid,
              (unsigned)sceKernelGetThreadCpuAffinityMask(g_mixTid), (unsigned)sceKernelGetThreadCpuAffinityMask(sceKernelGetThreadId()));
    if (g_mixTid < 0)
    {
        Stage4Log("R0MIX thread create failed 0x%08x", (unsigned)g_mixTid);
        g_mixRun = 0;
        return;
    }
    sceKernelStartThread(g_mixTid, 0, NULL);
}

}

static int s_dsFail = 0;

extern "C" int R0DSFail(void) { return s_dsFail; }
extern "C" void R0NetKeepState(int match);
extern "C" void R0MixStateEvent(const char* label)
{
    if (!label || !label[0]) return;
    R0NetKeepState(strncmp(label, "match", 5) == 0);
    const int slot = g_evSeq & 1;
    snprintf(g_evLabel[slot], sizeof(g_evLabel[slot]), "%s", label);
    g_evKind[slot] = (strncmp(label, "match", 5) == 0) ? 1 : 0;
    __sync_synchronize();
    ++g_evSeq;
    Stage4Log("R0DSSTATE event label=%s seq=%d", label, (int)g_evSeq);
}
extern "C" void R0DSFinal(void)
{
    Tick(1);
    for (int i = 0; i < g_bufCount; ++i)
    {
        unsigned long nz = 0, total = 0; int peak = 0;
        g_bufList[i]->DataStats(nz, total, peak);
        Stage4Log("R0DSND DATA #%d bytes=%lu nonzero=%lu (%lu%%) peak=%d",
                  i + 1, total * 2, nz, total ? (nz * 100) / total : 0, peak);
    }

    if (g_mixTid >= 0)
    {
        g_mixRun = 0;
        SceUInt to = 300 * 1000;
        sceKernelWaitThreadEnd(g_mixTid, NULL, &to);
        MixLogLine();
        StateTableLine(g_stateLabel);
        if (g_mixWav) DumpClose("exit");
    }

    for (int i = 0; i < g_zombieCount; ++i) delete g_zombieList[i];
    g_zombieCount = 0;
}
extern "C" void R0SetDSFail(int v) { s_dsFail = v ? 1 : 0; }

extern "C" unsigned R0DSLive(unsigned* playing)
{
    if (playing) *playing = g_playing;
    return (unsigned)g_bufCount;
}

extern "C" HRESULT FakeDirectSoundCreate8(const GUID*, LPDIRECTSOUND8* out, LPUNKNOWN)
{
    if (!out) return E_POINTER;
    *out = 0;
    if (g_mainTid < 0) g_mainTid = (int)sceKernelGetThreadId();
    if (R0DSFail())
    {
        Stage4Log("R0DSND /r0dsfail: nil device (the old rule)");
        return 0x80004005;
    }
    FakeDS* ds = new FakeDS();
    if (!ds) return E_OUTOFMEMORY;
    *out = (IDirectSound8*)ds;
    CmdValues();
    StartMixer();
    Stage4Log("R0DSND device created (fake DirectSound8; mixer %s; dsfix=%d a=%d b=%d)",
              g_mixOff ? "OFF (/r0mixoff)" : "on (sceAudioOut)", g_dsFix, g_dsFixA, g_dsFixB);
    return DS_OK;
}

extern "C" { volatile int g_r0SndJobBusy = 0; int g_r0SndJobOld = 0; }
static SceUID s_sjGo = -1, s_sjDone = -1, s_sjTid = -1, s_sjMain = -1;
static void (*s_sjFn)(float); static float s_sjArg;
static unsigned long long s_sjRunUs = 0, s_sjWaitUs = 0; static unsigned s_sjN = 0, s_sjHits = 0;

static int SndJobThread(SceSize, void*)
{
    for (;;)
    {
        sceKernelWaitSema(s_sjGo, 1, NULL);
        const unsigned long long t0 = sceKernelGetProcessTimeWide();
        s_sjFn(s_sjArg);
        s_sjRunUs += sceKernelGetProcessTimeWide() - t0;
        sceKernelSignalSema(s_sjDone, 1);
    }
    return 0;
}

extern "C" int R0SndJobIsMain(void) { return sceKernelGetThreadId() == s_sjMain; }
extern "C" int R0SndJobReady(void) { return !g_r0SndJobOld && s_sjTid != -2; }
extern "C" int R0SndJobStart(void (*pfnJob)(float), float fArg)
{
    if (g_r0SndJobOld || s_sjTid == -2) return 0;
    if (s_sjTid < 0)
    {
        s_sjGo = sceKernelCreateSema("r0sjgo", 0, 0, 1, NULL); s_sjDone = sceKernelCreateSema("r0sjdone", 0, 0, 1, NULL);
        const SceUID t = s_sjGo >= 0 && s_sjDone >= 0 ? sceKernelCreateThread("r0sndjob", SndJobThread, 0x10000100, 0x40000, 0, SCE_KERNEL_CPU_MASK_USER_2, NULL) : -1;
        if (t < 0 || sceKernelStartThread(t, 0, NULL) < 0) { s_sjTid = -2; Stage4Log("R0SNDJOB no thread 0x%08x: sound stays on the main thread", (unsigned)t); return 0; }
        s_sjTid = t; s_sjMain = sceKernelGetThreadId();
        Stage4Log("R0SNDJOB thread 0x%08x on core 2", (unsigned)t);
    }
    s_sjFn = pfnJob; s_sjArg = fArg;
    __sync_synchronize();
    g_r0SndJobBusy = 1;
    sceKernelSignalSema(s_sjGo, 1);
    return 1;
}

extern "C" void R0SndJobWait(void)
{
    if (!g_r0SndJobBusy) return;
    const unsigned long long t0 = sceKernelGetProcessTimeWide();
    sceKernelWaitSema(s_sjDone, 1, NULL);
    __sync_synchronize();
    g_r0SndJobBusy = 0;
    s_sjWaitUs += sceKernelGetProcessTimeWide() - t0;
    if (++s_sjN >= 300)
    {
        Stage4Log("R0SNDJOB runs=%u job=%.2f ms mainWait=%.3f ms callsWhileRunning=%u", s_sjN, s_sjRunUs / 1000.0 / s_sjN, s_sjWaitUs / 1000.0 / s_sjN, s_sjHits);
        s_sjRunUs = s_sjWaitUs = 0; s_sjN = 0;
    }
}

extern "C" void R0SndJobGuard(const char* pcWhere, void* pCaller)
{
    if (sceKernelGetThreadId() != s_sjMain) return;
    ++s_sjHits;
    static struct { void* p; unsigned n; } s_who[24];
    for (int i = 0; i < 24; ++i)
    {
        if (s_who[i].p && s_who[i].p != pCaller) continue;
        s_who[i].p = pCaller;
        const unsigned n = ++s_who[i].n;
        if (n == 1 || n == 10 || n == 100 || n == 1000) Stage4Log("R0SNDJOB main thread in %s while the job runs, caller %p (self %p), %u times: waiting", pcWhere, pCaller, (void*)R0SndJobGuard, n);
        break;
    }
    R0SndJobWait();
}
