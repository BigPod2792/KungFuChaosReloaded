/* Kung Fu Chaos's own hooks: functions of the game (European disc) that are wrapped or
 * replaced. The addresses are this disc's. After a new one run regen.ps1 -SkipAnalysis.
 *   void sub_X(void)        in place of the game's; sub_X_gen() is the game's
 *   void sub_X_enter(void)  runs first, then the game's */
#include "recomp_game.h"
#include "options_menu.h"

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

void sub_002BD200_enter(void)
{
    uint32_t dev = MEM32(KFC_D3D_DEVICE_PTR);
    options_menu_frame();
    recomp_gpu_fence(dev ? MEM32(dev + 0x30) : 0);
}

/* Swap. The game reads the pads right after it. */
extern void sub_002BE7A0_gen(void);
void sub_002BE7A0(void)
{
    sub_002BE7A0_gen();
    recomp_after_swap();
}

/* -- The Extras screen in the Options menu (options_menu.c) ------------------- */

/* Open a text file as tokens: edi = tokenizer, [esp+4] = name. ret 4 */
extern void sub_001742C0_gen(void);
void sub_001742C0(void)
{
    int which;
    uint32_t tok = g_edi, arg = g_esp + 4;
    MEM32(arg) = options_menu_file(MEM32(arg), &which);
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
    if (options_menu_is_property(MEM32(g_esp + 4))) {
        uint32_t esp0 = g_esp, name = MEM32(esp0 + 4);
        if (!cool_camera) {             /* any Enum of the game's options will do */
            static const char k[] = "CoolCamera";
            uint32_t at = esp0 - 0x40, i;
            for (i = 0; i < sizeof k; i++)
                MEM8(at + i) = (uint8_t)k[i];
            g_esp = at - 12;
            MEM32(g_esp) = 0;
            MEM32(g_esp + 4) = at;
            MEM32(g_esp + 8) = 0;
            g_eax = MEM32(0x0038D8FCu);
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
    uint32_t t = options_menu_text(MEM32(g_esp + 8));
    if (t) {
        MEM8(MEM32(g_esp + 12)) = 1;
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
    uint32_t code = options_menu_group(MEM32(g_esp + 4), GROUP_LOAD);
    sub_001944F0_gen();
    MEM32(LANG_CODE) = code;
}

extern void sub_00194600_gen(void);
void sub_00194600(void)
{
    uint32_t code = options_menu_group(g_edi, GROUP_UNLOAD);
    sub_00194600_gen();
    MEM32(LANG_CODE) = code;
}

extern void sub_00194BE0_gen(void);
void sub_00194BE0(void)
{
    uint32_t code = options_menu_group(MEM32(g_esp + 4), GROUP_LOOK);
    sub_00194BE0_gen();
    MEM32(LANG_CODE) = code;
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
    uint32_t from = MEM32(g_esp), out = MEM32(g_esp + 4);
    sub_001F2F00_gen();
    if (from == 0x0012E6A9u         /* an enemy's energy bar */
        || from == 0x00170EABu      /* the skull where a fighter dies */
        || from == 0x0017E1E7u || from == 0x001CFFFFu || from == 0x001D1AC8u)
        options_menu_label(out);
}

/* The USB driver's "cancel this request". */
extern void sub_002D0265_gen(void);
void sub_002D0265(void)
{
    recomp_usb_cancel(sub_002D0265_gen);
}
