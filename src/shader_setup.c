/* The first start: every shader the game can need is built before it begins, so that no
 * picture waits for the compiler later. Again after an update, when there is a new exe,
 * and when the shader folder was emptied; what is there already is kept. */
#include <windows.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "kernel/nv2a_gpu.h"
#include "shader_list.h"

/* Vertex layouts the game puts together at run time. */
static const uint8_t k_layout[][16] = {
    { 0x32, 0x16, 0, 0, 0x40, 0x22 },          { 0x32, 0x16, 0, 0, 0, 0x22 },
    { 0x32, 0x16, 0x42, 0x45, 0x40, 0x22 },    { 0x32, 0x16, 0x42, 0x45, 0, 0x22 },
    { 0x32, 0x16, 0x32, 0x16, 0x40, 0x22 },    { 0x32, 0x16, 0x32, 0x16, 0, 0x22 },
    { 0x32, 0x16, 0, 0, 0x40, 0x22, 0x22 },    { 0x32, 0x16, 0, 0, 0, 0x22, 0x22 },
    { 0x32, 0x16, 0x42, 0x45, 0x40, 0x22, 0x22 }, { 0x32, 0x16, 0x42, 0x45, 0, 0x22, 0x22 },
    { 0x32, 0x16, 0x32, 0x16, 0x40, 0x22, 0x22 }, { 0x32, 0x16, 0x32, 0x16, 0, 0x22, 0x22 },
    { 0x32, 0, 0x42, 0x45 },                   { 0x32, 0, 0x32 },
};
static const uint8_t k_alpha[] = { 1, 4 };     /* less, greater */

static HWND s_win;
static int s_done, s_total;

static LRESULT CALLBACK win_proc(HWND w, UINT m, WPARAM a, LPARAM b)
{
    if (m == WM_CLOSE)
        ExitProcess(0);                         /* what is built stays; the rest next time */
    if (m == WM_PAINT) {
        PAINTSTRUCT ps;
        HDC dc = BeginPaint(w, &ps);
        RECT r, bar;
        char t[96];
        HBRUSH dark = CreateSolidBrush(RGB(16, 16, 20)), edge = CreateSolidBrush(RGB(60, 60, 70)),
               gold = CreateSolidBrush(RGB(240, 190, 40));
        GetClientRect(w, &r);
        FillRect(dc, &r, dark);
        SetBkMode(dc, TRANSPARENT);
        SelectObject(dc, GetStockObject(DEFAULT_GUI_FONT));
        SetTextColor(dc, RGB(235, 235, 235));
        bar = r;
        bar.bottom = r.bottom / 2;
        snprintf(t, sizeof t, "Building shaders, this first time only: %d of %d", s_done, s_total);
        DrawTextA(dc, t, -1, &bar, DT_CENTER | DT_VCENTER | DT_SINGLELINE);
        bar.left = r.right / 12; bar.right = r.right - bar.left;
        bar.top = r.bottom * 11 / 20; bar.bottom = r.bottom * 14 / 20;
        FillRect(dc, &bar, edge);
        bar.right = bar.left + MulDiv(bar.right - bar.left, s_done, s_total ? s_total : 1);
        FillRect(dc, &bar, gold);
        DeleteObject(dark); DeleteObject(edge); DeleteObject(gold);
        EndPaint(w, &ps);
        return 0;
    }
    return DefWindowProcA(w, m, a, b);
}

static void tick(int done, int total)
{
    MSG m;
    if (!s_win) {
        WNDCLASSA c;
        int dpi = GetDeviceCaps(GetDC(NULL), LOGPIXELSY), w = MulDiv(460, dpi, 96), h = MulDiv(130, dpi, 96);
        memset(&c, 0, sizeof c);
        c.lpfnWndProc = win_proc;
        c.hInstance = GetModuleHandleA(NULL);
        c.hCursor = LoadCursorA(NULL, (LPCSTR)IDC_ARROW);
        c.lpszClassName = "kfc_shaders";
        RegisterClassA(&c);
        s_win = CreateWindowExA(0, c.lpszClassName, "Kung Fu Chaos", WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_VISIBLE,
                                (GetSystemMetrics(SM_CXSCREEN) - w) / 2, (GetSystemMetrics(SM_CYSCREEN) - h) / 2, w, h,
                                NULL, NULL, c.hInstance, NULL);
    }
    s_done = done;
    s_total = total;
    InvalidateRect(s_win, NULL, FALSE);
    while (PeekMessageA(&m, NULL, 0, 0, PM_REMOVE)) {
        TranslateMessage(&m);
        DispatchMessageA(&m);
    }
}

void shader_setup(const void *xbe, size_t size)
{
    const char *dir = getenv("RECOMP_SHADER_CACHE"), *gpu = getenv("RECOMP_GPU");
    Nv2aShaderPlan plan = { k_layout, sizeof k_layout / sizeof *k_layout, k_pixel, sizeof k_pixel / sizeof *k_pixel,
                            k_alpha, sizeof k_alpha };
    WIN32_FILE_ATTRIBUTE_DATA a = { 0 };
    char exe[MAX_PATH], mark[700], want[64], have[64] = "";
    FILE *f;

    if (!dir || !*dir || !gpu || *gpu != '1')
        return;
    GetModuleFileNameA(NULL, exe, sizeof exe);
    GetFileAttributesExA(exe, GetFileExInfoStandard, &a);
    snprintf(want, sizeof want, "%08lx%08lx %lu", a.ftLastWriteTime.dwHighDateTime, a.ftLastWriteTime.dwLowDateTime,
             a.nFileSizeLow);
    snprintf(mark, sizeof mark, "%s\\built.txt", dir);
    f = fopen(mark, "r");
    if (f) {
        if (!fgets(have, sizeof have, f))
            have[0] = 0;
        fclose(f);
    }
    if (!strcmp(want, have))
        return;
    nv2a_gpu_build_shaders(xbe, size, &plan, tick);
    if (s_win)
        DestroyWindow(s_win);
    f = fopen(mark, "w");
    if (f) {
        fputs(want, f);
        fclose(f);
    }
}
