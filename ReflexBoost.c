#include "MinHook.h"
#include "MemoryModule.h"
#include "resource.h"
#include <windows.h>
#include <stdio.h>
#include <stdint.h>

#define __UNUSED(x) (void)(x)
#define ID_NvAPI_D3D_SetSleepMode (uint32_t)0xAC1CA9E0

typedef uint32_t u32;
typedef uint8_t NvBool_t;
typedef uint8_t u8;
typedef int32_t i32;
typedef float f32;

// Layout of NV_SET_SLEEP_MODE_PARAMS_V1 from the NVAPI SDK (NvBool = 1 byte).
typedef struct SleepParams {
  u32 version;
  NvBool_t bLowLatencyMode;
  NvBool_t bLowLatencyBoost;
  u8 pad[2];
  u32 minimumIntervalUs;
  NvBool_t bUseMarkersToOptimize;
  u8 rsvd[31];
} SleepParams;
typedef void* (*QueryInterface_t)(u32 id);
typedef i32 (*SetSleepMode_t)(IUnknown* dev, SleepParams* p);
typedef MH_STATUS (*MH_Initialize_fn)(void);
typedef MH_STATUS (*MH_CreateHook_fn)(LPVOID pTarget, LPVOID pDetour, LPVOID* ppOriginal);
typedef MH_STATUS (*MH_EnableHook_fn)(LPVOID pTarget);

static SetSleepMode_t g_orig = NULL;
static HMODULE g_self = NULL;
static i32 g_forceMode = 1;
static i32 g_forceBoost = 1;
static u32 g_minIntervalUs = 0;
static i32 g_log = 1;
static FILE* g_logFile = NULL;
static CRITICAL_SECTION g_logLock;

static void Log(const char*, ...);
static i32 HookedSetSleepMode(IUnknown*, SleepParams*);
static DWORD WINAPI InitThread(LPVOID);
static void LoadConfig();

BOOL WINAPI DllMain(HINSTANCE h, DWORD reason, LPVOID _lpvoid) {
  __UNUSED(_lpvoid);

  if (reason == DLL_PROCESS_ATTACH) {
    g_self = h;
    DisableThreadLibraryCalls(h);
    InitializeCriticalSection(&g_logLock);
    Log("ReflexBoost loaded");

    HANDLE t = CreateThread(NULL, 0, InitThread, NULL, 0, NULL);
    if (t) {
      CloseHandle(t);
      t = NULL;
    }
  }
  return TRUE;
}

static void Log(const char* fmt, ...) {
  if (!g_log || !g_logFile) return;
  EnterCriticalSection(&g_logLock);
  SYSTEMTIME t;
  GetLocalTime(&t);
  fprintf(g_logFile, "[%02d:%02d:%02d] ", t.wHour, t.wMinute, t.wSecond);
  va_list a;
  va_start(a, fmt);
  vfprintf(g_logFile, fmt, a);
  va_end(a);
  fputc('\n', g_logFile);
  fflush(g_logFile);
  LeaveCriticalSection(&g_logLock);
}

static i32 HookedSetSleepMode(IUnknown* dev, SleepParams* p) {
  if (!p || (p->version & 0xFFFF) < 13) return g_orig(dev, p); // unknown/short struct: don't touch
  SleepParams mine = *p;
  if (g_forceMode) mine.bLowLatencyMode  = 1;
  if (g_forceBoost) mine.bLowLatencyBoost = 1;
  if (g_minIntervalUs != 0) mine.minimumIntervalUs = g_minIntervalUs;

  f32 fpsOrig = p->minimumIntervalUs == 0 ? 0 : (f32)(1000*1000) / p->minimumIntervalUs;
  f32 fpsMine = mine.minimumIntervalUs == 0 ? 0 : (f32)(1000*1000) / mine.minimumIntervalUs;

  static i32 lastGM = -1, lastGB = -1, lastInt = -1;
  if (p->bLowLatencyMode != lastGM || p->bLowLatencyBoost != lastGB || (i32)p->minimumIntervalUs != lastInt) {
    lastGM = p->bLowLatencyMode; lastGB = p->bLowLatencyBoost; lastInt = (i32)p->minimumIntervalUs;
    Log("Game asked: LowLatency=%d Boost=%d MinInterval=%uus (%.4fFPS)  ->  sent: LowLatency=%d Boost=%d MinInterval=%uus (%.4fFPS)",
      p->bLowLatencyMode, p->bLowLatencyBoost, p->minimumIntervalUs, fpsOrig,
      mine.bLowLatencyMode, mine.bLowLatencyBoost, mine.minimumIntervalUs, fpsMine
    );
  }
  i32 r = g_orig(dev, &mine);
  if (r != 0) Log("SetSleepMode returned error %d", r);
  return r;
}

static DWORD WINAPI InitThread(LPVOID _lpvoid) {
  __UNUSED(_lpvoid);

  LoadConfig();

  HRSRC r = FindResourceA(g_self, MAKEINTRESOURCEA(IDR_MINHOOK), (LPCSTR)RT_RCDATA);
  if (!r) { Log("Failed to locate embedded resource!"); return 0; }
  HGLOBAL h = LoadResource(g_self, r);
  void* d = LockResource(h);
  DWORD sz = SizeofResource(g_self, r);
  HMEMORYMODULE MinHookMod = MemoryLoadLibrary(d, sz);
  if (!MinHookMod) { Log("Failed to load embedded library!"); return 0; }

  MH_Initialize_fn pMH_Initialize = (MH_Initialize_fn)MemoryGetProcAddress(MinHookMod, "MH_Initialize");
  MH_CreateHook_fn pMH_CreateHook = (MH_CreateHook_fn)MemoryGetProcAddress(MinHookMod, "MH_CreateHook");
  MH_EnableHook_fn pMH_EnableHook = (MH_EnableHook_fn)MemoryGetProcAddress(MinHookMod, "MH_EnableHook");
  if (!pMH_Initialize || !pMH_CreateHook || !pMH_EnableHook) { Log("Failed to load symbols from the embedded library!"); return 0; }
  Log("Embedded library and symbols from within loaded");

  HMODULE nv = GetModuleHandleW(L"nvapi64.dll");
  if (!nv) nv = LoadLibraryW(L"nvapi64.dll");
  if (!nv) { Log("nvapi64.dll not found - not an NVIDIA system?"); return 0; }

  QueryInterface_t qi = (QueryInterface_t)GetProcAddress(nv, "nvapi_QueryInterface");
  void* target = qi ? qi(ID_NvAPI_D3D_SetSleepMode) : NULL;
  if (!target) { Log("Could not resolve NvAPI_D3D_SetSleepMode"); return 0; }

  if (pMH_Initialize() != MH_OK) { Log("MinHook init failed"); return 0; }
  if (pMH_CreateHook(target, (void*)&HookedSetSleepMode, (void**)&g_orig) != MH_OK
    || pMH_EnableHook(target) != MH_OK) {
      Log("Failed to hook SetSleepMode");
      return 0;
  }

  f32 fps = g_minIntervalUs == 0 ? 0 : (f32)(1000*1000) / g_minIntervalUs;
  Log("Hook active (ForceLowLatency=%d ForceBoost=%d MinInterval=%uus (%.4fFPS)). Waiting for the game to set Reflex...", g_forceMode, g_forceBoost, g_minIntervalUs, fps);
  return 0;
}

static void LoadConfig() {
  WCHAR path[MAX_PATH]; GetModuleFileNameW(g_self, path, MAX_PATH);
  WCHAR* dot = wcsrchr(path, L'.');
  if (!dot) return;
  size_t room = MAX_PATH - (size_t)(dot - path);
  wcscpy_s(dot, room, L".ini");
  if (GetFileAttributesW(path) == INVALID_FILE_ATTRIBUTES) {
    WritePrivateProfileStringW(L"ReflexBoost", L"ForceLowLatency", L"1", path);
    WritePrivateProfileStringW(L"ReflexBoost", L"ForceBoost", L"1", path);
    WritePrivateProfileStringW(L"ReflexBoost", L"FPSCap", L"0.0", path);
    WritePrivateProfileStringW(L"ReflexBoost", L"Log", L"1", path);
  }
  g_forceMode = GetPrivateProfileIntW(L"ReflexBoost", L"ForceLowLatency", 1, path);
  g_forceBoost = GetPrivateProfileIntW(L"ReflexBoost", L"ForceBoost", 1, path);
  g_log = GetPrivateProfileIntW(L"ReflexBoost", L"Log", 1, path);
  enum { FPS_CAP_LEN = (size_t)512 };
  WCHAR fpsCapBuf[FPS_CAP_LEN] = { 0 };
  GetPrivateProfileStringW(L"ReflexBoost", L"FPSCap", L"0.0", fpsCapBuf, (DWORD)FPS_CAP_LEN, path);
  f32 fpsCap = wcstof(fpsCapBuf, NULL);
  g_minIntervalUs = fpsCap == 0.0 ? 0 : (u32)(1.0 / fpsCap * (1000*1000));
  if (g_log) {
    wcscpy_s(dot, room, L".log");
    _wfopen_s(&g_logFile, path, L"w");
  }
}

