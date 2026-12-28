
#include <windows.h>
#define INITGUID
#include <mediaobj.h>

extern "C" const GUID IID_IMediaBuffer =
    {0x59eff8b9, 0x938c, 0x4a26, {0x82, 0xf2, 0x95, 0xcb, 0x84, 0xcd, 0xc8, 0x37}};
extern "C" const GUID IID_IMediaObject =
    {0xd8ad0f58, 0x5494, 0x4102, {0x97, 0xc5, 0xec, 0x79, 0x8e, 0x59, 0xbc, 0xf4}};
extern "C" const GUID IID_IMediaObjectInPlace =
    {0x651b9ad0, 0x0fc7, 0x4aa9, {0x95, 0x38, 0xd8, 0x99, 0x31, 0x01, 0x07, 0x41}};

namespace std { void _Xbad_alloc() { abort(); } }

#include "RedEngineFL/movie/pc/pcRedMoviePlayer.h"
#include "RedEngineFL/Util/ext/Allocator.h"

extern "C" {

typedef long(__stdcall* BINKIOOPEN)(BINKIO* io, const char* name, unsigned long flags);
typedef void*(__stdcall* BINKMEMALLOC)(unsigned int bytes);
typedef void(__stdcall* BINKMEMFREE)(void* ptr);
typedef void*(__stdcall* BINKSNDSYSOPEN)(unsigned long param);

int __stdcall BinkSetIOSize(unsigned int) { return 0; }
BINKIOOPEN __stdcall BinkSetIO(BINKIOOPEN) { return 0; }
void __stdcall BinkSetMemory(BINKMEMALLOC, BINKMEMFREE) {}
void* __stdcall BinkOpenDirectSound(unsigned long) { return 0; }
int __stdcall BinkSetSoundSystem(BINKSNDSYSOPEN, unsigned long) { return 0; }
BINK* __stdcall BinkOpen(const char*, unsigned int) { return 0; }
void __stdcall BinkClose(BINK*) {}
char* __stdcall BinkGetError() { static char s[] = "bink: not available"; return s; }
int __stdcall BinkWait(BINK*) { return 0; }
int __stdcall BinkDoFrame(BINK*) { return 0; }
void __stdcall BinkNextFrame(BINK*) {}
int __stdcall BinkCopyToBuffer(BINK*, void*, int, unsigned int, unsigned int,
                               unsigned int, unsigned int) { return 0; }
int __stdcall BinkDX9SurfaceType(IDirect3DSurface9*) { return 0; }
void __stdcall BinkSetVolume(BINK*, unsigned int, int) {}

typedef int HSteamPipe;
typedef int HSteamUser;
bool __cdecl SteamAPI_Init() { return false; }
bool __cdecl SteamAPI_RestartAppIfNecessary(unsigned int) { return false; }
void __cdecl SteamAPI_Shutdown() {}
HSteamPipe __cdecl SteamAPI_GetHSteamPipe() { return 0; }
HSteamUser __cdecl SteamAPI_GetHSteamUser() { return 0; }
void* __cdecl SteamInternal_ContextInit(void*) { return 0; }
void* __cdecl SteamInternal_CreateInterface(const char*) { return 0; }
void __cdecl SteamAPI_RegisterCallResult(void*, unsigned long long) {}
void __cdecl SteamAPI_UnregisterCallResult(void*, unsigned long long) {}
void __cdecl SteamAPI_RunCallbacks() {}

}

#include "Steam/galaxy_api.h"
namespace galaxy { namespace api {
IGalaxy* GalaxyFactory::GetInstance() { return 0; }
IErrorManager* GalaxyFactory::GetErrorManager() { return 0; }
void GalaxyFactory::ResetInstance() {}
IGalaxy* GalaxyFactory::CreateInstance() { return 0; }
}}

namespace util {
template <>
MultiAllocator<HashTable<SubAllocator*, int, TNewArrayAlloc<SubAllocator*> > >::~MultiAllocator() {}
}
