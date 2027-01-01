/**
 * Manual function overrides and ICALL diagnostics
 *
 * This file provides:
 *   - recomp_lookup_manual()  : intercept specific Xbox VAs with hand-written code
 *   - recomp_icall_fail_log() : log when an indirect call target can't be resolved
 *   - ICALL trace ring buffer  : globals used by the RECOMP_ICALL macro
 *
 * The recomp pipeline generates an auto-dispatch table (recomp_lookup) that
 * resolves most function addresses. recomp_lookup_manual() is called FIRST,
 * giving you a chance to override any function with a custom implementation.
 *
 * Common reasons to add manual overrides:
 *   - Trace a function to understand call flow (wrap the generated version)
 *   - Fix a function the lifter translated incorrectly
 *   - Stub out a function that crashes (return early, set eax to a safe value)
 *   - Redirect a function to a native implementation (e.g., skip CRT init)
 *   - Intercept D3D/audio calls for custom rendering or sound
 */

#include <stdio.h>
#include <stdint.h>
#include <stdlib.h>
#include <stddef.h>   /* ptrdiff_t */

/* ── ICALL trace ring buffer ───────────────────────────────── */

/*
 * These globals are written by the RECOMP_ICALL macro (defined in
 * recomp_types.h) every time an indirect call is dispatched. When a
 * crash occurs, the VEH handler or recomp_icall_fail_log() can dump
 * the last 16 call targets to help you trace what happened.
 *
 * The runtime owns them: xbox_kernel defines all three in
 * src/kernel/xbox_memory_layout.c, and recomp_types.h declares them extern.
 * Declare, do not define -- a definition here as well is a duplicate symbol,
 * and a project copied from this template failed to link on all three:
 *
 *   xbox_memory_layout.obj : error LNK2005: g_icall_count already defined
 *                            in recomp_manual.obj
 */
extern volatile uint32_t g_icall_trace[16];
extern volatile uint32_t g_icall_trace_idx;
extern volatile uint64_t g_icall_count;

typedef void (*recomp_func_t)(void);

/* ── Register state (defined in xbox_memory_layout.c) ──────── */

/* One set of registers per guest thread, declared as recomp_types.h does: clang and gcc
 * ignore __declspec(thread) for a MinGW target, and the names then mean other memory. */
#if defined(_MSC_VER)
#define GUEST_TLS __declspec(thread)
#else
#define GUEST_TLS __thread
#endif
extern GUEST_TLS uint32_t g_eax;
extern ptrdiff_t g_xbox_mem_offset;

/* ── Manual function overrides ─────────────────────────────── */

/*
 * Return a function pointer to override the given Xbox VA, or NULL
 * to fall through to the auto-generated dispatch table.
 *
 * This is called on every indirect call (RECOMP_ICALL) and every
 * direct call through the dispatch table, so keep it fast. A chain
 * of if-statements on uint32_t compiles to a simple comparison
 * sequence; for large override tables, consider a sorted array
 * with binary search.
 *
 * Examples of common override patterns:
 *
 *   // Trace wrapper: log entry/exit around the generated function
 *   extern void sub_00012345(void);
 *   static void traced_sub_00012345(void) {
 *       fprintf(stderr, "[TRACE] sub_00012345 entered, eax=0x%08X\n", g_eax);
 *       sub_00012345();
 *       fprintf(stderr, "[TRACE] sub_00012345 returned, eax=0x%08X\n", g_eax);
 *   }
 *
 *   // Stub: skip a function entirely (return 0 in eax)
 *   static void stub_00067890(void) {
 *       g_eax = 0;
 *   }
 *
 *   // Fix: replace a broken lifted function with correct C
 *   static void fixed_sub_000ABCDE(void) {
 *       // Read arguments from stack/registers per calling convention
 *       uint32_t arg1 = g_ecx;
 *       uint32_t arg2 = MEM32(g_esp + 4);
 *       // ... correct implementation ...
 *       g_eax = result;
 *   }
 */
recomp_func_t recomp_lookup_manual(uint32_t xbox_va)
{
    /*
     * TODO: Add your overrides here. Examples:
     *
     * if (xbox_va == 0x00012345) return traced_sub_00012345;
     * if (xbox_va == 0x00067890) return stub_00067890;
     * if (xbox_va == 0x000ABCDE) return fixed_sub_000ABCDE;
     */

    (void)xbox_va;
    return (recomp_func_t)0;
}

/* ── ICALL failure logging ─────────────────────────────────── */

/*
 * Called when RECOMP_ICALL cannot resolve a target address.
 * This usually means one of:
 *   - A vtable dispatch to an address not in the dispatch table
 *   - A function pointer loaded from uninitialized or corrupt memory
 *   - A kernel thunk address that the bridge doesn't handle
 *
 * During early bring-up you will see many of these. Most are harmless
 * (the ICALL macro pops the dummy return address and continues).
 * Focus on the ones that cause crashes or incorrect behavior.
 */
void recomp_icall_fail_log(uint32_t va)
{
    fprintf(stderr, "[ICALL] Failed to resolve VA 0x%08X (total calls: %llu)\n",
            va, (unsigned long long)g_icall_count);

    /* Dump last 16 call targets from the ring buffer */
    fprintf(stderr, "  Recent ICALL targets:\n");
    for (int i = 0; i < 16; i++) {
        int idx = (g_icall_trace_idx - 16 + i) & 15;
        if (g_icall_trace[idx])
            fprintf(stderr, "    [%2d] 0x%08X\n", i, g_icall_trace[idx]);
    }
    fflush(stderr);
}

/* An indirect call whose target is not code: a null or wild function pointer.
 *
 * Skipping these is right -- calling a data address is worse -- but skipping
 * them *silently* is not. They almost always arrive inside a loop, so the
 * symptom is a hang with no output rather than a diagnosable null vtable call.
 *
 * Rate-limited per address: a spin can produce millions of these, and the
 * useful information is which addresses occur, not how often.
 */
void recomp_icall_not_code_log(uint32_t va)
{
    enum { SLOTS = 16 };
    static uint32_t seen[SLOTS];
    static uint64_t hits[SLOTS];
    static int count;
    int i;

    for (i = 0; i < count; i++)
        if (seen[i] == va)
            break;
    if (i == count) {
        if (count == SLOTS)
            return;
        seen[count] = va;
        hits[count] = 0;
        count++;
    }
    hits[i]++;
    /* Report at 1, 10, 100, 1000 ... rather than once. A single line says a
     * wild pointer was skipped; the progression says it is being skipped in a
     * loop, which is the difference between a curiosity and the reason the
     * title is hung. */
    {
        uint64_t n = hits[i];
        while (n >= 10 && n % 10 == 0)
            n /= 10;
        if (n != 1)
            return;
    }
    fprintf(stderr, "[ICALL] target 0x%08X is not code -- skipped %llu time(s) "
                    "(null or wild function pointer, at call #%llu)\n",
            va, (unsigned long long)hits[i],
            (unsigned long long)g_icall_count);
    fflush(stderr);
}

/* ── Untranslated instructions ───────────────────────────────────────────
 *
 * The lifter emits RECOMP_UNIMPL(text, va) at every instruction it has no
 * translation for, in place of the bare comment it used to leave. The
 * instruction is still a no-op; this only stops the omission being silent.
 * RECOMP_UNIMPL_TRAP=1 aborts at the first hit, at the guest address of the
 * cause rather than wherever the damage surfaces. */
#include <stdlib.h>

void recomp_unimpl(const char *text, uint32_t va)
{
    static int printed;
    const char *trap = getenv("RECOMP_UNIMPL_TRAP");
    int stop = trap && *trap && *trap != '0';

    if (printed < 50 || stop) {
        printed++;
        fprintf(stderr,
                "[UNIMPL] untranslated instruction REACHED: `%s` at 0x%08X"
                " (a no-op; set RECOMP_UNIMPL_TRAP=1 to stop here)\n",
                text, va);
        fflush(stderr);
    }
    if (stop) abort();
}

/* -- Direct3D progress fence ------------------------------------------------
 *
 * The title's statically linked D3D (XDK 5120) asks the GPU to write a fence
 * number to memory, then spins in sub_002BD430 until it appears. The toolkit's
 * pushbuffer executor performs that write only once it knows the address. D3D
 * keeps it at device+0x30, and the device pointer lives at 0x002CA6A8.
 *
 * sub_002BD200 is the function that emits the fence command, so the address is
 * always registered before the first fence is executed. */
#define KFC_D3D_DEVICE_PTR 0x002CA6A8u
extern void nv2a_pb_set_semaphore_target(uint32_t guest_va);

static uint32_t guest_read32(uint32_t va)
{
    return *(volatile uint32_t *)((uintptr_t)va + g_xbox_mem_offset);
}

void sub_002BD200_enter(void)
{
    static uint32_t current;
    extern void options_menu_frame(void);
    uint32_t dev = guest_read32(KFC_D3D_DEVICE_PTR);

    options_menu_frame();
    uint32_t sem = dev ? guest_read32(dev + 0x30) : 0;

    if (sem && sem != current) {
        current = sem;
        nv2a_pb_set_semaphore_target(sem);
        fprintf(stderr, "[D3D] GPU fence at 0x%08X\n", sem);
    }
}

/* Swap. The game reads the pads right after it, so this is where to wait for the picture
 * to be up: a button then shows one picture sooner (xbox_Nv2aWaitShown). Off with
 * low_latency=0 in settings.ini. */
extern void sub_002BE7A0_gen(void);
void sub_002BE7A0(void)
{
    extern void xbox_Nv2aWaitShown(void);
    static int on = -1;
    if (on < 0) {
        const char *e = getenv("KFC_LOW_LATENCY");
        on = !e || *e != '0';
    }
    sub_002BE7A0_gen();
    if (on) {
        uint32_t a = g_eax;
        xbox_Nv2aWaitShown();
        g_eax = a;
    }
}

/* -- The Video screen in the Options menu (options_menu.c) ------------------- */
#include "options_menu.h"

extern GUEST_TLS uint32_t g_ecx, g_edx, g_ebx, g_esp, g_esi, g_edi;

static void guest_write32(uint32_t va, uint32_t v)
{
    *(volatile uint32_t *)((uintptr_t)va + g_xbox_mem_offset) = v;
}

/* Open a text file as tokens: edi = tokenizer, [esp+4] = name. ret 4 */
extern void sub_001742C0_gen(void);
void sub_001742C0(void)
{
    int which;
    uint32_t tok = g_edi, arg = g_esp + 4;
    guest_write32(arg, options_menu_file(guest_read32(arg), &which));
    sub_001742C0_gen();
    if (which) {
        uint32_t a = g_eax;
        options_menu_open(tok, which);
        g_eax = a;
    }
}

/* Find a property: eax = list, [esp+4] = name, [esp+8] = flag. ret 8 */
extern void sub_00113BA0_gen(void);
void sub_00113BA0(void)
{
    static uint32_t cool_camera;
    if (options_menu_is_property(guest_read32(g_esp + 4))) {
        uint32_t esp0 = g_esp, name = guest_read32(esp0 + 4);
        if (!cool_camera) {             /* any Enum of the game's options will do */
            static const char k[] = "CoolCamera";
            uint32_t at = esp0 - 0x40, i;
            for (i = 0; i < sizeof k; i++)
                *(volatile uint8_t *)((uintptr_t)(at + i) + g_xbox_mem_offset) = (uint8_t)k[i];
            g_esp = at - 12;
            guest_write32(g_esp, 0);
            guest_write32(g_esp + 4, at);
            guest_write32(g_esp + 8, 0);
            g_eax = guest_read32(0x0038D8FCu);
            sub_00113BA0_gen();
            cool_camera = g_eax;
        }
        g_esp = esp0 - 0x40;
        g_eax = options_menu_property(name, cool_camera);
        g_esp = esp0 + 12;
        return;
    }
    sub_00113BA0_gen();
}

/* Text for a caption key: [esp+4] = table, [esp+8] = key, [esp+C] = found. ret 12 */
extern void sub_00136A20_gen(void);
void sub_00136A20(void)
{
    uint32_t t = options_menu_text(guest_read32(g_esp + 8));
    if (t) {
        *(volatile uint8_t *)((uintptr_t)guest_read32(g_esp + 12) + g_xbox_mem_offset) = 1;
        g_eax = t;
        g_esp += 16;
        return;
    }
    sub_00136A20_gen();
}

/* The sets of files a scene needs, by name: load ([esp+4]), unload (edi), and the names
 * of their contents ([esp+4]). Each in the language the set was loaded in. */
#define LANG_CODE 0x00382240u
extern void sub_001944F0_gen(void);
void sub_001944F0(void)
{
    uint32_t code = options_menu_group(guest_read32(g_esp + 4), GROUP_LOAD);
    sub_001944F0_gen();
    guest_write32(LANG_CODE, code);
}

extern void sub_00194600_gen(void);
void sub_00194600(void)
{
    uint32_t code = options_menu_group(g_edi, GROUP_UNLOAD);
    sub_00194600_gen();
    guest_write32(LANG_CODE, code);
}

extern void sub_00194BE0_gen(void);
void sub_00194BE0(void)
{
    uint32_t code = options_menu_group(guest_read32(g_esp + 4), GROUP_LOOK);
    sub_00194BE0_gen();
    guest_write32(LANG_CODE, code);
}

/* A toggle writes out its value: ecx = toggle. */
extern void sub_00155DF0_gen(void);
void sub_00155DF0(void)
{
    sub_00155DF0_gen();
    options_menu_changed();
}

/* D3DXVec3Project-like: out, in, count, matrix. The callers below place labels over
 * things in the 3D view; every other caller is the engine's own drawing. */
extern void sub_001F2F00_gen(void);
void sub_001F2F00(void)
{
    uint32_t from = guest_read32(g_esp), out = guest_read32(g_esp + 4);
    sub_001F2F00_gen();
    if (from == 0x0012E6A9u         /* an enemy's energy bar */
        || from == 0x00170EABu      /* the skull where a fighter dies */
        || from == 0x0017E1E7u || from == 0x001CFFFFu || from == 0x001D1AC8u)
        options_menu_label(out);
}

/* -- Cancelling a USB request that has just finished --------------------------
 *
 * XInputOpen gives each request to the pad 50 ms, then cancels it and waits for the
 * cancellation without a limit. The driver's cancel routine does not look whether the
 * request has finished in the meantime: it puts it on its list all the same, the memory
 * is used for the next request, and the list then points into that. The game waits
 * forever at start-up, or faults in the driver. A console answers in a few ms and never
 * gets there; a busy PC does. So a finished request is not cancelled. The look is at
 * DISPATCH_LEVEL, where the driver finishes requests, so it holds until the lower.
 *
 * [esp+4] = the controller, [esp+8] = the request; bit 3 of its flags = finished. ret 8 */
extern unsigned char __stdcall xbox_KeRaiseIrqlToDpcLevel(void);
extern void __fastcall xbox_KfLowerIrql(unsigned char irql);
extern void sub_002D0265_gen(void);
void sub_002D0265(void)
{
    uint32_t urb = guest_read32(g_esp + 8);
    unsigned char irql = xbox_KeRaiseIrqlToDpcLevel();

    if (guest_read32(urb + 0x20) & 0x00080000u) {
        g_eax = 0x40020000u;            /* what the driver says of one already cancelled */
        g_esp += 12;
    } else {
        sub_002D0265_gen();
    }
    {
        uint32_t a = g_eax;
        xbox_KfLowerIrql(irql);
        g_eax = a;
    }
}
