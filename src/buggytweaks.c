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
 * Two jumps accept the 32-bit desktop (the Glide output, through dgVoodoo2 here, does not depend on it). */
#include <windows.h>
#include <stdio.h>
#include <stdarg.h>
#include <stdlib.h>

#define VERSION "0.2.0"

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
    }
    return TRUE;
}
