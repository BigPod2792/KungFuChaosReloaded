/* Kung Fu Chaos (Europe, original Xbox): what the framework needs to know. See its recomp_game.h. */
#include "recomp_game.h"
#include "options_menu.h"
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

static const ShaderHints k_shaders = {
    k_layout, sizeof k_layout / sizeof *k_layout, k_pixel, sizeof k_pixel / sizeof *k_pixel, k_alpha, sizeof k_alpha
};

/* Its pictures of controller buttons, by the renderer's checksum of their bytes. */
static const IconPicture k_icons[] = {
    { 0x839331236AA588FEull, 0 },     /* the icons, English and German */
    { 0xEBA585E42A07718Aull, 0 },     /* the icons, French */
    { 0x0FFF9F93ACE078FAull, 1 },     /* the pads */
    { 0xC22FB8722CB7E537ull, 1 },
    { 0x284CDAC106C660ECull, 1 },
    { 0x15F8238013A103A2ull, 2 },     /* the menus' bar */
    { 0x1C800271EEB25FC3ull, 3 },     /* hud_wiggle1 to 3: over a fighter who is stunned */
    { 0x88313822F1392DF5ull, 4 },
    { 0xFD8D66DF90C99388ull, 5 },
};

/* Shafts of light: upscaled, their soft edges become hard streaks. Names as on the disc. */
static const uint64_t k_kept[] = {
    0x328FABEBE237C144ull,      /* adv_god_rays */
    0xA46875FB154A0956ull,      /* advcs_god_rays */
    0x795412791BE5093Dull,      /* advds_god_rays */
    0xE3D4CF2AEF86F2C8ull,      /* kun_god_rays */
    0xF6ADEC3A74B3844Full,      /* for_lightrays */
    0xA7816DE0B364F016ull,      /* forcs_lightrays */
    0x5355D6F0787EFA9Full,      /* for_light_grad */
    0xA229CAFA628B3432ull,      /* for_castle_beam */
};

const RecompGame g_game = {
    .title = "Kung Fu Chaos", .prefix = "KFC",
    .rows = &g_language_row, .n_rows = 1,
    .start = options_menu_language_default,
    .ready = options_menu_language_start,
    .changed = options_menu_setting,
    .shaders = &k_shaders,
    .icons = k_icons, .n_icons = sizeof k_icons / sizeof *k_icons,
    .texture_files = ".group .level",
    .textures_kept = k_kept, .n_textures_kept = sizeof k_kept / sizeof *k_kept,
};
