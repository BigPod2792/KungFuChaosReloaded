/* Sampling profiler. RECOMP_PROFILE=<file> samples every thread from
 * RECOMP_PROFILE_START seconds (default 150) for RECOMP_PROFILE_SECS (default
 * 20) and writes, per thread, the functions its samples landed in. */
#include <windows.h>
#include <mmsystem.h>
#include <tlhelp32.h>
#include <dbghelp.h>
#include <stdio.h>
#include <stdlib.h>

#define MAX_THREADS 64
#define MAX_SAMPLES 20000
typedef struct { DWORD id; HANDLE h; DWORD64 *rip, *from; int n; FILETIME k0, u0; } Thr;
static Thr s_thr[MAX_THREADS];
typedef struct { char name[96]; int n; } Hit;

static int by_count(const void *a, const void *b) { return ((const Hit *)b)->n - ((const Hit *)a)->n; }
static double ft_ms(FILETIME f) { return (((ULONGLONG)f.dwHighDateTime << 32) | f.dwLowDateTime) / 10000.0; }

/* The nearest return address into the game's own image, for a sample outside
 * it: the first stack word that points into the executable's code. */
static DWORD64 s_lo, s_hi;
static DWORD64 caller_of(const CONTEXT *c)
{
    const DWORD64 *sp = (const DWORD64 *)c->Rsp;
    int i;
    if (c->Rip >= s_lo && c->Rip < s_hi) return 0;
    MEMORY_BASIC_INFORMATION m;
    int n;
    if (!VirtualQuery(sp, &m, sizeof m)) return 0;      /* stay inside the stack */
    n = (int)(((BYTE *)m.BaseAddress + m.RegionSize - (BYTE *)sp) / 8);
    for (i = 0; i < n && i < 1024; i++)
        if (sp[i] >= s_lo && sp[i] < s_hi) return sp[i];
    return 0;
}

static DWORD WINAPI profile_thread(LPVOID arg)
{
    const char *path = arg, *e;
    int start = (e = getenv("RECOMP_PROFILE_START")) ? atoi(e) : 150;
    int secs = (e = getenv("RECOMP_PROFILE_SECS")) ? atoi(e) : 20;
    int nt = 0, i, j;
    DWORD t0, me = GetCurrentThreadId(), wall;
    THREADENTRY32 te = { sizeof te };
    HANDLE snap;
    FILE *f;
    static Hit hits[MAX_SAMPLES];

    Sleep(start * 1000);
    {
        BYTE *b = (BYTE *)GetModuleHandle(NULL);
        IMAGE_NT_HEADERS *nh = (IMAGE_NT_HEADERS *)(b + ((IMAGE_DOS_HEADER *)b)->e_lfanew);
        s_lo = (DWORD64)b + nh->OptionalHeader.BaseOfCode;
        s_hi = s_lo + nh->OptionalHeader.SizeOfCode;
    }
    snap = CreateToolhelp32Snapshot(TH32CS_SNAPTHREAD, 0);
    if (Thread32First(snap, &te)) do {
        if (te.th32OwnerProcessID != GetCurrentProcessId() || te.th32ThreadID == me || nt == MAX_THREADS) continue;
        s_thr[nt].h = OpenThread(THREAD_SUSPEND_RESUME | THREAD_GET_CONTEXT | THREAD_QUERY_INFORMATION, FALSE, te.th32ThreadID);
        if (!s_thr[nt].h) continue;
        s_thr[nt].id = te.th32ThreadID;
        s_thr[nt].rip = malloc(MAX_SAMPLES * sizeof(DWORD64));
        s_thr[nt].from = malloc(MAX_SAMPLES * sizeof(DWORD64));
        { FILETIME c, x; GetThreadTimes(s_thr[nt].h, &c, &x, &s_thr[nt].k0, &s_thr[nt].u0); }
        nt++;
    } while (Thread32Next(snap, &te));
    CloseHandle(snap);
    timeBeginPeriod(1);
    t0 = GetTickCount();
    while (GetTickCount() - t0 < (DWORD)secs * 1000) {
        for (i = 0; i < nt; i++) {
            CONTEXT c;
            c.ContextFlags = CONTEXT_CONTROL;
            if (s_thr[i].n >= MAX_SAMPLES || SuspendThread(s_thr[i].h) == (DWORD)-1) continue;
            if (GetThreadContext(s_thr[i].h, &c)) { s_thr[i].from[s_thr[i].n] = caller_of(&c); s_thr[i].rip[s_thr[i].n++] = c.Rip; }
            ResumeThread(s_thr[i].h);
        }
        Sleep(2);
    }
    wall = GetTickCount() - t0;
    f = fopen(path, "w");
    if (!f) return 0;
    SymSetOptions(SYMOPT_UNDNAME | SYMOPT_DEFERRED_LOADS);
    SymInitialize(GetCurrentProcess(), NULL, TRUE);
    for (i = 0; i < nt; i++) {
        FILETIME c, x, k1, u1;
        double cpu;
        int nh = 0;
        GetThreadTimes(s_thr[i].h, &c, &x, &k1, &u1);
        cpu = (ft_ms(k1) - ft_ms(s_thr[i].k0) + ft_ms(u1) - ft_ms(s_thr[i].u0)) * 100.0 / wall;
        if (cpu < 1.0) continue;
        for (j = 0; j < s_thr[i].n; j++) {
            char buf[sizeof(SYMBOL_INFO) + 256], name[96];
            SYMBOL_INFO *s = (SYMBOL_INFO *)buf;
            DWORD64 d = 0;
            int k;
            s->SizeOfStruct = sizeof *s; s->MaxNameLen = 255;
            if (SymFromAddr(GetCurrentProcess(), s_thr[i].rip[j], &d, s)) _snprintf(name, 95, "%s", s->Name);
            else _snprintf(name, 95, "?%llX", s_thr[i].rip[j] >> 12);
            name[95] = 0;
            if (s_thr[i].from[j] && SymFromAddr(GetCurrentProcess(), s_thr[i].from[j], &d, s)) {
                size_t l = strlen(name);
                _snprintf(name + l, 95 - l, " <- %s", s->Name);
                name[95] = 0;
            }
            for (k = 0; k < nh && strcmp(hits[k].name, name); k++) ;
            if (k == nh) { strcpy(hits[nh].name, name); hits[nh++].n = 0; }
            hits[k].n++;
        }
        qsort(hits, nh, sizeof *hits, by_count);
        fprintf(f, "thread %lu cpu %.0f%% samples %d\n", s_thr[i].id, cpu, s_thr[i].n);
        for (j = 0; j < nh && j < 40; j++)
            fprintf(f, "  %5.1f%% %s\n", hits[j].n * 100.0 / s_thr[i].n, hits[j].name);
    }
    fclose(f);
    fprintf(stderr, "[PROFILE] wrote %s\n", path);
    return 0;
}

void profiler_init(void)
{
    char *p = getenv("RECOMP_PROFILE");
    if (p) CreateThread(NULL, 0, profile_thread, p, 0, NULL);
}
