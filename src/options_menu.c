/**
 * The Extras screen in the game's own Options menu, and Quit in its main menu.
 *
 * The front end is data: a screen is a text file ("gameoptions.fes") of <OPTION>
 * and <TOGGLE> rows, a TOGGLE changes a named property ("globalproperty"), and
 * every caption is a key looked up in the language file. So nothing of the menu
 * is redrawn or replaced here. When the game opens gameoptions.fes it gets a copy
 * with an Extras row; when it opens videooptions.fes, which is not on the disc, it
 * gets the text below; when it asks for the properties VideoResolution and
 * VideoShape it gets genuine property objects of type Enum; and the new captions
 * are answered from here. The hooks are in recomp_manual.c.
 *
 * Quit works the same way: mainmenu.fes gets a ninth row that leads to
 * quitconfirm.fes, whose Yes leads to quitwindows.fes; opening that ends the run.
 *
 * The choice is kept in settings.ini in the working directory, not in the game's
 * save. KFC_RESOLUTION, KFC_SHAPE and RECOMP_GPU_SIZE in the environment win over it
 * for that run.
 */
#include <windows.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "recomp_funcs.h"
#include "options_menu.h"
#include "pad_icons.h"

extern int  nv2a_gpu_set_size(int w, int h);          /* toolkit: nv2a_gpu_d3d11.c */
extern void nv2a_gpu_set_tex_swap(int (*fn)(uint64_t, uint32_t, uint32_t, uint32_t **, uint32_t *));  /* same */
extern void xbox_FramebufferWindowResize(int w, int h);  /* toolkit: fb_present.c */
extern int  xbox_FramebufferWindowMode(void);
extern void xbox_FramebufferWindowSetMode(int mode);

extern void recomp_exit_hook_run(const char *why);      /* toolkit: recomp_exit_hook.c */

/* The game's allocator, operator new[](size): cdecl, result in eax. */
extern void sub_0020832C(void);

#define SETTINGS_FILE   "settings.ini"
#define OPTIONS_ROOT    0x0038D8FCu     /* CGameOptions: list of properties */

/* One row of the screen: a choice from a list. */
typedef struct { const char *name, *key; int a, b; } Choice;
static const Choice k_res[] = {             /* a: rows */
    { "480p",  "VIDEO_RES_480",  480,  0 },
    { "1080p", "VIDEO_RES_1080", 1080, 0 },
    { "1440p", "VIDEO_RES_1440", 1440, 0 },
    { "4K",    "VIDEO_RES_4K",   2160, 0 },
};
static const Choice k_shape[] = {           /* a:b */
    { "4:3",   "VIDEO_SHAPE_4_3",   4,  3 },
    { "16:9",  "VIDEO_SHAPE_16_9",  16, 9 },
    { "16:10", "VIDEO_SHAPE_16_10", 16, 10 },
};
static const Choice k_display[] = {         /* a: the toolkit's window mode */
    { "windowed",   "VIDEO_DISPLAY_WIN",  0, 0 },
    { "borderless", "VIDEO_DISPLAY_LESS", 1, 0 },
    { "fullscreen", "VIDEO_DISPLAY_FULL", 2, 0 },
};
static const Choice k_icons[] = {           /* a: ICONS_ */
    { "auto",     "VIDEO_ICONS_AUTO", ICONS_AUTO,     0 },
    { "ps5",      "VIDEO_ICONS_PS5",  ICONS_PS5,      0 },
    { "xbox",     "VIDEO_ICONS_XBOX", ICONS_XBOX,     0 },
    { "original", "VIDEO_ICONS_OLD",  ICONS_ORIGINAL, 0 },
};
static const Choice k_lang[] = {            /* a: the console's number, b: column of k_text and k_code */
    { "english", "VIDEO_LANG_EN", 1, 0 },
    { "french",  "VIDEO_LANG_FR", 4, 1 },
    { "german",  "VIDEO_LANG_DE", 3, 2 },
};
typedef struct {
    const char   *setting, *property;   /* name in settings.ini, name in the game */
    const Choice *choice;
    int           n, current;
    uint32_t      object, value;        /* guest: the property, its index */
} Row;
static Row s_row[] = {
    { "resolution", "VideoResolution", k_res,   4, 1 },
    { "shape",      "VideoShape",      k_shape, 3, 0 },
    { "icons",      "VideoIcons",      k_icons, 4, 0 },
    { "display",    "VideoDisplay",    k_display, 3, 0 },
    { "language",   "VideoLanguage",   k_lang,  3, 0 },
};
#define N_ROW 5
#define RES   (&s_row[0])
#define SHAPE (&s_row[1])
#define ICONS (&s_row[2])
#define DISPLAY (&s_row[3])
#define LANG  (&s_row[4])

static int s_lang;              /* the language now: column of k_text and k_code */
static int s_lang_start;        /* the one the game loaded its texts in */
/* The game's own strings "en", "fr", "de", which end the names of its files. */
static const uint32_t k_code[3] = { 0x002E482Cu, 0x002E4824u, 0x002E4828u };
#define LANG_CODE 0x00382240u   /* the one in use */

static int s_on;                /* the GPU renderer is in use */
static float s_aspect;          /* the shape to give the game; 0: leave its own */

/* ---- settings.ini ---------------------------------------------------------- */

static void row_pick(Row *r, const char *name)
{
    int i;
    for (i = 0; name && i < r->n; i++)
        if (!_stricmp(name, r->choice[i].name))
            r->current = i;
}

static void settings_load(void)
{
    char line[128], key[32], value[64];
    FILE *f = fopen(SETTINGS_FILE, "r");
    int i, old = 0, given = 0;
    if (!f)
        return;
    while (fgets(line, sizeof line, f))
        if (sscanf(line, " %31[a-z_] = %63s", key, value) == 2) {
            old |= !strcmp(key, "fullscreen") && *value == '1';
            given |= !strcmp(key, DISPLAY->setting);
            for (i = 0; i < N_ROW; i++)
                if (!strcmp(key, s_row[i].setting))
                    row_pick(&s_row[i], value);
        }
    if (old && !given)                  /* as v0.1.0 kept it */
        DISPLAY->current = 1;
    fclose(f);
}

/* Rewrites the line of one setting and keeps every other. */
static void settings_save(const Row *r)
{
    char text[4096], line[256], key[32];
    size_t n = 0;
    FILE *f = fopen(SETTINGS_FILE, "r");
    text[0] = 0;
    if (f) {
        while (fgets(line, sizeof line, f))
            if ((sscanf(line, " %31[a-z_] =", key) != 1 || strcmp(key, r->setting))
                && n + strlen(line) < sizeof text) {
                strcpy(text + n, line);
                n += strlen(line);
            }
        fclose(f);
    }
    f = fopen(SETTINGS_FILE, "w");
    if (!f) {
        fprintf(stderr, "[MENU] cannot write %s\n", SETTINGS_FILE);
        return;
    }
    fprintf(f, "%s%s%s=%s\n", text, n && text[n - 1] != '\n' ? "\n" : "", r->setting,
            r->choice[r->current].name);
    fclose(f);
}

/* The size to draw at. The title's own shape value follows. */
static void picture_size(int *w, int *h)
{
    const Choice *c = &k_shape[SHAPE->current];
    *h = k_res[RES->current].a;
    *w = (*h * c->a / c->b + 1) & ~1;
    s_aspect = c->a == 4 ? 0x1.555556p+0f : (float)c->a / (float)c->b;
}

/* The shape nearest to w x h. */
static int shape_of(int w, int h)
{
    int r = h ? w * 100 / h : 133;
    return r >= 169 ? 1 : r >= 147 ? 2 : 0;
}

void options_menu_init(void)
{
    const char *gpu = getenv("RECOMP_GPU"), *size = getenv("RECOMP_GPU_SIZE");
    const char *full = getenv("RECOMP_FULLSCREEN");
    char text[32];
    int w, h, i;

    /* As on the console, where the game asks for the owner's language: that of Windows,
     * unless another is chosen. The game asks once, at its start. */
    i = PRIMARYLANGID(GetUserDefaultUILanguage());
    LANG->current = i == LANG_FRENCH ? 1 : i == LANG_GERMAN ? 2 : 0;
    settings_load();
    row_pick(LANG, getenv("KFC_LANGUAGE"));
    s_lang = s_lang_start = k_lang[LANG->current].b;
    snprintf(text, sizeof text, "%d", k_lang[LANG->current].a);
    _putenv_s("RECOMP_LANGUAGE", text);

    s_on = gpu && *gpu == '1' && !getenv("RECOMP_GPU_COMPARE");
    if (!s_on)
        return;
    nv2a_gpu_set_tex_swap(pad_icons_swap);
    if (size && sscanf(size, "%dx%d", &w, &h) == 2) {
        SHAPE->current = shape_of(w, h);
        for (i = 0; i < RES->n; i++)
            if (k_res[i].a == h)
                RES->current = i;
        if (h > 0)
            s_aspect = SHAPE->current ? (float)w / (float)h : 0x1.555556p+0f;
        pad_icons_rows(h);
        return;
    }
    SHAPE->current = shape_of(GetSystemMetrics(SM_CXSCREEN), GetSystemMetrics(SM_CYSCREEN));
    settings_load();                    /* again: it wins over the shape just guessed */
    row_pick(LANG, getenv("KFC_LANGUAGE"));
    if (full && *full)
        DISPLAY->current = *full == '2' ? 2 : *full != '0';
    else
        _putenv_s("RECOMP_FULLSCREEN", DISPLAY->current == 2 ? "2" : DISPLAY->current ? "1" : "0");
    row_pick(RES, getenv("KFC_RESOLUTION"));
    row_pick(SHAPE, getenv("KFC_SHAPE"));
    row_pick(ICONS, getenv("KFC_ICONS"));
    pad_icons_choose(ICONS->current);
    picture_size(&w, &h);
    pad_icons_rows(h);
    snprintf(text, sizeof text, "%dx%d", w, h);
    _putenv_s("RECOMP_GPU_SIZE", text);
    if (!getenv("RECOMP_WINDOW_SIZE"))
        _putenv_s("RECOMP_WINDOW_SIZE", text);
}

/* ---- guest memory ---------------------------------------------------------- */

static uint32_t guest_alloc(uint32_t bytes)
{
    uint32_t a = g_eax, c = g_ecx, d = g_edx, p;
    PUSH32(g_esp, bytes);
    PUSH32(g_esp, 0);                   /* return address */
    sub_0020832C();
    p = g_eax;
    g_esp += 4;
    g_eax = a; g_ecx = c; g_edx = d;
    if (p)
        memset((void *)XBOX_PTR(p), 0, bytes);
    return p;
}

static uint32_t guest_text(const char *s, uint32_t room)
{
    uint32_t n = (uint32_t)strlen(s) + 1, p = guest_alloc(n > room ? n : room);
    if (p)
        memcpy((void *)XBOX_PTR(p), s, n);
    return p;
}

static int guest_is(uint32_t p, const char *s)
{
    return p && !strcmp((const char *)XBOX_PTR(p), s);
}

/* ---- captions -------------------------------------------------------------- */

/* English, French, German; English alone where they say the same. The joke in the quit
 * question is the film's title in each language: "Tigre et Dragon", "Tiger & Dragon". */
static const struct { const char *key; const wchar_t *text[3]; } k_text[] = {
    { "VIDEO_BUTTON", { L"Extras",
        L"Suppl\x00e9" L"ments",
        L"Extras" } },
    { "VIDEO_BUTTON_SUB", { L"Picture, Button Icons And Language",
        L"Image, ic\x00f4" L"nes et langue",
        L"Bild, Tastensymbole und Sprache" } },
    { "VIDEO_TITLE", { L"Extras",
        L"Suppl\x00e9" L"ments",
        L"Extras" } },
    { "VIDEO_RES", { L"Resolution",
        L"R\x00e9" L"solution",
        L"Aufl\x00f6" L"sung" } },
    { "VIDEO_RES_SUB", { L"Higher Is Sharper",
        L"Plus c'est haut, plus c'est net",
        L"Je h\x00f6" L"her, desto sch\x00e4" L"rfer" } },
    { "VIDEO_RES_480", { L"480p" } },
    { "VIDEO_RES_1080", { L"1080p" } },
    { "VIDEO_RES_1440", { L"1440p" } },
    { "VIDEO_RES_4K", { L"4K" } },
    { "VIDEO_SHAPE", { L"Aspect Ratio",
        L"Format d'image",
        L"Bildformat" } },
    { "VIDEO_SHAPE_SUB", { L"Wide Shows More Of The Set",
        L"Plus large, on voit mieux le d\x00e9" L"cor",
        L"Breit zeigt mehr von Kulisse" } },
    { "VIDEO_SHAPE_4_3", { L"4:3" } },
    { "VIDEO_SHAPE_16_9", { L"16:9" } },
    { "VIDEO_SHAPE_16_10", { L"16:10" } },
    { "VIDEO_DISPLAY", { L"Display",
        L"Affichage",
        L"Anzeige" } },
    { "VIDEO_DISPLAY_SUB", { L"F11 Switches Any Time",
        L"F11 pour changer \x00e0" L" tout moment",
        L"F11 wechselt jederzeit" } },
    { "VIDEO_DISPLAY_WIN", { L"Windowed",
        L"Fen\x00ea" L"tre",
        L"Fenster" } },
    { "VIDEO_DISPLAY_LESS", { L"<0.8>Borderless",
        L"<0.8>Sans bordure",
        L"Randlos" } },
    { "VIDEO_DISPLAY_FULL", { L"<0.8>Fullscreen",
        L"<0.8>Plein \x00e9" L"cran",
        L"Vollbild" } },
    { "VIDEO_ICONS", { L"Button Icons",
        L"Ic\x00f4" L"nes",
        L"Tastensymbole" } },
    { "VIDEO_ICONS_SUB", { L"Automatic Follows Player 1's Controller",
        L"Automatique : selon la manette du joueur 1",
        L"Automatisch: wie Controller von Spieler 1" } },
    { "VIDEO_ICONS_AUTO", { L"<0.8>Automatic",
        L"<0.8>Automatique",
        L"<0.8>Automatisch" } },
    { "VIDEO_ICONS_PS5", { L"PS5" } },
    { "VIDEO_ICONS_XBOX", { L"<0.8>Modern Xbox",
        L"<0.8>Xbox moderne",
        L"<0.8>Moderne Xbox" } },
    { "VIDEO_ICONS_OLD", { L"<0.8>First Xbox",
        L"<0.8>Premi\x00e8" L"re Xbox",
        L"<0.8>Erste Xbox" } },
    { "VIDEO_LANG", { L"Language",
        L"Langue",
        L"Sprache" } },
    { "VIDEO_LANG_SUB", { L"Go Back To See The Menus Change",
        L"Revenez en arri\x00e8" L"re pour voir les menus changer",
        L"Zur\x00fc" L"ckgehen, dann \x00e4" L"ndern sich die Men\x00fc" L"s" } },
    { "VIDEO_LANG_EN", { L"English" } },
    { "VIDEO_LANG_FR", { L"Fran\x00e7" L"ais" } },
    { "VIDEO_LANG_DE", { L"Deutsch" } },
    { "WINQUIT_BUTTON", { L"Quit",
        L"Quitter",
        L"Beenden" } },
    { "WINQUIT_BUTTON_SUB", { L"Is that the legendary 'Crouching Tiger, Hidden Quitter' technique?",
        L"Serait-ce la l\x00e9" L"gendaire technique 'Tigre et Abandon' ?",
        L"Ist das die legend\x00e4" L"re Technik 'Tiger und Dr\x00fc" L"ckeberger'?" } },
    { "WINQUIT_TITLE", { L"Is that the legendary 'Crouching Tiger, Hidden Quitter' technique?",
        L"Serait-ce la l\x00e9" L"gendaire technique 'Tigre et Abandon' ?",
        L"Ist das die legend\x00e4" L"re Technik 'Tiger und Dr\x00fc" L"ckeberger'?" } },
    { "WINQUIT_YES", { L"Yes",
        L"Oui",
        L"Ja" } },
    { "WINQUIT_YES_SUB", { L"Close The Game",
        L"Fermer le jeu",
        L"Spiel schlie\x00df" L"en" } },
    { "WINQUIT_NO", { L"No",
        L"Non",
        L"Nein" } },
    { "WINQUIT_NO_SUB", { L"Back To The Main Menu",
        L"Retour au menu principal",
        L"Zur\x00fc" L"ck zum Hauptmen\x00fc" } },
};
#define N_TEXT (sizeof k_text / sizeof k_text[0])

/* The game reads its texts once, at its start, out of global_en.group, global_fr.group
 * or global_de.group: lines of KEY = "text" in UTF-16, the same keys in each. When
 * another language is chosen later, they come from that language's file instead. */
typedef struct { char key[64]; const wchar_t *text; uint32_t n, made; } Line;
static struct { Line *line; int n, tried; } s_file[3];

static int line_order(const void *a, const void *b)
{
    return strcmp(((const Line *)a)->key, ((const Line *)b)->key);
}

static int lang_file(int lang)
{
    static const char *const k_name[3] = { "en", "fr", "de" };
    static const wchar_t k_head[] = L"[strings]\r\n";
    char path[64];
    FILE *f;
    long size = 0, i;
    wchar_t *t = NULL, *end, *p, *eol, *a, *b;
    Line *l = NULL;
    int n = 0;

    if (s_file[lang].tried)
        return s_file[lang].n > 0;
    s_file[lang].tried = 1;
    snprintf(path, sizeof path, "game\\global_%s.group", k_name[lang]);
    f = fopen(path, "rb");
    if (f) {
        fseek(f, 0, SEEK_END);
        size = ftell(f);
        rewind(f);
        if (size > 0 && size < 0x4000000 && (t = (wchar_t *)calloc(1, (size_t)size + 4)) != NULL
            && fread(t, 1, (size_t)size, f) != (size_t)size)
            size = 0;
        fclose(f);
    }
    size /= 2;
    for (i = 0; t && i + 11 < size; i++)
        if (t[i] == L'[' && !memcmp(t + i, k_head, 11 * sizeof *t))
            break;
    if (t && i + 11 < size && (l = (Line *)calloc(4096, sizeof *l)) != NULL) {
        end = t + i + wcslen(t + i);
        for (p = t + i + 11; p < end && n < 4096; p = eol + 2) {
            eol = wcsstr(p, L"\r\n");
            if (!eol)
                break;
            *eol = 0;
            a = wcsstr(p, L" = \"");
            b = wcsrchr(p, L'"');       /* a text may have quotes of its own */
            if (!a || b < a + 4 || a - p >= (int)sizeof l->key)
                continue;
            *b = 0;
            for (i = 0; i < a - p; i++)
                l[n].key[i] = (char)p[i];
            l[n].text = a + 4;
            l[n++].n = ((uint32_t)(b - a) - 3) * 2;
        }
        qsort(l, (size_t)n, sizeof *l, line_order);
    }
    fprintf(stderr, "[MENU] %s: %d texts\n", path, n);
    s_file[lang].line = l;              /* kept, and so is the file's text */
    s_file[lang].n = n;
    return n > 0;
}

static uint32_t game_text(uint32_t key)
{
    Line want, *l;
    const char *k = (const char *)XBOX_PTR(key);
    if (s_lang == s_lang_start || strlen(k) >= sizeof want.key)
        return 0;
    strcpy(want.key, k);
    l = (Line *)bsearch(&want, s_file[s_lang].line, (size_t)s_file[s_lang].n, sizeof *l, line_order);
    if (!l)
        return 0;
    if (!l->made && (l->made = guest_alloc(l->n)) != 0)
        memcpy((void *)XBOX_PTR(l->made), l->text, l->n);
    return l->made;
}

static void lang_choose(int lang)
{
    if (lang != s_lang_start && !lang_file(lang))
        return;
    s_lang = lang;
    MEM32(LANG_CODE) = k_code[lang];
}

/* The files of a scene end in the language too, and the game builds their names again
 * to unload them or to find things in them. So each set keeps the language it was
 * loaded in until it is unloaded. Returns the code to put back. */
uint32_t options_menu_group(uint32_t name, int what)
{
    static struct { char name[48]; uint32_t code; } s[64];
    uint32_t now = MEM32(LANG_CODE);
    const char *g = name ? (const char *)XBOX_PTR(name) : "";
    int i, spare = -1;
    for (i = 0; i < 64; i++)
        if (!s[i].code)
            spare = spare < 0 ? i : spare;
        else if (!strcmp(s[i].name, g))
            break;
    if (i < 64) {
        MEM32(LANG_CODE) = s[i].code;
        if (what == GROUP_UNLOAD)
            s[i].code = 0;
    } else if (what == GROUP_LOAD && spare >= 0 && strlen(g) < sizeof s[0].name) {
        strcpy(s[spare].name, g);
        s[spare].code = now;
    }
    if (getenv("RECOMP_MENU_TRACE") && what != GROUP_LOOK)
        fprintf(stderr, "[MENU] %s '%s' in %s\n", what == GROUP_LOAD ? "load" : "unload", g,
                (const char *)XBOX_PTR(MEM32(LANG_CODE)));
    return now;
}

uint32_t options_menu_text(uint32_t key)
{
    static uint32_t made[N_TEXT][3];
    size_t i;
    if (!key || (strncmp((const char *)XBOX_PTR(key), "WINQUIT_", 8)
                 && (!s_on || strncmp((const char *)XBOX_PTR(key), "VIDEO_", 6))))
        return key ? game_text(key) : 0;
    for (i = 0; i < N_TEXT; i++)
        if (guest_is(key, k_text[i].key)) {
            if (!made[i][s_lang]) {
                const wchar_t *t = k_text[i].text[s_lang] ? k_text[i].text[s_lang] : k_text[i].text[0];
                uint32_t n = ((uint32_t)wcslen(t) + 1) * 2;
                made[i][s_lang] = guest_alloc(n);
                if (made[i][s_lang])
                    memcpy((void *)XBOX_PTR(made[i][s_lang]), t, n);
            }
            return made[i][s_lang];
        }
    return 0;
}

/* ---- the property ---------------------------------------------------------- */

/* A property is { vtable, data, type, char name[32] }. An Enum's data is
 * { definition, index }, and its definition keeps the names in a circular list:
 * head at +0x348, count at +0x350, node { next, previous, name }. */
static Row *row_named(uint32_t name)
{
    int i;
    for (i = 0; s_on && i < N_ROW; i++)
        if (guest_is(name, s_row[i].property))
            return &s_row[i];
    return NULL;
}

int options_menu_is_property(uint32_t name)
{
    return row_named(name) != NULL;
}

uint32_t options_menu_property(uint32_t name, uint32_t like)
{
    Row *r = row_named(name);
    uint32_t def, data, prop, node, last;
    int i;

    if (!r)
        return 0;
    if (!r->object && like) {           /* `like`: an Enum property of the game's */
        def = guest_alloc(0x360);
        data = guest_alloc(8);
        prop = guest_alloc(0x2C);
        if (!def || !data || !prop)
            return 0;
        last = def + 0x348;
        for (i = 0; i < r->n; i++) {
            node = guest_alloc(12);
            if (!node)
                return 0;
            MEM32(node + 8) = guest_text(r->choice[i].key, 32);
            MEM32(node + 4) = last;
            MEM32(node) = def + 0x348;
            MEM32(last) = node;
            last = node;
        }
        MEM32(def + 0x34C) = last;
        MEM32(def + 0x350) = (uint32_t)r->n;
        MEM32(data) = def;
        MEM32(prop) = MEM32(like);
        MEM32(prop + 4) = data;
        MEM32(prop + 8) = MEM32(like + 8);
        strcpy((char *)XBOX_PTR(prop + 12), r->property);
        r->value = data + 4;
        r->object = prop;
    }
    if (r == DISPLAY)                   /* F11 may have changed it */
        r->current = xbox_FramebufferWindowMode();
    if (r->object)
        MEM32(r->value) = (uint32_t)r->current;
    return r->object;
}

/* A toggle has just redrawn its value: has one of ours moved? */
void options_menu_changed(void)
{
    int i, w, h;
    uint32_t v;
    for (i = 0; i < N_ROW; i++) {
        Row *r = &s_row[i];
        if (!r->value || (v = MEM32(r->value)) == (uint32_t)r->current || v >= (uint32_t)r->n)
            continue;
        r->current = (int)v;
        if (r == ICONS) {
            pad_icons_choose((int)v);
            settings_save(r);
            continue;
        }
        if (r == LANG) {
            lang_choose(r->choice[v].b);
            settings_save(r);
            continue;
        }
        if (r == DISPLAY) {
            fprintf(stderr, "[MENU] display %s\n", r->choice[v].name);
            xbox_FramebufferWindowSetMode(r->choice[v].a);
            settings_save(r);
            continue;
        }
        picture_size(&w, &h);
        fprintf(stderr, "[MENU] %s %s: %dx%d\n", r->setting, r->choice[v].name, w, h);
        nv2a_gpu_set_size(w, h);
        pad_icons_rows(h);
        xbox_FramebufferWindowResize(w, h);
        settings_save(r);
    }
}

/* ---- the picture's shape ---------------------------------------------------- */

/* The game keeps its screen's shape in one float, set to 4/3 at start and read by
 * every projection, camera and visibility test. */
#define ASPECT 0x003821C8u

void options_menu_frame(void)
{
    if (s_aspect > 0 && MEMF(ASPECT) != 0.0f && MEMF(ASPECT) != s_aspect)
        MEMF(ASPECT) = s_aspect;
}

/* The game has put a point of the 3D view on the screen for a label (an enemy's
 * energy bar, a name): out = { x, y, w }, x/w from 0 to 1. The renderer draws labels
 * narrower about the middle of a wide screen (squeeze_of() in nv2a_gpu_d3d11.c);
 * move this one outwards first, so that it ends up over its point. */
void options_menu_label(uint32_t out)
{
    float wide = MEMF(ASPECT) * 0.75f, half = MEMF(out + 8) * 0.5f;
    if (s_on && wide > 1.01f)
        MEMF(out) = half + (MEMF(out) - half) * wide;
}

/* ---- the screens ----------------------------------------------------------- */

static const char k_row[] =
    "<OPTION text=\"VIDEO_BUTTON\" verticalposition=\"0.64\" horizontalposition=\"0.5\" "
    "texture=\"fe_rice_paper3\" width=\"300\" height=\"60\" subtitle=\"VIDEO_BUTTON_SUB\" "
    "nextscreen=\"videooptions.fes\" entrancetotaltime=\"0.45\" entrancedelay=\"0.21\" "
    "entrancestyle=\"SLIDE_UP\" exittotaltime=\"0.45\" exitdelay=\"0.21\" exitstyle=\"SLIDE_UP\"></OPTION>\r\n\r\n\t";

static const char k_screen[] =
    "\r\n<SCREEN thisscreen=\"videooptions.fes\" nextscreen=\"gameoptions.fes\" title=\"VIDEO_TITLE\" "
    "screentype=\"SCREEN_TYPE_CULDESAC\" selectablesheight=\"5\" "
    "negativebutton=\"B\" negativebuttontext=\"IDS_BUTTON_BACK\">\r\n\r\n"
    "\t<TOGGLE text=\"VIDEO_RES\" verticalposition=\"0.30\" horizontalposition=\"0.5\" width=\"512\" height=\"64\" "
    "valuehorizontalposition=\"0.77\" subtitle=\"VIDEO_RES_SUB\" globalproperty=\"VideoResolution\" "
    "entrancetotaltime=\"0.30\" entrancedelay=\"0.00\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.30\" exitdelay=\"0.00\" exitstyle=\"SLIDE_DOWN\" active=\"true\"></TOGGLE>\r\n\r\n"
    "\t<TOGGLE text=\"VIDEO_SHAPE\" verticalposition=\"0.40\" horizontalposition=\"0.5\" width=\"512\" height=\"64\" "
    "valuehorizontalposition=\"0.77\" subtitle=\"VIDEO_SHAPE_SUB\" globalproperty=\"VideoShape\" "
    "entrancetotaltime=\"0.30\" entrancedelay=\"0.07\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.30\" exitdelay=\"0.00\" exitstyle=\"SLIDE_DOWN\"></TOGGLE>\r\n\r\n"
    "\t<TOGGLE text=\"VIDEO_DISPLAY\" verticalposition=\"0.50\" horizontalposition=\"0.5\" width=\"512\" height=\"64\" "
    "valuehorizontalposition=\"0.77\" subtitle=\"VIDEO_DISPLAY_SUB\" globalproperty=\"VideoDisplay\" "
    "entrancetotaltime=\"0.30\" entrancedelay=\"0.14\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.30\" exitdelay=\"0.00\" exitstyle=\"SLIDE_DOWN\"></TOGGLE>\r\n\r\n"
    "\t<TOGGLE text=\"VIDEO_ICONS\" verticalposition=\"0.60\" horizontalposition=\"0.5\" width=\"512\" height=\"64\" "
    "valuehorizontalposition=\"0.77\" subtitle=\"VIDEO_ICONS_SUB\" globalproperty=\"VideoIcons\" "
    "entrancetotaltime=\"0.30\" entrancedelay=\"0.21\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.30\" exitdelay=\"0.00\" exitstyle=\"SLIDE_DOWN\"></TOGGLE>\r\n\r\n"
    "\t<TOGGLE text=\"VIDEO_LANG\" verticalposition=\"0.70\" horizontalposition=\"0.5\" width=\"512\" height=\"64\" "
    "valuehorizontalposition=\"0.77\" subtitle=\"VIDEO_LANG_SUB\" globalproperty=\"VideoLanguage\" "
    "entrancetotaltime=\"0.30\" entrancedelay=\"0.28\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.30\" exitdelay=\"0.00\" exitstyle=\"SLIDE_DOWN\"></TOGGLE>\r\n\r\n"
    "\t<SUBTITLE verticalposition=\"0.82\" horizontalposition=\"0.5\"></SUBTITLE>\r\n\r\n</SCREEN>\r\n";

static const char k_quit_row[] =
    "<OPTION text=\"WINQUIT_BUTTON\" verticalposition=\"0.73\" horizontalposition=\"0.5\" "
    "texture=\"fe_rice_paper3\" width=\"320\" height=\"60\" subtitle=\"WINQUIT_BUTTON_SUB\" "
    "nextscreen=\"quitconfirm.fes\" entrancetotaltime=\"0.20\" entrancedelay=\"0.00\" "
    "entrancestyle=\"SLIDE_DOWN\" exittotaltime=\"0.20\" exitdelay=\"0.00\" exitstyle=\"SLIDE_DOWN\"></OPTION>\r\n\r\n\t";

static const char k_quit_screen[] =
    "\r\n<SCREEN thisscreen=\"quitconfirm.fes\" selectablesheight=\"2\" title=\"WINQUIT_TITLE\" "
    "optionscalar=\"0.2\" positivebutton=\"A\" positivebuttontext=\"IDS_BUTTON_SELECT\" "
    "negativebutton=\"B\" negativebuttontext=\"IDS_BUTTON_BACK\">\r\n\r\n"
    "\t<OPTION text=\"WINQUIT_YES\" subtitle=\"WINQUIT_YES_SUB\" verticalposition=\"0.46\" horizontalposition=\"0.5\" "
    "texture=\"fe_rice_paper1\" width=\"250\" height=\"50\" nextscreen=\"quitwindows.fes\" "
    "entrancetotaltime=\"0.23\" entrancedelay=\"0.05\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.25\" exitdelay=\"0.00\" exitstyle=\"SLIDE_UP\"></OPTION>\r\n\r\n"
    "\t<OPTION text=\"WINQUIT_NO\" subtitle=\"WINQUIT_NO_SUB\" verticalposition=\"0.54\" horizontalposition=\"0.5\" "
    "texture=\"fe_rice_paper2\" width=\"250\" height=\"50\" nextscreen=\"mainmenu.fes\" "
    "entrancetotaltime=\"0.25\" entrancedelay=\"0.00\" entrancestyle=\"SLIDE_DOWN\" "
    "exittotaltime=\"0.30\" exitdelay=\"0.05\" exitstyle=\"SLIDE_UP\" active=\"true\"></OPTION>\r\n\r\n"
    "\t<SUBTITLE verticalposition=\"0.82\" horizontalposition=\"0.5\"></SUBTITLE>\r\n\r\n</SCREEN>\r\n";

enum { FILE_OPTIONS = 1, FILE_VIDEO, FILE_MAIN, FILE_QUIT, N_FILE };

/* Yes, quit: ends the run as closing the window does (fb_present.c says why it is
 * TerminateProcess). */
static void quit_to_windows(void)
{
    fprintf(stderr, "[MENU] quit to Windows\n");
    recomp_exit_hook_run("menu");
    fflush(stdout);
    fflush(stderr);
    {
        extern void log_pump_flush(void);
        log_pump_flush();
    }
    TerminateProcess(GetCurrentProcess(), 0);
}

/* The file to open for `name`, as a guest string. */
uint32_t options_menu_file(uint32_t name, int *which)
{
    static uint32_t real;
    int ours = 0;
    *which = 0;
    if (getenv("RECOMP_MENU_TRACE"))
        fprintf(stderr, "[MENU] open '%s'\n", name ? (const char *)XBOX_PTR(name) : "");
    if (guest_is(name, "quitwindows.fes"))
        quit_to_windows();
    if (guest_is(name, "mainmenu.fes"))
        *which = FILE_MAIN;
    else if (guest_is(name, "quitconfirm.fes"))
        ours = FILE_QUIT;
    else if (s_on && guest_is(name, "gameoptions.fes"))
        *which = FILE_OPTIONS;
    else if (s_on && guest_is(name, "videooptions.fes"))
        ours = FILE_VIDEO;
    if (ours) {                         /* not on the disc: open one that is */
        if (!real)
            real = guest_text("gameoptions.fes", 32);
        if (real) {
            *which = ours;
            return real;
        }
    }
    return name;
}

/* Puts `row` in front of the subtitle of the screen text `t`, which has room for it,
 * and counts it. `rows` is the count the screen must have now, one digit. */
static int add_row(char *t, const char *row, char rows)
{
    char find[] = "selectablesheight=\"0\"", *at = strstr(t, "<SUBTITLE"), *count;
    find[19] = rows;
    count = strstr(t, find);
    if (!at || !count)
        return 0;
    count[19] = (char)(rows + 1);
    memmove(at + strlen(row), at, strlen(at) + 1);
    memcpy(at, row, strlen(row));
    return 1;
}

/* Eight rows 0.08 apart from 0.17 down become 0.07 apart: room for a ninth at 0.73. */
static int close_up(char *t)
{
    char from[] = "verticalposition=\"0.00\"", *at[8];
    int i, v;
    for (i = 0; i < 8; i++) {
        v = 17 + 8 * i;
        from[20] = (char)('0' + v / 10);
        from[21] = (char)('0' + v % 10);
        if ((at[i] = strstr(t, from)) == NULL)
            return 0;
    }
    for (i = 0; i < 8; i++) {
        v = 17 + 7 * i;
        at[i][20] = (char)('0' + v / 10);
        at[i][21] = (char)('0' + v % 10);
    }
    return 1;
}

/* A tokenizer has opened that file: { file, read position, end, ... }. */
void options_menu_open(uint32_t tok, int which)
{
    static uint32_t buf[N_FILE], len[N_FILE];

    if (!buf[which]) {
        uint32_t from = MEM32(tok + 4), n = MEM32(tok + 8) - from;
        const char *own = which == FILE_VIDEO ? k_screen : which == FILE_QUIT ? k_quit_screen : NULL;
        char *t;
        if (own) {
            buf[which] = guest_text(own, 0);
            len[which] = (uint32_t)strlen(own);
        } else if (n < 65536 && (t = (char *)calloc(1, n + sizeof k_row + sizeof k_quit_row)) != NULL) {
            memcpy(t, (const void *)XBOX_PTR(from), n);
            if (which == FILE_MAIN ? close_up(t) && add_row(t, k_quit_row, '8')
                                   : add_row(t, k_row, '3')) {
                buf[which] = guest_text(t, 0);
                len[which] = (uint32_t)strlen(t);
            } else
                fprintf(stderr, "[MENU] %s is not as expected: no row added\n",
                        which == FILE_MAIN ? "mainmenu.fes" : "gameoptions.fes");
            free(t);
        }
    }
    if (buf[which]) {
        MEM32(tok + 4) = buf[which];
        MEM32(tok + 8) = buf[which] + len[which];
    }
}
