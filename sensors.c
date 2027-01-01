#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <stdint.h>
#include <string.h>

// Only the two read-only fan requests are exposed to the app.
static int fan(DWORD id) {
    HANDLE h = CreateFileW(L"\\\\.\\ATKACPI", GENERIC_READ | GENERIC_WRITE,
        FILE_SHARE_READ | FILE_SHARE_WRITE, NULL, OPEN_EXISTING, FILE_ATTRIBUTE_NORMAL, NULL);
    if (h == INVALID_HANDLE_VALUE) return -1;
    DWORD in[4] = {0x53545344, 8, id, 0}, out[4] = {0}, n = 0;
    BOOL ok = DeviceIoControl(h, 0x22240c, in, sizeof in, out, sizeof out, &n, NULL);
    CloseHandle(h);
    if (!ok || n < 4 || out[0] < 65536 || out[0] > 65656) return -1;
    return (int)(out[0] - 65536);
}

static uint64_t last_total, last_idle;
static int cpu_sample(uint64_t *prev_total,uint64_t *prev_idle) {
    FILETIME a,b,c;
    if (!GetSystemTimes(&a,&b,&c)) return -1;
    uint64_t idle, kernel, user;
    memcpy(&idle,&a,8); memcpy(&kernel,&b,8); memcpy(&user,&c,8);
    uint64_t total = kernel + user, dt = total-*prev_total, di = idle-*prev_idle;
    int load = *prev_total && dt && di <= dt ? (int)((100*(dt-di)+dt/2)/dt) : -1;
    *prev_total = total; *prev_idle = idle;
    return load;
}

// NVIDIA Management Library is optional. Do not search the working directory for DLLs.
static HMODULE nv;
static void *device;
static int (*shutdown_nv)(void);
static int (*usage_nv)(void *, unsigned *);
static int (*temp_nv)(void *, unsigned, unsigned *);
static void release_gpu(void) {
    if (device) shutdown_nv();
    device = NULL;
}
static int connect_gpu(void) {
    if (device) return 1;
    if (!nv) nv = LoadLibraryExW(L"nvml.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!nv) return 0;
    int (*init)(void) = (void*)GetProcAddress(nv,"nvmlInit_v2");
    int (*get)(unsigned,void**) = (void*)GetProcAddress(nv,"nvmlDeviceGetHandleByIndex_v2");
    shutdown_nv = (void*)GetProcAddress(nv,"nvmlShutdown");
    usage_nv = (void*)GetProcAddress(nv,"nvmlDeviceGetUtilizationRates");
    temp_nv = (void*)GetProcAddress(nv,"nvmlDeviceGetTemperature");
    if (!init || !get || !shutdown_nv || !usage_nv || !temp_nv || init()) return 0;
    if (get(0,&device) || !device) {
        shutdown_nv(); device = NULL; return 0;
    }
    return 1;
}

static const GUID modes[] = {
    {0x961cc777,0x2547,0x4f9d,{0x81,0x74,0x7d,0x86,0x18,0x1b,0x8a,0x7a}},
    {0},
    {0xded574b5,0x45a0,0x4f42,{0x87,0x37,0x46,0x34,0x5c,0x09,0xc2,0x38}}
};
static int overlay(int set) {
    static HMODULE lib;
    if (!lib) lib = LoadLibraryExW(L"powrprof.dll",NULL,LOAD_LIBRARY_SEARCH_SYSTEM32);
    if (!lib) return -1;
    DWORD (WINAPI *read_mode)(GUID*) = (void*)GetProcAddress(lib,"PowerGetActualOverlayScheme");
    DWORD (WINAPI *write_mode)(const GUID*) = (void*)GetProcAddress(lib,"PowerSetActiveOverlayScheme");
    GUID policy;
    if (!read_mode || !write_mode || read_mode(&policy)) return -1;
    if (set >= 0 && (set > 2 || write_mode(&modes[set]) || read_mode(&policy))) return -1;
    for (int i=0;i<3;i++) if (IsEqualGUID(&policy,&modes[i])) return i;
    return -1;
}

static DEVMODEW previous;
static WCHAR primary[32];
static ULONGLONG deadline;
static int display(DEVMODEW *m) {
    *m = (DEVMODEW){.dmSize=sizeof(*m)};
    return EnumDisplaySettingsW(NULL,ENUM_CURRENT_SETTINGS,m);
}
static int supported(int hz, DEVMODEW *cur) {
    DEVMODEW m = {.dmSize=sizeof m};
    for (DWORD i=0; EnumDisplaySettingsW(NULL,i,&m);i++) {
        if (m.dmDisplayFrequency == (DWORD)hz && m.dmPelsWidth == cur->dmPelsWidth &&
            m.dmPelsHeight == cur->dmPelsHeight && m.dmBitsPerPel == cur->dmBitsPerPel &&
            m.dmDisplayFlags == cur->dmDisplayFlags && m.dmDisplayOrientation == cur->dmDisplayOrientation)
            return 1;
    }
    return 0;
}
static int revert(void) {
    if (!deadline) return 1;
    deadline = 0;
    return ChangeDisplaySettingsExW(primary,&previous,NULL,0,NULL)==DISP_CHANGE_SUCCESSFUL;
}
static int preview(int hz) {
    DEVMODEW cur;
    if (deadline || !display(&cur) || !supported(hz,&cur)) return 0;
    MONITORINFOEXW monitor = {.cbSize=sizeof monitor};
    if (!GetMonitorInfoW(MonitorFromPoint((POINT){0,0},MONITOR_DEFAULTTOPRIMARY),(MONITORINFO*)&monitor)) return 0;
    lstrcpynW(primary,monitor.szDevice,32);
    previous = cur;
    cur.dmDisplayFrequency = hz;
    cur.dmFields = DM_DISPLAYFREQUENCY | DM_PELSWIDTH | DM_PELSHEIGHT | DM_BITSPERPEL;
    if (ChangeDisplaySettingsExW(primary,&cur,NULL,CDS_TEST,NULL)!=DISP_CHANGE_SUCCESSFUL ||
        ChangeDisplaySettingsExW(primary,&cur,NULL,0,NULL)!=DISP_CHANGE_SUCCESSFUL) return 0;
    deadline = GetTickCount64()+15000;
    if (!display(&cur) || cur.dmDisplayFrequency != (DWORD)hz) { revert(); return 0; }
    return 1;
}

static int check_only;
int pc_read(int id) {
    SYSTEM_POWER_STATUS power;
    MEMORYSTATUSEX memory = {.dwLength=sizeof memory};
    DEVMODEW cur;
    unsigned u[2], t;
    switch (id) {
        case 0: return cpu_sample(&last_total,&last_idle);
        case 1: return GlobalMemoryStatusEx(&memory) ? (int)memory.dwMemoryLoad : -1;
        case 2: return GlobalMemoryStatusEx(&memory) ? (int)((memory.ullTotalPhys+536870912)>>30) : -1;
        case 3: return GetSystemPowerStatus(&power) && power.BatteryLifePercent<=100 ? power.BatteryLifePercent : -1;
        case 4: return GetSystemPowerStatus(&power) && power.ACLineStatus<2 ? power.ACLineStatus : -1;
        case 5: return fan(0x110013);
        case 6: return fan(0x110014);
        case 7: return overlay(-1);
        case 8: return display(&cur) ? (int)cur.dmDisplayFrequency : -1;
        case 9:
            // This laptop can invalidate the NVML handle when the GPU idles.
            // Reopen it once on failure. Never substitute a made-up zero.
            for (int attempt=0;attempt<2;attempt++) {
                if (!connect_gpu()) return -1;
                if (!usage_nv(device,u) && u[0]<=100) return (int)u[0];
                release_gpu();
            }
            return -1;
        case 10: return device && !temp_nv(device,0,&t) && t<130 ? (int)t : -1;
        case 11: release_gpu(); return 0;
        case 12: {
            ULONGLONG now=GetTickCount64();
            return deadline>now ? (int)((deadline-now+999)/1000) : 0;
        }
        case 13: return check_only;
        case 60: case 120: case 144: return display(&cur) && supported(id,&cur);
        default: return -1;
    }
}
int pc_change(int id) {
    if (check_only) return 0;
    switch(id) {
        case 0: case 1: case 2: return overlay(id)==id;
        case 60: case 120: case 144: return preview(id);
        case 3: if (!pc_read(12)) return 0;
                deadline=0; return 1;
        case 4: return revert();
        default: return 0;
    }
}
