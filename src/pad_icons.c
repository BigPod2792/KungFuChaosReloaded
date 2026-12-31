/**
 * Button icons that match the player's pad.
 *
 * The game keeps its button icons in one picture, a sheet of 4 x 4 cells, those of the
 * bar under its menus in another of 2 x 2, and has three pictures of the pad for its
 * Controller screen. When the renderer is about to upload one of them it asks here, by
 * a checksum of the picture, and gets ours instead (art\make-pads.ps1 draws them). The
 * game's own files are not touched, and for an original Xbox pad its own icons stay.
 */
#define COBJMACROS
#include <windows.h>
#include <wincodec.h>
#include <stdio.h>
#include <stdlib.h>
#include "pad_icons.h"
#include "xinput_xbox.h"

/* The game's pictures, by the renderer's checksum of their bytes. */
static const struct { uint64_t hash; int pad; } k_known[] = {
    { 0x839331236AA588FEull, 0 },     /* the icons, English and German */
    { 0xEBA585E42A07718Aull, 0 },     /* the icons, French */
    { 0x0FFF9F93ACE078FAull, 1 },     /* the pads */
    { 0xC22FB8722CB7E537ull, 1 },
    { 0x284CDAC106C660ECull, 1 },
    { 0x15F8238013A103A2ull, 2 },     /* the menus' bar */
};

static int s_choice = ICONS_AUTO, s_rows = 1080;

void pad_icons_choose(int choice) { s_choice = choice; }
void pad_icons_rows(int rows)     { s_rows = rows; }

/* Player 1's pad decides: there is one set of icons for everyone on the screen. */
static int style(void)
{
    static DWORD asked;
    static int seen = XBOX_PAD_XBOX;
    DWORD now = GetTickCount(), port;
    int s;

    switch (s_choice) {
    case ICONS_PS5:      return XBOX_PAD_PS5;
    case ICONS_XBOX:     return XBOX_PAD_XBOX;
    case ICONS_ORIGINAL: return XBOX_PAD_ORIGINAL;
    }
    if (!asked || now - asked > 500) {
        asked = now ? now : 1;
        for (port = 0; port < XBOX_MAX_CONTROLLERS; port++)
            if ((s = xbox_InputPadStyle(port)) != XBOX_PAD_NONE) {
                seen = s;
                break;
            }
    }
    return seen;
}

/* A picture from the pads folder beside the program, reduced to size x size,
 * as 0xAARRGGBB with the colour not multiplied by alpha. */
static uint32_t *load(const char *name, uint32_t size)
{
    IWICImagingFactory *f = NULL;
    IWICBitmapDecoder *d = NULL;
    IWICBitmapFrameDecode *frame = NULL;
    IWICFormatConverter *c = NULL;
    IWICBitmapScaler *s = NULL;
    wchar_t path[MAX_PATH + 40], *cut;
    uint32_t *px = NULL, i;
    HRESULT hr = CoInitializeEx(NULL, COINIT_MULTITHREADED);
    int mine = SUCCEEDED(hr);

    GetModuleFileNameW(NULL, path, MAX_PATH);
    cut = wcsrchr(path, L'\\');
    swprintf(cut ? cut + 1 : path, 40, L"pads\\%hs.png", name);
    hr = CoCreateInstance(&CLSID_WICImagingFactory, NULL, CLSCTX_INPROC_SERVER, &IID_IWICImagingFactory, (void **)&f);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateDecoderFromFilename(f, path, NULL, GENERIC_READ, WICDecodeMetadataCacheOnDemand, &d);
    if (SUCCEEDED(hr)) hr = IWICBitmapDecoder_GetFrame(d, 0, &frame);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateFormatConverter(f, &c);
    if (SUCCEEDED(hr)) hr = IWICFormatConverter_Initialize(c, (IWICBitmapSource *)frame, &GUID_WICPixelFormat32bppPBGRA, WICBitmapDitherTypeNone, NULL, 0, WICBitmapPaletteTypeCustom);
    if (SUCCEEDED(hr)) hr = IWICImagingFactory_CreateBitmapScaler(f, &s);
    if (SUCCEEDED(hr)) hr = IWICBitmapScaler_Initialize(s, (IWICBitmapSource *)c, size, size, WICBitmapInterpolationModeFant);
    if (SUCCEEDED(hr) && (px = (uint32_t *)malloc((size_t)size * size * 4)) != NULL) {
        hr = IWICBitmapScaler_CopyPixels(s, NULL, size * 4, size * size * 4, (BYTE *)px);
        if (FAILED(hr)) { free(px); px = NULL; }
    }
    if (px)
        for (i = 0; i < size * size; i++) {
            uint32_t p = px[i], a = p >> 24, r = p >> 16 & 255, g = p >> 8 & 255, b = p & 255;
            if (a && a < 255) {
                r = r * 255 / a; g = g * 255 / a; b = b * 255 / a;
                px[i] = a << 24 | (r > 255 ? 255 : r) << 16 | (g > 255 ? 255 : g) << 8 | (b > 255 ? 255 : b);
            }
        }
    else
        fprintf(stderr, "[ICONS] %s.png does not load (0x%08lX): the game's own stays\n", name, (unsigned long)hr);
    if (s) IWICBitmapScaler_Release(s);
    if (c) IWICFormatConverter_Release(c);
    if (frame) IWICBitmapFrameDecode_Release(frame);
    if (d) IWICBitmapDecoder_Release(d);
    if (f) IWICImagingFactory_Release(f);
    if (mine) CoUninitialize();
    return px;
}

/* The renderer's question: another picture for this one? 0 for no, or a number that
 * changes when the answer does. With `argb` it wants the picture as well. */
int pad_icons_swap(uint64_t hash, uint32_t w, uint32_t h, uint32_t **argb, uint32_t *size)
{
    static const char *const k_name[3][3] = {
        { "buttons_xbox", "buttons_ps4", "buttons_ps5" }, { "pad_xbox", "pad_ps4", "pad_ps5" },
        { "menu_xbox", "menu_ps4", "menu_ps5" } };
    static unsigned missing;            /* pictures that did not load */
    size_t i;
    int s, bit;

    if (w != h || (w != 64 && w != 128 && w != 256))
        return 0;
    for (i = 0; i < sizeof k_known / sizeof k_known[0]; i++)
        if (k_known[i].hash == hash)
            break;
    if (i == sizeof k_known / sizeof k_known[0] || (s = style()) == XBOX_PAD_ORIGINAL || s == XBOX_PAD_NONE)
        return 0;
    s -= XBOX_PAD_XBOX;
    bit = k_known[i].pad * 3 + s;
    if (missing & 1u << bit)
        return 0;
    /* As sharp as the screen shows it: the game draws them near their size at 480 rows. */
    *size = w * (uint32_t)(s_rows > 480 ? s_rows : 480) / 480;
    *size = (*size > 1024 ? 1024 : *size) & ~3u;
    if (argb && (*argb = load(k_name[k_known[i].pad][s], *size)) == NULL) {
        missing |= 1u << bit;
        return 0;
    }
    return (int)(*size * 8 + (uint32_t)bit + 1);
}
