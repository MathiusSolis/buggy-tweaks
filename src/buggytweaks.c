/* BuggyTweaks: fixes for Buggy (Gremlin Interactive, 1998, PC CD, bug.exe).
 *
 * Game speed. The game's frame limiter (FUN_00404760) waits in a busy loop on GetTickCount until enough 14 ms logic
 * steps have passed (2 per frame in a race, so about 35 fps), runs that many steps and drops the time left over.
 * The race then ran at about 57 steps per second, changing with the frame rate and the monitor. The mod replaces
 * the waiting part: steps of exactly 1/LogicRate s measured with QueryPerformanceCounter, keeping the time left
 * over, one frame per step.
 *
 * 3dfx renderer on a 32-bit desktop. The Glide renderer opens the game windowed (a Voodoo card drew over it), so its
 * DirectDraw setup uses the desktop's depth, and the game refused anything but a 16-bit desktop, which modern
 * systems no longer offer: it showed "Please Select a 16Bit Windows Depth" and its windowed setup failed half way.
 * Two jumps accept the 32-bit desktop (the Glide output, through dgVoodoo2 here, does not depend on it).
 *
 * Quitting. When the game quits, ExitProcess unloads every DLL; dgVoodoo2's Glide2x.dll then releases its video
 * output, which under Wine blocks while the loader lock is held, so the game hung with its window on screen. By
 * then the game has saved and shut down everything of its own, so the mod ends the process at once.
 *
 * Wide screens (3D). The game projects like the PlayStation's GTE onto a virtual 320x256 screen with a projection
 * distance H = 160, the same for x and y; the renderer scales that screen to the chosen resolution, and dgVoodoo2 to
 * the desktop. On a wider screen the picture is stretched. For Hor+ the 164 places that compute the screen x
 * (H * view x / z, all "mov eax,[0xAE58E4]; imul eax,[0xAE58BC]") read the mod's own H / k instead, k being the
 * desktop's shape over 4:3; y keeps H. The camera's culling (half width of the view for the ground tiles, radius of
 * the cone for objects) widens to match, so nothing vanishes at the new edges.
 *
 * Wide screens (2D). The game walks each drawing list with FUN_004929A0, which hands every primitive to the
 * renderer; the 3dfx renderer (r_3dfx2.dll) turns it into float screen vertices appended to one batch, drawn at the
 * end of the frame. The lists of the race overlay (HUD, pause menu) and of the front-end menus are walked by their
 * own calls (0x40B769, 0x47C300, 0x47E2E9): after each, the polygons it added are narrowed towards the screen's
 * centre by 1/k, back to their 4:3 shape. The 3D lists are not touched; full-width fades keep their width.
 *
 * Start-up hang. The game creates a worker thread (FUN_00491880, start routine 0x491210) and may suspend it
 * (FUN_00491960, SuspendThread) right after. Under Wine a new thread first runs its start-up code holding the DLL
 * loader lock; suspended there, it kept the lock, and the main thread waited for it forever when it created the
 * window (about one start in six). The thread now starts in the mod, which notes that its start-up is over, and the
 * game's SuspendThread waits for that note (at most a second) before suspending it. */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>
#include <math.h>

#define VERSION "0.6.0"

#define LIMIT_WAIT    0x0040478Bu   /* mov edi,[GetTickCount] ... the wait and the step count */
#define LIMIT_AFTER   0x004047C0u   /* cmp eax,0x14: the game clamps and runs eax logic steps from here */
#define STEPS_VAR     0x004A00B4u   /* steps of this frame */
#define TICK_NOW      0x00770160u   /* GetTickCount of this frame */
#define TICK_LAST     0x006991ECu   /* GetTickCount of the previous frame */

static char g_ini[MAX_PATH], g_logpath[MAX_PATH];
static volatile int g_rate = 60;
static LARGE_INTEGER g_freq;

static void Log(const char *fmt, ...)
{
    FILE *f = fopen(g_logpath, "a");
    va_list ap;
    if (!f) return;
    va_start(ap, fmt); vfprintf(f, fmt, ap); va_end(ap);
    fputc('\n', f);
    fclose(f);
}

static void ReadIni(void)
{
    int r = GetPrivateProfileIntA("BuggyTweaks", "LogicRate", 60, g_ini);
    if (r < 30) r = 30;
    if (r > 120) r = 120;
    g_rate = r;
}

/* Wait until at least one logic step is due; return how many are (the game runs them, then draws one frame). */
unsigned int __cdecl __attribute__((force_align_arg_pointer)) Timing(void)
{
    static LONGLONG last;
    LARGE_INTEGER now;
    LONGLONG step = g_freq.QuadPart / g_rate, due;
    unsigned int steps;
    DWORD tick;

    QueryPerformanceCounter(&now);
    if (!last)
        last = now.QuadPart - step;
    for (;;) {
        due = last + step;
        if (now.QuadPart >= due)
            break;
        if (due - now.QuadPart > g_freq.QuadPart / 500)   /* more than 2 ms to go: give the CPU away */
            Sleep(1);
        QueryPerformanceCounter(&now);
    }
    steps = (unsigned int)((now.QuadPart - last) / step);
    if (steps > 5) {                 /* a stall (loading, window moved): do not fast-forward through it */
        steps = 1;
        last = now.QuadPart;
    } else
        last += (LONGLONG)steps * step;   /* keep the time left over */
    tick = GetTickCount();
    *(volatile DWORD *)TICK_NOW = tick;
    *(volatile DWORD *)TICK_LAST = tick;
    *(volatile unsigned int *)STEPS_VAR = steps;
    return steps;
}

#define IAT_MESSAGEBOX  0x00AE64ECu   /* bug.exe's import slot for USER32!MessageBoxA */
#define IAT_EXITPROCESS 0x00AE6374u   /* bug.exe's import slot for KERNEL32!ExitProcess */

static void WINAPI QuickExit(UINT code)
{
    Log("Quit (code %u): process ended without unloading the DLLs", code);
    TerminateProcess(GetCurrentProcess(), code);
}

/* TEMP diagnostics: write every message box the game shows to the log (one appears when quitting). */
static int (WINAPI *g_msgbox)(HWND, LPCSTR, LPCSTR, UINT);

static int WINAPI LoggedMessageBox(HWND w, LPCSTR text, LPCSTR caption, UINT type)
{
    Log("Message box: [%s] %s (type %#x)", caption ? caption : "", text ? text : "", type);
    return g_msgbox(w, text, caption, type);
}

static int PatchMessageBox(void)
{
    void **slot = (void **)IAT_MESSAGEBOX;
    DWORD old;
    if (*slot != (void *)GetProcAddress(GetModuleHandleA("user32.dll"), "MessageBoxA") ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    g_msgbox = (int (WINAPI *)(HWND, LPCSTR, LPCSTR, UINT))*slot;
    *slot = (void *)LoggedMessageBox;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

static int PatchExit(void)
{
    void **slot = (void **)IAT_EXITPROCESS;
    DWORD old;
    if (*slot != (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "ExitProcess") ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    *slot = (void *)QuickExit;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

#define PROJ_H        0x00AE58E4u   /* projection distance H (loaded from the camera, 160) */
#define PROJ_SITES    164
static int g_hx = 160;              /* H for the screen x: H / k */
static float g_k = 1.0f;

static float ScreenShape(void)      /* desktop width/height over 4:3 */
{
    int w = GetSystemMetrics(SM_CXSCREEN), h = GetSystemMetrics(SM_CYSCREEN);
    return w > 0 && h > 0 ? ((float)w / (float)h) / (4.0f / 3.0f) : 1.0f;
}

static int PatchImm32(unsigned int at, unsigned int expect, unsigned int value)
{
    DWORD old;
    if (*(volatile unsigned int *)at != expect || !VirtualProtect((void *)at, 4, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    *(volatile unsigned int *)at = value;
    VirtualProtect((void *)at, 4, old, &old);
    return 1;
}

static int PatchWide(void)
{
    static const unsigned char pat[12] = {0xA1, 0xE4, 0x58, 0xAE, 0x00, 0x0F, 0xAF, 0x05, 0xBC, 0x58, 0xAE, 0x00};
    unsigned char *a = (unsigned char *)0x401000, *end = (unsigned char *)0x4A0000;
    unsigned int sites[PROJ_SITES], n = 0, i, half, radius;
    DWORD old;
    g_k = ScreenShape();
    if (g_k <= 1.01f)
        return -1;
    for (; a + sizeof pat <= end; a++)
        if (*a == 0xA1 && !memcmp(a, pat, sizeof pat)) {
            if (n == PROJ_SITES) return 0;
            sites[n++] = (unsigned int)(UINT_PTR)a;
        }
    if (n != PROJ_SITES)
        return 0;
    g_hx = (int)(160.0f / g_k + 0.5f);
    half = (unsigned int)(160.0f * g_k + 0.5f);
    radius = (unsigned int)(sqrtf((160.0f * g_k) * (160.0f * g_k) + 120.0f * 120.0f) + 0.5f);
    if (!PatchImm32(0x40C862, 160, half) || !PatchImm32(0x40C91A, 160, half) ||
        !PatchImm32(0x40C870, 200, radius) || !PatchImm32(0x40C928, 200, radius))
        return 0;
    for (i = 0; i < n; i++) {
        unsigned int *disp = (unsigned int *)(sites[i] + 1);
        VirtualProtect(disp, 4, PAGE_EXECUTE_READWRITE, &old);
        *disp = (unsigned int)(UINT_PTR)&g_hx;
        VirtualProtect(disp, 4, old, &old);
    }
    FlushInstructionCache(GetCurrentProcess(), (void *)0x401000, 0x9F000);
    Log("Wide screen: shape %.3f, x projection H %d (y 160), culling half width %u, radius %u", g_k, g_hx, half, radius);
    return 1;
}

#define DRAW_OTAG     0x004929A0u
/* r_3dfx2.dll (relocated: offsets from its base) */
#define R3_BATCH_N    0xF7C0u       /* number of polygons in the batch */
#define R3_BATCH      0xF7C4u       /* polygon i: int16 vertex count at +0, float x of vertex j at +4 + j*0x3C */
#define R3_STRIDE     0x3C4u
#define R3_VSTRIDE    0x3Cu
#define R3_SCALE_X    0x59F918u     /* double: Glide width / 320 */
#define R3_BIAS       786432.0f     /* snap bias the renderer adds to x and y */

static void Narrow2D(unsigned char *b, unsigned int from, unsigned int to)
{
    double sx = *(double *)(b + R3_SCALE_X);
    float c = R3_BIAS + (float)(160.0 * sx), left = R3_BIAS + 1.0f, right = R3_BIAS + (float)(320.0 * sx) - 1.0f;
    unsigned int i;
    int j, n;
    if (to > 4096) to = 4096;
    for (i = from; i < to; i++) {
        unsigned char *poly = b + R3_BATCH + i * R3_STRIDE;
        float lo = 1e30f, hi = -1e30f;
        n = *(short *)poly;
        if (n <= 0 || n > 16) continue;
        for (j = 0; j < n; j++) {
            float x = *(float *)(poly + 4 + j * R3_VSTRIDE);
            if (x < lo) lo = x;
            if (x > hi) hi = x;
        }
        if (lo <= left && hi >= right)
            continue;                                   /* a full-width fade or backdrop */
        for (j = 0; j < n; j++) {
            float *x = (float *)(poly + 4 + j * R3_VSTRIDE);
            *x = c + (*x - c) / g_k;
        }
    }
}

void __cdecl __attribute__((force_align_arg_pointer)) DrawOTag2D(void *ot)
{
    unsigned char *b = (unsigned char *)GetModuleHandleA("r_3dfx2.dll");
    unsigned int n0 = b ? *(unsigned int *)(b + R3_BATCH_N) : 0;
    ((void (__cdecl *)(void *))DRAW_OTAG)(ot);
    if (b && g_k > 1.01f)
        Narrow2D(b, n0, *(unsigned int *)(b + R3_BATCH_N));
}

static int HookCall(unsigned int site, unsigned int target, const void *to)
{
    unsigned char code[5] = {0xE8};
    int rel = (int)((UINT_PTR)to - (site + 5));
    DWORD old;
    if (*(unsigned char *)site != 0xE8 || site + 5 + *(int *)(site + 1) != target ||
        !VirtualProtect((void *)site, 5, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(code + 1, &rel, 4);
    memcpy((void *)site, code, 5);
    VirtualProtect((void *)site, 5, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)site, 5);
    return 1;
}

#define IAT_SUSPEND   0x00AE6430u   /* bug.exe's import slot for KERNEL32!SuspendThread */
#define WORKER_PUSH   0x0049189Du   /* imm32 of "push 0x491210" (the worker's start routine) */
#define WORKER_START  0x00491210u
static volatile LONG g_worker_running;

unsigned __stdcall __attribute__((force_align_arg_pointer)) WorkerStart(void *arg)
{
    InterlockedExchange(&g_worker_running, 1);   /* past Wine's thread start-up: the loader lock is free */
    return ((unsigned (__stdcall *)(void *))WORKER_START)(arg);
}

static DWORD WINAPI SafeSuspend(HANDLE thread)
{
    int i;
    for (i = 0; i < 1000 && !g_worker_running; i++)
        Sleep(1);
    return SuspendThread(thread);
}

static int PatchWorker(void)
{
    void **slot = (void **)IAT_SUSPEND;
    DWORD old;
    if (*slot != (void *)GetProcAddress(GetModuleHandleA("kernel32.dll"), "SuspendThread") ||
        !PatchImm32(WORKER_PUSH, WORKER_START, (unsigned int)(UINT_PTR)WorkerStart) ||
        !VirtualProtect(slot, 4, PAGE_READWRITE, &old))
        return 0;
    *slot = (void *)SafeSuspend;
    VirtualProtect(slot, 4, old, &old);
    return 1;
}

static int PatchByte(unsigned int at, unsigned char expect, unsigned char value)
{
    DWORD old;
    if (*(volatile unsigned char *)at != expect || !VirtualProtect((void *)at, 1, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    *(volatile unsigned char *)at = value;
    VirtualProtect((void *)at, 1, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)at, 1);
    return 1;
}

static int PatchLimiter(void)
{
    static const unsigned char orig[6] = {0x8B, 0x3D, 0x08, 0x64, 0xAE, 0x00};
    unsigned char code[10] = {0xE8, 0, 0, 0, 0, 0xE9, 0, 0, 0, 0};
    int rel1 = (int)((UINT_PTR)Timing - (LIMIT_WAIT + 5)), rel2 = (int)(LIMIT_AFTER - (LIMIT_WAIT + 10));
    DWORD old;
    if (memcmp((void *)LIMIT_WAIT, orig, sizeof orig) || !VirtualProtect((void *)LIMIT_WAIT, 10, PAGE_EXECUTE_READWRITE, &old))
        return 0;
    memcpy(code + 1, &rel1, 4);
    memcpy(code + 6, &rel2, 4);
    memcpy((void *)LIMIT_WAIT, code, sizeof code);
    VirtualProtect((void *)LIMIT_WAIT, 10, old, &old);
    FlushInstructionCache(GetCurrentProcess(), (void *)LIMIT_WAIT, 10);
    return 1;
}

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID reserved)
{
    (void)reserved;
    if (reason == DLL_PROCESS_ATTACH) {
        char *s;
        DisableThreadLibraryCalls(inst);
        GetModuleFileNameA(inst, g_ini, sizeof g_ini);
        s = strrchr(g_ini, '.'); if (s) strcpy(s, ".ini");
        strcpy(g_logpath, g_ini); s = strrchr(g_logpath, '.'); if (s) strcpy(s, ".log");
        DeleteFileA(g_logpath);
        Log("BuggyTweaks %s", VERSION);
        QueryPerformanceFrequency(&g_freq);
        timeBeginPeriod(1);
        ReadIni();
        if (PatchLimiter())
            Log("Game speed: %d logic steps per second, one frame per step", g_rate);
        else
            Log("Frame limiter not as expected (another version of bug.exe?): game speed left as it is");
        if (PatchByte(0x487CF6, 0x74, 0xEB) + PatchByte(0x40195F, 0x74, 0xEB) == 2)   /* je -> jmp, twice */
            Log("3dfx renderer: 32-bit desktop accepted");
        else
            Log("3dfx desktop check not as expected: left as it is");
        switch (PatchWide()) {
        case 1:
            if (HookCall(0x40B769, DRAW_OTAG, (const void *)DrawOTag2D) + HookCall(0x47C300, DRAW_OTAG, (const void *)DrawOTag2D) +
                HookCall(0x47E2E9, DRAW_OTAG, (const void *)DrawOTag2D) == 3)
                Log("Wide screen: HUD and menus keep their 4:3 shape (3dfx renderer)");
            else
                Log("Wide screen: 2D list calls not as expected, HUD and menus stay stretched");
            break;
        case -1: Log("Wide screen: 4:3 or narrower desktop, 3D left as it is"); break;
        default: Log("Wide screen: projection code not as expected, 3D left as it is");
        }
        if (PatchWorker())
            Log("Start-up: worker thread suspended only after its start-up (no hang)");
        else
            Log("Worker thread code not as expected: left as it is");
        if (!PatchMessageBox())
            Log("MessageBoxA import not as expected: message boxes not logged");
        if (PatchExit())
            Log("Quit: ends the process at once (no hang on exit)");
        else
            Log("ExitProcess import not as expected: quitting left as it is");
    }
    return TRUE;
}
